// Forja 3D — sonidos del juego, hechos con ondas (sin archivos): moneda, salto, golpe, disparo, ganar...
#pragma once
#include <string>
#include <vector>

namespace sound {
const std::vector<std::string>& names();
void play(const std::string& name);
}
