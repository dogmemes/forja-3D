// Forja 3D — leer archivos del proyecto: del disco, o del paquete pegado al .exe cuando es un juego exportado.
#pragma once
#include <map>
#include <string>

namespace files {
// en un juego exportado los archivos vienen dentro del .exe: rutas que empiezan con "@/"
void setPack(const std::map<std::string, std::string>& pack);
bool hasPack();
bool read(const std::string& path, std::string& out);
std::string join(const std::string& dir, const std::string& rel);   // con "/"
std::string dirOf(const std::string& path);
std::string ext(const std::string& path);                             // ".glb" (en minúsculas)
std::string baseName(const std::string& path);                        // "robot.glb"
}
