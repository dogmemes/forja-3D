// Forja 3D — ver scripteditor.h
#include "scripteditor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "blocks.h"
#include "gfx.h"
#include "ui.h"
#include "files.h"
#include "model.h"
#include "packager.h"
#include "plat.h"
#include "sound.h"
#include "world.h"

using namespace theme;

namespace {

const float TOP = 66, PW = 350, CATW = 86, ROW = 44, HAT = 54, ARM = 20, FOOT = 22, EMPTYK = 26, MID = 34;

std::string assetId;
int cat = 0;
float scrollX = 0, scrollY = 0;
bool panning = false;
float panX = 0, panY = 0;

struct Drag {
    bool on = false, script = false;
    Block blk;
    Script sc;
    float offX = 0, offY = 0;
    std::vector<Block>* fromBody = nullptr;
    size_t fromIdx = 0;
} dg;

struct Slot { std::vector<Block>* body; size_t idx; float x, y; };
std::vector<Slot> slots;

// lo que se tocó este cuadro (se aplica después de dibujar, para no cambiar la lista mientras se recorre)
std::vector<Block>* pressBody = nullptr;
size_t pressIdx = 0;
int pressScript = -1;
float pressBX = 0, pressBY = 0;
bool slotPress = false;

// casilla de texto que se está escribiendo y lista desplegable abierta
std::string* editing = nullptr;
std::string editId;
struct Dropdown { bool open = false; std::string* target = nullptr; char type = 0; float x = 0, y = 0; } dd;

Project* P = nullptr;
bool propsOpen = false, confirmDelete = false;
bool* dirtyFlag = nullptr;

std::vector<std::string> splitLabel(const char* label) {
    std::vector<std::string> parts;
    std::string s = label, cur;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '{' && i + 1 < s.size() && s[i + 1] == '}') { parts.push_back(cur); cur.clear(); i++; }
        else cur += s[i];
    }
    parts.push_back(cur);
    return parts;   // texto, casilla, texto, casilla, ..., texto
}

std::string slotText(char type, const std::string& v) {
    std::string s = blocks::shown(type, v, *P);
    return s.empty() ? " " : s;
}
float slotW(char type, const std::string& v) {
    const bool list = std::string("VAKDCSRPMH").find(type) != std::string::npos;
    return std::max(36.f, gfx::textWidth(slotText(type, v), gfx::S16, true) + (list ? 38 : 22));
}

float rowWidth(const std::vector<std::string>& args, const blocks::Def& d) {
    const auto parts = splitLabel(d.label);
    float w = 16;
    for (size_t i = 0; i < parts.size(); i++) {
        w += gfx::textWidth(parts[i], gfx::S16, true);
        if (i < parts.size() - 1) {
            const char t = d.types[i];
            w += slotW(t, i < args.size() ? args[i] : "") + 12;
        }
    }
    if (d.hat) w += 26;   // lugar para la flechita del evento
    if (std::string(d.op) == "forever") w += 30;
    return std::max(w + 16, d.hat ? 170.f : 110.f);
}

float measureBody(const std::vector<Block>& body);
float measureBlock(const Block& b) {
    const blocks::Def* d = blocks::find(b.op);
    if (d && d->wraps2) return ROW + std::max(EMPTYK, measureBody(b.kids)) + MID + std::max(EMPTYK, measureBody(b.kids2)) + FOOT;
    if (d && d->wraps) return ROW + std::max(EMPTYK, measureBody(b.kids)) + FOOT;
    return ROW;
}
float measureBody(const std::vector<Block>& body) {
    float h = 0;
    for (const Block& b : body) h += measureBlock(b);
    return h;
}

// el texto y las casillas blancas de un bloque
void drawRow(std::vector<std::string>& args, const blocks::Def& d, float x, float y, float h, bool interactive) {
    while (args.size() < std::string(d.types).size()) args.push_back("");
    const auto parts = splitLabel(d.label);
    const float ty = y + (h - gfx::lineHeight(gfx::S16)) * 0.5f;
    float cx = x + 16;
    for (size_t i = 0; i < parts.size(); i++) {
        if (!parts[i].empty()) { gfx::text(cx, ty, parts[i], black(), gfx::S16, true); cx += gfx::textWidth(parts[i], gfx::S16, true); }
        if (i >= parts.size() - 1) break;
        cx += 6;
        const char t = d.types[i];
        std::string& v = args[i];
        const float sw = slotW(t, v), sh = 30, sy = y + (h - sh) * 0.5f;
        const bool list = std::string("VAKDCSRPMH").find(t) != std::string::npos;
        char idb[48];
        std::snprintf(idb, sizeof idb, "slot%p", (void*)&v);
        if (interactive && editing == &v) {
            const float fw = std::max(70.f, gfx::textWidth(v) + 34);
            if (ui::textField(idb, cx, sy - 2, fw, sh + 4, v) && dirtyFlag) *dirtyFlag = true;
            if (!ui::fieldFocused(idb)) editing = nullptr;
            cx += fw + 6;
            continue;
        }
        const bool over = interactive && ui::hover(cx, sy, sw, sh);
        gfx::rect(cx, sy, sw, sh, over ? Col(0.92f, 0.97f, 1.f) : Col(1, 1, 1), 9, 2, black());
        gfx::text(cx + 11, sy + (sh - gfx::lineHeight(gfx::S16)) * 0.5f, slotText(t, v), black(), gfx::S16, true);
        if (list) gfx::icon("m_down", cx + sw - 24, sy + 8, 15, black());
        if (interactive) {
            if (over && ui::input().pressed[0]) slotPress = true;
            if (ui::clicked(cx, sy, sw, sh)) {
                if (list) { dd.open = true; dd.target = &v; dd.type = t; dd.x = cx; dd.y = sy + sh + 4; }
                else { editing = &v; editId = idb; ui::focusField(idb); }
            }
        }
        cx += sw + 6;
    }
}

float drawBody(std::vector<Block>& body, float x, float y, bool interactive);

float drawBlock(std::vector<Block>& body, size_t idx, float x, float y, bool interactive) {
    Block& b = body[idx];
    const blocks::Def* d = blocks::find(b.op);
    if (!d) {
        gfx::rect(x, y, 140, ROW, hex(0x888888), 10, 2.5f, black());
        gfx::text(x + 14, y + 12, "Bloque viejo", black(), gfx::S16, true);
        return ROW;
    }
    const Col c = blocks::color(*d);
    const float w = rowWidth(b.args, *d);
    float h = ROW;
    if (d->wraps2) {
        // Si / si no: dos huecos
        const float k1 = std::max(EMPTYK, measureBody(b.kids)), k2 = std::max(EMPTYK, measureBody(b.kids2));
        h = ROW + k1 + MID + k2 + FOOT;
        const float my = y + ROW + k1, fy = my + MID + k2;
        gfx::rect(x, y + ROW - 6, ARM, h - ROW - FOOT + 12, c, 0, 2.5f, black());
        gfx::rect(x, my, std::max(w, 150.f), MID, c, 8, 2.5f, black());
        gfx::rect(x, fy, std::max(w, 150.f), FOOT, c, 10, 2.5f, black());
        gfx::rect(x, y, w, ROW, c, 10, 2.5f, black());
        gfx::rect(x + 2.5f, y + ROW - 10, ARM - 5, h - ROW - FOOT + 16, c);
        for (float jy : {y + ROW, my, my + MID, fy}) gfx::rect(x + ARM - 2.5f, jy - 2.5f, 26, 5, c);
        gfx::text(x + 14, my + (MID - gfx::lineHeight(gfx::S16)) * 0.5f, "si no", black(), gfx::S16, true);
        if (b.kids.empty()) gfx::rect(x + ARM + 6, y + ROW + 4, 90, EMPTYK - 8, Col(0, 0, 0, 0.18f), 6);
        if (b.kids2.empty()) gfx::rect(x + ARM + 6, my + MID + 4, 90, EMPTYK - 8, Col(0, 0, 0, 0.18f), 6);
    } else if (d->wraps) {
        const float kh = std::max(EMPTYK, measureBody(b.kids));
        h = ROW + kh + FOOT;
        gfx::rect(x, y + ROW - 6, ARM, kh + 12, c, 0, 2.5f, black());
        gfx::rect(x, y + ROW + kh, std::max(w, 150.f), FOOT, c, 10, 2.5f, black());
        gfx::rect(x, y, w, ROW, c, 10, 2.5f, black());
        gfx::rect(x + 2.5f, y + ROW - 10, ARM - 5, kh + 16, c);   // une las tres partes sin rayas
        gfx::rect(x + ARM - 2.5f, y + ROW + kh - 2.5f, 26, 5, c);
        gfx::rect(x + ARM - 2.5f, y + ROW - 2.5f, 26, 5, c);
        if (b.kids.empty()) gfx::rect(x + ARM + 6, y + ROW + 4, 90, EMPTYK - 8, Col(0, 0, 0, 0.18f), 6);
    } else {
        gfx::rect(x, y, w, ROW, c, 10, 2.5f, black());
    }
    if (d->op == std::string("forever")) gfx::icon("m_undo2", x + w - 30, y + 12, 20, black());
    drawRow(b.args, *d, x, y, ROW, interactive);
    if (interactive && !dg.on && ui::input().pressed[0] && ui::hover(x, y, w, ROW) && !slotPress) {
        pressBody = &body; pressIdx = idx; pressBX = x; pressBY = y;
    }
    if (d->wraps) {
        drawBody(b.kids, x + ARM, y + ROW, interactive);
        if (d->wraps2) drawBody(b.kids2, x + ARM, y + ROW + std::max(EMPTYK, measureBody(b.kids)) + MID, interactive);
    }
    return h;
}

float drawBody(std::vector<Block>& body, float x, float y, bool interactive) {
    const float y0 = y;
    for (size_t i = 0; i < body.size(); i++) {
        if (interactive) slots.push_back({&body, i, x, y});
        y += drawBlock(body, i, x, y, interactive);
    }
    if (interactive) slots.push_back({&body, body.size(), x, y});
    return y - y0;
}

void drawHat(Script& s, int index, float x, float y, bool interactive) {
    const blocks::Def* d = blocks::find(s.event);
    if (!d) return;
    const float w = rowWidth(s.args, *d);
    const Col c = blocks::color(*d);
    gfx::rect(x, y, w, HAT, c, 16, 2.5f, black());
    gfx::rect(x + 3, y + HAT - 8, w - 6, 4, c.mix(black(), 0.12f), 2);
    gfx::icon("m_play", x + w - 30, y + 8, 18, black().alpha(0.55f));
    drawRow(s.args, *d, x, y + 2, HAT - 6, interactive);
    if (interactive && !dg.on && ui::input().pressed[0] && ui::hover(x, y, w, HAT) && !slotPress) {
        pressScript = index; pressBX = x; pressBY = y;
        pressBody = nullptr;
    }
}

// cuando se arrastra un bloque suelto, a qué hueco iría
const Slot* nearestSlot(float bx, float by) {
    const Slot* best = nullptr;
    float bd = 46;
    for (const Slot& s : slots) {
        const float d = std::hypot(bx - s.x, by - s.y);
        if (d < bd) { bd = d; best = &s; }
    }
    return best;
}

void drawPalette(float H, Asset& a) {
    const ui::Input& in = ui::input();
    gfx::rect(0, TOP, PW, H - TOP, sheet());
    gfx::rect(CATW, TOP, 1, H - TOP, hex(0x2C2C30));
    gfx::rect(PW - 2, TOP, 2, H - TOP, black());
    const auto& cats = blocks::categories();
    for (int i = 0; i < (int)cats.size(); i++) {
        const float y = TOP + 14 + i * 78;
        const bool on = cat == i;
        if (on) gfx::rect(6, y - 4, CATW - 12, 72, card(), 12);
        gfx::rect(CATW * 0.5f - 19, y + 2, 38, 38, hex(cats[i].color), 19, 2.5f, black());
        gfx::icon(cats[i].icon, CATW * 0.5f - 11, y + 10, 22, black());
        gfx::textCentered(CATW * 0.5f, y + 54, cats[i].name, on ? txt() : dim(), gfx::S14, on);
        if (ui::clicked(6, y - 4, CATW - 12, 72)) cat = i;
    }
    gfx::text(CATW + 16, TOP + 14, cats[cat].name, txt(), gfx::S19, true);
    // la lista se mueve con la rueda si no cabe
    static float palScroll[8] = {};
    if (in.mx > CATW && in.mx < PW && in.my > TOP && in.wheel != 0) palScroll[cat] = std::min(0.f, palScroll[cat] + in.wheel * 60);
    gfx::pushClip(CATW + 1, TOP + 44, PW - CATW - 3, H - TOP - 44);
    float y = TOP + 52 + palScroll[cat];
    for (const blocks::Def& d : blocks::defs()) {
        if (d.cat != cat) continue;
        Block b = blocks::make(d);
        const float x = CATW + 16;
        const float w = rowWidth(b.args, d);
        float h = d.hat ? HAT : (d.wraps2 ? ROW + EMPTYK * 2 + MID + FOOT : (d.wraps ? ROW + EMPTYK + FOOT : ROW));
        // dibujo del bloque de muestra
        std::vector<Block> tmp{b};
        if (d.hat) {
            Script s; s.event = d.op; s.args = b.args;
            drawHat(s, -1, x, y, false);
        } else drawBlock(tmp, 0, x, y, false);
        if (!dg.on && in.pressed[0] && ui::hover(x, y, std::min(w, PW - x - 4), d.hat ? HAT : ROW)) {
            ui::useMouse();
            dg = Drag();
            dg.on = true;
            dg.offX = in.mx - x; dg.offY = in.my - y;
            if (d.hat) { dg.script = true; dg.sc.event = d.op; dg.sc.args = b.args; }
            else dg.blk = b;
        }
        y += h + 14;
    }
    gfx::popClip();
    {   // que no se pase de largo
        const float total = y - (TOP + 52 + palScroll[cat]);
        palScroll[cat] = std::max(palScroll[cat], std::min(0.f, (H - TOP - 60) - total));
    }
    (void)a;
}

}  // namespace

void scripteditor::showProps(bool on) { propsOpen = on; }
void scripteditor::setCategory(int c) { cat = c; }

bool scripteditor::texSlot(Project& p, const char* label, std::string& rel, float x, float y, float size, bool optional) {
    bool changed = false;
    const bool over = ui::hover(x, y, size, size);
    gfx::rect(x, y, size, size, card(), 10, over ? 3.f : 2.f, over ? blue() : black());
    const unsigned t = rel.empty() ? 0 : world::tileTexture(p.filePath(rel));
    if (t) gfx::image(t, x + 4, y + 4, size - 8, size - 8);
    else gfx::icon("i_plus", x + size * 0.5f - 14, y + size * 0.5f - 14, 28, optional ? dim() : txt());
    gfx::textCentered(x + size * 0.5f, y + size + 14, rel.empty() && optional ? std::string(label) + " (igual)" : label, dim(), gfx::S14);
    if (ui::clicked(x, y, size, size)) {
        const std::string f = plat::pickFile("Elige una imagen para el tile", "Imágenes (*.png, *.jpg)", "*.png;*.jpg;*.jpeg");
        if (!f.empty()) {
            if (p.dir.empty()) ui::toast("Guarda el proyecto primero");
            else {
                std::string r, err;
                if (packager::importTexture(p, f, r, err)) { rel = r; world::forgetTexture(p.filePath(r)); changed = true; }
                else ui::toast(err);
            }
        }
    }
    if (optional && !rel.empty() && ui::iconButton(x + size - 26, y - 8, 30, "i_close", red(), false, black())) { rel.clear(); changed = true; world::markDirty(); }
    return changed;
}

void scripteditor::open(const std::string& id) {
    assetId = id;
    scrollX = 0; scrollY = 0;
    dg = Drag();
    editing = nullptr;
    dd = Dropdown();
    cat = 0;
    propsOpen = false; confirmDelete = false;
}

scripteditor::Result scripteditor::frame(Project& p, float W, float H, bool& dirty) {
    P = &p;
    dirtyFlag = &dirty;
    Asset* ap = p.assetMut(assetId);
    if (!ap) return Close;
    Asset& a = *ap;
    const ui::Input& in = ui::input();
    Result result = Stay;
    slots.clear();
    pressBody = nullptr; pressScript = -1; slotPress = false;
    if (editing && !ui::anyFieldFocused()) editing = nullptr;

    // ----- la hoja de bloques -----
    gfx::rect(0, 0, W, H, hex(0x232327));
    const float ox = PW + scrollX, oy = TOP + scrollY;
    for (float gx = std::fmod(scrollX, 32.f); gx < W - PW; gx += 32)
        for (float gy = std::fmod(scrollY, 32.f); gy < H - TOP; gy += 32)
            gfx::rect(PW + gx - 1.5f, TOP + gy - 1.5f, 3, 3, hex(0x34343A), 1.5f);
    const bool overProps = propsOpen && in.mx > W - 400 && in.my > TOP;
    ui::setBlocked(dd.open || overProps);
    gfx::pushClip(PW, TOP, W - PW, H - TOP);
    for (size_t i = 0; i < a.scripts.size(); i++) {
        Script& s = a.scripts[i];
        const float x = ox + s.x, y = oy + s.y;
        drawHat(s, (int)i, x, y, true);
        drawBody(s.body, x, y + HAT, true);
    }
    if (a.scripts.empty() && !dg.on) {
        const float cx = PW + (W - PW) * 0.5f, cy = TOP + (H - TOP) * 0.45f;
        gfx::icon("u_script", cx - 40, cy - 110, 80);
        gfx::textCentered(cx, cy, "Arrastra un bloque amarillo de Eventos aquí", txt(), gfx::S24, true);
        gfx::textCentered(cx, cy + 36, "y debajo pega los bloques de lo que quieres que haga \"" + a.name + "\"", dim(), gfx::S16);
    }
    // dónde caería el bloque que se arrastra
    if (dg.on && !dg.script && in.mx > PW) {
        if (const Slot* s = nearestSlot(in.mx - dg.offX, in.my - dg.offY)) gfx::rect(s->x, s->y - 3, 140, 6, Col(1, 1, 1, 0.9f), 3);
    }
    gfx::popClip();

    // tocar un bloque: empezar a arrastrarlo (con lo que tiene adentro), o mover la hoja
    const bool overCanvas = in.mx > PW && in.my > TOP && !dd.open && !overProps;
    if (overCanvas && in.pressed[0] && !dg.on && !slotPress && !ui::anyFieldFocused()) {
        if (pressBody && pressIdx < pressBody->size()) {
            dg = Drag();
            dg.on = true;
            dg.blk = (*pressBody)[pressIdx];
            dg.fromBody = pressBody; dg.fromIdx = pressIdx;
            dg.offX = in.mx - pressBX; dg.offY = in.my - pressBY;
            pressBody->erase(pressBody->begin() + pressIdx);
            editing = nullptr;
            dirty = true;
        } else if (pressScript >= 0) {
            dg = Drag();
            dg.on = true; dg.script = true;
            dg.sc = a.scripts[pressScript];
            dg.offX = in.mx - pressBX; dg.offY = in.my - pressBY;
            a.scripts.erase(a.scripts.begin() + pressScript);
            editing = nullptr;
            dirty = true;
        } else { panning = true; panX = in.mx; panY = in.my; }
    }
    if (overCanvas && in.pressed[2]) { panning = true; panX = in.mx; panY = in.my; }
    if (panning) {
        if (!(in.down[0] || in.down[2])) panning = false;
        else { scrollX += in.mx - panX; scrollY += in.my - panY; panX = in.mx; panY = in.my; }
    }
    if (overCanvas && in.wheel != 0) scrollY += in.wheel * 50;

    // ----- la paleta de la izquierda -----
    drawPalette(H, a);
    ui::setBlocked(false);

    // ----- soltar lo que se arrastra -----
    if (dg.on) {
        const float bx = in.mx - dg.offX, by = in.my - dg.offY;
        if (in.mx < PW) {
            gfx::rect(0, TOP, PW, H - TOP, Col(0.9f, 0.25f, 0.3f, 0.35f));
            gfx::icon("i_trash", PW * 0.5f - 32, H * 0.5f - 60, 64);
            gfx::textCentered(PW * 0.5f, H * 0.5f + 30, "Suelta aquí para borrar", txt(), gfx::S19, true);
        }
        // el bloque en la mano
        gfx::shadowRect(bx, by, 160, 40, 10, 8);
        if (dg.script) {
            drawHat(dg.sc, -1, bx, by, false);
            drawBody(dg.sc.body, bx, by + HAT, false);
        } else {
            std::vector<Block> tmp{dg.blk};
            drawBlock(tmp, 0, bx, by, false);
        }
        if (!in.down[0]) {
            if (in.mx < PW) {
                ui::toast("Borrado");
            } else if (dg.script) {
                dg.sc.x = bx - ox; dg.sc.y = by - oy;
                a.scripts.push_back(dg.sc);
            } else if (const Slot* s = nearestSlot(bx, by)) {
                s->body->insert(s->body->begin() + s->idx, dg.blk);
            } else if (dg.fromBody) {
                dg.fromBody->insert(dg.fromBody->begin() + std::min(dg.fromIdx, dg.fromBody->size()), dg.blk);
                ui::toast("Pega el bloque debajo de otro bloque");
            } else {
                ui::toast(a.scripts.empty() ? "Primero pon un bloque amarillo de Eventos" : "Pega el bloque debajo de un evento amarillo");
            }
            dirty = true;
            dg = Drag();
        }
    }

    // ----- barra de arriba (como Forja 2D) -----
    gfx::rect(0, 0, W, TOP, teal());
    gfx::rect(0, TOP - 3, W, 3, black());
    if (ui::button(12, 11, 64, 42, "", mint(), black(), "i_back")) result = Close;
    gfx::rect(88, 9, 48, 48, hex(0x16374A), 10, 2, black());
    world::drawAssetThumb(p, a, 90, 11, 44, 0x16374A);
    if (ui::textField("assetname", 146, 13, 210, 40, a.name, "Nombre")) dirty = true;
    gfx::icon("u_script", 372, 15, 36);
    gfx::text(414, 22, "Bloques de Forja", txt(), gfx::S19, true);
    if (a.kind == Kind::Actor) {
        const char* teams[] = {"jugador", "enemigo", "npc"};
        const char* names[] = {"Jugador", "Enemigo", "NPC"};
        float tx = 620;
        gfx::text(tx, 24, "Es:", Col(1, 1, 1, 0.75f), gfx::S16);
        tx += 34;
        for (int i = 0; i < 3; i++) {
            const bool on = a.team == teams[i];
            const float bw = gfx::textWidth(names[i], gfx::S14, true) + 26;
            if (ui::button(tx, 15, bw, 36, names[i], on ? blue() : hex(0x16374A), Col(1, 1, 1), "", gfx::S14, true)) { a.team = teams[i]; dirty = true; }
            tx += bw + 8;
        }
    }
    if (ui::button(W - 150, 11, 136, 44, "Probar", mint(), black(), "i_play", gfx::S16, true)) result = Play;
    if (ui::button(W - 300, 11, 140, 44, "Recurso", propsOpen ? blue() : hex(0x16374A), Col(1, 1, 1), "i_gear", gfx::S16, true)) { propsOpen = !propsOpen; confirmDelete = false; }

    // ----- ajustes del recurso: tamaño, luz, modelo 3D, animaciones, borrar -----
    if (propsOpen) {
        const float pw = 380, px = W - pw - 14, py = TOP + 12, ph = H - TOP - 26;
        if (ui::hover(px, py, pw, ph)) ui::useMouse();
        gfx::shadowRect(px, py, pw, ph, 16);
        gfx::rect(px, py, pw, ph, sheet(), 16, 3, black());
        gfx::rect(px + 18, py + 16, 120, 120, card(), 12);
        world::drawAssetThumb(p, a, px + 18, py + 16, 120, 0x333336);
        gfx::text(px + 152, py + 24, gfx::ellipsize(a.name, pw - 170, gfx::S19, true), txt(), gfx::S19, true);
        gfx::text(px + 152, py + 54, kindName(a.kind), dim(), gfx::S16);
        if (!a.team.empty()) gfx::text(px + 152, py + 78, a.team, dim(), gfx::S14);
        // la lista de componentes se mueve con la rueda si no cabe
        static float propScroll = 0;
        if (ui::hover(px, py + 150, pw, ph - 220) && in.wheel != 0) propScroll = std::min(0.f, propScroll + in.wheel * 50);
        gfx::pushClip(px + 2, py + 146, pw - 4, ph - 214);
        float y = py + 156 + propScroll;
        const float yStart = y;
        auto stepper = [&](const char* label, float& v, float step, float lo, float hi, const char* zero) {
            gfx::text(px + 18, y + 10, label, txt(), gfx::S16);
            if (ui::iconButton(px + pw - 170, y, 40, "m_minus", card(), false, txt())) { v = std::max(lo, v - step); dirty = true; world::markDirty(); }
            char b[32];
            if (v <= 0 && zero) std::snprintf(b, sizeof b, "%s", zero); else std::snprintf(b, sizeof b, "%g", v);
            gfx::textCentered(px + pw - 95, y + 20, b, txt(), gfx::S16, true);
            if (ui::iconButton(px + pw - 58, y, 40, "m_plus", card(), false, txt())) { v = std::min(hi, v + step); dirty = true; world::markDirty(); }
            y += 52;
        };
        if (a.kind != Kind::Tile) stepper("Alto (en bloques)", a.size, 0.25f, 0.25f, 20.f, nullptr);
        stepper("Luz alrededor", a.light, 1.f, 0.f, 16.f, "no");
        if (a.kind == Kind::Actor) {
            stepper("Vida (golpes que aguanta)", a.hp, 1.f, 1.f, 100.f, nullptr);
            stepper("Daño que hace", a.damage, 1.f, 0.f, 20.f, "nada");
            stepper("Velocidad", a.speed, 0.5f, 0.f, 20.f, "normal");
            // sonido al morir: toca para cambiar
            gfx::text(px + 18, y + 10, "Sonido al morir", txt(), gfx::S16);
            std::vector<std::string> opts = {""};
            for (const std::string& n : sound::names()) opts.push_back(n);
            for (const std::string& f : p.sounds) opts.push_back(f);
            const std::string shownS = a.deathSound.empty() ? "ninguno" : (a.deathSound.find('/') != std::string::npos ? blocks::soundName(a.deathSound) : a.deathSound);
            if (ui::button(px + pw - 170, y, 152, 38, shownS, card(), txt(), "", gfx::S14, true)) {
                size_t k = 0;
                for (size_t q = 0; q < opts.size(); q++) if (opts[q] == a.deathSound) k = q;
                a.deathSound = opts[(k + 1) % opts.size()];
                if (!a.deathSound.empty()) sound::play(a.deathSound.find('/') != std::string::npos ? p.filePath(a.deathSound) : a.deathSound);
                dirty = true;
            }
            y += 52;
        }
        if (a.kind == Kind::Weapon) stepper("Daño que hace", a.damage, 1.f, 1.f, 20.f, nullptr);
        if (a.kind == Kind::Tile) {
            gfx::text(px + 18, y + 6, "Tu textura (PNG o JPG)", dim(), gfx::S14);
            y += 30;
            const float ts = (pw - 36 - 24) / 3;
            if (texSlot(p, "Arriba", a.textureTop, px + 18, y, ts, true)) { dirty = true; world::markDirty(); }
            if (texSlot(p, "Lados", a.texture, px + 18 + ts + 12, y, ts, false)) { dirty = true; world::markDirty(); }
            if (texSlot(p, "Abajo", a.textureBottom, px + 18 + (ts + 12) * 2, y, ts, true)) { dirty = true; world::markDirty(); }
            y += ts + 34;
            if (!a.texture.empty() && ui::button(px + 18, y, pw - 36, 38, "Volver al dibujo", card(), txt(), "", gfx::S14)) {
                a.texture.clear(); a.textureTop.clear(); a.textureBottom.clear(); dirty = true; world::markDirty();
            }
            gfx::text(px + 18, y + 48, "Se ve nítida si es chica (16x16, 32x32) y suave si es grande.", dim(), gfx::S14);
        }
        if (a.kind != Kind::Tile && a.kind != Kind::Actor) {
            // física: que ruede, se empuje y se apile
            gfx::text(px + 18, y + 10, "Física", txt(), gfx::S16);
            const char* opts[] = {"", "caja", "pelota"};
            const char* names[] = {"No", "Caja", "Pelota"};
            float fx = px + pw - 18;
            for (int i = 2; i >= 0; i--) {
                const float bw = gfx::textWidth(names[i], gfx::S14, true) + 24;
                fx -= bw;
                const bool on = a.physics == opts[i];
                if (ui::button(fx, y + 2, bw, 36, names[i], on ? blue() : card(), on ? Col(1, 1, 1) : txt(), "", gfx::S14, true)) { a.physics = opts[i]; dirty = true; }
                fx -= 6;
            }
            y += 50;
        }
        if ((a.kind == Kind::Deco || a.kind == Kind::Prop) && !a.model.empty() && a.physics.empty()) {
            // con qué choca: la forma real del modelo (se puede caminar encima), una caja, o nada
            gfx::text(px + 18, y + 10, "Colisión", txt(), gfx::S16);
            const char* opts[] = {"", "caja", "no"};
            const char* names[] = {"Forma", "Caja", "No"};
            float fx = px + pw - 18;
            for (int i = 2; i >= 0; i--) {
                const float bw = gfx::textWidth(names[i], gfx::S14, true) + 24;
                fx -= bw;
                const bool on = a.collide == opts[i];
                if (ui::button(fx, y + 2, bw, 36, names[i], on ? blue() : card(), on ? Col(1, 1, 1) : txt(), "", gfx::S14, true)) { a.collide = opts[i]; dirty = true; }
                fx -= 6;
            }
            y += 50;
        }
        if (a.kind != Kind::Tile) {
            gfx::text(px + 18, y + 6, "Modelo 3D", dim(), gfx::S14);
            gfx::text(px + 18, y + 26, a.model.empty() ? "Ninguno (usa su dibujo)" : gfx::ellipsize(files::baseName(a.model), pw - 36), txt(), gfx::S16);
            y += 56;
            if (ui::button(px + 18, y, a.model.empty() ? pw - 36 : 200, 40, a.model.empty() ? "Elegir modelo" : "Cambiar", blue(), Col(1, 1, 1), "i_folder", gfx::S14, true)) {
                const std::string f = plat::pickFile("Elige tu modelo 3D", "Modelos 3D (*.glb, *.gltf, *.obj)", "*.glb;*.gltf;*.obj");
                std::string rel, err;
                if (!f.empty()) {
                    if (packager::importModel(p, f, rel, err)) { a.model = rel; dirty = true; }
                    else ui::toast(err);
                }
            }
            if (!a.model.empty() && ui::button(px + 228, y, pw - 246, 40, "Quitar", card(), txt(), "", gfx::S14)) { a.model.clear(); dirty = true; }
            y += 54;
            if (!a.model.empty()) {
                const model::Model& m = model::get(p.modelPath(a));
                if (!m.ok) { gfx::text(px + 18, y, gfx::ellipsize("No se pudo leer: " + m.error, pw - 36, gfx::S14), red(), gfx::S14); y += 26; }
                else {
                    gfx::text(px + 18, y, std::to_string(m.tris) + " triángulos · " + std::to_string(m.anims.size()) + " animaciones", dim(), gfx::S14);
                    y += 24;
                    float ax = px + 18;
                    for (const model::Anim& an : m.anims) {
                        const float bw = gfx::textWidth(an.name, gfx::S14) + 20;
                        if (ax + bw > px + pw - 18) { ax = px + 18; y += 34; }
                        if (y > py + ph - 140) break;
                        gfx::rect(ax, y, bw, 28, hex(0x9966FF), 8, 2, black());
                        gfx::text(ax + 10, y + 5, an.name, black(), gfx::S14);
                        ax += bw + 6;
                    }
                    if (!m.anims.empty()) y += 38;
                    gfx::text(px + 18, y, "Solas en el juego: quieto, caminar, saltar, nadar", dim(), gfx::S14);
                    gfx::text(px + 18, y + 20, "(o idle, walk, jump). Otra: bloque \"Animar\".", dim(), gfx::S14);
                }
            }
        }
        gfx::popClip();
        {   // no pasarse de largo al bajar
            const float total = y + 60 - yStart;
            propScroll = std::max(propScroll, std::min(0.f, (ph - 214) - total));
        }
        if (ui::button(px + 18, py + ph - 58, pw - 36, 42, confirmDelete ? "¿Seguro? Toca otra vez" : "Borrar este recurso", red(), black(), "i_trash", gfx::S16, true)) {
            if (!confirmDelete) confirmDelete = true;
            else {
                const std::string id = a.id;
                for (Scene& sc : p.scenes) {
                    sc.objects.erase(std::remove_if(sc.objects.begin(), sc.objects.end(), [&](const Object& o) { return o.asset == id; }), sc.objects.end());
                    for (auto it = sc.blocks.begin(); it != sc.blocks.end();) it = it->second == id ? sc.blocks.erase(it) : std::next(it);
                }
                p.assets.erase(std::remove_if(p.assets.begin(), p.assets.end(), [&](const Asset& q) { return q.id == id; }), p.assets.end());
                world::markDirty();
                dirty = true;
                ui::toast("Recurso borrado");
                return Close;
            }
        }
    }

    // ----- lista desplegable -----
    if (dd.open) {
        auto opts = blocks::options(dd.type, p);
        if (opts.empty()) opts.push_back({"", dd.type == 'V' ? "(crea una variable en Datos)" : "(nada)"});
        float w = 120;
        for (auto& o : opts) w = std::max(w, gfx::textWidth(o.second, gfx::S16) + (dd.type == 'R' || dd.type == 'A' ? 70 : 30));
        const float rh = dd.type == 'R' || dd.type == 'A' ? 42 : 36;
        float h = opts.size() * rh + 10;
        float x = std::min(dd.x, W - w - 8), y = dd.y;
        if (y + h > H - 8) y = std::max(TOP, H - 8 - h);
        gfx::shadowRect(x, y, w, h, 12);
        gfx::rect(x, y, w, h, sheet(), 12, 2.5f, black());
        for (size_t i = 0; i < opts.size(); i++) {
            const float ry = y + 5 + i * rh;
            const bool over = ui::hover(x + 4, ry, w - 8, rh);
            const bool sel = dd.target && *dd.target == opts[i].first;
            if (over || sel) gfx::rect(x + 4, ry, w - 8, rh, over ? blue() : card(), 8);
            float tx = x + 14;
            if (dd.type == 'R') { gfx::art(gfx::artIndex(opts[i].first), x + 10, ry + 5, 32, 32); tx = x + 52; }
            if (dd.type == 'A') {
                const Asset* oa = p.asset(opts[i].first);
                std::string art = oa ? oa->art : "";
                if (opts[i].first == "jugador") for (const Asset& q : p.assets) if (q.team == "jugador") { art = q.art; break; }
                if (!art.empty()) gfx::art(gfx::artIndex(art), x + 10, ry + 5, 32, 32);
                tx = x + 52;
            }
            gfx::text(tx, ry + (rh - gfx::lineHeight(gfx::S16)) * 0.5f, opts[i].second, txt(), gfx::S16);
            if (ui::clicked(x + 4, ry, w - 8, rh)) {
                if (opts[i].first == "#importar") {
                    const bool music = dd.type == 'U';
                    const std::string f = plat::pickFile(music ? "Elige tu música" : "Elige tu sonido", music ? "Audio (*.mp3, *.wav)" : "Sonido (*.wav)", music ? "*.mp3;*.wav" : "*.wav");
                    std::string rel, err;
                    if (!f.empty()) {
                        if (packager::importSound(p, f, rel, err)) { if (dd.target) *dd.target = rel; dirty = true; }
                        else ui::toast(err);
                    }
                } else if (dd.target && !opts[i].first.empty()) { *dd.target = opts[i].first; dirty = true; }
                dd.open = false;
            }
        }
        if (in.pressed[0] && !ui::hover(x, y, w, h)) dd.open = false;
        ui::useMouse();
    }
    return result;
}
