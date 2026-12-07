// Forja 3D — el editor (pantallas)
#pragma once
#include <string>

namespace editor {
void init();
void frame(int w, int h);
bool wantsQuit();                       // guarda lo pendiente
void debugOpen(const std::string& what); // para capturas automáticas
}
