// Forja 3D: crear scripts de Forja (C#, bloques, Python, Java, C++) desde el menú Crear de la
// ventana Proyecto y desde el menú Forja, y "Convertir todos los scripts".
// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>
#include <string>

namespace jasperengine::editor {

    class Project;

    class ForjaCreate {
    public:
        enum class Kind { CSharp, Blocks3D, Blocks2D, Python, Java, Cpp };

        // los ítems de Forja dentro de un menú Crear (`refusal`: por qué no se puede aquí, "" si se puede)
        static void menuItems(Project* project, const std::filesystem::path& directory, const std::string& refusal);
        // pide el nombre y crea el archivo
        static void start(Project* project, Kind kind, const std::filesystem::path& directory);
        // la ventanita del nombre (App la dibuja cada cuadro)
        static void draw(Project* project);
        // C#, Python, Java y C++ de Forja y los scripts de Lua/C++ nativo/HTML: escondidos salvo que se activen
        // (Forja > Mostrar otros lenguajes); lo normal es programar con bloques
        static bool otherLanguages();
        static void setOtherLanguages(bool on);
        // vuelve a convertir todos los scripts de Forja del proyecto; devuelve cuántos
        static int convertAll(Project& project);
    };

}
