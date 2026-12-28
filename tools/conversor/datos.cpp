// Datos del juego para la Vita: el convertidor del motor (convert.cpp) mas extensiones.py y compactar_tex.py pasados a C++ (mismos octetos).
#include "datos.h"
#include "../../runner/src/convert.h"
#include "../../runner/src/lz4lite.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <thread>
#include <atomic>
#include <mutex>
typedef std::vector<uint8_t> Oct;
Oct leeArchivo(const std::string& p) {
    FILE* f = fopen(p.c_str(), "rb"); if (!f) throw Aviso{"No se puede leer " + p};
    Oct b; std::vector<uint8_t> t(1 << 20); size_t n; while ((n = fread(t.data(), 1, t.size(), f)) > 0) b.insert(b.end(), t.begin(), t.begin() + (long long)n);
    bool mal = ferror(f); fclose(f); if (mal) throw Aviso{"No se puede leer " + p}; return b;
}
void escribeArchivo(const std::string& p, const void* d, size_t n) {
    FILE* f = fopen(p.c_str(), "wb"); if (!f) throw Aviso{"No se puede escribir " + p};
    bool ok = fwrite(d, 1, n, f) == n; ok = fclose(f) == 0 && ok; if (!ok) throw Aviso{"No se puede escribir " + p + " (disco lleno?)"};
}
static uint32_t rd(const Oct& b, size_t p) { if (p + 4 > b.size()) throw Aviso{"Datos cortados."}; uint32_t v; memcpy(&v, &b[p], 4); return v; }

static void extensiones(const std::string& ios, const std::string& sal) {
    Oct b = leeArchivo(ios); auto u = [&](size_t p) { return rd(b, p); }; auto st = [&](uint32_t p) { std::string s; while (p < b.size() && b[p]) s += (char)b[p++]; return s; };
    uint32_t p = 8; while (p + 8 <= b.size() && memcmp(&b[p], "EXTN", 4)) p += 8 + u(p + 4);
    p += 8; std::string o; uint32_t n = u(p);
    for (uint32_t i = 0; i < n; i++) { uint32_t e = u(p + 4 + 4 * i), m = u(e + 12); for (uint32_t j = 0; j < m; j++) { uint32_t f = u(e + 16 + 4 * j), q = u(f + 16);
        for (uint32_t k = 0; k < q; k++) { uint32_t g = u(f + 20 + 4 * k); o += std::to_string(u(g + 4)) + "\t" + std::to_string(u(g + 12)) + "\t" + st(u(g)) + "\r\n"; } } }
    escribeArchivo(sal, o.data(), o.size());
}

struct Lam { int w, h; uint32_t fmt; Oct b; };
static Lam leeLam(const std::string& p) {
    Oct d = leeArchivo(p); if (d.size() < 32) throw Aviso{"Textura cortada."}; uint32_t h[8]; memcpy(h, d.data(), 32); Lam l{(int)h[1], (int)h[2], h[5], Oct(h[6])};
    bool ok = h[7] ? 32 + (size_t)h[7] <= d.size() && lz4lite::decompress(&d[32], h[7], l.b.data(), l.b.size()) : 32 + l.b.size() <= d.size(); if (!ok) throw Aviso{"Textura ilegible."};
    if (!h[7]) memcpy(l.b.data(), &d[32], l.b.size()); return l;
}
static void guardaLam(const std::string& tex, int k, int w, int h, uint32_t fmt, const uint8_t* b, size_t n) {
    Oct z; lz4lite::compress(b, n, z); bool c = z.size() && z.size() < n; uint32_t q[8] = {0x34584456u, (uint32_t)w, (uint32_t)h, (uint32_t)w, (uint32_t)h, fmt, (uint32_t)n, c ? (uint32_t)z.size() : 0};
    Oct o(32); memcpy(o.data(), q, 32); if (c) o.insert(o.end(), z.begin(), z.end()); else o.insert(o.end(), b, b + n); escribeArchivo(tex + "/" + std::to_string(k) + ".vdx", o.data(), o.size());
}
static void alfas(const uint8_t* b, uint8_t a[16]) {   // DXT5
    int p[8] = {b[0], b[1]}; if (p[0] > p[1]) for (int k = 1; k < 7; k++) p[1 + k] = ((7 - k) * p[0] + k * p[1]) / 7; else { for (int k = 1; k < 5; k++) p[1 + k] = ((5 - k) * p[0] + k * p[1]) / 5; p[6] = 0; p[7] = 255; }
    uint64_t v = 0; for (int i = 0; i < 6; i++) v |= (uint64_t)b[2 + i] << (8 * i); for (int i = 0; i < 16; i++) a[i] = (uint8_t)p[v >> (3 * i) & 7];
}
struct Col { int c[3]; };
static Col ex(uint32_t c) { return {{(int)(c >> 11 & 31) * 255 / 31, (int)(c >> 5 & 63) * 255 / 63, (int)(c & 31) * 255 / 31}}; }
static Col exv(uint32_t c) { int r = (int)(c >> 11 & 31), g = (int)(c >> 5 & 63), b = (int)(c & 31); return {{r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2}}; }
static uint32_t em(const Col& z) { return (uint32_t)((z.c[0] * 31 + 127) / 255 << 11 | (z.c[1] * 63 + 127) / 255 << 5 | (z.c[2] * 31 + 127) / 255); }
static Col mez(const Col& a, const Col& b, int x, int y, int d) { Col r; for (int i = 0; i < 3; i++) r.c[i] = (x * a.c[i] + y * b.c[i]) / d; return r; }

static void bloque(const uint8_t* B, uint8_t* o) {   // DXT5 -> DXT1 con transparencia de si o no
    uint8_t al[16]; alfas(B, al); int n = 0; for (int i = 0; i < 16; i++) n += al[i] >= 128;
    uint32_t c0 = B[8] | B[9] << 8, c1 = B[10] | B[11] << 8, x; memcpy(&x, B + 12, 4); uint32_t a0 = c0, a1 = c1, ix = x;
    if (n == 16) { if (c0 < c1) { std::swap(a0, a1); ix ^= 0x55555555; } if (c0 == c1) ix = 0; }
    else if (!n) { a0 = a1 = 0; ix = 0xFFFFFFFF; }
    else {
        Col v[4] = {exv(c0), exv(c1)}; v[2] = mez(v[0], v[1], 2, 1, 3); v[3] = mez(v[0], v[1], 1, 2, 3);
        Col e0 = ex(c0), e1 = ex(c1); uint32_t q[4] = {c0, c1, em(mez(e0, e1, 2, 1, 3)), em(mez(e0, e1, 1, 2, 3))}; int64_t mej = INT64_MAX;
        for (int i = 0; i < 4; i++) for (int j = i; j < 4; j++) { uint32_t u0 = std::min(q[i], q[j]), u1 = std::max(q[i], q[j]), bi = 0; Col p[3] = {ex(u0), ex(u1)}; p[2] = mez(p[0], p[1], 1, 1, 2); int64_t er = 0;
            for (int t = 0; t < 16; t++) { const Col& r = v[x >> (2 * t) & 3]; int bd = INT32_MAX, bk = 0; for (int k = 0; k < 3; k++) { int d = 0; for (int c = 0; c < 3; c++) d += (r.c[c] - p[k].c[c]) * (r.c[c] - p[k].c[c]); if (d < bd) { bd = d; bk = k; } }
                if (al[t] >= 128) er += bd; else bk = 3; bi |= (uint32_t)bk << (2 * t); }
            if (er < mej) { mej = er; a0 = u0; a1 = u1; ix = bi; } }
    }
    o[0] = (uint8_t)a0; o[1] = (uint8_t)(a0 >> 8); o[2] = (uint8_t)a1; o[3] = (uint8_t)(a1 >> 8); memcpy(o + 4, &ix, 4);
}

static void compacta(const std::string& vs, const std::function<void(float)>& av) {
    const uint32_t DXT5 = 0x83F3, DXT1 = 0x83F1; const std::string tex = vs + "/tex"; Oct v = leeArchivo(vs + "/game.vsd"); size_t p = 8;
    auto u = [&] { uint32_t x = rd(v, p); p += 4; return x; }; auto cad = [&] { uint32_t n = u(); p += n; };
    cad(); u(); u(); { uint32_t n = u(); p += 4 * (size_t)n; } for (uint32_t n = u(); n; n--) cad();
    const size_t ptex = p; const uint32_t nt = u(); const size_t ptam = p; p += 8 * (size_t)nt; const uint32_t ntp = u();
    struct Dib { uint16_t h[10]; int32_t t; }; static_assert(sizeof(Dib) == 24); if (p + 24 * (size_t)ntp > v.size()) throw Aviso{"Datos cortados."}; std::vector<Dib> T(ntp); memcpy(T.data(), &v[p], 24 * (size_t)ntp); p += 24 * (size_t)ntp; const size_t fin = p;
    std::vector<Lam> P(nt); std::vector<Oct> A(nt);
    for (uint32_t k = 0; k < nt; k++) { P[k] = leeLam(tex + "/" + std::to_string(k) + ".vdx"); Lam& l = P[k]; if (l.fmt != DXT5) throw Aviso{"Textura de un tipo inesperado."}; A[k].resize((size_t)l.w * l.h);
        for (int b = 0; b < l.w / 4 * (l.h / 4); b++) { uint8_t a[16]; alfas(&l.b[16 * (size_t)b], a); int x = b % (l.w / 4) * 4, y = b / (l.w / 4) * 4; for (int i = 0; i < 16; i++) A[k][(size_t)(y + i / 4) * l.w + x + i % 4] = a[i]; } }
    // dibujos con transparencias suaves: se copian tal cual a laminas nuevas, por estantes y en bloques de 4
    typedef std::array<int, 5> Caja; std::vector<std::pair<Caja, std::vector<uint32_t>>> S; std::map<Caja, size_t> dS;
    for (uint32_t i = 0; i < ntp; i++) { const Dib& t = T[i]; if (t.t < 0) continue; if ((uint32_t)t.t >= nt) throw Aviso{"Datos inesperados."}; const Lam& l = P[t.t]; bool s = false;
        for (int y = t.h[1]; y < std::min(t.h[1] + t.h[3], l.h) && !s; y++) for (int x = t.h[0]; x < std::min(t.h[0] + t.h[2], l.w); x++) { int a = A[t.t][(size_t)y * l.w + x]; if (a > 8 && a < 247) { s = true; break; } }
        if (!s) continue; Caja c{t.t, t.h[0], t.h[1], t.h[2], t.h[3]}; auto [it, nuevo] = dS.emplace(c, S.size()); if (nuevo) S.push_back({c, {}}); S[it->second].second.push_back(i); }
    std::stable_sort(S.begin(), S.end(), [](auto& a, auto& b) { return a.first[4] > b.first[4]; });
    struct Est { int n, y, h, x; }; std::vector<Est> E; std::vector<Oct> N; const int L = 512;
    for (auto& [c, usan] : S) { int bx0 = c[1] / 4, by0 = c[2] / 4, bx1 = (c[1] + c[3] + 3) / 4, by1 = (c[2] + c[4] + 3) / 4, bw = bx1 - bx0 + 1, bh = by1 - by0 + 1; Est* e = nullptr;
        for (auto& q : E) if (q.h >= bh && q.x + bw <= L) { e = &q; break; }
        if (!e) { int n = (int)N.size() - 1, y = 0; for (auto& q : E) if (q.n == n) y = std::max(y, q.y + q.h); if (n < 0 || y + bh > L) { N.emplace_back((size_t)L * L * 16); n++; y = 0; } E.push_back({n, y, bh, 0}); e = &E.back(); }
        const Lam& l = P[c[0]]; for (int y = by0; y < by1; y++) memcpy(&N[e->n][((size_t)(e->y + y - by0) * L + e->x) * 16], &l.b[((size_t)y * (l.w / 4) + bx0) * 16], 16 * (size_t)(bx1 - bx0));
        for (uint32_t i : usan) { T[i].h[0] = (uint16_t)(e->x * 4 + c[1] % 4); T[i].h[1] = (uint16_t)(e->y * 4 + c[2] % 4); T[i].t = (int32_t)nt + e->n; } e->x += bw; }
    std::vector<int> H; for (size_t n = 0; n < N.size(); n++) { int m = 0, h = 4; for (auto& q : E) if (q.n == (int)n) m = std::max(m, (q.y + q.h) * 4); while (h < m) h *= 2; H.push_back(h); }
    std::atomic<uint32_t> sig{0}, hechas{0}; std::mutex cj; std::string fallo; const uint32_t total = nt + (uint32_t)N.size();
    auto curra = [&] { for (uint32_t k; (k = sig++) < total;) { try { if (k < nt) { const Lam& l = P[k]; size_t n = l.b.size() / 16; Oct o(8 * n); for (size_t i = 0; i < n; i++) bloque(&l.b[16 * i], &o[8 * i]); guardaLam(tex, (int)k, l.w, l.h, DXT1, o.data(), o.size()); }
            else guardaLam(tex, (int)k, 2048, H[k - nt], DXT5, N[k - nt].data(), (size_t)L * 16 * (H[k - nt] / 4)); } catch (Aviso& a) { std::lock_guard<std::mutex> g(cj); fallo = a.t; } hechas++; std::lock_guard<std::mutex> g(cj); av((float)hechas / (float)total); } };
    std::vector<std::thread> hilos; for (unsigned i = 0; i < std::min(4u, std::max(1u, std::thread::hardware_concurrency() / 2)); i++) hilos.emplace_back(curra); for (auto& h : hilos) h.join(); if (!fallo.empty()) throw Aviso{fallo};
    Oct o(v.begin(), v.begin() + (long long)ptex); auto pon = [&](const void* d, size_t n) { o.insert(o.end(), (const uint8_t*)d, (const uint8_t*)d + n); }; auto pu = [&](uint32_t x) { pon(&x, 4); };
    pu(total); pon(&v[ptam], 8 * (size_t)nt); for (int h : H) { pu(2048); pu((uint32_t)h); } pu(ntp); pon(T.data(), 24 * (size_t)ntp); pon(v.data() + fin, v.size() - fin); escribeArchivo(vs + "/game.vsd", o.data(), o.size());
    std::string m = std::to_string(total) + "\r\n"; escribeArchivo(tex + "/compacto.ok", m.data(), m.size());
}

void preparaDatos(const std::string& rec, const std::string& vsdata, const std::function<void(int, float)>& av) {
    const std::string ios = rec + "/game.ios", raiz = vsdata.substr(0, vsdata.rfind('/')); std::string err;   // convertGame crea raiz/vsdata
    if (!vs::convertGame(ios, rec, raiz, [&](const char*, float f) { av(0, f); }, err)) throw Aviso{"No se pueden preparar los datos: " + err};
    extensiones(ios, vsdata + "/ext.tsv"); compacta(vsdata, [&](float f) { av(1, f); });
}
