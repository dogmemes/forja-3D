// Forja 3D — los datos de un juego: recursos (tiles, actores, objetos...), escenas, bloques y objetos.
#pragma once
#include <map>
#include <string>
#include <tuple>
#include <vector>
#include "json.h"
#include "mathx.h"

// las mismas categorías que el panel de Forja 2D
enum class Kind { Tile, Deco, Actor, Prop, Item, Weapon };
const char* kindName(Kind k);          // "Tile", "Deco"...
const char* kindKey(Kind k);           // "tile", "deco"...
Kind kindFromKey(const std::string& k);

// ---------- Bloques de Forja (la programación con bloques) ----------
struct Block {
    std::string op;                    // "walk", "say", "if"... (ver blocks.h)
    std::vector<std::string> args;     // lo escrito en las casillas blancas
    std::vector<Block> kids;           // lo de adentro (Repetir, Si, Por siempre)
    std::vector<Block> kids2;          // lo de "si no" (en Si / si no)
};
struct Script {
    std::string event = "start";       // el bloque amarillo de arriba
    std::vector<std::string> args;
    std::vector<Block> body;
    float x = 40, y = 40;              // dónde está en la hoja de bloques
};

struct Asset {
    std::string id, name, art;         // art = nombre del dibujo (pasto, heroe...)
    Kind kind = Kind::Tile;
    std::string team;                  // actores: jugador, enemigo, npc
    float size = 1.0f;                 // alto en bloques
    std::vector<Script> scripts;       // sus bloques
    std::string model;                 // tu modelo 3D (ruta dentro de la carpeta del proyecto, ej. "modelos/robot.glb")
    float light = 0;                   // da luz alrededor (bloques de radio), como la antorcha
    // tiles con tu propia textura (rutas dentro del proyecto, ej. "texturas/ladrillo.png")
    std::string texture, textureTop, textureBottom;
    std::string physics;               // "", "caja" o "pelota": rueda, se empuja y se apila
    // componentes (como en Unity, pero simples)
    float hp = 1;                      // vida: cuántos golpes aguanta
    float damage = 1;                  // cuánta vida le quita al jugador
    float speed = 0;                   // velocidad propia (0 = la de siempre)
    std::string collide;               // modelos: "" = forma real (Deco/Prop), "caja", "no"
    std::string deathSound;            // sonido al morir
    bool customTile() const { return kind == Kind::Tile && !texture.empty(); }
};

struct Cell {
    int x = 0, y = 0, z = 0;
    bool operator<(const Cell& o) const { return std::tie(x, y, z) < std::tie(o.x, o.y, o.z); }
    bool operator==(const Cell& o) const { return x == o.x && y == o.y && z == o.z; }
};

struct Object {
    std::string id, asset;
    V3 pos;                            // los pies (centro abajo)
    float rotY = 0;
    float scale = 1;                   // más grande o más chico que su recurso
    // solo mientras se juega (no se guarda)
    std::string art;                   // dibujo cambiado con "Cambiar dibujo"
    float size = 0;                    // 0 = el del recurso
    float bright = 1;
    int anim = -2;                     // animación del modelo (-2 = la de quieto, -1 = ninguna)
    float animTime = 0;
    int anim2 = -1;                    // la animación de antes (para pasar suave)
    float animTime2 = 0, blend = 0;
    const std::vector<M4>* nodeSkin = nullptr;   // ragdoll: dónde quedó cada hueso (del modelo en reposo al mundo)
    bool hasXform = false;             // física: posición y giro completos (cajas que ruedan)
    M4 xform;
};

// Ajustes del juego (en el tablero): cómo se mueve el jugador y la cámara
struct GameCfg {
    float speed = 5.5f, jump = 13.5f, gravity = 32.f, camDist = 12.f;
    bool help = true;                  // mostrar la ayuda de teclas abajo
};

// Datos: las variables del juego (monedas, vidas...)
struct Var { std::string name; double value = 0; };
// UI: lo que se ve encima del juego (un dibujo y un texto, como "{monedas}")
struct HudItem { std::string art, text; float fx = 0.02f, fy = 0.03f; };

struct Scene {
    std::string id, name;
    std::string mode = "plataformas";  // plataformas, primera, rpg
    unsigned sky = 0x66CBEE;
    std::string light = "dia";         // dia, tarde, noche
    bool shadows = true;
    std::map<Cell, std::string> blocks;   // celda -> id del tile
    std::vector<Object> objects;
};

struct Project {
    std::string id, name, dir, cover, templateId;
    std::vector<Asset> assets;
    std::vector<Scene> scenes;
    std::string startScene;
    std::vector<Var> vars;
    std::vector<HudItem> hud;
    GameCfg cfg;
    std::vector<std::string> sounds;   // tus sonidos y músicas ("sonidos/salto.wav")
    long long updated = 0;

    const Asset* asset(const std::string& id) const;
    Asset* assetMut(const std::string& id);
    Var* var(const std::string& name);
    std::string modelPath(const Asset& a) const;   // ruta completa del modelo (o "")
    std::string filePath(const std::string& rel) const;   // ruta completa de un archivo del proyecto
    Scene* scene(const std::string& id);
    Json toJson() const;
    static Project fromJson(const Json& j);
};

std::string newId();
Project makeTemplate(const std::string& templateId, const std::string& version, const std::string& name);

// lista de proyectos en Documentos/Forja 3D
struct ProjectInfo { std::string name, dir; long long updated = 0; std::string templateId; int scenes = 0, blocks = 0; };
std::vector<ProjectInfo> listProjects();
bool saveProject(Project& p);           // crea la carpeta si hace falta
bool loadProject(const std::string& dir, Project& out);
std::string projectFile(const std::string& dir);
