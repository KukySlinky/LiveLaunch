cmake_minimum_required(VERSION 3.10)
project(LiveLaunch C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(PLUGIN_NAME LiveLaunch)

# 1. Compilar el código fuente a un ELF
add_executable(${PLUGIN_NAME} source/main.c)

# 2. Enlazar las librerías que usa el plugin
target_link_libraries(${PLUGIN_NAME}
    taihen_stub
    SceCtrl_stub
    SceAppMgr_stub
    SceKernelThreadMgr_stub
    SceKernelModulemgr_stub
)

# 3. Convertir el ELF a un plugin .suprx
vita_create_self(${PLUGIN_NAME}.suprx ${PLUGIN_NAME})
