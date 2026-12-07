// Forja 3D — el editor (pantallas)
#pragma once
#include <string>

namespace editor {
void init();
float uiScale();                        // tamaño de la interfaz (Apariencia)
void frame(int w, int h);
bool wantsQuit();                       // guarda lo pendiente
void debugOpen(const std::string& what); // para capturas automáticas
}
