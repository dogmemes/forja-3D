// Forja 3D — tus modelos 3D: .obj (con .mtl) y .gltf / .glb (con texturas, huesos y animaciones).
// Lector propio. El modelo se ajusta solo al tamaño del recurso (alto en bloques), parado en el suelo.
#pragma once
#include <string>
#include <vector>
#include "imagedec.h"
#include "mathx.h"

// un vértice listo para dibujar (el mismo formato que usa el mundo)
struct MVert { float x, y, z, nx, ny, nz, u, v, r, g, b, a; };

namespace model {

struct Tex { Image img; unsigned gl = 0; };
struct Mat {
    float col[4] = {1, 1, 1, 1};
    int tex = -1;
    bool blend = false;
    // PBR: relieve (normal map), metal y rugosidad, y lo que brilla solo (emisivo)
    int normalTex = -1, mrTex = -1, emTex = -1;
    float metal = 0, rough = 1, emissive[3] = {0, 0, 0};
};
struct Prim {
    std::vector<MVert> verts;          // triángulos sueltos (de a 3)
    std::vector<int> joints;           // 4 por vértice (si tiene huesos)
    std::vector<float> weights;
    std::vector<float> tangents;       // 4 por vértice (para el relieve)
    int mat = -1;
};
struct Node {
    V3 t, s = V3(1, 1, 1);
    float r[4] = {0, 0, 0, 1};
    bool hasMatrix = false;
    M4 matrix;
    int parent = -1, mesh = -1, skin = -1;
    std::vector<int> kids;
};
struct Skin { std::vector<int> joints; std::vector<M4> inv; };
struct Chan { int node = 0, path = 0; bool step = false; std::vector<float> t, v; };   // path: 0 mover, 1 girar, 2 escalar
struct Anim { std::string name; float length = 0; std::vector<Chan> ch; };

struct Model {
    bool ok = false;
    std::string error;
    std::vector<Node> nodes;
    std::vector<std::vector<Prim>> meshes;
    std::vector<Mat> mats;
    std::vector<Tex> texs;
    std::vector<Skin> skins;
    std::vector<Anim> anims;
    V3 lo, hi;                         // caja en reposo
    int tris = 0;
};

// carga (y recuerda) un modelo; la ruta puede ser del disco o "@/..." dentro de un juego exportado
const Model& get(const std::string& path);
void forget(const std::string& path);
int findAnim(const Model& m, const std::string& name);   // -1 si no hay; busca por parte del nombre

// qué animación se ve: `anim` en el momento `time`, mezclada con `anim2` (peso `blend`, de 0 a 1) para pasar suave de una a otra
struct Pose { int anim = -1; float time = 0; int anim2 = -1; float time2 = 0; float blend = 0; };
// la matriz de cada nodo (en el espacio del modelo) para esa pose
void pose(const Model& m, const Pose& ps, std::vector<M4>& world);
// ajusta el modelo: alto = size, centrado, pies en y = 0
M4 fit(const Model& m, float size);
}
