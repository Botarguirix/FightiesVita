/* Instrucciones x86 poco frecuentes del traductor directo (h_slow en dasm.S): las 5 que usa el juego. Copiado en parte de RivalsVita. */
#include <math.h>
#include <stdio.h>
#define XL_NOCHECK
#include "xlrt_mac.h"
typedef struct { uint32_t r[16]; uint32_t cpsr, df; CPU *c;
#ifdef __arm__
    uint32_t pad;
#endif
    X x[8]; } dstate;   /* r: numeracion de ARM (emit.c), direcciones de invitado */
#ifdef __arm__
_Static_assert(__builtin_offsetof(dstate, x) == 80 && __builtin_offsetof(CPU, st) == 160 && __builtin_offsetof(CPU, top) == 352 && sizeof(F87) == 24, "dasm.S");
_Static_assert(__builtin_offsetof(F87, isint) == 16 && __builtin_offsetof(F87, used) == 17 && sizeof(VInst) == 12, "dasm.S");
#endif
void falta(const char *n);
int dslow(dstate *s, uint32_t w0, uint32_t ea) {
    int b = w0 & 255, mr = w0 >> 8 & 255, map = w0 >> 24 & 3, g = mr >> 3 & 7, m = mr < 0xC0, pfx = w0 >> 30 & 3; CPU *c = s->c;
    if (map == 0 && b == 0xDD && m && g == 1) { uint16_t k = c->fcw; c->fcw |= 0x0c00; F87IST64(ea); c->fcw = k; FPOP(); return 0; }   /* fisttp */
    if (map == 1 && pfx == 1) { X a = s->x[g], y = m ? LD128(ea) : s->x[mr & 7], *d = &s->x[g];
        if (b == 0x15) { d->q[0] = a.q[1]; d->q[1] = y.q[1]; return 0; }                                                               /* unpckhpd */
        if (b == 0xFE) { for (int i = 0; i < 4; i++) d->d[i] = a.d[i] + y.d[i]; return 0; } }                                           /* paddd */
    return 1;
}
void h_slow_mal(uint32_t lr) { char t[48]; snprintf(t, sizeof t, "directo: instruccion en %08x", (unsigned)lr); falta(t); }
void h_trampa(uint32_t a) { char t[48]; snprintf(t, sizeof t, "directo: parada en %x", (unsigned)a); falta(t); }
