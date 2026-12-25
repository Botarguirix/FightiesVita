// La newlib del VitaSDK no protege la tabla de archivos: __sfp_lock_acquire() no hace nada ("dummy lock routines for single-threaded
// aps", sys/lock.h). Dos hilos que abren a la vez pueden recibir la misma FILE y uno lee con el archivo del otro: el cargador de laminas
// caia al arrancar 1 de cada ~10 veces. malloc si esta protegido. Con -Wl,--wrap todas las aperturas y cierres del VPK pasan por aqui.
#ifdef __vita__
#include <cstdio>
#include <psp2/kernel/threadmgr.h>
static SceKernelLwMutexWork gM; static bool gHay = false;
__attribute__((constructor(101))) static void crea() { gHay = sceKernelCreateLwMutex(&gM, "archivos", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, nullptr) >= 0; }
struct Turno { bool t = gHay; Turno() { if (t) sceKernelLockLwMutex(&gM, 1, nullptr); } ~Turno() { if (t) sceKernelUnlockLwMutex(&gM, 1); } };
extern "C" {
FILE* __real_fopen(const char*, const char*); int __real_fclose(FILE*); FILE* __real_fdopen(int, const char*); FILE* __real_freopen(const char*, const char*, FILE*);
FILE* __wrap_fopen(const char* p, const char* m) { Turno t; return __real_fopen(p, m); }
int __wrap_fclose(FILE* f) { Turno t; return __real_fclose(f); }
FILE* __wrap_fdopen(int d, const char* m) { Turno t; return __real_fdopen(d, m); }
FILE* __wrap_freopen(const char* p, const char* m, FILE* f) { Turno t; return __real_freopen(p, m, f); }
}
#endif
