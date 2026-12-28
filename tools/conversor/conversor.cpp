// FightiesConversor.exe: de TU copia de Mac (Steam, depot 362812) al VPK y los datos para la Vita, en un solo archivo y sin instalar nada.
// Lleva dentro el VPK del motor (plantilla.vpk) con el hueco de la logica vacio: aqui no hay nada del juego. No descarga ni envia nada.
#define NOMINMAX
#include <windows.h>
#include <direct.h>
#include <shellapi.h>
#include <sys/stat.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <zlib.h>
#include "datos.h"
#include "imagenes.h"
#include "version.inc"   // VERSION y SHA_EBOOT (haz.sh)
typedef std::vector<uint8_t> Oct; typedef std::string Txt;
static bool pausa = true; static FILE* reg; static DWORD t0;
static void di(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); fflush(stdout); if (reg) { va_start(a, f); vfprintf(reg, f, a); va_end(a); fflush(reg); } }

static Txt sha256(const Oct& d) {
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

// ---- VPK (zip corriente)
struct Ent { Txt n; Oct d; };
static uint32_t g(const uint8_t* p, int n) { uint32_t v = 0; for (int i = n; i--;) v = v << 8 | p[i]; return v; }
static std::vector<Ent> abreZip(const uint8_t* z, size_t n) {
    std::vector<Ent> o; size_t e = n - 22; while (g(z + e, 4) != 0x06054b50) { if (!e) throw Aviso{"El programa esta dañado: descargalo otra vez."}; e--; } uint32_t c = g(z + e + 16, 4), k = g(z + e + 10, 2);
    while (k--) { const uint8_t* q = z + c; uint32_t met = g(q + 10, 2), crc = g(q + 16, 4), cn = g(q + 20, 4), un = g(q + 24, 4), nn = g(q + 28, 2), l = g(q + 42, 4); Ent x; x.n.assign((const char*)q + 46, nn); x.d.resize(un); const uint8_t* s = z + l + 30 + g(z + l + 26, 2) + g(z + l + 28, 2);
        if (met == 8) { z_stream t{}; inflateInit2(&t, -15); t.next_in = (Bytef*)s; t.avail_in = cn; t.next_out = x.d.data(); t.avail_out = un; inflate(&t, Z_FINISH); inflateEnd(&t); } else memcpy(x.d.data(), s, un);
        if (crc32(0, x.d.data(), un) != crc) throw Aviso{"El programa esta dañado: descargalo otra vez."}; o.push_back(std::move(x)); c += 46 + nn + g(q + 30, 2) + g(q + 32, 2); }
    return o;
}
static Oct haceZip(const std::vector<Ent>& v, const std::function<void(float)>& av) {
    Oct o, cd; auto p = [](Oct& b, uint32_t x, int n) { while (n--) { b.push_back((uint8_t)x); x >>= 8; } }; size_t tot = 1, he = 0; for (auto& e : v) tot += e.d.size();
    for (auto& e : v) { uint32_t n = (uint32_t)e.d.size(), crc = crc32(0, e.d.data(), n), l = (uint32_t)o.size(); z_stream t{}; deflateInit2(&t, 6, Z_DEFLATED, -15, 9, Z_DEFAULT_STRATEGY); Oct c(deflateBound(&t, n)); t.next_out = c.data(); t.avail_out = (uInt)c.size();
        for (uint32_t k = 0;;) { uint32_t m = std::min(n - k, 1u << 20); t.next_in = (Bytef*)e.d.data() + k; t.avail_in = m; k += m; int r = deflate(&t, k == n ? Z_FINISH : Z_NO_FLUSH); he += m; av((float)he / (float)tot); if (r == Z_STREAM_END) break; if (r != Z_OK) throw Aviso{"No se puede comprimir el VPK."}; }
        c.resize(t.total_out); deflateEnd(&t);
        for (int k = 0; k < 2; k++) { Oct& b = k ? cd : o; p(b, k ? 0x02014b50 : 0x04034b50, 4); if (k) p(b, 20, 2); p(b, 20, 2); p(b, 0, 2); p(b, 8, 2); p(b, 0, 2); p(b, 0x5c21, 2); p(b, crc, 4); p(b, (uint32_t)c.size(), 4); p(b, n, 4); p(b, (uint32_t)e.n.size(), 2); p(b, 0, 2); if (k) { p(b, 0, 2); p(b, 0, 2); p(b, 0, 2); p(b, 0, 4); p(b, l, 4); } b.insert(b.end(), e.n.begin(), e.n.end()); }
        o.insert(o.end(), c.begin(), c.end()); }
    uint32_t c = (uint32_t)o.size(); o.insert(o.end(), cd.begin(), cd.end()); p(o, 0x06054b50, 4); p(o, 0, 4); p(o, (uint32_t)v.size(), 2); p(o, (uint32_t)v.size(), 2); p(o, (uint32_t)cd.size(), 4); p(o, c, 4); p(o, 0, 2); return o;
}

// ---- archivos y progreso
static bool hay(const Txt& p) { struct _stat64 s; return !_stat64(p.c_str(), &s); }
static void borraCarpeta(const Txt& d) {   // solo se usa con carpetas "a medias" que ha creado este programa
    WIN32_FIND_DATAA w; HANDLE h = FindFirstFileA((d + "/*").c_str(), &w); if (h == INVALID_HANDLE_VALUE) return;
    do { Txt n = w.cFileName; if (n == "." || n == "..") continue; if (w.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue; if (w.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) borraCarpeta(d + "/" + n); else remove((d + "/" + n).c_str()); } while (FindNextFileA(h, &w)); FindClose(h); _rmdir(d.c_str());
}
static const char* const FASE[] = {"Comprobando tu copia", "Texturas y sonidos", "Ajustando texturas", "Copiando musica", "Traduciendo la logica", "Creando el VPK"};
static int fa = -1, ul = -1;
static void av(int f, float x) { int p = (int)(100 * x); p = p < 0 ? 0 : p > 100 ? 100 : p; if (f == fa && p <= ul) return; if (f != fa) { if (fa >= 0) printf("\n"); fa = f; if (reg) fprintf(reg, "%lu s: %s\n", (GetTickCount() - t0) / 1000, FASE[f]); } ul = p; printf("\r  %d/6 %-24s %3d %%", f + 1, FASE[f], p); fflush(stdout); }
static Txt contenido(Txt d) {   // carpeta Contents dentro de lo que nos den
    while (!d.empty() && (d.back() == '/' || d.back() == '\\' || d.back() == ' ' || d.back() == '"')) d.pop_back();
    for (const char* s : {"", "/Contents", "/Fighties.app/Contents", "/../..", "/.."}) if (hay(d + s + "/MacOS/Fighties") && hay(d + s + "/Resources/game.ios")) return d + s; return "";
}
static Txt busca() {   // donde lo deja la consola de Steam (download_depot)
    char s[MAX_PATH]; DWORD n = sizeof s; Txt r; if (!RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, nullptr, s, &n)) r = contenido(Txt(s) + "/steamapps/content/app_362810/depot_362812"); return r;
}

static const char LEE[] = "\xEF\xBB\xBF" "FIGHTIES EN PS VITA " VERSION " - TU COPIA PERSONAL / YOUR PERSONAL COPY\r\n\r\n"
    "Sale de tu copia de Steam y lleva codigo y archivos del juego: NO la compartas.\r\n\r\n"
    "%s\r\n\r\n"
    "1. En la Vita: HENkaku/Enso, VitaShell y ur0:data/libshacccg.suprx.\r\n2. Copia la carpeta  data  de aqui dentro de  ux0:  (queda ux0:data/fighties).\r\n"
    "   Tus partidas estan en ux0:data/fighties/save: no borres esa carpeta al actualizar.\r\n3. Copia FightiesVita.vpk a la Vita e instalalo con VitaShell.\r\n\r\n---\r\n\r\n"
    "It contains game code and files: DO NOT share it.\r\n1. On the Vita: HENkaku/Enso, VitaShell and ur0:data/libshacccg.suprx.\r\n2. Copy the  data  folder into  ux0:  (keep ux0:data/fighties/save when updating).\r\n3. Install FightiesVita.vpk with VitaShell.\r\n";

// Imagenes propias (opcionales) para el icono y la LiveArea: carpeta "imagenes" junto al programa o --imagenes CARPETA
static Txt ponImagenes(std::vector<Ent>& z, const Txt& dir) {
    static const struct { const char* n; const char* dentro; int w, h; } I[] = {{"icon0", "sce_sys/icon0.png", 128, 128}, {"pic0", "sce_sys/pic0.png", 960, 544},
        {"bg", "sce_sys/livearea/contents/bg.png", 840, 500}, {"startup", "sce_sys/livearea/contents/startup.png", 280, 158}};
    const char* const PLANTILLA = "sce_sys/livearea/contents/template.xml"; Txt ruta[4], puestas;
    for (int i = 0; i < 4; i++) for (const char* x : {".png", ".jpg", ".jpeg"}) if (ruta[i].empty() && hay(dir + "/" + I[i].n + x)) ruta[i] = dir + "/" + I[i].n + x;
    bool area = !ruta[2].empty() && !ruta[3].empty();
    if (!area && (!ruta[2].empty() || !ruta[3].empty())) di("\n  Aviso: la LiveArea necesita las dos imagenes, bg y startup; con una sola no se pone.\n");
    Ent t; for (size_t k = 0; k < z.size(); k++) if (z[k].n == PLANTILLA) { t = z[k]; z.erase(z.begin() + (long long)k); break; }
    for (int i = 0; i < 4; i++) { if (ruta[i].empty() || (i >= 2 && !area)) continue; z.push_back({I[i].dentro, imagenVita(leeArchivo(ruta[i]), I[i].w, I[i].h)}); puestas += puestas.empty() ? "" : ", "; puestas += I[i].n; }
    if (area) z.push_back(t);
    return puestas;
}

static void corre(int n, char** v) {
    Txt dado, sal, img; for (int i = 1; i < n; i++) { if (!strcmp(v[i], "--sin-pausa")) pausa = false; else if (!strcmp(v[i], "--salida") && i + 1 < n) sal = v[++i]; else if (!strcmp(v[i], "--imagenes") && i + 1 < n) img = v[++i]; else dado = v[i]; }
    di("\n  Fighties para PS Vita - convertidor " VERSION "\n  Usa la edicion de Mac de tu copia de Steam. No descarga ni envia nada. El resultado es solo para ti.\n\n");
    Txt c = dado.empty() ? busca() : contenido(dado);
    while (c.empty()) { if (!pausa) throw Aviso{"No encuentro el juego (edicion de Mac)."};
        di("  No encuentro la edicion de Mac del juego (la de Windows no sirve).\n  Arrastra aqui la carpeta Fighties.app y pulsa Intro:\n  > "); char l[1024]; if (!fgets(l, sizeof l, stdin)) throw Aviso{"No encuentro el juego (edicion de Mac)."}; l[strcspn(l, "\r\n")] = 0; char* q = l; while (*q == ' ' || *q == '"') q++; c = contenido(q); }
    char f[1024]; if (img.empty()) { GetModuleFileNameA(nullptr, f, sizeof f); img = f; img = img.substr(0, img.find_last_of("\\/")) + "/imagenes"; } else if (!hay(img)) throw Aviso{"No encuentro la carpeta de imagenes: " + img};
    if (_fullpath(f, c.c_str(), sizeof f)) c = f; for (char& x : c) if (x == '\\') x = '/';
    if (sal.empty()) { GetModuleFileNameA(nullptr, f, sizeof f); sal = f; sal = sal.substr(0, sal.find_last_of("\\/")) + "/Fighties para la Vita"; } else if (_fullpath(f, sal.c_str(), sizeof f)) sal = f;
    for (char& x : sal) if (x == '\\') x = '/'; _mkdir(sal.c_str()); reg = fopen((sal + "/registro.txt").c_str(), "w"); if (!reg) throw Aviso{"No se puede escribir en " + sal};
    di("  Juego:   %s\n  Salida:  %s\n\n", c.c_str(), sal.c_str()); ULARGE_INTEGER l; if (GetDiskFreeSpaceExA(sal.c_str(), &l, nullptr, nullptr) && l.QuadPart < 300ull << 20) throw Aviso{"Hacen falta 300 MB libres en el disco."};
    SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);

    av(0, 0); Oct exe = leeArchivo(c + "/MacOS/Fighties"); if (sha256(exe) != "11ca15ba82d5f3f7b85edc546dc0ed8fdda96c6614dc2f220bcfa8625fb2a37f") throw Aviso{"Fighties no es la version de Steam admitida (ver README)."}; av(0, .4f);
    if (sha256(leeArchivo(c + "/Resources/game.ios")) != "889a842e1ff5807dc537fa1560acf890c24dc9045c79cbc18363af526561067c") throw Aviso{"game.ios no es la version de Steam admitida (ver README)."}; av(0, 1);
    const Txt dat = sal + "/data", fin = dat + "/fighties", med = dat + "/a_medias"; _mkdir(dat.c_str());
    if (hay(fin)) { di("\n  Los datos ya estaban preparados: se aprovechan (borra la carpeta data para rehacerlos).\n"); fa = -1; }
    else { borraCarpeta(med); _mkdir(med.c_str()); preparaDatos(c + "/Resources", med + "/vsdata", [](int k, float x) { av(1 + k, x); }); av(3, 0); _mkdir((med + "/game").c_str());
        WIN32_FIND_DATAA w; HANDLE h = FindFirstFileA((c + "/Resources/*.ogg").c_str(), &w); if (h != INVALID_HANDLE_VALUE) { do { Oct b = leeArchivo(c + "/Resources/" + w.cFileName); escribeArchivo(med + "/game/" + w.cFileName, b.data(), b.size()); } while (FindNextFileA(h, &w)); FindClose(h); }
        escribeArchivo(med + "/Fighties", exe.data(), exe.size()); av(3, 1); if (rename(med.c_str(), fin.c_str())) throw Aviso{"No se puede dejar lista la carpeta " + fin}; }

    HRSRC r = FindResourceA(nullptr, "VPK", (LPCSTR)RT_RCDATA); std::vector<Ent> z = abreZip((const uint8_t*)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r)); bool puesto = false;
    Logica L = traduceLogica(exe, [](float x) { av(4, x); });
    for (auto& e : z) if (e.n == "eboot.bin") { rellenaHueco(e.d, L); Txt s = sha256(e.d); if (reg) fprintf(reg, "programa %s\n", s.c_str()); if (*SHA_EBOOT && s != SHA_EBOOT) throw Aviso{"El resultado no es el esperado. Vuelve a intentarlo."}; puesto = true; }
    if (!puesto) throw Aviso{"El programa esta dañado: descargalo otra vez."};
    const Txt puestas = ponImagenes(z, img);
    const Txt lleva = "Tu VPK lleva: el motor, la logica del juego traducida de tu copia y las letras libres.\r\n"
        "Imagenes tuyas: " + (puestas.empty() ? Txt("ninguna (icono y LiveArea de serie de la Vita)") : puestas) + ".\r\n"
        "No lleva las dos aceleraciones privadas del autor (salen del codigo del juego y no se reparten): puede haber bajadas en combates cargados.";
    Oct o = haceZip(z, [](float x) { av(5, x); }); const Txt vpk = sal + "/FightiesVita.vpk"; escribeArchivo(vpk + ".tmp", o.data(), o.size()); remove(vpk.c_str()); if (rename((vpk + ".tmp").c_str(), vpk.c_str())) throw Aviso{"No se puede escribir " + vpk}; av(5, 1);
    { std::vector<char> t(sizeof LEE + lleva.size() + 8); int k = snprintf(t.data(), t.size(), LEE, lleva.c_str()); escribeArchivo(sal + "/LEEME.txt", t.data(), (size_t)k); } unsigned s = (GetTickCount() - t0) / 1000;
    di("\n\n  LISTO en %u min %02u s.\n  Queda en: %s\n  Los pasos para la Vita estan en LEEME.txt.\n\n  %s\n", s / 60, s % 60, sal.c_str(), lleva.c_str()); if (pausa) ShellExecuteA(nullptr, "open", sal.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
int main(int n, char** v) {
    SetConsoleOutputCP(CP_UTF8); SetConsoleCP(CP_UTF8); t0 = GetTickCount(); int r = 0;
    try { corre(n, v); } catch (Aviso& a) { di("\n\n  ERROR: %s\n", a.t.c_str()); r = 1; } catch (std::exception& e) { di("\n\n  ERROR: %s\n", e.what()); r = 1; }
    if (reg) fclose(reg);
    if (pausa) { printf("\n  Pulsa Intro para cerrar / Press Enter to close.\n"); fflush(stdout); int c; while ((c = getchar()) != '\n' && c != EOF) {} }
    return r;
}
