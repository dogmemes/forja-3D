// Forja 3D — el mundo en 3D: dibuja los bloques, los objetos (como en Forja 2D, con sus dibujos), la grilla
// y el cielo; la cámara que orbita; y el rayo del mouse para poner y borrar bloques.
#pragma once
#include <string>
#include <vector>
#include "mathx.h"
#include "project.h"

struct Camera {
    V3 target = V3(8, 1, 0);
    float yaw = -0.6f, pitch = 0.55f, dist = 18.f, fov = 0.9f;
    V3 eye() const;
    M4 view() const;
    M4 proj(float aspect) const;
};

struct RayHit {
    bool hit = false;
    Cell cell;            // el bloque tocado (o la celda del suelo)
    Cell place;           // dónde iría un bloque nuevo
    bool ground = false;  // tocó el suelo invisible (y = 0) y no un bloque
    int objectIndex = -1; // objeto tocado
    float t = 0;
};

namespace world {
struct Particle { V3 p; float size, r, g, b, a; };
void setBoxPreview(bool on, Cell a = Cell(), Cell b = Cell(), bool erase = false);   // la caja de Rellenar
void setParticles(const std::vector<Particle>* list);   // las del juego (nullptr = ninguna)
bool init();
void markDirty(const Scene* s = nullptr);                       // los bloques cambiaron: rehacer la malla (nullptr = todas)
// dibuja la escena en el rectángulo (x, y, w, h) de la ventana (coordenadas de arriba hacia abajo)
void draw(const Project& p, const Scene& s, const Camera& cam, int x, int y, int w, int h, int winH,
          const RayHit* hover, const std::string& placingAsset, bool showGrid, int selectedObject);
// rayo desde un punto de la pantalla dentro del rectángulo de la vista
// dónde cruza el rayo del mouse el plano horizontal y = planeY (para pintar arrastrando en un mismo piso)
bool rayPlane(const Camera& cam, float mx, float my, int x, int y, int w, int h, float planeY, float& outX, float& outZ);
unsigned tileTexture(const std::string& fullPath);   // la textura de un tile tuyo (0 si no se pudo)
void forgetTexture(const std::string& fullPath);   // para que se vuelva a leer
// la miniatura de un recurso: su modelo 3D girando, o su dibujo
void drawAssetThumb(const Project& p, const Asset& a, float x, float y, float size, unsigned bg);
RayHit pick(const Project& p, const Scene& s, const Camera& cam, float mx, float my, int x, int y, int w, int h, bool objects);
}
