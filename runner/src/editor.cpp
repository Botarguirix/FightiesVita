// Fighties: el editor de niveles del juego solo admite raton y teclado. Aqui el mando y la pantalla tactil hacen de raton.
//   palanca izquierda: mover el puntero    X: clic izquierdo (poner / elegir)    O: clic derecho (quitar / volver)
//   triangulo: clic central    L / R: teclas Z / X (zoom)    cruceta y palanca derecha: flechas    START: salir
//   pantalla tactil: puntero y clic izquierdo; con un segundo dedo, clic derecho
#include "runtime.h"
#include "gfx.h"
#include "yyc.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace vs {
static float gMx = 480, gMy = 272; static bool gMDown[4] = {}, gMPrev[4] = {}; static int gVisible = 0;
static int gToqueN = 0; static bool gToque = false, gToque2 = false; static float gTx = 0, gTy = 0;
extern int gWinW, gWinH;
void overlayBegin(Game& g); void overlayRect(float x1, float y1, float x2, float y2, uint32_t bgr, float alpha);
void ratonToque(bool uno, bool dos, float x, float y) { gToque = uno; gToque2 = dos; gToqueN = uno ? gToqueN + 1 : 0; if (uno) { gTx = x; gTy = y; } }   // en pixeles de 960x544
void ratonPoner(float x, float y, int botones) { gMx = x; gMy = y; for (int k = 1; k < 4; k++) gMDown[k] = botones & (1 << (k - 1)); }   // raton del PC
bool editorActivo(Game& g) {
    static int o = -2; if (o == -2) { o = -1; for (size_t k = 0; k < g.d.objects.size(); k++) if (g.d.objects[k].name == "o_EditorScreen") o = (int)k; }
    return o >= 0 && g.firstOf(o) != nullptr;
}
void editorEntrada(Game& g) {   // tras leer el mando y antes de Game::inputBeginFrame
    static bool teclas = false; static const int kT[6] = {37, 38, 39, 40, 90, 88};
    // global 0 = "joystickon" (opción CONTROLLER INPUT). A 1 el juego de Mac lee un joystick antiguo que no existe y deja de
    // leer el mando: con cualquier partida guardada se quedaba en la portada. En la Vita solo hay mando: siempre 0.
    yycGlobalSet(0, 0);
    for (int k = 1; k < 4; k++) gMPrev[k] = gMDown[k];
    if (!editorActivo(g)) {
        if (teclas) { teclas = false; for (int k : kT) g.in.virt[k] = false; for (bool& b : gMDown) b = false; }
        gVisible = 0; return;
    }
    auto& in = g.in;
    static const char* gui = std::getenv("VS_RATON");   // pruebas en PC: "fotograma,x,y,boton;..." (cada clic dura 6)
    if (gui) {
        for (int k = 1; k < 4; k++) gMDown[k] = false;
        for (const char* q = gui; q && *q; q = std::strchr(q, ';') ? std::strchr(q, ';') + 1 : nullptr) {
            int f, x, y, b; if (std::sscanf(q, "%d,%d,%d,%d", &f, &x, &y, &b) == 4 && g.frame >= f && g.frame < f + 6) { gMx = x; gMy = y; if (b > 0 && b < 4 && g.frame > f) gMDown[b] = true; gVisible = 1; }
        }
        return;
    }
    if (!in.gpConnected) return;
    teclas = true; if (!gVisible) gVisible = 1;
    float ax = in.gpAxis[0], ay = in.gpAxis[1], m = std::sqrt(ax * ax + ay * ay);
    if (m > 0.15f) { float v = 2 + 10 * m * m; gMx += ax * v; gMy += ay * v; gVisible = 1; }
    if (gToque) { gMx = gTx; gMy = gTy; }
    gMx = std::max(0.f, std::min(959.f, gMx)); gMy = std::max(2.f, std::min(541.f, gMy));
    bool* p = in.gpBtn;
    // el clic del dedo llega 2 fotogramas despues de mover el puntero: el editor necesita verlo encima antes de pulsar
    gMDown[1] = p[0] || (gToqueN > 2 && !gToque2); gMDown[2] = p[1] || (gToqueN > 2 && gToque2); gMDown[3] = p[3];
    in.virt[37] = p[14] || in.gpAxis[2] < -0.5f; in.virt[39] = p[15] || in.gpAxis[2] > 0.5f;
    in.virt[38] = p[12] || in.gpAxis[3] < -0.5f; in.virt[40] = p[13] || in.gpAxis[3] > 0.5f;
    in.virt[90] = p[4]; in.virt[88] = p[5];
    bool salir = p[9]; for (int k = 0; k < 16; k++) p[k] = false; p[1] = salir; for (float& a : in.gpAxis) a = 0;
}
void editorPuntero(Game& g) {
    if (!gVisible || !editorActivo(g)) return;
    overlayBegin(g); float e = gWinW / 960.f, x = gMx * e, y = gMy * e;
    for (int k = 0; k < 2; k++) { float a = k ? 1 : 3, l = k ? 9 : 11; uint32_t c = k ? 0xFFFFFF : 0; overlayRect(x - l, y - a, x + l, y + a, c, 1); overlayRect(x - a, y - l, x + a, y + l, c, 1); }
}
double ratonCoord(Game& g, bool eje) {   // mouse_x / mouse_y: de la pantalla (960x540 centrada en 960x544) a la sala
    const double fx = gMx / 960.0, fy = (gMy - 2) / 540.0;
    if (!g.viewsEnabled) return eje ? fy * g.roomH : fx * g.roomW;
    // El editor tiene dos vistas: la 0 pinta el nivel (3000x1500) en un recuadro y la 1 ocupa toda la pantalla (botones). Su
    // lógica espera las coordenadas de la que ocupa la pantalla y calcula ella la casilla: se usa la del puerto más grande.
    const ViewState* v = &g.views[0];
    for (auto& q : g.views) if (q.visible && (double)q.wport * q.hport > (double)v->wport * v->hport) v = &q;
    return eje ? v->yview + fy * v->hview : v->xview + fx * v->wview;
}
static bool bot(int b, int modo) {
    auto uno = [&](int k) { return modo == 0 ? gMDown[k] : modo == 1 ? gMDown[k] && !gMPrev[k] : !gMDown[k] && gMPrev[k]; };
    if (b == -1) return uno(1) || uno(2) || uno(3);
    if (b == 0) return !(uno(1) || uno(2) || uno(3));
    return b >= 1 && b <= 3 && uno(b);
}
VS_FN(mouse_check_button) { return Value(bot(a[0].ival(), 0) ? 1.0 : 0.0); }
VS_FN(mouse_check_button_pressed) { return Value(bot(a[0].ival(), 1) ? 1.0 : 0.0); }
VS_FN(mouse_check_button_released) { return Value(bot(a[0].ival(), 2) ? 1.0 : 0.0); }
} // namespace vs
