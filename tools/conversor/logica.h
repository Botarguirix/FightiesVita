// Lee el ejecutable de Mac (Mach-O i386), traduce la logica y la deja en el hueco del motor (eboot.bin sin comprimir).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
struct Aviso { std::string t; };   // se lanza con throw: mensaje para la persona
using Avance = std::function<void(float)>;
struct Logica { std::vector<uint8_t> codigo, tabla; uint32_t funciones = 0; };   // tabla: ver tabla_hueco.c
Logica traduceLogica(const std::vector<uint8_t>& macho, const Avance& av, const char* volcado = nullptr);   // volcado: lista de comprobacion (como prepara.py)
void rellenaHueco(std::vector<uint8_t>& eboot, const Logica& l);
