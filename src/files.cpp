// Forja 3D — ver files.h
#include "files.h"
#include <algorithm>
#include <cctype>
#include "plat.h"

namespace {
std::map<std::string, std::string> pk;
}

void files::setPack(const std::map<std::string, std::string>& pack) { pk = pack; }
bool files::hasPack() { return !pk.empty(); }

bool files::read(const std::string& path, std::string& out) {
    if (path.rfind("@/", 0) == 0) {
        auto it = pk.find(path.substr(2));
        if (it == pk.end()) return false;
        out = it->second;
        return true;
    }
    return plat::readFile(path, out);
}

std::string files::join(const std::string& dir, const std::string& rel) {
    if (dir.empty()) return rel;
    // ".." y "." dentro de rutas de modelos
    std::string base = dir;
    std::string r = rel;
    while (r.rfind("./", 0) == 0) r = r.substr(2);
    while (r.rfind("../", 0) == 0) {
        r = r.substr(3);
        const size_t p = base.find_last_of("/\\");
        if (p != std::string::npos && base != "@") base = base.substr(0, p);
    }
    return base + "/" + r;
}

std::string files::dirOf(const std::string& path) {
    const size_t p = path.find_last_of("/\\");
    return p == std::string::npos ? "" : path.substr(0, p);
}

std::string files::ext(const std::string& path) {
    const size_t p = path.find_last_of('.');
    if (p == std::string::npos) return "";
    std::string e = path.substr(p);
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return e;
}

std::string files::baseName(const std::string& path) {
    const size_t p = path.find_last_of("/\\");
    return p == std::string::npos ? path : path.substr(p + 1);
}

// para la música de los juegos exportados (plat_win.cpp)
bool forjaReadPacked(const std::string& path, std::string& out) { return files::read(path, out); }
