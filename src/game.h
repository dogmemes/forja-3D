// Forja 3D — el modo Probar: el juego funcionando. Física de bloques, jugador según el tipo de juego
// (plataformas, primera persona, vista desde arriba), enemigos, monedas, bandera, y los Bloques de Forja.
#pragma once
#include <map>
#include <string>
#include "project.h"
#include "ui.h"

namespace game {
void start(const Project& p, const std::string& sceneId);
void setStandalone(bool on);   // juego exportado: Esc pausa y "Salir" cierra el programa
// un cuadro del juego; devuelve false cuando el jugador quiere volver al editor
bool frame(float W, float H, const ui::Input& in);

// la UI del juego (también la usa el editor para mostrarla mientras se arma)
std::string fillText(const std::string& text, const std::map<std::string, double>& vars);
// (ox, oy, W, H) = el rectángulo de la pantalla del juego
void hudItemBox(const HudItem& h, const std::string& text, float ox, float oy, float W, float H, float& x, float& y, float& w, float& hh);
void drawHudItem(const HudItem& h, const std::string& text, float ox, float oy, float W, float H, bool highlight = false);
}
