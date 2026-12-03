cmake_minimum_required(VERSION 3.13)
project(LiveLaunch C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)

set(PLUGIN_NAME LiveLaunch)

# 1. Build the source into an ELF
add_executable(${PLUGIN_NAME} source/main.c)

# 2. Plugin: no crt0, the entry point is module_start
target_link_options(${PLUGIN_NAME} PRIVATE -nostdlib)
target_compile_options(${PLUGIN_NAME} PRIVATE -ffreestanding -fno-tree-loop-distribute-patterns)

target_link_libraries(${PLUGIN_NAME}
    SceCtrl_stub
    SceAppMgr_stub
    SceIofilemgr_stub
    SceLibKernel_stub
    SceKernelThreadMgr_stub
)

# 3. Convert the ELF into a .suprx plugin
vita_create_self(${PLUGIN_NAME}.suprx ${PLUGIN_NAME} CONFIG ${CMAKE_SOURCE_DIR}/exports.yml)
