// Forja 3D: ver ForjaScripts.h
// SPDX-License-Identifier: MIT

#include <fstream>
#include "ForjaScripts.h"

#include "DocumentFile.h"
#include "Out.h"
#include "Project.h"
#include "util/FileUtils.h"
#include "util/ProjectChecks.h"

#include "resources/forja/ForjaKit_lua.h"

#include "lua.hpp"

#include <algorithm>
#include <cctype>

using namespace jasperengine;
using namespace jasperengine::editor;
namespace fs = std::filesystem;

namespace {

    const char* kGeneratedHeader = "-- Generado por Forja 3D";

    std::string lowerExt(const fs::path& path) {
        std::string ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return ext;
    }

    std::string kitText(const unsigned char* data, unsigned int len) {
        return std::string(reinterpret_cast<const char*>(data), len);
    }

    // escribe solo si el contenido cambió (no despierta al observador de archivos sin motivo)
    bool writeIfDifferent(const fs::path& path, const std::string& text) {
        std::string current;
        if (ProjectChecks::readFile(path, current) && current == text) return true;
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        const io::WriteResult written = DocumentFiles::write(path, text);
        if (!written.ok()) {
            Out::error(DocumentFiles::saveFailureMessage(path, written));
            return false;
        }
        return true;
    }

}

bool ForjaScripts::isSource(const fs::path& path) {
    return !languageOf(path).empty();
}

std::string ForjaScripts::languageOf(const fs::path& path) {
    const std::string ext = lowerExt(path);
    if (ext == ".cs") return "cs";
    if (ext == ".py") return "py";
    if (ext == ".java") return "java";
    if (ext == ".fcpp") return "cpp";
    if (ext == ".bloques") return "bloques";
    return "";
}

bool ForjaScripts::compileText(const std::string& code, const std::string& lang, const std::string& className, std::string& lua, int& line, std::string& message) {
    lua_State* L = luaL_newstate();
    if (!L) {
        message = "no se pudo crear el estado de Lua";
        return false;
    }
    luaL_openlibs(L);
    bool ok = false;
    const std::string compiler = kitText(forja_lang_lua, forja_lang_lua_len);
    if (luaL_loadbuffer(L, compiler.data(), compiler.size(), "=ForjaLang.lua") != LUA_OK || lua_pcall(L, 0, 1, 0) != LUA_OK) {
        message = std::string("ForjaLang: ") + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
        line = 0;
    } else {
        lua_getfield(L, -1, "compile");
        lua_pushlstring(L, code.data(), code.size());
        lua_pushstring(L, lang.c_str());
        lua_pushstring(L, className.c_str());
        if (lua_pcall(L, 3, 2, 0) != LUA_OK) {
            message = std::string("ForjaLang: ") + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
            line = 0;
        } else if (lua_isstring(L, -2)) {
            size_t n = 0;
            const char* s = lua_tolstring(L, -2, &n);
            lua = std::string(s, n);
            ok = true;
        } else if (lua_istable(L, -1)) {
            lua_getfield(L, -1, "line");
            line = static_cast<int>(lua_tointeger(L, -1));
            lua_pop(L, 1);
            lua_getfield(L, -1, "message");
            message = lua_tostring(L, -1) ? lua_tostring(L, -1) : "error";
            lua_pop(L, 1);
        }
    }
    lua_close(L);
    return ok;
}

bool ForjaScripts::convert(Project& project, const fs::path& source, fs::path& output, std::string& error) {
    const std::string lang = languageOf(source);
    if (lang.empty()) return false;
    std::string code;
    if (!ProjectChecks::readFile(source, code)) {
        error = FileUtils::pathToUtf8(source.filename()) + ": no se pudo leer";
        return false;
    }
    output = source;
    output.replace_extension(".lua");
    // un .lua escrito a mano con el mismo nombre no se pisa
    std::string existing;
    if (ProjectChecks::readFile(output, existing) && !existing.empty() && existing.rfind(kGeneratedHeader, 0) != 0) {
        error = FileUtils::pathToUtf8(output.filename()) + " ya existe y no lo hizo Forja: cambia el nombre de " + FileUtils::pathToUtf8(source.filename());
        return false;
    }
    std::string lua, message;
    int line = 0;
    if (!compileText(code, lang, source.stem().string(), lua, line, message)) {
        error = FileUtils::pathToUtf8(source.filename()) + ":" + std::to_string(line) + ": " + message;
        return false;
    }
    ensureRuntime(project);
    return writeIfDifferent(output, lua);
}

// Forja.lua ahora viene dentro del motor (require("Forja")) y el menú es parte del editor: los
// archivos que las versiones anteriores copiaban al proyecto se quitan, solo si son esas copias
void ForjaScripts::ensureRuntime(Project& project) {
    const fs::path luaRoot = project.getLuaPath();
    if (luaRoot.empty()) return;
    const std::pair<fs::path, const char*> old[] = {
        {luaRoot / "Forja.lua", "-- Forja 3D - Forja.lua:"},
        {luaRoot / "ForjaLang.lua", "-- Forja 3D - ForjaLang:"},
        {luaRoot / "Editor" / "ForjaMenu.lua", "-- Forja 3D: menú de los scripts"},
    };
    std::error_code ec;
    for (const auto& [path, header] : old) {
        std::ifstream in(path, std::ios::binary);
        if (!in) continue;
        std::string first;
        std::getline(in, first);
        in.close();
        if (first.rfind(header, 0) != 0) continue;
        fs::remove(path, ec);
        fs::path meta = path;
        meta += ".meta";
        if (fs::exists(meta, ec)) fs::remove(meta, ec);
    }
    // la carpeta Editor que se creó solo para el menú, si quedó vacía
    const fs::path editorDir = luaRoot / "Editor";
    if (fs::is_directory(editorDir, ec) && fs::is_empty(editorDir, ec)) fs::remove(editorDir, ec);
}
