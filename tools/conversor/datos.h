#pragma once
#include "logica.h"
void preparaDatos(const std::string& recursos, const std::string& vsdata, const std::function<void(int fase, float)>& av);   // game.ios -> vsdata compacta
std::vector<uint8_t> leeArchivo(const std::string& p);
void escribeArchivo(const std::string& p, const void* d, size_t n);
