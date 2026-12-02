cmake_minimum_required(VERSION 3.13)
project(LiveLaunch C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(PLUGIN_NAME LiveLaunch)

# 1. Compilar el código fuente a un ELF
add_executable(${PLUGIN_NAME} source/main.c)

# 2. Plugin: sin crt0, el punto de entrada es module_start
target_link_options(${PLUGIN_NAME} PRIVATE -nostdlib)

target_link_libraries(${PLUGIN_NAME}
    SceCtrl_stub
    SceAppMgr_stub
    SceLibKernel_stub
    SceKernelThreadMgr_stub
)

# 3. Convertir el ELF a un plugin .suprx
vita_create_self(${PLUGIN_NAME}.suprx ${PLUGIN_NAME} CONFIG ${CMAKE_SOURCE_DIR}/exports.yml)
