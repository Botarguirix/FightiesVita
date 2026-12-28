/* Banco del traductor directo en el PC: el juego entero (vsrunner) con cada funcion F_x ejecutada en su version ARM dentro de armsim.c.
   Asi la huella de una pelea se compara con la de la version compilada, sin emulador y sin depender de la velocidad. Lo monta banco.sh. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "xlrt_mac.h"
#include "armsim.c"
#include "sim_tabla.h"   /* SIM_ISLA, SIM_NISLA, isla[] {tipo, funcion} */
#define GM 0x10000000u
#define PILA 0x60000000u
#define NPILA (4u << 20)
uint8_t *arm_code; static uint8_t *pila; static uint32_t spsim = PILA + NPILA - 64; static CPU *cpu; static uint64_t pasos, basura = 88172645463325252ull;
typedef struct { uint32_t r[16]; uint32_t cpsr, df; CPU *c; X x[8]; } dstate; int dslow(dstate *, uint32_t, uint32_t);
uint8_t *arm_ptr(uint32_t a, int wr) {
    if (a & 0x80000000u) return wr ? vwr(a) : vrd(a);          /* variable de instancia: aqui sigue siendo virtual */
    if (a - GM < WSIZE) return gmem + (a - GM);
    if (a - PILA < NPILA) return pila + (a - PILA);
    if (!wr && a - ARM_COD < SIM_TAM) return arm_code + (a - ARM_COD);
    return 0;
}
static void muere(arm *A, const char *q) {
    fprintf(stderr, "[sim] %s en +%x, fallo %08x, pasos %llu\n", q, A->r[15] - ARM_COD, A->fault, (unsigned long long)pasos);
    for (int i = 0; i < 16; i++) fprintf(stderr, " r%d=%08x", i, A->r[i]); fprintf(stderr, "\n"); fflush(stderr); abort();
}
static void sucio(arm *A, int todo) {   /* lo que una funcion de C puede pisar, a la basura: el codigo no debe contar con ello */
    basura ^= basura << 13; basura ^= basura >> 7; basura ^= basura << 17; uint32_t b = (uint32_t)basura;
    A->n = b & 1; A->z = b >> 1 & 1; A->c = b >> 2 & 1; A->v = b >> 3 & 1;
    if (todo) { A->r[3] = b; A->r[9] = ~b; A->r[12] = b * 3; for (int i = 0; i < 32; i++) A->f.q[i] = basura + (uint64_t)i; }
}
static uint32_t tr_a, tr_b, tr_n; static int tr_on;   /* SIM_TRAZA=desde,hasta,vez: los saltos de esa funcion desde su llamada numero "vez" (400 llamadas) */
static void isleta(arm *A, uint32_t k) {   /* lo que hace dasm.S, en C */
    uint32_t *r = A->r, s = r[13]; CPU *c = cpu; int t = isla[k].tipo; r[15] = r[14];
#define A_CPU() (c->r[0] = r[0], c->r[1] = r[2], c->r[2] = r[1])
#define DE_CPU() (r[0] = c->r[0], r[2] = c->r[1], r[1] = c->r[2], r[7] = c->r[4] + GM)
    if (t == T_NAT || t == T_ATAJO || t == T_ATAJOL || t == T_ICALL) {
        uint32_t esp = r[7] - GM - (t == T_NAT || t == T_ICALL ? 4 : 0), ret = r[14], viejo = spsim;
        A_CPU(); c->r[4] = esp; c->r[5] = r[8] - GM; if (t != T_NAT) { c->r[3] = r[4]; c->r[6] = r[5]; c->r[7] = r[6]; }
        spsim = s - 8; int hecho = 0;
        if (t == T_ICALL) CALLI(c, r[3]); else if (t == T_ATAJO) hecho = ((int (*)(CPU *))isla[k].f)(c); else ((void (*)(CPU *))isla[k].f)(c);
        spsim = viejo; cpu = c;
        uint32_t esp2 = c->r[4]; sucio(A, 1); DE_CPU();
        if (t == T_ATAJO && hecho) { r[7] = esp2 + GM; memcpy(&r[15], arm_ptr(s + 4, 0), 4); r[13] = s + 8; }   /* vuelve por la funcion */
        else { if (t == T_ATAJO || t == T_ATAJOL) r[7] = esp + GM; r[15] = ret; }
        return;
    }
    switch (t) {
    case T_VRD3: case T_VRD12: case T_VWR3: case T_VWR12: { uint32_t *q = &r[t == T_VRD3 || t == T_VWR3 ? 3 : 12]; if (!(*q & 0x80000000u)) *q += GM; else if (t >= T_VWR3) vwr(*q); sucio(A, 0); } break;
    case T_CVTT: { double d = A->f.d[16]; r[3] = d > -2147483649.0 && d < 2147483648.0 ? (uint32_t)(int32_t)d : 0x80000000u; r[12] = 0xdeadbeef; A->f.q[17] = 1; sucio(A, 0); } break;
    case T_SLOW: { dstate d; uint32_t w; memcpy(&w, arm_code + ((r[14] & ~1u) - ARM_COD), 4); memcpy(d.r, r, 64); d.r[7] -= GM; d.r[8] -= GM; d.c = c; memcpy(d.x, A->f.q, 128);
        if (dslow(&d, w, r[3])) muere(A, "lenta"); memcpy(A->f.q, d.x, 128); uint32_t r7 = r[7], r8 = r[8]; memcpy(r, d.r, 32); r[7] = r7; r[8] = r8; r[9] = r[12] = 0xdeadbeef; r[15] = r[14] + 4; } break;
    case T_FLD64: case T_FLD32: { F87 q = {0, 0, 0, 1}; uint8_t *p = arm_ptr(r[3], 0); if (t == T_FLD64) memcpy(&q.d, p, 8); else { float f; memcpy(&f, p, 4); q.d = f; } st_push(c, q); r[9] = r[12] = 0xdeadbeef; } break;
    case T_FSTP64: case T_FSTP32: { double v = st_d(st_get(c, 0)); uint8_t *p = arm_ptr(r[3], 1); if (t == T_FSTP64) memcpy(p, &v, 8); else { float f = (float)v; memcpy(p, &f, 4); } st_pop(c); r[9] = r[12] = 0xdeadbeef; } break;
    default: muere(A, "trampa");
    }
}
void sim_corre(CPU *c, uint32_t off) {   /* h_entry */
    if (!arm_code) { FILE *f = fopen(getenv("DIRECTO_BIN"), "rb"); arm_code = malloc(SIM_TAM); if (!f || fread(arm_code, 1, SIM_TAM, f) != SIM_TAM) { fprintf(stderr, "[sim] sin DIRECTO_BIN\n"); exit(3); } fclose(f); pila = malloc(NPILA); fprintf(stderr, "[sim] logica directa en ARM simulado\n"); }
    arm A; memset(&A, 0, sizeof A); CPU *antes = cpu; uint32_t viejo = spsim, *r = A.r, fin = ARM_COD + 0x0ffffff0u; cpu = c; sucio(&A, 1);
    r[0] = c->r[0]; r[2] = c->r[1]; r[1] = c->r[2]; r[4] = c->r[3]; r[7] = c->r[4] + GM + 4; r[8] = c->r[5] + GM; r[5] = c->r[6]; r[6] = c->r[7]; r[10] = 0x50000000u; r[11] = GM; r[13] = viejo; r[14] = fin | 1; r[15] = ARM_COD + off;
    { static int ini, veces; if (!ini) { ini = 1; if (getenv("SIM_TRAZA")) sscanf(getenv("SIM_TRAZA"), "%u,%u,%u", &tr_a, &tr_b, &tr_n); } if (tr_a && off == tr_a) tr_on = ++veces >= (int)tr_n && veces < (int)tr_n + 400; if (tr_a && off == tr_a && tr_on) printf("[vez] %d\n", veces); }
    uint32_t ant = off;
    for (;;) {
        uint32_t p = (r[15] & ~1u) - ARM_COD;
        if (p >= SIM_ISLA) { if (p == 0x0ffffff0u) break; if (p >= SIM_TAM || (p - SIM_ISLA) & 15) muere(&A, "fuera"); isleta(&A, (p - SIM_ISLA) >> 4); continue; }
        if (tr_on && p < SIM_ISLA) { if (p - ant > 4) fprintf(stdout, "[salto] %u %u\n", ant, p); }
        ant = p;
        int e = arm_step(&A); if (e == A_BL) arm_branch(&A); else if (e) muere(&A, e == A_FAULT ? "direccion no valida" : "instruccion desconocida");
        if (A.bad) { static int av; if (av++ < 5) fprintf(stderr, "[sim] acceso que la Vita rechazaria en +%x\n", p); A.bad = 0; }
    }
    if (r[13] != viejo || r[11] != GM || r[10] != 0x50000000u) muere(&A, "pila descuadrada");
    pasos += A.steps; c->r[0] = r[0]; c->r[1] = r[2]; c->r[2] = r[1]; c->r[3] = r[4]; c->r[4] = r[7] - GM; c->r[5] = r[8] - GM; c->r[6] = r[5]; c->r[7] = r[6]; cpu = antes;
}
