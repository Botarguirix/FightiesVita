#pragma once
#include "logica.h"
// Cualquier PNG o JPG -> PNG de 8 bits con paleta de 256, al tamano que pide la Vita (otra cosa da el error 0x8010113D al instalar).
std::vector<uint8_t> imagenVita(const std::vector<uint8_t>& original, int ancho, int alto);
