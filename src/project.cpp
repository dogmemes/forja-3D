// Forja 3D — ver project.h
#include "project.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include "plat.h"

#ifdef _WIN32
static const char SEP = '\\';
#else
static const char SEP = '/';
#endif

const char* kindName(Kind k) {
    switch (k) {
        case Kind::Tile: return "Tile"; case Kind::Deco: return "Deco"; case Kind::Actor: return "Actor";
        case Kind::Prop: return "Prop"; case Kind::Item: return "Item"; case Kind::Weapon: return "Weapon";
    }
    return "Tile";
}
const char* kindKey(Kind k) {
    switch (k) {
        case Kind::Tile: return "tile"; case Kind::Deco: return "deco"; case Kind::Actor: return "actor";
        case Kind::Prop: return "prop"; case Kind::Item: return "item"; case Kind::Weapon: return "weapon";
    }
    return "tile";
}
Kind kindFromKey(const std::string& k) {
    if (k == "deco") return Kind::Deco;
    if (k == "actor") return Kind::Actor;
    if (k == "prop") return Kind::Prop;
    if (k == "item") return Kind::Item;
    if (k == "weapon") return Kind::Weapon;
    return Kind::Tile;
}

std::string newId() {
    static std::mt19937_64 rng((unsigned long long)std::chrono::steady_clock::now().time_since_epoch().count());
    char b[17];
    std::snprintf(b, sizeof b, "%016llx", (unsigned long long)rng());
    return std::string(b, 10);
}

const Asset* Project::asset(const std::string& id) const {
    for (const Asset& a : assets) if (a.id == id) return &a;
    return nullptr;
}
Asset* Project::assetMut(const std::string& id) {
    for (Asset& a : assets) if (a.id == id) return &a;
    return nullptr;
}
std::string Project::modelPath(const Asset& a) const {
    if (a.model.empty()) return "";
    return (dir.empty() ? std::string(".") : dir) + "/" + a.model;
}

std::string Project::filePath(const std::string& rel) const {
    if (rel.empty()) return "";
    return (dir.empty() ? std::string(".") : dir) + "/" + rel;
}

Var* Project::var(const std::string& name) {
    for (Var& v : vars) if (v.name == name) return &v;
    return nullptr;
}

static void defaultAssets(Project& p);

static Json blockJson(const Block& b) {
    Json o = Json::object();
    o["op"] = b.op;
    Json a = Json::array();
    for (auto& s : b.args) a.push(s);
    o["args"] = a;
    if (!b.kids.empty()) { Json k = Json::array(); for (auto& c : b.kids) k.push(blockJson(c)); o["kids"] = k; }
    if (!b.kids2.empty()) { Json k = Json::array(); for (auto& c : b.kids2) k.push(blockJson(c)); o["kids2"] = k; }
    return o;
}
static Block blockFrom(const Json& o) {
    Block b;
    b.op = o["op"].str();
    for (size_t i = 0; i < o["args"].size(); i++) b.args.push_back(o["args"][i].str());
    for (size_t i = 0; i < o["kids"].size(); i++) b.kids.push_back(blockFrom(o["kids"][i]));
    for (size_t i = 0; i < o["kids2"].size(); i++) b.kids2.push_back(blockFrom(o["kids2"][i]));
    return b;
}
static void defaultData(Project& p) {
    p.vars = {{"monedas", 0}, {"vidas", 3}, {"puntos", 0}};
    HudItem a; a.art = "corazon"; a.text = "{vidas}"; a.fx = 0.02f; a.fy = 0.03f;
    HudItem b; b.art = "moneda"; b.text = "{monedas}"; b.fx = 0.02f; b.fy = 0.13f;
    p.hud = {a, b};
}

Scene* Project::scene(const std::string& id) {
    for (Scene& s : scenes) if (s.id == id) return &s;
    return scenes.empty() ? nullptr : &scenes[0];
}

Json Project::toJson() const {
    Json j = Json::object();
    j["formato"] = "forja3d";
    j["version"] = 1;
    j["id"] = id; j["name"] = name; j["template"] = templateId; j["start"] = startScene;
    j["updated"] = (double)updated;
    Json as = Json::array();
    for (const Asset& a : assets) {
        Json o = Json::object();
        o["id"] = a.id; o["name"] = a.name; o["kind"] = kindKey(a.kind); o["art"] = a.art;
        if (!a.team.empty()) o["team"] = a.team;
        o["size"] = a.size;
        if (!a.model.empty()) o["model"] = a.model;
        if (a.light > 0) o["light"] = a.light;
        if (!a.texture.empty()) o["tex"] = a.texture;
        if (!a.physics.empty()) o["fisica"] = a.physics;
        if (a.hp != 1) o["vida"] = a.hp;
        if (a.damage != 1) o["dano"] = a.damage;
        if (a.speed != 0) o["velocidad"] = a.speed;
        if (!a.collide.empty()) o["colision"] = a.collide;
        if (!a.deathSound.empty()) o["sonidoMuerte"] = a.deathSound;
        if (!a.textureTop.empty()) o["texTop"] = a.textureTop;
        if (!a.textureBottom.empty()) o["texBottom"] = a.textureBottom;
        if (!a.scripts.empty()) {
            Json sc = Json::array();
            for (const Script& q : a.scripts) {
                Json so = Json::object();
                so["event"] = q.event;
                Json ar = Json::array(); for (auto& x : q.args) ar.push(x);
                so["args"] = ar; so["x"] = q.x; so["y"] = q.y;
                Json bd = Json::array(); for (auto& b : q.body) bd.push(blockJson(b));
                so["body"] = bd;
                sc.push(so);
            }
            o["scripts"] = sc;
        }
        as.push(o);
    }
    j["assets"] = as;
    Json vs = Json::array();
    for (const Var& v : vars) { Json o = Json::object(); o["name"] = v.name; o["value"] = v.value; vs.push(o); }
    j["vars"] = vs;
    Json hs = Json::array();
    for (const HudItem& h : hud) { Json o = Json::object(); o["art"] = h.art; o["text"] = h.text; o["x"] = h.fx; o["y"] = h.fy; hs.push(o); }
    j["hud"] = hs;
    Json g = Json::object();
    g["speed"] = cfg.speed; g["jump"] = cfg.jump; g["gravity"] = cfg.gravity; g["cam"] = cfg.camDist; g["help"] = cfg.help;
    j["juego"] = g;
    Json snd = Json::array();
    for (auto& x : sounds) snd.push(x);
    j["sonidos"] = snd;
    Json ss = Json::array();
    for (const Scene& s : scenes) {
        Json o = Json::object();
        o["id"] = s.id; o["name"] = s.name; o["mode"] = s.mode; o["sky"] = (double)s.sky; o["light"] = s.light; o["shadows"] = s.shadows;
        // bloques: lista compacta [x, y, z, índice del tile]
        std::vector<std::string> ids;
        Json bl = Json::array();
        for (const auto& [c, t] : s.blocks) {
            auto it = std::find(ids.begin(), ids.end(), t);
            int k = (int)(it - ids.begin());
            if (it == ids.end()) ids.push_back(t);
            bl.push(c.x); bl.push(c.y); bl.push(c.z); bl.push(k);
        }
        Json pal = Json::array();
        for (auto& t : ids) pal.push(t);
        o["palette"] = pal;
        o["blocks"] = bl;
        Json obs = Json::array();
        for (const Object& ob : s.objects) {
            Json q = Json::object();
            q["id"] = ob.id; q["asset"] = ob.asset; q["x"] = ob.pos.x; q["y"] = ob.pos.y; q["z"] = ob.pos.z; q["rot"] = ob.rotY;
            if (ob.scale != 1) q["scale"] = ob.scale;
            obs.push(q);
        }
        o["objects"] = obs;
        ss.push(o);
    }
    j["scenes"] = ss;
    return j;
}

Project Project::fromJson(const Json& j) {
    Project p;
    p.id = j["id"].str(newId()); p.name = j["name"].str("Mi juego"); p.templateId = j["template"].str();
    p.startScene = j["start"].str(); p.updated = (long long)j["updated"].num();
    for (size_t i = 0; i < j["assets"].size(); i++) {
        const Json& o = j["assets"][i];
        Asset a;
        a.id = o["id"].str(); a.name = o["name"].str(); a.kind = kindFromKey(o["kind"].str()); a.art = o["art"].str();
        a.team = o["team"].str(); a.size = (float)o["size"].num(1);
        a.model = o["model"].str(); a.light = (float)o["light"].num(0);
        a.physics = o["fisica"].str();
        a.hp = (float)o["vida"].num(1); a.damage = (float)o["dano"].num(1); a.speed = (float)o["velocidad"].num(0);
        a.collide = o["colision"].str(); a.deathSound = o["sonidoMuerte"].str();
        a.texture = o["tex"].str(); a.textureTop = o["texTop"].str(); a.textureBottom = o["texBottom"].str();
        for (size_t k = 0; k < o["scripts"].size(); k++) {
            const Json& so = o["scripts"][k];
            Script q;
            q.event = so["event"].str("start");
            for (size_t m = 0; m < so["args"].size(); m++) q.args.push_back(so["args"][m].str());
            q.x = (float)so["x"].num(40); q.y = (float)so["y"].num(40);
            for (size_t m = 0; m < so["body"].size(); m++) q.body.push_back(blockFrom(so["body"][m]));
            a.scripts.push_back(q);
        }
        p.assets.push_back(a);
    }
    {   // recursos nuevos de fábrica que no tenían los proyectos viejos
        Project t;
        defaultAssets(t);
        for (const Asset& a : t.assets)
            if ((a.id == "agua" || a.id == "arena" || a.id == "piedra" || a.id == "antorcha" || a.id == "puerta" || a.id == "resorte" || a.id == "pinchos" || a.id == "caja" || a.id == "pelota") && !p.asset(a.id)) p.assets.push_back(a);
    }
    {
        const Json& g = j["juego"];
        p.cfg.speed = (float)g["speed"].num(5.5); p.cfg.jump = (float)g["jump"].num(13.5); p.cfg.gravity = (float)g["gravity"].num(32);
        p.cfg.camDist = (float)g["cam"].num(12); p.cfg.help = g["help"].boolean(true);
    }
    for (size_t i = 0; i < j["sonidos"].size(); i++) p.sounds.push_back(j["sonidos"][i].str());
    if (!j.has("vars")) defaultData(p);   // proyectos de antes de la etapa 3
    else {
        for (size_t i = 0; i < j["vars"].size(); i++) p.vars.push_back({j["vars"][i]["name"].str(), j["vars"][i]["value"].num()});
        for (size_t i = 0; i < j["hud"].size(); i++) {
            const Json& o = j["hud"][i];
            HudItem h; h.art = o["art"].str(); h.text = o["text"].str(); h.fx = (float)o["x"].num(0.02); h.fy = (float)o["y"].num(0.03);
            p.hud.push_back(h);
        }
    }
    for (size_t i = 0; i < j["scenes"].size(); i++) {
        const Json& o = j["scenes"][i];
        Scene s;
        s.id = o["id"].str(newId()); s.name = o["name"].str("Escena"); s.mode = o["mode"].str("plataformas");
        s.sky = (unsigned)o["sky"].num(0x66CBEE);
        s.light = o["light"].str("dia"); s.shadows = o["shadows"].boolean(true);
        const Json& pal = o["palette"];
        const Json& bl = o["blocks"];
        for (size_t k = 0; k + 3 < bl.size(); k += 4) {
            const int t = bl[k + 3].integer();
            if (t >= 0 && (size_t)t < pal.size()) s.blocks[{bl[k].integer(), bl[k + 1].integer(), bl[k + 2].integer()}] = pal[t].str();
        }
        for (size_t k = 0; k < o["objects"].size(); k++) {
            const Json& q = o["objects"][k];
            Object ob;
            ob.id = q["id"].str(newId()); ob.asset = q["asset"].str();
            ob.pos = V3((float)q["x"].num(), (float)q["y"].num(), (float)q["z"].num()); ob.rotY = (float)q["rot"].num();
            ob.scale = (float)q["scale"].num(1);
            s.objects.push_back(ob);
        }
        p.scenes.push_back(s);
    }
    if (p.startScene.empty() && !p.scenes.empty()) p.startScene = p.scenes[0].id;
    return p;
}

// ---------------- plantillas ----------------
static void defaultAssets(Project& p) {
    auto add = [&](const char* id, const char* name, Kind k, const char* art, const char* team = "", float size = 1) {
        Asset a; a.id = id; a.name = name; a.kind = k; a.art = art; a.team = team; a.size = size;
        p.assets.push_back(a);
    };
    add("pasto", "Pasto", Kind::Tile, "pasto");
    add("tierra", "Tierra", Kind::Tile, "tierra");
    add("ladrillo", "Ladrillo", Kind::Tile, "ladrillo");
    add("arbusto", "Arbusto", Kind::Deco, "arbusto");
    add("nube", "Nube", Kind::Deco, "nube", "", 1.5f);
    add("heroe", "Héroe", Kind::Actor, "heroe", "jugador");
    add("slime", "Slime", Kind::Actor, "slime", "enemigo");
    add("murcielago", "Murciélago", Kind::Actor, "murcielago", "enemigo");
    add("aldeano", "Aldeano", Kind::Actor, "aldeano", "npc");
    add("moneda", "Moneda", Kind::Item, "moneda");
    add("corazon", "Corazón", Kind::Item, "corazon");
    add("bandera", "Bandera", Kind::Prop, "bandera");
    add("bola_fuego", "Bola de fuego", Kind::Weapon, "bola_fuego");
    add("agua", "Agua", Kind::Tile, "agua");
    add("arena", "Arena", Kind::Tile, "arena");
    add("piedra", "Piedra", Kind::Tile, "piedra");
    add("antorcha", "Antorcha", Kind::Deco, "antorcha");
    p.assets.back().light = 6;
    add("puerta", "Puerta", Kind::Prop, "puerta", "", 1.6f);
    add("resorte", "Resorte", Kind::Prop, "resorte");
    add("pinchos", "Pinchos", Kind::Prop, "pinchos");
    add("caja", "Caja", Kind::Prop, "caja", "", 0.9f);
    p.assets.back().physics = "caja";
    add("pelota", "Pelota", Kind::Prop, "pelota", "", 0.8f);
    p.assets.back().physics = "pelota";
}

static void obj(Scene& s, const char* asset, float x, float y, float z) {
    Object o; o.id = newId(); o.asset = asset; o.pos = V3(x + 0.5f, y, z + 0.5f);
    s.objects.push_back(o);
}

Project makeTemplate(const std::string& templateId, const std::string& version, const std::string& name) {
    Project p;
    p.id = newId(); p.name = name; p.templateId = templateId + "/" + version;
    defaultAssets(p);
    defaultData(p);
    if (version == "ejemplo") {
        // unos bloques de ejemplo para ver cómo funciona
        auto blk = [](const char* op, std::vector<std::string> args) { Block b; b.op = op; b.args = args; return b; };
        Script hi; hi.event = "touch"; hi.args = {"jugador"};
        hi.body = {blk("say", {"¡Hola, aventurero!", "2"})};
        p.assetMut("aldeano")->scripts.push_back(hi);
        Script st; st.event = "start";
        st.body = {blk("message", {templateId == "plataformas" ? "¡Llega a la bandera!" : "¡Junta todas las monedas!"})};
        p.assetMut("heroe")->scripts.push_back(st);
        Script bat; bat.event = "every"; bat.args = {"2"};
        bat.body = {blk("jump", {"6"})};
        p.assetMut("slime")->scripts.push_back(bat);
    }
    Scene s;
    s.id = newId();
    const bool sample = version == "ejemplo";
    if (templateId == "primera") {
        s.name = sample ? "Pueblo" : "Escena 1"; s.mode = "primera"; s.sky = 0x8FD3F4;
        for (int x = -12; x < 12; x++) for (int z = -12; z < 12; z++) s.blocks[{x, 0, z}] = "pasto";
        if (sample) {
            for (int x = -4; x <= 4; x++) for (int y = 1; y <= 3; y++) { if (x != 0 || y > 2) { s.blocks[{x, y, -6}] = "ladrillo"; } }
            for (int z = -6; z <= -2; z++) for (int y = 1; y <= 3; y++) { s.blocks[{-4, y, z}] = "ladrillo"; s.blocks[{4, y, z}] = "ladrillo"; }
            obj(s, "heroe", 0, 1, 4); obj(s, "aldeano", 2, 1, -4); obj(s, "slime", -7, 1, 6); obj(s, "slime", 8, 1, -9);
            for (int i = 0; i < 5; i++) obj(s, "moneda", -6.f + i * 3, 1, 8);
            obj(s, "arbusto", -9, 1, -2); obj(s, "arbusto", 9, 1, 3); obj(s, "arbusto", 6, 1, 9);
        } else obj(s, "heroe", 0, 1, 0);
    } else if (templateId == "rpg") {
        s.name = sample ? "Aldea" : "Escena 1"; s.mode = "rpg"; s.sky = 0x6CC24A;
        for (int x = -10; x < 10; x++) for (int z = -8; z < 8; z++) s.blocks[{x, 0, z}] = "pasto";
        if (sample) {
            for (int x = -10; x < 10; x++) { s.blocks[{x, 1, -8}] = "ladrillo"; s.blocks[{x, 1, 7}] = "ladrillo"; }
            for (int z = -8; z < 8; z++) { s.blocks[{-10, 1, z}] = "ladrillo"; s.blocks[{9, 1, z}] = "ladrillo"; }
            for (int x = 2; x < 7; x++) s.blocks[{x, 1, 1}] = "tierra";
            obj(s, "heroe", -2, 1, 0); obj(s, "aldeano", -5, 1, -4); obj(s, "slime", 5, 1, -5); obj(s, "murcielago", 6, 2, 4);
            for (int i = 0; i < 4; i++) obj(s, "moneda", 2.f + i, 2, 1);
            obj(s, "corazon", -7, 1, 5); obj(s, "bandera", 7, 1, 5);
        } else obj(s, "heroe", 0, 1, 0);
    } else {   // plataformas
        s.name = sample ? "Nivel 1" : "Escena 1"; s.mode = "plataformas"; s.sky = 0x66CBEE;
        const int L = sample ? 40 : 16;
        for (int x = 0; x < L; x++)
            for (int z = -2; z <= 2; z++) {
                if (sample && (x == 14 || x == 15 || x == 27)) continue;   // huecos para saltar
                s.blocks[{x, 0, z}] = "pasto";
                s.blocks[{x, -1, z}] = "tierra";
            }
        if (sample) {
            for (int x = 8; x <= 11; x++) s.blocks[{x, 3, 0}] = "ladrillo";
            for (int x = 19; x <= 22; x++) s.blocks[{x, 4, 0}] = "ladrillo";
            for (int y = 1; y <= 2; y++) s.blocks[{31, y, 0}] = "ladrillo";
            obj(s, "heroe", 1, 1, 0); obj(s, "slime", 12, 1, 0); obj(s, "slime", 24, 1, 1); obj(s, "murcielago", 20, 6, 0);
            for (int i = 0; i < 4; i++) obj(s, "moneda", 8.f + i, 4, 0);
            for (int i = 0; i < 4; i++) obj(s, "moneda", 19.f + i, 5, 0);
            obj(s, "corazon", 31, 3, 0); obj(s, "bandera", 37, 1, 0);
            obj(s, "resorte", 29, 1, 0); obj(s, "caja", 5, 1, -1); obj(s, "caja", 5, 2, -1); obj(s, "pelota", 8, 1, 1); obj(s, "pinchos", 34, 1, -1); obj(s, "pinchos", 34, 1, 1);
            obj(s, "arbusto", 4, 1, 2); obj(s, "arbusto", 17, 1, -2); obj(s, "arbusto", 33, 1, 2);
            obj(s, "nube", 6, 8, -4); obj(s, "nube", 18, 9, -5); obj(s, "nube", 30, 8, -4);
        } else obj(s, "heroe", 1, 1, 0);
    }
    p.scenes.push_back(s);
    p.startScene = s.id;
    return p;
}

// ---------------- archivos ----------------
std::string projectFile(const std::string& dir) { return dir + SEP + "proyecto.forja3d"; }

static std::string safeName(const std::string& name) {
    std::string out;
    for (char c : name) { if (std::string("<>:\"/\\|?*").find(c) == std::string::npos && (unsigned char)c >= 32) out += c; }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
    return out.empty() ? "Mi juego" : out.substr(0, 60);
}

bool saveProject(Project& p) {
    if (p.dir.empty()) {
        const std::string base = plat::documentsDir();
        std::string d = base + SEP + safeName(p.name);
        for (int n = 2; plat::exists(d); n++) d = base + SEP + safeName(p.name) + " (" + std::to_string(n) + ")";
        p.dir = d;
    }
    plat::makeDirs(p.dir);
    p.updated = (long long)std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    return plat::writeFile(projectFile(p.dir), p.toJson().dump(1));
}

bool loadProject(const std::string& dir, Project& out) {
    std::string text;
    if (!plat::readFile(projectFile(dir), text)) return false;
    bool ok = false;
    Json j = Json::parse(text, &ok);
    if (!ok || j["formato"].str() != "forja3d") return false;
    out = Project::fromJson(j);
    out.dir = dir;
    return true;
}

std::vector<ProjectInfo> listProjects() {
    std::vector<ProjectInfo> out;
    const std::string base = plat::documentsDir();
    for (const std::string& d : plat::listDirs(base)) {
        const std::string dir = base + SEP + d;
        std::string text;
        if (!plat::readFile(projectFile(dir), text)) continue;
        bool ok = false;
        Json j = Json::parse(text, &ok);
        if (!ok) continue;
        ProjectInfo info;
        info.name = j["name"].str(d); info.dir = dir; info.updated = (long long)j["updated"].num();
        info.templateId = j["template"].str();
        info.scenes = (int)j["scenes"].size();
        for (size_t i = 0; i < j["scenes"].size(); i++) info.blocks += (int)j["scenes"][i]["blocks"].size() / 4;
        out.push_back(info);
    }
    std::sort(out.begin(), out.end(), [](const ProjectInfo& a, const ProjectInfo& b) { return a.updated > b.updated; });
    return out;
}
