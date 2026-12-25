// Partida en red: solo viajan los botones (red.cpp)
#pragma once
#include <stdint.h>
enum { RED_MAX = 4, RED_PAD = 6 };   // RED_PAD: 16 botones (2 bytes) y 4 ejes (-127..127)
typedef struct {
    int port;                 /* puerto UDP propio */
    int adhoc;                /* 1: ademas de por broadcast, se busca en la lista de consolas del sistema */
    int players;              /* con cuantos se empieza (2..4) */
    int loss;                 /* pruebas: % de paquetes que se tiran */
    uint32_t data;            /* version del port y del juego: solo se juntan las iguales */
    int delay;                /* 0: segun el ping; si no, pasos fijos */
    const char *peer;         /* "ip:puerto[,ip:puerto...]" (pruebas); NULL: se busca en la red local */
    uint32_t id;              /* pruebas: orden fijo (el mas bajo es el jugador 1); 0: al azar */
} red_cfg;
extern int red_on; extern uint32_t red_n, red_seed; extern double red_wait_ms;
int red_open(const red_cfg *c);              /* 0: bien */
int red_lobby(char *text, int max);          /* 1: empieza la partida; 0: seguir llamando; text: que ensenar */
void red_cancel(void);
void red_step(const uint8_t local[RED_PAD], uint32_t hash);  /* una vez por paso del juego: manda los mios y espera los de todos */
int red_pad(int k, uint8_t g[RED_PAD]);      /* 0: ese mando no existe */
int red_me(void); int red_players(void); int red_desync(void); int red_alone(void);
