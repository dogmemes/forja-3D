// Forja 3D — el editor de Bloques de Forja: a la izquierda las categorías y sus bloques, a la derecha la hoja
// donde se arrastran y se encajan (como en Forja 2D). Cada recurso (héroe, slime, moneda...) tiene sus bloques.
#pragma once
#include <string>
#include "project.h"

namespace scripteditor {
void open(const std::string& assetId);
enum Result { Stay, Close, Play };
Result frame(Project& p, float W, float H, bool& dirty);
void showProps(bool on);
}
