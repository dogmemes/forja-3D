// Forja 3D — ver packager.h
#include "packager.h"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <map>
#include <sstream>
#include <vector>
#include "files.h"
#include "json.h"
#include "model.h"
#include "imagedec.h"
#include "plat.h"

namespace {
const char MAGIC[9] = "F3JUEGO1";

std::string urlDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) { o += (char)std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += s[i];
    }
    return o;
}
std::string trimEnd(std::string s) { while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back(); return s; }

// los archivos que necesita un modelo, relativos a su carpeta
std::vector<std::string> deps(const std::string& path) {
    std::vector<std::string> out;
    std::string bytes;
    if (!plat::readFile(path, bytes)) return out;
    const std::string e = files::ext(path);
    if (e == ".obj") {
        std::istringstream in(bytes);
        std::string line;
        while (std::getline(in, line)) {
            if (line.rfind("mtllib ", 0) != 0) continue;
            const std::string mtl = trimEnd(line.substr(7));
            out.push_back(mtl);
            std::string mt;
            if (!plat::readFile(files::join(files::dirOf(path), mtl), mt)) continue;
            std::istringstream m(mt);
            std::string l;
            while (std::getline(m, l)) {
                std::istringstream ls(l);
                std::string k;
                ls >> k;
                if (k.rfind("map_", 0) == 0 || k == "bump" || k == "disp") {
                    std::string rest; std::getline(ls >> std::ws, rest);
                    rest = trimEnd(rest);
                    const size_t sp = rest.find_last_of(' ');
                    out.push_back(rest[0] == '-' && sp != std::string::npos ? rest.substr(sp + 1) : rest);
                }
            }
        }
    } else if (e == ".gltf") {
        bool ok = false;
        Json j = Json::parse(bytes, &ok);
        if (!ok) return out;
        for (const char* key : {"buffers", "images"})
            for (size_t i = 0; i < j[key].size(); i++) {
                const std::string u = j[key][i]["uri"].str();
                if (!u.empty() && u.rfind("data:", 0) != 0) out.push_back(urlDecode(u));
            }
    }
    return out;
}

std::string safeName(const std::string& name) {
    std::string out;
    for (char c : name) if (std::string("<>:\"/\\|?*").find(c) == std::string::npos && (unsigned char)c >= 32) out += c;
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out.empty() ? "Mi juego" : out;
}

void put32(std::string& s, uint32_t v) { s.append((const char*)&v, 4); }
uint32_t get32(const std::string& s, size_t at) { uint32_t v = 0; if (at + 4 <= s.size()) std::memcpy(&v, s.data() + at, 4); return v; }

// dónde empieza el paquete pegado al final (0 si no hay)
size_t packStart(const std::string& exe) {
    if (exe.size() < 16 || exe.compare(exe.size() - 8, 8, MAGIC) != 0) return 0;
    uint64_t off = 0;
    std::memcpy(&off, exe.data() + exe.size() - 16, 8);
    return off < exe.size() - 16 ? (size_t)off : 0;
}
}  // namespace

bool packager::importModel(Project& p, const std::string& src, std::string& rel, std::string& err) {
    const std::string e = files::ext(src);
    if (e != ".obj" && e != ".gltf" && e != ".glb") { err = "Usa un modelo .obj, .gltf o .glb"; return false; }
    // primero se revisa que se pueda leer
    model::forget(src);
    const model::Model& m = model::get(src);
    if (!m.ok) { err = m.error.empty() ? "No se pudo leer el modelo" : m.error; model::forget(src); return false; }
    model::forget(src);
    const std::string destDir = p.dir + "/modelos";
    plat::makeDirs(destDir);
    std::string bytes;
    if (!plat::readFile(src, bytes)) { err = "No se pudo leer el archivo"; return false; }
    const std::string base = files::baseName(src);
    if (!plat::writeFile(destDir + "/" + base, bytes)) { err = "No se pudo copiar al proyecto"; return false; }
    for (const std::string& d : deps(src)) {
        std::string b;
        if (!plat::readFile(files::join(files::dirOf(src), d), b)) continue;
        const std::string to = files::join(destDir, d);
        plat::makeDirs(files::dirOf(to));
        plat::writeFile(to, b);
    }
    rel = "modelos/" + base;
    model::forget(destDir + "/" + base);
    return true;
}

bool packager::importTexture(Project& p, const std::string& src, std::string& rel, std::string& err) {
    std::string bytes;
    if (!plat::readFile(src, bytes)) { err = "No se pudo leer la imagen"; return false; }
    Image img;
    std::string e;
    if (!decodeImage(bytes, img, &e)) { err = e.empty() ? "Usa una imagen PNG o JPG" : e; return false; }
    plat::makeDirs(p.dir + "/texturas");
    const std::string base = files::baseName(src);
    if (!plat::writeFile(p.dir + "/texturas/" + base, bytes)) { err = "No se pudo copiar al proyecto"; return false; }
    rel = "texturas/" + base;
    return true;
}

bool packager::importSound(Project& p, const std::string& src, std::string& rel, std::string& err) {
    const std::string e = files::ext(src);
    if (e != ".wav" && e != ".mp3") { err = "Usa un sonido .wav (o música .mp3)"; return false; }
    std::string bytes;
    if (!plat::readFile(src, bytes)) { err = "No se pudo leer el sonido"; return false; }
    plat::makeDirs(p.dir + "/sonidos");
    rel = "sonidos/" + files::baseName(src);
    if (!plat::writeFile(p.dir + "/" + rel, bytes)) { err = "No se pudo copiar al proyecto"; return false; }
    if (std::find(p.sounds.begin(), p.sounds.end(), rel) == p.sounds.end()) p.sounds.push_back(rel);
    return true;
}

bool packager::exportGame(const Project& p, std::string& outFile, std::string& err) {
    std::string exe;
    if (!plat::readFile(plat::selfPath(), exe)) { err = "No se pudo leer Forja 3D"; return false; }
    if (const size_t st = packStart(exe)) exe.resize(st);
    // los archivos del juego
    std::map<std::string, std::string> entries;
    Project copy = p;
    entries["proyecto.forja3d"] = copy.toJson().dump();
    for (const std::string& snd : p.sounds) { std::string b; if (plat::readFile(p.dir + "/" + snd, b)) entries[snd] = b; }
    for (const Asset& a : p.assets)
        for (const std::string* t : {&a.texture, &a.textureTop, &a.textureBottom}) {
            std::string b;
            if (!t->empty() && plat::readFile(p.dir + "/" + *t, b)) entries[*t] = b;
        }
    for (const Asset& a : p.assets) {
        if (a.model.empty()) continue;
        const std::string full = p.dir + "/" + a.model;
        std::string b;
        if (!plat::readFile(full, b)) continue;
        entries[a.model] = b;
        for (const std::string& d : deps(full)) {
            std::string db;
            if (plat::readFile(files::join(files::dirOf(full), d), db)) entries[files::join(files::dirOf(a.model), d)] = db;
        }
    }
    std::string pack = "F3PK";
    put32(pack, (uint32_t)entries.size());
    for (auto& [name, data] : entries) {
        put32(pack, (uint32_t)name.size()); pack += name;
        put32(pack, (uint32_t)data.size()); pack += data;
    }
    const uint64_t off = exe.size();
    exe += pack;
    exe.append((const char*)&off, 8);
    exe.append(MAGIC, 8);
    const std::string dir = plat::documentsDir() + "/Juegos exportados/" + safeName(p.name);
    plat::makeDirs(dir);
#ifdef _WIN32
    outFile = dir + "/" + safeName(p.name) + ".exe";
#else
    outFile = dir + "/" + safeName(p.name);
#endif
    if (!plat::writeFile(outFile, exe)) { err = "No se pudo escribir el juego (¿está abierto?)"; return false; }
    plat::writeFile(dir + "/LEEME.txt", "Juego hecho con Forja 3D.\r\n\r\nAbre el .exe para jugar. Flechas o WASD: caminar. Espacio: saltar. X: disparar. Esc: pausa.\r\n");
    return true;
}

bool packager::loadEmbedded(Project& out) {
    std::string exe;
    if (!plat::readFile(plat::selfPath(), exe)) return false;
    size_t at = packStart(exe);
    if (!at || exe.compare(at, 4, "F3PK") != 0) return false;
    at += 4;
    const uint32_t n = get32(exe, at); at += 4;
    std::map<std::string, std::string> pack;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t nl = get32(exe, at); at += 4;
        if (at + nl > exe.size()) return false;
        const std::string name = exe.substr(at, nl); at += nl;
        const uint32_t dl = get32(exe, at); at += 4;
        if (at + dl > exe.size()) return false;
        pack[name] = exe.substr(at, dl); at += dl;
    }
    auto it = pack.find("proyecto.forja3d");
    if (it == pack.end()) return false;
    bool ok = false;
    Json j = Json::parse(it->second, &ok);
    if (!ok) return false;
    out = Project::fromJson(j);
    out.dir = "@";
    files::setPack(pack);
    return true;
}
