/* Solo en la version con contadores (PGO=gen tools/vita.sh): guarda cuantas veces pasa el juego por cada sitio, para que el compilador
   ordene y afine el codigo de verdad usado. La libreria de Vita trae la parte que cuenta, pero no la que escribe archivos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct gcov_info; static const struct gcov_info *L[256]; static int n;
void __gcov_init(struct gcov_info *i) { if (n < 256) L[n++] = i; }
void __gcov_exit(void) {}
extern void __gcov_info_to_gcda(const struct gcov_info *, void (*)(const char *, void *), void (*)(const void *, unsigned, void *), void *(*)(unsigned, void *), void *);
static char nom[512]; static char *b; static unsigned t, cap;
static void nombre(const char *f, void *a) { strncpy(nom, f ? f : "?", sizeof nom - 1); }
static void dato(const void *d, unsigned k, void *a) { if (t + k > cap) { cap = (t + k) * 2; b = realloc(b, cap); } memcpy(b + t, d, k); t += k; }
static void *pide(unsigned k, void *a) { return malloc(k); }
void perfil_guarda(const char *r) { FILE *f = fopen(r, "wb"); if (!f) return; for (int i = 0; i < n; i++) { t = 0; nom[0] = 0; __gcov_info_to_gcda(L[i], nombre, dato, pide, 0); unsigned l = strlen(nom); fwrite(&l, 4, 1, f); fwrite(nom, 1, l, f); fwrite(&t, 4, 1, f); fwrite(b, 1, t, f); } fclose(f); fprintf(stderr, "[perfil] %d archivos\n", n); }
