// Funciones del motor que usa Fighties y no usaban los juegos anteriores del runner.
#include "runtime.h"
#include "bgio.h"
#include "gfx.h"
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>

namespace vs {
extern int gWinW, gWinH;
int momoSurfHandle(int id);   // fn_momo.cpp

// ------------------------------------------------------------------ matematicas y recursos
VS_FN(arctan) { return Value(std::atan(a[0].num())); }
VS_FN(radtodeg) { return Value(a[0].num() * 57.295779513082323); }
VS_FN(sprite_exists) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.sprites.size() ? 1.0 : 0.0); }

VS_FN(sqrt) { double v = a[0].num(); return Value(v > 0 ? std::sqrt(v) : 0.0); }
// (superficie, x, y, ancho, alto, quitar fondo, suavizar, origen x, origen y): copia ese trozo a un sprite nuevo de un fotograma
VS_FN(sprite_create_from_surface) {
    int src = momoSurfHandle(a[0].ival()), w = a[3].ival(), h = a[4].ival(); if (!src || w <= 0 || h <= 0) return Value(-1.0);
    int dst = gfx::surfaceCreate(w, h); if (dst == -1) return Value(-1.0);
    gfx::surfaceSetTarget(dst); gfx::clearAlpha(0, 0); gfx::setBlendExt(2, 1);   // copia tal cual, con su alfa
    float x = (float)a[1].num(), y = (float)a[2].num(), W = (float)w, H = (float)h;
    float xy[8] = {0, 0, W, 0, W, H, 0, H}, uv[8] = {x, y, x + W, y, x + W, y + H, x, y + H}; uint32_t c4[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
    gfx::quad(src, xy, uv, c4, 1); gfx::surfaceResetTarget(); gfx::setBlend(0); g.blendMode = 0;
    RSprite s; s.name = "superficie"; s.w = w; s.h = h; s.ox = a[7].ival(); s.oy = a[8].ival(); s.bl = s.bt = 0; s.br = w - 1; s.bb = h - 1; s.precise = false;
    SFrame f; f.tex = dst; f.texW = w; f.texH = h; f.sx = f.sy = 0; f.sw = w; f.sh = h; f.tx = f.ty = 0; f.bw = w; f.bh = h; s.frames.push_back(f);
    g.sprites.push_back(std::move(s)); return Value((double)(g.sprites.size() - 1));
}

// ------------------------------------------------------------------ texto
VS_FN(draw_text_transformed) {
    uint32_t k = g.drawColour; g.drawText(a[0].num(), a[1].num(), a[2].toString(), a[3].num(), a[4].num(), a[5].num(), k, k, k, k, g.drawAlpha, -1, -1); return Value();
}
VS_FN(draw_text_ext_transformed) {
    uint32_t k = g.drawColour; g.drawText(a[0].num(), a[1].num(), a[2].toString(), a[5].num(), a[6].num(), a[7].num(), k, k, k, k, g.drawAlpha, a[3].num(), a[4].num()); return Value();
}

// ------------------------------------------------------------------ listas y mapas
static std::vector<Value>* lst(Game& g, const Value& v) { int i = v.ival(); return i >= 0 && i < (int)g.dsLists.size() ? g.dsLists[i].get() : nullptr; }
static std::map<std::string, Value>* mp(Game& g, const Value& v) { int i = v.ival(); return i >= 0 && i < (int)g.dsMaps.size() ? g.dsMaps[i].get() : nullptr; }
VS_FN(ds_list_insert) { auto* l = lst(g, a[0]); int k = a[1].ival(); if (l && k >= 0) { if (k > (int)l->size()) l->resize(k, Value(0.0)); l->insert(l->begin() + k, a[2]); } return Value(); }
static Value lset(Game& g, Value* a) { auto* l = lst(g, a[0]); int k = a[1].ival(); if (l && k >= 0) { if (k >= (int)l->size()) l->resize(k + 1, Value(0.0)); (*l)[k] = a[2]; } return Value(); }
VS_FN(ds_list_set) { return lset(g, a); }
VS_FN(ds_list_set_post) { lset(g, a); return a[2]; }
VS_FN(ds_map_size) { auto* m = mp(g, a[0]); return Value(m ? (double)m->size() : 0.0); }
// ds_map_write / ds_map_read: texto hexadecimal, como GMS 1.4: 0x192, cantidad y parejas (tipo 0 = real de 8 bytes, 1 = texto con longitud)
static void hx(std::string& o, const void* p, size_t n) { static const char* d = "0123456789ABCDEF"; for (size_t k = 0; k < n; k++) { uint8_t c = ((const uint8_t*)p)[k]; o += d[c >> 4]; o += d[c & 15]; } }
static void hv(std::string& o, const Value& v) {
    int32_t t = v.isStr(); hx(o, &t, 4);
    if (t) { std::string s = v.toString(); int32_t n = (int32_t)s.size(); hx(o, &n, 4); hx(o, s.data(), s.size()); } else { double d = v.num(); hx(o, &d, 8); }
}
VS_FN(ds_map_write) {
    auto* m = mp(g, a[0]); std::string o; if (!m) return Value::str(o);
    int32_t h = 0x192, k = (int32_t)m->size(); hx(o, &h, 4); hx(o, &k, 4);
    for (auto& e : *m) { hv(o, Value::str(e.first)); hv(o, e.second); }
    return Value::str(o);
}
VS_FN(ds_map_read) {
    auto* m = mp(g, a[0]); if (!m) return Value();
    std::string s = a[1].toString(), b; auto dg = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 0; };
    for (size_t k = 0; k + 1 < s.size(); k += 2) b += (char)(dg(s[k]) << 4 | dg(s[k + 1]));
    size_t p = 0; bool ok = true; auto rd = [&](void* d, size_t n) { if (n > b.size() - p) { ok = false; memset(d, 0, n); } else { memcpy(d, &b[p], n); p += n; } };
    auto val = [&]() { int32_t t; rd(&t, 4); if (t == 1) { int32_t n; rd(&n, 4); if (!ok || n < 0 || (size_t)n > b.size() - p) { ok = false; return Value(0.0); } std::string r = b.substr(p, n); p += n; return Value::str(r); } double d; rd(&d, 8); return Value(d); };
    int32_t h, cnt; rd(&h, 4); rd(&cnt, 4); if (!ok || h != 0x192) { g.warnOnce("ds_map_read: datos no validos"); return Value(); }
    m->clear(); for (int32_t k = 0; k < cnt && ok; k++) { std::string key = val().toString(); Value v = val(); if (ok) (*m)[key] = v; }
    return Value();
}
VS_FN(file_copy) { std::string t; if (bgio::read(g.savePath(a[0].toString()), t)) bgio::write(g.savePath(a[1].toString()), t); return Value(); }

// ------------------------------------------------------------------ pantalla, mando y sonido
VS_FN(window_get_x) { return Value(0.0); }
VS_FN(window_get_y) { return Value(0.0); }
VS_FN(window_set_position) { return Value(); }
VS_FN(joystick_zpos) { return Value(0.0); }
VS_FN(application_surface_enable) { return Value(); }
VS_FN(buffer_create) { return Value(-1.0); }   // solo lo pide el juego en linea
static double gRefAlfa = 0;   // con referencia 0 solo se descartan puntos ya transparentes: no cambia la imagen
VS_FN(draw_set_alpha_test) { if (a[0].truthy()) g.warnOnce("draw_set_alpha_test(1): referencia " + std::to_string((int)gRefAlfa)); return Value(); }
VS_FN(draw_set_alpha_test_ref_value) { gRefAlfa = a[0].num(); if (gRefAlfa > 0) g.warnOnce("draw_set_alpha_test_ref_value: " + std::to_string((int)gRefAlfa)); return Value(); }

// ------------------------------------------------------------------ Steam: sin conexion
VS_FN(steam_file_exists) { return Value(0.0); }
VS_FN(steam_file_write) { return Value(0.0); }
VS_FN(steam_get_quota_free) { return Value(0.0); }
VS_FN(steam_get_persona_name) { return Value::str("Vita"); }
VS_FN(steam_get_user_steam_id) { return Value(0.0); }
} // namespace vs
