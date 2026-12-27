#!/usr/bin/env bash
# Compara runner/src/audio.cpp con otra version: el sonido tiene que salir identico. Uso: prueba_audio.sh OTRO_audio.cpp
cd "$(dirname "$0")/.." || exit 1; export PATH=/c/msys64/ucrt64/bin:$PATH; O=work/prueba_audio; mkdir -p $O
D=build/vita3k/fs/ux0/data/fighties/vsdata/snd; M=$(ls work/mac/Fighties.app/Contents/Resources/m_tank1.ogg)
for k in a b; do f=$1; [ $k = b ] && f=runner/src/audio.cpp; g++ -O2 -std=c++17 -Irunner/src tests/audio_igual.cpp -x c++ $f -o $O/$k.exe -lvorbisfile -lvorbis -logg || exit 1; done
for k in a b; do $O/$k.exe $O/$k.pcm "$M" $(ls $D/* | head -20); done
cmp $O/a.pcm $O/b.pcm && echo "IDENTICO ($(stat -c %s $O/a.pcm) bytes)"
