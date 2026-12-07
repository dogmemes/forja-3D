// Forja 3D — la interfaz al estilo de Forja 2D: botones con borde negro, tarjetas, pestañas, campos.
// Modo inmediato: cada cuadro se dibuja todo de nuevo y los botones devuelven true al tocarlos.
#pragma once
#include <string>
#include "gfx.h"
#include "plat.h"

namespace theme {
// los colores de Forja 2D
inline Col mint() { return hex(0x7FF7C4); }
inline Col blue() { return hex(0x1AA7FF); }
inline Col sky() { return hex(0x4FE0FA); }
inline Col skyBoard() { return hex(0x66CBEE); }
inline Col teal() { return hex(0x2C6E7E); }
inline Col sheet() { return hex(0x1C1C1E); }
inline Col card() { return hex(0x333336); }
inline Col card2() { return hex(0x3D3D41); }
inline Col txt() { return hex(0xF2F2F2); }
inline Col dim() { return hex(0x9A9AA2); }
inline Col yellow() { return hex(0xFFD43B); }
inline Col red() { return hex(0xFF8A95); }
inline Col black() { return hex(0x000000); }
inline Col hubBg() { return hex(0x141416); }
}

namespace ui {

struct Input {
    float mx = 0, my = 0;              // mouse
    bool down[3] = {}, pressed[3] = {}, released[3] = {};
    float wheel = 0;
    std::string chars;                 // lo escrito este cuadro (UTF-8)
    int keyPressed = 0;                // última tecla especial apretada este cuadro
    bool ctrl = false, shift = false;
    float pressX = 0, pressY = 0;      // dónde se apretó el botón izquierdo
};

void beginFrame(const Input& in);
void endFrame();
const Input& input();

bool hover(float x, float y, float w, float h);
bool clicked(float x, float y, float w, float h);   // se soltó encima después de apretar encima
bool mouseUsed();                                   // algún control usó el mouse este cuadro
void useMouse();
void setBlocked(bool blocked);                       // con un cuadro abierto encima, lo de abajo no se toca

// botón de Forja: color de fondo, borde negro, esquinas redondeadas, se hunde al apretar
bool button(float x, float y, float w, float h, const std::string& label, Col bg = theme::mint(), Col fg = theme::black(),
            const std::string& icon = "", gfx::FontSize size = gfx::S16, bool bold = false);
// botón cuadrado con ícono y texto abajo (Ajustes, Datos, Guardar, Probar...)
bool sideButton(float x, float y, float w, float h, const std::string& icon, const std::string& label, Col bg = theme::mint(), bool on = false);
// botón cuadrado solo con ícono (las herramientas de abajo a la derecha)
bool iconButton(float x, float y, float size, const std::string& icon, Col bg = theme::card(), bool on = false, Col tint = Col());
// pestaña de texto con la rayita azul debajo (Tile, Deco, Actor...)
bool tab(float x, float y, const std::string& label, bool on, float& outW);
// campo de texto de una línea; devuelve true cuando cambió
bool textField(const std::string& id, float x, float y, float w, float h, std::string& value, const std::string& hint = "");
bool anyFieldFocused();
void focusField(const std::string& id);   // pone el cursor en ese campo (al tocar una casilla de un bloque)
bool fieldFocused(const std::string& id);
void blurFields();

// aviso abajo (como el toast de Forja 2D)
void toast(const std::string& msg);
void drawToast();

}
