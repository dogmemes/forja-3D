// Forja 3D: ver ForjaIdioma.h
// SPDX-License-Identifier: MIT

#include "ForjaIdioma.h"

#include "AppSettings.h"
#include "resources/forja/ForjaIdioma_es.h"

#include "imgui.h"

#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>

using namespace jasperengine::editor;

namespace {

    bool enabled = true;

    const std::unordered_map<std::string_view, const char*>& table() {
        static const std::unordered_map<std::string_view, const char*> map = [] {
            std::unordered_map<std::string_view, const char*> m;
            for (const auto& pair : kForjaSpanish) m.emplace(pair[0], pair[1]);
            return m;
        }();
        return map;
    }

    // textos compuestos ("Guardar##id", "<icono> Guardar"): se arman una vez y se guardan aquí
    std::unordered_map<std::string, std::string>& composed() {
        static std::unordered_map<std::string, std::string> cache;
        return cache;
    }

    std::filesystem::path prefsFile() {
        return AppSettings::getConfigDirectory() / "forja.ini";
    }

    const char* hook(const char* label) { return ForjaIdioma::translate(label); }

}

const char* ForjaIdioma::translate(const char* label) {
    if (!enabled || !label || !label[0]) return label;
    // el texto visible termina en "##" (lo demás es el ID)
    const char* end = std::strstr(label, "##");
    const size_t length = end ? static_cast<size_t>(end - label) : std::strlen(label);
    // un ícono de Font Awesome (U+E000..U+F8FF, 3 bytes) y un espacio delante del texto
    size_t start = 0;
    const unsigned char first = static_cast<unsigned char>(label[0]);
    if ((first == 0xEE || first == 0xEF) && length > 4 && label[3] == ' ') start = 4;
    const auto found = table().find(std::string_view(label + start, length - start));
    if (found == table().end()) return label;
    if (start == 0 && !end) return found->second;
    auto& cache = composed();
    auto it = cache.find(label);
    if (it == cache.end()) {
        std::string text(label, start);
        text += found->second;
        if (end) text += end;
        it = cache.emplace(label, std::move(text)).first;
    }
    return it->second.c_str();
}

namespace {
    std::map<std::string, std::string>& prefs() {
        static std::map<std::string, std::string> values;
        return values;
    }
    void savePrefs() {
        std::error_code ec;
        std::filesystem::create_directories(prefsFile().parent_path(), ec);
        std::ofstream out(prefsFile(), std::ios::trunc);
        for (const auto& [key, value] : prefs()) out << key << "=" << value << "\n";
    }
}

std::string ForjaIdioma::pref(const std::string& key, const std::string& fallback) {
    const auto it = prefs().find(key);
    return it == prefs().end() ? fallback : it->second;
}

void ForjaIdioma::setPref(const std::string& key, const std::string& value) {
    prefs()[key] = value;
    savePrefs();
}

bool ForjaIdioma::spanish() { return enabled; }

void ForjaIdioma::setSpanish(bool on) {
    enabled = on;
    setPref("idioma", on ? "es" : "en");
}

void ForjaIdioma::init() {
    std::ifstream in(prefsFile());
    std::string line;
    while (std::getline(in, line)) {
        const size_t eq = line.find('=');
        if (eq != std::string::npos) prefs()[line.substr(0, eq)] = line.substr(eq + 1);
    }
    enabled = pref("idioma", "es") != "en";
    ImGui::SetDisplayLabelHook(&hook);
}
