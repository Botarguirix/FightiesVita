// Mezcla un guion fijo (efectos, musica en bucle, tono y volumen) y escribe el PCM: dos versiones de audio.cpp tienen que dar lo mismo.
// Uso: tools/prueba_audio.sh OTRO_audio.cpp
#include "audio.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
namespace vs { void logf(const char* f, ...) { va_list a; va_start(a, f); std::vfprintf(stderr, f, a); va_end(a); } }
int main(int n, char** v) {   // SALIDA MUSICA EFECTO...
    FILE* o = std::fopen(v[1], "wb"); static int16_t b[2048]; double us = 0, peor = 0; uint32_t r = 7; auto az = [&] { return (r = r * 1103515245u + 12345u) >> 16; };
    for (int i = 3; i < n; i++) audio::stop(audio::play(v[i], false, false, 1, 1, 0));   // en memoria antes de empezar
    int m = audio::play(v[2], true, true, 0.5f, 1, 1); std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    int bl = 44100 / 1024 * 150;   // 150 s: la musica da la vuelta
    for (int k = 0; k < bl; k++) {
        if (k % 9 == 0) { int id = audio::play(v[3 + az() % (n - 3)], false, az() % 8 == 0, 0.2f + az() % 8 / 10.f, az() % 5 ? 1.f : 0.8f + az() % 5 / 10.f, 2 + az() % 4); if (az() % 6 == 0) audio::setGain(id, 0.1f, 300); }
        if (k % 200 == 199) audio::stopTag(2 + az() % 4);
        if (k % 700 == 699) audio::setGain(m, k / 700 % 2 ? 0.2f : 0.6f, 500);
        auto t = std::chrono::steady_clock::now(); audio::mix(b, 1024);
        double d = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t).count(); us += d; if (d > peor) peor = d;
        std::fwrite(b, 1, sizeof b, o);
    }
    std::fclose(o); std::printf("%d bloques, media %.0f us, peor %.0f us\n", bl, us / bl, peor);
}
