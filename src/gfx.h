// Forja 3D — dibujo 2D de la interfaz: rectángulos redondeados con borde, texto, íconos e imágenes.
#pragma once
#include <string>
#include <vector>
#include "glapi.h"

struct Col {
    float r = 1, g = 1, b = 1, a = 1;
    Col() = default;
    Col(float R, float G, float B, float A = 1) : r(R), g(G), b(B), a(A) {}
    Col alpha(float k) const { return Col(r, g, b, a * k); }
    Col mix(const Col& o, float t) const { return Col(r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t, a + (o.a - a) * t); }
};
inline Col hex(unsigned v, float a = 1) { return Col(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f, a); }

namespace gfx {

// tamaños de letra disponibles: 14, 16, 19, 24, 32
enum FontSize { S14 = 0, S16, S19, S24, S32 };

bool init();
void begin(int w, int h, float scale = 1.f);   // scale: tamaño de la interfaz (1 = 100 %)
void flush();
void end();

void rect(float x, float y, float w, float h, Col fill, float radius = 0, float border = 0, Col borderCol = Col(0, 0, 0, 1));
void shadowRect(float x, float y, float w, float h, float radius, float offsetY = 4);   // la sombra suave de las tarjetas de Forja
float text(float x, float y, const std::string& s, Col c, FontSize size = S16, bool bold = false);   // y = arriba del texto
float textWidth(const std::string& s, FontSize size = S16, bool bold = false);
float lineHeight(FontSize size);
void textCentered(float cx, float cy, const std::string& s, Col c, FontSize size = S16, bool bold = false);
std::string ellipsize(const std::string& s, float maxW, FontSize size = S16, bool bold = false);

// íconos de Forja (los mismos de Forja 2D): i_* y u_* traen color; m_* son siluetas que se pintan con `tint`
bool hasIcon(const std::string& name);
void icon(const std::string& name, float x, float y, float size, Col tint = Col());

// dibujos de fábrica (16x16) y texturas propias
int artIndex(const std::string& name);              // -1 si no existe
int artCount();
std::string artName(int index);
void art(int index, float x, float y, float w, float h, Col tint = Col());
GLuint artAtlasTexture();                           // para el 3D: todas las texturas en una tira
void artAtlasUV(int index, float& u0, float& v0, float& u1, float& v1);
void logo(float x, float y, float size);
void iconFlipped(const std::string& name, float x, float y, float size, Col tint = Col());   // espejado (rehacer)
void image(GLuint tex, float x, float y, float w, float h, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, Col tint = Col());

// recorte
void pushClip(float x, float y, float w, float h);
void popClip();

int viewW();
int viewH();
int pixelW();
int pixelH();
float scale();
}
