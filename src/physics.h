// Forja 3D — física de verdad (propia): cajas que ruedan y se apilan, pelotas que botan, y ragdolls.
// Todo está hecho de puntos unidos por varillas (como los muñecos de trapo de los juegos clásicos):
// los puntos caen, chocan con los bloques y entre ellos, y las varillas mantienen la forma.
#pragma once
#include <functional>
#include <vector>
#include "mathx.h"

namespace phys {

struct Particle { V3 p, prev; float r = 0.1f; float inv = 1; int body = -1; bool contact = false; V3 n; };
struct Link { int a, b; float rest, minD, maxD; };
enum class Type { Box, Ball, Ragdoll };
struct Body {
    Type type = Type::Box;
    int first = 0, count = 0;
    float half = 0.5f;               // caja: mitad del lado; pelota: radio
    float bounce = 0.1f, friction = 0.5f;
    bool alive = true;
    M4 roll;                         // pelota: cómo va girando
};

class World {
public:
    std::function<bool(int, int, int)> solid;   // ¿hay un bloque sólido en esta celda?
    std::function<void(Particle&)> extra;      // choques con otras cosas (la forma de los modelos)
    std::vector<Particle> P;
    std::vector<Link> L;
    std::vector<Body> B;
    float gravity = 26.f;

    void clear() { P.clear(); L.clear(); B.clear(); acc = 0; }
    int addBox(V3 center, float half, float rotY, V3 vel);
    int addBall(V3 center, float radius, V3 vel);
    // un ragdoll: un punto por hueso; `rigid` = pares que no cambian de largo; `soft` = pares que no pueden acercarse demasiado
    int addRagdoll(const std::vector<V3>& pts, float radius, const std::vector<std::pair<int, int>>& rigid,
                   const std::vector<std::pair<int, int>>& soft, V3 vel);
    void remove(int body);
    void step(float dt);
    void impulse(int body, V3 dv);
    V3 center(int body) const;
    V3 velocity(int body) const;     // por segundo
    M4 xform(int body) const;        // caja: posición y giro; pelota: posición y giro de rodar
    // empuja los puntos que están dentro de la caja [lo, hi] (un personaje); devuelve cuánto debe subir el personaje si se paró encima
    float pushOut(V3 lo, V3 hi, V3& push);

private:
    float acc = 0;
    void substep(float dt);
    void collideWorld(Particle& q);
};
}
