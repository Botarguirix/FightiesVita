/* Traductor directo de toda la logica del juego, en el PC. uso: directo MACHO lista.tsv SALIDA [dir ...]
   Escribe SALIDA.bin (codigo) y SALIDA.S (lo incrusta, nombra cada funcion F_dir y pone los enlaces a la capa). Deriva del juego: a work/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "emit.h"
static gctx G;
typedef struct { uint32_t lo, hi, off, len; uint8_t *code; fixup *fx; uint32_t nfx; } fn;
static fn *F; static uint32_t nf; static struct { uint32_t a; char n[200]; } *N; static uint32_t nn; static int32_t *NI, *FI;
static struct { uint32_t a, n; int ix; uint32_t *t; } SW[256]; static uint32_t nsw;
static int in(uint32_t a) { return a >= G.text_lo && a < G.text_hi; }
static int func_at(uint32_t a) { return in(a) ? FI[a - G.text_lo] - 1 : -1; }
static int nat_at(uint32_t a, int call) { (void)call; for (uint32_t k = in(a) ? NI[a - G.text_lo] : 0; k; ) return (int)k - 1; if (!in(a)) for (uint32_t k = 0; k < nn; k++) if (N[k].a == a) return (int)k; return -1; }
static struct { uint32_t a; int ini, n; } AT[32]; static int nat;
static int atajo(uint32_t a, int ini) { for (int k = 0; k < nat; k++) if (AT[k].a == a && AT[k].ini == ini) return AT[k].n; return -1; }
static uint32_t thunk(uint32_t a) { (void)a; return 0; }
static uint32_t sw(uint32_t a, int *ix, const uint32_t **t) { for (uint32_t k = 0; k < nsw; k++) if (SW[k].a == a) { *ix = SW[k].ix; *t = SW[k].t; return SW[k].n; } return 0; }
static const char *const HN[H_N] = {"h_entry", "h_nat", 0, 0, "h_slow", "h_icall", "h_cvtt", "h_trap", "h_fld64", "h_fld32", "h_fstp64", "h_fstp32", "h_vrd3", "h_vrd12", "h_vwr3", "h_vwr12"};
static uint8_t *B; static uint32_t done; static FILE *fs;
static void p16(uint32_t o, uint32_t v) { B[o] = (uint8_t)v; B[o + 1] = (uint8_t)(v >> 8); }
static void br(uint32_t o, uint32_t t, int link) { int32_t d = (int32_t)(t - (o + 4)); uint32_t s = d < 0, u = (uint32_t)d >> 1, j1 = !((u >> 22 & 1) ^ s), j2 = !((u >> 21 & 1) ^ s);
    if (d >= 16777216 || d < -16777216) { fprintf(stderr, "salto demasiado largo\n"); exit(1); } p16(o, 0xF000 | s << 10 | (u >> 11 & 0x3ff)); p16(o + 2, (link ? 0xD000 : 0x9000) | j1 << 13 | j2 << 11 | (u & 0x7ff)); }
static void hasta(uint32_t o) { if (o > done) fprintf(fs, ".incbin DIRECTO_BIN,%u,%u\n", done, o - done); done = o; }

int main(int ac, char **av) {
    if (ac < 4) { fprintf(stderr, "uso: directo MACHO lista.tsv SALIDA [direccion...]\n"); return 2; }
    FILE *f = fopen(av[1], "rb"); if (!f) return 2; fseek(f, 0, 2); G.size = (uint32_t)ftell(f); rewind(f); uint8_t *d = malloc(G.size); if (fread(d, 1, G.size, f) != G.size) return 2; fclose(f); G.file = d;
    G.func_at = func_at; G.nat_at = nat_at; G.thunk = thunk; G.sw = sw; G.atajo = atajo; F = calloc(8000, sizeof *F); N = calloc(8000, sizeof *N);
    f = fopen(av[2], "r"); if (!f) return 2; char c[4]; uint32_t trampas[64], nt = 0;
    while (fscanf(f, "%3s", c) == 1) {
        if (*c == 'T') { if (fscanf(f, "%x %x %x", &G.text_lo, &G.text_hi, &G.text_off) != 3) return 2; FI = calloc(G.text_hi - G.text_lo + 1, 4); NI = calloc(G.text_hi - G.text_lo + 1, 4); }
        else if (*c == 'F') { if (fscanf(f, "%x %x", &F[nf].lo, &F[nf].hi) != 2) return 2; FI[F[nf].lo - G.text_lo] = (int32_t)nf + 1; nf++; }
        else if (*c == 'N') { if (fscanf(f, "%x %199s", &N[nn].a, N[nn].n) != 2) return 2; nn++; if (in(N[nn - 1].a)) NI[N[nn - 1].a - G.text_lo] = (int32_t)nn; }
        else if (*c == 'A' || *c == 'L') { if (fscanf(f, "%x", &AT[nat].a) != 1) return 2; AT[nat].ini = *c == 'A'; AT[nat].n = (int)nn; N[nn].a = 0; snprintf(N[nn++].n, 200, "%s_%x", *c == 'A' ? "NAT" : "NATL", AT[nat].a); nat++; }
        else if (*c == 'X') { if (fscanf(f, "%x", &trampas[nt++ & 63]) != 1) return 2; }
        else if (*c == 'S') { uint32_t n; if (fscanf(f, "%x %d %u", &SW[nsw].a, &SW[nsw].ix, &n) != 3) return 2; SW[nsw].n = n; SW[nsw].t = malloc(4 * n); for (uint32_t k = 0; k < n; k++) if (fscanf(f, "%x", &SW[nsw].t[k]) != 1) return 2; nsw++; }
    }
    fclose(f); G.trampas = trampas; G.ntrampas = nt;
    char nm[512]; tresult r; clock_t t0 = clock(); static uint32_t un[24], so[4][256], bo[64], no[64]; uint64_t ni = 0, na = 0, np = 0, nl = 0, tot = 0;
    snprintf(nm, sizeof nm, "%s.unh", av[3]); FILE *fu = fopen(nm, "w");
    for (uint32_t k = 0; k < nf; k++) { fn *q = &F[k]; if (ac > 4) { int si = 0; for (int j = 4; j < ac; j++) si |= strtoul(av[j], 0, 16) == q->lo; if (!si) continue; }
        int e = translate(&G, q->lo, q->hi, 1, &r); if (e) { fprintf(stderr, "error %d en %x\n", e, q->lo); return 1; }
        if (getenv("DIRECTO_MAPA") && strtoul(getenv("DIRECTO_MAPA"), 0, 16) == q->lo) for (uint32_t o = 0, v = 0; o < r.len; o += 2) { uint32_t x = x86_of(o); if (x != v) printf("mapa %u %x\n", o, x); v = x; }
        q->len = r.len; q->nfx = r.nfx; q->code = malloc(r.len); memcpy(q->code, r.code, r.len); q->fx = malloc(r.nfx * sizeof(fixup) + 1); memcpy(q->fx, r.fx, r.nfx * sizeof(fixup));
        ni += r.nins; na += r.narm; np += r.npool; nl += r.nslow; tot += r.len; for (int j = 0; j < 24; j++) { un[j] += r.unh[j]; if (r.unh[j]) fprintf(fu, "%x %s x%u\n", q->lo, UNH[j], r.unh[j]); }
        for (int j = 0; j < 64; j++) { bo[j] += r.bytes_op[j]; no[j] += r.n_op[j]; } for (int m = 0; m < 4; m++) for (int j = 0; j < 256; j++) so[m][j] += r.slowop[m][j]; }
    fclose(fu); printf("traducido en %.2f s: %u instr x86 -> %u ARM, %.2f MiB (constantes %.2f), lentas %u\nsin tratar:", (double)(clock() - t0) / CLOCKS_PER_SEC, (unsigned)ni, (unsigned)na, tot / 1048576.0, np / 1048576.0, (unsigned)nl);
    for (int j = 0; j < 24; j++) if (un[j]) printf(" [%s] %u;", UNH[j], un[j]);
    printf("\nlentas:"); for (int m = 0; m < 4; m++) for (int j = 0; j < 256; j++) if (so[m][j]) printf(" %d:%02x=%u", m, j, so[m][j]);
    printf("\nbytes por clase:"); for (int j = 0; j < 64; j++) if (bo[j] > 20000) printf(" op%d %u/%u=%.1f", j, bo[j], no[j], (double)bo[j] / no[j]);
    printf("\n");
    /* una sola region de menos de 16 MiB: funciones y, al final, la isla (16 octetos por destino de fuera) */
    uint32_t p = 0, ne = 0, isl; uint32_t *ex = malloc(4 * 20000), *slot = calloc(3 * 65536, 4);
#define SL(x) slot[(X_KIND(x) == X_HELP ? 0 : 65536) + X_IDX(x)]
    for (uint32_t k = 0; k < nf; k++) if (F[k].code) { F[k].off = p + 8; p += 8 + ((F[k].len + 3) & ~3u);
        for (uint32_t j = 0; j < F[k].nfx; j++) { uint32_t x = F[k].fx[j].ext; if (X_KIND(x) == X_FUNC) { if (!F[X_IDX(x)].code && ac <= 4) return 3; continue; } if (!SL(x)) { ex[ne++] = x; SL(x) = ne; } } }
    isl = p; p += 16 * (ne + 1); B = calloc(p + 16, 1);
    snprintf(nm, sizeof nm, "%s.S", av[3]); fs = fopen(nm, "w");
    fprintf(fs, "/* generado por tools/directo: deriva del juego, no va al repositorio */\n.syntax unified\n.thumb\n.section .text.directo,\"ax\",%%progbits\n.p2align 4\n.global g_direct\ng_direct:\n");
    for (uint32_t k = 0; k < nf; k++) { fn *q = &F[k]; if (!q->code) continue; p16(q->off - 8, 0xF20F); p16(q->off - 6, 0x0C04); br(q->off - 4, isl, 0); memcpy(B + q->off, q->code, q->len);
        for (uint32_t j = 0; j < q->nfx; j++) { uint32_t x = q->fx[j].ext, o = q->off + q->fx[j].off; int link = (B[o + 3] & 0x40) != 0;
            br(o, X_KIND(x) == X_FUNC ? F[X_IDX(x)].off + (x & X_SKIP ? 4 : 0) : isl + 16 * SL(x), link); } }
    for (uint32_t k = 0; k <= ne; k++) { uint32_t o = isl + 16 * k, x = k ? ex[k - 1] : X_HELP | H_ENTRY;
        if (X_KIND(x) == X_HELP) { p16(o, 0xF8DF); p16(o + 2, 0xF000); hasta(o + 4); fprintf(fs, ".word %s,0,0\n", HN[X_IDX(x)]); }
        else { p16(o, 0xF8DF); p16(o + 2, 0xC004); p16(o + 4, 0xF8DF); p16(o + 6, 0xF004); hasta(o + 8); { const char *n = N[X_IDX(x)].n; if (!strncmp(n, "NAT", 3)) fprintf(fs, ".word %s,%s\n", n, n[3] == 'L' ? "h_atajol" : "h_atajo"); else fprintf(fs, ".word IMP_%s,h_nat\n", n); } }
        done = o + 16; }
    for (uint32_t k = 0; k < nf; k++) if (F[k].code) fprintf(fs, ".global DF(%x)\n.type DF(%x),%%function\n.thumb_set DF(%x),g_direct+%u\n", F[k].lo, F[k].lo, F[k].lo, F[k].off - 8);
    fclose(fs); snprintf(nm, sizeof nm, "%s.bin", av[3]); f = fopen(nm, "wb"); fwrite(B, 1, p, f); fclose(f);
    printf("total %.2f MiB, %u destinos de fuera\n", p / 1048576.0, ne); return 0;
}
