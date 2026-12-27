// Compresor LZ4 del runner como DLL, para tools/compactar_tex.py (ctypes)
#include "../src/lz4lite.h"
#include <cstring>
#include <vector>
extern "C"
#ifdef _WIN32
__declspec(dllexport)
#endif
size_t comprime(const uint8_t* s, size_t n, uint8_t* d, size_t cap) {
    std::vector<uint8_t> o; lz4lite::compress(s, n, o);
    if (o.size() > cap) return 0;
    std::memcpy(d, o.data(), o.size()); return o.size();
}
