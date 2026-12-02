cmake_minimum_required(VERSION 3.10)
project(livearea_hotkey_launcher C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

include("$ENV{VITASDK}/share/vita.cmake REQUIRED")

set(PLUGIN_NAME livearea_hotkey_launcher)

vita_create_self(${PLUGIN_NAME}.suprx
    source/main.c
)

# Importar SceCtrl y SceAppMgr (taiHEN se importa con la cabecera)
