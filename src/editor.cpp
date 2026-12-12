// Forja 3D — el editor: Proyectos, Nuevo proyecto, Tablero de escenas y el editor de mapas en 3D.
// Copia el estilo y la forma de usar de Forja 2D: botones grandes con borde negro, panel de recursos abajo
// (Tile, Deco, Actor, Prop, Item, Weapon) y los botones del costado (Ajustes, Datos, UI, Guardar, Probar).
#include "editor.h"
#include <algorithm>
#include <cctype>
#include <functional>
#include <cmath>
#include <ctime>
#include "gfx.h"
#include "ui.h"
#include "world.h"
#include "blocks.h"
#include "game.h"
#include "scripteditor.h"
#include "files.h"
#include "model.h"
#include "packager.h"

using namespace theme;

namespace {

enum class Screen { Hub, Board, Map, Script, Play };
int hubPage = 0;                       // 0 proyectos, 1 apariencia, 2 créditos
// ajustes de Forja 3D (Documentos/Forja 3D/ajustes.json)
float uiScaleVal = 1.f;
bool invertOrbit = false;
void loadSettings() {
    std::string t;
    if (!plat::readFile(plat::documentsDir() + "/ajustes.json", t)) return;
    bool ok = false;
    Json j = Json::parse(t, &ok);
    if (!ok) return;
    uiScaleVal = std::clamp((float)j["escala"].num(1), 0.75f, 1.6f);
    invertOrbit = j["invertir"].boolean(false);
}
void saveSettings() {
    Json j = Json::object();
    j["escala"] = uiScaleVal; j["invertir"] = invertOrbit;
    plat::writeFile(plat::documentsDir() + "/ajustes.json", j.dump(1));
}
Screen playBack = Screen::Hub;     // a dónde se vuelve al salir de Probar
Screen screen = Screen::Hub;

// ---------- proyectos ----------
std::vector<Project> hubProjects;      // cargados completos para las miniaturas en 3D
bool hubLoaded = false;
std::string hubQuery;
bool hubCards = false;
Project cur;                           // el proyecto abierto
std::string curScene;
bool dirtyProject = false;

// ---------- nuevo proyecto ----------
bool newOpen = false;
int newTpl = 0, newVer = 0;
std::string newName;
struct Tpl { const char* id; const char* name; const char* tag; const char* desc; std::vector<std::pair<const char*, const char*>> versions; };
const std::vector<Tpl> TEMPLATES = {
    {"plataformas", "Plataformas 3D", "Plataformas", "Corre, salta, junta monedas y llega a la bandera. Con gravedad, enemigos y vida, como un Mario en 3D.",
     {{"ejemplo", "Con nivel de ejemplo"}, {"vacio", "Vacío (solo el suelo)"}}},
    {"primera", "Primera persona", "Primera persona", "La cámara va en los ojos del personaje: caminas con WASD y miras con el mouse. Para aventuras y exploración.",
     {{"ejemplo", "Con pueblo de ejemplo"}, {"vacio", "Vacío"}}},
    {"rpg", "Vista desde arriba", "RPG", "La cámara mira desde arriba y el personaje camina en 4 direcciones. Para RPG, aventuras tipo Zelda o laberintos.",
     {{"ejemplo", "Con aldea de ejemplo"}, {"vacio", "Vacío"}}},
};
std::vector<Project> tplPreviews;      // una por plantilla (versión con ejemplo)

// ---------- editor de mapas ----------
Camera cam;
Kind panelKind = Kind::Tile;
std::string selAsset = "pasto";
enum class Tool { Paint, Hand, Eraser, Select, Fill, Pick } tool = Tool::Paint;
bool filling = false, fillErase = false;
Cell fillA, fillB;
Object clipObj;
bool hasClip = false;
RayHit hoverHit;
bool painting = false;
Cell lastPainted{9999, 9999, 9999};
int lockY = 0;
bool strokeUndo = false;   // el trazo ya guardó su paso de deshacer
float orbitX = 0, orbitY = 0;
bool orbiting = false, panning = false;
int selectedObject = -1;
float panelH = 210;
bool settingsOpen = false, dataOpen = false, hudOpen = false;
int hudDrag = -1;
float hudOffX = 0, hudOffY = 0;
std::map<int, std::string> valueBuf;   // lo escrito en los valores de las variables
struct Snapshot { std::map<Cell, std::string> blocks; std::vector<Object> objects; };
std::vector<Snapshot> undoStack, redoStack;

// ---------- utilidades ----------
std::string fmtDate(long long t) {
    if (!t) return "-";
    std::time_t tt = (std::time_t)t;
    std::tm* tm = std::localtime(&tt);
    char b[64];
    std::strftime(b, sizeof b, "%d/%m/%Y %H:%M", tm);
    return b;
}
Scene* scene() { return cur.scene(curScene); }
const char* modeName(const std::string& m) { return m == "primera" ? "Primera persona" : (m == "rpg" ? "Vista desde arriba" : "Plataformas"); }
const char* modeArt(const std::string& m) { return m == "primera" ? "aldeano" : (m == "rpg" ? "slime" : "heroe"); }

void loadHub() {
    hubProjects.clear();
    for (const ProjectInfo& info : listProjects()) {
        Project p;
        if (loadProject(info.dir, p)) hubProjects.push_back(p);
    }
    hubLoaded = true;
}

void frameScene(const Scene& s) {
    // la cámara mira al centro de los bloques, como al abrir un mapa en Forja 2D
    if (s.blocks.empty()) { cam.target = V3(0, 1, 0); cam.dist = 16; return; }
    V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
    for (const auto& [c, t] : s.blocks) {
        lo = V3(std::min(lo.x, (float)c.x), std::min(lo.y, (float)c.y), std::min(lo.z, (float)c.z));
        hi = V3(std::max(hi.x, (float)c.x + 1), std::max(hi.y, (float)c.y + 1), std::max(hi.z, (float)c.z + 1));
    }
    cam.target = V3((lo.x + hi.x) * 0.5f, hi.y, (lo.z + hi.z) * 0.5f);
    const float ext = std::max(hi.x - lo.x, hi.z - lo.z);
    cam.dist = std::clamp(ext * 0.42f, 8.f, 40.f);
    // en plataformas se empieza mirando donde está el jugador, como en Forja 2D
    if (s.mode == "plataformas")
        for (const Object& o : s.objects)
            if (const Asset* a = cur.asset(o.asset); a && a->team == "jugador") { cam.target = V3(o.pos.x + 7, o.pos.y + 1, o.pos.z); break; }
    cam.yaw = s.mode == "plataformas" ? -0.35f : -0.75f;
    cam.pitch = s.mode == "rpg" ? 0.95f : 0.5f;
}

Camera previewCam(const Scene& s) {
    Camera c;
    if (s.blocks.empty()) return c;
    V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
    for (const auto& [cc, t] : s.blocks) {
        lo = V3(std::min(lo.x, (float)cc.x), std::min(lo.y, (float)cc.y), std::min(lo.z, (float)cc.z));
        hi = V3(std::max(hi.x, (float)cc.x + 1), std::max(hi.y, (float)cc.y + 1), std::max(hi.z, (float)cc.z + 1));
    }
    c.target = V3((lo.x + hi.x) * 0.5f, hi.y, (lo.z + hi.z) * 0.5f);
    c.dist = std::clamp(std::max(hi.x - lo.x, hi.z - lo.z) * 0.7f, 8.f, 50.f);
    c.yaw = s.mode == "plataformas" ? -0.35f : -0.75f;
    c.pitch = s.mode == "rpg" ? 0.95f : 0.5f;
    return c;
}

void openProject(const Project& p) {
    cur = p;
    curScene = cur.startScene;
    undoStack.clear(); redoStack.clear();
    screen = Screen::Board;
    dirtyProject = false;
}

void openScene(const std::string& id) {
    curScene = id;
    if (Scene* s = scene()) frameScene(*s);
    undoStack.clear(); redoStack.clear();
    selectedObject = -1;
    tool = Tool::Paint;
    screen = Screen::Map;
}

void save() {
    if (saveProject(cur)) { ui::toast("Guardado"); dirtyProject = false; }
    else ui::toast("No se pudo guardar");
}

// el modo Probar: el juego de verdad, con sus bloques
void startPlay(const std::string& sceneId) {
    if (dirtyProject || cur.dir.empty()) save();
    ui::blurFields();
    playBack = screen;
    game::start(cur, sceneId);
    screen = Screen::Play;
}

// cambiar el nombre de una variable también lo cambia en los bloques y en la UI
void renameInBlocks(std::vector<Block>& body, const std::string& from, const std::string& to) {
    for (Block& b : body) {
        if (const blocks::Def* d = blocks::find(b.op)) {
            const std::string types = d->types;
            for (size_t i = 0; i < b.args.size() && i < types.size(); i++) {
                if ((types[i] == 'V' || types[i] == 'N') && b.args[i] == from) b.args[i] = to;
                if (types[i] == 'T') {
                    size_t at = 0;
                    while ((at = b.args[i].find("{" + from + "}", at)) != std::string::npos) { b.args[i].replace(at, from.size() + 2, "{" + to + "}"); at += to.size() + 2; }
                }
            }
        }
        renameInBlocks(b.kids, from, to);
    }
}
void renameVar(const std::string& from, const std::string& to) {
    if (from.empty() || from == to) return;
    for (Asset& a : cur.assets) for (Script& sc : a.scripts) {
        if (sc.event == "every") { if (!sc.args.empty() && sc.args[0] == from) sc.args[0] = to; }
        renameInBlocks(sc.body, from, to);
    }
    for (HudItem& h : cur.hud) {
        size_t at = 0;
        while ((at = h.text.find("{" + from + "}", at)) != std::string::npos) { h.text.replace(at, from.size() + 2, "{" + to + "}"); at += to.size() + 2; }
    }
}
std::string fmtValue(double v) {
    char b[32];
    if (std::fabs(v - std::round(v)) < 1e-9) std::snprintf(b, sizeof b, "%.0f", v); else std::snprintf(b, sizeof b, "%g", v);
    return b;
}

void pushUndo() {
    Scene* s = scene();
    if (!s) return;
    undoStack.push_back({s->blocks, s->objects});
    if (undoStack.size() > 200) undoStack.erase(undoStack.begin());
    redoStack.clear();
    dirtyProject = true;
}
void undo() {
    Scene* s = scene();
    if (!s || undoStack.empty()) return;
    redoStack.push_back({s->blocks, s->objects});
    s->blocks = undoStack.back().blocks; s->objects = undoStack.back().objects;
    undoStack.pop_back();
    world::markDirty(s);
    selectedObject = -1;
}
void redo() {
    Scene* s = scene();
    if (!s || redoStack.empty()) return;
    undoStack.push_back({s->blocks, s->objects});
    s->blocks = redoStack.back().blocks; s->objects = redoStack.back().objects;
    redoStack.pop_back();
    world::markDirty(s);
    selectedObject = -1;
}

// confirmación (como el cuadro de Forja 2D: Cancelar / acción en rojo)
struct Confirm { bool open = false; std::string title, text, yes; std::function<void()> action; } confirm;
void ask(const std::string& title, const std::string& text, const std::string& yes, std::function<void()> action) {
    confirm.open = true; confirm.title = title; confirm.text = text; confirm.yes = yes; confirm.action = std::move(action);
}
void drawConfirm(float W, float H) {
    if (!confirm.open) return;
    ui::useMouse();
    gfx::rect(0, 0, W, H, Col(0, 0, 0, 0.6f));
    const float w = 460, h = 200, x = (W - w) * 0.5f, y = (H - h) * 0.5f;
    gfx::shadowRect(x, y, w, h, 18);
    gfx::rect(x, y, w, h, sheet(), 18, 3, black());
    gfx::text(x + 24, y + 22, confirm.title, txt(), gfx::S19, true);
    gfx::text(x + 24, y + 62, confirm.text, dim(), gfx::S16);
    if (ui::button(x + 24, y + h - 66, 190, 46, "Cancelar", card(), txt()) || ui::input().keyPressed == plat::KEY_ESCAPE) confirm.open = false;
    if (ui::button(x + w - 214, y + h - 66, 190, 46, confirm.yes, red(), black(), "", gfx::S16, true)) { confirm.open = false; if (confirm.action) confirm.action(); }
}

// el botón de "volver" verde de Forja 2D
bool backButton(float x, float y) { return ui::button(x, y, 64, 42, "", mint(), black(), "i_back"); }

// ======================================================================
//                              PROYECTOS
// ======================================================================
void drawNewProject(float W, float H);

void drawHub(float W, float H) {
    if (!hubLoaded) loadHub();
    gfx::rect(0, 0, W, H, hubBg());
    // barra lateral
    const float SW = 240;
    gfx::rect(0, 0, SW, H, sheet());
    gfx::rect(SW - 3, 0, 3, H, black());
    gfx::logo(18, 18, 54);
    gfx::text(82, 24, "Forja 3D", txt(), gfx::S24, true);
    gfx::text(82, 52, "tus juegos en 3D", dim(), gfx::S14);
    float ny = 100;
    const struct { const char* icon; const char* label; } nav[] = {{"i_folder", "Proyectos"}, {"i_brush", "Apariencia"}, {"i_star", "Créditos"}};
    for (int i = 0; i < 3; i++) {
        const bool on = i == hubPage;
        const bool over = ui::hover(12, ny, SW - 27, 44);
        if (on || over) gfx::rect(12, ny, SW - 27, 44, card(), 12, on ? 2.f : 0.f, black());
        if (on) gfx::rect(14, ny + 8, 4, 28, blue(), 2);
        gfx::icon(nav[i].icon, 28, ny + 10, 24);
        gfx::text(62, ny + 12, nav[i].label, on || over ? txt() : dim(), gfx::S16);
        if (ui::clicked(12, ny, SW - 27, 44)) hubPage = i;
        ny += 50;
    }
    gfx::text(20, H - 34, "Forja 3D · v1.3.1", dim(), gfx::S14);

    // contenido
    const float X = SW + 28, CW = W - X - 28;
    if (hubPage == 1) {
        gfx::text(X, 22, "Apariencia", txt(), gfx::S32, true);
        gfx::rect(X, 84, std::min(CW, 760.f), 190, sheet(), 16, 2.5f, black());
        gfx::text(X + 22, 102, "Tamaño de la interfaz", txt(), gfx::S19, true);
        gfx::text(X + 22, 132, "Si se ve muy chico o muy grande. Todo se acomoda solo.", dim(), gfx::S14);
        const float sizes[] = {0.85f, 1.f, 1.15f, 1.3f, 1.5f};
        for (int i = 0; i < 5; i++) {
            const bool on = std::fabs(uiScaleVal - sizes[i]) < 0.01f;
            const std::string l = std::to_string((int)std::lround(sizes[i] * 100)) + " %";
            if (ui::button(X + 22 + i * 132, 170, 120, 54, l, on ? blue() : card(), on ? Col(1, 1, 1) : txt(), "", gfx::S19, true)) {
                uiScaleVal = sizes[i]; saveSettings();
            }
        }
        gfx::rect(X, 294, std::min(CW, 760.f), 130, sheet(), 16, 2.5f, black());
        gfx::text(X + 22, 312, "Cámara del editor", txt(), gfx::S19, true);
        gfx::text(X + 22, 342, "Girar al revés con el clic derecho", dim(), gfx::S14);
        if (ui::button(X + 22, 366, 170, 44, invertOrbit ? "Al revés" : "Normal", invertOrbit ? blue() : card(), invertOrbit ? Col(1, 1, 1) : txt(), "", gfx::S16, true)) {
            invertOrbit = !invertOrbit; saveSettings();
        }
        return;
    }
    if (hubPage == 2) {
        gfx::text(X, 22, "Créditos", txt(), gfx::S32, true);
        const float cw = std::min(CW, 760.f);
        gfx::rect(X, 84, cw, 400, sheet(), 16, 2.5f, black());
        gfx::logo(X + 26, 110, 110);
        gfx::text(X + 160, 120, "Forja 3D 1.3", txt(), gfx::S32, true);
        gfx::text(X + 160, 166, "Hecho por alias", mint(), gfx::S19, true);
        const char* lines[] = {"El hermano en 3D de Forja 2D.",
                               "Todo el código es propio: C++ y OpenGL, sin motores ni librerías de otros.",
                               "Modelos .glb, .gltf y .obj, imágenes PNG y JPG: lectores hechos a mano.",
                               "Letra: Roboto (licencia OFL). Íconos y estilo: Forja 2D."};
        for (int i = 0; i < 4; i++) gfx::text(X + 26, 250 + i * 34, lines[i], i == 0 ? txt() : dim(), gfx::S16);
        if (ui::button(X + 26, 410, 220, 48, "Ver en GitHub", blue(), Col(1, 1, 1), "", gfx::S16, true)) plat::openFolder("https://github.com/dogmemes/forja-3D");
        return;
    }
    gfx::text(X, 22, "Proyectos", txt(), gfx::S32, true);
    if (ui::button(X + CW - 210, 22, 210, 44, "+ Nuevo proyecto", blue(), Col(1, 1, 1), "", gfx::S16, true)) {
        newOpen = true; newTpl = 0; newVer = 0; newName = "Mi juego " + std::to_string(hubProjects.size() + 1);
    }
    if (ui::button(X + CW - 210 - 12 - 170, 22, 170, 44, "Abrir carpeta", card(), txt(), "i_folder")) plat::openFolder(plat::documentsDir());
    // buscar + vista
    ui::textField("hubsearch", X, 84, std::min(380.f, CW * 0.5f), 40, hubQuery, "Buscar proyectos");
    const float vx = X + CW - 92;
    if (ui::iconButton(vx, 84, 40, "m_list", hubCards ? sheet() : card2(), false, hubCards ? dim() : txt())) hubCards = false;
    if (ui::iconButton(vx + 50, 84, 40, "m_layers", hubCards ? card2() : sheet(), false, hubCards ? txt() : dim())) hubCards = true;

    std::vector<int> shown;
    for (int i = 0; i < (int)hubProjects.size(); i++) {
        std::string a = hubProjects[i].name, q = hubQuery;
        std::transform(a.begin(), a.end(), a.begin(), ::tolower);
        std::transform(q.begin(), q.end(), q.begin(), ::tolower);
        if (q.empty() || a.find(q) != std::string::npos) shown.push_back(i);
    }
    float y = 144;
    if (shown.empty()) {
        gfx::textCentered(X + CW * 0.5f, H * 0.5f, hubQuery.empty() ? "Aún no tienes juegos: crea uno con \"+ Nuevo proyecto\"" : "Ningún proyecto con ese nombre", dim(), gfx::S19);
    }
    if (!hubCards && !shown.empty()) {
        gfx::text(X + 12 + 176 + 16, y, "Nombre", dim(), gfx::S14);
        gfx::text(X + CW - 380, y, "Modificado", dim(), gfx::S14);
        gfx::rect(X, y + 24, CW, 1, Col(1, 1, 1, 0.08f));
        y += 34;
    }
    gfx::pushClip(X - 6, 140, CW + 12, H - 140);
    int col = 0;
    const int cols = std::max(1, (int)(CW / 300));
    const float cardW = (CW - (cols - 1) * 18) / cols;
    for (int idx : shown) {
        Project& p = hubProjects[idx];
        const Scene* s = p.scene(p.startScene);
        if (!hubCards) {
            const float rh = 112;
            const bool over = ui::hover(X, y, CW, rh);
            if (over) gfx::rect(X, y, CW, rh, card(), 14, 2, black());
            // miniatura en 3D de verdad
            const float tx = X + 12, ty = y + 8, tw = 176, th = 96;
            gfx::rect(tx - 2, ty - 2, tw + 4, th + 4, black(), 11);
            if (s) { Camera c = previewCam(*s); world::draw(p, *s, c, (int)tx, (int)ty, (int)tw, (int)th, gfx::viewH(), nullptr, "", false, -1); }
            gfx::text(tx + tw + 16, y + 30, gfx::ellipsize(p.name, CW - 700, gfx::S19, true), txt(), gfx::S19, true);
            gfx::text(tx + tw + 16, y + 60, gfx::ellipsize(p.dir, CW - 700, gfx::S14), dim(), gfx::S14);
            gfx::text(X + CW - 380, y + 44, fmtDate(p.updated), dim(), gfx::S16);
            const float bx = X + CW - 160;
            if (ui::iconButton(bx, y + 34, 44, "i_folder", card2())) plat::openFolder(p.dir);
            if (ui::iconButton(bx + 52, y + 34, 44, "i_play", card2())) { openProject(p); startPlay(cur.startScene); playBack = Screen::Hub; return; }
            if (ui::iconButton(bx + 104, y + 34, 44, "i_trash", card2())) {
                const std::string dir = p.dir, name = p.name;
                ask("¿Borrar \"" + name + "\"?", "La carpeta va a la papelera (se puede recuperar).", "Borrar", [dir, name] {
                    if (plat::moveToTrash(dir)) { ui::toast("\"" + name + "\" se fue a la papelera"); hubLoaded = false; }
                });
            }
            if (!ui::mouseUsed() && ui::clicked(X, y, CW, rh)) { openProject(p); }
            y += rh + 6;
        } else {
            const float cx = X + col * (cardW + 18), ch = cardW * 0.56f + 70;
            gfx::shadowRect(cx, y, cardW, ch, 16);
            gfx::rect(cx, y, cardW, ch, card(), 16, 3, ui::hover(cx, y, cardW, ch) ? blue() : black());
            if (s) { Camera c = previewCam(*s); world::draw(p, *s, c, (int)cx + 10, (int)y + 10, (int)cardW - 20, (int)(cardW * 0.56f), gfx::viewH(), nullptr, "", false, -1); }
            gfx::text(cx + 14, y + cardW * 0.56f + 20, gfx::ellipsize(p.name, cardW - 120, gfx::S19, true), txt(), gfx::S19, true);
            gfx::text(cx + 14, y + cardW * 0.56f + 46, fmtDate(p.updated), dim(), gfx::S14);
            if (ui::iconButton(cx + cardW - 54, y + cardW * 0.56f + 18, 42, "i_folder", card2())) plat::openFolder(p.dir);
            if (!ui::mouseUsed() && ui::clicked(cx, y, cardW, ch)) openProject(p);
            if (++col >= cols) { col = 0; y += ch + 18; }
        }
    }
    gfx::popClip();
    if (newOpen) { ui::setBlocked(confirm.open); drawNewProject(W, H); }
}

void drawNewProject(float W, float H) {
    if (tplPreviews.empty())
        for (const Tpl& t : TEMPLATES) tplPreviews.push_back(makeTemplate(t.id, "ejemplo", t.name));
    gfx::rect(0, 0, W, H, Col(0, 0, 0, 0.62f));
    const float w = std::min(1180.f, W - 40), h = std::min(760.f, H - 40), x = (W - w) * 0.5f, y = (H - h) * 0.5f;
    if (ui::input().pressed[0] && !ui::hover(x, y, w, h)) { newOpen = false; }
    ui::useMouse();
    gfx::rect(x, y, w, h, hubBg(), 20, 3, black());
    gfx::rect(x + 3, y + 3, w - 6, 64, sheet(), 17);
    gfx::rect(x, y + 66, w, 3, black());
    gfx::text(x + 22, y + 18, "Nuevo proyecto", txt(), gfx::S24, true);
    if (ui::iconButton(x + w - 58, y + 13, 42, "i_close", card2())) newOpen = false;
    const float colL = 190, colR = 340;
    const float top = y + 69, bodyH = h - 72;
    // categorías
    gfx::rect(x + 3, top, colL, bodyH - 3, sheet(), 0);
    gfx::rect(x + colL, top, 2, bodyH - 3, black());
    gfx::text(x + 20, top + 18, "PLANTILLAS", dim(), gfx::S14);
    static int cat = 0;
    const char* cats[] = {"Todas", "Plataformas", "Primera persona", "RPG"};
    for (int i = 0; i < 4; i++) {
        const float by = top + 46 + i * 48;
        const bool on = cat == i, over = ui::hover(x + 12, by, colL - 24, 42);
        if (on || over) gfx::rect(x + 12, by, colL - 24, 42, card(), 12, on ? 2.f : 0.f, black());
        if (on) gfx::rect(x + 14, by + 8, 4, 26, blue(), 2);
        gfx::text(x + 30, by + 11, cats[i], on ? txt() : dim());
        if (ui::clicked(x + 12, by, colL - 24, 42)) cat = i;
    }
    // tarjetas de plantillas, con su vista en 3D
    const float gx = x + colL + 18, gw = w - colL - colR - 36;
    const int cols = std::max(1, (int)(gw / 230));
    const float cw = (gw - (cols - 1) * 16) / cols, chh = cw * 0.62f + 52;
    int n = 0;
    for (int i = 0; i < (int)TEMPLATES.size(); i++) {
        if (cat != 0 && std::string(TEMPLATES[i].tag) != cats[cat]) continue;
        const float cx = gx + (n % cols) * (cw + 16), cy = top + 18 + (n / cols) * (chh + 16);
        n++;
        const bool on = newTpl == i;
        gfx::shadowRect(cx, cy, cw, chh, 16);
        gfx::rect(cx, cy, cw, chh, card(), 16, 3, on ? blue() : black());
        if (on) gfx::rect(cx - 3, cy - 3, cw + 6, chh + 6, Col(0, 0, 0, 0), 18, 3, blue());
        Scene& s = tplPreviews[i].scenes[0];
        Camera c = previewCam(s);
        gfx::rect(cx + 8, cy + 8, cw - 16, cw * 0.62f - 8, black(), 10);
        world::draw(tplPreviews[i], s, c, (int)cx + 10, (int)cy + 10, (int)cw - 20, (int)(cw * 0.62f - 12), gfx::viewH(), nullptr, "", false, -1);
        gfx::text(cx + 14, cy + cw * 0.62f + 14, TEMPLATES[i].name, txt(), gfx::S16, true);
        const float tagW = gfx::textWidth(TEMPLATES[i].tag, gfx::S14) + 14;
        gfx::rect(cx + cw - tagW - 12, cy + cw * 0.62f + 12, tagW, 24, sheet(), 8, 1.5f, black());
        gfx::text(cx + cw - tagW - 5, cy + cw * 0.62f + 15, TEMPLATES[i].tag, mint(), gfx::S14);
        if (ui::clicked(cx, cy, cw, chh)) { newTpl = i; newVer = 0; }
    }
    // panel derecho: vista grande, descripción, versión, nombre
    const float rx = x + w - colR;
    gfx::rect(rx, top, colR - 3, bodyH - 3, sheet(), 0);
    gfx::rect(rx, top, 2, bodyH - 3, black());
    const Tpl& t = TEMPLATES[newTpl];
    gfx::rect(rx + 16, top + 16, colR - 35, (colR - 35) * 0.6f, black(), 12);
    {
        Scene& s = tplPreviews[newTpl].scenes[0];
        Camera c = previewCam(s);
        world::draw(tplPreviews[newTpl], s, c, (int)rx + 18, (int)top + 18, (int)colR - 39, (int)((colR - 35) * 0.6f - 4), gfx::viewH(), nullptr, "", false, -1);
    }
    float ry = top + 26 + (colR - 35) * 0.6f;
    gfx::text(rx + 18, ry, t.name, txt(), gfx::S24, true);
    ry += 40;
    // la descripción en varias líneas
    {
        std::string line, word, desc = t.desc;
        desc += ' ';
        for (char ch : desc) {
            if (ch != ' ') { word += ch; continue; }
            if (gfx::textWidth(line + word, gfx::S14) > colR - 40) { gfx::text(rx + 18, ry, line, dim(), gfx::S14); ry += 20; line.clear(); }
            line += word + " ";
            word.clear();
        }
        if (!line.empty()) { gfx::text(rx + 18, ry, line, dim(), gfx::S14); ry += 20; }
    }
    ry += 12;
    gfx::text(rx + 18, ry, "Versión", dim(), gfx::S14);
    ry += 22;
    for (int v = 0; v < (int)t.versions.size(); v++) {
        const bool on = newVer == v;
        gfx::rect(rx + 18, ry, colR - 40, 38, on ? card2() : sheet(), 10, 2, on ? blue() : black());
        gfx::rect(rx + 30, ry + 12, 14, 14, on ? blue() : sheet(), 7, 2, black());
        gfx::text(rx + 54, ry + 9, t.versions[v].second, txt(), gfx::S16);
        if (ui::clicked(rx + 18, ry, colR - 40, 38)) newVer = v;
        ry += 44;
    }
    ry += 8;
    gfx::text(rx + 18, ry, "Nombre del proyecto", dim(), gfx::S14);
    ry += 22;
    ui::textField("newname", rx + 18, ry, colR - 40, 42, newName, "Mi juego");
    ry += 52;
    gfx::text(rx + 18, ry, "Se guarda en Documentos\\Forja 3D", dim(), gfx::S14);
    const float by = y + h - 64;
    if (ui::button(rx + 18, by, (colR - 50) * 0.5f, 46, "Cancelar", card(), txt())) newOpen = false;
    if (ui::button(rx + 26 + (colR - 50) * 0.5f, by, (colR - 50) * 0.5f, 46, "Crear proyecto", blue(), Col(1, 1, 1), "", gfx::S16, true) ||
        (ui::input().keyPressed == plat::KEY_ENTER && newOpen)) {
        std::string name = newName.empty() ? "Mi juego" : newName;
        Project p = makeTemplate(t.id, t.versions[newVer].first, name);
        if (saveProject(p)) {
            newOpen = false;
            hubLoaded = false;
            openProject(p);
            openScene(p.startScene);
            ui::toast("Proyecto creado en " + p.dir);
        } else ui::toast("No se pudo crear la carpeta del proyecto");
    }
}

// ======================================================================
//                              TABLERO
// ======================================================================
// menú de una escena (el engranaje de la tarjeta) y los ajustes del juego
int sceneMenu = -1;
float sceneMenuX = 0, sceneMenuY = 0;
bool sceneRename = false, gameCfgOpen = false;

void drawSceneMenu(float W, float H) {
    if (sceneMenu < 0 || sceneMenu >= (int)cur.scenes.size()) { sceneMenu = -1; return; }
    Scene& sc = cur.scenes[sceneMenu];
    const float w = 250, h = sceneRename ? 120 : 236;
    const float x = std::min(sceneMenuX, W - w - 10), y = std::min(sceneMenuY, H - h - 10);
    ui::useMouse();
    gfx::shadowRect(x, y, w, h, 14);
    gfx::rect(x, y, w, h, sheet(), 14, 2.5f, black());
    if (sceneRename) {
        gfx::text(x + 14, y + 12, "Nombre de la escena", dim(), gfx::S14);
        if (ui::textField("scenerename", x + 14, y + 34, w - 28, 40, sc.name, "Nivel")) dirtyProject = true;
        if (ui::button(x + 14, y + 80, w - 28, 32, "Listo", mint(), black(), "", gfx::S14, true) || ui::input().keyPressed == plat::KEY_ENTER) { sceneMenu = -1; save(); }
    } else {
        struct It { const char* icon; const char* label; int id; };
        const It items[] = {{"i_pencil", "Cambiar nombre", 0}, {"i_star", "Mapa inicial", 1}, {"i_copy", "Duplicar", 2}, {"i_trash", "Borrar", 3}};
        for (int k = 0; k < 4; k++) {
            const float iy = y + 8 + k * 55;
            const bool over = ui::hover(x + 6, iy, w - 12, 50);
            if (over) gfx::rect(x + 6, iy, w - 12, 50, card(), 10);
            gfx::icon(items[k].icon, x + 18, iy + 13, 24);
            gfx::text(x + 54, iy + 15, items[k].label, k == 3 ? red() : txt(), gfx::S16);
            if (!ui::clicked(x + 6, iy, w - 12, 50)) continue;
            if (k == 0) { sceneRename = true; ui::focusField("scenerename"); }
            if (k == 1) { cur.startScene = sc.id; dirtyProject = true; sceneMenu = -1; ui::toast("\"" + sc.name + "\" es ahora el mapa inicial"); save(); }
            if (k == 2) {
                Scene c = sc;
                c.id = newId(); c.name = sc.name + " (copia)";
                for (Object& o : c.objects) o.id = newId();
                cur.scenes.insert(cur.scenes.begin() + sceneMenu + 1, c);
                sceneMenu = -1; save();
            }
            if (k == 3) {
                if (cur.scenes.size() <= 1) { ui::toast("El juego necesita al menos una escena"); sceneMenu = -1; }
                else {
                    const std::string id = sc.id, name = sc.name;
                    sceneMenu = -1;
                    ask("¿Borrar \"" + name + "\"?", "Se borra la escena con sus bloques y objetos.", "Borrar", [id] {
                        cur.scenes.erase(std::remove_if(cur.scenes.begin(), cur.scenes.end(), [&](const Scene& q) { return q.id == id; }), cur.scenes.end());
                        if (cur.startScene == id) cur.startScene = cur.scenes[0].id;
                        world::markDirty();
                        save();
                    });
                }
            }
            break;
        }
    }
    if (sceneMenu >= 0 && ui::input().pressed[0] && !ui::hover(x, y, w, h)) sceneMenu = -1;
}

void drawGameCfg(float W, float H) {
    if (!gameCfgOpen) return;
    ui::useMouse();
    gfx::rect(0, 0, W, H, Col(0, 0, 0, 0.6f));
    const float w = 560, h = 560, x = (W - w) * 0.5f, y = std::max(10.f, (H - h) * 0.5f);
    gfx::shadowRect(x, y, w, h, 20);
    gfx::rect(x, y, w, h, sheet(), 20, 3, black());
    gfx::icon("i_gear", x + 20, y + 18, 30);
    gfx::text(x + 60, y + 20, "Ajustes del juego", txt(), gfx::S24, true);
    gfx::text(x + 24, y + 70, "Nombre del juego", dim(), gfx::S14);
    if (ui::textField("gamename", x + 24, y + 90, w - 48, 42, cur.name, "Mi juego")) dirtyProject = true;
    float ry = y + 150;
    auto row = [&](const char* label, const char* hint, float& v, float step, float lo, float hi) {
        gfx::text(x + 24, ry + 2, label, txt(), gfx::S16, true);
        gfx::text(x + 24, ry + 24, hint, dim(), gfx::S14);
        if (ui::iconButton(x + w - 200, ry, 44, "m_minus", card(), false, txt())) { v = std::max(lo, v - step); dirtyProject = true; }
        char b[32]; std::snprintf(b, sizeof b, "%g", std::round(v * 10) / 10);
        gfx::textCentered(x + w - 120, ry + 22, b, txt(), gfx::S19, true);
        if (ui::iconButton(x + w - 68, ry, 44, "m_plus", card(), false, txt())) { v = std::min(hi, v + step); dirtyProject = true; }
        ry += 64;
    };
    row("Velocidad del jugador", "Bloques por segundo", cur.cfg.speed, 0.5f, 1.f, 20.f);
    row("Fuerza del salto", "Más alto = salta más", cur.cfg.jump, 0.5f, 4.f, 30.f);
    row("Gravedad", "Más alto = cae más rápido", cur.cfg.gravity, 2.f, 4.f, 80.f);
    row("Distancia de la cámara", "En plataformas y vista desde arriba", cur.cfg.camDist, 1.f, 4.f, 40.f);
    gfx::text(x + 24, ry + 10, "Mostrar la ayuda de teclas al empezar", txt(), gfx::S16, true);
    if (ui::button(x + w - 200, ry, 176, 40, cur.cfg.help ? "Sí" : "No", cur.cfg.help ? mint() : card(), cur.cfg.help ? black() : txt(), "", gfx::S16, true)) { cur.cfg.help = !cur.cfg.help; dirtyProject = true; }
    if (ui::button(x + 24, y + h - 64, 180, 46, "Como estaba", card(), txt(), "i_undo", gfx::S16)) { cur.cfg = GameCfg(); dirtyProject = true; }
    if (ui::button(x + w - 204, y + h - 64, 180, 46, "Listo", mint(), black(), "i_check", gfx::S16, true)) { gameCfgOpen = false; save(); }
}

void drawBoard(float W, float H) {
    gfx::rect(0, 0, W, H, black());
    if (backButton(12, 12)) { if (dirtyProject) save(); screen = Screen::Hub; hubLoaded = false; return; }
    gfx::text(90, 22, cur.name, txt(), gfx::S19, true);
    // la hoja celeste con las escenas (como el tablero de mapas de Forja 2D)
    const float sx = 16, sy = 70;
    gfx::rect(sx, sy, W - sx, H - sy, skyBoard(), 22);
    gfx::rect(W - 30, sy, 30, H - sy, skyBoard());
    gfx::rect(sx, H - 30, 30, 30, skyBoard());
    float x = sx + 48, y = sy + 48;
    const float cw = 300, ch = 170;
    for (size_t i = 0; i < cur.scenes.size(); i++) {
        Scene& s = cur.scenes[i];
        if (x + cw > W - 110) { x = sx + 48; y += ch + 40; }
        gfx::rect(x + 2, y + 6, cw, ch, Col(0.1f, 0.4f, 0.55f, 0.45f), 14);
        gfx::rect(x, y, cw, ch, black(), 14);
        Camera c = previewCam(s);
        world::draw(cur, s, c, (int)x + 3, (int)y + 3, (int)cw - 6, (int)ch - 6, gfx::viewH(), nullptr, "", false, -1);
        // encabezado: modo y tamaño
        gfx::rect(x + 3, y + 3, cw - 6, 34, Col(1, 1, 1, 0.82f), 11);
        gfx::art(gfx::artIndex(modeArt(s.mode)), x + 10, y + 8, 24, 24);
        gfx::text(x + 40, y + 10, modeName(s.mode), black(), gfx::S14, true);
        const std::string count = std::to_string(s.blocks.size()) + " bloques";
        gfx::text(x + cw - 12 - gfx::textWidth(count, gfx::S14), y + 10, count, black(), gfx::S14);
        // nombre al centro
        const float nw = gfx::textWidth(s.name, gfx::S24, true) + 24;
        gfx::rect(x + (cw - nw) * 0.5f, y + ch * 0.5f - 18, nw, 38, Col(1, 1, 1, 0.82f), 10);
        gfx::textCentered(x + cw * 0.5f, y + ch * 0.5f + 1, s.name, black(), gfx::S24, true);
        if (s.id == cur.startScene) {
            const float tw = gfx::textWidth("Mapa inicial", gfx::S14, true) + 18;
            gfx::rect(x + 8, y + ch - 36, tw, 28, mint(), 6, 2, black());
            gfx::text(x + 17, y + ch - 31, "Mapa inicial", black(), gfx::S14, true);
        }
        gfx::rect(x, y, cw, ch, Col(0, 0, 0, 0), 14, 3, ui::hover(x, y, cw, ch) ? blue() : black());
        if (ui::iconButton(x + cw - 44, y + ch - 44, 36, "i_gear", Col(1, 1, 1, 0.85f))) {
            sceneMenu = (int)i; sceneMenuX = x + cw - 44; sceneMenuY = y + ch - 4; sceneRename = false;
        }
        if (!ui::mouseUsed() && ui::clicked(x, y, cw, ch)) { openScene(s.id); return; }
        x += cw + 36;
    }
    // botones del costado y de abajo, como en Forja 2D
    if (ui::sideButton(W - 74, H * 0.4f - 64, 60, 60, "i_gear", "Ajustes")) gameCfgOpen = true;
    if (ui::sideButton(W - 74, H * 0.4f + 4, 60, 60, "i_play", "Probar")) { startPlay(cur.startScene); return; }
    if (ui::sideButton(W - 74, H * 0.4f + 72, 60, 60, "i_box", "Exportar")) {
        ask("¿Exportar \"" + cur.name + "\"?", "Se crea un .exe que se juega solo, sin Forja 3D.", "Exportar", [] {
            save();
            std::string out, err;
            if (packager::exportGame(cur, out, err)) { ui::toast("Listo: " + files::baseName(out)); plat::openFolder(files::dirOf(out)); }
            else ui::toast(err);
        });
    }
    if (ui::button(12, H - 58, 170, 46, "Eliminar juego", red(), black(), "i_close")) {
        ask("¿Eliminar \"" + cur.name + "\"?", "La carpeta va a la papelera (se puede recuperar).", "Eliminar", [] {
            if (plat::moveToTrash(cur.dir)) { ui::toast("\"" + cur.name + "\" se fue a la papelera"); screen = Screen::Hub; hubLoaded = false; }
        });
    }
    if (ui::button(W - 196, H - 58, 184, 46, "Nueva escena", hex(0x6CEB9A), black(), "u_newmap")) {
        Scene s;
        s.id = newId(); s.name = "Nivel " + std::to_string(cur.scenes.size() + 1);
        s.mode = cur.scenes.empty() ? "plataformas" : cur.scenes[0].mode;
        for (int xx = 0; xx < 16; xx++) for (int z = -2; z <= 2; z++) s.blocks[{xx, 0, z}] = "pasto";
        cur.scenes.push_back(s);
        save();
    }
}

// ======================================================================
//                           EDITOR DE MAPAS
// ======================================================================
void placeAt(const RayHit& h) {
    Scene* s = scene();
    if (!s || !h.hit) return;
    const Asset* a = cur.asset(selAsset);
    if (tool == Tool::Eraser) {
        if (h.objectIndex >= 0) { if (!strokeUndo) pushUndo(); s->objects.erase(s->objects.begin() + h.objectIndex); selectedObject = -1; return; }
        if (!h.ground && s->blocks.count(h.cell)) { if (!strokeUndo) pushUndo(); s->blocks.erase(h.cell); world::markDirty(s); }
        return;
    }
    if (!a) return;
    if (a->kind == Kind::Tile) {
        if (s->blocks.count(h.place) && s->blocks[h.place] == a->id) return;
        if (!strokeUndo) pushUndo();
        s->blocks[h.place] = a->id;
        world::markDirty(s);
    } else {
        if (!strokeUndo) pushUndo();
        Object o;
        o.id = newId(); o.asset = a->id;
        o.pos = V3(h.place.x + 0.5f, (float)h.place.y, h.place.z + 0.5f);
        if (a->kind == Kind::Deco && a->art == "nube") o.pos.y += 5;
        s->objects.push_back(o);
        selectedObject = (int)s->objects.size() - 1;
    }
}

// ---------- Añadir recurso: elegir un dibujo o traer tu modelo 3D ----------
bool addOpen = false;
Kind addKind = Kind::Deco;
std::string addName, addArt = "arbusto", addModel, addTeam = "enemigo", addTex, addTexTop, addTexBottom;

void openAddAsset(Kind k) {
    addOpen = true; addKind = k; addModel.clear(); addTex.clear(); addTexTop.clear(); addTexBottom.clear(); addArt = k == Kind::Tile ? "piedra" : (k == Kind::Actor ? "slime" : "arbusto");
    addName = std::string(kindName(k)) + " " + std::to_string(cur.assets.size() + 1);
    addTeam = "enemigo";
}

void drawAddAsset(float W, float H) {
    if (!addOpen) return;
    const ui::Input& in = ui::input();
    gfx::rect(0, 0, W, H, Col(0, 0, 0, 0.62f));
    const float w = std::min(900.f, W - 40), h = std::min(600.f, H - 40), x = (W - w) * 0.5f, y = (H - h) * 0.5f;
    ui::useMouse();
    gfx::shadowRect(x, y, w, h, 20);
    gfx::rect(x, y, w, h, hubBg(), 20, 3, black());
    gfx::rect(x + 3, y + 3, w - 6, 60, sheet(), 17);
    gfx::rect(x, y + 62, w, 3, black());
    gfx::text(x + 22, y + 17, "Nuevo recurso", txt(), gfx::S24, true);
    if (ui::iconButton(x + w - 56, y + 11, 42, "i_close", card2())) { addOpen = false; return; }
    // tipo
    float tx = x + 22;
    const Kind kinds[] = {Kind::Tile, Kind::Deco, Kind::Actor, Kind::Prop, Kind::Item, Kind::Weapon};
    for (Kind k : kinds) {
        const float bw = gfx::textWidth(kindName(k), gfx::S16, true) + 30;
        if (ui::button(tx, y + 82, bw, 40, kindName(k), addKind == k ? blue() : card(), addKind == k ? Col(1, 1, 1) : txt(), "", gfx::S16, true)) {
            addKind = k;
            if (k == Kind::Tile) addModel.clear();
        }
        tx += bw + 8;
    }
    gfx::text(x + 22, y + 140, "Nombre", dim(), gfx::S14);
    ui::textField("addname", x + 22, y + 160, 300, 42, addName, "Nombre");
    if (addKind == Kind::Actor) {
        gfx::text(x + 350, y + 140, "Es", dim(), gfx::S14);
        const char* teams[] = {"jugador", "enemigo", "npc"};
        const char* names[] = {"Jugador", "Enemigo", "NPC"};
        float bx = x + 350;
        for (int i = 0; i < 3; i++) {
            const float bw = gfx::textWidth(names[i], gfx::S14, true) + 28;
            if (ui::button(bx, y + 162, bw, 38, names[i], addTeam == teams[i] ? blue() : card(), addTeam == teams[i] ? Col(1, 1, 1) : txt(), "", gfx::S14, true)) addTeam = teams[i];
            bx += bw + 8;
        }
    }
    // dos formas: dibujo o modelo
    const float cy = y + 222, ch = h - 222 - 84, cw = (w - 22 * 3) * 0.5f;
    const float lx = x + 22, rx = lx + cw + 22;
    const bool usingModel = !addModel.empty() || (addKind == Kind::Tile && !addTex.empty());
    gfx::rect(lx, cy, cw, ch, sheet(), 16, 3, !usingModel ? blue() : black());
    gfx::text(lx + 18, cy + 14, "Un dibujo", txt(), gfx::S19, true);
    gfx::text(lx + 18, cy + 42, "Se ve de frente, como en Forja 2D", dim(), gfx::S14);
    const float g = 58;
    for (int i = 0; i < gfx::artCount(); i++) {
        const int cols = std::max(1, (int)((cw - 36) / g));
        const float ax = lx + 18 + (i % cols) * g, ay = cy + 74 + (i / cols) * g;
        const bool on = !usingModel && addArt == gfx::artName(i);
        gfx::rect(ax, ay, g - 8, g - 8, card(), 8, on ? 3.f : 0.f, blue());
        gfx::art(i, ax + 5, ay + 5, g - 18, g - 18);
        if (ui::clicked(ax, ay, g - 8, g - 8)) { addArt = gfx::artName(i); addModel.clear(); addTex.clear(); addTexTop.clear(); addTexBottom.clear(); }
    }
    gfx::rect(rx, cy, cw, ch, sheet(), 16, 3, usingModel ? blue() : black());
    gfx::icon("i_box", rx + 18, cy + 14, 26);
    gfx::text(rx + 52, cy + 14, "Tu modelo 3D", txt(), gfx::S19, true);
    gfx::text(rx + 18, cy + 42, ".glb  .gltf  .obj · con texturas y animaciones", dim(), gfx::S14);
    if (addKind == Kind::Tile) {
        // tiles: tu propia textura (arriba, lados, abajo) con un cubo de muestra
        gfx::rect(rx + 3, cy + 10, cw - 6, 34, sheet());
        gfx::icon("i_image", rx + 18, cy + 14, 26);
        gfx::text(rx + 52, cy + 14, "Tu textura", txt(), gfx::S19, true);
        gfx::rect(rx + 3, cy + 40, cw - 6, 22, sheet());
        gfx::text(rx + 18, cy + 42, "PNG o JPG · arriba y abajo son opcionales", dim(), gfx::S14);
        const float ts = std::min(84.f, (cw - 36 - 24) / 3);
        const float sx = rx + (cw - ts * 3 - 24) * 0.5f, sy = cy + 76;
        scripteditor::texSlot(cur, "Arriba", addTexTop, sx, sy, ts, true);
        scripteditor::texSlot(cur, "Lados", addTex, sx + ts + 12, sy, ts, false);
        scripteditor::texSlot(cur, "Abajo", addTexBottom, sx + (ts + 12) * 2, sy, ts, true);
        const float ps = std::min(cw - 60, ch - (sy - cy) - ts - 50);
        if (!addTex.empty() && ps > 40) {
            Asset tmp; tmp.id = "#nuevotile"; tmp.kind = Kind::Tile; tmp.texture = addTex; tmp.textureTop = addTexTop; tmp.textureBottom = addTexBottom;
            world::drawAssetThumb(cur, tmp, rx + (cw - ps) * 0.5f, sy + ts + 30, ps, 0x1C1C1E);
        } else if (ps > 40) gfx::textCentered(rx + cw * 0.5f, sy + ts + 30 + ps * 0.5f, "Toca \"Lados\" para elegir la imagen", dim(), gfx::S16);
    } else {
        const float ps = std::min(cw - 36, ch - 150);
        gfx::rect(rx + (cw - ps) * 0.5f, cy + 70, ps, ps, card(), 12);
        if (usingModel) {
            Asset tmp; tmp.id = "#nuevo"; tmp.model = addModel; tmp.size = 1; tmp.art = addArt;
            world::drawAssetThumb(cur, tmp, rx + (cw - ps) * 0.5f, cy + 70, ps, 0x333336);
            const model::Model& m = model::get(cur.modelPath(tmp));
            std::string info = files::baseName(addModel) + " · " + std::to_string(m.tris) + " triángulos";
            if (!m.anims.empty()) info += " · " + std::to_string(m.anims.size()) + " animaciones";
            gfx::textCentered(rx + cw * 0.5f, cy + 70 + ps + 16, gfx::ellipsize(info, cw - 30, gfx::S14), txt(), gfx::S14);
        } else gfx::textCentered(rx + cw * 0.5f, cy + 70 + ps * 0.5f, "Sin modelo", dim(), gfx::S16);
        if (ui::button(rx + 18, cy + ch - 56, cw - 36, 42, usingModel ? "Elegir otro" : "Elegir archivo", blue(), Col(1, 1, 1), "i_folder", gfx::S16, true)) {
            const std::string f = plat::pickFile("Elige tu modelo 3D", "Modelos 3D (*.glb, *.gltf, *.obj)", "*.glb;*.gltf;*.obj");
            if (!f.empty()) {
                if (cur.dir.empty()) save();
                std::string rel, err;
                if (packager::importModel(cur, f, rel, err)) {
                    addModel = rel;
                    std::string n = files::baseName(f);
                    const size_t dot = n.find_last_of('.');
                    if (dot != std::string::npos) n = n.substr(0, dot);
                    if (!n.empty()) addName = n;
                } else ui::toast(err);
            }
        }
    }
    if (ui::button(x + w - 222, y + h - 66, 200, 48, "Crear", mint(), black(), "i_check", gfx::S19, true) || (in.keyPressed == plat::KEY_ENTER && !ui::anyFieldFocused())) {
        Asset a;
        a.id = newId(); a.name = addName.empty() ? "Recurso" : addName; a.kind = addKind;
        a.art = addArt; a.model = addKind == Kind::Tile ? "" : addModel;
        if (addKind == Kind::Tile) { a.texture = addTex; a.textureTop = addTex.empty() ? "" : addTexTop; a.textureBottom = addTex.empty() ? "" : addTexBottom; }
        if (addKind == Kind::Actor) a.team = addTeam;
        if (a.art == "antorcha") a.light = 6;
        cur.assets.push_back(a);
        selAsset = a.id; panelKind = a.kind; tool = Tool::Paint;
        addOpen = false;
        save();
        ui::toast("\"" + a.name + "\" listo: tócalo en el mapa para ponerlo");
    }
}

void drawMap(float W, float H) {
    Scene* sp = scene();
    if (!sp) { screen = Screen::Board; return; }
    Scene& s = *sp;
    const ui::Input& in = ui::input();
    const float topH = 66, panelTop = H - panelH;
    const float vx = 0, vy = topH, vw = W, vh = panelTop - topH;

    // ----- teclado -----
    if (!ui::anyFieldFocused()) {
        if (in.ctrl && in.keyPressed == 'Z') undo();
        if (in.ctrl && in.keyPressed == 'Y') redo();
        if (in.ctrl && in.keyPressed == 'S') save();
        // copiar, pegar y duplicar objetos
        const bool hasSel = selectedObject >= 0 && selectedObject < (int)s.objects.size();
        if (in.ctrl && in.keyPressed == 'C' && hasSel) { clipObj = s.objects[selectedObject]; hasClip = true; ui::toast("Copiado"); }
        if (in.ctrl && (in.keyPressed == 'V' || in.keyPressed == 'D') && (in.keyPressed == 'V' ? hasClip : hasSel)) {
            Object o = in.keyPressed == 'V' ? clipObj : s.objects[selectedObject];
            o.id = newId();
            if (in.keyPressed == 'V' && hoverHit.hit) o.pos = V3(hoverHit.place.x + 0.5f, (float)hoverHit.place.y, hoverHit.place.z + 0.5f);
            else o.pos.x += 1;
            pushUndo();
            s.objects.push_back(o);
            selectedObject = (int)s.objects.size() - 1;
            tool = Tool::Select;
            dirtyProject = true;
        }
        // R: girar el objeto elegido (para tus modelos)
        if ((in.keyPressed == 'R' || in.chars == "r" || in.chars == "R") && !in.ctrl && selectedObject >= 0 && selectedObject < (int)s.objects.size()) {
            pushUndo(); s.objects[selectedObject].rotY += 3.14159265f * 0.5f; dirtyProject = true;
        }
        if ((in.keyPressed == plat::KEY_DELETE || in.keyPressed == plat::KEY_BACKSPACE) && selectedObject >= 0 && selectedObject < (int)s.objects.size()) {
            pushUndo(); s.objects.erase(s.objects.begin() + selectedObject); selectedObject = -1;
        }
        const float speed = 0.35f;
        const V3 fwd = norm(V3(-std::sin(cam.yaw), 0, -std::cos(cam.yaw))), right = norm(cross(fwd, V3(0, 1, 0)));
        if (plat::keyDown('W') || plat::keyDown(plat::KEY_UP)) cam.target += fwd * speed;
        if (plat::keyDown('S') && !in.ctrl) cam.target -= fwd * speed;
        if (plat::keyDown(plat::KEY_DOWN)) cam.target -= fwd * speed;
        if (plat::keyDown('A') || plat::keyDown(plat::KEY_LEFT)) cam.target -= right * speed;
        if (plat::keyDown('D') || plat::keyDown(plat::KEY_RIGHT)) cam.target += right * speed;
        if (plat::keyDown('Q')) cam.target.y -= speed * 0.6f;
        if (plat::keyDown('E')) cam.target.y += speed * 0.6f;
    }

    // ----- el 3D -----
    const bool inspOpen = tool == Tool::Select && selectedObject >= 0 && selectedObject < (int)s.objects.size();
    const float inspX = 10, inspY = topH + 10, inspW = 300, inspH = 372;
    const bool overView = ui::hover(vx, vy, vw - 86, vh) && !settingsOpen && !dataOpen && !hudOpen && !(inspOpen && ui::hover(inspX, inspY, inspW, inspH)) && !filling;
    hoverHit = RayHit();
    if (overView && !orbiting && !panning) {
        const bool wantObjects = tool == Tool::Eraser || tool == Tool::Select || tool == Tool::Pick;
        hoverHit = world::pick(cur, s, cam, in.mx, in.my, (int)vx, (int)vy, (int)vw, (int)vh, wantObjects);
    }
    std::string placing = tool == Tool::Eraser ? "#borrar" : ((tool == Tool::Paint || (tool == Tool::Fill && !filling)) ? selAsset : "");
    world::draw(cur, s, cam, (int)vx, (int)vy, (int)vw, (int)vh, gfx::viewH(), overView ? &hoverHit : nullptr, placing, true, selectedObject);

    // ----- mouse en la vista: pintar, borrar, elegir, girar y mover la cámara -----
    if (overView) {
        if (in.wheel != 0) cam.dist = std::clamp(cam.dist * std::pow(0.88f, in.wheel), 3.f, 160.f);
        const bool rotateBtn = in.pressed[1] || (in.pressed[0] && tool == Tool::Hand && !in.shift);
        const bool panBtn = in.pressed[2] || (in.pressed[0] && tool == Tool::Hand && in.shift);
        if (rotateBtn) { orbiting = true; orbitX = in.mx; orbitY = in.my; }
        if (panBtn) { panning = true; orbitX = in.mx; orbitY = in.my; }
        if (in.pressed[0] && (tool == Tool::Paint || tool == Tool::Eraser) && hoverHit.hit) {
            // un toque = un bloque (o un objeto); arrastrando se pinta solo en ese mismo piso
            pushUndo();
            strokeUndo = true;
            placeAt(hoverHit);
            const Asset* a = cur.asset(selAsset);
            painting = tool == Tool::Eraser ? !hoverHit.ground && hoverHit.objectIndex < 0 : (a && a->kind == Kind::Tile);
            lockY = tool == Tool::Eraser ? hoverHit.cell.y : hoverHit.place.y;
            lastPainted = tool == Tool::Eraser ? hoverHit.cell : hoverHit.place;
        }
        if (in.pressed[0] && tool == Tool::Select) selectedObject = hoverHit.objectIndex;
        if (in.pressed[0] && tool == Tool::Fill && hoverHit.hit) {
            const Asset* a = cur.asset(selAsset);
            fillErase = in.shift;
            if (!fillErase && !(a && a->kind == Kind::Tile)) ui::toast("Rellenar usa un Tile: elige uno abajo");
            else if (!fillErase || !hoverHit.ground) {
                filling = true;
                fillA = fillErase ? hoverHit.cell : hoverHit.place;
                fillB = fillA;
                lockY = fillA.y;
            }
        }
        if (in.pressed[0] && tool == Tool::Pick && hoverHit.hit) {
            // gotero: toma lo que tocas para seguir pintando con eso
            std::string id;
            if (hoverHit.objectIndex >= 0) id = s.objects[hoverHit.objectIndex].asset;
            else if (!hoverHit.ground && s.blocks.count(hoverHit.cell)) id = s.blocks[hoverHit.cell];
            if (const Asset* a = cur.asset(id)) { selAsset = id; panelKind = a->kind; tool = Tool::Paint; ui::toast("Elegido: " + a->name); }
        }
    }
    if (filling) {
        float px, pz;
        if (world::rayPlane(cam, in.mx, in.my, (int)vx, (int)vy, (int)vw, (int)vh, fillErase ? lockY + 1.f : (float)lockY, px, pz)) {
            fillB = {std::clamp((int)std::floor(px), fillA.x - 63, fillA.x + 63), lockY, std::clamp((int)std::floor(pz), fillA.z - 63, fillA.z + 63)};
        }
        world::setBoxPreview(true, fillA, fillB, fillErase);
        if (!in.down[0]) {
            filling = false;
            world::setBoxPreview(false);
            pushUndo();
            int n = 0;
            for (int x = std::min(fillA.x, fillB.x); x <= std::max(fillA.x, fillB.x); x++)
                for (int z = std::min(fillA.z, fillB.z); z <= std::max(fillA.z, fillB.z); z++) {
                    const Cell c{x, lockY, z};
                    if (fillErase) n += (int)s.blocks.erase(c);
                    else { s.blocks[c] = selAsset; n++; }
                }
            world::markDirty(&s);
            dirtyProject = true;
            ui::toast(std::to_string(n) + (fillErase ? " bloques borrados" : " bloques puestos"));
        }
    }
    if (painting) {
        if (!in.down[0]) { painting = false; strokeUndo = false; }
        else {
            float px, pz;
            const float planeY = tool == Tool::Eraser ? lockY + 1.0f : (float)lockY;
            if (world::rayPlane(cam, in.mx, in.my, (int)vx, (int)vy, (int)vw, (int)vh, planeY, px, pz)) {
                const Cell c{(int)std::floor(px), lockY, (int)std::floor(pz)};
                if (!(c == lastPainted)) {
                    lastPainted = c;
                    if (tool == Tool::Eraser) {
                        if (s.blocks.erase(c)) world::markDirty(&s);
                    } else if (!s.blocks.count(c)) {
                        s.blocks[c] = selAsset;
                        world::markDirty(&s);
                    }
                }
            }
        }
    }
    if (orbiting) {
        if (!(in.down[1] || (in.down[0] && tool == Tool::Hand))) orbiting = false;
        else {
            const float inv = invertOrbit ? -1.f : 1.f;
            cam.yaw -= (in.mx - orbitX) * 0.008f * inv;
            cam.pitch = std::clamp(cam.pitch + (in.my - orbitY) * 0.006f * inv, 0.08f, 1.45f);
            orbitX = in.mx; orbitY = in.my;
        }
    }
    if (panning) {
        if (!(in.down[2] || in.down[0])) panning = false;
        else {
            const V3 fwd = norm(V3(-std::sin(cam.yaw), 0, -std::cos(cam.yaw))), right = norm(cross(fwd, V3(0, 1, 0)));
            const float k = cam.dist * 0.0022f;
            cam.target -= right * ((in.mx - orbitX) * k);
            cam.target += fwd * ((in.my - orbitY) * k);
            orbitX = in.mx; orbitY = in.my;
        }
    }

    // ----- barra de arriba (como Forja 2D: volver, nombre, deshacer, rehacer) -----
    gfx::rect(0, 0, W, topH, teal());
    gfx::rect(0, topH - 3, W, 3, black());
    if (backButton(12, 11)) { save(); screen = Screen::Board; return; }
    gfx::text(90, 22, s.name, txt(), gfx::S19, true);
    const float ux = 104 + gfx::textWidth(s.name, gfx::S19, true);
    if (ui::iconButton(ux, 15, 36, "i_undo", hex(0x16374A), false) && !undoStack.empty()) undo();
    if (ui::iconButton(ux + 46, 15, 36, "i_redo", hex(0x16374A), false) && !redoStack.empty()) redo();
    gfx::text(W - 420, 24, "Clic derecho: girar · Rueda: acercar · WASD: mover", Col(1, 1, 1, 0.55f), gfx::S14);

    // ----- botones del costado -----
    // si la ventana es baja (o la interfaz grande), los botones se achican para que quepan
    const float sb = std::clamp((panelTop - topH - 24) / 5.f - 8.f, 40.f, 60.f), sgap = sb + 8;
    const float bx = W - 14 - sb;
    float by = topH + 14;
    if (ui::sideButton(bx, by, sb, sb, "i_gear", "Ajustes", mint(), settingsOpen)) { settingsOpen = !settingsOpen; dataOpen = hudOpen = false; }
    by += sgap;
    if (ui::sideButton(bx, by, sb, sb, "u_var", "Datos", mint(), dataOpen)) { dataOpen = !dataOpen; settingsOpen = hudOpen = false; }
    by += sgap;
    if (ui::sideButton(bx, by, sb, sb, "u_ui", "UI", mint(), hudOpen)) { hudOpen = !hudOpen; settingsOpen = dataOpen = false; }
    by += sgap;
    if (ui::sideButton(bx, by, sb, sb, "i_save", "Guardar")) save();
    by += sgap;
    if (ui::sideButton(bx, by, sb, sb, "i_play", "Probar")) { startPlay(curScene); return; }

    // ----- capa y herramientas (abajo de la vista) -----
    const float chipW = gfx::textWidth("Capa principal", gfx::S14) + 50;
    gfx::rect(10, panelTop - 46, chipW, 36, mint(), 8, 2.5f, black());
    gfx::icon("m_layers", 18, panelTop - 40, 24, black());
    gfx::text(48, panelTop - 37, "Capa principal", black(), gfx::S14);
    const float tsz = 50;
    float tx = W - 86 - (tsz + 10) * 5;
    const float ty = panelTop - tsz - 8;
    if (ui::iconButton(tx, ty, tsz, "m_p_rectf", card(), tool == Tool::Fill, txt())) tool = tool == Tool::Fill ? Tool::Paint : Tool::Fill;
    if (ui::iconButton(tx + (tsz + 10), ty, tsz, "i_dropper", card(), tool == Tool::Pick)) tool = tool == Tool::Pick ? Tool::Paint : Tool::Pick;
    if (ui::iconButton(tx + (tsz + 10) * 2, ty, tsz, "m_p_select", card(), tool == Tool::Select, txt())) tool = Tool::Select;
    if (ui::iconButton(tx + (tsz + 10) * 3, ty, tsz, "i_hand", card(), tool == Tool::Hand)) tool = Tool::Hand;
    if (ui::iconButton(tx + (tsz + 10) * 4, ty, tsz, "i_eraser", card(), tool == Tool::Eraser)) tool = tool == Tool::Eraser ? Tool::Paint : Tool::Eraser;
    {   // qué hace la herramienta elegida
        const char* tips[] = {"Pintar: clic pone, arrastrando pinta en el mismo piso", "Mano: arrastra para girar (Shift: mover)", "Goma: clic borra bloques y objetos",
                              "Elegir: toca un objeto para moverlo, girarlo o copiarlo", "Rellenar: arrastra un rectángulo (Shift: borrar)", "Gotero: toca algo para pintar con eso"};
        const std::string tip = tips[(int)tool];
        const float tw = gfx::textWidth(tip, gfx::S14) + 24;
        gfx::rect(tx - tw - 12, ty + 10, tw, 30, Col(0, 0, 0, 0.45f), 15);
        gfx::text(tx - tw, ty + 10 + (30 - gfx::lineHeight(gfx::S14)) * 0.5f, tip, Col(1, 1, 1, 0.92f), gfx::S14);
    }

    // ----- ajustes de la escena -----
    if (settingsOpen) {
        const float pw = 340, ph = 470, px = W - 86 - pw - 10, py = topH + 14;
        ui::useMouse();
        gfx::shadowRect(px, py, pw, ph, 16);
        gfx::rect(px, py, pw, ph, sheet(), 16, 3, black());
        gfx::text(px + 18, py + 16, "Ajustes de la escena", txt(), gfx::S19, true);
        gfx::text(px + 18, py + 54, "Nombre", dim(), gfx::S14);
        if (ui::textField("scenename", px + 18, py + 74, pw - 36, 40, s.name, "Nivel")) dirtyProject = true;
        gfx::text(px + 18, py + 128, "Tipo de juego", dim(), gfx::S14);
        const char* modes[] = {"plataformas", "primera", "rpg"};
        for (int i = 0; i < 3; i++) {
            const float mx = px + 18 + i * ((pw - 36) / 3);
            if (ui::button(mx, py + 148, (pw - 36) / 3 - 6, 38, i == 0 ? "Plataf." : (i == 1 ? "1ª pers." : "Arriba"), s.mode == modes[i] ? blue() : card(), s.mode == modes[i] ? Col(1, 1, 1) : txt(), "", gfx::S14)) {
                s.mode = modes[i]; dirtyProject = true;
            }
        }
        gfx::text(px + 18, py + 202, "Cielo", dim(), gfx::S14);
        const unsigned skies[] = {0x66CBEE, 0x8FD3F4, 0xFFB36B, 0x2B2D5C, 0x6CC24A, 0xF4A6C8};
        for (int i = 0; i < 6; i++) {
            const float cx = px + 18 + i * 50;
            gfx::rect(cx, py + 224, 42, 42, hex(skies[i]), 10, s.sky == skies[i] ? 3.f : 2.f, s.sky == skies[i] ? blue() : black());
            if (ui::clicked(cx, py + 224, 42, 42)) { s.sky = skies[i]; dirtyProject = true; }
        }
        gfx::text(px + 18, py + 280, "Hora del día", dim(), gfx::S14);
        const char* hours[] = {"dia", "tarde", "noche"};
        const char* hourNames[] = {"Día", "Tarde", "Noche"};
        for (int i = 0; i < 3; i++) {
            const float hx = px + 18 + i * ((pw - 36) / 3);
            if (ui::button(hx, py + 300, (pw - 36) / 3 - 6, 38, hourNames[i], s.light == hours[i] ? blue() : card(), s.light == hours[i] ? Col(1, 1, 1) : txt(), "", gfx::S14)) {
                s.light = hours[i]; dirtyProject = true;
            }
        }
        gfx::text(px + 18, py + 354, "Sombras del sol", dim(), gfx::S14);
        if (ui::button(px + 18, py + 374, 140, 36, s.shadows ? "Encendidas" : "Apagadas", s.shadows ? mint() : card(), s.shadows ? black() : txt(), "", gfx::S14)) {
            s.shadows = !s.shadows; dirtyProject = true;
        }
        if (ui::button(px + 18, py + ph - 52, pw - 36, 40, "Listo", mint(), black())) settingsOpen = false;
    }

    // ----- el objeto elegido: moverlo, girarlo, agrandarlo, copiarlo -----
    if (inspOpen && selectedObject < (int)s.objects.size()) {
        Object& o = s.objects[selectedObject];
        const Asset* a = cur.asset(o.asset);
        const float x = inspX, y = inspY, w = inspW;
        gfx::shadowRect(x, y, w, inspH, 14);
        gfx::rect(x, y, w, inspH, sheet(), 14, 3, black());
        gfx::rect(x + 14, y + 14, 56, 56, card(), 10);
        if (a) world::drawAssetThumb(cur, *a, x + 15, y + 15, 54, 0x333336);
        gfx::text(x + 82, y + 18, a ? gfx::ellipsize(a->name, w - 96, gfx::S19, true) : "?", txt(), gfx::S19, true);
        gfx::text(x + 82, y + 46, a ? kindName(a->kind) : "", dim(), gfx::S14);
        float ry = y + 86;
        const float step = in.shift ? 0.1f : 0.5f;
        auto row = [&](const char* label, float& v, float st, float lo, float hi, const char* fmt) {
            gfx::text(x + 16, ry + 11, label, txt(), gfx::S16);
            if (ui::iconButton(x + w - 150, ry, 38, "m_minus", card(), false, txt())) { pushUndo(); v = std::max(lo, v - st); dirtyProject = true; }
            char b[32]; std::snprintf(b, sizeof b, fmt, v);
            gfx::textCentered(x + w - 82, ry + 19, b, txt(), gfx::S16, true);
            if (ui::iconButton(x + w - 52, ry, 38, "m_plus", card(), false, txt())) { pushUndo(); v = std::min(hi, v + st); dirtyProject = true; }
            ry += 44;
        };
        row("X", o.pos.x, step, -999, 999, "%.1f");
        row("Y (alto)", o.pos.y, step, -100, 200, "%.1f");
        row("Z", o.pos.z, step, -999, 999, "%.1f");
        float deg = std::fmod(o.rotY * 180.f / 3.14159265f + 3600.f, 360.f);
        const float before = deg;
        row("Giro", deg, in.shift ? 15.f : 90.f, -360, 720, "%.0f°");
        if (deg != before) o.rotY = deg * 3.14159265f / 180.f;
        row("Tamaño", o.scale, 0.25f, 0.25f, 10.f, "%.2f");
        gfx::text(x + 16, ry + 2, "Shift: pasos finos · Ctrl+D: duplicar", dim(), gfx::S14);
        ry += 26;
        if (ui::button(x + 14, ry, (w - 38) * 0.5f, 40, "Duplicar", blue(), Col(1, 1, 1), "i_copy", gfx::S14, true)) {
            Object c = o; c.id = newId(); c.pos.x += 1;
            pushUndo(); s.objects.push_back(c); selectedObject = (int)s.objects.size() - 1; dirtyProject = true;
        }
        if (ui::button(x + 24 + (w - 38) * 0.5f, ry, (w - 38) * 0.5f, 40, "Borrar", red(), black(), "i_trash", gfx::S14, true)) {
            pushUndo(); s.objects.erase(s.objects.begin() + selectedObject); selectedObject = -1; dirtyProject = true;
        }
    }

    // ----- Datos: las variables del juego -----
    if (dataOpen) {
        const float pw = 420, rowH = 54;
        const float ph = 150 + cur.vars.size() * rowH + 64, px = W - 86 - pw - 10, py = topH + 14;
        ui::useMouse();
        gfx::shadowRect(px, py, pw, ph, 16);
        gfx::rect(px, py, pw, ph, sheet(), 16, 3, black());
        gfx::icon("u_var", px + 16, py + 14, 34);
        gfx::text(px + 58, py + 18, "Datos del juego", txt(), gfx::S19, true);
        gfx::text(px + 18, py + 60, "Números que el juego recuerda: monedas, vidas...", dim(), gfx::S14);
        gfx::text(px + 18, py + 80, "Se usan en los bloques y en la UI con {nombre}.", dim(), gfx::S14);
        gfx::text(px + 18, py + 112, "Nombre", dim(), gfx::S14);
        gfx::text(px + 250, py + 112, "Empieza en", dim(), gfx::S14);
        int removeAt = -1;
        for (size_t i = 0; i < cur.vars.size(); i++) {
            Var& v = cur.vars[i];
            const float ry = py + 134 + i * rowH;
            const std::string before = v.name;
            if (ui::textField("varname" + std::to_string(i), px + 18, ry, 220, 42, v.name, "nombre")) {
                std::string clean;
                for (char c : v.name) if (c != '{' && c != '}') clean += c;
                v.name = clean;
                renameVar(before, v.name);
                dirtyProject = true;
            }
            const std::string vid = "varval" + std::to_string(i);
            if (!ui::fieldFocused(vid)) valueBuf[(int)i] = fmtValue(v.value);
            if (ui::textField(vid, px + 250, ry, 100, 42, valueBuf[(int)i], "0")) {
                std::string t = valueBuf[(int)i];
                std::replace(t.begin(), t.end(), ',', '.');
                v.value = std::atof(t.c_str());
                dirtyProject = true;
            }
            if (ui::iconButton(px + pw - 60, ry, 42, "i_trash", card())) removeAt = (int)i;
        }
        if (removeAt >= 0) { cur.vars.erase(cur.vars.begin() + removeAt); valueBuf.clear(); ui::blurFields(); dirtyProject = true; }
        if (ui::button(px + 18, py + ph - 56, pw - 36, 42, "Nueva variable", hex(0x6CEB9A), black(), "i_plus")) {
            std::string n = "variable";
            for (int k = 2; cur.var(n); k++) n = "variable" + std::to_string(k);
            cur.vars.push_back({n, 0});
            dirtyProject = true;
        }
    }

    // ----- UI: lo que se ve encima del juego -----
    if (hudOpen) {
        // se ve encima del mapa y se puede mover arrastrando
        std::map<std::string, double> vals;
        for (const Var& v : cur.vars) vals[v.name] = v.value;
        gfx::rect(vx, vy, vw, vh, Col(0, 0, 0, 0), 0, 3, blue());
        for (size_t i = 0; i < cur.hud.size(); i++) {
            HudItem& h = cur.hud[i];
            const std::string text = game::fillText(h.text, vals);
            float hx, hy, hw, hh;
            game::hudItemBox(h, text, vx, vy, vw, vh, hx, hy, hw, hh);
            const bool over = ui::hover(hx, hy, hw, hh) && in.mx < W - 86 - 430;
            game::drawHudItem(h, text, vx, vy, vw, vh, over || hudDrag == (int)i);
            if (over && in.pressed[0] && hudDrag < 0) { hudDrag = (int)i; hudOffX = in.mx - hx; hudOffY = in.my - hy; }
        }
        if (hudDrag >= 0 && hudDrag < (int)cur.hud.size()) {
            ui::useMouse();
            if (!in.down[0]) hudDrag = -1;
            else {
                HudItem& h = cur.hud[hudDrag];
                h.fx = std::clamp((in.mx - hudOffX - vx) / vw, 0.f, 0.95f);
                h.fy = std::clamp((in.my - hudOffY - vy) / vh, 0.f, 0.93f);
                dirtyProject = true;
            }
        } else hudDrag = -1;

        const float pw = 420, rowH = 56;
        const float ph = 150 + cur.hud.size() * rowH + 64, px = W - 86 - pw - 10, py = topH + 14;
        if (ui::hover(px, py, pw, ph)) ui::useMouse();
        gfx::shadowRect(px, py, pw, ph, 16);
        gfx::rect(px, py, pw, ph, sheet(), 16, 3, black());
        gfx::icon("u_ui", px + 16, py + 14, 34);
        gfx::text(px + 58, py + 18, "Interfaz del juego", txt(), gfx::S19, true);
        gfx::text(px + 18, py + 60, "Escribe {monedas} para mostrar una variable.", dim(), gfx::S14);
        gfx::text(px + 18, py + 80, "Arrastra los textos sobre el mapa para moverlos.", dim(), gfx::S14);
        gfx::text(px + 18, py + 112, "Dibujo (toca para cambiar)   Texto", dim(), gfx::S14);
        int removeAt = -1;
        for (size_t i = 0; i < cur.hud.size(); i++) {
            HudItem& h = cur.hud[i];
            const float ry = py + 134 + i * rowH;
            gfx::rect(px + 18, ry, 46, 46, card(), 9, 2, black());
            if (!h.art.empty()) gfx::art(gfx::artIndex(h.art), px + 23, ry + 5, 36, 36);
            else gfx::textCentered(px + 41, ry + 23, "-", dim(), gfx::S16);
            if (ui::clicked(px + 18, ry, 46, 46)) {
                // pasa al siguiente dibujo (y al final, sin dibujo)
                int k = h.art.empty() ? 0 : gfx::artIndex(h.art) + 1;
                h.art = k < gfx::artCount() ? gfx::artName(k) : "";
                dirtyProject = true;
            }
            if (ui::textField("hudtext" + std::to_string(i), px + 74, ry + 2, pw - 150, 42, h.text, "texto")) dirtyProject = true;
            if (ui::iconButton(px + pw - 62, ry + 2, 42, "i_trash", card())) removeAt = (int)i;
        }
        if (removeAt >= 0) { cur.hud.erase(cur.hud.begin() + removeAt); ui::blurFields(); dirtyProject = true; }
        if (ui::button(px + 18, py + ph - 56, pw - 36, 42, "Añadir texto", hex(0x6CEB9A), black(), "i_plus")) {
            HudItem h;
            h.text = cur.vars.empty() ? "Hola" : cur.vars.back().name + ": {" + cur.vars.back().name + "}";
            h.fx = 0.4f; h.fy = 0.05f;
            cur.hud.push_back(h);
            dirtyProject = true;
        }
    }

    // ----- panel de recursos abajo (Tile, Deco, Actor, Prop, Item, Weapon) -----
    gfx::rect(0, panelTop, W, panelH, black());
    gfx::rect(0, panelTop, W, 1, hex(0x2A2A2E));
    gfx::rect(W * 0.5f - 24, panelTop + 10, 48, 5, hex(0x4A4A50), 3);
    gfx::rect(0, panelTop + 26, W, 52, sheet());
    float tabX = 8;
    const Kind kinds[] = {Kind::Tile, Kind::Deco, Kind::Actor, Kind::Prop, Kind::Item, Kind::Weapon};
    for (Kind k : kinds) {
        float tw = 0;
        if (ui::tab(tabX, panelTop + 32, kindName(k), panelKind == k, tw)) {
            panelKind = k;
            for (const Asset& a : cur.assets) if (a.kind == k) { selAsset = a.id; break; }
            if (tool != Tool::Paint) tool = Tool::Paint;
        }
        tabX += tw;
    }
    float cx = 8;
    const float cy = panelTop + 90, cs = 92;
    if (ui::clicked(cx, cy, cs, cs)) openAddAsset(panelKind);
    gfx::rect(cx, cy, cs, cs, blue(), 8);
    gfx::icon("i_pencil", cx + 26, cy + 14, 40);
    gfx::textCentered(cx + cs * 0.5f, cy + cs - 20, "Añadir", Col(1, 1, 1), gfx::S16);
    cx += cs + 12;
    for (const Asset& a : cur.assets) {
        if (a.kind != panelKind) continue;
        const bool on = selAsset == a.id && tool == Tool::Paint;
        gfx::rect(cx, cy, cs, cs, hex(0x2C2C2F), 8, on ? 3.f : 0.f, blue());
        if (a.model.empty() && !a.customTile()) gfx::art(gfx::artIndex(a.art), cx + 14, cy + 10, cs - 28, cs - 28);
        else world::drawAssetThumb(cur, a, cx + 3, cy + 3, cs - 6, 0x2C2C2F);
        gfx::rect(cx + cs - 32, cy + cs - 32, 28, 28, blue(), 5, 2, black());
        gfx::icon("i_gear", cx + cs - 29, cy + cs - 29, 22);
        if (!a.scripts.empty()) {
            // cuántos grupos de bloques tiene
            gfx::rect(cx + 4, cy + 4, 26, 26, hex(0xFFC93C), 13, 2, black());
            gfx::textCentered(cx + 17, cy + 17, std::to_string(a.scripts.size()), black(), gfx::S14, true);
        }
        if (ui::hover(cx, cy, cs, cs)) {
            const float tw = gfx::textWidth(a.name, gfx::S14) + 16;
            gfx::rect(cx + (cs - tw) * 0.5f, cy - 30, tw, 26, sheet(), 6, 1.5f, black());
            gfx::text(cx + (cs - tw) * 0.5f + 8, cy - 26, a.name, txt(), gfx::S14);
        }
        if (ui::clicked(cx + cs - 32, cy + cs - 32, 28, 28)) { scripteditor::open(a.id); screen = Screen::Script; return; }
        else if (ui::clicked(cx, cy, cs, cs)) { selAsset = a.id; tool = Tool::Paint; }
        cx += cs + 12;
    }
}

}

void editor::init() { loadSettings(); }
float editor::uiScale() { return uiScaleVal; }

void editor::frame(int w, int h) {
    const float W = (float)w, H = (float)h;
    ui::setBlocked(confirm.open || (screen == Screen::Hub && newOpen) || (screen == Screen::Map && addOpen));
    switch (screen) {
        case Screen::Hub: drawHub(W, H); break;
        case Screen::Board:
            ui::setBlocked(confirm.open || sceneMenu >= 0 || gameCfgOpen);
            drawBoard(W, H);
            ui::setBlocked(confirm.open);
            if (screen == Screen::Board) { drawSceneMenu(W, H); drawGameCfg(W, H); }
            break;
        case Screen::Map:
            drawMap(W, H);
            if (addOpen) { ui::setBlocked(confirm.open); drawAddAsset(W, H); }
            break;
        case Screen::Script: {
            const auto r = scripteditor::frame(cur, W, H, dirtyProject);
            if (r == scripteditor::Close) { save(); screen = Screen::Map; }
            else if (r == scripteditor::Play) startPlay(curScene);
            else if (r == scripteditor::Save) save();
            break;
        }
        case Screen::Play:
            if (!game::frame(W, H, ui::input())) { screen = playBack; if (screen == Screen::Hub) hubLoaded = false; }
            break;
    }
    ui::setBlocked(false);
    drawConfirm(W, H);
    ui::drawToast();
}

bool editor::wantsQuit() {
    if (dirtyProject && screen != Screen::Hub && screen != Screen::Play) save();
    return true;
}

void editor::debugOpen(const std::string& what) {
    // para las capturas automáticas: "hub", "nuevo", "tablero", "mapa", "tarjetas"
    loadHub();
    if (what == "nuevo") { newOpen = true; newName = "Mi juego 1"; newTpl = 0; }
    if (what == "tarjetas") hubCards = true;
    std::string w = what;
    const bool play = w.rfind("jugar", 0) == 0;
    const bool models = w.find("modelos") != std::string::npos;
    if (models) w = play ? "jugar" : "mapa";
    if (w == "bloques" || w == "bloques_control" || w == "datos" || w == "ui" || w == "jugar" || w == "inspector" || w == "rellenar") w = "mapa";
    if (w == "ajustesjuego" || w == "escenamenu") w = "tablero";
    if (w == "jugar_rpg") w = "rpg";
    if (w == "jugar_primera") w = "primera";
    if ((w == "tablero" || w == "mapa" || w == "rpg" || w == "primera") && !hubProjects.empty()) {
        Project* pick = &hubProjects[0];
        for (Project& p : hubProjects) {
            if (w == "rpg" && p.templateId.rfind("rpg", 0) == 0) pick = &p;
            if (w == "primera" && p.templateId.rfind("primera", 0) == 0) pick = &p;
            if (w == "mapa" && p.templateId.rfind("plataformas", 0) == 0) pick = &p;
        }
        openProject(*pick);
        if (w != "tablero") openScene(cur.startScene);
    }
    if (models && std::getenv("FORJA_EJEMPLOS")) {
        // escena de prueba: tus modelos, agua, antorchas y atardecer
        const std::string ej = std::getenv("FORJA_EJEMPLOS");
        std::string rel, err;
        Asset robot; robot.id = "robot"; robot.name = "Robot"; robot.kind = Kind::Actor; robot.team = "jugador"; robot.art = "heroe"; robot.size = 1.6f;
        if (packager::importModel(cur, ej + "/robot.glb", rel, err)) robot.model = rel; else std::fprintf(stderr, "robot: %s\n", err.c_str());
        Asset arbol; arbol.id = "arbol"; arbol.name = "Árbol"; arbol.kind = Kind::Deco; arbol.art = "arbusto"; arbol.size = 3.2f;
        if (packager::importModel(cur, ej + "/arbol.obj", rel, err)) arbol.model = rel; else std::fprintf(stderr, "arbol: %s\n", err.c_str());
        cur.assets.push_back(robot); cur.assets.push_back(arbol);
        Asset cr; cr.id = "cristal"; cr.name = "Cristal"; cr.kind = Kind::Tile; cr.art = "piedra";
        if (packager::importTexture(cur, ej + "/cristal_lados.png", rel, err)) cr.texture = rel;
        if (packager::importTexture(cur, ej + "/cristal_arriba.png", rel, err)) cr.textureTop = rel;
        cur.assets.push_back(cr);
        Asset cf; cf.id = "cofre"; cf.name = "Cofre"; cf.kind = Kind::Prop; cf.art = "caja"; cf.size = 1.2f;
        if (packager::importModel(cur, ej + "/cofre_pbr.glb", rel, err)) cf.model = rel; else std::fprintf(stderr, "cofre: %s\n", err.c_str());
        cur.assets.push_back(cf);
        Scene& s = *scene();
        for (Object& o : s.objects) if (o.asset == "heroe") o.asset = "robot";
        auto put = [&](const char* a, float x, float y, float z) { Object o; o.id = newId(); o.asset = a; o.pos = V3(x + 0.5f, y, z + 0.5f); s.objects.push_back(o); };
        put("arbol", 3, 1, -2); put("arbol", 6, 1, 2); put("arbol", 17, 1, -2); put("antorcha", 9, 1, 1); put("antorcha", 2, 1, 1); put("cofre", 7, 1, -1);
        for (int x = 14; x <= 15; x++) for (int z = -2; z <= 2; z++) { s.blocks[{x, -1, z}] = "agua"; s.blocks[{x, -2, z}] = "arena"; }
        for (int z = -2; z <= 2; z++) s.blocks[{27, 0, z}] = "piedra";
        for (int x = 4; x <= 6; x++) for (int y = 1; y <= 2; y++) s.blocks[{x, y, -4}] = "cristal";
        s.light = w == "jugar" ? "dia" : "tarde";
        if (std::getenv("FORJA_HORA")) s.light = std::getenv("FORJA_HORA");
        world::markDirty();
        save();
        frameScene(s);
        if (what == std::string("recurso_modelos")) { scripteditor::open("robot"); scripteditor::showProps(true); screen = Screen::Script; }
        if (what == std::string("anadir_modelos")) { openAddAsset(Kind::Actor); addModel = robot.model; addName = "Robot"; }
    }
    if (what == "bloques") { scripteditor::open("aldeano"); screen = Screen::Script; }
    if (what == std::string("bloques_control")) {
        // un script de ejemplo con Si / si no dentro de Por siempre (para la captura)
        if (Asset* al = cur.assetMut("aldeano")) {
            auto mk = [](const char* op, std::vector<std::string> args) { Block b; b.op = op; b.args = args; return b; };
            Script sc; sc.event = "start"; sc.x = 380; sc.y = 16;
            Block fe = mk("forever", {});
            Block ie = mk("ifelse", {"vidas", "<", "2"});
            ie.kids = {mk("say", {"¡Cuidado!", "1"}), mk("sound", {"golpe"})};
            ie.kids2 = {mk("path", {"2.5"})};
            fe.kids = {ie, mk("wait", {"0.5"})};
            sc.body = {mk("message", {"¡Hola!"}), fe};
            al->scripts.push_back(sc);
        }
        scripteditor::open("aldeano"); scripteditor::setCategory(2); screen = Screen::Script;
    }
    if (what == std::string("apariencia")) hubPage = 1;
    if (what == std::string("creditos")) hubPage = 2;
    if (what == std::string("inspector") && scene() && !scene()->objects.empty()) { tool = Tool::Select; selectedObject = 0; }
    if (what == std::string("rellenar")) { tool = Tool::Fill; world::setBoxPreview(true, {2, 1, -2}, {6, 1, 2}, false); }
    if (what == std::string("ajustesjuego")) gameCfgOpen = true;
    if (what == std::string("escenamenu")) { sceneMenu = 0; sceneMenuX = 300; sceneMenuY = 260; }
    if (what == std::string("exportar_modelos")) {
        std::string out, err;
        if (packager::exportGame(cur, out, err)) std::printf("EXPORTADO %s\n", out.c_str()); else std::printf("ERROR %s\n", err.c_str());
    }
    if (what == "datos") dataOpen = true;
    if (what == "ui") hudOpen = true;
    if (play) startPlay(curScene);
}
