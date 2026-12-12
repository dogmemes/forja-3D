#!/bin/sh
# Forja 3D para Linux (para probar). En Windows se compila con CMake (ver CMakeLists.txt).
set -e
cd "$(dirname "$0")"
[ -f src/gen/assets.h ] || python3 tools/gen_assets.py
g++ -std=c++17 -O2 -Wall -Wno-unused-function -o forja3d src/main.cpp src/plat_x11.cpp src/glapi.cpp src/gfx.cpp src/ui.cpp src/world.cpp src/editor.cpp src/project.cpp src/json.cpp src/blocks.cpp src/game.cpp src/scripteditor.cpp src/imagedec.cpp src/model.cpp src/files.cpp src/sound.cpp src/packager.cpp src/physics.cpp -lX11 -lGL
echo listo: ./forja3d
