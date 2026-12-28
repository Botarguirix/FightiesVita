"""Hueco del motor para el convertidor: escribe hueco.S (sin nada del juego) y nativas.inc. Uso: plantilla.py SALIDA_DIR TAM_CODIGO TAM_TABLA
Distribucion: marca de 32 octetos | isla (16 octetos por salto, ver logica.cpp) | hueco del codigo | hueco de la tabla."""
import os, sys
sal, cod, tab = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
nat = [l.strip() for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "nativas.txt")) if l.strip()]
AUX = ["h_entry", "h_nat", None, None, "h_slow", "h_icall", "h_cvtt", "h_trap", "h_fld64", "h_fld32", "h_fstp64", "h_fstp32", "h_vrd3", "h_vrd12", "h_vwr3", "h_vwr12"]  # orden de emit.h
o = [".syntax unified", ".thumb", '.section .text.directo,"ax",%progbits', ".p2align 4",
     f'.ascii "FIGHTIES-HUECO-1"\n.word {16 * (1 + len(AUX) + len(nat))},{cod},{tab},0']
for h in ["h_entry"] + AUX: o.append(f".hword 0xF8DF,0xF000\n.word {h or 'h_trap'},0,0")        # ldr.w pc, [pc]
for n in nat: o.append(f".hword 0xF8DF,0xC004,0xF8DF,0xF004\n.word IMP_{n},h_nat")                # ldr.w ip, [pc, #4]; ldr.w pc, [pc, #4]
o.append(f".global g_hueco\ng_hueco:\n.space {cod}\n.global g_hueco_tabla\ng_hueco_tabla:\n.space {tab}\n")
open(os.path.join(sal, "hueco.S"), "w", newline="\n").write("\n".join(o))
open(os.path.join(sal, "nativas.inc"), "w", newline="\n").write("".join(f'"{n}",\n' for n in nat))
