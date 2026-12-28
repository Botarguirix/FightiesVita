// Lo mismo que hacen en Python macdb.py + prepara.py y en C directo.c, sin objdump ni compilador. Ver docs/CONVERTIDOR.md.
// Distribucion del hueco (plantilla.py): marca | isla (un salto de 16 octetos por auxiliar y por funcion del motor) | codigo | tabla
#include "logica.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <unordered_map>
#include <unordered_set>
extern "C" {
#include "../directo/emit.h"
}
static const char* const NATIVAS[] = {
#include "nativas.inc"
};
static const uint32_t NNAT = sizeof NATIVAS / sizeof *NATIVAS;
static const uint32_t ISLA = 16 * (1 + H_N + NNAT);   // 0: entrada; 1..H_N: auxiliares; despues, funciones del motor

static const std::vector<uint8_t>* B;
static uint32_t u32(size_t o) { if (o + 4 > B->size()) throw Aviso{"El ejecutable esta cortado."}; uint32_t v; memcpy(&v, B->data() + o, 4); return v; }
static std::string cad(size_t o, size_t max = 4096) { std::string s; while (s.size() < max && o < B->size() && (*B)[o]) s += (char)(*B)[o++]; return s; }

struct Seg { uint32_t va, off, n; };
struct Sec { uint32_t va, n, off, r1, r2; };
static gctx G; static std::vector<std::pair<uint32_t, uint32_t>> F; static std::unordered_map<uint32_t, int> FI, NI;
struct Salto { int ix; std::vector<uint32_t> t; }; static std::map<uint32_t, Salto> SW;
static int funcAt(uint32_t a) { auto i = FI.find(a); return i == FI.end() ? -1 : i->second; }
static int natAt(uint32_t a, int) { auto i = NI.find(a); return i == NI.end() ? -1 : i->second; }
static int sinReloc(void*, uint32_t) { return 0; }
static uint32_t thunk(uint32_t) { return 0; }
static int atajo(uint32_t, int) { return -1; }
static uint32_t sw(uint32_t a, int* ix, const uint32_t** t) { auto i = SW.find(a); if (i == SW.end()) return 0; *ix = i->second.ix; *t = i->second.t.data(); return (uint32_t)i->second.t.size(); }

static void p16(uint8_t* b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); }
static void salto(uint8_t* b, int64_t de, int64_t a, bool link) {   // bl / b.w
    int64_t d = a - (de + 4); uint32_t s = d < 0, u = (uint32_t)((int32_t)d >> 1), j1 = !((u >> 22 & 1) ^ s), j2 = !((u >> 21 & 1) ^ s);
    if (d >= 16777216 || d < -16777216) throw Aviso{"Fallo interno: salto demasiado largo."};
    p16(b, 0xF000 | s << 10 | (u >> 11 & 0x3ff)); p16(b + 2, (link ? 0xD000 : 0x9000) | j1 << 13 | j2 << 11 | (u & 0x7ff));
}
static std::string nombreC(const std::string& n) { std::string s = "E"; for (char c : n) s += isalnum((unsigned char)c) ? c : '_'; return s; }

Logica traduceLogica(const std::vector<uint8_t>& macho, const Avance& av, const char* volcado) {
    B = &macho; F.clear(); FI.clear(); NI.clear(); SW.clear();
    std::vector<Seg> segs; std::map<std::string, Sec> secs; uint32_t sym[4] = {}, ind = 0;
    uint32_t nc = u32(16), o = 28;
    for (uint32_t k = 0; k < nc; k++) { uint32_t cmd = u32(o), sz = u32(o + 4);
        if (cmd == 1) { segs.push_back({u32(o + 24), u32(o + 32), u32(o + 36)}); uint32_t ns = u32(o + 48);
            for (uint32_t i = 0; i < ns; i++) { uint32_t s = o + 56 + 68 * i; secs[cad(s, 16)] = {u32(s + 32), u32(s + 36), u32(s + 40), u32(s + 60), u32(s + 64)}; } }
        else if (cmd == 2) for (int i = 0; i < 4; i++) sym[i] = u32(o + 8 + 4 * i);
        else if (cmd == 0xB) ind = u32(o + 8 + 48);
        o += sz; }
    auto nombre = [&](uint32_t i) { return cad(sym[2] + u32(sym[0] + 12 * i)); };
    if (!secs.count("__text") || !sym[1]) throw Aviso{"El ejecutable no es el esperado."};
    const Sec tx = secs["__text"]; const uint32_t fin = tx.va + tx.n;
    std::map<uint32_t, std::string> N;   // direccion -> primer simbolo que la nombra
    for (uint32_t i = 0; i < sym[1]; i++) { uint32_t e = sym[0] + 12 * i, ty = u32(e + 4) & 255; if (!(ty & 0xE0) && (ty & 0x0E) == 0x0E) N.emplace(u32(e + 8), nombre(i)); }
    std::vector<uint32_t> ini; for (auto& [a, n] : N) if (a >= tx.va && a < fin) ini.push_back(a);
    auto gml = [&](uint32_t a) { return N[a].find("gml_") != std::string::npos; };

    std::unordered_map<std::string, int> nat; for (uint32_t k = 0; k < NNAT; k++) nat[NATIVAS[k]] = (int)k;
    static const std::unordered_set<std::string> TRAMPA = {"E__Unwind_Resume", "E___clang_call_terminate", "E___stack_chk_fail", "E___cxa_rethrow", "E___cxa_throw", "E_abort",
        "E___Unwind_Resume"};
    std::vector<uint32_t> trampas; std::map<uint32_t, std::string> fuera;
    if (secs.count("__symbol_stub")) { Sec s = secs["__symbol_stub"]; uint32_t paso = s.r2 ? s.r2 : 4; for (uint32_t k = 0; k < s.n / paso; k++) { uint32_t i = u32(ind + 4 * (s.r1 + k)); if (i < sym[1]) fuera[s.va + k * paso] = nombre(i); } }
    for (uint32_t a : ini) if (!gml(a)) fuera[a] = N[a];
    for (auto& [a, n] : fuera) { std::string c = nombreC(n); if (TRAMPA.count(c)) trampas.push_back(a); else if (nat.count(c)) NI[a] = nat[c]; }

    std::vector<std::string> nombres;
    for (size_t k = 0; k < ini.size(); k++) if (gml(ini[k])) { FI[ini[k]] = (int)F.size(); F.push_back({ini[k], k + 1 < ini.size() ? ini[k + 1] : fin}); nombres.push_back(N[ini[k]]); }
    if (F.empty()) throw Aviso{"El ejecutable no lleva la logica esperada."};

    // tablas de salto de los "switch": carga de [base + indice*4 + desplazamiento] y jmp al registro
    auto rd = [&](uint32_t a, uint32_t& v) { for (auto& s : segs) if (a >= s.va && a < s.va + s.n) { v = u32(s.off + a - s.va); return true; } return false; };
    std::vector<x86ins> I;
    for (auto& [lo, hi] : F) {
        I.clear(); std::unordered_set<uint32_t> dirs; uint32_t pic = 0;
        for (uint32_t a = lo; a < hi;) { x86ins x; memset(&x, 0, sizeof x); x86_decode(macho.data() + tx.off + a - tx.va, a, hi - a, sinReloc, nullptr, &x); if (!x.len) x.len = 1; x.a = a; dirs.insert(a); I.push_back(x); a += x.len; }
        for (size_t i = 0; i + 1 < I.size() && !pic; i++) if (I[i].op == O_CALL && I[i].target == I[i].a + I[i].len && I[i + 1].op == O_POP) pic = I[i].target;
        for (size_t i = 2; i < I.size(); i++) { if (I[i].op != O_JMPI || I[i].d.kind != K_REG) continue; int r = I[i].d.reg; bool hay = false;
            for (size_t j = i - 1; j > (i > 5 ? i - 5 : 0) && !hay; j--) { const x86ins& m = I[j];
                if (m.s.kind != K_MEM || m.d.kind != K_REG || m.d.reg != r || m.w != 32 || m.s.base < 0 || m.s.index < 0) continue;
                if (!(m.op == O_MOV || (m.op == O_ALU && m.sub == AADD && j == i - 1 && m.s.base == r))) continue;
                hay = true; Salto t; t.ix = m.s.index;
                for (uint32_t q = 0; q < 4096; q++) { uint32_t v; if (!pic || !rd(pic + m.s.v + 4 * q, v)) break; v += pic; if (v < lo || v >= hi || !dirs.count(v)) break; t.t.push_back(v); }
                if (!t.t.empty()) SW[m.a] = t; }
            if (!hay) throw Aviso{"Fallo interno: salto sin reconocer."}; }
    }
    if (volcado) { FILE* f = fopen(volcado, "wb"); fprintf(f, "T %x %x %x\n", tx.va, fin, tx.off); for (auto& q : F) fprintf(f, "F %x %x\n", q.first, q.second);
        for (auto& [a, n] : fuera) { std::string c = nombreC(n); if (TRAMPA.count(c)) fprintf(f, "X %x\n", a); else if (nat.count(c)) fprintf(f, "N %x %s\n", a, c.c_str()); }
        for (auto& [a, t] : SW) { fprintf(f, "S %x %d %u", a, t.ix, (unsigned)t.t.size()); for (uint32_t v : t.t) fprintf(f, " %x", v); fprintf(f, "\n"); } fclose(f); }

    memset(&G, 0, sizeof G); G.file = macho.data(); G.size = (uint32_t)macho.size(); G.text_lo = tx.va; G.text_hi = fin; G.text_off = tx.off;
    G.func_at = funcAt; G.nat_at = natAt; G.thunk = thunk; G.sw = sw; G.atajo = atajo; G.trampas = trampas.data(); G.ntrampas = (uint32_t)trampas.size();
    Logica L; L.funciones = (uint32_t)F.size(); std::vector<uint8_t>& C = L.codigo; C.reserve(16u << 20);
    std::vector<uint32_t> off(F.size()); struct Fx { uint32_t o, x; }; std::vector<Fx> fx; uint32_t raras = 0;
    for (size_t k = 0; k < F.size(); k++) { tresult r; int e = translate(&G, F[k].first, F[k].second, 1, &r); if (e) throw Aviso{"Fallo interno al traducir (" + std::to_string(e) + ")."};
        raras += r.nunh; uint32_t p = (uint32_t)C.size(); off[k] = p + 8; C.resize(p + 8 + ((r.len + 3) & ~3u)); memcpy(&C[p + 8], r.code, r.len); for (uint32_t j = 0; j < r.nfx; j++) fx.push_back({p + 8 + r.fx[j].off, r.fx[j].ext});
        p16(&C[p], 0xF20F); p16(&C[p + 2], 0x0C04); salto(&C[p + 4], (int64_t)ISLA + p + 4, 0, false); if (av && !(k & 31)) av((float)k / (float)F.size()); }
    if (raras != 2) throw Aviso{"Fallo interno: instrucciones sin tratar (" + std::to_string(raras) + ")."};   // dos casos que el juego nunca alcanza
    for (auto& f : fx) { uint32_t i = X_IDX(f.x); int64_t a = X_KIND(f.x) == X_FUNC ? (int64_t)ISLA + off[i] + (f.x & X_SKIP ? 4 : 0) : 16 * (int64_t)(X_KIND(f.x) == X_HELP ? 1 + i : 1 + H_N + i);
        salto(&C[f.o], (int64_t)ISLA + f.o, a, (C[f.o + 3] & 0x40) != 0); }
    // tabla: n | direccion, desplazamiento en el codigo y nombre de cada funcion | nombres
    std::vector<uint32_t> t{(uint32_t)F.size()}; std::string s; for (size_t k = 0; k < F.size(); k++) { t.push_back(F[k].first); t.push_back(off[k] - 8); t.push_back((uint32_t)(4 + 12 * F.size() + s.size())); s += nombres[k]; s += '\0'; }
    L.tabla.resize(4 * t.size() + s.size()); memcpy(L.tabla.data(), t.data(), 4 * t.size()); memcpy(L.tabla.data() + 4 * t.size(), s.data(), s.size());
    if (av) av(1);
    return L;
}

void rellenaHueco(std::vector<uint8_t>& e, const Logica& l) {
    static const char M[] = "FIGHTIES-HUECO"; std::vector<uint8_t> m; m.insert(m.end(), M, M + 14); m.push_back('-'); m.push_back('1');
    auto i = std::search(e.begin(), e.end(), m.begin(), m.end()); if (i == e.end() || std::search(i + 1, e.end(), m.begin(), m.end()) != e.end()) throw Aviso{"Fallo interno: el motor no tiene el hueco esperado."};
    size_t p = (size_t)(i - e.begin()); uint32_t h[3]; memcpy(h, &e[p + 16], 12);
    if (h[0] != ISLA || l.codigo.size() > h[1] || l.tabla.size() > h[2]) throw Aviso{"Fallo interno: la logica no cabe (" + std::to_string(l.codigo.size()) + ", " + std::to_string(l.tabla.size()) + ")."};
    size_t c = p + 32 + h[0]; for (size_t k = 0; k < (size_t)h[1] + h[2]; k++) if (e[c + k]) throw Aviso{"Fallo interno: el hueco del motor no esta vacio."};
    memcpy(&e[c], l.codigo.data(), l.codigo.size()); memcpy(&e[c + h[1]], l.tabla.data(), l.tabla.size());
}
