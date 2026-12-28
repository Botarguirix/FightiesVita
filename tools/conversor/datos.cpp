// Datos del juego para la Vita: el convertidor del motor (convert.cpp) mas extensiones.py y compactar_tex.py pasados a C++ (mismos octetos).
#include "datos.h"
#include "../../runner/src/convert.h"
#include "../../runner/src/lz4lite.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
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
    std::vector<Lam> P(nt);
    for (uint32_t k = 0; k < nt; k++) { P[k] = leeLam(tex + "/" + std::to_string(k) + ".vdx"); Lam& l = P[k]; if (l.fmt != DXT5) throw Aviso{"Textura de un tipo inesperado."}; }
    // alfa de un punto, decodificando su bloque al pedirlo (guardar el alfa de todas las laminas no cabe en la Vita)
    const uint8_t* visto = nullptr; uint8_t va[16]; auto alfa = [&](const Lam& l, int x, int y) { const uint8_t* b = &l.b[((size_t)(y / 4) * (l.w / 4) + x / 4) * 16]; if (b != visto) { alfas(b, va); visto = b; } return (int)va[y % 4 * 4 + x % 4]; };
    // dibujos con transparencias suaves: se copian tal cual a laminas nuevas, por estantes y en bloques de 4
    typedef std::array<int, 5> Caja; std::vector<std::pair<Caja, std::vector<uint32_t>>> S; std::map<Caja, size_t> dS;
    for (uint32_t i = 0; i < ntp; i++) { const Dib& t = T[i]; if (t.t < 0) continue; if ((uint32_t)t.t >= nt) throw Aviso{"Datos inesperados."}; const Lam& l = P[t.t]; bool s = false;
        for (int y = t.h[1]; y < std::min(t.h[1] + t.h[3], l.h) && !s; y++) for (int x = t.h[0]; x < std::min(t.h[0] + t.h[2], l.w); x++) { int a = alfa(l, x, y); if (a > 8 && a < 247) { s = true; break; } }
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
    auto curra = [&] { for (uint32_t k; (k = sig++) < total;) { try { if (k < nt) { const Lam& l = P[k]; size_t n = l.b.size() / 16; Oct o(8 * n); for (size_t i = 0; i < n; i++) bloque(&l.b[16 * i], &o[8 * i]); guardaLam(tex, (int)k, l.w, l.h, DXT1, o.data(), o.size()); Oct().swap(P[k].b); }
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

std::string sha256(const std::vector<uint8_t>& d) {
    static const uint32_t K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; auto rr = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    auto blo = [&](const uint8_t* p) { uint32_t w[64], v[8]; for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | p[4 * i + 1] << 16 | p[4 * i + 2] << 8 | p[4 * i + 3];
        for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(v, h, 32); for (int i = 0; i < 64; i++) { uint32_t t = v[7] + (rr(v[4], 6) ^ rr(v[4], 11) ^ rr(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i], u = (rr(v[0], 2) ^ rr(v[0], 13) ^ rr(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2])); memmove(v + 1, v, 28); v[4] += t; v[0] = t + u; }
        for (int i = 0; i < 8; i++) h[i] += v[i]; };
    size_t n = d.size(), k = 0; for (; k + 64 <= n; k += 64) blo(&d[k]);
    uint8_t z[128] = {}; size_t r = n - k; if (r) memcpy(z, &d[k], r); z[r] = 0x80; size_t m = r < 56 ? 64 : 128; for (int i = 0; i < 8; i++) z[m - 1 - i] = (uint8_t)((uint64_t)n * 8 >> (8 * i)); blo(z); if (m == 128) blo(z + 64);
    char s[65]; for (int i = 0; i < 8; i++) sprintf(s + 8 * i, "%08x", h[i]); return s;
}
