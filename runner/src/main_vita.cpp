// Plataforma PS Vita: vitaGL, SceCtrl (como mando XInput para el juego), SceAudioOut, datos en ux0:data/valdis.
//
//   ux0:data/valdis/vsdata/   game.vsd + tex/ + snd/   (generado en PC con tools/build_vsdata.py)
//   ux0:data/valdis/game/     data_1/ data_2/ data_5/ music_*.ogg  (copiados de tu carpeta de Steam)
//   ux0:data/valdis/save/     partidas (.ini) y vsrunner.log
//
// Controles (mando del juego): Cruz=face1 Circulo=face2 Cuadrado=face3 Triangulo=face4, L/R fisicos = L2/R2
// (gatillos), panel trasero izquierda/derecha = L1/R1 (hombros), Select/Start, cruceta y stick izquierdo.
#ifdef PERFIL_GEN
extern "C" void perfil_guarda(const char*);
#endif
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/stat.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/dirent.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <psp2/pvf.h>
#include <vitaGL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <malloc.h>
#include <cstring>
#include <functional>
#include "sysmutex.h"
#include <pthread.h>
#include "convert.h"
#include "runtime.h"
#include "bgio.h"
#include "gfx.h"
#include "debugtour.h"
#include "audio.h"
#include "red.h"
#include <psp2/appmgr.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include "yyc.h"

// 120 MB: con el codigo nativo (AOT, ~36 MB de ejecutable) 150 MB dejaban el proceso sin memoria antes de main
// Momodora: + 32 MiB de memoria del invitado (logica YYC traducida) + lectura del ejecutable de Mac (22 MB, temporal)
int _newlib_heap_size_user = 130 * 1024 * 1024;   // 170 MB: la Vita no arrancaba el proceso (caida antes de main)   // pico medido 88 MB (recorrido de Vladyn); lo demas va a vitaGL (texturas)
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024; // scripts GML anidados (script_execute en cascada)

namespace vs { extern bool gHayRed; extern int gPideRed; extern int gWinW, gWinH; extern std::vector<std::string> gLangDirs; extern double (*gVsdClock)(); extern double gVsdReadMs, gVsdParseMs; extern std::string gFontCachePath; }
namespace vs { void geomTouchObj(int obj); extern uint64_t gGeomEpoch; }
using namespace vs;

// Momodora (ruta mixta): datos preparados en el PC (vsdata), musica en game/music, ejecutable de Mac para la logica
static constexpr const char* kRoot = "ux0:data/fighties";
static volatile bool gAudioRun = false;

static int audioThread(SceSize, void*) {
    const int grain = 1024;
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, grain, audio::kRate, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) return 0;
    int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
    sceAudioOutSetVolume(port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
    static int16_t buf[2][grain * 2];
    int which = 0;
    // Cada ~15 s deja en el registro el coste de mezclar (por frame de 16,7 ms; corre en su propio hilo) y el pico de la señal
    uint64_t us = 0, maxUs = 0; int bloques = 0, conSenal = 0, pico = 0;
    while (gAudioRun) {
        uint64_t t = sceKernelGetProcessTimeWide();
        audio::mix(buf[which], grain);
        t = sceKernelGetProcessTimeWide() - t; us += t; if (t > maxUs) maxUs = t;
        int m = 0; for (int i = 0; i < grain * 2; i++) m = std::max(m, std::abs((int)buf[which][i]));
        if (m > 0) conSenal++; pico = std::max(pico, m);
        if (++bloques == 650) {
            double porFrame = (double)us / bloques / 1000.0 * (audio::kRate / 60.0) / grain;
            vs::logf("[audio] mezcla %.2f ms por frame (peor bloque %.1f ms), pico %d de 32767, %d de %d bloques con sonido\n", porFrame, maxUs / 1000.0, pico, conSenal, bloques);
            us = maxUs = 0; bloques = conSenal = pico = 0;
            static uint64_t ocio[4], antes = 0; SceKernelSystemInfo si{}; si.size = sizeof si;
            if (sceKernelGetSystemInfo(&si) >= 0) {
                uint64_t ahora = sceKernelGetProcessTimeWide(); int c[4];
                for (int i = 0; i < 4; i++) { uint64_t v = si.cpuInfo[i].idleClock; c[i] = antes ? std::max(0, 100 - (int)((v - ocio[i]) * 100 / std::max<uint64_t>(1, ahora - antes))) : 0; ocio[i] = v; }
                if (antes) vs::logf("[nucleos] carga 0=%d%% 1=%d%% 2=%d%% 3=%d%% | CPU %d MHz GPU %d MHz\n", c[0], c[1], c[2], c[3], scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency());
                antes = ahora;
            }
        }
        sceAudioOutOutput(port, buf[which]); which ^= 1;
    }
    sceAudioOutOutput(port, nullptr);
    sceAudioOutReleasePort(port);
    return 0;
}

static void showError(const std::string& msg) {
    SceMsgDialogUserMessageParam user{};
    user.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
    user.msg = (const SceChar8*)msg.c_str();
    SceMsgDialogParam param; sceMsgDialogParamInit(&param);
    param.mode = SCE_MSG_DIALOG_MODE_USER_MSG; param.userMsgParam = &user;
    if (sceMsgDialogInit(&param) < 0) return;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    sceMsgDialogTerm();
}

// Primer arranque: convierte los archivos originales de Steam (data.win, imagenes) a los datos del runner.
// Corre en un hilo; el principal mantiene viva la barra de progreso nativa del sistema.
struct ConvJob {
    vs::SysMutex mx; std::string what = "Iniciando..."; float frac = 0; bool done = false, ok = false;
    std::string err;
    std::function<bool(const vs::ConvertProgress&, std::string&)> work;
};
static void* convThread(void* p) {
    ConvJob* j = (ConvJob*)p;
    std::string err;
    bool ok = j->work([j](const char* w, float f) { vs::SysLock lk(j->mx); j->what = w; j->frac = f; }, err);
    vs::SysLock lk(j->mx);
    j->ok = ok; j->err = err; j->done = true;
    return nullptr;
}

// trabajo largo en un hilo con la barra de progreso nativa del sistema (conversion, recompresion de texturas)
static bool runJob(const char* kTitle, std::function<bool(const vs::ConvertProgress&, std::string&)> work, std::string& err) {
    static ConvJob job;
    { vs::SysLock lk(job.mx); job.what = "Iniciando..."; job.frac = 0; job.done = job.ok = false; job.err.clear(); }
    job.work = std::move(work);
    SceMsgDialogProgressBarParam pb{};
    pb.barType = SCE_MSG_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE;
    pb.msg = (const SceChar8*)kTitle;
    SceMsgDialogParam param; sceMsgDialogParamInit(&param);
    param.mode = SCE_MSG_DIALOG_MODE_PROGRESS_BAR; param.progBarParam = &pb;
    bool dlg = sceMsgDialogInit(&param) >= 0;

    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1024 * 1024);
    pthread_t th;
    if (pthread_create(&th, &at, convThread, &job) != 0) { if (dlg) sceMsgDialogTerm(); err = "no se pudo crear el hilo de conversion"; return false; }
    std::string lastWhat; int lastPct = -1;
    for (;;) {
        std::string what; float frac; bool done;
        { vs::SysLock lk(job.mx); what = job.what; frac = job.frac; done = job.done; }
        if (done) break;
        int pct = (int)(frac * 100.f);
        if (dlg) {
            if (pct != lastPct) { sceMsgDialogProgressBarSetValue(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, pct); lastPct = pct; }
            if (what != lastWhat) {
                std::string m = std::string(kTitle) + "\n\n" + what;
                sceMsgDialogProgressBarSetMsg(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, (const SceChar8*)m.c_str());
                lastWhat = what;
            }
        }
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
        glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE);
    }
    pthread_join(th, nullptr);
    if (dlg) {
        sceMsgDialogClose();
        while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) { glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
        sceMsgDialogTerm();
    }
    err = job.err;
    return job.ok;
}

// Entrada: game/game.ios (Mac, el mismo que usa el PC) o game/data.win. Salida: root/vsdata (y root/game ya existe).
static bool runConversion(const std::string& root, const std::string& gameDir, std::string& err) {
    SceIoStat st;
    std::string src = gameDir + "/game.ios";
    if (sceIoGetstat(src.c_str(), &st) < 0) src = gameDir + "/data.win";
    return runJob("Preparando los datos del juego a partir de tus archivos de Steam.\nSolo se hace la primera vez; puede tardar unos minutos.\nNo cierres la aplicacion.",
                  [src, root, gameDir](const vs::ConvertProgress& p, std::string& e) { return vs::convertGame(src, gameDir, root, p, e); }, err);
}

namespace vs { extern bool gProfPhaseOnly; extern bool gProfLight; }
// Relojes del juego. Al volver del reposo el sistema los deja en los de por defecto (CPU 333 MHz): el bucle principal
// los comprueba una vez por segundo y los vuelve a poner (F5, suspender/reanudar).
static int gArmMHz = 0;
static void aplicarRelojes() {
    gArmMHz = scePowerSetArmClockFrequency(500) >= 0 ? 500 : (scePowerSetArmClockFrequency(444), 444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    gArmMHz = scePowerGetArmClockFrequency();   // lo que de verdad queda (sin PSVshell, 444 aunque 500 no falle)
}
// Copia de las partidas al arrancar (F5): save/respaldo/1 es la mas reciente, hasta 3. Solo slot*.sav y *.ini del juego, y
// solo si algo cambio respecto a la ultima copia (arrancar varias veces sin jugar no tira las copias buenas).
static bool leerArchivo(const std::string& p, std::string& out) {
    FILE* f = std::fopen(p.c_str(), "rb"); if (!f) return false;
    char b[8192]; size_t n; out.clear(); while ((n = std::fread(b, 1, sizeof b, f)) > 0) out.append(b, n); std::fclose(f); return true;
}
static std::string gRespaldoMsg;   // se anota cuando el registro ya esta abierto
static void respaldarPartidas(const std::string& saveDir) {
    std::vector<std::string> nom;
    SceUID d = sceIoDopen(saveDir.c_str());
    if (d < 0) return;
    SceIoDirent e;
    while (sceIoDread(d, &e) > 0) {
        std::string n = e.d_name; size_t L = n.size();
        if (SCE_S_ISDIR(e.d_stat.st_mode)) continue;
        bool sav = L > 8 && n.compare(0, 4, "slot") == 0 && n.compare(L - 4, 4, ".sav") == 0;
        bool ini = L > 4 && n.compare(L - 4, 4, ".ini") == 0;
        if (sav || ini) nom.push_back(n);
    }
    sceIoDclose(d);
    if (nom.empty()) return;
    std::string R = saveDir + "/respaldo", u = R + "/1";
    bool igual = true;
    for (auto& n : nom) { std::string a, b; if (!leerArchivo(saveDir + "/" + n, a) || !leerArchivo(u + "/" + n, b) || a != b) { igual = false; break; } }
    if (igual) { gRespaldoMsg = "[respaldo] partidas sin cambios desde la ultima copia (" + std::to_string(nom.size()) + " archivos)"; return; }
    sceIoMkdir(R.c_str(), 0777);
    {   // rotar: 3 se borra, 2 -> 3, 1 -> 2
        std::string d3 = R + "/3";
        SceUID dd = sceIoDopen(d3.c_str());
        if (dd >= 0) { SceIoDirent f; std::vector<std::string> v; while (sceIoDread(dd, &f) > 0) v.push_back(f.d_name); sceIoDclose(dd);
                       for (auto& x : v) sceIoRemove((d3 + "/" + x).c_str()); sceIoRmdir(d3.c_str()); }
        sceIoRename((R + "/2").c_str(), d3.c_str());
        sceIoRename(u.c_str(), (R + "/2").c_str());
    }
    sceIoMkdir(u.c_str(), 0777);
    int ok = 0;
    for (auto& n : nom) {
        std::string a; if (!leerArchivo(saveDir + "/" + n, a)) continue;
        if (FILE* f = std::fopen((u + "/" + n).c_str(), "wb")) { if (std::fwrite(a.data(), 1, a.size(), f) == a.size()) ok++; std::fclose(f); }
    }
    gRespaldoMsg = "[respaldo] copia de las partidas en save/respaldo/1: " + std::to_string(ok) + " de " + std::to_string(nom.size()) + " archivos";
}
extern "C" int sceAppMgrGrowMemory(unsigned int size, int killMiniApps); // SceAppMgr (lo habilita el plugin DMR)

// marcas de arranque escritas directamente (sin newlib/bgio): dicen hasta donde llego el programa si se cuelga
// Cada marca lleva los ms desde la primera marca (1.3: medir el tiempo del logo de vitaGL y de cada fase).
static uint64_t gBootT0 = 0;
static void bootMark(const char* s) {
    if (!gBootT0) gBootT0 = sceKernelGetProcessTimeWide();
    char b[96]; int n = std::snprintf(b, sizeof b, "%s %u ms\n", s, (unsigned)((sceKernelGetProcessTimeWide() - gBootT0) / 1000));
    SceUID f = sceIoOpen("ux0:data/fighties/save/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
    if (f >= 0) { sceIoWrite(f, b, n); sceIoClose(f); }
}

// ---- muestreador de perfiles (save/sampler): un hilo en otro nucleo mira ~2000 veces por segundo que script
// (Game::curCode) y que funcion integrada (gSampFn) esta ejecutando el hilo principal y en que fase del frame.
// No cronometra nada en el hilo principal: los porcentajes son fieles al coste real en la Vita.
namespace vs { extern volatile int gSampFn; int yycMuestra(int* pila, int max, const char** capa); const char* yycFnNombre(int f); int yycFnNum(); }
static volatile int gSampPhase = 0;            // 0 esperando (vsync/entrada), 1 logica, 2 dibujo
static vs::Game* gSampGame = nullptr;
static volatile bool gSampOn = false;
static std::vector<uint32_t> gSampCode, gSampFnH;   // tamano fijo antes de arrancar el hilo
static uint32_t gSampPh[3] = {0, 0, 0}, gSampGml[3] = {0, 0, 0};
static std::vector<uint32_t> gSampYs[2], gSampYt[2];   // funciones del juego, por fase: propio (con la capa que llama) y total
static const char* gSampCapa[2][256]; static uint32_t gSampCapaN[2][256];
static int samplerThread(SceSize, void*) {
    for (;;) {
        sceKernelDelayThread(500);
        if (!gSampOn) continue;
        int ph = gSampPhase; if (ph < 0 || ph > 2) ph = 0;
        gSampPh[ph]++;
        if (ph == 0) continue;
        if (!gSampYs[0].empty()) {
            int pila[24]; const char* capa = ""; int n = vs::yycMuestra(pila, 24, &capa), q = ph - 1;
            if (n) gSampYs[q][pila[0]]++;
            for (int k = 0; k < n; k++) { bool rep = false; for (int j = 0; j < k; j++) rep |= pila[j] == pila[k]; if (!rep) gSampYt[q][pila[k]]++; }
            for (uint32_t h = ((uintptr_t)capa >> 2) & 255, k = 0; k < 256; k++, h = (h + 1) & 255) if (gSampCapa[q][h] == capa || !gSampCapa[q][h]) { gSampCapa[q][h] = capa; gSampCapaN[q][h]++; break; }
        }
        int c = gSampGame->curCode, f = vs::gSampFn;
        if (c >= 0 && c < (int)gSampCode.size()) gSampCode[c]++;
        if (f >= 0 && f < (int)gSampFnH.size()) gSampFnH[f]++; else gSampGml[ph]++;
    }
    return 0;
}
static void samplerDump(vs::Game& g) {
    uint32_t tot = gSampPh[0] + gSampPh[1] + gSampPh[2];
    if (!tot) return;
    vs::logf("[muestreo] %u muestras (sala %s, %d instancias): espera %.1f%%, logica %.1f%%, dibujo %.1f%% | codigo GML propio %.1f%%\n",
             tot, g.d.rooms[g.room].name.c_str(), (int)g.insts.size(), 100.0 * gSampPh[0] / tot, 100.0 * gSampPh[1] / tot,
             100.0 * gSampPh[2] / tot, 100.0 * (gSampGml[1] + gSampGml[2]) / tot);
    for (int q = 0; q < 2 && !gSampYs[0].empty(); q++) {
        const char* fase = q ? "dibujo" : "logica"; std::vector<std::pair<uint32_t, int>> y;
        for (int m = 0; m < 3; m++) {
            y.clear();
            if (m < 2) { auto& h = m ? gSampYt[q] : gSampYs[q]; for (size_t k = 0; k < h.size(); k++) if (h[k]) y.push_back({h[k], (int)k}); }
            else for (int k = 0; k < 256; k++) if (gSampCapaN[q][k]) y.push_back({gSampCapaN[q][k], k});
            std::sort(y.rbegin(), y.rend());
            for (size_t k = 0; k < y.size() && k < 32; k++) vs::logf("[muestreo] %s %s %5.1f%%  %s\n", fase, m == 0 ? "propio" : m == 1 ? "total" : "capa", 100.0 * y[k].first / tot, m < 2 ? vs::yycFnNombre(y[k].second) : gSampCapa[q][y[k].second]);
        }
        std::fill(gSampYs[q].begin(), gSampYs[q].end(), 0); std::fill(gSampYt[q].begin(), gSampYt[q].end(), 0); std::memset(gSampCapaN[q], 0, sizeof gSampCapaN[q]);
    }
    std::vector<std::pair<uint32_t, int>> v;
    for (size_t k = 0; k < gSampCode.size(); k++) if (gSampCode[k]) v.push_back({gSampCode[k], (int)k});
    std::sort(v.rbegin(), v.rend());
    for (size_t k = 0; k < v.size() && k < 30; k++)
        vs::logf("[muestreo] script %5.1f%%  %s\n", 100.0 * v[k].first / tot, g.d.codes[v[k].second].name.c_str());
    v.clear();
    for (size_t k = 0; k < gSampFnH.size(); k++) if (gSampFnH[k]) v.push_back({gSampFnH[k], (int)k});
    std::sort(v.rbegin(), v.rend());
    for (size_t k = 0; k < v.size() && k < 20; k++)
        vs::logf("[muestreo] funcion %5.1f%%  %s\n", 100.0 * v[k].first / tot, g.d.functions[v[k].second].c_str());
    std::fill(gSampCode.begin(), gSampCode.end(), 0); std::fill(gSampFnH.begin(), gSampFnH.end(), 0);
    for (int k = 0; k < 3; k++) { gSampPh[k] = 0; gSampGml[k] = 0; }
}

static bool gDrawSkip = true;
namespace vs { extern bool gMomoDraw; void momoPreloadShaders(Game& g); }
long gDiscardFrames = 0;   // frames sin dibujar (se informan en [perf])

// Fuente alternativa del menu de MODS: la fuente latina del sistema de la Vita (scePvf), en negrita. Se lee de la
// propia consola: el VPK no lleva ningun archivo de fuente.
namespace vs {
extern bool (*gFontOpen)(float px, float& ascent, float& lineH);
extern bool (*gFontGlyph)(uint32_t cp, std::vector<uint8_t>& alpha, int& w, int& h, int& xoff, int& yoff, float& adv);
}
static ScePvfLibId gPvfLib = nullptr; static ScePvfFontId gPvfFont = nullptr;
static ScePvfPointer pvfAlloc(ScePvfPointer, ScePvfU32 n) { return std::malloc(n); }
static ScePvfPointer pvfRealloc(ScePvfPointer, ScePvfPointer p, ScePvfU32 n) { return std::realloc(p, n); }
static void pvfFree(ScePvfPointer, ScePvfPointer p) { std::free(p); }
namespace vs { extern int gAltStyle; }
static bool vitaFontOpen(float px, float& ascent, float& lineH) {
    if (gPvfFont) { scePvfClose(gPvfFont); gPvfFont = nullptr; }   // cambio de estilo en MODS (9.9)
    if (gPvfLib) { scePvfDoneLib(gPvfLib); gPvfLib = nullptr; }
    ScePvfInitRec init{}; init.maxNumFonts = 4; init.allocFunc = pvfAlloc; init.reallocFunc = pvfRealloc; init.freeFunc = pvfFree;
    ScePvfError err = 0;
    gPvfLib = scePvfNewLib(&init, &err);
    if (!gPvfLib) { vs::logf("[fuente] scePvfNewLib fallo 0x%08X\n", (unsigned)err); return false; }
    scePvfSetResolution(gPvfLib, 72.f, 72.f);   // 72 ppp: un punto = un pixel
    // 9.9: 1 negrita, 2 normal, 3 estrecha, 4 con remates (si la consola no la tiene, scePvf da la mas parecida)
    ScePvfFontStyleInfo st{}; st.languageCode = SCE_PVF_LANGUAGE_LATIN;
    switch (vs::gAltStyle) {
        case 2: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_REGULAR; break;
        case 3: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_NARROW; break;
        case 4: st.familyCode = SCE_PVF_FAMILY_SERIF; st.style = SCE_PVF_STYLE_REGULAR; break;
        default: st.familyCode = SCE_PVF_FAMILY_SANSERIF; st.style = SCE_PVF_STYLE_BOLD; break;
    }
    ScePvfFontIndex idx = scePvfFindOptimumFont(gPvfLib, &st, &err);
    if (idx >= 0) gPvfFont = scePvfOpen(gPvfLib, idx, SCE_PVF_FILEBASEDSTREAM, &err);
    if (!gPvfFont) gPvfFont = scePvfOpenDefaultLatinFontOnSharedMemory(gPvfLib, &err);
    if (!gPvfFont) { vs::logf("[fuente] no se pudo abrir la fuente del sistema 0x%08X\n", (unsigned)err); return false; }
    scePvfSetCharSize(gPvfFont, px, px);
    // En la Vita, scePvfGetFontInfo y los campos bitmap* de ScePvfCharInfo salen vacios o invalidos; las metricas del
    // glifo (glyphMetrics, en 1/64 de pixel) si son correctas. Ascenso con la 'H' y descenso con la 'g'.
    auto bearingY = [](uint16_t c, float& top, float& height) {
        ScePvfCharInfo ci{};
        if (scePvfGetCharInfo(gPvfFont, c, &ci) < 0) return false;
        top = ci.glyphMetrics.horizontalBearingY64 / 64.f; height = ci.glyphMetrics.height64 / 64.f;
        return std::isfinite(top) && std::isfinite(height) && height > 0;
    };
    float hTop = 0, hH = 0, gTop = 0, gH = 0;
    float asc = bearingY('H', hTop, hH) ? hTop * 1.15f : px * 0.8f;
    float desc = bearingY('g', gTop, gH) ? std::max(0.f, gH - gTop) : px * 0.2f;
    ascent = asc; lineH = asc + desc;
    if (!std::isfinite(lineH) || lineH <= 0) { ascent = px * 0.8f; lineH = px; }
    vs::logf("[fuente] sistema (estilo %d): indice %d, ascenso %.1f, descenso %.1f\n", vs::gAltStyle, (int)idx, (double)asc, (double)desc);
    return true;
}
static bool vitaFontGlyph(uint32_t cp, std::vector<uint8_t>& alpha, int& w, int& h, int& xoff, int& yoff, float& adv) {
    if (!gPvfFont || cp > 0xFFFF) return false;
    if (cp != 32 && !scePvfIsElement(gPvfFont, (ScePvfCharCode)cp)) return false;
    ScePvfCharInfo ci{};
    if (scePvfGetCharInfo(gPvfFont, (ScePvfCharCode)cp, &ci) < 0) return false;
    const ScePvfIGlyphMetricsInfo& m = ci.glyphMetrics;
    adv = m.horizontalAdvance64 / 64.f;
    // caja del glifo a partir de las metricas, con 1 pixel de margen por cada lado
    int left = (int)std::floor(m.horizontalBearingX64 / 64.f) - 1, top = (int)std::ceil(m.horizontalBearingY64 / 64.f) + 1;
    w = (int)std::ceil(m.width64 / 64.f) + 3; h = (int)std::ceil(m.height64 / 64.f) + 3;
    if (cp == 32 || m.width64 == 0 || m.height64 == 0) { w = h = 0; }
    if (w > 256 || h > 256) return false;
    xoff = left; yoff = -top;
    alpha.assign((size_t)std::max(0, w) * std::max(0, h), 0);
    int ink = 0;
    if (w > 0 && h > 0) {
        ScePvfUserImageBufferRec ib{}; ib.pixelFormat = SCE_PVF_USERIMAGE_DIRECT8;
        ib.xPos64 = -left * 64; ib.yPos64 = top * 64;   // origen (linea base) dentro del bitmap
        ib.rect.width = (ScePvfU16)w; ib.rect.height = (ScePvfU16)h; ib.bytesPerLine = (ScePvfU16)w; ib.buffer = alpha.data();
        if (scePvfGetCharGlyphImage(gPvfFont, (ScePvfCharCode)cp, &ib) < 0) return false;
        for (uint8_t v : alpha) ink += v > 0;
    }
    if (cp == 'A') vs::logf("[fuente] 'A': %dx%d izq %d arriba %d avance %.1f, %d pixeles con tinta\n", w, h, left, top, (double)adv, ink);
    return true;
}

namespace vs { extern std::string gSaveDir; }   // debugtour.cpp
// Pruebas sin manos (Vita3K y consola): save/guion.txt, una orden por linea, contando fotogramas del juego:
//   FRAME boton BITS DURACION   (BITS de SceCtrl en decimal o 0x..: cruz 0x4000, abajo 0x40, start 0x8...)
//   FRAME foto NOMBRE           -> save/NOMBRE.bmp (mitad de tamano)
//   FRAME fin
// El VPK de pruebas lleva app0:pruebas; en el manual no esta y ningun archivo de pruebas (guion, warp, entorno...) hace nada.
static bool dePruebas() { static const bool v = [] { SceIoStat s; return sceIoGetstat("app0:pruebas", &s) >= 0; }(); return v; }
static FILE* abrePrueba(const std::string& p) { return dePruebas() ? std::fopen(p.c_str(), "r") : nullptr; }
struct Orden { int fr, tipo, dur; uint32_t bits; std::string nom; };
static std::vector<Orden> gGuion;
namespace vs { void ratonToque(bool uno, bool dos, float x, float y); }   // editor.cpp
static float gGuionTx = 0, gGuionTy = 0; static int gGuionToque = 0;   // "FRAME toque X,Y[,2] DUR": uno o dos dedos en la pantalla
static int gPausados = 0;   // fotogramas con MODS abierto: el juego no avanza, pero el guion si
static int gGuionHuella = 0;   // "0 huella N": cada N pasos, el resumen del estado al registro (comparar dos versiones)
static int gGuionSemilla = -1;   // "0 semilla N": el azar siempre igual, para comparar medidas
static void guionLeer(const std::string& saveDir) {
    FILE* f = abrePrueba(saveDir + "/guion.txt"); if (!f) return;
    char l[200], a[32], b[64];
    while (std::fgets(l, sizeof l, f)) {
        int fr, d = 6; b[0] = 0; int n = std::sscanf(l, "%d %31s %63s %d", &fr, a, b, &d); if (n < 2) continue;
        if (!std::strcmp(a, "boton")) gGuion.push_back({fr, 0, d, (uint32_t)std::strtoul(b, nullptr, 0), ""});
        else if (!std::strcmp(a, "foto")) gGuion.push_back({fr, 1, 0, 0, b});
        else if (!std::strcmp(a, "toque")) gGuion.push_back({fr, 3, d, 0, b});
        else if (!std::strcmp(a, "semilla")) gGuionSemilla = std::atoi(b);
        else if (!std::strcmp(a, "huella")) gGuionHuella = std::atoi(b);
        else if (!std::strcmp(a, "vuelca")) setenv("VS_HASHDUMP", b, 1);   // el estado de cada instancia en ese paso
        else if (!std::strcmp(a, "fin")) gGuion.push_back({fr, 2, 0, 0, ""});
    }
    std::fclose(f); vs::logf("[guion] %d ordenes%c", (int)gGuion.size(), 10);
}
static uint32_t guionBotones(int fr) { uint32_t b = 0; gGuionToque = 0; for (auto& o : gGuion) if (o.tipo == 3 && fr >= o.fr && fr < o.fr + o.dur && std::sscanf(o.nom.c_str(), "%f,%f", &gGuionTx, &gGuionTy) == 2) { gGuionToque = 1; std::sscanf(o.nom.c_str(), "%*f,%*f,%d", &gGuionToque); } for (auto& o : gGuion) if (o.tipo == 0 && fr >= o.fr && fr < o.fr + o.dur) b |= o.bits; return b; }
static bool guionTras(int fr, const std::string& saveDir) {   // tras dibujar, antes de cambiar el buffer
    for (auto& o : gGuion) {
        if (o.fr != fr) continue;
        if (o.tipo == 2) return true;
        if (o.tipo != 1) continue;
        std::vector<uint8_t> px(960 * 544 * 4); glReadPixels(0, 0, 960, 544, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        const int W = 480, H = 272; std::vector<uint8_t> o2(54 + W * H * 3, 0);
        auto p32 = [&](int q, uint32_t v) { std::memcpy(&o2[q], &v, 4); };
        o2[0] = 'B'; o2[1] = 'M'; p32(2, (uint32_t)o2.size()); p32(10, 54); p32(14, 40); p32(18, W); p32(22, H); o2[26] = 1; o2[28] = 24;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint8_t* s = &px[(y * 2 * 960 + x * 2) * 4]; uint8_t* d = &o2[54 + (y * W + x) * 3]; d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
        SceUID f = sceIoOpen((saveDir + "/" + o.nom + ".bmp").c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
        if (f >= 0) { sceIoWrite(f, o2.data(), o2.size()); sceIoClose(f); }
        vs::logf("[guion] foto %s (frame %d)%c", o.nom.c_str(), fr, 10);
    }
    return false;
}
// ---------------------------------------------------------------- partida por Wi-Fi (red.cpp; mismo diseno que RivalsVita/tools/vita_run/red_vita.c)
// SELECT + L + R abre MODS, "Jugar por Wi-Fi"; se escribe red.txt y el juego se vuelve a abrir, porque todas las consolas tienen que empezar desde el
// primer paso. red.txt: "wifi jugadores [puerto [ip:puerto[,ip:puerto...] | - [retardo [orden]]]]"; se borra al leerlo: vale una vez.
// La partida en red usa save_red, vacia cada vez: la del jugador no se toca.
static const char* kRedTxt = "ux0:data/fighties/red.txt";
static void redPinta() { glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
static bool redDialogo(const char* msg, int botones, const char* const* tres) {   // abre; se cierra con redCierra
    static SceMsgDialogUserMessageParam user; static SceMsgDialogButtonsParam bp; std::memset(&user, 0, sizeof user); std::memset(&bp, 0, sizeof bp);
    static std::string texto; texto = msg; user.buttonType = botones; user.msg = (const SceChar8*)texto.c_str();
    if (tres) { bp.msg1 = tres[0]; bp.msg2 = tres[1]; bp.msg3 = tres[2]; bp.fontSize1 = bp.fontSize2 = bp.fontSize3 = SCE_MSG_DIALOG_FONT_SIZE_DEFAULT; user.buttonParam = &bp; }
    SceMsgDialogParam p; sceMsgDialogParamInit(&p); p.mode = SCE_MSG_DIALOG_MODE_USER_MSG; p.userMsgParam = &user; return sceMsgDialogInit(&p) >= 0;
}
static int redCierra(bool forzar) {   // 0: cancelado; si no, el boton
    if (forzar) sceMsgDialogClose();
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) redPinta();
    SceMsgDialogResult r; std::memset(&r, 0, sizeof r); int e = sceMsgDialogGetResult(&r); sceMsgDialogTerm();
    return e < 0 || r.result != SCE_COMMON_DIALOG_RESULT_OK ? 0 : r.buttonId;
}
static void redMenu(int n) {   // elegido en MODS ("Jugar por Wi-Fi < 4 >"); el juego se vuelve a abrir para que todas empiecen desde el primer paso
    const char* resto = std::getenv("VS_REDRESTO");   // pruebas con varias copias en un PC: "puerto ip:puerto,... retardo orden"
    if (FILE* f = std::fopen(kRedTxt, "w")) { std::fprintf(f, "wifi %d %s\n", n, resto ? resto : ""); std::fclose(f); } else return;
    vs::logf("[red] se vuelve a abrir el juego para %d consolas\n", n); bgio::flush();
    int r = sceAppMgrLoadExec("app0:eboot.bin", nullptr, nullptr); vs::logf("[red] LoadExec %08x\n", (unsigned)r);
}
static bool redArranque(const std::string& dataDir, const std::string& saveRed) {   // true: empieza una partida en red
    FILE* f = std::fopen(kRedTxt, "r"); if (!f) return false;
    static char modo[16] = "", peer[160] = ""; red_cfg c{}; c.players = 2; c.port = 27990;
    int n = std::fscanf(f, "%15s %d %d %159s %d %u", modo, &c.players, &c.port, peer, &c.delay, &c.id); std::fclose(f); sceIoRemove(kRedTxt);
    if (n < 1 || std::strcmp(modo, "wifi")) return false;
    if (c.players < 2 || c.players > RED_MAX) c.players = 2;
    if (peer[0] && peer[0] != '-') c.peer = peer;
    c.data = 2166136261u; for (const char* q = __DATE__ __TIME__; *q; q++) c.data = (c.data ^ (uint8_t)*q) * 16777619u;   // solo se juntan VPK de la misma compilacion...
    for (const std::string& p : {dataDir + "/game.vsd", std::string(kRoot) + "/Fighties"}) { SceIoStat s{}; sceIoGetstat(p.c_str(), &s); c.data = (c.data ^ (uint32_t)s.st_size) * 16777619u; }   // ...con los mismos datos
    static char mem[256 * 1024]; int st = 0; sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    SceNetInitParam ip = {mem, (int)sizeof mem, 0}; int r1 = sceNetInit(&ip), r2 = sceNetCtlInit(), r3 = sceNetCtlInetGetState(&st);
    vs::logf("[red] wifi, %d consolas, puerto %d, %s | sceNetInit %08x NetCtl %08x estado %08x %d\n", c.players, c.port, c.peer ? c.peer : "busca sola", (unsigned)r1, (unsigned)r2, (unsigned)r3, st);
    if (r3 < 0 || st != SCE_NETCTL_STATE_CONNECTED) { showError("La consola no está conectada al Wi-Fi.\n\nSe abre el juego normal."); return false; }
    if (red_open(&c) < 0) { showError("No se puede abrir la red.\n\nSe abre el juego normal."); return false; }
    char t[80] = "", viejo[80] = "-"; bool abierto = false; uint64_t cambio = 0;
    for (;;) {
        if (red_lobby(t, sizeof t)) break;
        uint64_t ya = sceKernelGetProcessTimeWide();
        if (std::strncmp(t, viejo, 5) && ya - cambio > 1500000) {   // "2 / 4": solo se repinta si cambia cuantas hay
            if (abierto) redCierra(true);
            std::memcpy(viejo, t, sizeof viejo); cambio = ya;
            abierto = redDialogo((std::string("Buscando consolas por Wi-Fi...\n\nConsolas: ") + std::string(t).substr(0, 5) + "\n\nElegid el mismo número en todas.").c_str(), SCE_MSG_DIALOG_BUTTON_TYPE_CANCEL, nullptr);
        }
        redPinta(); sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
        if (abierto && sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_FINISHED) { redCierra(false); red_cancel(); vs::logf("[red] cancelado\n"); return false; }
    }
    if (abierto) redCierra(true);
    sceIoMkdir(saveRed.c_str(), 0777);
    SceUID d = sceIoDopen(saveRed.c_str()); SceIoDirent e; std::memset(&e, 0, sizeof e);   // vacia: todas las consolas parten de lo mismo
    while (d >= 0 && sceIoDread(d, &e) > 0) { sceIoRemove((saveRed + "/" + e.d_name).c_str()); std::memset(&e, 0, sizeof e); }
    if (d >= 0) sceIoDclose(d);
    return true;
}
int main(int, char**) {
    sceIoMkdir("ux0:data/fighties", 0777); sceIoMkdir("ux0:data/fighties/save", 0777);
    // La Vita arranca con FPSCR = FZ + DN: la logica traducida necesita IEEE completo (denormales y NaN como en x86)
    { uint32_t f; __asm__ volatile("vmrs %0, fpscr" : "=r"(f)); f &= ~((1u << 24) | (1u << 25)); __asm__ volatile("vmsr fpscr, %0" :: "r"(f)); }
    { SceUID f = sceIoOpen("ux0:data/fighties/save/boot.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777); if (f >= 0) sceIoClose(f); }
    bootMark("main");
    // Relojes: 500 MHz CPU / 222 MHz GPU. Sin overclock (PSVshell) el sistema se queda en 444 como maximo.
    aplicarRelojes();
    // DMR: ampliar el presupuesto de memoria MAIN (hasta 381 MiB) ANTES de iniciar vitaGL, que toma la RAM libre
    // para texturas. Sin el plugin la llamada falla y se sigue con la memoria normal.
    int grownMB = 0;
    for (int mb = 128; mb >= 16; mb /= 2) if (sceAppMgrGrowMemory((unsigned)mb << 20, 1) >= 0) { grownMB = mb; break; }
    // hilo principal (logica GML + dibujo) fijo en el nucleo 0
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_USER_0);
    bootMark(grownMB ? "dmr ok" : "dmr no");
    // 03-12: escenas por frame de los render targets de superficies (vitaGL: 1 por defecto). Momodora vuelve a dibujar en
    // application_surface despues de copiarla al reflejo de oWater (Post Draw de oMain): con 1, la segunda escena del mismo
    // frame esperaba a la GPU (~10 ms; 18-20 % de frames perdidos en rmCity01/02, rmCity10B, rmGarden02). Prueba:
    // save/escenasfbo con un numero (1..8) lo cambia.
    if (FILE* ef = abrePrueba(std::string(kRoot) + "/save/entorno")) {   // pruebas: lineas NOMBRE=valor como variables de entorno
        char l[200]; while (std::fgets(l, sizeof l, ef)) { l[strcspn(l, "\r\n")] = 0; if (char* q = std::strchr(l, '=')) { *q = 0; setenv(l, q + 1, 1); } } std::fclose(ef); }
    int fboScenes = 4;
    if (FILE* ef = abrePrueba(std::string(kRoot) + "/save/escenasfbo")) { int v = 0; if (std::fscanf(ef, "%d", &v) == 1 && v >= 1 && v <= 8) fboScenes = v; std::fclose(ef); }
    vglSetupRenderTargetScenesNum(1, (uint8_t)fboScenes);
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    bootMark("vgl ok");
    vglWaitVblankStart(GL_TRUE);   // tope fijo de 60 fps (vsync)
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);   // editor de niveles

    std::string root = kRoot, dataDir = root + "/vsdata", gameDir = root + "/game", saveDir = root + "/save";
    sceIoMkdir(root.c_str(), 0777); sceIoMkdir(saveDir.c_str(), 0777);
    respaldarPartidas(saveDir);

    static Game game;
    std::string err;
    {
        // game.vsd se carga una sola vez, directamente en el juego (antes se leia aqui en una copia temporal solo para
        // los tamanos de textura y luego Game::init lo volvia a leer: ~8 s de mas en el arranque)
        GameData& tmp = game.d;
        vs::gVsdClock = []() { return sceKernelGetProcessTimeWide() / 1000.0; };
        // primer arranque (o conversion interrumpida): convertir game/game.ios en la propia consola
        SceIoStat cst, vst;
        bool convInterrumpida = sceIoGetstat((dataDir + "/convirtiendo").c_str(), &vst) >= 0;
        bool sinDatos = sceIoGetstat((dataDir + "/game.vsd").c_str(), &cst) < 0;
        if (sinDatos || convInterrumpida) {
            SceIoStat ios;
            if (sceIoGetstat((gameDir + "/game.ios").c_str(), &ios) >= 0 || sceIoGetstat((gameDir + "/data.win").c_str(), &ios) >= 0) {
                if (!runConversion(root, gameDir, err)) {
                    showError("No se pudieron preparar los datos del juego.\n\n(" + err + ")\n\nRevisa que game/game.ios sea el de Mac.");
                    sceKernelExitProcess(0); return 0;
                }
            }
        }
        bootMark("leyendo game.vsd");
        if (!tmp.load(dataDir + "/game.vsd", err)) {
            showError("No se encuentran los datos de Fighties.\n\nCopia vsdata (preparado en el PC) a\nux0:data/fighties/vsdata/\n\n(" + err + ")");
            sceKernelExitProcess(0); return 0;
        }
        // texturas DXT (.vdx): ~190 MB todas; el resto de la memoria de vitaGL queda para buffers
        gfx::init(dataDir + "/tex", (size_t)84 * 1024 * 1024);   // Fighties: tope del usuario 112 MiB de VRAM en total;   // 1.11: de 189 MB de paginas, menos recargas al volver a una sala
        for (size_t i = 0; i < tmp.textures.size(); i++) gfx::setPageSize((int)i, tmp.textures[i].w, tmp.textures[i].h);
        gWinW = tmp.winW; gWinH = tmp.winH;
    }
    SceIoStat st;
    vs::gYycExe = root + "/Fighties";   // ejecutable de Mac (logica YYC traducida en el VPK; de aqui se leen sus datos)
    vs::gLangDirs = {root + "/lang", "app0:lang"};   // traduccion: ux0:data/valdis/lang (para probar) o la del VPK
    if (sceIoGetstat(vs::gYycExe.c_str(), &st) < 0) { showError("Falta el ejecutable de Mac de Fighties en\nux0:data/fighties/Fighties"); sceKernelExitProcess(0); return 0; }
    { SceIoStat sst; if (dePruebas() && sceIoGetstat((saveDir + "/sinatajos").c_str(), &sst) >= 0) vs::gYycSinAtajos = true; }   // atajos nativos desactivados (comparar)
    if (vs::testFileExists(saveDir, "sincachefog")) setenv("VS_SINCACHEFOG", "1", 1);   // comparar: barreras de jefe sin repetir los quads grabados
    const std::string saveMia = saveDir;
    if (redArranque(dataDir, root + "/save_red")) { game.enRed = game.det = true; game.detSeed = red_seed; saveDir = root + "/save_red"; }
    vs::gSaveDir = saveDir;   // ya durante game.init: el juego lee sus logros al arrancar (logros.cpp)
    if (!game.init(dataDir, gameDir, saveDir, err)) { showError("Error al iniciar: " + err); bgio::flush(); sceKernelExitProcess(0); return 0; }
    if (!gRespaldoMsg.empty()) vs::logf("%s%c", gRespaldoMsg.c_str(), 10);
    if (vs::gMomoDraw) vs::momoPreloadShaders(game);   // shaders al arrancar, no en la primera sala (~5 s en la Vita)
    logf("[sistema] CPU %d MHz, GPU %d MHz | DMR: %s | 4.o nucleo: %s | memoria vitaGL libre: VRAM %u MB, RAM %u MB, phycont %u MB, total %u MB\n",
         scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(),
         grownMB ? (std::to_string(grownMB) + " MB extra").c_str() : "no (sin plugin, memoria normal)",
         vs::coreAvailable(SCE_KERNEL_CPU_MASK_SYSTEM) ? "si (CapUnlocker)" : "no",
         (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 20), (unsigned)(vglMemFree(VGL_MEM_RAM) >> 20),
         (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 20), (unsigned)(vglMemFree(VGL_MEM_ALL) >> 20));

    if (game.enRed) vs::logf("[red] empieza: %d consolas, soy la %d, semilla %08x%c", red_players(), red_me() + 1, (unsigned)red_seed, 10);
    bootMark("init ok");
    logf("[arranque] game.vsd: lectura %.0f ms, analisis %.0f ms\n", vs::gVsdReadMs, vs::gVsdParseMs);
    if (vs::testFileExists(saveDir, "yycperfil")) {   // Momodora: perfilador de la logica traducida; un numero dentro = umbral de "evento lento" en us
        vs::gYycPerf = true;
        if (FILE* f = abrePrueba(vs::testFilePath(saveDir, "yycperfil"))) { double v = 0; if (std::fscanf(f, "%lf", &v) == 1 && v >= 100) vs::gYycLentoUs = v; std::fclose(f); }
    }
    if (vs::testFileExists(saveDir, "prof")) game.prof = true; // perfilador: crea el archivo save/prof
    if (vs::testFileExists(saveDir, "profphase")) { game.prof = true; vs::gProfPhaseOnly = true; } // fases + scripts con AOT
    if (vs::testFileExists(saveDir, "proffases")) { game.prof = true; vs::gProfPhaseOnly = true; vs::gProfLight = true; } // solo fases
    if (vs::testFileExists(saveDir, "perfverbose")) game.perfVerbose = true; // una linea [perf] por segundo
    { if (vs::testFileExists(saveDir, "profdibujo")) vs::gDrawProf = true; }
    gAudioRun = true;
    // audio en el nucleo 1 (la mezcla no debe competir con la logica del nucleo 0)
    SceUID th = sceKernelCreateThread("vs_audio", audioThread, 0x10000100, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_1, nullptr);
    if (th >= 0) sceKernelStartThread(th, 0, nullptr);

    vs::logf("[gfx] escenas por frame de las superficies: %d%c", fboScenes, 10);
    // Depuracion: save/warp.txt con lineas "SALA FRAMES DESTINO" = room_goto(DESTINO) tras FRAMES frames en SALA
    // (como --warp en PC; sirve para medir entradas a salas con vita-agent sin jugar hasta ellas)
    // Opcional "SALA FRAMES DESTINO X Y": 30 frames despues de llegar a DESTINO pone al jugador en (X, Y) (23-11: subir al tren)
    struct Warp { std::string from; int delay; std::string to; double x = -1, y = -1; int posAt = -1; };
    std::vector<Warp> warps;
    if (FILE* wf = abrePrueba(saveDir + "/warp.txt")) {
        char line[512];
        while (std::fgets(line, sizeof line, wf)) {
            char a[128], c[128]; int dl; double x, y;
            int n = std::sscanf(line, "%127s %d %127s %lf %lf", a, &dl, c, &x, &y);
            if (n >= 3) { Warp w{a, dl, c}; if (n == 5) { w.x = x; w.y = y; } warps.push_back(w); }
        }
        std::fclose(wf);
        vs::logf("[warp] %d saltos de depuracion cargados de save/warp.txt\n", (int)warps.size());
    }
    int roomEnterFrame = 0, lastRoom = -1;
    vs::gFontOpen = vitaFontOpen; vs::gFontGlyph = vitaFontGlyph;
    vs::gFontCachePath = dataDir + "/fuente_sistema.cache";   // atlas de la fuente del sistema, generado en esta consola
    vs::debugTourInit(game, saveDir);   // save/tour.txt, stress.txt, godmode (pruebas de rendimiento)
    {   // save/nodrawskip: desactiva el dibujo a 30 fps (para medir el coste real de cada frame)
        gDrawSkip = !vs::testFileExists(saveDir, "nodrawskip");
        vs::logf("[sistema] dibujo a 30 fps cuando la logica no llega: %s\n", gDrawSkip ? "activo" : "desactivado (save/nodrawskip)");
    }
    {   // 9.1: si la sesion anterior termino en un fallo, la Vita dejo un volcado nuevo en ux0:data: se anota aqui
        std::string seenPath = saveDir + "/volcados_vistos.txt", seen, list;
        if (FILE* f = std::fopen(seenPath.c_str(), "rb")) { char b[4096]; size_t n; while ((n = std::fread(b, 1, sizeof b, f)) > 0) seen.append(b, n); std::fclose(f); }
        SceUID d = sceIoDopen("ux0:data");
        int nuevos = 0;
        if (d >= 0) {
            SceIoDirent e;
            while (sceIoDread(d, &e) > 0) {
                std::string n = e.d_name;
                // eboot.bin: fallo del programa; GPUCRASH: fallo de la GPU (9.13: la consola se apaga; puede venir de otra app)
                bool gpu = n.find("GPUCRASH") != std::string::npos;
                if (n.compare(0, 9, "psp2core-") != 0 || (n.find("eboot.bin") == std::string::npos && !gpu)) continue;
                list += n + "\n";
                if (seen.find(n) == std::string::npos) {
                    nuevos++;
                    vs::logf("[cuelgue] la Vita guardo un volcado de %s: ux0:data/%s (%04d-%02d-%02d %02d:%02d). Envialo para revisarlo\n",
                             gpu ? "un fallo de la GPU (puede ser de otra app)" : "un fallo del juego",
                             n.c_str(), e.d_stat.st_mtime.year, e.d_stat.st_mtime.month, e.d_stat.st_mtime.day, e.d_stat.st_mtime.hour, e.d_stat.st_mtime.minute);
                }
            }
            sceIoDclose(d);
        }
        if (nuevos || seen.empty()) if (FILE* f = std::fopen(seenPath.c_str(), "wb")) { std::fwrite(list.data(), 1, list.size(), f); std::fclose(f); }
        if (!nuevos) vs::logf("[cuelgue] sin fallos nuevos desde la ultima sesion\n");
    }
    bool discardNext = false, deadlineCero = false;
    uint64_t sampDumpAt = 0;
    {
        SceIoStat sst;
        if (dePruebas() && sceIoGetstat((saveDir + "/sampler").c_str(), &sst) >= 0) {
            gSampGame = &game; gSampCode.assign(game.d.codes.size(), 0); gSampFnH.assign(game.d.functions.size(), 0);
            for (int q = 0; q < 2; q++) { gSampYs[q].assign(vs::yycFnNum(), 0); gSampYt[q].assign(vs::yycFnNum(), 0); }
            SceUID st = sceKernelCreateThread("vs_sampler", samplerThread, 0x10000100, 0x4000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
            if (st >= 0 && sceKernelStartThread(st, 0, nullptr) >= 0) { gSampOn = true; sampDumpAt = sceKernelGetProcessTimeWide() + 10000000; vs::logf("[muestreo] activo (nucleo 2, cada 0,5 ms, informe cada 10 s)\n"); }
        }
    }
    uint64_t prevFrameT = sceKernelGetProcessTimeWide();

    game.in.gpConnected = true; guionLeer(saveMia); if (!gGuion.empty()) game.perfVerbose = true; if (gGuionSemilla >= 0 && !game.enRed) { game.semillaFija = true; game.rng->seed((uint32_t)gGuionSemilla); }
    uint64_t fpsT = sceKernelGetProcessTimeWide(); int fpsFrames = 0;
    while (!game.endRequested) {
        if (!warps.empty()) {
            if (game.room != lastRoom) { lastRoom = game.room; roomEnterFrame = game.frame; }
            for (auto& w : warps)
                if (w.delay >= 0 && game.d.rooms[game.room].name == w.from && game.frame - roomEnterFrame == w.delay) {
                    for (size_t r = 0; r < game.d.rooms.size(); r++) if (game.d.rooms[r].name == w.to) game.pendingRoom = (int)r;
                    w.delay = -1; if (w.x >= 0) w.posAt = 0;
                }
            for (auto& w : warps)
                if (w.posAt >= 0 && game.d.rooms[game.room].name == w.to && game.frame - roomEnterFrame == 30) {
                    for (size_t o = 0; o < game.d.objects.size(); o++) if (game.d.objects[o].name == "player_wyatt")
                        for (auto* in : game.instancesOf((int)o)) { in->x = w.x; in->y = w.y; vs::geomTouchObj(in->obj); vs::gGeomEpoch++; }
                    vs::logf("[warp] jugador en %.0f, %.0f (%s)\n", w.x, w.y, w.to.c_str());
                    w.posAt = -1;
                }
        }
        SceCtrlData pad{}; sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t b = pad.buttons;
        {   // lectura extendida (L1/R1/L3/R3): el agente de pruebas inyecta L y R ahi (24-11: no llegaban por la normal)
            SceCtrlData pad2{};
            if (sceCtrlPeekBufferPositiveExt2(0, &pad2, 1) >= 0) b |= pad2.buttons;
        }
        b |= guionBotones(gPausados + game.frame);
        // L1/R1 cuentan como L/R: el agente de pruebas (vita-agent) envia L y R con esos bits; el L/R fisico de la Vita es
        // LTRIGGER/RTRIGGER. Sin esto, L y R del agente no cambiaban de pestaña en la pausa.
        if (b & SCE_CTRL_L1) b |= SCE_CTRL_LTRIGGER;
        if (b & SCE_CTRL_R1) b |= SCE_CTRL_RTRIGGER;
        {   // pruebas: save/padlog anota cada cambio de botones (bits crudos) en vsrunner.log
            static int padlog = -1; static uint32_t lastRaw = 0;
            if (padlog < 0) padlog = vs::testFileExists(saveDir, "padlog") ? 1 : 0;
            if (padlog && b != lastRaw) { lastRaw = b; vs::logf("[mando] botones 0x%08X (normal 0x%08X)\n", (unsigned)b, (unsigned)pad.buttons); }
        }
        bool* g = game.in.gpBtn;
        g[0] = b & SCE_CTRL_CROSS; g[1] = b & SCE_CTRL_CIRCLE; g[2] = b & SCE_CTRL_SQUARE; g[3] = b & SCE_CTRL_TRIANGLE;
        g[4] = b & SCE_CTRL_LTRIGGER; g[5] = b & SCE_CTRL_RTRIGGER; g[6] = g[7] = false;   // Fighties: LB = rodar, RB = correr
        g[8] = b & SCE_CTRL_SELECT; g[9] = b & SCE_CTRL_START; g[10] = false; g[11] = false;
        g[12] = b & SCE_CTRL_UP; g[13] = b & SCE_CTRL_DOWN; g[14] = b & SCE_CTRL_LEFT; g[15] = b & SCE_CTRL_RIGHT;
        SceTouchData touch{};
        if (sceTouchPeek(SCE_TOUCH_PORT_BACK, &touch, 1) > 0)
            for (int t = 0; t < (int)touch.reportNum; t++) {   // zonas del panel trasero: menu de MODS (por defecto solo arriba)
                int z = vs::rearTouchZone(touch.report[t].x, touch.report[t].y);
                if (z == 1) g[6] = true; else if (z == 2) g[7] = true;
            }
        // Centro de cada palanca: hay Vitas que en reposo no marcan 128 (una da 87) y movian solas el cursor. Quieta 0,5 s al
        // arrancar, a menos de 60 del centro, es su reposo; despues solo se corrige si aparece un reposo mas cercano a 128.
        static struct { int ref = -999, n = 0, c = 128; bool fijo = false; } pal[4];
        auto axis = [&](int k, uint8_t v) {
            auto& p = pal[k];
            if (std::abs(v - p.ref) > 3) { p.ref = v; p.n = 0; } else p.n++;
            if (p.n >= 30 && std::abs(p.ref - 128) <= 60 && (!p.fijo || std::abs(p.ref - 128) + 3 < std::abs(p.c - 128))) {
                p.c = p.ref; p.fijo = true; if (std::abs(p.c - 128) > 12) vs::logf("[mando] palanca %d: en reposo marca %d en vez de 128; se corrige\n", k, p.c);
            }
            float f = v >= p.c ? (v - p.c) / (float)(255 - p.c) : (v - p.c) / (float)p.c;
            return std::fabs(f) < 0.15f ? 0.f : std::max(-1.f, std::min(1.f, f));
        };
        game.in.gpAxis[0] = axis(0, pad.lx); game.in.gpAxis[1] = axis(1, pad.ly);
        game.in.gpAxis[2] = axis(2, pad.rx); game.in.gpAxis[3] = axis(3, pad.ry);
        if (!gGuion.empty()) {   // pruebas: las palancas de verdad no cuentan (una desviada mueve los menus), pero se apuntan
            static int peor = 0; int d = std::max({std::abs(pad.lx - 128), std::abs(pad.ly - 128), std::abs(pad.rx - 128), std::abs(pad.ry - 128)});
            if (d > peor + 8) { peor = d; vs::logf("[mando] palancas %d,%d %d,%d (centro 128) en el frame %d\n", pad.lx, pad.ly, pad.rx, pad.ry, game.frame); }
            static const bool reales = [] { FILE* f = abrePrueba("ux0:data/fighties/save/palancas"); if (f) std::fclose(f); return f != nullptr; }();
            if (!reales) for (float& x : game.in.gpAxis) x = 0;
        }
        {   // pantalla tactil: raton del editor de niveles
            SceTouchData tf{}; int n = sceTouchPeek(SCE_TOUCH_PORT_FRONT, &tf, 1) > 0 ? (int)tf.reportNum : 0;
            if (gGuionToque) { n = gGuionToque; tf.report[0].x = (short)(gGuionTx * 2); tf.report[0].y = (short)(gGuionTy * 2); }
            vs::ratonToque(n > 0, n > 1, n ? tf.report[0].x / 2.f : 0, n ? tf.report[0].y / 2.f : 0);
        }

        if (game.enRed) {   // mi mando viaja y vuelven los de todos; sin menus del runner ni tactil: solo cuentan los botones
            vs::ratonToque(false, false, 0, 0);
            uint8_t l[6]; game.redLocal(l); game.redPaso(l);
        }
        // Dibujo a 30 fps cuando la logica no llega (regla del proyecto: minimo 30 fps en las salas exigentes): si el
        // frame anterior se paso del presupuesto, este ejecuta logica y eventos Draw pero no dibuja ni espera a la
        // pantalla. Nunca dos seguidos. Asi el juego sigue a 60 pasos por segundo en vez de ir a camara lenta.
        bool discard = gDrawSkip && discardNext; for (auto& o : gGuion) if (o.tipo == 1 && o.fr == gPausados + game.frame + 1) discard = false;   // una foto necesita su propio fotograma
        gfx::setDiscard(discard);
        uint32_t cb = 0;   // menus: SELECT abre MODS, SELECT + L + R abre TRUCOS
        if (b & SCE_CTRL_UP) cb |= 1; if (b & SCE_CTRL_DOWN) cb |= 2; if (b & SCE_CTRL_LEFT) cb |= 4; if (b & SCE_CTRL_RIGHT) cb |= 8;
        if (b & SCE_CTRL_CROSS) cb |= 16; if (b & SCE_CTRL_CIRCLE) cb |= 32; if (b & SCE_CTRL_SELECT) cb |= 64;
        if (b & SCE_CTRL_LTRIGGER) cb |= 128; if (b & SCE_CTRL_RTRIGGER) cb |= 256;
        {
            vs::gHayRed = !game.enRed;   // SELECT + L + R abre MODS; ahi esta "Jugar por Wi-Fi"
            if (vs::gPideRed) { int n = vs::gPideRed; vs::gPideRed = 0; redMenu(n); deadlineCero = true; continue; }
        }
        bool cheatPause = !game.enRed && vs::cheatsInput(game, cb); if (cheatPause) gPausados++;
        uint64_t t0 = sceKernelGetProcessTimeWide();
        if (!cheatPause) {
            if (!game.enRed) vs::keysApplyPad(game);
            game.inputBeginFrame();
            vs::debugTourBeforeStep(game);
            gSampPhase = 1;
            game.step();
            if (gGuionHuella > 0 && game.frame % gGuionHuella == 0) vs::logf("[huella] %d %016llx%c", game.frame, (unsigned long long)game.stateHash(), 10);
        }
        uint64_t t1 = sceKernelGetProcessTimeWide();
        gfx::setScreen(960, 544, gWinW, gWinH);
        gSampPhase = 2;
        // draw_enable_drawevent(false) (opcion "GFX : Low" del juego: lo alterna un frame si y otro no): en GMS1 ese
        // frame no se dibuja nada ni se refresca la pantalla, se queda la imagen anterior. Antes se dibujaba la sala
        // con los sprites por defecto en lugar de los eventos Draw -> parpadeos y graficos rotos.
        bool noDraw = !game.drawEventsEnabled || game.stepAborted;   // paso cortado por cambio de sala: no se dibuja (GMS1)
        if (!noDraw) game.draw();
        if (!gGuion.empty() && guionTras(gPausados + game.frame, saveDir)) {
            { struct mallinfo mi = mallinfo(); vs::logf("[memoria] heap: maximo %.1f MB, en uso %.1f MB%c", mi.arena / 1048576.0, mi.uordblks / 1048576.0, 10); }
            vs::logf("[guion] fin%c", 10);
#ifdef PERFIL_GEN
            perfil_guarda((saveDir + "/perfil.bin").c_str());
#endif
            break;
        }
        gSampPhase = 0;
        uint64_t t2 = sceKernelGetProcessTimeWide();
        if (sampDumpAt && t2 >= sampDumpAt) { samplerDump(game); sampDumpAt = t2 + 10000000; }
        {   // memoria cada 15 s y en cada cambio de sala (9.13: buscar el error de GPU; antes cada minuto)
            static uint64_t memAt = 0, bootT = 0; static int memRoom = -2;
            if (!bootT) bootT = t2;
            if (!memAt) memAt = t2 + 15000000;
            if (t2 >= memAt || game.room != memRoom) {
                if (t2 >= memAt) memAt = t2 + 15000000;
                memRoom = game.room;
                struct mallinfo mi = mallinfo();
                int pages = 0; size_t tbytes = 0; gfx::stats(pages, tbytes);
                vs::logf("[memoria] %us | heap usado %u KB (reservado %u KB) | vitaGL libre: VRAM %u KB, RAM %u KB, phycont %u KB | texturas %d (%u KB) | fbos %d | instancias %d | sala %s\n",
                         (unsigned)((t2 - bootT) / 1000000), (unsigned)(mi.uordblks >> 10), (unsigned)(mi.arena >> 10), (unsigned)(vglMemFree(VGL_MEM_VRAM) >> 10),
                         (unsigned)(vglMemFree(VGL_MEM_RAM) >> 10), (unsigned)(vglMemFree(VGL_MEM_PHYCONT) >> 10), pages, (unsigned)(tbytes >> 10),
                         gfx::gFbosCreated, (int)game.insts.size(), game.d.rooms[game.room].name.c_str());
            }
        }
        // 9.8 (GFX : Low): plazo acumulado de 16,667 ms por paso. Antes, un frame sin dibujo dormia hasta 16,6 ms desde
        // su propio inicio aunque el anterior (con dibujo) se hubiera pasado: el retraso nunca se recuperaba y con GFX Low
        // el juego iba por debajo de 60 pasos por segundo. Ahora solo duerme si va adelantado respecto al plazo; los
        // frames con dibujo los marca el vsync, y si llegan tarde (menos de 50 ms) el siguiente sin dibujo lo recupera.
        static uint64_t deadline = 0; if (deadlineCero) { deadline = 0; deadlineCero = false; }
        uint64_t due = (deadline && t0 < deadline + 50000 && t0 + 50000 > deadline ? deadline : t0) + 16667;
        // Un frame descartado (salto de dibujo) tambien espera a su plazo: antes corria en el acto y, encadenado con frames de
        // dibujo largos, el juego iba a ~90 pasos/s (1,5 veces rapido) en rmForest01B/10D/18 (Momodora, 01-12-2026)
        if (noDraw || discard) {
            if (discard) gDiscardFrames++;
            uint64_t tn = sceKernelGetProcessTimeWide();
            if (tn < due) sceKernelDelayThread((SceUInt)(due - tn));
        } else vglSwapBuffers(GL_FALSE);
        {
            uint64_t te = sceKernelGetProcessTimeWide();
            // El mismo reloj para todos los frames. Medido en la Vita (24-11): con un frame de cada dos sin dibujo, el
            // cambio de buffer no espera al vsync (hay sitio en la cola) y sincronizarse con su final daba ~79 pasos por
            // segundo con GFX Low. Solo si se va mas de 50 ms tarde se renuncia a recuperar y se toma el tiempo real.
            deadline = te > due + 50000 ? te : due;
        }
        discardNext = !noDraw && !discard && (t2 - t0) > 15500;
        gfx::perf().swapMs += (sceKernelGetProcessTimeWide() - t2) / 1000.0;   // espera a la GPU / vsync
        game.perfFrame((t1 - t0) / 1000.0, (t2 - t1) / 1000.0);
        { uint64_t tf = sceKernelGetProcessTimeWide(); vs::debugTourAfterFrame(game, (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, (tf - prevFrameT) / 1000.0); prevFrameT = tf; }
        if (game.prof) { game.profPhase[11] += (double)(t2 - t1); if (game.profFrames >= 600) game.profDump(); }

        {   // primeros frames presentados: cuanto tarda en verse el juego tras el logo
            static int shown = 0;
            if (shown < 3 && !noDraw && !discard) { shown++; char m[32]; std::snprintf(m, sizeof m, "frame %d (%d)", shown, game.frame); bootMark(m); }
        }
        fpsFrames++;
        {   // prueba (save/relojprueba): baja los relojes a los de por defecto en el frame 600, como al volver del reposo
            static const bool rp = vs::testFileExists(saveDir, "relojprueba");
            if (rp && game.frame == 600) { scePowerSetArmClockFrequency(333); scePowerSetGpuClockFrequency(111); vs::logf("[energia] prueba: relojes bajados a %d/%d MHz%c", scePowerGetArmClockFrequency(), scePowerGetGpuClockFrequency(), 10); }
        }
        uint64_t now = sceKernelGetProcessTimeWide();
        if (now - fpsT >= 1000000) {
            game.fps = fpsFrames; fpsFrames = 0; fpsT = now;
            int arm = scePowerGetArmClockFrequency();
            if (arm != gArmMHz || scePowerGetGpuClockFrequency() != 222) {   // vuelta del reposo: relojes por defecto
                int gpu = scePowerGetGpuClockFrequency(); aplicarRelojes();
                vs::logf("[energia] relojes restaurados (CPU %d -> %d MHz, GPU %d -> %d MHz)%c", arm, scePowerGetArmClockFrequency(), gpu, scePowerGetGpuClockFrequency(), 10);
            }
        }
    }
    gAudioRun = false;
    sceKernelWaitThreadEnd(th, nullptr, nullptr);
    bgio::flush();
    sceKernelExitProcess(0);
    return 0;
}
