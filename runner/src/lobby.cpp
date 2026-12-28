// Salas y mensajes del modo en linea del juego, por red local. Hace de "steambridge" (la extension que el juego usa para hablar con Steam):
// mismas funciones y mismos textos de respuesta, pero las salas se anuncian en el Wi-Fi y los mensajes van por UDP entre consolas.
//   sala: quien la crea la anuncia 4 veces por segundo con la lista de miembros y sus direcciones; caduca a los 3 s sin noticias.
//   mensajes: "Quick" (sin garantia, como k_EP2PSendUnreliable) y normales (ordenados y repetidos hasta que el otro confirma).
// Todo lo que llega de la red se trata como dudoso: tamanos comprobados, solo de miembros de mi sala y con topes de memoria.
#include "runtime.h"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>
#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/rtc.h>
#include <psp2/sysmodule.h>
#include <psp2/apputil.h>
#include <psp2/system_param.h>
#else
#include <winsock2.h>
#include <windows.h>
#undef near
#undef far
#endif
namespace vs {
void logf(const char* fmt, ...);
namespace {
const uint32_t MAGIA = 0x314C4946u;   // "FIL1": cambiarla si cambia el protocolo
const int PUERTO = 27991, TROZO = 1100, MAXMSG = 64 * 1024, MAXCOLA = 512, MAXJ = 4;
const double CADUCA = 3000, SEVA = 8000;
struct Dir { uint32_t ip = 0; uint16_t port = 0; };   // en orden de red
enum : uint8_t { T_ANUNCIO = 1, T_BUSCO, T_ENTRO, T_SALGO, T_DATO, T_VISTO, T_VIVO, T_VARIOS };
#pragma pack(push, 1)
struct Cab { uint32_t magia; uint8_t tipo; uint32_t de, sala; };
struct Miembro { uint32_t id, ip; uint16_t port; };
struct Anuncio { Cab c; char nombre[24], tipo[12], vidas[12], equipos[12], clase[12]; uint8_t n; Miembro m[MAXJ]; };
struct Dato { Cab c; uint32_t para, num; uint16_t i, total; uint8_t seguro; uint16_t largo; };   // + largo bytes
struct Varios { Cab c; uint32_t para; };   // + (largo u16 + octetos) por cada mensaje rapido corto
struct Visto { Cab c; uint32_t para, hasta; };   // todo lo seguro anterior a "hasta" ha llegado
#pragma pack(pop)
struct Sala { Anuncio a{}; Dir d; double t = 0; };
struct Envio { uint32_t num; double t; std::string b; };
struct Otro {
    Dir d; double oido = 0; uint32_t sale = 0, espera = 0, rapido = 0;
    std::deque<Envio> cola; std::map<uint32_t, std::string> antes; std::string junta;   // seguros: por confirmar / llegados antes de tiempo / a medio juntar
    std::string grupo;   // rapidos cortos de este paso, en un solo paquete: el anfitrion manda unos 14 por paso y cada envio cuesta
    uint32_t rNum = 0; std::vector<std::string> rTrozos; size_t rHay = 0;                 // rapidos partidos: solo el ultimo
};
std::map<uint32_t, Sala> salas; std::map<uint32_t, Otro> otros; std::deque<std::string> buzon;
Sala mia; bool dentro = false, anfitrion = false; uint32_t yo = 0; std::vector<Dir> fijos; int puerto = PUERTO; double tAnuncio = 0, tVivo = 0;
int estado = 0;   // 0 sin abrir, 1 abierta, -1 no hay red
uint32_t nEnv = 0, nRec = 0, bEnv = 0, bRec = 0, nRep = 0, nMax = 0; double tLog = 0;

#ifdef __vita__
int sk = -1;
double ahora() { return sceKernelGetProcessTimeWide() / 1000.0; }
void duerme() { sceKernelDelayThread(1000); }
uint32_t ruido() { SceRtcTick t; std::memset(&t, 0, sizeof t); sceRtcGetCurrentTick(&t); return (uint32_t)(t.tick ^ (t.tick >> 32)) * 2654435761u ^ (uint32_t)sceKernelGetProcessTimeWide() * 16777619u; }
uint16_t red16(int p) { return sceNetHtons((uint16_t)p); }
uint32_t ipDe(const char* s) { SceNetInAddr v; std::memset(&v, 0, sizeof v); sceNetInetPton(SCE_NET_AF_INET, s, &v); return v.s_addr; }
bool abreSk() {
    static char mem[256 * 1024]; static bool ini = false; int st = 0;
    if (!ini) { ini = true; sceSysmoduleLoadModule(SCE_SYSMODULE_NET); SceNetInitParam ip = {mem, (int)sizeof mem, 0}; int a = sceNetInit(&ip), b = sceNetCtlInit(); logf("[sala] sceNetInit %08x NetCtl %08x\n", (unsigned)a, (unsigned)b); }
    int r = sceNetCtlInetGetState(&st); if (r < 0 || st != SCE_NETCTL_STATE_CONNECTED) { logf("[sala] sin Wi-Fi (%08x, %d)\n", (unsigned)r, st); return false; }
    sk = sceNetSocket("fighties_sala", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0); if (sk < 0) return false;
    int uno = 1; sceNetSetsockopt(sk, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &uno, sizeof uno); sceNetSetsockopt(sk, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &uno, sizeof uno);
    SceNetSockaddrIn a; std::memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = red16(puerto);
    if ((r = sceNetBind(sk, (SceNetSockaddr*)&a, sizeof a)) < 0) { logf("[sala] sceNetBind %08x\n", (unsigned)r); sceNetSocketClose(sk); sk = -1; return false; }
    return true;
}
void envia(Dir d, const void* p, int n) { SceNetSockaddrIn a; std::memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = SCE_NET_AF_INET; a.sin_port = d.port; a.sin_addr.s_addr = d.ip; sceNetSendto(sk, p, n, 0, (SceNetSockaddr*)&a, sizeof a); }
int recibe(Dir& d, void* p, int n) { SceNetSockaddrIn a; unsigned l = sizeof a; std::memset(&a, 0, sizeof a); int r = sceNetRecvfrom(sk, p, n, 0, (SceNetSockaddr*)&a, &l); d.ip = a.sin_addr.s_addr; d.port = a.sin_port; return r; }
#else
SOCKET sk = INVALID_SOCKET;
double ahora() { LARGE_INTEGER a, f; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&f); return a.QuadPart * 1000.0 / f.QuadPart; }
void duerme() { Sleep(1); }
uint32_t ruido() { LARGE_INTEGER a; QueryPerformanceCounter(&a); return (uint32_t)a.QuadPart * 2654435761u ^ GetCurrentProcessId() * 16777619u; }
uint16_t red16(int p) { return htons((uint16_t)p); }
uint32_t ipDe(const char* s) { return inet_addr(s); }
bool abreSk() {   // el PC es solo para pruebas: no sale de esta maquina
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); sk = socket(AF_INET, SOCK_DGRAM, 0); u_long nb = 1; ioctlsocket(sk, FIONBIO, &nb);
    sockaddr_in a; std::memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = red16(puerto); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(sk, (sockaddr*)&a, sizeof a)) { logf("[sala] bind %d\n", WSAGetLastError()); closesocket(sk); sk = INVALID_SOCKET; return false; } return true;
}
void envia(Dir d, const void* p, int n) { sockaddr_in a; std::memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = d.port; a.sin_addr.s_addr = d.ip; sendto(sk, (const char*)p, n, 0, (sockaddr*)&a, sizeof a); }
int recibe(Dir& d, void* p, int n) {
    for (;;) { sockaddr_in a; int l = sizeof a, r = recvfrom(sk, (char*)p, n, 0, (sockaddr*)&a, &l); if (r < 0 && WSAGetLastError() == WSAECONNRESET) continue; d.ip = a.sin_addr.s_addr; d.port = a.sin_port; return r; }
}
#endif
void manda(Dir d, const void* p, int n) {
    static int pierde = std::getenv("VS_SALAPIERDE") ? std::atoi(std::getenv("VS_SALAPIERDE")) : 0; static uint32_t r = 1; r = r * 1103515245u + 12345u;   // pruebas: % que se tira
    nEnv++; bEnv += n; if (pierde && (int)((r >> 16) % 100) < pierde) return; envia(d, p, n);
}
void aTodos(const void* p, int n) {
    for (Dir d : fijos) manda(d, p, n);
    if (fijos.empty()) manda(Dir{0xFFFFFFFFu, red16(puerto)}, p, n);
}
std::string nombre() {   // el usuario de la consola, para distinguir las salas en la lista
    std::string o;
#ifdef __vita__
    SceAppUtilInitParam ip; SceAppUtilBootParam bp; std::memset(&ip, 0, sizeof ip); std::memset(&bp, 0, sizeof bp); sceAppUtilInit(&ip, &bp);
    char u[SCE_SYSTEM_PARAM_USERNAME_MAXSIZE + 1] = ""; if (sceAppUtilSystemParamGetString(SCE_SYSTEM_PARAM_ID_USERNAME, (SceChar8*)u, SCE_SYSTEM_PARAM_USERNAME_MAXSIZE) >= 0)
        for (const char* c = u; *c && o.size() < 14; c++) if (std::isalnum((unsigned char)*c) || *c == ' ') o += *c;   // la letra del juego solo tiene esto
#endif
    return o.empty() ? "Vita " + std::to_string(yo % 1000) : o;
}
bool abre() {
    if (estado == 1) return true;
    if (const char* e = std::getenv("VS_SALA")) {   // pruebas con varias copias en un PC: "puerto ip:puerto,ip:puerto..."
        char l[200] = ""; std::sscanf(e, "%d %199s", &puerto, l); fijos.clear();
        for (char* s = l; s && *s;) { char* z = std::strchr(s, ','); if (z) *z++ = 0; if (char* q = std::strchr(s, ':')) { *q = 0; fijos.push_back({ipDe(s), red16(std::atoi(q + 1))}); } s = z; }
    }
    if (!yo) yo = 100000000u + ruido() % 800000000u;
    estado = abreSk() ? 1 : -1; logf("[sala] red %s, puerto %d, soy %u\n", estado == 1 ? "abierta" : "NO disponible", puerto, yo); return estado == 1;
}
Cab cab(uint8_t t) { return Cab{MAGIA, t, yo, dentro ? mia.a.c.sala : 0}; }
template <size_t N> void pon(char (&d)[N], const std::string& s) { std::memset(d, 0, N); size_t k = 0; for (char c : s) if (k + 1 < N && c != ':' && (unsigned char)c >= 32 && (unsigned char)c < 127) d[k++] = c; }
template <size_t N> std::string lee(const char (&s)[N]) { std::string o; for (size_t i = 0; i < N && s[i]; i++) if (s[i] != ':' && (unsigned char)s[i] >= 32 && (unsigned char)s[i] < 127) o += s[i]; return o; }
bool esMiembro(uint32_t id) { for (int i = 0; i < mia.a.n; i++) if (mia.a.m[i].id == id) return true; return false; }
void quita(uint32_t id) {
    int k = 0; for (int i = 0; i < mia.a.n; i++) if (mia.a.m[i].id != id) mia.a.m[k++] = mia.a.m[i]; else logf("[sala] se va %u\n", id);
    mia.a.n = (uint8_t)k; otros.erase(id); tAnuncio = 0;
}
void miembrosAOtros(double t) { for (int i = 0; i < mia.a.n; i++) { const Miembro& m = mia.a.m[i]; if (m.id == yo) continue; Otro& o = otros[m.id]; if (!o.oido) o.oido = t; if (m.ip) o.d = {m.ip, m.port}; } }
void aBuzon(std::string s) { if ((int)buzon.size() >= MAXCOLA) buzon.pop_front(); buzon.push_back(std::move(s)); nMax = std::max<uint32_t>(nMax, (uint32_t)buzon.size()); }
void suelta(Otro& o) { if (o.grupo.empty()) return; manda(o.d, o.grupo.data(), (int)o.grupo.size()); o.grupo.clear(); }
void enviaDato(const Otro& o, uint32_t para, uint32_t num, int i, int total, bool seguro, const char* p, int n) {
    char b[sizeof(Dato) + TROZO]; Dato d; d.c = cab(T_DATO); d.para = para; d.num = num; d.i = (uint16_t)i; d.total = (uint16_t)total; d.seguro = seguro; d.largo = (uint16_t)n;
    std::memcpy(b, &d, sizeof d); std::memcpy(b + sizeof d, p, n); manda(o.d, b, (int)sizeof d + n);
}
void junta(Otro& o, const std::string& x) {   // x: 1 octeto "sigue" + trozo
    o.junta.append(x, 1, std::string::npos); if ((int)o.junta.size() > MAXMSG) o.junta.clear();
    if (!x[0]) { aBuzon(std::move(o.junta)); o.junta.clear(); }
}
void llega(const Dato& d, const char* p, double t) {
    auto it = otros.find(d.c.de); if (it == otros.end()) return; Otro& o = it->second; o.oido = t;
    if (!d.total || d.i >= d.total || d.total > MAXMSG / TROZO + 1) return;
    if (d.seguro) {
        if (d.num >= o.espera && d.num < o.espera + 256) o.antes.emplace(d.num, std::string(1, d.i + 1 < d.total ? 1 : 0) + std::string(p, d.largo));
        for (auto a = o.antes.find(o.espera); a != o.antes.end(); a = o.antes.find(o.espera)) { junta(o, a->second); o.antes.erase(a); o.espera++; }
        Visto v{cab(T_VISTO), d.c.de, o.espera}; manda(o.d, &v, sizeof v); return;
    }
    if (d.total == 1) { aBuzon(std::string(p, d.largo)); return; }
    if (d.num != o.rNum || o.rTrozos.size() != d.total) { if (o.rNum && (int32_t)(d.num - o.rNum) < 0) return; o.rNum = d.num; o.rTrozos.assign(d.total, {}); o.rHay = 0; }
    if (o.rTrozos[d.i].empty() && d.largo) { o.rTrozos[d.i].assign(p, d.largo); if (++o.rHay == d.total) { std::string s; for (auto& x : o.rTrozos) s += x; aBuzon(std::move(s)); } }
}
void anuncia() { mia.a.c = cab(T_ANUNCIO); aTodos(&mia.a, sizeof mia.a); for (auto& o : otros) manda(o.second.d, &mia.a, sizeof mia.a); }
void bombea() {
    if (estado != 1) return;
    double t = ahora(); static char b[2048]; Dir d; int r;
    for (int tope = 0; tope < 600 && (r = recibe(d, b, sizeof b)) > 0; tope++) {
        if (r < (int)sizeof(Cab)) continue; Cab c; std::memcpy(&c, b, sizeof c); if (c.magia != MAGIA || c.de == yo || !c.de) continue;
        nRec++; bRec += r;
        if (c.tipo == T_ANUNCIO && r == (int)sizeof(Anuncio)) {
            Anuncio a; std::memcpy(&a, b, sizeof a); if (!a.n || a.n > MAXJ || !c.sala) continue;
            for (int i = 0; i < a.n; i++) if (a.m[i].id == c.de) { a.m[i].ip = d.ip; a.m[i].port = d.port; }   // el anfitrion no conoce su propia direccion
            if (salas.size() < 32 || salas.count(c.sala)) { Sala& s = salas[c.sala]; s.a = a; s.d = d; s.t = t; }
            if (dentro && !anfitrion && c.sala == mia.a.c.sala && c.de == mia.a.c.de) {
                bool sigo = false; for (int i = 0; i < a.n; i++) sigo |= a.m[i].id == yo;
                if (sigo) { for (int i = 0; i < mia.a.n; i++) { bool esta = false; for (int j = 0; j < a.n; j++) esta |= a.m[j].id == mia.a.m[i].id; if (!esta) otros.erase(mia.a.m[i].id); }
                    mia.a = a; mia.t = t; miembrosAOtros(t); otros[c.de].oido = t; }
            }
        } else if (c.tipo == T_BUSCO && anfitrion) { mia.a.c = cab(T_ANUNCIO); manda(d, &mia.a, sizeof mia.a); }
        else if (c.tipo == T_ENTRO && anfitrion && c.sala == mia.a.c.sala) {
            if (!esMiembro(c.de)) { if (mia.a.n >= MAXJ) continue; mia.a.m[mia.a.n++] = Miembro{c.de, d.ip, d.port}; logf("[sala] entra %u, somos %d\n", c.de, mia.a.n); }
            miembrosAOtros(t); otros[c.de].oido = t; anuncia();
        } else if (c.tipo == T_SALGO) {
            if (dentro && c.sala == mia.a.c.sala && esMiembro(c.de)) quita(c.de);
            auto s = salas.find(c.sala); if (s != salas.end() && s->second.a.c.de == c.de) salas.erase(s);
        } else if (dentro && c.sala == mia.a.c.sala && esMiembro(c.de)) {
            auto o = otros.find(c.de); if (o == otros.end() || o->second.d.ip != d.ip) continue;
            o->second.d.port = d.port; o->second.oido = t;
            if (c.tipo == T_DATO && r >= (int)sizeof(Dato)) { Dato x; std::memcpy(&x, b, sizeof x); if (x.para == yo && r == (int)sizeof x + x.largo && x.largo <= TROZO) llega(x, b + sizeof x, t); }
            else if (c.tipo == T_VARIOS && r >= (int)sizeof(Varios)) {
                Varios v; std::memcpy(&v, b, sizeof v); if (v.para != yo) continue;
                for (int k = sizeof v; k + 2 <= r;) { uint16_t l; std::memcpy(&l, b + k, 2); k += 2; if (l > r - k) break; aBuzon(std::string(b + k, l)); k += l; }
            } else if (c.tipo == T_VISTO && r == (int)sizeof(Visto)) { Visto v; std::memcpy(&v, b, sizeof v); if (v.para == yo) while (!o->second.cola.empty() && o->second.cola.front().num < v.hasta) o->second.cola.pop_front(); }
        }
    }
    for (auto s = salas.begin(); s != salas.end();) if (t - s->second.t > CADUCA) s = salas.erase(s); else ++s;
    if (!dentro) return;
    if (anfitrion && t - tAnuncio > 250) { tAnuncio = t; anuncia(); }
    if (t - tVivo > 500) { tVivo = t; Cab v = cab(T_VIVO); for (auto& o : otros) manda(o.second.d, &v, sizeof v); }
    for (auto o = otros.begin(); o != otros.end();) {
        uint32_t id = o->first; Otro& x = o->second; ++o;
        if (t - x.oido > SEVA) { quita(id); continue; }
        int k = 0; for (Envio& e : x.cola) { if (++k > 64) break; if (t - e.t > 70) { if (e.t > 0) nRep++; e.t = t; manda(x.d, e.b.data(), (int)e.b.size()); } }
    }
    if (t - tLog > 5000) { if (tLog > 0) logf("[sala] %d dentro | por segundo: envia %u (%u B), recibe %u (%u B), repetidos %u | buzon max %u\n", mia.a.n, nEnv / 5, bEnv / 5, nRec / 5, bRec / 5, nRep / 5, nMax); tLog = t; nEnv = nRec = bEnv = bRec = nRep = nMax = 0; }
}
void sal() {
    if (!dentro) return;
    for (auto& o : otros) suelta(o.second);
    Cab c = cab(T_SALGO); for (int i = 0; i < 3; i++) { for (auto& o : otros) manda(o.second.d, &c, sizeof c); if (anfitrion) aTodos(&c, sizeof c); }
    logf("[sala] salgo de %u\n", mia.a.c.sala); dentro = anfitrion = false; otros.clear(); buzon.clear();
}
uint32_t idDe(const Value& v) { double d = v.isStr() ? std::strtod(v.toString().c_str(), nullptr) : v.num(); return d > 0 && d < 4294967295.0 ? (uint32_t)d : 0; }
std::string tx(const Value& v) { return v.toString(); }
double manda1(const Value& para, const std::string& s, bool seguro) {
    if (!abre()) return 0; uint32_t id = idDe(para); if (id == yo) return 1; auto it = otros.find(id); if (it == otros.end() || (int)s.size() > MAXMSG) return 0;
    Otro& o = it->second;
    if (!seguro && s.size() <= TROZO / 2) {
        if (o.grupo.size() + 2 + s.size() > sizeof(Varios) + TROZO) suelta(o);
        if (o.grupo.empty()) { Varios v{cab(T_VARIOS), id}; o.grupo.assign((const char*)&v, sizeof v); }
        uint16_t n = (uint16_t)s.size(); o.grupo.append((const char*)&n, 2); o.grupo += s; return 1;
    }
    suelta(o); int total = std::max(1, (int)((s.size() + TROZO - 1) / TROZO)); uint32_t num = ++o.rapido;
    for (int i = 0; i < total; i++) {
        const char* p = s.data() + (size_t)i * TROZO; int n = (int)std::min<size_t>(TROZO, s.size() - (size_t)i * TROZO);
        if (!seguro) { enviaDato(o, id, num, i, total, false, p, n); continue; }
        if ((int)o.cola.size() >= 4 * MAXCOLA) return 0;
        Dato d; d.c = cab(T_DATO); d.para = id; d.num = o.sale++; d.i = (uint16_t)i; d.total = (uint16_t)total; d.seguro = 1; d.largo = (uint16_t)n;
        Envio e; e.num = d.num; e.t = ahora(); e.b.assign((const char*)&d, sizeof d); e.b.append(p, n); manda(o.d, e.b.data(), (int)e.b.size()); o.cola.push_back(std::move(e));
    }
    return 1;
}
std::string lista(const char* clase) {   // "total:amigos:" y por sala "id:nombre:tipo:vidas:equipos:clase:jugadores:"
    if (!abre()) { estado = 0; return "0:0:"; }
    Cab c = cab(T_BUSCO); aTodos(&c, sizeof c); for (double t = ahora(); ahora() - t < 120;) { bombea(); duerme(); }
    std::string o; int n = 0;
    for (auto& s : salas) { const Anuncio& a = s.second.a; if (a.n >= MAXJ || (clase && lee(a.clase) != clase)) continue; n++;
        o += std::to_string(s.first) + ":" + lee(a.nombre) + ":" + lee(a.tipo) + ":" + lee(a.vidas) + ":" + lee(a.equipos) + ":" + lee(a.clase) + ":" + std::to_string(a.n) + ":"; }
    return std::to_string(n) + ":0:" + o;
}
bool traza() { static int v = std::getenv("VS_SALALOG") ? 1 : 0; return v; }
Value res(const char* f, Value* a, int n, Value r) { if (traza()) { std::string s; for (int i = 0; i < n; i++) s += (i ? ", " : "") + tx(a[i]).substr(0, 300); static std::map<std::string, std::string> ult; std::string l = s + " -> " + r.toString().substr(0, 300); if (ult[f] != l) { ult[f] = l; logf("[sala] %s(%s\n", f, (s + ") -> " + r.toString().substr(0, 300)).c_str()); } } return r; }
}  // namespace

void salaFrame() { if (dentro) bombea(); }
void salaFin() { if (dentro) for (auto& o : otros) suelta(o.second); }   // al acabar la logica del paso
#define SALA(n) VS_FN(n)
#define R(x) res(__func__ + 3, a, n, (x))

SALA(f_GetSteamID) { abre(); return R(Value::str(std::to_string(yo))); }
SALA(f_CheckSteam) { return R(Value(1.0)); }
SALA(f_testnum) { return R(Value(11.0)); }
SALA(f_testchar) { return R(Value::str("")); }
static Value crea(Value* a, int argc) {
    if (!abre()) { estado = 0; return Value::str("-1"); } sal();
    std::string v = argc > 0 ? tx(a[0]) : "0"; auto arg = [&](int i) { return argc > i ? tx(a[i]) : std::string("0"); };
    mia = Sala(); mia.a.c.de = yo; mia.a.c.sala = 1000000000u + yo; mia.a.c.magia = MAGIA; mia.a.n = 1; mia.a.m[0] = Miembro{yo, 0, 0};
    pon(mia.a.nombre, nombre()); pon(mia.a.tipo, arg(1)); pon(mia.a.vidas, arg(2)); pon(mia.a.equipos, arg(3));
    pon(mia.a.clase, v == "0" || v == "10" ? "normal" : "survival"); dentro = anfitrion = true; tAnuncio = 0; buzon.clear();
    logf("[sala] creo %u (%s)\n", mia.a.c.sala, mia.a.clase); bombea(); return Value::str(std::to_string(mia.a.c.sala));
}
SALA(f_CreateLobby) { return R(crea(a, n)); }
SALA(f_CreateLobbyNew) { return R(crea(a, n)); }
SALA(f_RequestLobbyList) { return R(Value::str(lista(nullptr))); }
SALA(f_RequestLobbyListNormal1) { return R(Value::str(lista("normal"))); }
SALA(f_RequestLobbyListSurvival1) { return R(Value::str(lista("survival"))); }
SALA(f_JoinLobbyList) {
    uint32_t id = idDe(a[0]); if (!abre()) return R(Value::str("-1")); auto s = salas.find(id); if (s == salas.end()) return R(Value::str("-1"));
    sal(); mia = s->second; Dir d = mia.d; double t0 = ahora(), t1 = 0;
    while (ahora() - t0 < 2000) {
        if (ahora() - t1 > 100) { t1 = ahora(); Cab c = cab(T_ENTRO); c.sala = id; manda(d, &c, sizeof c); }
        bombea(); auto q = salas.find(id); if (q == salas.end()) break;
        const Anuncio& x = q->second.a; for (int i = 0; i < x.n; i++) if (x.m[i].id == yo) { mia = q->second; dentro = true; anfitrion = false; buzon.clear(); miembrosAOtros(ahora()); logf("[sala] dentro de %u, somos %d\n", id, mia.a.n); return R(Value::str(std::to_string(id))); }
        duerme();
    }
    return R(Value::str("-1"));
}
SALA(f_LeaveLobby) { sal(); return R(Value(1.0)); }
SALA(f_GetLobbyMembers) {
    bombea(); uint32_t id = idDe(a[0]); const Anuncio* x = nullptr; if (dentro && mia.a.c.sala == id) x = &mia.a; else { auto s = salas.find(id); if (s != salas.end()) x = &s->second.a; }
    std::string o = std::to_string(x ? x->n : 0) + ":"; if (x) for (int i = 0; i < x->n; i++) o += std::to_string(x->m[i].id) + ":"; return R(Value::str(o));
}
SALA(f_GetLobbyHost) { uint32_t id = idDe(a[0]); auto s = salas.find(id); uint32_t h = dentro && mia.a.c.sala == id ? mia.a.c.de : s != salas.end() ? s->second.a.c.de : 0; return R(Value::str(std::to_string(h))); }
// En el combate, el invitado manda "gcontrol:puesto:id:" y nueve 0/1. El juego de Mac solo los llena con el teclado o con los joystick_* antiguos:
// aqui se les suma el mando (cruceta o palanca, y los botones de fabrica del juego), en el mismo orden que lee el combate local.
static std::string conMando(Game& g, std::string s) {
    if (s.compare(0, 9, "gcontrol:")) return s;
    static const int kBot[9] = {12, 13, 14, 15, 0, 4, 2, 1, 5}; const auto& in = g.in; size_t p = 8;
    for (int k = 0; k < 2 && p != std::string::npos; k++) p = s.find(':', p + 1);
    for (int k = 0; k < 9 && p != std::string::npos && p + 2 < s.size() && s[p + 2] == ':'; k++, p += 2) {
        float e = k < 4 ? in.gpAxis[k < 2 ? 1 : 0] * (k & 1 ? 1 : -1) : 0;
        if (in.gpBtn[kBot[k]] || e > 0.5f) s[p + 1] = '1';
    }
    return s;
}
SALA(f_SendP2PPacket) { return R(Value(manda1(a[0], tx(a[1]), true))); }
SALA(f_SendP2PPacketQuick) { if (n > 1) a[1] = Value::str(conMando(g, tx(a[1]))); return R(Value(manda1(a[0], tx(a[1]), false))); }
SALA(f_ReadP2PPacket) { bombea(); if (buzon.empty()) return Value::str("-1"); std::string s = std::move(buzon.front()); buzon.pop_front(); return R(Value::str(s)); }
SALA(f_RunSteamCallBacks) { bombea(); return R(Value(-1.0)); }
// servidor de Steam aparte del anfitrion: el puente original tampoco hace casi nada con esto
SALA(f_RunSteamCallBacksHost) { bombea(); return R(Value(-1.0)); }
SALA(f_CreateGameServer) { return R(Value(1.0)); }
SALA(f_DeleteGameServer) { return R(Value(1.0)); }
SALA(f_GameServerHide) { return R(Value(1.0)); }
SALA(f_SetServerData) { return R(Value(1.0)); }
SALA(f_SetServerBotnum) { return R(Value(1.0)); }
SALA(f_SetLobbyServerID) { return R(Value(1.0)); }
SALA(f_GetLobbyServerID) { return R(Value::str("-1")); }
SALA(f_PingServer) { return R(Value(1.0)); }
SALA(f_PingServer2) { return R(Value(1.0)); }
SALA(f_ServerSendP2PPacket) { return R(Value(manda1(a[0], tx(a[1]), false))); }
SALA(f_ClientSendP2PPacket) { return R(Value(manda1(a[0], tx(a[1]), false))); }
SALA(f_ServerReadPacket) { bombea(); return R(Value::str("-1")); }
}  // namespace vs
