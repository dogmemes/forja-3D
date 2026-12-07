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

struct Asset {
    std::string id, name, art;         // art = nombre del dibujo (pasto, heroe...)
    Kind kind = Kind::Tile;
    std::string team;                  // actores: jugador, enemigo, npc
    float size = 1.0f;                 // alto en bloques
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
};

struct Scene {
    std::string id, name;
    std::string mode = "plataformas";  // plataformas, primera, rpg
    unsigned sky = 0x66CBEE;
    std::map<Cell, std::string> blocks;   // celda -> id del tile
    std::vector<Object> objects;
};

struct Project {
    std::string id, name, dir, cover, templateId;
    std::vector<Asset> assets;
    std::vector<Scene> scenes;
    std::string startScene;
    long long updated = 0;

    const Asset* asset(const std::string& id) const;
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
