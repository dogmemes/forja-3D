// Forja 3D: scripts estilo Unity escritos en C#, Python, Java o C++ (.cs, .py, .java, .fcpp).
// Al guardarlos (en el editor de código o en otro programa) se convierten con ForjaLang a un .lua
// al lado, que es el script que usa el motor. El módulo Forja.lua (los nombres de Unity) y
// ForjaLang.lua se copian a la carpeta Lua del proyecto.
// SPDX-License-Identifier: MIT

#pragma once

#include <filesystem>
#include <string>

namespace jasperengine::editor {

    class Project;

    class ForjaScripts {
    public:
        // .cs, .py, .java, .fcpp o .bloques
        static bool isSource(const std::filesystem::path& path);
        // "cs", "py", "java", "cpp", "bloques" ("" si no es un script de Forja)
        static std::string languageOf(const std::filesystem::path& path);
        // convierte `source` y escribe `<nombre>.lua` al lado; false con `error` ("archivo:línea: mensaje")
        static bool convert(Project& project, const std::filesystem::path& source, std::filesystem::path& output, std::string& error);
        // escribe Forja.lua, ForjaLang.lua y Editor/ForjaMenu.lua en la carpeta Lua (si faltan o cambiaron)
        static void ensureRuntime(Project& project);
        // el código Lua de una fuente (sin escribir nada): para las pruebas
        // lang "bloques-cs": los bloques como C# (para "Ver C#" del editor de bloques)
        static bool compileText(const std::string& code, const std::string& lang, const std::string& className, std::string& lua, int& line, std::string& message);
    };

}
