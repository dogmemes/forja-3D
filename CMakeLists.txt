# Forja 3D — motor y editor de juegos 3D, hecho desde cero.
cmake_minimum_required(VERSION 3.16)
project(Forja3D CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SOURCES src/main.cpp src/glapi.cpp src/gfx.cpp src/ui.cpp src/world.cpp src/editor.cpp src/project.cpp src/json.cpp src/blocks.cpp src/game.cpp src/scripteditor.cpp src/imagedec.cpp src/model.cpp src/files.cpp src/sound.cpp src/packager.cpp src/physics.cpp)

if(WIN32)
    add_executable(Forja3D WIN32 ${SOURCES} src/plat_win.cpp src/forja3d.rc)
    target_link_libraries(Forja3D PRIVATE opengl32 user32 gdi32 shell32 comdlg32 ole32 winmm)
    target_compile_definitions(Forja3D PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS)
    if(MSVC)
        target_compile_options(Forja3D PRIVATE /utf-8 /W3 /bigobj)
        set_property(TARGET Forja3D PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")   # un solo .exe, sin DLLs de Visual C++
    endif()
else()
    add_executable(Forja3D ${SOURCES} src/plat_x11.cpp)
    target_link_libraries(Forja3D PRIVATE X11 GL)
endif()
