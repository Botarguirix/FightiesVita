// Momodora (ruta mixta): puente entre el runner (motor) y la logica YYC traducida del ejecutable de Mac.
// La logica traducida (work/mixta/gen, generada por tools/mixta/xlall.py) corre sobre una CPU x86 emulada en registros y
// una memoria de invitado de 32 MiB: la imagen Mach-O en sus direcciones + un monton propio. Aqui se implementan las
// funciones del motor de YoYo a las que llama (IMP_*), delegando en el runner. Ver docs/RUTA_MIXTA.md.
#include "runtime.h"
#include "yyc.h"
#include <chrono>
#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#endif
#include <algorithm>
#include <map>
#include <memory>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <csignal>
#include <cstdlib>
#include "gfx.h"
#include "debugtour.h"

extern "C" {
#define XL_HOST   // el puente asigna gmem
#ifdef __vita__   // como la logica traducida en la Vita: sin comprobar limites en cada acceso a la memoria del invitado (PC si comprueba)
#define XL_NOCHECK
#endif
#include "xlrt_mac.h"
extern const int XL_N;
extern const uint32_t XL_ADDR[];
extern void (*const XL_FN[])(CPU *);
extern const char *const XL_NAME[];
uint8_t *gmem;
jmp_buf gfault;
uint32_t gfault_addr;
void CALLI(CPU *c, uint32_t t);
void falta(const char *n);
}

namespace vs {

std::string gYycExe;
static Game* G = nullptr;
static bool gOn = false;

// ------------------------------------------------------------------ registro de avisos (una vez por clave)
static std::unordered_set<std::string> gWarned;
static void warn1(const std::string& k) { if (gWarned.insert(k).second) logf("[yyc] %s\n", k.c_str()); }

// ------------------------------------------------------------------ monton del invitado (clases de tamano)
static uint32_t gHeapTop = ARENA;
static int gDoubleFree = 0;
static const char* gImpName(); static const char* gLastName();
static std::vector<uint32_t> gFree[20];
// diagnostico de fugas: YYC_FUGA=A,B apunta los bloques pedidos desde el frame A y en el B cuenta por funcion los que siguen vivos
static std::unordered_map<uint32_t, std::string> gFuga; static int gFugaA = -1, gFugaB = -1; static bool gFugaOn = false;
static const char* gFnTop();
static uint32_t galloc(uint32_t n) {
    uint32_t sz = 16; int k = 0; while (sz < n + 16) { sz <<= 1; k++; }
    uint32_t p;
    if (k < 20 && !gFree[k].empty()) { p = gFree[k].back(); gFree[k].pop_back(); }
    else {
        p = (gHeapTop + 15) & ~15u; gHeapTop = p + sz;
        if (gHeapTop > ARENA + ARENA_SIZE) { logf("[yyc] monton del invitado lleno\n"); FAULT(30); }
    }
    ST32(p, (uint32_t)k); ST32(p + 4, 0xA110C8EDu);
    memset(gmem + p + 16, 0, sz - 16);
    if (gFugaOn) gFuga[p + 16] = std::string(gFnTop()) + " / " + gImpName() + " / " + gLastName() + " / " + std::to_string(sz);
    return p + 16;
}
static void gfree(uint32_t a) {
    if (a < ARENA + 16 || a >= ARENA + ARENA_SIZE) return;
    uint32_t k = LD32(a - 16);
    if (LD32(a - 12) != 0xA110C8EDu) { gDoubleFree++; if (gDoubleFree <= 5) logf("[yyc] liberacion doble o invalida de %08x (capa %s, ultima %s)\n", a, gImpName(), gLastName()); return; }
    ST32(a - 12, 0xF4EEF4EEu);
    if (gFugaOn) gFuga.erase(a);
    if (k < 20) gFree[k].push_back(a - 16);
}
static const X kCero = {{0, 0}};
static inline void chk(uint32_t p, uint32_t n) { if ((int32_t)p >= 0 && (p < 0x1000 || p > WSIZE - n)) { gfault_addr = p; FAULT(11); } }
static std::string gstr(uint32_t a) { if (!a) return std::string(); return std::string((const char*)gmem + a); }

// ------------------------------------------------------------------ RValue del invitado (16 bytes: valor, flags, tipo)
enum { K_REAL = 0, K_STRING = 1, K_ARRAY = 2, K_PTR = 3, K_VEC3 = 4, K_UNDEF = 5, K_OBJ = 6, K_INT32 = 7, K_INT64 = 10, K_BOOL = 13 };
static uint32_t rkind(uint32_t p) { return LD32(p + 12) & 0xffffffu; }
// cadena (1.4.1657): el RValue apunta directamente al texto, sin cuenta de referencias; copiar un RValue copia el texto
static uint32_t newStr(const char* s, size_t n) { uint32_t d = galloc((uint32_t)n + 1); memcpy(gmem + d, s, n); return d; }   // galloc deja ceros
static uint32_t newStr(const std::string& s) { return newStr(s.data(), s.size()); }
static void rfree(uint32_t p);
// array (1.4.1657): bloque {refcount, filas*, dueno, nfilas}; fila {longitud, datos*}. La logica traducida lo lee directamente.
static void arrRelease(uint32_t a, uint32_t owner) {
    int rc = (int)LD32(a) - 1; ST32(a, (uint32_t)rc);
    if (LD32(a + 8) == owner) ST32(a + 8, 0);
    if (rc > 0) return;
    uint32_t nr = LD32(a + 12), rows = LD32(a + 4);
    for (uint32_t r = 0; r < nr; r++) {
        uint32_t len = LD32(rows + 8 * r), data = LD32(rows + 8 * r + 4);
        for (uint32_t i = 0; i < len; i++) rfree(data + 16 * i);
        gfree(data);
    }
    gfree(rows); gfree(a);
}
static void rfree(uint32_t p) {
    uint32_t k = rkind(p);
    if (k == K_STRING) gfree(LD32(p));   // los literales de la imagen quedan fuera del monton: gfree no los toca
    else if (k == K_ARRAY) { uint32_t a = LD32(p); if (a) arrRelease(a, p); }
    ST32(p + 12, K_UNDEF); ST32(p, 0); ST32(p + 4, 0);
}
// Los valores se resuelven a un puntero una sola vez (cada LD/ST de una variable de instancia pasa por vrd/vwr) y los numeros, que
// son casi todos, no dan el rodeo de cadenas y arrays. Mismo resultado que el camino general.
static inline uint32_t wkind(const uint8_t* q) { uint32_t k; memcpy(&k, q + 12, 4); return k & 0xffffffu; }
static inline void wreal(uint8_t* q, double d) { uint32_t w[4]; memcpy(w, &d, 8); w[2] = 0; w[3] = K_REAL; memcpy(q, w, 16); }
static void rsetReal(uint32_t p, double d) {
    uint8_t* q = gw(p, 16); uint32_t k = wkind(q);
    if (__builtin_expect(k == K_STRING || k == K_ARRAY, 0)) { rfree(p); q = gw(p, 16); }
    wreal(q, d);
}
static void rsetStr(uint32_t p, const std::string& s) { rfree(p); ST32(p, newStr(s)); ST32(p + 4, 0); ST32(p + 8, 0); ST32(p + 12, K_STRING); }
// copia de valor a una casilla sin nada que liberar (YYRValue::__localCopy)
static void rdup(uint32_t d, uint32_t s) {
    uint8_t* pd = (int32_t)d < 0 ? vwr(d) : gmem + d; const uint8_t* ps = (int32_t)s < 0 ? vrd(s) : gmem + s;   // vwr antes: puede mover la memoria
    uint32_t w[4]; memcpy(w, ps, 16); memcpy(pd, w, 16);
    uint32_t k = w[3] & 0xffffffu, v = w[0];
    if (k == K_STRING) { if (v) { const char* t = (const char*)gmem + v; ST32(d, newStr(t, strlen(t))); } }
    else if (k == K_ARRAY && v) { ST32(v, LD32(v) + 1); if (!LD32(v + 8)) ST32(v + 8, d); }
}
static void rcopy(uint32_t d, uint32_t s) {   // d = s; s puede estar dentro de lo que d suelta
    if (d == s) return;
    chk(d, 16); chk(s, 16);
    uint8_t* pd = gw(d, 16); const uint8_t* ps = gr(s, 16);   // gw antes: puede mover la memoria
    uint32_t kd = wkind(pd), ks = wkind(ps);
    if (kd != K_STRING && kd != K_ARRAY && ks != K_STRING && ks != K_ARRAY) { uint32_t w[4]; memcpy(w, ps, 16); memcpy(pd, w, 16); return; }
    if (kd != K_STRING && kd != K_ARRAY) { rdup(d, s); return; }
    uint32_t v = LD32(d); rdup(d, s);
    if (!v) return;
    if (kd == K_STRING) gfree(v); else { uint32_t n = LD32(d + 12); bool mismo = (n & 0xffffffu) == K_ARRAY && LD32(d) == v; arrRelease(v, mismo ? 0 : d); }
}
static double rrealLento(uint32_t p);
static inline double rreal(uint32_t p) { const uint8_t* q = gr(p, 16); if (__builtin_expect(wkind(q) == K_REAL, 1)) { double d; memcpy(&d, q, 8); return d; } return rrealLento(p); }
static double rrealLento(uint32_t p) {
    switch (rkind(p)) {
    case K_REAL: case K_BOOL: return QD(LD64(p));
    case K_INT32: return (double)(int32_t)LD32(p);
    case K_INT64: return (double)(int64_t)LD64(p);
    case K_PTR: case K_OBJ: return (double)LD32(p);
    case K_UNDEF: return 0;
    case K_STRING: warn1("cadena usada como numero"); return 0;
    default: warn1("tipo " + std::to_string(rkind(p)) + " usado como numero"); return 0;
    }
}
static bool risStr(uint32_t p) { return rkind(p) == K_STRING; }
static std::string rstr(uint32_t p) {
    if (risStr(p)) { return gstr(LD32(p)); }
    return Value(rreal(p)).toString();
}
static Value toValue(uint32_t p) {
    switch (rkind(p)) {
    case K_STRING: return Value::str(rstr(p));
    case K_UNDEF: return Value::undef();
    case K_ARRAY: warn1("array pasado a una funcion integrada del runner (no soportado)"); return Value();
    default: return Value(rreal(p));
    }
}
static uint32_t arrLval(uint32_t v, int idx);
static void fromValue(uint32_t p, const Value& v) {
    if (v.isStr()) rsetStr(p, v.sref());
    else if (v.isUndef()) rfree(p);
    else if (v.isArr()) {   // array devuelto por una integrada (tile_get_ids...): se crea en la memoria del invitado
        rfree(p);
        uint32_t a = galloc(16); ST32(a, 1); ST32(a + 8, p);
        ST32(p, a); ST32(p + 4, 0); ST32(p + 8, 0); ST32(p + 12, K_ARRAY);
        const auto& rows = v.a->rows;
        for (size_t r = 0; r < rows.size(); r++)
            for (size_t c = 0; c < rows[r].size(); c++) { uint32_t e = arrLval(p, (int)(r * 32000 + c)); fromValue(e, rows[r][c]); }
    }
    else rsetReal(p, v.r);
}
static void rfresh(uint32_t p) { chk(p, 16); ST128(p, kCero); ST32(p + 12, K_UNDEF); }   // olvidar sin liberar
static void outValue(uint32_t p, const Value& v) { rfresh(p); fromValue(p, v); }
// elemento de array (indice plano fila*32000+columna), creando y con copia al escribir
// amplia un bloque: los del monton ya tienen un tamano potencia de 2 y casi siempre cabe sin mover
static uint32_t grow(uint32_t p, uint32_t used, uint32_t want) {
    if (p && (16u << LD32(p - 16)) - 16 >= want) return p;
    uint32_t n = galloc(want + want / 2); if (p) { memcpy(gmem + n, gmem + p, used); gfree(p); }
    return n;
}
static uint32_t arrLval(uint32_t v, int idx) {
    if (idx < 0) { warn1("indice de array negativo"); idx = 0; }
    int row = idx / 32000, col = idx % 32000;
    uint32_t a;
    if (rkind(v) != K_ARRAY || !LD32(v)) {
        rfree(v); a = galloc(16); ST32(a, 1); ST32(a + 8, v); ST32(v, a); ST32(v + 4, 0); ST32(v + 8, 0); ST32(v + 12, K_ARRAY);
    } else {
        a = LD32(v);
        if (LD32(a + 8) != v && LD32(a) != 1) {   // copia al escribir: solo el dueno escribe en el original
            uint32_t n = galloc(16), nr = LD32(a + 12), rows = LD32(a + 4);
            ST32(n, 1); ST32(n + 8, v); ST32(n + 12, nr);
            uint32_t nrows = nr ? galloc(8 * nr) : 0; ST32(n + 4, nrows);
            for (uint32_t r = 0; r < nr; r++) {
                uint32_t len = LD32(rows + 8 * r), data = LD32(rows + 8 * r + 4);
                uint32_t nd = len ? galloc(16 * len) : 0;
                for (uint32_t i = 0; i < len; i++) rdup(nd + 16 * i, data + 16 * i);
                ST32(nrows + 8 * r, len); ST32(nrows + 8 * r + 4, nd);
            }
            ST32(a, LD32(a) - 1); a = n; ST32(v, a);
        }
    }
    uint32_t nr = LD32(a + 12);
    if ((uint32_t)row >= nr) {
        uint32_t rows = LD32(a + 4), nrows = grow(rows, 8 * nr, 8 * (row + 1));
        ST32(a + 12, row + 1); ST32(a + 4, nrows);
    }
    uint32_t rh = LD32(a + 4) + 8 * row, len = LD32(rh), data = LD32(rh + 4);
    if ((uint32_t)col >= len) { data = grow(data, 16 * len, 16 * (col + 1)); ST32(rh + 4, data); ST32(rh, col + 1); }   // elementos nuevos: 0
    return data + 16 * col;
}
static uint32_t gZeroRV;   // RValue real 0 (lectura de elementos inexistentes)
static uint32_t arrGet(uint32_t v, int idx) {
    if (rkind(v) != K_ARRAY || !LD32(v) || idx < 0) return gZeroRV;
    int row = idx / 32000, col = idx % 32000;
    uint32_t a = LD32(v);
    if ((uint32_t)row >= LD32(a + 12)) return gZeroRV;
    uint32_t rh = LD32(a + 4) + 8 * row;
    if ((uint32_t)col >= LD32(rh)) return gZeroRV;
    return LD32(rh + 4) + 16 * col;
}

// ------------------------------------------------------------------ instancias del lado YYC
// La logica de 1.4.1657 accede directamente a las variables: bloque[0] -> tabla de RValue, una casilla por variable
// (g_nInstanceVariables). Esa tabla es virtual (xlrt_mac.h): 0x80000000 | instancia << 16 | 16 * casilla.
static uint32_t gGlobalBlk, gOrphan, gNInst = 0, gNGlob = 0;
struct YyLayout { std::vector<uint16_t> pos, rev; };   // casilla -> celda (0 = sin usar); celda -> casilla
static std::vector<std::unique_ptr<YyLayout>> gYyLay;
static std::vector<YyLayout*> gVLay; static std::vector<uint32_t> gVFree;   // por numero de instancia
alignas(16) static uint8_t gCelda0[16];
extern "C" { VInst vinst[32768]; }
extern "C" uint8_t* vrd(uint32_t a) {
    const VInst& v = vinst[(a >> 16) & 0x7fff]; uint32_t p = v.lay[(a >> 4) & 0xfff];
    return (p < v.cap ? v.data + 16 * p : gCelda0) + (a & 15);
}
static uint8_t* vwrNueva(uint32_t a) {
    uint32_t k = (a >> 16) & 0x7fff, slot = (a >> 4) & 0xfff; VInst& v = vinst[k]; YyLayout* L = k < gVLay.size() ? gVLay[k] : nullptr;
    static uint8_t perdida[16];
    if (!L || slot >= gNInst) { warn1("escritura en una instancia destruida o casilla no valida"); return perdida + (a & 15); }
    uint32_t p = L->pos[slot];
    if (!p) { p = (uint32_t)L->rev.size(); L->rev.push_back((uint16_t)slot); L->pos[slot] = (uint16_t)p; }
    if (p >= v.cap) {
        uint32_t cap = std::max<uint32_t>((uint32_t)L->rev.size(), v.cap + v.cap / 4 + 4);
        v.data = (uint8_t*)std::realloc(v.data, 16 * cap); if (!v.data) { logf("[yyc] sin memoria para variables\n"); FAULT(30); }
        memset(v.data + 16 * v.cap, 0, 16 * (cap - v.cap)); v.cap = cap;
    }
    return v.data + 16 * p + (a & 15);
}
#ifdef _WIN32   // pruebas (YYC_ESCRIBE=frame): que funciones escriben variables de instancia durante los eventos Draw de ese frame
extern "C" __declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long, unsigned long, void**, unsigned long*);
extern "C" __declspec(dllimport) void* __stdcall GetModuleHandleA(const char*);
bool gEscribeOn = false;
static void escribeNota(uint32_t a) {
    void* f[24]; int n = RtlCaptureStackBackTrace(2, 24, f, nullptr); static uint64_t base = (uint64_t)GetModuleHandleA(nullptr);
    YyLayout* L = gVLay[(a >> 16) & 0x7fff]; int obj = -1; for (size_t o = 0; o < gYyLay.size(); o++) if (gYyLay[o].get() == L) obj = (int)o - 1;
    std::string s = "[escribe] " + (obj >= 0 ? G->d.objects[obj].name : "?") + " " + std::to_string((a >> 4) & 0xfff); char b[24];
    for (int k = 0; k < n; k++) { snprintf(b, sizeof b, " %llx", (unsigned long long)((uint64_t)f[k] - base)); s += b; } logf("%s\n", s.c_str());
}
#endif
extern "C" uint8_t* vwr(uint32_t a) {
#ifdef _WIN32
    if (__builtin_expect(gEscribeOn, 0) && !(a & 15)) escribeNota(a);
#endif
    const VInst& v = vinst[(a >> 16) & 0x7fff]; uint32_t p = v.lay[(a >> 4) & 0xfff];
    return p && p < v.cap ? v.data + 16 * p + (a & 15) : vwrNueva(a);
}
static void varInit() { static std::vector<uint16_t> nada(4096, 0); for (auto& v : vinst) v = {nullptr, nada.data(), 0}; }
static uint32_t varTable(int obj) {
    size_t o = (size_t)(obj + 1); if (o >= gYyLay.size()) gYyLay.resize(o + 64);
    if (!gYyLay[o]) { gYyLay[o] = std::make_unique<YyLayout>(); gYyLay[o]->pos.assign(4096, 0); gYyLay[o]->rev.push_back(0); }
    YyLayout* L = gYyLay[o].get(); uint32_t k;
    if (!gVFree.empty()) { k = gVFree.back(); gVFree.pop_back(); } else { k = (uint32_t)gVLay.size(); if (k >= 32768) { logf("[yyc] demasiadas instancias\n"); FAULT(30); } gVLay.push_back(nullptr); }
    gVLay[k] = L; uint32_t cap = (uint32_t)L->rev.size() + 1; vinst[k] = {(uint8_t*)std::calloc(cap, 16), L->pos.data(), cap};
    return 0x80000000u | k << 16;
}
static inline uint32_t slotPeek(const Instance* i, uint32_t slot) { return i->yy ? LD32(i->yy) + 16 * slot : 0; }
static inline size_t slotEnd(const Instance* i) { return i->yy ? gNInst : 0; }
void yycMemoria() {   // instancias vivas y memoria de sus variables, por objeto
    std::map<int, std::pair<int, size_t>> m; size_t tot = 0; int n = 0;
    for (auto& p : G->insts) if (p->yy) { uint32_t k = (LD32(p->yy) >> 16) & 0x7fff; auto& e = m[p->obj]; e.first++; e.second += 16 * vinst[k].cap; tot += 16 * vinst[k].cap; n++; }
    std::vector<std::pair<size_t, int>> v; for (auto& [o, e] : m) v.push_back({e.second, o}); std::sort(v.rbegin(), v.rend());
    std::string o; for (size_t q = 0; q < v.size() && q < 14; q++) o += G->d.objects[v[q].second].name + " x" + std::to_string(m[v[q].second].first) + " " + std::to_string(v[q].first >> 10) + "K  ";
    logf("[yycmem] frame %d: %d instancias, variables %zu KB, monton %u KB | %s\n", G->frame, n, tot >> 10, (gHeapTop - ARENA) >> 10, o.c_str());
}
static uint32_t guestOf(Instance* i) {
    if (!i) return 0;
    if (!i->yy) yycAttach(*G, i);
    return i->yy;
}
static std::vector<Instance*> gHostTab;   // bloque YYC -> Instance (indice guardado en el bloque, +12)
static std::vector<uint32_t> gHostFree;
static Instance* hostOf(uint32_t gi) {
    if (!gi || gi == gGlobalBlk) return nullptr;
    uint32_t k = LD32(gi + 12);
    if (k && k < gHostTab.size()) return gHostTab[k];
    int id = (int)LD32(gi + 4);
    Instance* const* p = G->byId.get(id);
    return p ? *p : nullptr;
}
void yycAttach(Game&, Instance* i) {
    if (i->yy) return;
    uint32_t b = galloc(16); ST32(b, varTable(i->obj)); ST32(b + 4, (uint32_t)i->id); ST32(b + 8, 0x4e495959u);
    if (gHostTab.empty()) gHostTab.push_back(nullptr);
    uint32_t k; if (!gHostFree.empty()) { k = gHostFree.back(); gHostFree.pop_back(); gHostTab[k] = i; } else { k = (uint32_t)gHostTab.size(); gHostTab.push_back(i); }
    ST32(b + 12, k);
    i->yy = b;
}
void yycDetach(Game&, Instance* i) {
    if (!i->yy) return;
    uint32_t t = LD32(i->yy), n = (t >> 16) & 0x7fff; VInst& v = vinst[n]; YyLayout* L = gVLay[n];
    for (uint32_t q = 1; q < v.cap && q < L->rev.size(); q++) { uint32_t kd = *(uint32_t*)(v.data + 16 * q + 12) & 0xffffff; if (kd == K_STRING || kd == K_ARRAY) rfree(t + 16u * L->rev[q]); }
    std::free(v.data); v = {nullptr, gYyLay[0] ? gYyLay[0]->pos.data() : v.lay, 0}; gVLay[n] = nullptr; gVFree.push_back(n);
    uint32_t k = LD32(i->yy + 12); if (k && k < gHostTab.size() && gHostTab[k] == i) { gHostTab[k] = nullptr; gHostFree.push_back(k); }
    gfree(i->yy); i->yy = 0;
}
static uint32_t varRef(uint32_t obj, uint32_t slot) {
    uint32_t n = obj == gGlobalBlk ? gNGlob : gNInst;
    if (!obj) { warn1("variable de una instancia inexistente"); obj = gOrphan; }
    if (slot >= n) { warn1("casilla de variable fuera de rango: " + std::to_string(slot)); slot = 0; }
    return LD32(obj) + 16 * slot;
}

// ------------------------------------------------------------------ CPU: argumentos, retornos, llamadas anidadas
#define ARG(i) LD32(c->r[4] + 4 + 4 * (i))
static inline void ret32(CPU* c, uint32_t v) { c->r[0] = v; c->r[4] += 4; }
static inline void retSret(CPU* c, uint32_t p) { c->r[0] = p; c->r[4] += 8; }
static inline void retD(CPU* c, double d) { F87 t = {d, 0, 0, 1}; st_push(c, t); c->r[4] += 4; }
static std::vector<std::string> gFnPlain;
static std::vector<char> gFnKind;   // 'e' evento/sala, 's' script, 'c' constructor
static const char* gImp = "";   // funcion de la capa en curso (diagnostico)
// ---- perfilador (YYC_PERFIL en PC; save/yycperfil en la Vita): tiempo en codigo traducido, capa e integradas del runner
#ifdef __vita__
static inline double nowUs() { return (double)sceKernelGetProcessTimeWide(); }
#else
static inline double nowUs() { return std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#endif
double momoNowUs() { return nowUs(); }   // fn_momo.cpp (save/pmstat)
bool gYycPerf = false;
double gYycLentoUs = 0;   // umbral de "evento lento" (us): YYC_LENTO_US en PC; en la Vita, el numero escrito en save/yycperfil
static double gPfEvent = 0, gPfImp = 0, gPfBuiltin = 0; static long gPfImpN = 0, gPfBuiltinN = 0; static int gPfDepthImp = 0;
static std::unordered_map<std::string, std::pair<double, long>> gPfFn;
static std::unordered_map<const char*, std::pair<double, long>> gPfImpFn;
static std::unordered_map<int, std::pair<double, long>> gPfEvFn;   // por funcion traducida de nivel exterior (inclusivo)
static bool gYycPerfCapa = false;   // cronometrar cada llamada de la capa: solo PC (YYC_PERFIL_CAPA); en la Vita el reloj es una llamada al sistema y falsea
static const char* gLast[16] = {}; static int gLastN = 0;   // ultimas funciones integradas llamadas (diagnostico, sin coste)
static bool gCountOn = false;
static std::unordered_map<std::string, long> gCount;   // llamadas por funcion integrada (YYC_CUENTA)
static inline void noteCall(const char* n) { gLast[gLastN++ & 15] = n; if (gCountOn) gCount[n]++; }
static void dumpCounts() {
    std::vector<std::pair<long, std::string>> v; for (auto& [k, n] : gCount) v.push_back({n, k});
    std::sort(v.rbegin(), v.rend()); std::string o; for (size_t i = 0; i < v.size(); i++) if (i < 60 || v[i].second.find("audio") != std::string::npos) o += v[i].second + "=" + std::to_string(v[i].first) + " ";
    logf("[yyc] llamadas por funcion integrada: %s", o.c_str()); logf("%c", 10);
}
static CPU gCpu[48];
static int gDepth = 0;
struct CtxSave { Instance* self; Instance* other; };
static std::vector<CtxSave> gCtx;
static std::vector<int> gFnStack;
static const char* gFnTop() { return gFnStack.empty() ? "-" : gFnPlain[gFnStack.back()].c_str(); }

static uint32_t runFn(int fn, const uint32_t* args, int nargs) {
    if (gDepth >= 48) { logf("[yyc] demasiadas llamadas anidadas\n"); return 0; }
    CPU& c = gCpu[gDepth];
    memset(&c, 0, sizeof c); c.fcw = 0x037f; c.budget = 5000000;
    uint32_t esp = gDepth ? gCpu[gDepth - 1].r[4] - 256 : STACKTOP;
    esp = (esp - 4 * nargs) & ~15u;   // ABI i386 de Mac: pila alineada a 16 en la llamada (clang usa movaps en la pila)
    for (int k = 0; k < nargs; k++) ST32(esp + 4 * k, args[k]);
    esp -= 4; ST32(esp, 0xDEAD0000u);
    c.r[4] = esp;
    gFnStack.push_back(fn);
    static int traza = getenv("YYC_TRAZA") ? atoi(getenv("YYC_TRAZA")) : 0;
    if (traza > 0 && !gFnKind.empty() && gFnKind[fn] != 'c') { traza--; logf("[traza] %*s%s\n", gDepth * 2, "", gFnPlain.empty() ? XL_NAME[fn] : gFnPlain[fn].c_str()); }
    if (gDepth == 0) {
        size_t evs = G->evStack.size(), ctxs = gCtx.size();
        int st = setjmp(gfault);
        if (st) {
            std::string chain;
            for (int f : gFnStack) { if (!chain.empty()) chain += " > "; chain += gFnPlain.empty() ? XL_NAME[f] : gFnPlain[f]; }
            logf("[yyc] FALLO %d%s (direccion %08x) en %s; capa: %s\n", st, st == 14 ? " (bucle sin fin?)" : "", gfault_addr, chain.c_str(), gImp);
            std::string last; for (int k = 0; k < 16; k++) { const char* n = gLast[(gLastN + k) % 16]; if (n) { last += n; last += " "; } }
            logf("[yyc]   ultimas llamadas: %s\n", last.c_str());
            gDepth = 0; gFnStack.clear(); gImp = ""; G->evStack.resize(evs); gCtx.resize(ctxs);
            return 0;
        }
    }
    gDepth++;
    double tEv = (gYycPerf && gDepth == 1) ? nowUs() : 0;
    XL_FN[fn](&c);
    if (gYycPerf && gDepth == 1) { double dt = nowUs() - tEv; gPfEvent += dt; auto& e = gPfEvFn[fn]; e.first += dt; e.second++;
        static const double thrLento = gYycLentoUs > 0 ? gYycLentoUs : getenv("YYC_LENTO_US") ? atof(getenv("YYC_LENTO_US")) : 8000;
        if (dt > thrLento) logf("[yycperfil] evento lento: %s %.1f ms (frame %d, sala %s)%c", gFnPlain.empty() ? XL_NAME[fn] : gFnPlain[fn].c_str(), dt / 1000, G->frame, G->d.rooms[G->room].name.c_str(), 10); }
    gDepth--;
    gFnStack.pop_back();
    return c.r[0];
}

// ------------------------------------------------------------------ nombres: funciones traducidas, integradas, scripts
static std::unordered_map<std::string, int> gFnByName;   // nombre gml (sin decorar) -> indice
static const char* kYYBuiltins[] = {
#include "yyc_integradas.inc"
    nullptr};
static std::vector<int> gBvOfYY;                           // indice de integrada YYC -> BV del runner (0 = no soportada)
static std::vector<std::string> gLegacyName;               // g_FUNC id -> nombre
static std::vector<BuiltinFn> gLegacyFn;
static std::vector<int> gLegacyScript;                     // g_FUNC id -> funcion traducida (script) o -1
int builtinVarByName(const std::string& n);                // runtime.cpp

static BuiltinFn findBuiltin(const std::string& n) {
    auto& reg = builtinRegistry();
    auto it = reg.find(n);
    if (it != reg.end()) return it->second;
    std::string a = n; size_t p;
    if ((p = a.find("colour")) != std::string::npos) a.replace(p, 6, "color");
    else if ((p = a.find("color")) != std::string::npos) a.replace(p, 5, "colour");
    it = reg.find(a);
    return it != reg.end() ? it->second : nullptr;
}
// el nombre como const char*: los adaptadores YYGML_* pasaban un literal y se construia un std::string en cada llamada
static Value callBuiltin(const char* name, BuiltinFn f, Instance* self, Instance* other, std::vector<Value>& args) {
    if (!f) { warn1(std::string("falta la funcion integrada ") + name); return Value(); }
    Ctx cx{self, other ? other : self};
    if (gYycPerf) { double t0 = nowUs(); Value r = f(*G, cx, args.data(), (int)args.size()); double dt = nowUs() - t0; gPfBuiltin += dt; gPfBuiltinN++; auto& e = gPfFn[name]; e.first += dt; e.second++;
        static const double thrInt = getenv("YYC_INTEGRADA_US") ? atof(getenv("YYC_INTEGRADA_US")) : 5000;
        if (dt > thrInt) logf("[yycperfil] integrada lenta: %s %.3f ms (frame %d)%c", name, dt / 1000, G ? G->frame : -1, 10); return r; }
    { extern bool gGpuDbgIn; void gpuDbgCall(const std::string&, const Value*, int, bool); bool gpuDbgEarly();
      if (gGpuDbgIn || gpuDbgEarly()) { gpuDbgCall(name, args.data(), (int)args.size(), false); Value r = f(*G, cx, args.data(), (int)args.size()); gpuDbgCall(name, nullptr, 0, true); return r; } }
    return f(*G, cx, args.data(), (int)args.size());
}
static Instance* curSelf() { return gCtx.empty() ? nullptr : gCtx.back().self; }
static Instance* curOther() { return gCtx.empty() ? nullptr : gCtx.back().other; }

// ------------------------------------------------------------------ CALLI y fallos
extern "C" void CALLI(CPU* c, uint32_t t) {
    const uint32_t* p = std::lower_bound(XL_ADDR, XL_ADDR + XL_N, t);
    if (p != XL_ADDR + XL_N && *p == t) { int fn = (int)(p - XL_ADDR); gFnStack.push_back(fn); XL_FN[fn](c); gFnStack.pop_back(); return; }
    warn1("salto indirecto a " + std::to_string(t) + " desde " + std::to_string(LD32(c->r[4])));
    gfault_addr = t; FAULT(12);
}
extern "C" void falta(const char* n) { warn1(std::string("falta en la capa: ") + n); FAULT(20); }

#define IMPL(n) static void IMPB_##n(CPU* c); extern "C" void IMP_##n(CPU* c) { const char* sv = gImp; gImp = #n;\
    if (gYycPerfCapa && !gPfDepthImp) { gPfDepthImp++; double t0 = nowUs(); IMPB_##n(c); double dt = nowUs() - t0; gPfImp += dt; gPfImpN++; auto& e = gPfImpFn[#n]; e.first += dt; e.second++; gPfDepthImp--; if (dt > 300 && getenv("YYC_CAPA_LENTA")) logf("[yycperfil] capa lenta: %s %.2f ms (frame %d)%c", #n, dt / 1000, G->frame, 10); } else IMPB_##n(c);\
    gImp = sv; } static void IMPB_##n(CPU* c)

// IMPL con un camino directo para el caso normal; si rapido(c) devuelve false no ha tocado nada y sigue el general
#define IMPLR(n, rapido) static void IMPL_##n(CPU* c); extern "C" void IMP_##n(CPU* c) { if (__builtin_expect(!gYycPerfCapa && rapido(c), 1)) return; IMPL_##n(c); }\
    static void IMPL_##n(CPU* c)

// ------------------------------------------------------------------ valores
IMPL(E__Z16FREE_RValue__PreP6RValue) { rfree(ARG(0)); ret32(c, 0); }
IMPL(E__Z11REAL_RValuePK6RValue) { retD(c, rreal(ARG(0))); }
IMPL(E__Z12INT32_RValuePK6RValue) {
    uint32_t p = ARG(0); uint32_t k = rkind(p);
    ret32(c, k == K_INT32 ? LD32(p) : k == K_INT64 ? (uint32_t)LD64(p) : cvtt_d(rreal(p)));
}
IMPL(E__ZN8YYRValueaSERKS_) { rcopy(ARG(0), ARG(1)); ret32(c, ARG(0)); }
IMPL(E__ZN8YYRValueaSEPKc) { rsetStr(ARG(0), gstr(ARG(1))); ret32(c, ARG(0)); }
IMPL(E__ZN8YYRValue11__localCopyERKS_) { uint32_t d = ARG(0), s = ARG(1); chk(d, 16); chk(s, 16); rdup(d, s); ret32(c, d); }
IMPL(E__Z11YYSetStringP6RValuePKc) { uint32_t p = ARG(0); rfresh(p); rsetStr(p, gstr(ARG(1))); ret32(c, 0); }   // el original no libera lo anterior
IMPL(E__Z6YYFreePv) { gfree(ARG(0)); ret32(c, 0); }
IMPL(E_strcmp) { chk(ARG(0), 1); chk(ARG(1), 1); ret32(c, (uint32_t)strcmp((const char*)gmem + ARG(0), (const char*)gmem + ARG(1))); }
IMPL(E_fmod) { double a = QD(LD64(c->r[4] + 4)), b = QD(LD64(c->r[4] + 12)); retD(c, std::fmod(a, b)); }
IMPL(E___cxa_atexit) { ret32(c, 0); }
IMPL(E__Z17ARRAY_LVAL_RValueP8YYRValuei) { ret32(c, arrLval(ARG(0), (int)ARG(1))); }
IMPL(E__ZN8YYRValueixEi) { ret32(c, arrGet(ARG(0), (int)ARG(1))); }
IMPL(E__Z12YYCompareValRK6RValueS1_d) {
    uint32_t a = ARG(0), b = ARG(1); double eps = QD(LD64(c->r[4] + 12));
    int r;
    if (risStr(a) && risStr(b)) { int s = strcmp(rstr(a).c_str(), rstr(b).c_str()); r = s < 0 ? -1 : s > 0; }
    else if (risStr(a) || risStr(b)) r = 1;
    else { double d = rreal(a) - rreal(b); r = std::fabs(d) <= eps ? 0 : d < 0 ? -1 : 1; }
    ret32(c, (uint32_t)r);
}

static double kEps = 1e-13;   // g_GMLMathEpsilon, leido de la imagen
static void cmpRV(CPU* c, char op) {
    uint32_t a = ARG(0), b = ARG(1); bool r = false;
    const uint8_t *qa = gr(a, 16), *qb = gr(b, 16); const uint32_t k = wkind(qa);
    if (__builtin_expect(k == K_REAL && wkind(qb) == K_REAL, 1)) {
        double x, y; memcpy(&x, qa, 8); memcpy(&y, qb, 8); const double d = x - y;
        switch (op) { case '<': r = d < -kEps; break; case '>': r = d > kEps; break; case 'l': r = d <= kEps; break; case 'g': r = d >= -kEps; break; default: r = std::fabs(d) < kEps; }
        ret32(c, r); return;
    }
    if (k == rkind(b)) {
        int s = 0; bool str = k == K_STRING, ok = true; double d = 0;
        if (str) { uint32_t x = LD32(a), y = LD32(b); if (x && y) s = strcmp((const char*)gmem + x, (const char*)gmem + y); else { ok = false; r = op == '=' && x == y; } }
        else if (k == K_REAL) d = QD(LD64(a)) - QD(LD64(b));
        else { ok = false; r = op == '=' && (k == K_UNDEF || (k == K_OBJ && LD32(a) == LD32(b))); }
        if (ok) switch (op) {
            case '<': r = str ? s < 0 : d < -kEps; break;
            case '>': r = str ? s > 0 : d > kEps; break;
            case 'l': r = str ? s <= 0 : d <= kEps; break;
            case 'g': r = str ? s >= 0 : d >= -kEps; break;
            default: r = str ? s == 0 : std::fabs(d) < kEps; }
    }
    ret32(c, r);
}
IMPL(E__ZltRK8YYRValueS1_) { cmpRV(c, '<'); }
IMPL(E__ZgtRK8YYRValueS1_) { cmpRV(c, '>'); }
IMPL(E__ZleRK8YYRValueS1_) { cmpRV(c, 'l'); }
IMPL(E__ZgeRK8YYRValueS1_) { cmpRV(c, 'g'); }
IMPL(E__ZeqRK8YYRValueS1_) { cmpRV(c, '='); }
IMPL(E__Z8YYStrDupPKc) { uint32_t p = ARG(0); ret32(c, p ? newStr((const char*)gmem + p, strlen((const char*)gmem + p)) : 0); }
IMPL(E__Z7YYErrorPKcz) { warn1("error del juego: " + gstr(ARG(0))); ret32(c, 0); }

// aritmetica: el resultado es real salvo cadena + cadena
static void opRV(CPU* c, char op, double a, double b, uint32_t ra, uint32_t rb) {
    uint32_t r = ARG(0); chk(r, 16);
    if (!(op == '+' && ra && rb && risStr(ra) && risStr(rb)) && !(op == '/' && b == 0)) {   // lo normal: numeros
        wreal(gw(r, 16), op == '+' ? a + b : op == '-' ? a - b : op == '*' ? a * b : a / b); retSret(c, r); return; }
    ST128(r, kCero); ST32(r + 12, K_UNDEF);
    if (op == '+' && ra && rb && risStr(ra) && risStr(rb)) { rsetStr(r, rstr(ra) + rstr(rb)); retSret(c, r); return; }
    double v = op == '+' ? a + b : op == '-' ? a - b : op == '*' ? a * b : a / b;
    if (op == '/' && b == 0) warn1("division por cero");
    rsetReal(r, v); retSret(c, r);
}
#define D_AT(k) QD(LD64(c->r[4] + 4 + 4 * (k)))
IMPL(E__ZplRK8YYRValueS1_) { opRV(c, '+', rreal(ARG(1)), rreal(ARG(2)), ARG(1), ARG(2)); }
IMPL(E__ZmiRK8YYRValueS1_) { opRV(c, '-', rreal(ARG(1)), rreal(ARG(2)), 0, 0); }
IMPL(E__ZmlRK8YYRValueS1_) { opRV(c, '*', rreal(ARG(1)), rreal(ARG(2)), 0, 0); }
IMPL(E__ZdvRK8YYRValueS1_) { opRV(c, '/', rreal(ARG(1)), rreal(ARG(2)), 0, 0); }
IMPL(E__ZplRK8YYRValuei) { opRV(c, '+', rreal(ARG(1)), (int32_t)ARG(2), 0, 0); }
IMPL(E__ZmiRK8YYRValuei) { opRV(c, '-', rreal(ARG(1)), (int32_t)ARG(2), 0, 0); }
IMPL(E__ZmlRK8YYRValuei) { opRV(c, '*', rreal(ARG(1)), (int32_t)ARG(2), 0, 0); }
IMPL(E__ZplRK8YYRValued) { opRV(c, '+', rreal(ARG(1)), D_AT(2), 0, 0); }
IMPL(E__ZmiRK8YYRValued) { opRV(c, '-', rreal(ARG(1)), D_AT(2), 0, 0); }
IMPL(E__ZmlRK8YYRValued) { opRV(c, '*', rreal(ARG(1)), D_AT(2), 0, 0); }
IMPL(E__ZdvRK8YYRValued) { opRV(c, '/', rreal(ARG(1)), D_AT(2), 0, 0); }
IMPL(E__ZplRK8YYRValuef) { opRV(c, '+', rreal(ARG(1)), (double)BF(ARG(2)), 0, 0); }
IMPL(E__ZpliRK8YYRValue) { opRV(c, '+', (int32_t)ARG(1), rreal(ARG(2)), 0, 0); }
IMPL(E__ZmiiRK8YYRValue) { opRV(c, '-', (int32_t)ARG(1), rreal(ARG(2)), 0, 0); }
IMPL(E__ZmliRK8YYRValue) { opRV(c, '*', (int32_t)ARG(1), rreal(ARG(2)), 0, 0); }
IMPL(E__ZpldRK8YYRValue) { opRV(c, '+', D_AT(1), rreal(ARG(3)), 0, 0); }
IMPL(E__ZmidRK8YYRValue) { opRV(c, '-', D_AT(1), rreal(ARG(3)), 0, 0); }
IMPL(E__ZmldRK8YYRValue) { opRV(c, '*', D_AT(1), rreal(ARG(3)), 0, 0); }
IMPL(E__ZdvdRK8YYRValue) { opRV(c, '/', D_AT(1), rreal(ARG(3)), 0, 0); }
// compuestos (this, valor) -> this
static void selfOp(CPU* c, char op, double b, uint32_t rb) {
    uint32_t t = ARG(0);
    if (op == '+' && rb && risStr(t) && risStr(rb)) rsetStr(t, rstr(t) + rstr(rb));
    else { double a = rreal(t); rsetReal(t, op == '+' ? a + b : op == '-' ? a - b : op == '*' ? a * b : a / b); }
    ret32(c, t);
}
IMPL(E__ZN8YYRValuepLEi) { selfOp(c, '+', (int32_t)ARG(1), 0); }
IMPL(E__ZN8YYRValuepLEd) { selfOp(c, '+', D_AT(1), 0); }
IMPL(E__ZN8YYRValuepLERKS_) { selfOp(c, '+', rreal(ARG(1)), ARG(1)); }
IMPL(E__ZN8YYRValuemIERKS_) { selfOp(c, '-', rreal(ARG(1)), 0); }
IMPL(E__ZN8YYRValuemLERKS_) { selfOp(c, '*', rreal(ARG(1)), 0); }
IMPL(E__ZN8YYRValuedVERKS_) { selfOp(c, '/', rreal(ARG(1)), 0); }
// posfijos: (resultado oculto, this, int) -> devuelve el valor anterior
static void postOp(CPU* c, double d) {
    uint32_t r = ARG(0), t = ARG(1);
    ST128(r, kCero); ST32(r + 12, K_UNDEF); rcopy(r, t);
    rsetReal(t, rreal(t) + d);
    retSret(c, r);
}
IMPL(E__ZN8YYRValueppEi) { postOp(c, 1); }
IMPL(E__ZN8YYRValuemmEi) { postOp(c, -1); }

// ------------------------------------------------------------------ variables
int momoSurfNew(int w, int h);   // fn_momo.cpp
double ratonCoord(Game& g, bool eje);   // editor.cpp
static int gYYAppSurf = -1;   // indice de la integrada application_surface
static double* marcador(const char* n) {   // score / lives / health de GameMaker: tres numeros globales (0, -1 y 100 al empezar)
    static double v[3] = {0, -1, 100}; return !strcmp(n, "score") ? v : !strcmp(n, "lives") ? v + 1 : !strcmp(n, "health") ? v + 2 : nullptr;
}
static bool getVar(Instance* i, uint32_t gi, int id, int idx, uint32_t out) {
    if (id <= 9999) {
        if (id == gYYAppSurf) { if (G->appSurface < 0) G->appSurface = momoSurfNew(G->appW, G->appH); rfresh(out); rsetReal(out, G->appSurface); return true; }
        int bv = id >= 0 && id < (int)gBvOfYY.size() ? gBvOfYY[id] : 0;
        if (!bv && i && id >= 0 && id < (int)gBvOfYY.size()) {   // integradas que el runner no tiene
            std::string nm = kYYBuiltins[id]; const RSprite* sp = i->sprite >= 0 && i->sprite < (int)G->sprites.size() ? &G->sprites[i->sprite] : nullptr;
            if (nm == "sprite_xoffset") { rfresh(out); rsetReal(out, sp ? sp->ox : 0); return true; }
            if (nm == "sprite_yoffset") { rfresh(out); rsetReal(out, sp ? sp->oy : 0); return true; }
        }
        if (!bv && id >= 0 && id < (int)gBvOfYY.size()) { if (double* m = marcador(kYYBuiltins[id])) { rsetReal(out, *m); return true; } if (!strcmp(kYYBuiltins[id], "undefined")) { rfresh(out); return true; }
            if (!strcmp(kYYBuiltins[id], "mouse_x") || !strcmp(kYYBuiltins[id], "mouse_y")) { rsetReal(out, ratonCoord(*G, kYYBuiltins[id][6] == 'y')); return true; } }
        if (!bv) { warn1(std::string("variable integrada no soportada: ") + (id >= 0 && id < (int)gBvOfYY.size() ? kYYBuiltins[id] : "?")); rsetReal(out, 0); return true; }
        Value v;
        if (!G->getBuiltin(bv, i, idx == (int)0x80000000 ? -1 : idx, v)) v = Value();
        outValue(out, v); return true;
    }
    uint32_t s = varRef(gi, (uint32_t)(id - 100000));
    if (idx != (int)0x80000000) s = arrGet(s, idx);
    if (out != s) { chk(out, 16); chk(s, 16); rdup(out, s); } else rfresh(out);   // lo que hubiera en out no se libera (como rfresh + rcopy)
    return true;
}
static bool setVar(Instance* i, uint32_t gi, int id, int idx, uint32_t in) {
    if (id <= 9999) {
        int bv = id >= 0 && id < (int)gBvOfYY.size() ? gBvOfYY[id] : 0;
        if (!bv && id >= 0 && id < (int)gBvOfYY.size()) if (double* m = marcador(kYYBuiltins[id])) { *m = rreal(in); return true; }
        if (!bv) { warn1(std::string("variable integrada no soportada (escritura): ") + (id >= 0 && id < (int)gBvOfYY.size() ? kYYBuiltins[id] : "?")); return true; }
        G->setBuiltin(bv, i, idx == (int)0x80000000 ? -1 : idx, toValue(in)); return true;
    }
    uint32_t s = varRef(gi, (uint32_t)(id - 100000));
    if (idx != (int)0x80000000) s = arrLval(s, idx);
    rcopy(s, in); return true;
}
IMPL(E__Z24Variable_GetValue_DirectP9CInstanceiiP6RValue) { uint32_t gi = ARG(0); ret32(c, getVar(hostOf(gi), gi, (int)ARG(1), (int)ARG(2), ARG(3))); }
IMPL(E__Z24Variable_SetValue_DirectP9CInstanceiiP6RValue) { uint32_t gi = ARG(0); ret32(c, setVar(hostOf(gi), gi, (int)ARG(1), (int)ARG(2), ARG(3))); }
// por destino (instancia, objeto, -1 self, -2 other, -3 all, -5 global)
static void targets(int t, std::vector<Instance*>& out) {
    out.clear();
    if (t == -1) { if (curSelf()) out.push_back(curSelf()); return; }
    if (t == -2) { if (curOther()) out.push_back(curOther()); return; }
    if (t == -3) { for (auto& p : G->insts) if (p->alive) out.push_back(p.get()); return; }
    if (t >= 100000) { Instance* i = G->findInstance(t); if (i) out.push_back(i); return; }
    if (t >= 0 && t < (int)G->d.objects.size()) for (Instance* p : G->instancesOf(t)) if (p->alive) out.push_back(p);
}
static void getByTarget(CPU* c, bool slot = false) {
    int t = (int)ARG(0), id = (int)ARG(1) + (slot ? 100000 : 0), idx = (int)ARG(2); uint32_t out = ARG(3);
    if (t == -5) { getVar(nullptr, gGlobalBlk, id, idx, out); ret32(c, 1); return; }
    if (t != -3) {   // un solo destino: sin lista (cientos de miles de lecturas al montar un escenario)
        Instance* i = t == -1 ? curSelf() : t == -2 ? curOther() : t >= 100000 ? G->findInstance(t) : t >= 0 ? G->firstOf(t) : nullptr;
        if (i) { getVar(i, guestOf(i), id, idx, out); ret32(c, 1); return; }
    }
    std::vector<Instance*> v; targets(t, v);
    if (v.empty()) { warn1("lectura de variable sin instancia (destino " + std::to_string(t) + ")"); rsetReal(out, 0); ret32(c, 0); return; }
    getVar(v[0], guestOf(v[0]), id, idx, out); ret32(c, 1);
}
static void setByTarget(CPU* c, bool slot = false) {
    int t = (int)ARG(0), id = (int)ARG(1) + (slot ? 100000 : 0), idx = (int)ARG(2); uint32_t in = ARG(3);
    if (t == -5) { setVar(nullptr, gGlobalBlk, id, idx, in); ret32(c, 1); return; }
    if (t == -1 || t == -2 || t >= 100000) {
        Instance* i = t == -1 ? curSelf() : t == -2 ? curOther() : G->findInstance(t);
        if (i) setVar(i, guestOf(i), id, idx, in);
        ret32(c, 1); return;
    }
    std::vector<Instance*> v; targets(t, v);
    for (Instance* i : v) setVar(i, guestOf(i), id, idx, in);
    ret32(c, 1);
}
IMPL(E__Z17Variable_GetValueiiiP6RValue) { getByTarget(c); }
IMPL(E__Z17Variable_SetValueiiiP6RValue) { setByTarget(c); }
// Leer o escribir un numero en una variable propia de otra instancia viva: lo que mas se repite en una pelea (miles de veces por paso)
static inline uint8_t* celdaDe(const Instance* i, uint32_t slot) {   // celda ya creada, o nullptr
    if (!i->yy || slot >= gNInst) return nullptr;
    const VInst& v = vinst[(LD32(i->yy) >> 16) & 0x7fff]; uint32_t p = v.lay[slot & 0xfff];
    return p && p < v.cap ? v.data + 16 * p : nullptr;
}
static inline bool simple(uint32_t w3) { uint32_t k = w3 & 0xffffffu; return k != K_STRING && k != K_ARRAY; }
static inline bool getRapido(CPU* c) {
    int t = (int)ARG(0); uint32_t out = ARG(3); if (t < 100000 || ARG(2) != 0x80000000u || (int32_t)out < 0) return false;
    const Instance* i = G->findInstance(t); if (!i) return false;
    const uint8_t* q = celdaDe(i, ARG(1)); if (!q) return false;
    uint32_t w[4]; memcpy(w, q, 16); if (!simple(w[3])) return false;
    memcpy(gmem + out, w, 16); ret32(c, 1); return true;
}
static inline bool setRapido(CPU* c) {
    int t = (int)ARG(0); uint32_t in = ARG(3); if (t < 100000 || ARG(2) != 0x80000000u || (int32_t)in < 0) return false;
    const Instance* i = G->findInstance(t); if (!i) return false;
    uint8_t* q = celdaDe(i, ARG(1)); if (!q) return false;
    uint32_t w[4], d3; memcpy(w, gmem + in, 16); memcpy(&d3, q + 12, 4); if (!simple(w[3]) || !simple(d3)) return false;
    memcpy(q, w, 16); ret32(c, 1); return true;
}
IMPLR(E__Z23YYGML_Variable_GetValueiiiP6RValue, getRapido) { getByTarget(c, true); }   // YYGML_*: casilla de variable propia sin desplazar
IMPLR(E__Z23YYGML_Variable_SetValueiiiP6RValue, setRapido) { setByTarget(c, true); }

// ------------------------------------------------------------------ with
static bool (*gWithHook)(Instance* self, int t) = nullptr;   // un atajo hace el with entero: el iterador vuelve vacio
// with sobre una sola instancia (lo normal en una pelea): lista de 2 palabras de una reserva propia, sin pedir ni soltar memoria
static uint32_t gUnoBase = 0, gUnoLibre[64]; static int gUnoN = -1;
static uint32_t unoPide() {
    if (gUnoN < 0) { gUnoBase = galloc(64 * 8); for (int k = 0; k < 64; k++) gUnoLibre[k] = gUnoBase + 8 * k; gUnoN = 64; }
    return gUnoN ? gUnoLibre[--gUnoN] : galloc(8);
}
static inline void unoSuelta(uint32_t l) { if (gUnoN >= 0 && l >= gUnoBase && l < gUnoBase + 64 * 8) gUnoLibre[gUnoN++] = l; else gfree(l); }
IMPL(E__Z21YYGML_NewWithIteratorP13SWithIteratorPP9CInstanceS3_i) {
    uint32_t it = ARG(0), pSelf = ARG(1), pOther = ARG(2); int t = (int)ARG(3);
    uint32_t oldSelf = LD32(pSelf), oldOther = LD32(pOther);
    ST32(it, oldSelf); ST32(it + 4, oldOther); ST32(it + 8, 0); ST32(it + 12, 0);
    if (gWithHook && gWithHook(hostOf(oldSelf), t)) { ret32(c, 0); return; }
    if (t >= 100000) if (Instance* u = G->findInstance(t)) if (u->alive && u->yy) {
        uint32_t l = unoPide(), g = guestOf(u); ST32(l, 0); ST32(l + 4, g); ST32(it + 8, l); ST32(it + 12, l + 4); ST32(pSelf, g); ST32(pOther, oldSelf); ret32(c, 1); return;
    }
    std::vector<Instance*> v;
    if (t == -1) { Instance* s = hostOf(oldSelf); if (s && s->alive) v.push_back(s); }
    else if (t == -2) { Instance* o = hostOf(oldOther); if (o && o->alive) v.push_back(o); }
    else targets(t, v);
    if (v.empty()) { ret32(c, 0); return; }
    uint32_t n = (uint32_t)v.size(), list = galloc(4 * (n + 1));
    ST32(list, 0);
    for (uint32_t k = 0; k < n; k++) ST32(list + 4 * (n - k), guestOf(v[k]));   // el primero al final: se recorre hacia atras
    ST32(it + 8, list); ST32(it + 12, list + 4 * n);
    ST32(pSelf, LD32(list + 4 * n)); ST32(pOther, oldSelf);
    ret32(c, n);
}
IMPL(E__Z22YYGML_WithIteratorNextP13SWithIteratorPP9CInstanceS3_) {
    uint32_t it = ARG(0), pSelf = ARG(1);
    if (!LD32(it + 8)) { ret32(c, 0); return; }
    for (;;) {
        uint32_t cur = LD32(it + 12) - 4; ST32(it + 12, cur);
        uint32_t g = LD32(cur);
        if (!g) { ret32(c, 0); return; }
        Instance* h = hostOf(g);
        if (h && h->alive) { ST32(pSelf, g); ret32(c, 1); return; }
    }
}
IMPL(E__Z24YYGML_DeleteWithIteratorP13SWithIteratorPP9CInstanceS3_) {
    uint32_t it = ARG(0);
    if (LD32(it + 8)) { unoSuelta(LD32(it + 8)); ST32(it + 8, 0); }
    ST32(ARG(1), LD32(it)); ST32(ARG(2), LD32(it + 4));
    ret32(c, 0);
}

// ------------------------------------------------------------------ llamadas a integradas por indice y a scripts
static Value runScriptFn(int fn, Instance* self, Instance* other, const Value* args, int argc);
// depuracion: YYC_LOGTODO=texto -> registra TODAS las integradas llamadas mientras haya en la pila una funcion traducida cuyo nombre
// contenga ese texto (YYC_LOGN limita cuantas). Para reconstruir que hace una funcion caliente en su caso normal.
static void logTodo(const char* name, const std::vector<Value>& av, const Value& r) {
    static const char* q = getenv("YYC_LOGTODO"); if (!q) return;
    static long n = 0, lim = getenv("YYC_LOGN") ? atol(getenv("YYC_LOGN")) : 2000; if (n >= lim) return;
    static const char* fr = getenv("YYC_LOGFR"); if (fr) { int x = 0, y = 0; std::sscanf(fr, "%d,%d", &x, &y); if (G->frame < x || G->frame > y) return; }   // solo esos fotogramas
    bool in = false; for (int f : gFnStack) if (gFnPlain[f].find(q) != std::string::npos) { in = true; break; }
    if (!in) return;
    n++; std::string o; for (auto& v : av) o += "[" + v.toString() + "] ";
    if (getenv("YYC_LOGPILA")) for (int f : gFnStack) o += "<" + gFnPlain[f]; logf("[todo] %s(%s) -> [%s]%c", name, o.c_str(), r.toString().c_str(), 10);
}
// ---- Ruta rapida de integradas puras muy llamadas (pal_swap_set las llama ~200 veces por personaje y frame). Solo cuando los
// argumentos numericos son reales (tipo 0): entonces toValue() da Value(r) y num() devuelve r, asi que estas expresiones son las mismas
// que las de las integradas del runner (fn_momo.cpp / fn_core.cpp). Cualquier otro caso va por el camino normal. VS_SINRAPIDAS la apaga.
double momoShaderGetUniform(Game& g, const Value& sh, const std::string& name);   // fn_momo.cpp
static bool gSinDirecto = false;   // diagnosticos que anotan cada llamada: por el adaptador generico
typedef bool (*FastLegacy)(uint32_t args, int argc, uint32_t res);
static std::vector<FastLegacy> gFastLegacy;
static inline bool argReal(uint32_t args, int k, double& d) { uint32_t p = LD32(args + 4 * k); if (rkind(p) != K_REAL) return false; d = QD(LD64(p)); return true; }
static bool fastColorRed(uint32_t a, int n, uint32_t res) { double x; if (n != 1 || !argReal(a, 0, x)) return false; fromValue(res, Value((double)((uint32_t)x & 255))); return true; }
static bool fastColorGreen(uint32_t a, int n, uint32_t res) { double x; if (n != 1 || !argReal(a, 0, x)) return false; fromValue(res, Value((double)(((uint32_t)x >> 8) & 255))); return true; }
static bool fastColorBlue(uint32_t a, int n, uint32_t res) { double x; if (n != 1 || !argReal(a, 0, x)) return false; fromValue(res, Value((double)(((uint32_t)x >> 16) & 255))); return true; }
static bool fastListSize(uint32_t a, int n, uint32_t res) {
    double x; if (n != 1 || !argReal(a, 0, x)) return false; int i = (int)x;
    fromValue(res, Value(i >= 0 && i < (int)G->dsLists.size() && G->dsLists[i] ? (double)G->dsLists[i]->size() : 0.0)); return true;
}
static bool fastListFind(uint32_t a, int n, uint32_t res) {
    double x, y; if (n != 2 || !argReal(a, 0, x) || !argReal(a, 1, y)) return false; int i = (int)x, k = (int)y;
    if (i < 0 || i >= (int)G->dsLists.size() || !G->dsLists[i] || k < 0 || k >= (int)G->dsLists[i]->size()) fromValue(res, Value::undef());
    else { const Value& v = (*G->dsLists[i])[k]; if (v.isReal()) rsetReal(res, v.r); else fromValue(res, v); }
    return true;
}
// Consultas de numeros que el juego hace a cientos por paso: directas, sin lista de argumentos
static inline bool sprArg(uint32_t a, int n, const RSprite*& s) { double x; if (n != 1 || !argReal(a, 0, x)) return false; int i = (int)x; s = i >= 0 && i < (int)G->sprites.size() ? &G->sprites[i] : nullptr; return true; }
static bool fastFloor(uint32_t a, int n, uint32_t res) { double x; if (n != 1 || !argReal(a, 0, x)) return false; rsetReal(res, std::floor(x)); return true; }
static bool fastSprW(uint32_t a, int n, uint32_t res) { const RSprite* s; if (!sprArg(a, n, s)) return false; rsetReal(res, s ? s->w : 0); return true; }
static bool fastSprH(uint32_t a, int n, uint32_t res) { const RSprite* s; if (!sprArg(a, n, s)) return false; rsetReal(res, s ? s->h : 0); return true; }
static bool fastSprN(uint32_t a, int n, uint32_t res) { const RSprite* s; if (!sprArg(a, n, s)) return false; rsetReal(res, s ? (double)s->frames.size() : 0); return true; }
bool momoGridTam(int id, int& w, int& h);   // fn_momo.cpp
const Value* momoGridCell(int id, int x, int y);
static bool gridArg(uint32_t a, int n, int& w, int& h) { double x; if (n != 1 || !argReal(a, 0, x)) return false; if (!momoGridTam((int)x, w, h)) w = h = 0; return true; }
static bool fastGridW(uint32_t a, int n, uint32_t res) { int w, h; if (!gridArg(a, n, w, h)) return false; rsetReal(res, w); return true; }
static bool fastGridH(uint32_t a, int n, uint32_t res) { int w, h; if (!gridArg(a, n, w, h)) return false; rsetReal(res, h); return true; }
static bool fastGridGet(uint32_t a, int n, uint32_t res) {
    double g, x, y; if (n != 3 || !argReal(a, 0, g) || !argReal(a, 1, x) || !argReal(a, 2, y)) return false;
    const Value* v = momoGridCell((int)g, (int)x, (int)y); if (v && v->isReal()) rsetReal(res, v->r); else fromValue(res, v ? *v : Value::undef()); return true;
}
static bool fastListAdd(uint32_t a, int n, uint32_t res) {
    double x, v; if (n != 2 || !argReal(a, 0, x) || !argReal(a, 1, v)) return false; int i = (int)x;
    if (i >= 0 && i < (int)G->dsLists.size() && G->dsLists[i]) G->dsLists[i]->push_back(Value(v));
    rsetReal(res, 0); return true;
}
static bool fastListSet(uint32_t a, int n, uint32_t res) {   // solo si el elemento ya existe
    double x, y, v; if (n != 3 || !argReal(a, 0, x) || !argReal(a, 1, y) || !argReal(a, 2, v)) return false; int i = (int)x, k = (int)y;
    if (i < 0 || i >= (int)G->dsLists.size() || !G->dsLists[i] || k < 0 || k >= (int)G->dsLists[i]->size()) return false;
    (*G->dsLists[i])[k] = Value(v); rsetReal(res, 0); return true;
}
static bool fastCharAt(uint32_t a, int n, uint32_t res) {   // string_char_at: misma cuenta de letras que utf8Pos
    double x; if (n != 2 || !argReal(a, 1, x)) return false;
    uint32_t p = LD32(a); if (rkind(p) != K_STRING || !LD32(p)) return false;
    const char* s = (const char*)gmem + LD32(p); int i = Value(x).ival(); size_t b = 0, e = 0;
    if (i >= 1) {
        for (int k = i - 1; s[b] && k > 0; k--) { b++; while (((unsigned char)s[b] & 0xC0) == 0x80) b++; }
        e = b; if (s[e]) { e++; while (((unsigned char)s[e] & 0xC0) == 0x80) e++; }
    }
    uint32_t t = newStr(s + b, e - b); rfree(res); ST32(res, t); ST32(res + 12, K_STRING); return true;
}
static bool fastString(uint32_t a, int n, uint32_t res) { double x; if (n != 1 || !argReal(a, 0, x)) return false; fromValue(res, Value::str(fmtReal(x))); return true; }
static bool fastSetUniformF(uint32_t a, int n, uint32_t res) {
    double d[5]; if (n < 1 || n > 5) return false;
    for (int k = 0; k < n; k++) if (!argReal(a, k, d[k])) return false;
    float v[4] = {0, 0, 0, 0}; int k = std::min(4, n - 1); for (int i = 0; i < k; i++) v[i] = (float)d[1 + i];
    gfx::shaderUniformF((int)d[0], v, k); fromValue(res, Value()); return true;
}
static bool fastGetUniform(uint32_t a, int n, uint32_t res) {
    double sh; if (n != 2 || !argReal(a, 0, sh)) return false;
    uint32_t p = LD32(a + 4); if (rkind(p) != K_STRING) return false;
    fromValue(res, Value(momoShaderGetUniform(*G, Value(sh), rstr(p)))); return true;
}
// ---- Integradas enganchadas por los atajos del juego (atajos_juego.inc) segun quien las llama: el enganche decide si atiende la
// llamada (true, resultado en res) o la deja seguir por el camino normal (false). Solo se registran con los atajos activos.
typedef bool (*LegacyHook)(Instance* self, Instance* other, uint32_t args, int argc, uint32_t res);
static std::vector<LegacyHook> gLegacyHook;
static int hookLegacy(const char* name, LegacyHook h) {
    if (gLegacyHook.size() != gLegacyName.size()) gLegacyHook.assign(gLegacyName.size(), nullptr);
    int m = 0;
    for (size_t id = 0; id < gLegacyName.size(); id++) if (gLegacyName[id] == name && gLegacyScript[id] < 0) { gLegacyHook[id] = h; m++; }
    return m;
}
static void initFastLegacy() {
    gFastLegacy.assign(gLegacyName.size(), nullptr);
    gSinDirecto = getenv("VS_SINRAPIDAS") || getenv("YYC_LOGTODO") || getenv("YYC_LOGFN") || gYycPerf;
    if (gSinDirecto) { logf("[yyc] ruta rapida de integradas desactivada\n"); return; }
    struct { const char* n; FastLegacy f; } t[] = {{"color_get_red", fastColorRed}, {"color_get_green", fastColorGreen}, {"color_get_blue", fastColorBlue},
        {"floor", fastFloor}, {"sprite_get_width", fastSprW}, {"sprite_get_height", fastSprH}, {"sprite_get_number", fastSprN}, {"ds_grid_width", fastGridW},
        {"ds_grid_height", fastGridH}, {"ds_grid_get", fastGridGet}, {"ds_list_add", fastListAdd}, {"ds_list_set", fastListSet}, {"ds_list_size", fastListSize}, {"ds_list_find_value", fastListFind}, {"string", fastString}, {"string_char_at", fastCharAt},
        {"shader_set_uniform_f", fastSetUniformF}, {"shader_get_uniform", fastGetUniform}};
    int m = 0;
    for (size_t id = 0; id < gLegacyName.size(); id++) for (auto& e : t)
        if (gLegacyName[id] == e.n && gLegacyScript[id] < 0) { gFastLegacy[id] = e.f; m++; }
    logf("[yyc] ruta rapida de integradas: %d\n", m);
}
static void legacy(CPU* c, bool script) {
    uint32_t gs = ARG(0), go = ARG(1), res = ARG(2); int argc = (int)ARG(3), id = (int)ARG(4); uint32_t args = ARG(5);
    if (!script && id >= 0 && id < (int)gFastLegacy.size() && gFastLegacy[id] && gFastLegacy[id](args, argc, res)) { ret32(c, res); return; }   // consultas: no dependen de quien llama
    Instance* self = hostOf(gs); Instance* other = hostOf(go);
    // funciones que leen arrays del invitado directamente
    static std::vector<char> arrFn;   // 1 si la integrada es array_length_*/array_height_* (precalculado: antes se comparaba el nombre en cada llamada)
    if (arrFn.size() != gLegacyName.size()) { arrFn.assign(gLegacyName.size(), 0); for (size_t k = 0; k < gLegacyName.size(); k++) arrFn[k] = gLegacyName[k].rfind("array_length_", 0) == 0 || gLegacyName[k] == "array_height_2d"; }
    if (!script && id >= 0 && id < (int)gLegacyName.size() && argc >= 1 && arrFn[id]) {
        uint32_t v = LD32(args); double n = 0;
        if (rkind(v) == K_ARRAY && LD32(v)) {
            uint32_t a = LD32(v), nr = LD32(a + 12);
            if (gLegacyName[id] == "array_length_1d") n = nr ? LD32(LD32(a + 4)) : 0;
            else if (gLegacyName[id] == "array_height_2d") n = nr;
            else if (gLegacyName[id] == "array_length_2d") { int r = argc > 1 ? (int)rreal(LD32(args + 4)) : 0; n = r >= 0 && (uint32_t)r < nr ? LD32(LD32(a + 4) + 8 * r) : 0; }
        }
        rsetReal(res, n); ret32(c, res); return;
    }
    if (!script && id >= 0 && id < (int)gLegacyHook.size() && gLegacyHook[id] && gLegacyHook[id](self, other, args, argc, res)) { ret32(c, res); return; }
    static std::vector<Value> pool[64]; static int lvl = 0; struct L { int& l; L(int& x) : l(x) { l++; } ~L() { l--; } } lg(lvl);
    std::vector<Value>& av = pool[lvl & 63]; av.clear(); for (int k = 0; k < argc; k++) av.push_back(toValue(LD32(args + 4 * k)));
    Value r;
    if (script) {
        if (id >= 0 && id < (int)G->d.scripts.size() && G->d.scripts[id].code >= YYC_CODE_BASE)
            r = runScriptFn(G->d.scripts[id].code - YYC_CODE_BASE, self, other, av.data(), argc);
        else warn1("script por indice no traducido: " + std::to_string(id));
    } else if (id >= 0 && id < (int)gLegacyName.size()) {
        if (gLegacyScript[id] >= 0) r = runScriptFn(gLegacyScript[id], self, other, av.data(), argc);
        else { noteCall(gLegacyName[id].c_str()); gCtx.push_back({self, other}); r = callBuiltin(gLegacyName[id].c_str(), gLegacyFn[id], self, other, av); gCtx.pop_back(); logTodo(gLegacyName[id].c_str(), av, r);
            static const char* lf = getenv("YYC_LOGFN"); static int nl = 0;
            static const char* lu = getenv("YYC_LOGUNDEF");
            if (lf && (gLegacyName[id] == lf || (strchr(lf, ',') && strstr((std::string(",") + lf + ",").c_str(), ("," + gLegacyName[id] + ",").c_str()))) && (!lu || r.isUndef()) && nl++ < (getenv("YYC_LOGN") ? atoi(getenv("YYC_LOGN")) : 40)) { std::string o; for (auto& v : av) o += "[" + v.toString() + "] "; std::string ch; for (int f : gFnStack) ch += " > " + gFnPlain[f]; logf("[logfn] %s(%s) -> [%s] en%s", gLegacyName[id].c_str(), o.c_str(), r.toString().c_str(), ch.c_str()); logf("%c", 10); } }
    } else warn1("funcion integrada con indice desconocido " + std::to_string(id));
    fromValue(res, r);   // 1.4.1657: YYGML_CallLegacyFunction empieza con FREE_RValue(resultado)
    ret32(c, res);
}
IMPL(E__Z24YYGML_CallLegacyFunctionP9CInstanceS0_R8YYRValueiiPPS1_) { legacy(c, false); }
IMPL(E__Z24YYGML_CallScriptFunctionP9CInstanceS0_R8YYRValueiiPPS1_) { legacy(c, true); }

// ------------------------------------------------------------------ adaptadores genericos YYGML_* -> integradas del runner
static void yyg(CPU* c, const char* gname, const char* sig, char ret, BuiltinFn& fn, int& tried) {
    if (!tried) { fn = findBuiltin(gname); tried = 1; if (!fn) warn1(std::string("falta la funcion integrada ") + gname); }
    uint32_t off = c->r[4] + 4, sret = 0, res = 0;
    if (ret == 't') { sret = LD32(off); off += 4; }
    Instance* self = curSelf(); Instance* other = curOther();
    static std::vector<Value> pool[64]; static int lvl = 0; struct L { int& l; L(int& x) : l(x) { l++; } ~L() { l--; } } lg(lvl);
    std::vector<Value>& av = pool[lvl & 63]; av.clear(); int argc = 0;
    for (const char* p = sig; *p; p++) {
        switch (*p) {
        case 'S': self = hostOf(LD32(off)); off += 4; break;
        case 'O': other = hostOf(LD32(off)); off += 4; break;
        case 'i': av.push_back(Value((double)(int32_t)LD32(off))); off += 4; break;
        case 'u': av.push_back(Value((double)LD32(off))); off += 4; break;
        case 'b': av.push_back(Value((LD32(off) & 0xff) ? 1.0 : 0.0)); off += 4; break;
        case 'f': av.push_back(Value((double)BF(LD32(off)))); off += 4; break;
        case 'd': av.push_back(Value(QD(LD64(off)))); off += 8; break;
        case 'r': av.push_back(toValue(LD32(off))); off += 4; break;
        case 's': av.push_back(Value::str(gstr(LD32(off)))); off += 4; break;
        case 'R': res = LD32(off); off += 4; break;
        case 'n': argc = (int)LD32(off); off += 4; break;
        case 'a': { uint32_t a = LD32(off); off += 4; for (int k = 0; k < argc; k++) av.push_back(toValue(LD32(a + 4 * k))); break; }
        default: break;
        }
    }
    noteCall(gname);
    { static const char* lf = getenv("YYC_LOGFN"); static int nl = 0;
      static const char* lo = getenv("YYC_LOGOBJ");
      bool objOk = !lo || (self && self->obj >= 0 && G->d.objects[self->obj].name == lo);
      static int lmax = getenv("YYC_LOGN") ? atoi(getenv("YYC_LOGN")) : 30; static int lskip = getenv("YYC_LOGSKIP") ? atoi(getenv("YYC_LOGSKIP")) : 0;
      if (lf && (!strcmp(lf, gname) || (strchr(lf, ',') && strstr((std::string(",") + lf + ",").c_str(), (std::string(",") + gname + ",").c_str()))) && objOk && lskip-- <= 0 && nl++ < lmax) { std::string o; for (auto& v : av) o += v.toString() + " "; logf("[logfn] %s(%s) self=%d obj=%s", gname, o.c_str(), self ? self->id : -1, self && self->obj >= 0 ? G->d.objects[self->obj].name.c_str() : "-"); logf("%c", 10); } }
    gCtx.push_back({self, other});
    Value r = callBuiltin(gname, fn, self, other, av);
    logTodo(gname, av, r);
    gCtx.pop_back();
    switch (ret) {
    case 'x': retD(c, r.num()); break;
    case 'q': outValue(res, r); ret32(c, res); break;
    case 't': chk(sret, 16); ST128(sret, kCero); ST32(sret + 12, K_UNDEF); fromValue(sret, r); retSret(c, sret); break;
    case 'i': ret32(c, (uint32_t)(int32_t)r.num()); break;
    case 'p': { static uint32_t ring[64]; static int k = 0; uint32_t& t = ring[k++ & 63]; if (!t) { t = galloc(16); ST32(t + 12, K_UNDEF); } fromValue(t, r); ret32(c, t); break; }
    default: ret32(c, 0); break;
    }
}
#define YYG(sym, gname, sig, ret) IMPL(sym) { static BuiltinFn f; static int t; yyg(c, gname, sig, ret, f, t); }
// Ruta rapida de YYGML_ds_grid_get(int, int, int) -> RValue*: lo mismo que el adaptador generico ('p': anillo de 64 RValue del
// invitado) sin vector de argumentos ni llamada por nombre. Al entrar en cada sala el juego recorre el mapa con ~10 700 llamadas
// (75 ms en la Vita con el adaptador).
IMPL(E__Z9YYGML_absd) { retD(c, std::fabs(D_AT(0))); }
IMPL(E__Z9YYGML_ordPKc) {
    uint32_t p = ARG(0), r = 0;
    if (p) { const uint8_t* t = gmem + p; r = t[0]; if (r & 0x80) r = (r & 0x20) ? ((r << 12) | ((t[1] & 63) << 6) | (t[2] & 63)) & 0xffff : ((r & 31) << 6) | (t[1] & 63); }
    ret32(c, r);
}
const Value* momoGridCell(int id, int x, int y);   // fn_momo.cpp
IMPL(E__Z17YYGML_ds_grid_getiii) {
    static uint32_t ring[64]; static int k = 0; uint32_t& t = ring[k++ & 63]; if (!t) { t = galloc(16); ST32(t + 12, K_UNDEF); }
    const Value* v = momoGridCell((int32_t)ARG(0), (int32_t)ARG(1), (int32_t)ARG(2));
    if (v) fromValue(t, *v); else fromValue(t, Value::undef());
    ret32(c, t);
}
void drawSpriteDirecto(Game& g, int spr, int sub, float x, float y, float xs, float ys, float rot, uint32_t col, float alpha);   // fn_draw.cpp

static bool spriteDirecto(CPU* c) {
    if (gSinDirecto) return false;
    int sub = (int)ARG(2); if (sub < 0) { Instance* i = hostOf(ARG(0)); if (i) sub = (int)std::floor(i->image_index); }
    drawSpriteDirecto(*G, (int)ARG(1), sub, BF(ARG(3)), BF(ARG(4)), BF(ARG(5)), BF(ARG(6)), BF(ARG(7)), ARG(8) & 0xFFFFFF, BF(ARG(9)));
    ret32(c, 0); return true;
}
IMPLR(E__Z21YYGML_draw_sprite_extP9CInstanceiifffffif, spriteDirecto) { static BuiltinFn f; static int t; yyg(c, "draw_sprite_ext", "Siifffffif", 'v', f, t); }
#include "yyc_gml.inc"
#undef YYG
// al arrancar: integradas de llamada directa (YYGML_*) que el runner no tiene (si no, solo se avisaba la primera vez que se usaban)
static void checkYYG() {
    static const char* nm[] = {
#define YYG(sym, name, sig, ret) name,
#include "yyc_gml.inc"
#undef YYG
    };
    for (const char* n : nm) if (!findBuiltin(n)) logf("[yyc] falta la funcion integrada (directa) %s%c", n, 10);
}

// funciones del motor que no estan en la tabla generada
// YYStrBuilder {char* datos, capacidad, longitud}: datos de YYAlloc, los libera el codigo con YYFree
static void sbAdd(uint32_t sb, const char* s, uint32_t n) {
    {
        uint32_t cap = LD32(sb + 4), len = LD32(sb + 8);
        if ((int)cap - 1 - (int)len < (int)n + 1) {
            uint32_t nc = cap ? cap * 3 / 2 : (n + 1) * 3 / 2;
            if (nc < (len + n + 1) * 3 / 2) nc = (len + n + 1) * 3 / 2;
            uint32_t nb = galloc(nc), ob = LD32(sb);
            if (ob && cap) { memcpy(gmem + nb, gmem + ob, cap); gfree(ob); }
            ST32(sb, nb); ST32(sb + 4, nc);
        }
        memcpy(gmem + LD32(sb) + len, s, n + 1);
        ST32(sb + 8, len + n);
    }
}
IMPL(E__ZN12YYStrBuilderlsEPKc) { uint32_t s = ARG(1); if (s) sbAdd(ARG(0), (const char*)gmem + s, (uint32_t)strlen((const char*)gmem + s)); ret32(c, ARG(0)); }
IMPL(E__ZN12YYStrBuilderlsERK8YYRValue) { std::string t = rstr(ARG(1)); sbAdd(ARG(0), t.c_str(), (uint32_t)t.size()); ret32(c, ARG(0)); }
// extensiones (Steam, Twitch...)
static std::unordered_set<std::string> gExtTxt;   // las que devuelven texto
IMPL(E__Z27YYGML_CallExtensionFunctionP9CInstanceS0_R8YYRValueiiPPS1_) {
    uint32_t res = ARG(2), args = ARG(5); int argc = (int)ARG(3), id = (int)ARG(4);
    const char* nm = id >= 0 && id < (int)gLegacyName.size() ? gLegacyName[id].c_str() : "extension?";   // el numero sale de g_FUNC_*, que rellena este runner: es su indice, no el de EXTN
    std::vector<Value> av; for (int k = 0; k < argc; k++) av.push_back(toValue(LD32(args + 4 * k)));
    noteCall(nm); BuiltinFn f = id >= 0 && id < (int)gLegacyFn.size() ? gLegacyFn[id] : nullptr;
    if (!f) { warn1("extension " + std::to_string(id) + " " + nm + ": sin equivalente"); outValue(res, gExtTxt.count(nm) ? Value::str("") : Value(0.0)); }
    else outValue(res, callBuiltin(nm, f, hostOf(ARG(0)), hostOf(ARG(1)), av));
    ret32(c, res);
}

// ------------------------------------------------------------------ ejecutar eventos y scripts
static Value runScriptFn(int fn, Instance* self, Instance* other, const Value* args, int argc) {
    uint32_t res = galloc(16); ST32(res + 12, K_UNDEF);
    uint32_t arr = galloc(4 * (argc + 1));
    for (int k = 0; k < argc; k++) { uint32_t a = galloc(16); ST32(a + 12, K_UNDEF); fromValue(a, args[k]); ST32(arr + 4 * k, a); }
    gCtx.push_back({self, other});
    uint32_t a[5] = {guestOf(self), guestOf(other ? other : self), res, (uint32_t)argc, arr};
    runFn(fn, a, 5);
    gCtx.pop_back();
    Value r = toValue(res);
    for (int k = 0; k < argc; k++) { uint32_t p = LD32(arr + 4 * k); rfree(p); gfree(p); }
    gfree(arr); rfree(res); gfree(res);
    return r;
}
static void dumpSlots(Instance* i, int fn) {   // diagnostico: YYC_SLOTS=objeto:casilla,casilla,... (en su Step)
    static const char* e = getenv("YYC_SLOTS"); if (!e || !i || i->obj < 0) return;
    std::string sp = e, on = sp.substr(0, sp.find(':')); if (G->d.objects[i->obj].name != on || gFnPlain[fn].find("_Step_") == std::string::npos) return;
    std::string o; size_t p = sp.find(':') + 1;
    while (p < sp.size()) { size_t q = sp.find(',', p); if (q == std::string::npos) q = sp.size(); int k = atoi(sp.c_str() + p);
        uint32_t a = varRef(guestOf(i), k); o += std::to_string(k) + "=" + toValue(a).toString() + " "; p = q + 1; }
    logf("[casillas] f%d x=%.2f y=%.2f %s", G->frame, i->x, i->y, o.c_str()); logf("%c", 10);
}
// ---- Atajos nativos (docs/RUTA_MIXTA.md): funciones traducidas muy calientes reescritas en C con las MISMAS operaciones y llamadas
// a las mismas integradas del runner, sin la emulacion x86. Si algo no es como se espera (tipos), devuelven false y corre la traducida.
// Se desactivan con VS_SINATAJOS (PC) o save/sinatajos (Vita) para comparar.
bool gYycSinAtajos = false;
bool gYycSinGolpes = false;   // modo pruebas (sin usar todavia en Fighties)
static void pfScrDump(double) {}
static std::unordered_map<std::string, int> gUserVarSlot;   // nombre de variable de usuario -> casilla
typedef bool (*NativeFn)(Instance* self, Instance* other);
static std::vector<NativeFn> gNative;
// globales del juego por casilla (herramientas de prueba). Las globales tienen su propia numeracion de casillas (no la de g_Vars):
// en Momodora, saveGame guarda "hp" = global[0] y "maxhp" = global[10].
bool yycGlobalGet(int slot, double& v) {
    if (!gGlobalBlk || slot < 0) return false;
    uint32_t s = varRef(gGlobalBlk, (uint32_t)slot); uint32_t k = rkind(s);
    if (k != K_REAL && k != K_INT32 && k != K_INT64 && k != K_BOOL) return false;
    v = rreal(s); return true;
}
bool yycGlobalSet(int slot, double v) { if (!gGlobalBlk || slot < 0) return false; rsetReal(varRef(gGlobalBlk, (uint32_t)slot), v); return true; }
struct AtajoDef { const char* name; NativeFn f; int obj; const char* objName; };
double spriteRadio(const Game& g, int spr); void drawSpriteFrameRapido(Game& g, int spr, double sub, double x, double y, double xs, double ys, double rot, uint32_t col, double alpha); void geomTouchObj(int obj); extern uint64_t gGeomEpoch;   // fn_draw.cpp, runtime.cpp
#if !defined(FV_PUBLICO) && __has_include("atajos_juego.inc")
#include "atajos_juego.inc"   // atajos de eventos del juego: derivado del juego, solo uso personal (no esta en el repositorio)
#else
static const AtajoDef* const kAtajosJuego = nullptr; static const int kNumAtajosJuego = 0; static void initAtajosJuego() {}
int (*gPasoLote(int))(Instance*) { return nullptr; }
#endif
static void initNative() {
    gNative.assign(XL_N, nullptr);
    if (getenv("VS_SINATAJOS")) gYycSinAtajos = true;
    if (gYycSinAtajos) { logf("[yyc] atajos nativos desactivados\n"); return; }
    initAtajosJuego();
    int n = 0;
    for (int k = 0; k < kNumAtajosJuego; k++) { const AtajoDef& t = kAtajosJuego[k];
        auto it = gFnByName.find(t.name);
        if (it == gFnByName.end()) continue;
        if (const char* q = getenv("VS_SINATAJO")) if (strstr(t.name, q)) { logf("[yyc] atajo %s desactivado\n", t.name); continue; }   // comparar uno a uno
        if (t.obj >= 0 && (t.obj >= (int)G->d.objects.size() || G->d.objects[t.obj].name != t.objName)) { logf("[yyc] atajo %s: objeto %d no es %s, sin atajo\n", t.name, t.obj, t.objName); continue; }
        gNative[it->second] = t.f; n++;
    }
    logf("[yyc] atajos nativos activos: %d\n", n);
}

Value yycCall(Game&, int fn, Ctx& ctx, Value* args, int argc) {
    if (fn < 0 || fn >= XL_N) return Value();
    dumpSlots(ctx.self, fn);
    {   // M4 (docs/M4_HUELLA.md): YYC_HUELLA=gml_Object_oPlayer_Step_1 -> estado de la instancia al entrar, como el original
        static int hf = -2; static long hn = 0;
        if (hf == -2) { hf = -1; if (const char* e = getenv("YYC_HUELLA")) for (int i = 0; i < XL_N; i++) if (!gFnPlain.empty() && gFnPlain[i] == e) hf = i; }
        static int fMain = -2; static long nMain = -1;   // frames contados como en el trazador del original: llamadas a oMain_Step_0
        if (fMain == -2) { fMain = -1; if (hf >= 0) for (int i = 0; i < XL_N; i++) if (gFnPlain[i] == "gml_Object_oMain_Step_0") fMain = i; }
        if (hf >= 0 && fn == fMain) nMain++;
        if (hf >= 0 && gFnPlain[fn].compare(0, 9, "gml_Room_") == 0) logf("[marca] %s en el frame %ld%c", gFnPlain[fn].c_str(), nMain, 10);
        if (hf >= 0 && fn == hf && hn == 0) logf("[marca] primer Begin Step de oPlayer en el frame %ld%c", nMain, 10);
        if (fn == hf && ctx.self) { Instance* i = ctx.self;
            logf("[huella] %ld x %.9g y %.9g spr %d img %.9g hsp %.9g vsp %.9g sala %d id %d f %ld\n", hn++, i->x, i->y, i->sprite, i->image_index, i->hspeed, i->vspeed, G->room, i->id, nMain);
            std::string o = "[vars] " + std::to_string(hn - 1);   // variables de usuario (casilla=valor), como el volcado del original
            for (size_t k = 0; k < slotEnd(i); k++) { uint32_t a = slotPeek(i, (uint32_t)k); if (!a) continue;
                uint32_t kd = LD32(a + 12) & 0xffffff; char b[96];
                if (kd == 0) snprintf(b, sizeof b, " %zu=%.17g", k, QD(LD64(a)));
                else if (kd == 7 || kd == 13) snprintf(b, sizeof b, " %zu=%d", k, (int)LD32(a));
                else if (kd == 10) snprintf(b, sizeof b, " %zu=%lld", k, (long long)LD64(a));
                else if (kd == 1) { uint32_t r = LD32(a); std::string t = r && LD32(r) ? gstr(LD32(r)).substr(0, 24) : std::string();
                    for (auto& ch : t) if (ch == ' ' || ch < 32) ch = '_'; snprintf(b, sizeof b, " %zu=s:%s", k, t.c_str()); }
                else if (kd == 2) snprintf(b, sizeof b, " %zu=A", k);
                else continue;
                o += b; }
            logf("%s%c", o.c_str(), 10); }
    }
    if (gFnKind[fn] == 's') return runScriptFn(fn, ctx.self, ctx.other, args, argc);
    if ((size_t)fn < gNative.size() && gNative[fn]) {
        double t0 = gYycPerf ? nowUs() : 0; bool hecho = gNative[fn](ctx.self, ctx.other);
        if (hecho && gYycPerf) { double dt = nowUs() - t0; gPfEvent += dt; auto& e = gPfEvFn[fn]; e.first += dt; e.second++; }   // los atajos tambien salen en el perfil
        if (hecho) return Value();
    }
    gCtx.push_back({ctx.self, ctx.other});
    uint32_t a[2] = {guestOf(ctx.self), guestOf(ctx.other ? ctx.other : ctx.self)};
    runFn(fn, a, 2);
    gCtx.pop_back();
    return Value();
}

// Muestreo desde otro hilo: pila de llamadas del juego (marcos x86 guardados en la memoria del invitado) y funcion de la capa en curso.
// Sin coste para el hilo principal. Lee sin candados: una muestra a medias se descarta sola (direccion que no es de ninguna funcion).
static int fnDe(uint32_t dir) { if (dir < XL_ADDR[0]) return -1; return (int)(std::upper_bound(XL_ADDR, XL_ADDR + XL_N, dir) - XL_ADDR) - 1; }
int yycMuestra(int* pila, int max, const char** capa) {
    *capa = gImp; int d = gDepth; if (d <= 0 || d > 48) return 0;
    const CPU& c = gCpu[d - 1]; uint32_t sp = c.r[4], bp = c.r[5]; int n = 0;
    if (sp < 0x1000 || sp >= STACKTOP) return 0;
    if (**capa) { int f = fnDe(*(const uint32_t*)(gmem + (sp & ~3u))); if (f >= 0) pila[n++] = f; }
    while (n < max && bp > 0x1000 && bp < STACKTOP - 8 && !(bp & 3)) {
        uint32_t ret = *(const uint32_t*)(gmem + bp + 4), nb = *(const uint32_t*)(gmem + bp); int f = fnDe(ret);
        if (f < 0 || f >= XL_N) break;
        pila[n++] = f; if (nb <= bp) break; bp = nb;
    }
    return n;
}
const char* yycFnNombre(int f) { return f >= 0 && f < (int)gFnPlain.size() ? gFnPlain[f].c_str() : "?"; }
int yycFnNum() { return XL_N; }

// ------------------------------------------------------------------ arranque
static std::string plainName(const char* mangled) {   // __Z29gml_Object_x_Step_0P9CInstanceS0_ -> gml_Object_x_Step_0
    const char* p = mangled;
    if (!strncmp(p, "__GLOBAL__sub_I_", 16)) return std::string("ctor:") + (p + 16);
    if (strncmp(p, "__Z", 3)) return p;
    p += 3; int n = 0; while (*p >= '0' && *p <= '9') n = n * 10 + (*p++ - '0');
    return std::string(p, std::min<size_t>(n, strlen(p)));
}
// Carga la imagen Mach-O leyendo cada segmento directamente en la memoria del invitado (sin copiar el archivo entero:
// en la Vita la memoria es justa) y busca solo los simbolos que hacen falta.
static bool loadImage(const std::string& path, std::unordered_map<std::string, uint32_t>& syms, std::string& err) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { err = "no se puede abrir el ejecutable de Mac: " + path; return false; }
    std::vector<uint8_t> h(65536);
    size_t hn = std::fread(h.data(), 1, h.size(), f);
    auto u32 = [&](size_t o) { uint32_t v = 0; if (o + 4 <= hn) memcpy(&v, &h[o], 4); return v; };
    if (u32(0) != 0xFEEDFACEu) { std::fclose(f); err = "no es un Mach-O i386"; return false; }
    gmem = (uint8_t*)calloc(1, WSIZE);
    if (!gmem) { std::fclose(f); err = "sin memoria para el invitado (32 MiB)"; return false; }
    uint32_t ncmds = u32(16), o = 28, symoff = 0, nsyms = 0, stroff = 0, strsize = 0;
    for (uint32_t k = 0; k < ncmds && o + 8 <= hn; k++) {
        uint32_t cmd = u32(o), sz = u32(o + 4);
        if (cmd == 1) {
            uint32_t va = u32(o + 24), vs = u32(o + 28), fo = u32(o + 32), fs = u32(o + 36);
            if (memcmp(&h[o + 8], "__LINKEDIT", 10) && va + vs <= (ARENA > WRITABLE ? ARENA : WEND) && fs) {
                if (ARENA < WRITABLE && va < STACKTOP) { uint32_t q = STACKTOP + 0x1000 - va; va += q; fo += q; fs -= q; }   // Vita: el codigo x86 no se lee; su hueco es el monton
                std::fseek(f, fo, SEEK_SET); if (std::fread(gmem + va, 1, fs, f) != fs) { std::fclose(f); err = "lectura incompleta"; return false; } }
        } else if (cmd == 2) { symoff = u32(o + 8); nsyms = u32(o + 12); stroff = u32(o + 16); strsize = u32(o + 20); }
        o += sz;
    }
    if (nsyms) {
        std::vector<uint8_t> st((size_t)nsyms * 12), str(strsize + 1, 0);
        std::fseek(f, symoff, SEEK_SET); size_t r1 = std::fread(st.data(), 1, st.size(), f);
        std::fseek(f, stroff, SEEK_SET); size_t r2 = std::fread(str.data(), 1, strsize, f);
        (void)r1; (void)r2;
        static const char* want[] = {"_g_pGlobal", "_g_Vars", "_g_Funcs", "_g_nInstanceVariables", "_g_nGlobalVariables", "_g_GMLMathEpsilon", nullptr};
        for (uint32_t i = 0; i < nsyms; i++) {
            uint32_t sx, val; memcpy(&sx, &st[12 * i], 4); uint8_t ty = st[12 * i + 4]; memcpy(&val, &st[12 * i + 8], 4);
            if ((ty & 0xE0) || (ty & 0x0E) != 0x0E || sx >= strsize) continue;
            const char* nm = (const char*)&str[sx];
            for (int w = 0; want[w]; w++) if (!strcmp(nm, want[w])) syms[nm] = val;
        }
    }
    std::fclose(f);
    return true;
}
static const char* kEvName[] = {"Create", "Destroy", "Alarm", "Step", "Collision", "Keyboard", "Mouse", "Other", "Draw", "KeyPress", "KeyRelease", "Trigger"};

static void onCrash(int sig) {
    std::string chain;
    for (int f : gFnStack) { if (!chain.empty()) chain += " > "; chain += gFnPlain.empty() ? XL_NAME[f] : gFnPlain[f]; }
    std::string last; for (int k = 0; k < 16; k++) { const char* n = gLast[(gLastN + k) % 16]; if (n) { last += n; last += " "; } }
    logf("[yyc] CAIDA (senal %d) en %s; ultimas llamadas: %s\n", sig, chain.c_str(), last.c_str());
    std::fprintf(stderr, "[yyc] CAIDA (senal %d) en %s; ultimas llamadas: %s\n", sig, chain.c_str(), last.c_str());
    std::_Exit(3);
}
extern bool gMomoDraw;   // fn_draw.cpp
extern int gWinW, gWinH;
static const char* gImpName() { return gImp; }
static const char* gLastName() { const char* n = gLast[(gLastN + 15) % 16]; return n ? n : ""; }
bool yycOn() { return gOn; }
bool yycInit(Game& g, std::string& err) {
    G = &g;
    std::signal(SIGSEGV, onCrash);
    if (getenv("YYC_PERFIL")) gYycPerf = true;
    if (getenv("YYC_PERFIL_CAPA")) gYycPerf = gYycPerfCapa = true;
    if (getenv("YYC_CUENTA")) { gCountOn = true; std::atexit(dumpCounts); }
    std::unordered_map<std::string, uint32_t> syms;
    if (!loadImage(gYycExe, syms, err)) return false;
    for (const char* s : {"_g_pGlobal", "_g_Vars", "_g_Funcs", "_g_nInstanceVariables", "_g_nGlobalVariables", "_g_GMLMathEpsilon"}) if (!syms.count(s)) { err = std::string("simbolo no encontrado: ") + s; return false; }
    gNInst = LD32(syms["_g_nInstanceVariables"]); gNGlob = LD32(syms["_g_nGlobalVariables"]); kEps = QD(LD64(syms["_g_GMLMathEpsilon"]));
    logf("[yyc] variables: %u por instancia, %u globales; margen %g\n", gNInst, gNGlob, kEps);
    if (!gNInst || gNInst > 20000) { err = "numero de variables no valido"; return false; }
    varInit(); gOrphan = galloc(16); ST32(gOrphan, varTable(-1));
    gGlobalBlk = galloc(16); ST32(gGlobalBlk, galloc(16 * (gNGlob + 1))); ST32(gGlobalBlk + 4, 0xFFFFFFFBu);
    ST32(syms["_g_pGlobal"], gGlobalBlk);
    gZeroRV = galloc(16); ST32(gZeroRV + 12, K_REAL);
    // nombres de las funciones traducidas
    gFnPlain.resize(XL_N); gFnKind.resize(XL_N);
    for (int i = 0; i < XL_N; i++) {
        gFnPlain[i] = plainName(XL_NAME[i]);
        gFnKind[i] = gFnPlain[i].rfind("ctor:", 0) == 0 ? 'c' : gFnPlain[i].rfind("gml_Script_", 0) == 0 ? 's' : 'e';
        gFnByName[gFnPlain[i]] = i;
    }
    // variables: integradas por su numero de registro, propias por casilla (las fija el compilador)
    std::unordered_map<std::string, int> yyb;
    for (int i = 0; kYYBuiltins[i]; i++) yyb[kYYBuiltins[i]] = i;
    gBvOfYY.assign(yyb.size(), 0);
    int nsup = 0;
    for (int i = 0; kYYBuiltins[i]; i++) { gBvOfYY[i] = builtinVarByName(kYYBuiltins[i]); nsup += gBvOfYY[i] != 0; if (!strcmp(kYYBuiltins[i], "application_surface")) gYYAppSurf = i; }
    int nv = 0, k = 0;
    for (uint32_t p = syms["_g_Vars"]; LD32(p); p += 4, nv++) {
        uint32_t s = LD32(p); std::string n = gstr(LD32(s));
        auto it = yyb.find(n);
        if (it == yyb.end()) gUserVarSlot[n] = k;
        if (it == yyb.end()) { static FILE* fn = getenv("YYC_NOMBRES") ? fopen(getenv("YYC_NOMBRES"), "w") : nullptr; if (fn) fprintf(fn, "%d %s\n", k, n.c_str()); }
        ST32(s + 4, it != yyb.end() ? (uint32_t)it->second : (uint32_t)(100000 + k++));
    }
    // funciones integradas por indice (g_FUNC_*): se resuelven en el runner o en un script traducido
    int nf = 0, nfOk = 0;
    for (uint32_t p = syms["_g_Funcs"]; LD32(p); p += 4, nf++) {
        uint32_t s = LD32(p); std::string n = gstr(LD32(s));
        ST32(s + 4, (uint32_t)nf);
        gLegacyName.push_back(n); gLegacyFn.push_back(findBuiltin(n));
        auto it = gFnByName.find("gml_Script_" + n);
        gLegacyScript.push_back(it != gFnByName.end() ? it->second : -1);
        if (gLegacyFn.back() || gLegacyScript.back() >= 0) nfOk++; else if (n.rfind("array_", 0) != 0) logf("[yyc] falta la funcion integrada %s\n", n.c_str());   // array_length_* y array_height_* se resuelven aparte (arrFn)
    }
    logf("[yyc] imagen cargada; funciones traducidas %d; variables integradas YYC %d (en el runner %d); g_Vars %d; g_Funcs %d (resueltas %d)\n",
         XL_N, (int)yyb.size(), nsup, nv, nf, nfOk);
    checkYYG();
    if (FILE* fe = fopen((g.dataDir + "/ext.tsv").c_str(), "r")) { int id, rt; char nm[128]; while (fscanf(fe, "%d %d %127s", &id, &rt, nm) == 3) if (rt == 1) gExtTxt.insert(nm); fclose(fe); }
    gOn = true;
    gMomoDraw = true;
    gWinW = 960; gWinH = 544;   // la ventana del juego es la pantalla de la Vita, sin estirar
    {   // application_surface: tamano del puerto de la primera vista de la primera sala (GMS 1.4)
        const Room& r0 = g.d.rooms[g.d.roomOrder[0]];
        g.appW = r0.w; g.appH = r0.h;
        for (auto& v : r0.views) if (v.enabled) break;
        g.appW = 960; g.appH = 540;   // Fighties: mitad exacta de su vista de 1920x1080 (pixeles nitidos)
        logf("[yyc] application_surface %dx%d", g.appW, g.appH); logf("%c", 10);
    }
    // constructores estaticos de la logica (constantes)
    int nc = 0;
    for (int i = 0; i < XL_N; i++) if (gFnKind[i] == 'c') { runFn(i, nullptr, 0); nc++; }
    // eventos de objeto, scripts, codigo de creacion de salas
    int ne = 0, neMiss = 0;
    for (auto& o : g.d.objects)
        for (auto& e : o.events) {
            std::string n = "gml_Object_" + o.name + "_" + (e.type >= 0 && e.type < 12 ? kEvName[e.type] : "?") + "_" + std::to_string(e.sub);
            auto it = gFnByName.find(n);
            if (it != gFnByName.end()) { e.code = YYC_CODE_BASE + it->second; ne++; } else { neMiss++; logf("[yyc] evento sin funcion: %s\n", n.c_str()); }
        }
    int ns = 0;
    for (auto& s : g.d.scripts) {
        auto it = gFnByName.find("gml_Script_" + s.name);
        if (it != gFnByName.end()) { s.code = YYC_CODE_BASE + it->second; ns++; }
    }
    // GMS numera las instancias nuevas despues del mayor id colocado en las salas (si no, chocan con las de sala)
    {   // ids de instancias nuevas: como GMS 1.4, a partir de GEN8.LastObj (el original da LastObj + 1 a la primera; medido en M4).
        // Si no esta game.ios (Vita), id mas alto de las salas + 1, que en Momodora es justo LastObj (106080 + 1 = 106081).
        uint32_t mx = 100000; for (auto& r : g.d.rooms) for (auto& ri : r.insts) mx = std::max(mx, ri.id);
        uint32_t last = mx + 1;
        std::string ios = gYycExe.substr(0, gYycExe.find_last_of("/\\") + 1) + "../Resources/game.ios";
        if (FILE* f = fopen(ios.c_str(), "rb")) {
            uint8_t h[8]; long p = 8;
            while (fseek(f, p, SEEK_SET) == 0 && fread(h, 1, 8, f) == 8) {
                uint32_t n; memcpy(&n, h + 4, 4);
                if (!memcmp(h, "GEN8", 4)) { uint8_t d[20]; if (fread(d, 1, 20, f) == 20) memcpy(&last, d + 12, 4); break; }
                p += 8 + (long)n;
            }
            fclose(f);
        }
        if ((int)last > g.nextId) g.nextId = (int)last;
        logf("[yyc] ids de instancias nuevas desde %u (id mas alto de sala %u)\n", last + 1, mx);
    }
    int nr = 0, nri = 0;
    for (auto& r : g.d.rooms) {
        auto it = gFnByName.find("gml_Room_" + r.name + "_Create");
        if (it != gFnByName.end()) { r.code = YYC_CODE_BASE + it->second; nr++; }
        for (auto& ri : r.insts) {
            if (ri.code < 0) continue;
            auto jt = gFnByName.find("gml_RoomCC_" + r.name + "_" + std::to_string(ri.code) + "_Create");
            if (jt == gFnByName.end()) jt = gFnByName.find("gml_RoomCC_" + r.name + "_" + std::to_string(ri.id) + "_Create");
            if (jt != gFnByName.end()) { ri.code = YYC_CODE_BASE + jt->second; nri++; }
            else { logf("[yyc] codigo de creacion sin funcion: sala %s, instancia %u, codigo %d\n", r.name.c_str(), ri.id, ri.code); ri.code = -1; }
        }
    }
    initNative(); initFastLegacy();
    logf("[yyc] constructores %d; eventos %d (sin funcion %d); scripts %d; salas con codigo %d; instancias con codigo %d\n", nc, ne, neMiss, ns, nr, nri);
    return true;
}
void yycDumpState(int frame) {   // depuracion: VS_DUMPYY=frame -> estado de cada instancia (integradas y casillas)
    if (gGlobalBlk) { std::string o = "[dumpglob]"; char b[64]; for (uint32_t k = 0; k < gNGlob; k++) { double v; if (yycGlobalGet((int)k, v) && v != 0) { snprintf(b, sizeof b, " %u=%.9g", (unsigned)k, v); o += b; } } logf("%s%c", o.c_str(), 10); }
    for (auto& p : G->insts) { if (!p->alive) continue; Instance* i = p.get();
        std::string o = "[dumpyy] " + std::to_string(frame) + " " + G->d.objects[i->obj].name + " id " + std::to_string(i->id);
        char b[256]; snprintf(b, sizeof b, " x %.9g y %.9g xs %.9g ys %.9g ang %.9g a %.9g mask %d spr %d img %.9g", i->x, i->y, i->xscale, i->yscale, i->angle, i->alpha, i->mask, i->sprite, i->image_index); o += b;
        for (size_t k = 0; k < slotEnd(i); k++) { uint32_t a = slotPeek(i, (uint32_t)k); if (!a) continue; uint32_t kd = rkind(a);
            if (kd == K_REAL) { if (QD(LD64(a)) == 0) continue; snprintf(b, sizeof b, " %zu=%.9g", k, QD(LD64(a))); o += b; } else { snprintf(b, sizeof b, " %zu=k%u", k, kd); o += b; } }
        logf("%s%c", o.c_str(), 10); }
}
uint64_t yycHashSlots(uint64_t h, const Instance* i) {
    auto mix = [](uint64_t a, uint64_t b) { a ^= b + 0x9E3779B97F4A7C15ull + (a << 6) + (a >> 2); return a; };
    for (size_t k = 0; k < slotEnd(i); k++) {
        uint32_t a = slotPeek(i, (uint32_t)k); if (!a) continue;
        uint32_t kd = rkind(a); h = mix(h, (uint64_t)k << 8 | kd);
        if (kd == K_REAL || kd == K_INT64) h = mix(h, LD64(a));
        else if (kd == K_INT32 || kd == K_BOOL) h = mix(h, LD32(a));
        else if (kd == K_STRING) { std::string t = rstr(a); for (char ch : t) h = mix(h, (uint8_t)ch); }
    }
    return h;
}
void yycPerfFrame(int frame) {   // llamado por el runner al final de cada frame
    static bool fl = false; if (!fl) { fl = true; if (const char* e = getenv("YYC_FUGA")) std::sscanf(e, "%d,%d", &gFugaA, &gFugaB); }
    if (frame == gFugaA) gFugaOn = true;
    if (frame == gFugaB && gFugaOn) {
        gFugaOn = false; std::map<std::string, int> m; for (auto& [p, q] : gFuga) m[q]++;
        std::vector<std::pair<int, std::string>> v; for (auto& [q, n] : m) v.push_back({n, q}); std::sort(v.rbegin(), v.rend());
        logf("[fuga] %zu bloques vivos pedidos entre los frames %d y %d\n", gFuga.size(), gFugaA, gFugaB);
        for (size_t q = 0; q < v.size() && q < 25; q++) logf("[fuga] %d  %s\n", v[q].first, v[q].second.c_str());
        gFuga.clear();
    }
    static int cada = getenv("YYC_MEMORIA") ? atoi(getenv("YYC_MEMORIA")) : 0; if (cada && frame % cada == 0) yycMemoria();
    if (!gYycPerf) return;
    static const int solo = getenv("YYC_PERFIL_FRAME") ? atoi(getenv("YYC_PERFIL_FRAME")) : -1;   // informe de un unico frame (parones)
    if (solo >= 0 ? frame != solo && frame != solo - 1 : frame % 300) return;
    double n = solo >= 0 ? 1 : 300;
    logf("[yycperfil] por frame: eventos %.2f ms (traducido %.2f, capa %.2f [%ld llamadas], integradas %.2f [%ld llamadas])\n",
         gPfEvent / n / 1000, (gPfEvent - gPfImp) / n / 1000, (gPfImp - gPfBuiltin) / n / 1000, (long)(gPfImpN / n), gPfBuiltin / n / 1000, (long)(gPfBuiltinN / n));
    std::vector<std::pair<double, std::string>> v; for (auto& [k, e] : gPfFn) v.push_back({e.first, std::string(k) + " x" + std::to_string((long)(e.second / n))});
    std::sort(v.rbegin(), v.rend()); std::string o; for (size_t i = 0; i < v.size() && i < 12; i++) { char b[32]; std::snprintf(b, sizeof b, "=%.2f ", v[i].first / n / 1000); o += v[i].second + b; }
    logf("[yycperfil] integradas mas caras (ms/frame): %s\n", o.c_str());
    { std::vector<std::pair<double, std::string>> w; for (auto& [k, e] : gPfImpFn) w.push_back({e.first, std::string(k + 1) + " x" + std::to_string((long)(e.second / n))});
      std::sort(w.rbegin(), w.rend()); std::string q; for (size_t i = 0; i < w.size() && i < 14; i++) { char b[32]; std::snprintf(b, sizeof b, "=%.2f ", w[i].first / n / 1000); q += w[i].second + b; }
      if (gYycPerfCapa) logf("[yycperfil] capa mas cara (ms/frame): %s\n", q.c_str()); gPfImpFn.clear(); }
    { std::vector<std::pair<double, std::string>> w; for (auto& [k, e] : gPfEvFn) w.push_back({e.first, (gFnPlain.empty() ? std::string(XL_NAME[k]) : gFnPlain[k]) + " x" + std::to_string((long)(e.second / n))});
      std::sort(w.rbegin(), w.rend()); std::string q; for (size_t i = 0; i < w.size() && i < 16; i++) { char b[32]; std::snprintf(b, sizeof b, "=%.2f ", w[i].first / n / 1000); q += w[i].second + b; }
      logf("[yycperfil] eventos mas caros (ms/frame): %s\n", q.c_str()); gPfEvFn.clear(); }
    pfScrDump(n);
    gPfEvent = gPfImp = gPfBuiltin = 0; gPfImpN = gPfBuiltinN = 0; gPfFn.clear();
}
void yycReport() {
    if (!gOn) return;
    yycMemoria();
    { extern std::vector<int> gObjVistos; std::string o; for (size_t k = 0; k < gObjVistos.size(); k++) if (gObjVistos[k]) o += " " + G->d.objects[k].name; logf("[objetos]%s\n", o.c_str()); }
    logf("[yyc] avisos distintos: %d\n", (int)gWarned.size());
}

} // namespace vs
