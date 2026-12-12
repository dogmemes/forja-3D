// Forja 3D — ver game.h
#include "game.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <unordered_map>
#include "blocks.h"
#include "model.h"
#include "physics.h"
#include <functional>
#include "sound.h"
#include "gfx.h"
#include "plat.h"
#include "world.h"

using namespace theme;

namespace {

// ---------- lo que está pasando en el juego ----------
struct Thread {
    const Script* sc = nullptr;
    struct Frame { const std::vector<Block>* body; size_t pc; int left; bool forever; const Block* until = nullptr; };
    std::vector<Frame> st;
    const Block* waitCond = nullptr;   // "Esperar hasta que"
    double waitUntil = 0, nextEvery = 0;
    bool running() const { return !st.empty(); }
};

struct Ent {
    std::string asset, art;
    const Asset* a = nullptr;
    float size = 1;
    V3 pos, vel, spawn, face = V3(1, 0, 0), walk;
    bool alive = true, visible = true, player = false, enemy = false, npc = false, fly = false, still = false;
    bool ground = false, projectile = false, fromPlayer = false, scriptMove = false, started = false;
    float follow = 0, patrol = 1;
    double hurtUntil = 0, knockUntil = 0, dieAt = 0;
    std::string say;
    double sayUntil = 0;
    std::vector<Thread> th;
    std::vector<int> touching;
    std::string forceAnim;     // "Animar ..."
    bool swim = false;
    int body = -1;                         // física (caja / pelota)
    float hp = 1;                          // vida (componente)
    bool wasGround = false;
    std::vector<V3> path;                  // camino buscado (A*)
    double pathAt = -10;
    int anim = -1, prevAnim = -1;          // animación actual y la de antes (para mezclarlas)
    double animStart = 0, prevStart = 0, fadeStart = -10;
};

// chispas, polvo, confeti
struct Part { V3 p, v; float life, max, size; Col c; };
std::vector<Part> parts;
std::vector<world::Particle> drawnParts;
std::set<std::string> waterIds;
bool standalone = false, paused = false;

// ---------- física ----------
phys::World PW;
// un muñeco de trapo (ragdoll) hecho con los huesos de tu modelo, o un modelo sin huesos que cae como caja
struct Rag {
    int body = -1;
    bool box = false;
    std::string asset;
    float size = 1;
    const model::Model* m = nullptr;
    M4 inst;
    std::vector<M4> rest, skin;
    std::vector<int> pOfNode;              // nodo -> punto del ragdoll (-1 si no tiene)
    double born = 0;
};
std::vector<Rag> rags;


Project P;
Scene S;                       // la escena que se juega (copia: el editor no se toca)
std::vector<Ent> E;
std::vector<Ent> spawnQueue;
std::map<std::string, double> vars;
Camera cam;
enum class State { Playing, Won, Lost } state = State::Playing;
std::string msg, firstScene, pendingScene;
double msgUntil = 0, T = 0, lastNow = 0;
float fpsYaw = 0, fpsPitch = 0.1f, lookX = 0, lookY = 0;
bool looking = false;
int playerIdx = -1;
std::map<int, bool> prevKeys;
std::map<int, bool> keyHit;     // teclas apretadas este cuadro

float GRAV = 32.f, JUMP = 13.5f, SPEED = 5.5f;
double shakeUntil = 0;
float timeScale = 1;
std::vector<std::string> pendingMsgs;     // "Enviar el mensaje"

// ---------- la forma real de los modelos (casas, árboles, rampas...) ----------
struct Tri { V3 a, b, c, n; };
std::vector<Tri> tris;
std::unordered_map<long long, std::vector<int>> triGrid;   // celdas de 2x2x2
long long tkey(int x, int y, int z) { return ((long long)(x & 0x1FFFFF) << 42) | ((long long)(y & 0x1FFFFF) << 21) | (long long)(z & 0x1FFFFF); }

V3 closestOnTri(V3 p, const Tri& t) {
    const V3 ab = t.b - t.a, ac = t.c - t.a, ap = p - t.a;
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return t.a;
    const V3 bp = p - t.b;
    const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return t.b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return t.a + ab * (d1 / (d1 - d3));
    const V3 cp = p - t.c;
    const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return t.c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return t.a + ac * (d2 / (d2 - d6));
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0 && (d4 - d3) >= 0 && (d5 - d6) >= 0) return t.b + (t.c - t.b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    const float den = 1.f / (va + vb + vc);
    return t.a + ab * (vb * den) + ac * (vc * den);
}

void addTri(V3 a, V3 b, V3 c) {
    const V3 n = cross(b - a, c - a);
    if (len(n) < 1e-8f) return;
    const int id = (int)tris.size();
    tris.push_back({a, b, c, norm(n)});
    const V3 lo(std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::min({a.z, b.z, c.z}));
    const V3 hi(std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}), std::max({a.z, b.z, c.z}));
    for (int x = (int)std::floor(lo.x / 2); x <= (int)std::floor(hi.x / 2); x++)
        for (int y = (int)std::floor(lo.y / 2); y <= (int)std::floor(hi.y / 2); y++)
            for (int z = (int)std::floor(lo.z / 2); z <= (int)std::floor(hi.z / 2); z++) triGrid[tkey(x, y, z)].push_back(id);
}

void buildCollision(const std::vector<Object>& objs) {
    tris.clear(); triGrid.clear();
    for (const Object& o : objs) {
        const Asset* a = P.asset(o.asset);
        if (!a || a->model.empty() || !a->physics.empty() || a->collide == "no") continue;
        if (a->kind != Kind::Deco && a->kind != Kind::Prop) continue;
        const model::Model& m = model::get(P.modelPath(*a));
        if (!m.ok) continue;
        const M4 inst = translate(o.pos) * rotY(o.rotY) * model::fit(m, a->size * o.scale);
        auto X = [&](const M4& M, V3 p) { return V3(M.at(0, 0) * p.x + M.at(0, 1) * p.y + M.at(0, 2) * p.z + M.at(0, 3), M.at(1, 0) * p.x + M.at(1, 1) * p.y + M.at(1, 2) * p.z + M.at(1, 3), M.at(2, 0) * p.x + M.at(2, 1) * p.y + M.at(2, 2) * p.z + M.at(2, 3)); };
        if (a->collide == "caja") {
            const V3 lo = m.lo, hi = m.hi;
            V3 c[8];
            for (int i = 0; i < 8; i++) c[i] = X(inst, V3((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z));
            const int f[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
            for (auto& t : f) addTri(c[t[0]], c[t[1]], c[t[2]]);
            continue;
        }
        std::vector<M4> w;
        model::pose(m, model::Pose(), w);
        for (size_t ni = 0; ni < m.nodes.size(); ni++) {
            const model::Node& nd = m.nodes[ni];
            if (nd.mesh < 0 || (size_t)nd.mesh >= m.meshes.size()) continue;
            const M4 M = nd.skin >= 0 ? inst : inst * w[ni];
            for (const model::Prim& pr : m.meshes[nd.mesh])
                for (size_t v = 0; v + 2 < pr.verts.size(); v += 3) {
                    const MVert& A = pr.verts[v]; const MVert& B = pr.verts[v + 1]; const MVert& C = pr.verts[v + 2];
                    addTri(X(M, V3(A.x, A.y, A.z)), X(M, V3(B.x, B.y, B.z)), X(M, V3(C.x, C.y, C.z)));
                }
            if (tris.size() > 200000) break;   // modelos gigantes: suficiente
        }
    }
}

// empuja una esfera fuera de los triángulos; devuelve la normal más "de suelo" que tocó
bool sphereVsTris(V3& c, float r, V3& floorN, V3* pushOut = nullptr) {
    if (tris.empty()) return false;
    bool hit = false;
    floorN = V3(0, 0, 0);
    std::vector<int> seen;
    for (int x = (int)std::floor((c.x - r) / 2); x <= (int)std::floor((c.x + r) / 2); x++)
        for (int y = (int)std::floor((c.y - r) / 2); y <= (int)std::floor((c.y + r) / 2); y++)
            for (int z = (int)std::floor((c.z - r) / 2); z <= (int)std::floor((c.z + r) / 2); z++) {
                auto it = triGrid.find(tkey(x, y, z));
                if (it == triGrid.end()) continue;
                for (int id : it->second) {
                    if (std::find(seen.begin(), seen.end(), id) != seen.end()) continue;
                    seen.push_back(id);
                    const V3 q = closestOnTri(c, tris[id]);
                    V3 d = c - q;
                    float l = len(d);
                    if (l >= r) continue;
                    const V3 n = l > 1e-6f ? d * (1.f / l) : tris[id].n;
                    c += n * (r - l);
                    if (pushOut) *pushOut += n * (r - l);
                    if (n.y > floorN.y) floorN = n;
                    hit = true;
                }
            }
    return hit;
}

// ---------- utilidades ----------
int keyCode(const std::string& k) {
    if (k == "Espacio") return plat::KEY_SPACE;
    if (k == "Arriba") return plat::KEY_UP;
    if (k == "Abajo") return plat::KEY_DOWN;
    if (k == "Izquierda") return plat::KEY_LEFT;
    if (k == "Derecha") return plat::KEY_RIGHT;
    if (k == "Enter") return plat::KEY_ENTER;
    if (k.size() == 1) return std::toupper((unsigned char)k[0]);
    return 0;
}
const int WATCH[] = {plat::KEY_SPACE, plat::KEY_UP, plat::KEY_DOWN, plat::KEY_LEFT, plat::KEY_RIGHT, plat::KEY_ENTER, plat::KEY_ESCAPE,
                     'Z', 'X', 'C', 'E', 'F', 'Q', 'R', 'W', 'A', 'S', 'D'};

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && s[a] == ' ') a++;
    while (b > a && s[b - 1] == ' ') b--;
    return s.substr(a, b - a);
}

double num(const std::string& raw) {
    std::string s = trim(raw);
    if (s.empty()) return 0;
    std::replace(s.begin(), s.end(), ',', '.');
    char* end = nullptr;
    const double v = std::strtod(s.c_str(), &end);
    if (end && *end == 0) return v;
    auto it = vars.find(s);
    return it != vars.end() ? it->second : 0;
}

std::string fmtNum(double v) {
    char b[32];
    if (std::fabs(v - std::round(v)) < 1e-6) std::snprintf(b, sizeof b, "%.0f", v);
    else std::snprintf(b, sizeof b, "%.2f", v);
    return b;
}

V3 dirVec(const std::string& d) {
    if (d == "derecha") return V3(1, 0, 0);
    if (d == "izquierda") return V3(-1, 0, 0);
    if (d == "adelante") return V3(0, 0, -1);
    if (d == "atrás") return V3(0, 0, 1);
    if (d == "arriba") return V3(0, 1, 0);
    if (d == "abajo") return V3(0, -1, 0);
    return V3(0, 0, 0);
}

bool solid(int x, int y, int z) {
    auto it = S.blocks.find({x, y, z});
    return it != S.blocks.end() && !waterIds.count(it->second);
}
bool water(float x, float y, float z) {
    auto it = S.blocks.find({(int)std::floor(x), (int)std::floor(y), (int)std::floor(z)});
    return it != S.blocks.end() && waterIds.count(it->second);
}

Col colorNamed(const std::string& n) {
    if (n == "rojo") return hex(0xFF4D5E);
    if (n == "azul") return hex(0x3DA5FF);
    if (n == "verde") return hex(0x5BE37D);
    if (n == "blanco") return hex(0xFFFFFF);
    if (n == "morado") return hex(0xB07CFF);
    if (n == "naranja") return hex(0xFF9A3C);
    return hex(0xFFD43B);
}
void burst(V3 at, Col c, int n, float speed, float size = 0.14f) {
    static unsigned r = 777;
    auto rnd = [&]() { r = r * 1103515245u + 12345u; return ((r >> 9) & 0xffff) / 65535.f; };
    for (int i = 0; i < n && parts.size() < 1500; i++) {
        const V3 d = norm(V3(rnd() * 2 - 1, rnd() * 1.4f - 0.2f, rnd() * 2 - 1));
        const float life = 0.45f + rnd() * 0.5f;
        parts.push_back({at, d * (speed * (0.5f + rnd())), life, life, size * (0.7f + rnd() * 0.6f), c.mix(Col(1, 1, 1), rnd() * 0.3f)});
    }
}
float halfW(const Ent& e) { return 0.3f * e.size; }
float height(const Ent& e) { return 0.9f * e.size; }

bool boxHits(V3 p, float hw, float h) {
    for (int x = (int)std::floor(p.x - hw); x <= (int)std::floor(p.x + hw - 1e-4f); x++)
        for (int y = (int)std::floor(p.y); y <= (int)std::floor(p.y + h - 1e-4f); y++)
            for (int z = (int)std::floor(p.z - hw); z <= (int)std::floor(p.z + hw - 1e-4f); z++)
                if (solid(x, y, z)) return true;
    return false;
}

// mueve con choques contra los bloques; devuelve true si chocó de lado
bool moveEnt(Ent& e, V3 d) {
    const float hw = halfW(e), h = height(e);
    const float m = std::max({std::fabs(d.x), std::fabs(d.y), std::fabs(d.z)});
    const int n = std::max(1, (int)std::ceil(m / 0.25f));
    const V3 st = d * (1.f / n);
    bool side = false;
    e.ground = false;
    for (int i = 0; i < n; i++) {
        V3 p = e.pos; p.x += st.x;
        if (!boxHits(p, hw, h)) e.pos = p; else { e.vel.x = 0; side = true; }
        p = e.pos; p.z += st.z;
        if (!boxHits(p, hw, h)) e.pos = p; else { e.vel.z = 0; side = true; }
        p = e.pos; p.y += st.y;
        if (!boxHits(p, hw, h)) e.pos = p;
        else {
            if (st.y < 0) { e.ground = true; e.pos.y = std::floor(e.pos.y + 0.001f); }
            e.vel.y = 0;
        }
    }
    return side;
}

Ent makeEnt(const Asset* a, V3 pos) {
    Ent e;
    e.a = a; e.asset = a->id; e.art = a->art; e.size = a->size;
    e.pos = e.spawn = pos;
    e.player = a->kind == Kind::Actor && a->team == "jugador";
    e.enemy = a->kind == Kind::Actor && a->team == "enemigo";
    e.npc = a->kind == Kind::Actor && a->team != "jugador" && a->team != "enemigo";
    e.still = a->kind != Kind::Actor;
    // un actor que empieza en el aire (sin bloque abajo) vuela, como el murciélago
    e.fly = e.still || (a->kind == Kind::Actor && !e.player && !solid((int)std::floor(pos.x), (int)std::floor(pos.y - 0.5f), (int)std::floor(pos.z)));
    for (const Script& s : a->scripts) { Thread t; t.sc = &s; e.th.push_back(t); }
    e.hp = std::max(1.f, a->hp);
    return e;
}

void loadScene(const std::string& id) {
    Scene* sp = P.scene(id);
    if (!sp) return;
    S = *sp;
    S.objects.clear();
    parts.clear();
    waterIds.clear();
    for (const Asset& a : P.assets) if (a.kind == Kind::Tile && a.art == "agua") waterIds.insert(a.id);
    world::markDirty(&S);
    E.clear(); spawnQueue.clear();
    PW.clear(); rags.clear();
    PW.solid = [](int x, int y, int z) { return solid(x, y, z); };
    buildCollision(sp->objects);
    PW.extra = [](phys::Particle& q) {
        V3 fn;
        V3 c = q.p;
        if (sphereVsTris(c, q.r, fn)) { q.contact = true; q.n = len(c - q.p) > 1e-6f ? norm(c - q.p) : V3(0, 1, 0); q.p = c; }
    };
    playerIdx = -1;
    for (const Object& o : sp->objects) {
        const Asset* a = P.asset(o.asset);
        if (!a) continue;
        E.push_back(makeEnt(a, o.pos));
        Ent& ne = E.back();
        ne.size *= o.scale;
        if (!a->physics.empty() && a->kind != Kind::Actor && a->kind != Kind::Tile) {
            const float h = ne.size * 0.5f;
            const V3 c = o.pos + V3(0, h, 0);
            ne.body = a->physics == "pelota" ? PW.addBall(c, h, V3(0, 0, 0)) : PW.addBox(c, h, o.rotY, V3(0, 0, 0));
        }
        if (E.back().player && playerIdx < 0) playerIdx = (int)E.size() - 1;
    }
    if (playerIdx >= 0) {
        fpsYaw = 0; fpsPitch = 0.1f;
        // en primera persona se empieza mirando hacia el centro del mapa
        if (S.mode == "primera") {
            const Ent& p = E[playerIdx];
            V3 c(0, 0, 0); int n = 0;
            for (const auto& [cell, t] : S.blocks) { c += V3((float)cell.x, 0, (float)cell.z); n++; }
            if (n) {
                c = c * (1.f / n);
                const V3 d = c - p.pos;
                if (std::fabs(d.x) + std::fabs(d.z) > 0.5f) fpsYaw = std::atan2(-d.x, -d.z);
            }
        }
    }
    state = State::Playing;
    msg.clear();
}

void kill(int i);
bool makeRagdoll(int i, V3 push);

// ---------- Bloques de Forja ----------
void trigger(Thread& th) {
    if (th.running()) return;
    th.st.clear();
    th.st.push_back({&th.sc->body, 0, 1, false});
    th.waitUntil = 0;
}

void spawnFrom(int i, const std::string& assetId, bool shot) {
    const Asset* a = P.asset(assetId);
    if (!a) return;
    const Ent& src = E[i];
    V3 f = src.face;
    if (shot && !src.player && playerIdx >= 0) {
        V3 d = E[playerIdx].pos - src.pos; d.y = 0;
        if (len(d) > 0.01f) f = norm(d);
    }
    Ent e = makeEnt(a, shot ? src.pos + f * 0.6f + V3(0, src.size * 0.35f, 0) : src.pos);
    if (shot) {
        e.projectile = true; e.fly = true; e.still = false; e.size = std::min(a->size, 0.7f);
        e.vel = f * 14.f; e.fromPlayer = src.player; e.dieAt = T + 2.5; e.face = f;
    }
    spawnQueue.push_back(e);
}

bool overlap(const Ent& a, const Ent& b);
bool keyNow(int k);
void hurtPlayer(int from);
void damageEnt(int j, float amount, V3 push);

// comparar: "Si monedas = 5"
bool compare(const std::vector<std::string>& a) {
    auto at = [&](size_t k) { return k < a.size() ? a[k] : std::string(); };
    const double x = vars.count(at(0)) ? vars[at(0)] : num(at(0)), y = num(at(2));
    const std::string c = at(1);
    return c == "<" ? x < y : (c == ">" ? x > y : std::fabs(x - y) < 1e-9);
}

unsigned rngState = 9137;
double rnd01() { rngState = rngState * 1103515245u + 12345u; return ((rngState >> 8) & 0xffffff) / (double)0x1000000; }

// ---------- buscar el camino (A*) por encima de los bloques ----------
bool walkable(int x, int y, int z) { return solid(x, y - 1, z) && !solid(x, y, z) && !solid(x, y + 1, z); }
std::vector<V3> findPath(V3 from, V3 to) {
    struct Node { int x, y, z; };
    auto key = [](int x, int y, int z) { return ((long long)(x + 4096) << 26) | ((long long)(y + 512) << 13) | (long long)(z + 4096); };
    Node s{(int)std::floor(from.x), (int)std::floor(from.y + 0.05f), (int)std::floor(from.z)};
    Node g{(int)std::floor(to.x), (int)std::floor(to.y + 0.05f), (int)std::floor(to.z)};
    if (std::abs(s.x - g.x) + std::abs(s.z - g.z) > 60) return {};
    std::map<long long, float> cost;
    std::map<long long, long long> came;
    std::map<long long, Node> nodes;
    std::vector<std::pair<float, long long>> open;
    auto h = [&](const Node& n) { return std::sqrt((float)((n.x - g.x) * (n.x - g.x) + (n.z - g.z) * (n.z - g.z))) + std::abs(n.y - g.y) * 0.5f; };
    const long long sk = key(s.x, s.y, s.z);
    cost[sk] = 0; nodes[sk] = s;
    open.push_back({h(s), sk});
    long long best = sk;
    float bestH = h(s);
    int expanded = 0;
    while (!open.empty() && expanded < 3000) {
        std::pop_heap(open.begin(), open.end(), [](auto& a, auto& b) { return a.first > b.first; });
        const long long ck = open.back().second;
        open.pop_back();
        const Node c = nodes[ck];
        expanded++;
        const float ch = h(c);
        if (ch < bestH) { bestH = ch; best = ck; }
        if (c.x == g.x && c.z == g.z && std::abs(c.y - g.y) <= 1) { best = ck; break; }
        static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
        for (int d = 0; d < 8; d++) {
            const int nx = c.x + dirs[d][0], nz = c.z + dirs[d][1];
            if (d >= 4 && (!walkable(c.x + dirs[d][0], c.y, c.z) || !walkable(c.x, c.y, c.z + dirs[d][1]))) continue;
            int ny = -999;
            for (int dy = 1; dy >= -3; dy--) if (walkable(nx, c.y + dy, nz)) { ny = c.y + dy; break; }
            if (ny == -999) continue;
            if (ny > c.y && solid(c.x, c.y + 2, c.z)) continue;   // no hay espacio para saltar
            const long long nk = key(nx, ny, nz);
            const float nc = cost[ck] + (d >= 4 ? 1.41f : 1.f) + (ny > c.y ? 0.6f : 0.f);
            auto it = cost.find(nk);
            if (it != cost.end() && it->second <= nc) continue;
            cost[nk] = nc; came[nk] = ck; nodes[nk] = {nx, ny, nz};
            open.push_back({nc + h(nodes[nk]), nk});
            std::push_heap(open.begin(), open.end(), [](auto& a, auto& b) { return a.first > b.first; });
        }
    }
    std::vector<V3> out;
    for (long long k = best; k != sk; ) {
        const Node n = nodes[k];
        out.push_back(V3(n.x + 0.5f, (float)n.y, n.z + 0.5f));
        auto it = came.find(k);
        if (it == came.end()) break;
        k = it->second;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

// sigue el camino hacia el jugador; devuelve la velocidad a usar
V3 followPath(Ent& e, float speed) {
    if (playerIdx < 0) return V3(0, 0, 0);
    if (T - e.pathAt > 0.6) { e.path = findPath(e.pos, E[playerIdx].pos); e.pathAt = T; }
    while (!e.path.empty()) {
        V3 d = e.path.front() - e.pos; d.y = 0;
        if (len(d) < 0.3f) { e.path.erase(e.path.begin()); continue; }
        if (e.path.front().y > e.pos.y + 0.5f && e.ground) e.vel.y = 9.5f;   // subir un escalón saltando
        return norm(d) * speed;
    }
    V3 d = E[playerIdx].pos - e.pos; d.y = 0;
    return len(d) > 0.6f ? norm(d) * speed : V3(0, 0, 0);
}

std::string saveFile() {
    std::string n;
    for (char c : P.name) if (std::string("<>:\"/\\|?*").find(c) == std::string::npos) n += c;
    return plat::documentsDir() + "/Partidas/" + (n.empty() ? "juego" : n) + ".json";
}

// ejecuta un bloque; true = hay que esperar al próximo cuadro
bool exec(int i, Thread& th, const Block& b) {
    auto arg = [&](size_t k) -> std::string { return k < b.args.size() ? b.args[k] : std::string(); };
    Ent& e = E[i];
    const std::string& op = b.op;
    if (op == "walk") { e.walk = dirVec(arg(0)) * (float)num(arg(1)); e.follow = 0; e.scriptMove = true; }
    else if (op == "stop") { e.walk = V3(0, 0, 0); e.follow = 0; e.scriptMove = true; if (e.fly) e.vel = V3(0, 0, 0); }
    else if (op == "jump") { if (e.ground || e.fly || e.still) e.vel.y = (float)num(arg(0)); if (e.still) { e.still = false; e.fly = false; } }
    else if (op == "follow") { e.follow = (float)num(arg(0)); e.walk = V3(0, 0, 0); e.scriptMove = true; }
    else if (op == "moveby") e.pos += dirVec(arg(1)) * (float)num(arg(0));
    else if (op == "goto") { e.pos = V3((float)num(arg(0)), (float)num(arg(1)), (float)num(arg(2))); e.vel = V3(0, 0, 0); }
    else if (op == "wait") { th.waitUntil = T + num(arg(0)); return true; }
    else if (op == "repeat") { const int n = (int)num(arg(0)); if (n > 0 && !b.kids.empty()) th.st.push_back({&b.kids, 0, n, false}); }
    else if (op == "forever") { if (!b.kids.empty()) th.st.push_back({&b.kids, 0, 1, true}); else return true; }
    else if (op == "if") {
        const double a = vars.count(arg(0)) ? vars[arg(0)] : num(arg(0)), c = num(arg(2));
        const std::string cmp = arg(1);
        const bool ok = cmp == "<" ? a < c : (cmp == ">" ? a > c : std::fabs(a - c) < 1e-9);
        if (ok && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false});
    }
    else if (op == "ifelse") {
        const std::vector<Block>& k = compare(b.args) ? b.kids : b.kids2;
        if (!k.empty()) th.st.push_back({&k, 0, 1, false});
    }
    else if (op == "ifnear") { if (playerIdx >= 0 && len(E[playerIdx].pos - e.pos) < num(arg(0)) && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false}); }
    else if (op == "ifground") { if ((e.ground || e.still) && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false}); }
    else if (op == "ifwater") { if (water(e.pos.x, e.pos.y + height(e) * 0.4f, e.pos.z) && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false}); }
    else if (op == "ifchance") { if (rnd01() * 100 < num(arg(0)) && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false}); }
    else if (op == "until") { if (!compare(b.args)) { Thread::Frame f{&b.kids, 0, 1, false, &b}; th.st.push_back(f); if (b.kids.empty()) return true; } }
    else if (op == "waituntil") { if (!compare(b.args)) { th.waitCond = &b; return true; } }
    else if (op == "stopthis") { th.st.clear(); return true; }
    else if (op == "send") pendingMsgs.push_back(arg(0));
    else if (op == "calc") {
        const double a = vars.count(arg(1)) ? vars[arg(1)] : num(arg(1)), c = num(arg(3));
        const std::string o = arg(2);
        double r = a + c;
        if (o == "-") r = a - c;
        else if (o == "*") r = a * c;
        else if (o == "/") r = c != 0 ? a / c : 0;
        else if (o == "%") r = c != 0 ? std::fmod(a, c) : 0;
        vars[arg(0)] = r;
    }
    else if (op == "savegame") {
        Json j = Json::object();
        for (auto& [k, v] : vars) j[k] = v;
        plat::makeDirs(plat::documentsDir() + "/Partidas");
        plat::writeFile(saveFile(), j.dump(1));
        msg = "Partida guardada"; msgUntil = T + 1.5;
    }
    else if (op == "loadgame") {
        std::string t;
        bool ok = false;
        if (plat::readFile(saveFile(), t)) {
            Json j = Json::parse(t, &ok);
            if (ok) for (auto& [k, v] : vars) v = j[k].num(v);
        }
    }
    else if (op == "path") { e.walk = V3(0, 0, 0); e.follow = -std::max(0.1f, (float)num(arg(0))); e.scriptMove = true; }
    else if (op == "tpplayer") { if (playerIdx >= 0) { E[playerIdx].pos = V3((float)num(arg(0)), (float)num(arg(1)), (float)num(arg(2))); E[playerIdx].vel = V3(0, 0, 0); } }
    else if (op == "heal") { e.hp += (float)num(arg(0)); if (e.player && vars.count("vidas")) vars["vidas"] += num(arg(0)); }
    else if (op == "hurt") { if (e.player) { if (vars.count("vidas")) { vars["vidas"] -= num(arg(0)); if (vars["vidas"] <= 0) state = State::Lost; } } else damageEnt(i, (float)num(arg(0)), V3(0, 2, 0)); }
    else if (op == "music") { if (!arg(0).empty()) plat::playMusic(P.filePath(arg(0))); }
    else if (op == "stopmusic") plat::stopMusic();
    else if (op == "slowmo") timeScale = std::clamp((float)num(arg(0)) / 100.f, 0.05f, 4.f);
    else if (op == "iftouch") {
        bool hit = false;
        for (int j = 0; j < (int)E.size() && !hit; j++)
            if (j != i && E[j].alive && (arg(0) == "jugador" ? E[j].player : E[j].asset == arg(0)) && overlap(E[i], E[j])) hit = true;
        if (hit && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false});
    }
    else if (op == "ifkey") { const int k = keyCode(arg(0)); if ((keyNow(k) || keyHit[k]) && !b.kids.empty()) th.st.push_back({&b.kids, 0, 1, false}); }
    else if (op == "random") {
        static unsigned r = 4242;
        r = r * 1103515245u + 12345u;
        double lo = num(arg(1)), hi = num(arg(2));
        if (lo > hi) std::swap(lo, hi);
        const bool whole = std::fabs(lo - std::round(lo)) < 1e-9 && std::fabs(hi - std::round(hi)) < 1e-9;
        const double f = ((r >> 8) & 0xffffff) / (double)0x1000000;
        vars[arg(0)] = whole ? std::floor(lo + f * (hi - lo + 1)) : lo + f * (hi - lo);
    }
    else if (op == "mult") vars[arg(0)] *= num(arg(1));
    else if (op == "face") { if (playerIdx >= 0) { V3 d = E[playerIdx].pos - e.pos; d.y = 0; if (len(d) > 0.01f) e.face = norm(d); } }
    else if (op == "turn") {
        const float a = (float)num(arg(0)) * 3.14159265f / 180.f, c = std::cos(a), sn = std::sin(a);
        e.face = V3(e.face.x * c + e.face.z * sn, 0, -e.face.x * sn + e.face.z * c);
    }
    else if (op == "shake") shakeUntil = T + std::max(0.1, num(arg(0)));
    else if (op == "set") vars[arg(0)] = num(arg(1));
    else if (op == "add") vars[arg(1)] += num(arg(0));
    else if (op == "say") { e.say = game::fillText(arg(0), vars); e.sayUntil = T + std::max(0.3, num(arg(1))); }
    else if (op == "art") { if (gfx::artIndex(arg(0)) >= 0) e.art = arg(0); }
    else if (op == "size") e.size = std::clamp((float)num(arg(0)), 0.2f, 8.f);
    else if (op == "hide") e.visible = false;
    else if (op == "show") e.visible = true;
    else if (op == "shoot") spawnFrom(i, arg(0), true);
    else if (op == "spawn") spawnFrom(i, arg(0), false);
    else if (op == "destroy") { kill(i); return true; }
    else if (op == "message") { msg = game::fillText(arg(0), vars); msgUntil = T + 2.5; }
    else if (op == "win") state = State::Won;
    else if (op == "lose") state = State::Lost;
    else if (op == "scene") pendingScene = arg(0);
    else if (op == "anim") e.forceAnim = arg(0);
    else if (op == "push") {
        const V3 d = dirVec(arg(0)) * (float)num(arg(1));
        if (e.body >= 0) PW.impulse(e.body, d); else { e.vel += d; e.knockUntil = T + 0.2; }
    }
    else if (op == "ragdoll") { if (makeRagdoll(i, e.face * 2.f + V3(0, 2, 0))) { kill(i); return true; } }
    else if (op == "particles") burst(e.pos + V3(0, e.size * 0.5f, 0), colorNamed(arg(0)), 24, 4.f);
    else if (op == "sound") sound::play(arg(0).find('/') != std::string::npos ? P.filePath(arg(0)) : arg(0));
    else if (op == "daytime") S.light = arg(0) == "noche" || arg(0) == "tarde" ? arg(0) : "dia";
    return false;
}

void step(int i, Thread& th) {
    int budget = 400;
    while (th.running() && budget-- > 0) {
        if (T < th.waitUntil) return;
        if (th.waitCond) { if (!compare(th.waitCond->args)) return; th.waitCond = nullptr; }
        Thread::Frame& fr = th.st.back();
        if (fr.pc >= fr.body->size()) {
            if (fr.forever) { fr.pc = 0; return; }              // da una vuelta por cuadro
            if (fr.until) { if (compare(fr.until->args)) { th.st.pop_back(); continue; } fr.pc = 0; return; }
            if (fr.left > 1) { fr.left--; fr.pc = 0; return; }
            th.st.pop_back();
            continue;
        }
        const Block& b = (*fr.body)[fr.pc++];
        const bool yield = exec(i, th, b);
        if (!E[i].alive) { th.st.clear(); return; }
        if (yield) return;
    }
}

void fire(int i, const std::string& event, const std::string& param = "") {
    for (Thread& th : E[i].th) {
        if (th.sc->event != event) continue;
        if (!param.empty() && (th.sc->args.empty() || th.sc->args[0] != param)) continue;
        trigger(th);
        step(i, th);
    }
}


// ---------- ragdolls ----------
M4 arc(V3 a, V3 b) {   // giro más corto de la dirección a a la b
    a = norm(a); b = norm(b);
    const V3 ax = cross(a, b);
    const float s = len(ax), c = dot(a, b);
    M4 r;
    if (s < 1e-5f) {
        if (c > 0) return r;
        const V3 k = norm(std::fabs(a.x) < 0.9f ? cross(a, V3(1, 0, 0)) : cross(a, V3(0, 1, 0)));
        r.at(0, 0) = 2 * k.x * k.x - 1; r.at(0, 1) = 2 * k.x * k.y; r.at(0, 2) = 2 * k.x * k.z;
        r.at(1, 0) = 2 * k.x * k.y; r.at(1, 1) = 2 * k.y * k.y - 1; r.at(1, 2) = 2 * k.y * k.z;
        r.at(2, 0) = 2 * k.x * k.z; r.at(2, 1) = 2 * k.y * k.z; r.at(2, 2) = 2 * k.z * k.z - 1;
        return r;
    }
    const V3 k = ax * (1.f / s);
    const float t = 1 - c;
    r.at(0, 0) = t * k.x * k.x + c; r.at(0, 1) = t * k.x * k.y - s * k.z; r.at(0, 2) = t * k.x * k.z + s * k.y;
    r.at(1, 0) = t * k.x * k.y + s * k.z; r.at(1, 1) = t * k.y * k.y + c; r.at(1, 2) = t * k.y * k.z - s * k.x;
    r.at(2, 0) = t * k.x * k.z - s * k.y; r.at(2, 1) = t * k.y * k.z + s * k.x; r.at(2, 2) = t * k.z * k.z + c;
    return r;
}
M4 frame(V3 u, V3 v) {
    const V3 x = norm(u), z = norm(cross(u, v)), y = cross(z, x);
    M4 m;
    m.at(0, 0) = x.x; m.at(1, 0) = x.y; m.at(2, 0) = x.z;
    m.at(0, 1) = y.x; m.at(1, 1) = y.y; m.at(2, 1) = y.z;
    m.at(0, 2) = z.x; m.at(1, 2) = z.y; m.at(2, 2) = z.z;
    return m;
}
M4 transposeR(const M4& m) { M4 r; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.at(i, j) = m.at(j, i); return r; }
V3 pos3(const M4& m) { return V3(m.at(0, 3), m.at(1, 3), m.at(2, 3)); }

void ragSkin(Rag& r) {
    if (r.box) return;
    const model::Model& m = *r.m;
    const size_t n = m.nodes.size();
    r.skin.assign(n, M4());
    std::vector<M4> R(n);
    std::vector<char> done(n, 0);
    const phys::Body& b = PW.B[r.body];
    auto cur = [&](int node) { return PW.P[b.first + r.pOfNode[node]].p; };
    auto restP = [&](int node) { return pos3(r.inst * r.rest[node]); };
    int rootJoint = -1;
    std::function<void(int)> solve = [&](int i) {
        if (done[i]) return;
        const int par = m.nodes[i].parent;
        if (par >= 0) solve(par);
        M4 rot = par >= 0 ? R[par] : M4();
        if (r.pOfNode[i] >= 0) {
            if (rootJoint < 0) rootJoint = i;
            std::vector<int> kids;
            for (int k : m.nodes[i].kids) if (r.pOfNode[k] >= 0) kids.push_back(k);
            const V3 ri = restP(i), ci = cur(i);
            if (kids.size() >= 2) {
                const V3 u0 = restP(kids[0]) - ri, v0 = restP(kids[1]) - ri, u1 = cur(kids[0]) - ci, v1 = cur(kids[1]) - ci;
                if (len(cross(u0, v0)) > 1e-5f && len(cross(u1, v1)) > 1e-5f) rot = frame(u1, v1) * transposeR(frame(u0, v0));
                else rot = arc(u0, u1);
            } else if (kids.size() == 1) rot = arc(restP(kids[0]) - ri, cur(kids[0]) - ci);
            r.skin[i] = translate(ci) * rot * translate(ri * -1.f) * r.inst;
        } else r.skin[i] = par >= 0 ? r.skin[par] : M4();
        R[i] = rot;
        done[i] = 1;
    };
    for (size_t i = 0; i < n; i++) solve((int)i);
    // los nodos de arriba que no son huesos siguen al primer hueso
    if (rootJoint >= 0)
        for (size_t i = 0; i < n; i++) {
            int k = (int)i;
            bool under = false;
            while (k >= 0) { if (r.pOfNode[k] >= 0) { under = true; break; } k = m.nodes[k].parent; }
            if (!under) r.skin[i] = r.skin[rootJoint];
        }
}

// convierte a un personaje con modelo en ragdoll (o en caja que rueda si su modelo no tiene huesos)
bool makeRagdoll(int i, V3 push) {
    Ent& e = E[i];
    if (!e.a || e.a->model.empty()) return false;
    const model::Model& m = model::get(P.modelPath(*e.a));
    if (!m.ok) return false;
    Rag r;
    r.asset = e.asset; r.size = e.size; r.m = &m; r.born = T;
    const M4 fit = model::fit(m, e.size);
    r.inst = translate(e.pos) * rotY(std::atan2(e.face.x, e.face.z)) * fit;
    const V3 vel = V3(e.vel.x, std::max(e.vel.y, 0.f), e.vel.z) * 0.5f + push;
    std::vector<bool> joint(m.nodes.size(), false);
    for (const model::Skin& sk : m.skins) for (int j : sk.joints) if (j >= 0 && (size_t)j < joint.size()) joint[j] = true;
    int nj = 0;
    for (bool b : joint) nj += b;
    if (nj < 2) {
        // sin huesos: cae y rueda como una caja
        r.box = true;
        const float h = e.size * 0.4f;
        r.body = PW.addBox(e.pos + V3(0, e.size * 0.5f, 0), h, std::atan2(e.face.x, e.face.z), vel);
        r.inst = fit;
    } else {
        model::Pose ps; ps.anim = e.anim; ps.time = (float)(T - e.animStart);
        std::vector<M4> now;
        model::pose(m, ps, now);
        model::pose(m, model::Pose(), r.rest);
        r.pOfNode.assign(m.nodes.size(), -1);
        std::vector<V3> pts;
        for (size_t n = 0; n < m.nodes.size(); n++)
            if (joint[n]) { r.pOfNode[n] = (int)pts.size(); pts.push_back(pos3(r.inst * now[n])); }
        auto jointParent = [&](int n) { int k = m.nodes[n].parent; while (k >= 0 && !joint[k]) k = m.nodes[k].parent; return k; };
        std::vector<std::pair<int, int>> rigid, soft;
        std::map<int, std::vector<int>> kidsOf;
        for (size_t n = 0; n < m.nodes.size(); n++) {
            if (!joint[n]) continue;
            const int pj = jointParent((int)n);
            if (pj < 0) continue;
            rigid.push_back({r.pOfNode[pj], r.pOfNode[n]});
            kidsOf[pj].push_back((int)n);
            const int gp = jointParent(pj);
            if (gp >= 0) soft.push_back({r.pOfNode[gp], r.pOfNode[n]});
        }
        // hermanos (caderas, hombros) fijos entre ellos: así el torso no se dobla raro
        for (auto& [par, ks] : kidsOf)
            for (size_t a = 0; a < ks.size(); a++)
                for (size_t b = a + 1; b < ks.size(); b++) rigid.push_back({r.pOfNode[ks[a]], r.pOfNode[ks[b]]});
        r.body = PW.addRagdoll(pts, std::max(0.05f, e.size * 0.06f), rigid, soft, vel);
    }
    rags.push_back(r);
    if (rags.size() > 12) { PW.remove(rags.front().body); rags.erase(rags.begin()); }
    e.visible = false;   // se ve el ragdoll en su lugar
    return true;
}

void kill(int i) {
    if (!E[i].alive) return;
    E[i].alive = false;
    for (Thread& th : E[i].th) th.st.clear();
    // "Al ser destruido" corre una vez, al instante
    for (Thread& th : E[i].th)
        if (th.sc->event == "die") {
            E[i].alive = true;
            trigger(th);
            step(i, th);
            E[i].alive = false;
            th.st.clear();
        }
}

// a un enemigo (o cualquier cosa) le quitan vida; si llega a 0, muere (como ragdoll si tiene huesos)
void damageEnt(int j, float amount, V3 push) {
    Ent& o = E[j];
    if (!o.alive) return;
    o.hp -= amount;
    fire(j, "hit");
    if (o.hp > 0) {
        o.hurtUntil = T + 0.5; o.knockUntil = T + 0.2;
        o.vel += V3(push.x, std::max(push.y, 3.f), push.z) * 0.6f;
        return;
    }
    if (o.a && !o.a->deathSound.empty()) sound::play(o.a->deathSound.find('/') != std::string::npos ? P.filePath(o.a->deathSound) : o.a->deathSound);
    makeRagdoll(j, push);
    kill(j);
    if (vars.count("puntos")) vars["puntos"] += 10;
}

void hurtPlayer(int from) {
    if (playerIdx < 0) return;
    Ent& p = E[playerIdx];
    if (T < p.hurtUntil) return;
    p.hurtUntil = T + 1.5;
    p.knockUntil = T + 0.25;
    sound::play("golpe");
    burst(p.pos + V3(0, p.size * 0.5f, 0), hex(0xFF4D5E), 16, 4.f);
    p.vel.y = 8;
    if (from >= 0) {
        V3 d = p.pos - E[from].pos; d.y = 0;
        d = len(d) > 0.01f ? norm(d) : V3(-p.face.x, 0, -p.face.z);
        p.vel.x = d.x * 7; p.vel.z = d.z * 7;
    }
    fire(playerIdx, "hit");
    if (vars.count("vidas")) {
        vars["vidas"] -= from >= 0 && E[from].a ? std::max(0.f, E[from].a->damage) : 1.f;
        if (vars["vidas"] <= 0) state = State::Lost;
    }
}

bool overlap(const Ent& a, const Ent& b) {
    const float ha = halfW(a), hb = halfW(b);
    return std::fabs(a.pos.x - b.pos.x) < ha + hb && std::fabs(a.pos.z - b.pos.z) < ha + hb &&
           a.pos.y < b.pos.y + height(b) && b.pos.y < a.pos.y + height(a);
}

bool keyNow(int k) { return plat::keyDown(k); }

// ---------- un paso del juego ----------
void update(float dt, const ui::Input& in) {
    dt *= timeScale;
    T += dt;
    keyHit.clear();
    for (int k : WATCH) {
        const bool d = keyNow(k);
        if (d && !prevKeys[k]) keyHit[k] = true;
        prevKeys[k] = d;
    }
    for (char c : in.chars) keyHit[std::toupper((unsigned char)c)] = true;   // en Linux las letras llegan como texto

    // jugador
    if (playerIdx >= 0 && E[playerIdx].alive) {
        Ent& p = E[playerIdx];
        float ix = 0, iz = 0;
        if (keyNow(plat::KEY_LEFT) || keyNow('A')) ix -= 1;
        if (keyNow(plat::KEY_RIGHT) || keyNow('D')) ix += 1;
        if (keyNow(plat::KEY_UP) || keyNow('W')) iz -= 1;
        if (keyNow(plat::KEY_DOWN) || keyNow('S')) iz += 1;
        V3 mv;
        if (S.mode == "primera") {
            const V3 fwd(-std::sin(fpsYaw), 0, -std::cos(fpsYaw)), right(std::cos(fpsYaw), 0, -std::sin(fpsYaw));
            mv = fwd * -iz + right * ix;
            p.face = fwd;
        } else {
            mv = V3(ix, 0, iz);
            if (len(mv) > 0.01f) p.face = norm(mv);
        }
        if (len(mv) > 1) mv = norm(mv);
        if (T > p.knockUntil) {
            const float sp = p.a->speed > 0 ? p.a->speed : SPEED;
            p.vel.x = mv.x * sp + p.walk.x;
            p.vel.z = mv.z * sp + p.walk.z;
        }
        p.swim = water(p.pos.x, p.pos.y + height(p) * 0.4f, p.pos.z);
        if ((keyHit[plat::KEY_SPACE]) && p.ground) {
            p.vel.y = JUMP;
            sound::play("salto");
            burst(p.pos, hex(0xE8E2D0), 8, 1.5f, 0.1f);
        }
        if (p.swim && keyNow(plat::KEY_SPACE)) p.vel.y = 4.5f;   // nadar hacia arriba
        // disparar con X (o clic en primera persona) la primera arma del juego
        if (keyHit['X'] || (S.mode == "primera" && in.pressed[0] && in.my > 70))
            for (const Asset& a : P.assets) if (a.kind == Kind::Weapon) { spawnFrom(playerIdx, a.id, true); sound::play("disparo"); break; }
    }

    // bloques: eventos
    for (int i = 0; i < (int)E.size(); i++) {
        if (!E[i].alive) continue;
        if (!E[i].started) { E[i].started = true; fire(i, "start"); }
        for (Thread& th : E[i].th) {
            if (!E[i].alive) break;
            const std::string& ev = th.sc->event;
            const std::string a0 = th.sc->args.empty() ? "" : th.sc->args[0];
            if (ev == "tick") trigger(th);
            else if (ev == "every" && !th.running() && T >= th.nextEvery) { th.nextEvery = T + std::max(0.05, num(a0)); trigger(th); }
            else if (ev == "key" && keyHit[keyCode(a0)]) trigger(th);
            step(i, th);
        }
    }

    // "Enviar el mensaje": lo reciben todos los que tengan "Al recibir el mensaje"
    for (int guard = 0; guard < 4 && !pendingMsgs.empty(); guard++) {
        std::vector<std::string> msgs;
        msgs.swap(pendingMsgs);
        for (const std::string& m : msgs)
            for (int i = 0; i < (int)E.size(); i++) if (E[i].alive) fire(i, "msg", m);
    }

    // movimiento de todos
    const Ent* pl = playerIdx >= 0 && E[playerIdx].alive ? &E[playerIdx] : nullptr;
    for (int i = 0; i < (int)E.size(); i++) {
        Ent& e = E[i];
        if (!e.alive) continue;
        if (e.projectile) {
            e.pos += e.vel * dt;
            if (T > e.dieAt || boxHits(e.pos, halfW(e) * 0.5f, height(e) * 0.5f)) { burst(e.pos, hex(0xFF9A3C), 10, 3.f); kill(i); }
            continue;
        }
        if (!e.player) {
            if (e.scriptMove && T < e.knockUntil) {
            } else if (e.scriptMove) {
                V3 v = e.walk;
                if (e.follow > 0 && pl) { V3 d = pl->pos - e.pos; d.y = 0; if (len(d) > 0.3f) v = norm(d) * e.follow; else v = V3(0, 0, 0); }
                if (e.follow < 0 && pl) v = followPath(e, -e.follow);
                e.vel.x = v.x; e.vel.z = v.z;
                if (e.fly || e.still) e.vel.y = v.y;
                else if (v.y > 0 && e.ground) e.vel.y = v.y;
                if (len(V3(v.x, 0, v.z)) > 0.01f) e.face = norm(V3(v.x, 0, v.z));
            } else if (e.enemy && T >= e.knockUntil) {
                V3 d = pl ? pl->pos - e.pos : V3(99, 0, 0); d.y = 0;
                if (S.mode != "plataformas" && pl && len(d) < 7) {
                    const float sp = (e.a->speed > 0 ? e.a->speed : 1.5f) * 1.27f;
                    const V3 v = e.fly ? norm(d) * sp : followPath(e, sp);   // busca el camino (rodea paredes y sube escalones)
                    e.vel.x = v.x; e.vel.z = v.z;
                    if (len(v) > 0.01f) e.face = norm(v);
                } else {
                    e.vel.x = e.patrol * (e.a->speed > 0 ? e.a->speed : 1.5f); e.vel.z = 0; e.face = V3(e.patrol, 0, 0);
                    if (e.fly) { if (std::fabs(e.pos.x - e.spawn.x) > 3) e.patrol = e.pos.x > e.spawn.x ? -1.f : 1.f; }
                    else if (e.ground && !solid((int)std::floor(e.pos.x + e.patrol * 0.5f), (int)std::floor(e.pos.y - 0.5f), (int)std::floor(e.pos.z))) e.patrol = -e.patrol;
                }
                if (e.fly) e.vel.y = std::cos((float)T * 2.2f + i) * 1.1f;
            } else if (!e.still) { e.vel.x = 0; e.vel.z = 0; }
        }
        if (e.still && !e.scriptMove) continue;
        if (!e.fly && !e.still) {
            if (water(e.pos.x, e.pos.y + height(e) * 0.4f, e.pos.z)) {
                e.vel.y = std::clamp(e.vel.y - GRAV * 0.25f * dt, -3.f, 5.f);   // en el agua se hunde despacio
                e.vel.x *= 0.7f; e.vel.z *= 0.7f;
            } else e.vel.y = std::max(e.vel.y - GRAV * dt, -30.f);
        }
        const bool side = moveEnt(e, e.vel * dt);
        if (!tris.empty() && !e.projectile && !e.still) {
            // la forma de los modelos: dos esferas (pies y cabeza)
            const float r = std::max(0.22f, halfW(e)), hh = height(e);
            for (int pass = 0; pass < 2; pass++) {
                V3 fn, push;
                V3 feet = e.pos + V3(0, r, 0);
                if (sphereVsTris(feet, r, fn, &push)) {
                    e.pos += push;
                    if (fn.y > 0.55f) { e.ground = true; if (e.vel.y < 0) e.vel.y = 0; }
                    else { const V3 n2 = norm(V3(push.x, 0, push.z)); if (len(V3(push.x, 0, push.z)) > 1e-5f) { const float vn = dot(e.vel, n2); if (vn < 0) e.vel = e.vel - n2 * vn; } }
                }
                V3 head = e.pos + V3(0, std::max(r, hh - r), 0);
                V3 push2;
                if (sphereVsTris(head, r, fn, &push2)) {
                    e.pos += V3(push2.x, std::min(push2.y, 0.f), push2.z);
                    if (push2.y < 0 && e.vel.y > 0) e.vel.y = 0;
                }
            }
        }
        if (e.ground && !e.wasGround && !e.th.empty()) fire(i, "land");
        e.wasGround = e.ground;
        if (side && e.enemy && !e.scriptMove) e.patrol = -e.patrol;
        if (e.pos.y < -20) {
            if (e.player) {
                hurtPlayer(-1);
                e.pos = e.spawn; e.vel = V3(0, 0, 0); e.hurtUntil = T + 1.5;
            } else kill(i);
        }
    }

    // física: cajas, pelotas y ragdolls
    PW.step(dt);
    for (int i = 0; i < (int)E.size(); i++) {
        Ent& e = E[i];
        if (!e.alive) continue;
        if (e.body >= 0 && e.body < (int)PW.B.size()) {
            if (!PW.B[e.body].alive) { e.alive = false; continue; }
            e.pos = PW.center(e.body) - V3(0, e.size * 0.5f, 0);
            continue;
        }
        // los personajes empujan las cosas y se pueden parar encima
        if (e.a && e.a->kind == Kind::Actor && e.visible) {
            const float hw = halfW(e), h = height(e);
            V3 push;
            const float up = PW.pushOut(V3(e.pos.x - hw, e.pos.y, e.pos.z - hw), V3(e.pos.x + hw, e.pos.y + h, e.pos.z + hw), push);
            if (up > 0 && e.vel.y <= 0.5f) { e.pos.y += up; e.vel.y = 0; e.ground = true; }
            V3 np = e.pos + V3(push.x, 0, push.z);
            if (!boxHits(np, hw, h)) e.pos = np;
        }
    }
    // balas contra cajas y pelotas
    for (int i = 0; i < (int)E.size(); i++) {
        if (!E[i].alive || !E[i].projectile) continue;
        for (int b = 0; b < (int)PW.B.size(); b++) {
            if (!PW.B[b].alive) continue;
            if (len(PW.center(b) - (E[i].pos + V3(0, E[i].size * 0.4f, 0))) < PW.B[b].half + 0.35f) {
                PW.impulse(b, norm(E[i].vel) * 8.f + V3(0, 2, 0));
                burst(E[i].pos, hex(0xFF9A3C), 10, 3.f);
                kill(i);
                break;
            }
        }
    }

    // choques entre cosas: comportamientos de fábrica y "Al tocar"
    for (int i = 0; i < (int)E.size(); i++) {
        if (!E[i].alive) { E[i].touching.clear(); continue; }
        std::vector<int> now;
        for (int j = 0; j < (int)E.size(); j++)
            if (j != i && E[j].alive && E[j].visible && overlap(E[i], E[j])) now.push_back(j);
        for (int j : now) {
            const bool fresh = std::find(E[i].touching.begin(), E[i].touching.end(), j) == E[i].touching.end();
            if (!fresh) continue;
            if (E[j].player) fire(i, "touch", "jugador");
            fire(i, "touch", E[j].asset);
        }
        E[i].touching = now;
    }
    if (playerIdx >= 0 && E[playerIdx].alive) {
        for (int j = 0; j < (int)E.size(); j++) {
            if (j == playerIdx || !E[j].alive || !E[j].visible) continue;
            Ent& o = E[j];
            Ent& p = E[playerIdx];
            if (!overlap(p, o)) continue;
            const bool fresh = std::find(p.touching.begin(), p.touching.end(), j) != p.touching.end();
            const Kind k = o.a->kind;
            if (o.projectile) { if (!o.fromPlayer) { hurtPlayer(j); kill(j); } continue; }
            if (o.enemy) {
                // en plataformas se pisa al enemigo cayendo encima
                if (S.mode == "plataformas" && p.vel.y < 0 && p.pos.y > o.pos.y + height(o) * 0.45f) {
                    V3 d = o.pos - p.pos; d.y = 0;
                    p.vel.y = 9;
                    sound::play("pisar");
                    burst(o.pos + V3(0, 0.3f, 0), hex(0xFFFFFF), 18, 3.5f);
                    damageEnt(j, 1, (len(d) > 0.01f ? norm(d) : V3(1, 0, 0)) * 3.f + V3(0, 2, 0));
                } else if (T >= o.hurtUntil) hurtPlayer(j);
            } else if (k == Kind::Item) {
                if (o.art == "moneda" && vars.count("monedas")) vars["monedas"] += 1;
                if (o.art == "corazon" && vars.count("vidas")) vars["vidas"] += 1;
                sound::play(o.art == "corazon" ? "vida" : "moneda");
                burst(o.pos + V3(0, o.size * 0.5f, 0), o.art == "corazon" ? hex(0xFF4D5E) : hex(0xFFD43B), 14, 3.f);
                kill(j);
            } else if (k == Kind::Prop && o.art == "resorte") {
                if (p.vel.y <= 0 && p.pos.y > o.pos.y + 0.1f) {
                    p.vel.y = JUMP * 1.55f;
                    sound::play("salto");
                    burst(o.pos + V3(0, 0.6f, 0), hex(0xFF5A64), 10, 3.f, 0.1f);
                }
            } else if (k == Kind::Prop && o.art == "pinchos") {
                hurtPlayer(j);
            } else if (k == Kind::Prop && o.art == "puerta" && fresh) {
                // la puerta lleva a la escena siguiente (en la última, se gana)
                size_t at = 0;
                for (size_t q = 0; q < P.scenes.size(); q++) if (P.scenes[q].id == S.id) at = q;
                if (at + 1 < P.scenes.size()) { pendingScene = P.scenes[at + 1].name; sound::play("vida"); }
                else state = State::Won;
            } else if (k == Kind::Prop && o.art == "bandera") {
                state = State::Won;
            } else if (o.npc && fresh) {
                bool hasTouch = false;
                for (const Script& s : o.a->scripts) if (s.event == "touch") hasTouch = true;
                if (!hasTouch && T > o.sayUntil) { o.say = "¡Hola!"; o.sayUntil = T + 1.5; }
            }
        }
    }
    // balas contra enemigos
    for (int i = 0; i < (int)E.size(); i++) {
        if (!E[i].alive || !E[i].projectile || !E[i].fromPlayer) continue;
        for (int j = 0; j < (int)E.size(); j++)
            if (E[j].alive && E[j].enemy && overlap(E[i], E[j])) {
                burst(E[j].pos + V3(0, 0.4f, 0), hex(0xFF9A3C), 26, 5.f);
                sound::play("explosion");
                damageEnt(j, std::max(1.f, E[i].a->damage), norm(E[i].vel) * 7.f + V3(0, 3, 0));
                kill(i);
                break;
            }
    }
    for (Ent& e : spawnQueue) E.push_back(e);
    spawnQueue.clear();
}

void placeCamera(float W, float H) {
    if (playerIdx < 0) {
        V3 c(0, 1, 0); int n = 0;
        for (const auto& [cell, t] : S.blocks) { c += V3((float)cell.x, (float)cell.y, (float)cell.z); n++; }
        if (n) c = c * (1.f / n);
        cam.target = c; cam.dist = 22; cam.yaw = -0.6f; cam.pitch = 0.6f;
        return;
    }
    const Ent& p = E[playerIdx];
    (void)W; (void)H;
    if (S.mode == "primera") {
        cam.yaw = fpsYaw; cam.pitch = fpsPitch; cam.dist = 0.05f; cam.fov = 1.15f;
        const float cp = std::cos(fpsPitch);
        const V3 d(std::sin(fpsYaw) * cp, std::sin(fpsPitch), std::cos(fpsYaw) * cp);
        cam.target = p.pos + V3(0, p.size * 0.82f, 0) - d * 0.05f;
    } else {
        const V3 want = p.pos + V3(0, 1.2f, 0);
        cam.target = cam.target + (want - cam.target) * 0.15f;
        cam.fov = 0.9f;
        if (S.mode == "rpg") { cam.yaw = 0; cam.pitch = 0.95f; cam.dist = 15; }
        else { cam.yaw = -0.3f; cam.pitch = 0.28f; cam.dist = P.cfg.camDist; }
        if (S.mode == "rpg") cam.dist = P.cfg.camDist * 1.25f;
    }
    if (T < shakeUntil) {
        const float k = (float)(shakeUntil - T) * 0.6f;
        cam.target += V3(std::sin((float)T * 61.f) * k, std::cos((float)T * 47.f) * k, 0);
    }
}

void outlinedText(float x, float y, const std::string& s, Col c, gfx::FontSize f) {
    for (int dx = -2; dx <= 2; dx += 2)
        for (int dy = -2; dy <= 2; dy += 2)
            if (dx || dy) gfx::text(x + dx, y + dy, s, Col(0, 0, 0, c.a), f, true);
    gfx::text(x, y, s, c, f, true);
}

}  // namespace

// ---------- UI del juego ----------
std::string game::fillText(const std::string& text, const std::map<std::string, double>& v) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '{') {
            const size_t e = text.find('}', i);
            if (e != std::string::npos) {
                const std::string name = trim(text.substr(i + 1, e - i - 1));
                auto it = v.find(name);
                out += it != v.end() ? fmtNum(it->second) : "?";
                i = e;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

void game::hudItemBox(const HudItem& h, const std::string& text, float ox, float oy, float W, float H, float& x, float& y, float& w, float& hh) {
    x = ox + h.fx * W; y = oy + h.fy * H;
    w = (h.art.empty() ? 0 : 46) + gfx::textWidth(text, gfx::S24, true) + 24;
    hh = 52;
}

void game::drawHudItem(const HudItem& h, const std::string& text, float ox, float oy, float W, float H, bool highlight) {
    float x, y, w, hh;
    hudItemBox(h, text, ox, oy, W, H, x, y, w, hh);
    gfx::rect(x, y, w, hh, Col(0, 0, 0, 0.32f), 16, highlight ? 3.f : 0.f, blue());
    float tx = x + 12;
    if (!h.art.empty()) { gfx::art(gfx::artIndex(h.art), x + 8, y + 6, 40, 40); tx = x + 54; }
    outlinedText(tx, y + (hh - gfx::lineHeight(gfx::S24)) * 0.5f, text, Col(1, 1, 1), gfx::S24);
}

// ---------- empezar y cada cuadro ----------
void game::setStandalone(bool on) { standalone = on; }

void game::start(const Project& p, const std::string& sceneId) {
    P = p;
    SPEED = P.cfg.speed; JUMP = P.cfg.jump; GRAV = P.cfg.gravity;
    shakeUntil = 0;
    timeScale = 1;
    pendingMsgs.clear();
    plat::stopMusic();
    paused = false;
    vars.clear();
    for (const Var& v : P.vars) vars[v.name] = v.value;
    firstScene = sceneId;
    T = 0;
    lastNow = plat::now();
    prevKeys.clear();
    for (int k : WATCH) prevKeys[k] = plat::keyDown(k);   // la tecla con que se entró no cuenta
    loadScene(sceneId);
    if (playerIdx >= 0) cam.target = E[playerIdx].pos + V3(0, 1.2f, 0);
}

bool game::frame(float W, float H, const ui::Input& in) {
    const double now = plat::now();
    const float dt = (float)std::clamp(now - lastNow, 0.0, 0.05);
    lastNow = now;
    if (in.keyPressed == plat::KEY_ESCAPE) {
        if (!standalone) return false;
        if (state == State::Playing) paused = !paused;
    }

    // mirar con el mouse en primera persona (arrastrando) y con las flechas no hace falta: A/D caminan de lado
    if (S.mode == "primera") {
        if ((in.pressed[2] || in.pressed[1]) && in.my > 70) { looking = true; lookX = in.mx; lookY = in.my; }
        if (looking) {
            if (!(in.down[2] || in.down[1])) looking = false;
            else {
                fpsYaw -= (in.mx - lookX) * 0.006f;
                fpsPitch = std::clamp(fpsPitch + (in.my - lookY) * 0.005f, -1.35f, 1.35f);
                lookX = in.mx; lookY = in.my;
            }
        }
        if (plat::keyDown('Q')) fpsYaw += 2.2f * dt;
        if (plat::keyDown('E')) fpsYaw -= 2.2f * dt;
    }

    // para las pruebas: el jugador cae como ragdoll al medio segundo
    static const bool testRag = std::getenv("FORJA_RAGDOLL") != nullptr;
    if (testRag && T > 0.5 && playerIdx >= 0 && E[playerIdx].visible && E[playerIdx].alive) {
        if (makeRagdoll(playerIdx, V3(3, 5, 1))) E[playerIdx].alive = false;
    }
    const State before = state;
    if (state == State::Playing && !paused) update(dt, in);
    if (state != before) {
        sound::play(state == State::Won ? "ganar" : "perder");
        if (state == State::Lost && playerIdx >= 0 && E[playerIdx].visible) makeRagdoll(playerIdx, V3(0, 4, 0) - E[playerIdx].face * 2.f);
        if (state == State::Won && playerIdx >= 0)
            for (const char* c : {"amarillo", "rojo", "azul", "verde", "morado"}) burst(E[playerIdx].pos + V3(0, 1.5f, 0), colorNamed(c), 14, 6.f, 0.18f);
    }
    // las partículas y los ragdolls siguen aunque el juego termine
    if (!paused && state != State::Playing) PW.step(dt);
    if (!paused) {
        for (Part& q : parts) { q.life -= dt; q.v.y -= 9.f * dt; q.p += q.v * dt; }
        parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Part& q) { return q.life <= 0; }), parts.end());
    }
    if (!pendingScene.empty()) {
        for (const Scene& s : P.scenes) if (s.name == pendingScene) { loadScene(s.id); break; }
        pendingScene.clear();
    }
    placeCamera(W, H);

    // dibujar: el mundo con las cosas vivas
    S.objects.clear();
    for (int i = 0; i < (int)E.size(); i++) {
        const Ent& e = E[i];
        if (!e.alive || !e.visible) continue;
        if (e.player && S.mode == "primera") continue;
        if (T < e.hurtUntil && std::fmod(T, 0.2) < 0.1) continue;   // parpadea al recibir daño
        Object o;
        o.asset = e.asset; o.pos = e.pos; o.art = e.art; o.size = e.size;
        if (e.body >= 0 && e.body < (int)PW.B.size()) {
            // cajas (y modelos con física) giran de verdad; la pelota de dibujo se ve igual desde todos lados
            if (PW.B[e.body].type == phys::Type::Box || !e.a->model.empty()) { o.hasXform = true; o.xform = PW.xform(e.body) * translate(V3(0, -e.size * 0.5f, 0)); }
            S.objects.push_back(o);
            continue;
        }
        if (e.a && !e.a->model.empty()) {
            // tu modelo: mira hacia donde camina y elige su animación (caminar, saltar, quieto)
            o.rotY = std::atan2(e.face.x, e.face.z);
            const model::Model& m = model::get(P.modelPath(*e.a));
            int an = -1;
            if (!e.forceAnim.empty()) an = model::findAnim(m, e.forceAnim);
            else {
                const bool moving = std::fabs(e.vel.x) + std::fabs(e.vel.z) > 0.3f;
                const bool air = !e.ground && !e.fly && !e.still && std::fabs(e.vel.y) > 1.f;
                if (e.swim) an = model::findAnim(m, "nadar");
                if (an < 0 && e.swim) an = model::findAnim(m, "swim");
                if (an < 0 && air) { an = model::findAnim(m, "saltar"); if (an < 0) an = model::findAnim(m, "jump"); }
                if (an < 0 && moving) for (const char* n : {"caminar", "walk", "correr", "run"}) if ((an = model::findAnim(m, n)) >= 0) break;
                if (an < 0) for (const char* n : {"quieto", "idle"}) if ((an = model::findAnim(m, n)) >= 0) break;
                if (an < 0 && !m.anims.empty() && moving) an = 0;
            }
            // pasar suave de una animación a otra (0,2 s)
            Ent& me = E[i];
            if (an != me.anim) {
                me.prevAnim = me.anim; me.prevStart = me.animStart;
                me.anim = an; me.animStart = T; me.fadeStart = T;
            }
            o.anim = me.anim; o.animTime = (float)(T - me.animStart);
            o.anim2 = me.prevAnim; o.animTime2 = (float)(T - me.prevStart);
            o.blend = (float)std::max(0.0, 1.0 - (T - me.fadeStart) / 0.2);
        }
        S.objects.push_back(o);
    }
    for (Rag& r : rags) {
        if (r.body < 0 || r.body >= (int)PW.B.size() || !PW.B[r.body].alive) continue;
        Object o;
        o.asset = r.asset; o.size = r.size;
        if (r.box) { o.hasXform = true; o.xform = PW.xform(r.body) * translate(V3(0, -r.size * 0.5f, 0)); }
        else { ragSkin(r); o.nodeSkin = &r.skin; }
        S.objects.push_back(o);
    }
    drawnParts.clear();
    for (const Part& q : parts) drawnParts.push_back({q.p, q.size * std::min(1.f, q.life / q.max * 1.5f), q.c.r, q.c.g, q.c.b, std::min(1.f, q.life / q.max * 2.f)});
    world::setParticles(&drawnParts);
    world::draw(P, S, cam, 0, 0, (int)W, (int)H, gfx::viewH(), nullptr, "", false, -1);
    world::setParticles(nullptr);

    // globos de "Decir"
    const M4 vp = cam.proj(W / H) * cam.view();
    const V3 eye = cam.eye(), look = norm(cam.target - eye);
    for (const Ent& e : E) {
        if (!e.alive || e.say.empty() || T > e.sayUntil) continue;
        const V3 head = e.pos + V3(0, e.size + 0.25f, 0);
        if (dot(head - eye, look) < 0.2f) continue;
        const V3 n = mulPoint(vp, head);
        const float sx = (n.x * 0.5f + 0.5f) * W, sy = (0.5f - n.y * 0.5f) * H;
        const float tw = gfx::textWidth(e.say, gfx::S16, true) + 28;
        gfx::rect(sx - tw * 0.5f, sy - 46, tw, 38, Col(1, 1, 1), 14, 2.5f, black());
        gfx::rect(sx - 6, sy - 12, 12, 8, Col(1, 1, 1));
        gfx::text(sx - tw * 0.5f + 14, sy - 46 + (38 - gfx::lineHeight(gfx::S16)) * 0.5f, e.say, black(), gfx::S16, true);
    }
    // mira al centro en primera persona
    if (S.mode == "primera") {
        gfx::rect(W * 0.5f - 2, H * 0.5f - 10, 4, 20, Col(1, 1, 1, 0.85f), 2);
        gfx::rect(W * 0.5f - 10, H * 0.5f - 2, 20, 4, Col(1, 1, 1, 0.85f), 2);
    }

    // la UI del juego
    for (const HudItem& h : P.hud) drawHudItem(h, fillText(h.text, vars), 0, 0, W, H);
    if (!msg.empty() && T < msgUntil) {
        const float tw = gfx::textWidth(msg, gfx::S32, true) + 60;
        gfx::rect((W - tw) * 0.5f, H * 0.18f + 4, tw, 70, Col(0, 0, 0, 0.45f), 18);
        gfx::rect((W - tw) * 0.5f, H * 0.18f, tw, 70, mint(), 18, 3, black());
        gfx::textCentered(W * 0.5f, H * 0.18f + 35, msg, black(), gfx::S32, true);
    }

    // barra de arriba: salir y ayuda
    bool keep = true;
    if (standalone) {
        if (ui::button(W - 128, 12, 116, 46, "Pausa", mint(), black(), "", gfx::S16, true) && state == State::Playing) paused = true;
    } else if (ui::button(W - 128, 12, 116, 46, "Salir", red(), black(), "i_back", gfx::S16, true)) keep = false;
    const char* help = S.mode == "primera" ? (standalone ? "WASD: caminar · Clic derecho arrastrando: mirar · Espacio: saltar · Clic: disparar · Esc: pausa"
                                                         : "WASD: caminar · Clic derecho arrastrando: mirar · Espacio: saltar · Clic: disparar · Esc: salir")
                     : (standalone ? "Flechas o WASD: caminar · Espacio: saltar · X: disparar · Esc: pausa" : "Flechas o WASD: caminar · Espacio: saltar · X: disparar · Esc: salir");
    const float hw = gfx::textWidth(help, gfx::S14) + 30;
    if (P.cfg.help && T < 12) {   // la ayuda se ve al empezar y después se va
        const float a = (float)std::min(1.0, (12 - T) / 1.5);
        gfx::rect((W - hw) * 0.5f, H - 46, hw, 34, Col(0, 0, 0, 0.45f * a), 17);
        gfx::text((W - hw) * 0.5f + 15, H - 46 + (34 - gfx::lineHeight(gfx::S14)) * 0.5f, help, Col(1, 1, 1, 0.9f * a), gfx::S14);
    }

    // ganaste / perdiste
    if (state != State::Playing) {
        gfx::rect(0, 0, W, H, Col(0, 0, 0, 0.5f));
        const float cw = 440, ch = 250, cx = (W - cw) * 0.5f, cy = (H - ch) * 0.5f;
        gfx::shadowRect(cx, cy, cw, ch, 22, 6);
        gfx::rect(cx, cy, cw, ch, sheet(), 22, 3, black());
        const bool won = state == State::Won;
        gfx::art(gfx::artIndex(won ? "bandera" : "corazon"), cx + cw * 0.5f - 28, cy + 22, 56, 56);
        gfx::textCentered(cx + cw * 0.5f, cy + 108, won ? "¡Ganaste!" : "Perdiste", won ? mint() : red(), gfx::S32, true);
        if (ui::button(cx + 24, cy + ch - 74, 190, 50, "Jugar otra vez", mint(), black(), "i_undo", gfx::S16, true)) {
            vars.clear();
            for (const Var& v : P.vars) vars[v.name] = v.value;
            loadScene(firstScene);
        }
        if (ui::button(cx + cw - 214, cy + ch - 74, 190, 50, standalone ? "Salir del juego" : "Volver al editor", blue(), Col(1, 1, 1), "", gfx::S16, true)) keep = false;
    } else if (paused) {
        gfx::rect(0, 0, W, H, Col(0, 0, 0, 0.5f));
        const float cw = 380, ch = 250, cx = (W - cw) * 0.5f, cy = (H - ch) * 0.5f;
        gfx::shadowRect(cx, cy, cw, ch, 22, 6);
        gfx::rect(cx, cy, cw, ch, sheet(), 22, 3, black());
        gfx::textCentered(cx + cw * 0.5f, cy + 46, P.name, txt(), gfx::S32, true);
        if (ui::button(cx + 30, cy + 90, cw - 60, 50, "Seguir jugando", mint(), black(), "i_play", gfx::S16, true)) paused = false;
        if (ui::button(cx + 30, cy + 160, cw - 60, 50, "Salir del juego", red(), black(), "i_close", gfx::S16, true)) keep = false;
    }
    return keep;
}
