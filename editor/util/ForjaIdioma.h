// Forja 3D: el editor en español. Traduce lo que se ve en menús, botones, casillas, títulos de
// ventanas y pestañas (ImGui::SetDisplayLabelHook); los IDs de ImGui y los diseños guardados no
// cambian, así que se puede prender y apagar en cualquier momento (menú Forja > Editor en español).
// Los nombres de componentes y de la API (Transform, Rigidbody...) quedan en inglés, como en el código.
// SPDX-License-Identifier: MIT

#pragma once

#include <string>

namespace jasperengine::editor {

    class ForjaIdioma {
    public:
        // lee la preferencia guardada (por defecto: español) e instala el traductor
        static void init();
        static bool spanish();
        static void setSpanish(bool on);
        // el texto en español de un texto del editor (o el mismo si no hay traducción)
        static const char* translate(const char* label);
        // ajustes de Forja guardados en forja.ini ("clave=valor")
        static std::string pref(const std::string& key, const std::string& fallback = std::string());
        static void setPref(const std::string& key, const std::string& value);
    };

}
