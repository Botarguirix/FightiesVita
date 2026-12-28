#include "imagenes.h"
#include <algorithm>
#include <cstring>
#include <zlib.h>
#include "../../runner/third_party/stb_image.h"
typedef std::vector<uint8_t> Oct;

static Oct escala(const uint8_t* s, int sw, int sh, int w, int h) {   // media del area que cubre cada punto (RGB)
    Oct o((size_t)w * h * 3);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int x0 = x * sw / w, x1 = std::max(x0 + 1, (x + 1) * sw / w), y0 = y * sh / h, y1 = std::max(y0 + 1, (y + 1) * sh / h); uint64_t t[3] = {}, n = 0;
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++, n++) for (int c = 0; c < 3; c++) t[c] += s[((size_t)j * sw + i) * 3 + c];
        for (int c = 0; c < 3; c++) o[((size_t)y * w + x) * 3 + c] = (uint8_t)((t[c] + n / 2) / n); }
    return o;
}
struct Color { int c[3]; uint32_t n; };
static std::vector<Color> paleta(const Oct& p) {   // corte por la mediana sobre 32x32x32 colores
    std::vector<uint32_t> h(32768); std::vector<uint64_t> s(32768 * 3);
    for (size_t i = 0; i < p.size(); i += 3) { int k = p[i] >> 3 << 10 | p[i + 1] >> 3 << 5 | p[i + 2] >> 3; h[k]++; for (int c = 0; c < 3; c++) s[k * 3 + c] += p[i + c]; }
    std::vector<std::vector<Color>> cajas(1); for (int k = 0; k < 32768; k++) if (h[k]) cajas[0].push_back({{(int)(s[k * 3] / h[k]), (int)(s[k * 3 + 1] / h[k]), (int)(s[k * 3 + 2] / h[k])}, h[k]});
    while (cajas.size() < 256) {
        int cual = -1, eje = 0; uint64_t peor = 0;
        for (size_t b = 0; b < cajas.size(); b++) { if (cajas[b].size() < 2) continue; uint64_t n = 0; for (auto& c : cajas[b]) n += c.n;
            for (int e = 0; e < 3; e++) { int a = 255, z = 0; for (auto& c : cajas[b]) { a = std::min(a, c.c[e]); z = std::max(z, c.c[e]); } if ((uint64_t)(z - a) * n > peor) { peor = (uint64_t)(z - a) * n; cual = (int)b; eje = e; } } }
        if (cual < 0) break;
        auto v = cajas[cual]; std::sort(v.begin(), v.end(), [eje](const Color& a, const Color& b) { return a.c[eje] < b.c[eje]; });
        uint64_t n = 0, m = 0; for (auto& c : v) n += c.n; size_t k = 0; while (k + 1 < v.size() && (m + v[k].n) * 2 <= n) m += v[k++].n; if (!k) k = 1;
        cajas[cual].assign(v.begin(), v.begin() + (long long)k); cajas.push_back({v.begin() + (long long)k, v.end()});
    }
    std::vector<Color> r; for (auto& b : cajas) { uint64_t t[3] = {}, n = 0; for (auto& c : b) { n += c.n; for (int e = 0; e < 3; e++) t[e] += (uint64_t)c.c[e] * c.n; } if (n) r.push_back({{(int)(t[0] / n), (int)(t[1] / n), (int)(t[2] / n)}, 1}); }
    return r;
}
static void trozo(Oct& o, const char* tipo, const Oct& d) {
    auto be = [&](uint32_t v) { for (int i = 24; i >= 0; i -= 8) o.push_back((uint8_t)(v >> i)); };
    be((uint32_t)d.size()); size_t ini = o.size(); o.insert(o.end(), tipo, tipo + 4); o.insert(o.end(), d.begin(), d.end()); be((uint32_t)crc32(0, &o[ini], (uInt)(o.size() - ini)));
}
Oct imagenVita(const Oct& original, int w, int h) {
    int sw, sh, n; uint8_t* s = stbi_load_from_memory(original.data(), (int)original.size(), &sw, &sh, &n, 3); if (!s) throw Aviso{"Una de tus imagenes no se puede leer (usa PNG o JPG)."};
    Oct p = escala(s, sw, sh, w, h); stbi_image_free(s); std::vector<Color> pal = paleta(p); Oct lin; std::vector<float> err((size_t)(w + 2) * 3 * 2);
    for (int y = 0; y < h; y++) { float* aqui = &err[(size_t)(y & 1) * (w + 2) * 3]; float* sig = &err[(size_t)(!(y & 1)) * (w + 2) * 3]; std::fill(sig, sig + (w + 2) * 3, 0.f); lin.push_back(0);
        for (int x = 0; x < w; x++) { int v[3]; for (int c = 0; c < 3; c++) v[c] = std::max(0, std::min(255, (int)(p[((size_t)y * w + x) * 3 + c] + aqui[(x + 1) * 3 + c])));
            int mej = 0, md = 1 << 30; for (size_t k = 0; k < pal.size(); k++) { int d = 0; for (int c = 0; c < 3; c++) d += (v[c] - pal[k].c[c]) * (v[c] - pal[k].c[c]); if (d < md) { md = d; mej = (int)k; } }
            lin.push_back((uint8_t)mej);
            for (int c = 0; c < 3; c++) { float e = (float)(v[c] - pal[mej].c[c]); aqui[(x + 2) * 3 + c] += e * 7 / 16; sig[x * 3 + c] += e * 3 / 16; sig[(x + 1) * 3 + c] += e * 5 / 16; sig[(x + 2) * 3 + c] += e / 16; } } }
    Oct o = {137, 80, 78, 71, 13, 10, 26, 10}, cab = {0, 0, (uint8_t)(w >> 8), (uint8_t)w, 0, 0, (uint8_t)(h >> 8), (uint8_t)h, 8, 3, 0, 0, 0}, tabla(768);
    for (size_t k = 0; k < pal.size(); k++) for (int c = 0; c < 3; c++) tabla[k * 3 + c] = (uint8_t)pal[k].c[c];
    uLongf l = compressBound((uLong)lin.size()); Oct z(l); compress2(z.data(), &l, lin.data(), (uLong)lin.size(), 9); z.resize(l);
    trozo(o, "IHDR", cab); trozo(o, "PLTE", tabla); trozo(o, "IDAT", z); trozo(o, "IEND", {}); return o;
}
