// Forja 3D: las ventanas del editor de bloques, una por archivo .bloques abierto.
// El Proyecto abre un .bloques aquí (doble clic); App las dibuja cada cuadro.
// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>

namespace jasperengine::editor {

    class Project;

    class ForjaBlocksWindow {
    public:
        // abre (o enfoca) el archivo
        static void open(Project* project, const std::filesystem::path& path);
        static void draw(Project* project);
        // crea un .bloques nuevo con un ejemplo; false si ya existe o no se pudo escribir
        static bool createFile(const std::filesystem::path& path, bool is2D);
    };

}
