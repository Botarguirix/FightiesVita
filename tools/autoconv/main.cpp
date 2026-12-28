// VPK que se convierte solo en la Vita. eboot.bin es este programa; motor.bin, el motor con el hueco vacio. La primera vez convierte los archivos del
// usuario, rellena el hueco y deja juego.bin en la carpeta de la app; las siguientes solo lo abre. Ver docs/CONVERTIDOR.md.
#include <psp2/appmgr.h>
#include <psp2/common_dialog.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <vitaGL.h>
#include <malloc.h>
#include <pthread.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "logica.h"
#include "datos.h"

int _newlib_heap_size_user = 200 * 1024 * 1024;     // con ATTRIBUTE2=12 en param.sfo
unsigned int sceUserMainThreadStackSize = 2 * 1024 * 1024;

static const std::string RAIZ = "ux0:data/fighties";
static const char* const SHA_JUEGO = "11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f";
static const char* const SHA_DATOS = "889a842e1ff5807dc537fa1560acf890c24dc9045c79cbc18363af526561067c";
static const char* const FASE[] = {"Comprobando tus archivos", "Texturas y sonidos", "Ajustando texturas", "Copiando la musica", "Traduciendo la logica", "Preparando el juego"};
static std::atomic<int> g_fase{0}, g_pct{0}, g_fin{0};
static std::string g_error;
static FILE* g_reg;

static void anota(const char* t) { if (!g_reg) return; struct mallinfo m = mallinfo(); fprintf(g_reg, "%llu s | heap en uso %d KB, reservado %d KB | %s\n", (unsigned long long)(sceKernelGetProcessTimeWide() / 1000000), m.uordblks / 1024, m.arena / 1024, t); fflush(g_reg); }
static void av(int f, float x) { if (f != g_fase) { g_pct = 0; g_fase = f; anota(FASE[f]); } g_pct = (int)(100 * x); }
static bool hay(const std::string& p) { SceIoStat s; return sceIoGetstat(p.c_str(), &s) >= 0; }
static std::string texto(const char* p) { FILE* f = fopen(p, "rb"); if (!f) return ""; char b[80] = {}; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); while (n && (b[n - 1] == '\n' || b[n - 1] == '\r')) b[--n] = 0; return b; }
static std::vector<std::string> lista(const std::string& d) { std::vector<std::string> v; SceUID h = sceIoDopen(d.c_str()); if (h < 0) return v; SceIoDirent e; memset(&e, 0, sizeof e); while (sceIoDread(h, &e) > 0) { v.push_back(e.d_name); memset(&e, 0, sizeof e); } sceIoDclose(h); return v; }
// solo se usa con la carpeta de trabajo (a_medias) y con vsdata a medio hacer, que crea este programa
static void borra(const std::string& d) { for (auto& n : lista(d)) { std::string p = d + "/" + n; SceIoStat s; if (sceIoGetstat(p.c_str(), &s) < 0) continue; if (SCE_S_ISDIR(s.st_mode)) borra(p); else sceIoRemove(p.c_str()); } sceIoRmdir(d.c_str()); }
static void copia(const std::string& de, const std::string& a) { Aviso mal{"No se puede copiar " + de}; FILE* e = fopen(de.c_str(), "rb"); if (!e) throw mal; FILE* s = fopen(a.c_str(), "wb"); if (!s) { fclose(e); throw mal; }
    static char t[256 * 1024]; size_t n; bool ok = true; while (ok && (n = fread(t, 1, sizeof t, e)) > 0) ok = fwrite(t, 1, n, s) == n; fclose(e); ok = fclose(s) == 0 && ok; if (!ok) throw Aviso{"No se puede escribir " + a + " (tarjeta llena?)"}; }

static void convierte() {
    const std::string vs = RAIZ + "/vsdata";
    // donde estan los originales: ux0:data/fighties/original, o la carpeta Fighties.app tal cual
    std::string exe, rec;
    for (const char* c : {"/original", "/original/Contents", "/Fighties.app/Contents", "/original/Fighties.app/Contents"}) { std::string d = RAIZ + c;
        if (hay(d + "/MacOS/Fighties") && hay(d + "/Resources/game.ios")) { exe = d + "/MacOS/Fighties"; rec = d + "/Resources"; break; }
        if (hay(d + "/Fighties") && hay(d + "/game.ios")) { exe = d + "/Fighties"; rec = d; break; } }
    const bool listos = hay(vs + "/game.vsd") && hay(vs + "/tex/compacto.ok") && hay(RAIZ + "/Fighties");
    if (!listos && exe.empty()) throw Aviso{"Faltan los archivos del juego.\n\nCopia la carpeta Fighties.app (edicion de Mac de tu copia de Steam) en\nux0:data/fighties/\ny vuelve a abrir."};
    if (listos) exe = RAIZ + "/Fighties";
    av(0, 0); std::vector<uint8_t> x = leeArchivo(exe); if (sha256(x) != SHA_JUEGO) throw Aviso{"El archivo Fighties no es la version de Steam admitida."}; av(0, .5f);
    if (!listos) {
        if (sha256(leeArchivo(rec + "/game.ios")) != SHA_DATOS) throw Aviso{"game.ios no es la version de Steam admitida."};
        std::vector<uint8_t>().swap(x);   // no hace falta mientras se preparan los datos
        const std::string med = RAIZ + "/a_medias"; borra(med); sceIoMkdir(med.c_str(), 0777);
        preparaDatos(rec, med + "/vsdata", [](int k, float p) { av(1 + k, p); });
        av(3, 0); sceIoMkdir((RAIZ + "/game").c_str(), 0777);
        for (auto& n : lista(rec)) if (n.size() > 4 && n.substr(n.size() - 4) == ".ogg") copia(rec + "/" + n, RAIZ + "/game/" + n);
        copia(exe, RAIZ + "/Fighties"); borra(vs);
        if (sceIoRename((med + "/vsdata").c_str(), vs.c_str()) < 0) throw Aviso{"No se puede dejar lista la carpeta de datos."};
        borra(med); x = leeArchivo(RAIZ + "/Fighties");
    }
    av(4, 0); Logica L = traduceLogica(x, [](float p) { av(4, p); }); std::vector<uint8_t>().swap(x);
    av(5, 0); std::vector<uint8_t> m = leeArchivo("app0:motor.bin"); rellenaHueco(m, L); std::vector<uint8_t>().swap(L.codigo);
    const std::string huella = texto("app0:huella.txt"); av(5, .3f);
    if (sha256(m) != huella) throw Aviso{"El resultado no es el esperado. Vuelve a abrir la aplicacion."};
    char id[16] = {}; sceAppMgrAppParamGetString(0, 12, id, sizeof id); const std::string app = std::string("ux0:app/") + id;
    anota("escribo juego.bin"); sceAppMgrUmount("app0:");   // con app0: montado la carpeta de la app no se puede escribir
    escribeArchivo(app + "/juego.tmp", m.data(), m.size()); sceIoRemove((app + "/juego.bin").c_str());
    if (sceIoRename((app + "/juego.tmp").c_str(), (app + "/juego.bin").c_str()) < 0) throw Aviso{"No se puede guardar el juego preparado."};
    escribeArchivo(app + "/juego.ok", huella.data(), huella.size()); av(5, 1); anota("listo");
}
static void* obrero(void*) { try { convierte(); } catch (Aviso& a) { g_error = a.t; } catch (std::exception& e) { g_error = e.what(); } g_fin = 1; return nullptr; }

static void pinta() { glClearColor(0.05f, 0.05f, 0.1f, 1); glClear(GL_COLOR_BUFFER_BIT); vglSwapBuffers(GL_TRUE); }
static void abre() { if (sceAppMgrLoadExec("app0:juego.bin", nullptr, nullptr) >= 0) sceKernelDelayThread(10 * 1000 * 1000); }

int main() {
    const std::string huella = texto("app0:huella.txt");
    if (hay("app0:juego.bin") && !huella.empty() && texto("app0:juego.ok") == huella) abre();
    sceIoMkdir(RAIZ.c_str(), 0777); sceIoMkdir((RAIZ + "/save").c_str(), 0777);
    g_reg = fopen((RAIZ + "/save/conversor.log").c_str(), "w"); anota("empieza");
    scePowerSetArmClockFrequency(444); scePowerSetGpuClockFrequency(222);
    vglInitExtended(0, 960, 544, 8 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    static SceMsgDialogProgressBarParam barra; memset(&barra, 0, sizeof barra); barra.barType = SCE_MSG_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE; barra.msg = (const SceChar8*)"Preparando Fighties (solo la primera vez)";
    SceMsgDialogParam p; sceMsgDialogParamInit(&p); p.mode = SCE_MSG_DIALOG_MODE_PROGRESS_BAR; p.progBarParam = &barra; sceMsgDialogInit(&p);
    pthread_t h; pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 4 * 1024 * 1024); pthread_create(&h, &a, obrero, nullptr);
    int fa = -1, pc = -1; char t[96];
    while (!g_fin) { int f = g_fase, q = g_pct;
        if (f != fa) { fa = f; pc = -1; snprintf(t, sizeof t, "%d de 6: %s", f + 1, FASE[f]); sceMsgDialogProgressBarSetMsg(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, (const SceChar8*)t); }
        if (q != pc) { pc = q; sceMsgDialogProgressBarSetValue(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, q); }
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT); pinta(); }
    pthread_join(h, nullptr);
    sceMsgDialogClose(); while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) pinta(); sceMsgDialogTerm();
    if (g_error.empty()) { abre(); g_error = "Listo. Vuelve a abrir Fighties."; }
    anota(g_error.c_str()); if (g_reg) fclose(g_reg);
    static SceMsgDialogUserMessageParam u; memset(&u, 0, sizeof u); u.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK; u.msg = (const SceChar8*)g_error.c_str();
    sceMsgDialogParamInit(&p); p.mode = SCE_MSG_DIALOG_MODE_USER_MSG; p.userMsgParam = &u; sceMsgDialogInit(&p);
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) pinta(); sceMsgDialogTerm();
    sceKernelExitProcess(0); return 0;
}
