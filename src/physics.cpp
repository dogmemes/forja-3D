// Forja 3D — ver physics.h
#include "physics.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

using namespace phys;

namespace {
const float STEP = 1.f / 120.f;
const int ITER = 8;
long long cellKey(int x, int y, int z) { return ((long long)(x & 0x1FFFFF) << 42) | ((long long)(y & 0x1FFFFF) << 21) | (long long)(z & 0x1FFFFF); }
}

int World::addBox(V3 c, float h, float rotY, V3 vel) {
    Body b;
    b.type = Type::Box; b.first = (int)P.size(); b.count = 9; b.half = h; b.bounce = 0.05f; b.friction = 0.6f;
    const int id = (int)B.size();
    const float cs = std::cos(rotY), sn = std::sin(rotY);
    const float rc = h * 0.5f;
    auto add = [&](V3 l, float r) {
        const V3 w(l.x * cs + l.z * sn, l.y, -l.x * sn + l.z * cs);
        Particle q; q.p = c + w; q.prev = q.p - vel * STEP; q.r = r; q.body = id;
        P.push_back(q);
    };
    // 8 bolas que llenan la caja (cada cara se apoya en 4: así se apilan bien) y el centro (8)
    for (int i = 0; i < 8; i++) { const float e = h - rc; add(V3((i & 1) ? e : -e, (i & 2) ? e : -e, (i & 4) ? e : -e), rc); }
    add(V3(0, 0, 0), 0.01f);
    for (int i = 0; i < 9; i++)
        for (int j = i + 1; j < 9; j++) {
            const float d = len(P[b.first + i].p - P[b.first + j].p);
            L.push_back({b.first + i, b.first + j, d, d, d});
        }
    B.push_back(b);
    return id;
}

int World::addBall(V3 c, float r, V3 vel) {
    Body b;
    b.type = Type::Ball; b.first = (int)P.size(); b.count = 1; b.half = r; b.bounce = 0.55f; b.friction = 0.02f;
    const int id = (int)B.size();
    Particle q; q.p = c; q.prev = c - vel * STEP; q.r = r; q.body = id;
    P.push_back(q);
    B.push_back(b);
    return id;
}

int World::addRagdoll(const std::vector<V3>& pts, float radius, const std::vector<std::pair<int, int>>& rigid,
                      const std::vector<std::pair<int, int>>& soft, V3 vel) {
    Body b;
    b.type = Type::Ragdoll; b.first = (int)P.size(); b.count = (int)pts.size(); b.half = radius; b.bounce = 0.f; b.friction = 0.7f;
    const int id = (int)B.size();
    for (const V3& p : pts) { Particle q; q.p = p; q.prev = p - vel * STEP; q.r = radius; q.body = id; P.push_back(q); }
    for (auto [i, j] : rigid) { const float d = len(pts[i] - pts[j]); L.push_back({b.first + i, b.first + j, d, d, d}); }
    for (auto [i, j] : soft) { const float d = len(pts[i] - pts[j]); L.push_back({b.first + i, b.first + j, d, d * 0.55f, d * 1.02f}); }
    B.push_back(b);
    return id;
}

void World::remove(int body) {
    if (body < 0 || body >= (int)B.size()) return;
    B[body].alive = false;
    for (int i = 0; i < B[body].count; i++) P[B[body].first + i].inv = 0, P[B[body].first + i].body = -1;
}

void World::impulse(int body, V3 dv) {
    if (body < 0 || body >= (int)B.size() || !B[body].alive) return;
    for (int i = 0; i < B[body].count; i++) P[B[body].first + i].prev -= dv * STEP;
}

V3 World::center(int body) const {
    const Body& b = B[body];
    if (b.type == Type::Box) return P[b.first + 8].p;
    V3 c;
    for (int i = 0; i < b.count; i++) c += P[b.first + i].p;
    return c * (1.f / std::max(1, b.count));
}

V3 World::velocity(int body) const {
    const Body& b = B[body];
    V3 v;
    for (int i = 0; i < b.count; i++) v += P[b.first + i].p - P[b.first + i].prev;
    return v * (1.f / (std::max(1, b.count) * STEP));
}

M4 World::xform(int body) const {
    const Body& b = B[body];
    M4 m;
    if (b.type == Type::Box) {
        // los ejes de la caja salen de sus esquinas
        const Particle* q = &P[b.first];
        V3 ex = (q[1].p - q[0].p) + (q[3].p - q[2].p) + (q[5].p - q[4].p) + (q[7].p - q[6].p);
        V3 ey = (q[2].p - q[0].p) + (q[3].p - q[1].p) + (q[6].p - q[4].p) + (q[7].p - q[5].p);
        ex = norm(ex);
        ey = norm(ey - ex * dot(ey, ex));
        const V3 ez = cross(ex, ey);
        const V3 c = q[8].p;
        m.at(0, 0) = ex.x; m.at(1, 0) = ex.y; m.at(2, 0) = ex.z;
        m.at(0, 1) = ey.x; m.at(1, 1) = ey.y; m.at(2, 1) = ey.z;
        m.at(0, 2) = ez.x; m.at(1, 2) = ez.y; m.at(2, 2) = ez.z;
        m.at(0, 3) = c.x; m.at(1, 3) = c.y; m.at(2, 3) = c.z;
        return m;
    }
    m = b.roll;
    const V3 c = center(body);
    m.at(0, 3) = c.x; m.at(1, 3) = c.y; m.at(2, 3) = c.z;
    return m;
}

void World::collideWorld(Particle& q) {
    if (!solid) return;
    q.contact = false;
    if (extra) extra(q);
    const int x0 = (int)std::floor(q.p.x - q.r), x1 = (int)std::floor(q.p.x + q.r);
    const int y0 = (int)std::floor(q.p.y - q.r), y1 = (int)std::floor(q.p.y + q.r);
    const int z0 = (int)std::floor(q.p.z - q.r), z1 = (int)std::floor(q.p.z + q.r);
    for (int x = x0; x <= x1; x++)
        for (int y = y0; y <= y1; y++)
            for (int z = z0; z <= z1; z++) {
                if (!solid(x, y, z)) continue;
                const V3 c(std::clamp(q.p.x, (float)x, (float)x + 1), std::clamp(q.p.y, (float)y, (float)y + 1), std::clamp(q.p.z, (float)z, (float)z + 1));
                V3 d = q.p - c;
                // caras internas: si al lado hay otro bloque, por ahí no se empuja (así no salta en las uniones del suelo)
                if (d.x > 0 && solid(x + 1, y, z)) d.x = 0;
                if (d.x < 0 && solid(x - 1, y, z)) d.x = 0;
                if (d.y > 0 && solid(x, y + 1, z)) d.y = 0;
                if (d.y < 0 && solid(x, y - 1, z)) d.y = 0;
                if (d.z > 0 && solid(x, y, z + 1)) d.z = 0;
                if (d.z < 0 && solid(x, y, z - 1)) d.z = 0;
                float l = len(d);
                const bool inside = q.p.x > x && q.p.x < x + 1 && q.p.y > y && q.p.y < y + 1 && q.p.z > z && q.p.z < z + 1;
                if (l < 1e-5f && !inside) continue;
                if (l >= q.r) continue;
                if (l > 1e-5f) { const V3 nn = d * (1.f / l); q.p = q.p + nn * (q.r - l); q.contact = true; q.n = nn; continue; }
                V3 n;
                if (l > 1e-5f) n = d * (1.f / l);
                else {
                    // el centro quedó dentro del bloque: sale por arriba si se puede
                    n = solid(x, y + 1, z) ? V3(0, 0, 0) : V3(0, 1, 0);
                    if (n.y == 0) {
                        const float dx0 = q.p.x - x, dx1 = x + 1 - q.p.x, dz0 = q.p.z - z, dz1 = z + 1 - q.p.z;
                        const float mn = std::min({dx0, dx1, dz0, dz1});
                        n = mn == dx0 ? V3(-1, 0, 0) : mn == dx1 ? V3(1, 0, 0) : mn == dz0 ? V3(0, 0, -1) : V3(0, 0, 1);
                    }
                    l = 0;
                    q.p = q.p + n * (q.r + (n.y > 0 ? (float)y + 1 - q.p.y : 0.5f));
                    q.contact = true; q.n = n;
                    continue;
                }
                q.p = c + n * q.r;
                q.contact = true; q.n = n;
            }
}

void World::substep(float dt) {
    // 1. moverse (Verlet): la velocidad es lo que se movió el paso anterior
    for (Particle& q : P) {
        if (q.inv <= 0 || q.body < 0) continue;
        const V3 v = (q.p - q.prev) * 0.998f;
        q.prev = q.p;
        q.p = q.p + v + V3(0, -gravity * dt * dt, 0);
    }
    // vecinos cercanos (para choques entre cuerpos)
    std::unordered_map<long long, std::vector<int>> grid;
    grid.reserve(P.size() * 2);
    for (int i = 0; i < (int)P.size(); i++)
        if (P[i].body >= 0) grid[cellKey((int)std::floor(P[i].p.x), (int)std::floor(P[i].p.y), (int)std::floor(P[i].p.z))].push_back(i);
    // 2. que las varillas mantengan la forma y nada atraviese nada
    for (int it = 0; it < ITER; it++) {
        for (const Link& k : L) {
            Particle& a = P[k.a];
            Particle& b = P[k.b];
            if (a.body < 0 || b.body < 0) continue;
            const V3 d = b.p - a.p;
            const float l = len(d);
            if (l < 1e-6f) continue;
            float target = l;
            if (l < k.minD) target = k.minD;
            else if (l > k.maxD) target = k.maxD;
            else continue;
            const float w = a.inv + b.inv;
            if (w <= 0) continue;
            const V3 corr = d * ((l - target) / (l * w));
            a.p += corr * a.inv;
            b.p -= corr * b.inv;
        }
        // entre cuerpos distintos
        for (int i = 0; i < (int)P.size(); i++) {
            Particle& a = P[i];
            if (a.body < 0) continue;
            const int cx = (int)std::floor(a.p.x), cy = (int)std::floor(a.p.y), cz = (int)std::floor(a.p.z);
            for (int dx = -1; dx <= 1; dx++)
                for (int dy = -1; dy <= 1; dy++)
                    for (int dz = -1; dz <= 1; dz++) {
                        auto g = grid.find(cellKey(cx + dx, cy + dy, cz + dz));
                        if (g == grid.end()) continue;
                        for (int j : g->second) {
                            if (j <= i) continue;
                            Particle& b = P[j];
                            if (b.body == a.body || b.body < 0) continue;
                            const V3 d = b.p - a.p;
                            const float l = len(d), rr = a.r + b.r;
                            if (l >= rr || l < 1e-6f) continue;
                            const float w = a.inv + b.inv;
                            if (w <= 0) continue;
                            const V3 corr = d * ((l - rr) / (l * w));
                            a.p += corr * a.inv;
                            b.p -= corr * b.inv;
                            // roce entre cuerpos: que una caja encima no resbale
                            const V3 n = d * (1.f / l);
                            const V3 rel = (a.p - a.prev) - (b.p - b.prev);
                            const V3 tang = rel - n * dot(rel, n);
                            const V3 fr = tang * (0.25f / w);
                            a.p -= fr * a.inv;
                            b.p += fr * b.inv;
                        }
                    }
        }
        for (Particle& q : P) if (q.body >= 0 && q.inv > 0) collideWorld(q);
    }
    // 3. rebote y roce donde tocó el suelo
    for (Particle& q : P) {
        if (q.body < 0 || !q.contact) continue;
        const Body& b = B[q.body];
        V3 v = q.p - q.prev;
        const float vn = dot(v, q.n);
        V3 vt = v - q.n * vn;
        // al chocar rebota un poco; al salir de dentro de algo no gana velocidad (si no, saltaría solo)
        if (vn < 0) v = vt * (1 - b.friction) - q.n * (vn * b.bounce);
        else v = vt * (1 - b.friction) + q.n * std::min(vn, 0.004f);
        q.prev = q.p - v;
    }
    // pelotas: girar al rodar
    for (Body& b : B) {
        if (!b.alive || b.type != Type::Ball) continue;
        const Particle& q = P[b.first];
        const V3 v = (q.p - q.prev);
        const V3 axis = cross(V3(0, 1, 0), v);
        const float l = len(axis);
        if (l < 1e-6f) continue;
        const float ang = l / std::max(0.05f, b.half);
        const V3 k = axis * (1.f / l);
        const float c = std::cos(ang), s = std::sin(ang), t = 1 - c;
        M4 r;
        r.at(0, 0) = t * k.x * k.x + c; r.at(0, 1) = t * k.x * k.y - s * k.z; r.at(0, 2) = t * k.x * k.z + s * k.y;
        r.at(1, 0) = t * k.x * k.y + s * k.z; r.at(1, 1) = t * k.y * k.y + c; r.at(1, 2) = t * k.y * k.z - s * k.x;
        r.at(2, 0) = t * k.x * k.z - s * k.y; r.at(2, 1) = t * k.y * k.z + s * k.x; r.at(2, 2) = t * k.z * k.z + c;
        b.roll = r * b.roll;
        b.roll.at(0, 3) = b.roll.at(1, 3) = b.roll.at(2, 3) = 0;
    }
    // lo que se cayó del mundo
    for (Body& b : B)
        if (b.alive && center((int)(&b - &B[0])).y < -40) remove((int)(&b - &B[0]));
}

void World::step(float dt) {
    acc += std::min(dt, 0.1f);
    int n = 0;
    while (acc >= STEP && n < 6) { substep(STEP); acc -= STEP; n++; }
    if (n == 6) acc = 0;
}

float World::pushOut(V3 lo, V3 hi, V3& push) {
    float up = 0;
    push = V3(0, 0, 0);
    for (Particle& q : P) {
        if (q.body < 0 || q.inv <= 0) continue;
        const V3 c(std::clamp(q.p.x, lo.x, hi.x), std::clamp(q.p.y, lo.y, hi.y), std::clamp(q.p.z, lo.z, hi.z));
        const V3 d = q.p - c;
        const float l = len(d);
        if (l >= q.r) continue;
        // ¿el personaje está encima? entonces se para sobre el punto
        if (q.p.y + q.r * 0.5f < lo.y + 0.25f && l > 1e-5f && d.y < -0.3f * l) {
            up = std::max(up, q.p.y + std::sqrt(std::max(0.f, q.r * q.r - (d.x * d.x + d.z * d.z))) - lo.y);
            continue;
        }
        V3 n = l > 1e-5f ? d * (1.f / l) : V3(q.p.x < (lo.x + hi.x) * 0.5f ? -1.f : 1.f, 0, 0);
        n.y = std::max(n.y, -0.2f);
        const float pen = q.r - l;
        // el punto se aparta (la caja se empuja) y el personaje se frena un poco
        q.p += n * (pen * 0.85f);
        push = push - n * (pen * 0.15f);
    }
    return up;
}
