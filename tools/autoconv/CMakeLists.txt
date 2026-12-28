cmake_minimum_required(VERSION 3.16)
project(autoconv C CXX)
set(CMAKE_CXX_STANDARD 17)
include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
set(R ${CMAKE_SOURCE_DIR}/../..)
add_executable(autoconv main.cpp ${R}/tools/conversor/logica.cpp ${R}/tools/conversor/datos.cpp ${R}/tools/directo/emit.c ${R}/tools/directo/x86dec.c
    ${R}/runner/src/convert.cpp ${R}/runner/src/convert_vsd.cpp ${R}/runner/src/stbimpl.cpp)
target_include_directories(autoconv PRIVATE ${R}/tools/conversor ${NATIVAS_DIR})
target_compile_definitions(autoconv PRIVATE CONVERSOR)
target_compile_options(autoconv PRIVATE -O2 -w)
target_link_libraries(autoconv vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub z SceKernelDmacMgr_stub SceCommonDialog_stub SceGxm_stub
    SceDisplay_stub SceSysmodule_stub SceAppMgr_stub SceAppUtil_stub SceCtrl_stub ScePower_stub SceKernelThreadMgr_stub SceLibKernel_stub SceIofilemgr_stub -Wl,--whole-archive pthread -Wl,--no-whole-archive m c)
vita_create_self(eboot.bin autoconv UNSAFE)
