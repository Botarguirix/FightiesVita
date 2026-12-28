/* Las tablas de la logica (XL_*), que normalmente genera xlall.py, sacadas al arrancar del hueco que rellena el convertidor. */
#include <stdint.h>
typedef void (*fn)(void *);
#define MAXF 4096
int XL_N; uint32_t XL_ADDR[MAXF]; fn XL_FN[MAXF]; const char *XL_NAME[MAXF];
extern const uint8_t g_hueco[], g_hueco_tabla[];
__attribute__((constructor(101))) static void inicia(void) {
    const uint32_t *t = (const uint32_t *)g_hueco_tabla; uint32_t n = t[0]; if (n > MAXF) n = 0;
    for (uint32_t k = 0; k < n; k++) { XL_ADDR[k] = t[1 + 3 * k]; XL_FN[k] = (fn)(uintptr_t)(g_hueco + t[2 + 3 * k] + 1); XL_NAME[k] = (const char *)g_hueco_tabla + t[3 + 3 * k]; }
    XL_N = (int)n;
}
