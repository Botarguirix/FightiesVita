// Sin memoria: antes de caer deja escrito cuanto se pidio, desde donde y cuanto quedaba (save/sinmemoria.txt). Con addr2line sale la linea.
#ifdef __vita__
#include <malloc.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include <new>
#include <algorithm>
static void sinMemoria(size_t n) {
    static volatile int dentro = 0; if (dentro++) return;
    char b[1600]; struct mallinfo mi = mallinfo(); uint32_t aqui = 0;
    int k = std::snprintf(b, sizeof b, "pedidos %u bytes, hilo %08x, main %08x, heap: %u reservado, %u usado, %u libre%c", (unsigned)n, (unsigned)sceKernelGetThreadId(), (unsigned)(uintptr_t)&sinMemoria, (unsigned)mi.arena, (unsigned)mi.uordblks, (unsigned)mi.fordblks, 10);
    const uint32_t* sp = &aqui; const uint32_t ini = ((uint32_t)(uintptr_t)&sinMemoria & 0xFF000000u) - 0x0u;
    SceKernelThreadInfo ti{}; ti.size = sizeof ti; const uint32_t* fin = sp; if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &ti) >= 0) fin = std::min(sp + 700, (const uint32_t*)((char*)ti.stack + ti.stackSize));
    k += std::snprintf(b + k, sizeof b - k, "hilo \"%s\"%c", ti.name, 10);
    for (int i = 0, m = 0; sp + i < fin && m < 60 && k < 1500; i++) { uint32_t v = sp[i]; if ((v & 1) && v > ini && v < ini + 0x2100000u) { k += std::snprintf(b + k, sizeof b - k, "%08x ", (unsigned)v); m++; } }
    SceUID f = sceIoOpen("ux0:data/fighties/save/sinmemoria.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777); if (f >= 0) { sceIoWrite(f, b, k); sceIoClose(f); }
}
void* operator new(size_t n) { if (void* p = std::malloc(n ? n : 1)) return p; sinMemoria(n); throw std::bad_alloc(); }
void* operator new[](size_t n) { return operator new(n); }
#endif
