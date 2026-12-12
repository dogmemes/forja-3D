// Forja 3D — el editor de Bloques de Forja: a la izquierda las categorías y sus bloques, a la derecha la hoja
// donde se arrastran y se encajan (como en Forja 2D). Cada recurso (héroe, slime, moneda...) tiene sus bloques.
#pragma once
#include <string>
#include "project.h"

namespace scripteditor {
void open(const std::string& assetId);
enum Result { Stay, Close, Play, Save };
Result frame(Project& p, float W, float H, bool& dirty);
void showProps(bool on);
void setCategory(int c);
// una casilla para elegir la textura de un tile (Arriba / Lados / Abajo); true si cambió
bool texSlot(Project& p, const char* label, std::string& rel, float x, float y, float size, bool optional);
}
