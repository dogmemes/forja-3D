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

// medidas y colores copiados del editor de scripts de Forja 2D
const float TOP = 56, ROW = 46, HAT = 54, ARM = 18, FOOT = 16, EMPTYK = 34, MID = 34, GAP = 6;
const Col CANVAS = hex(0x65CBEF), DOTS = Col(1, 1, 1, 0.25f);
const Col SBB = hex(0x1A1A1A), SBBBAR = hex(0x262626), CHIPS = hex(0x2C2C2C), CHIP = hex(0x3A3A3A), CHIPON = hex(0x33BCFF);

std::string assetId;
int cat = -1;                 // -1 = "★ Todo"
float scrollX = 24, scrollY = 24;
bool panning = false;
float panX = 0, panY = 0;
int selScript = 0;            // a qué script se agregan los bloques que se tocan abajo
bool sbbCollapsed = false;
float palScroll = 0;

// deshacer / rehacer (los scripts del recurso)
std::vector<std::vector<Script>> undoStack, redoStack;

struct Drag {
    bool on = false, script = false;
    Block blk;
    Script sc;
    float offX = 0, offY = 0;
    std::vector<Block>* fromBody = nullptr;
    size_t fromIdx = 0;
} dg;

// tocar un bloque de abajo: si se mueve, se arrastra; si no, se agrega al script elegido
struct PalPress { bool on = false; int def = -1; float x = 0, y = 0, bx = 0, by = 0; } pp;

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

// colores de Forja 2D: azul = normal, naranja = esperas y ciclos que se repiten solos, rojo = salida, verde = eventos
struct BlkCol { Col fill, slot; };
BlkCol colorOf(const blocks::Def& d) {
    const std::string op = d.op;
    if (d.hat) return {hex(0x65EF99), hex(0x49CF7B)};
    if (op == "wait" || op == "forever" || op == "until" || op == "waituntil") return {hex(0xFFCC66), hex(0xCC7700)};
    if (op == "stopthis" || op == "destroy" || op == "lose") return {hex(0xFF546C), hex(0xE2001A)};
    return {hex(0x66CDFF), hex(0x009BE6)};
}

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

const char* LISTS = "VAKDCSRPMHOU";
std::string slotText(char type, const std::string& v) {
    std::string s = blocks::shown(type, v, *P);
    return s.empty() ? " " : s;
}
float slotW(char type, const std::string& v) {
    const bool list = std::string(LISTS).find(type) != std::string::npos;
    return std::max(34.f, gfx::textWidth(slotText(type, v), gfx::S16, true) + (list ? 34 : 18));
}

float rowWidth(const std::vector<std::string>& args, const blocks::Def& d) {
    const auto parts = splitLabel(d.label);
    float w = 12;
    for (size_t i = 0; i < parts.size(); i++) {
        w += gfx::textWidth(parts[i], gfx::S16, true);
        if (i < parts.size() - 1) {
            const char t = d.types[i];
            w += slotW(t, i < args.size() ? args[i] : "") + 12;
        }
    }
    return std::max(w + 12, d.hat ? 220.f : 180.f);   // como .sb { min-width: 180px }
}

float measureBody(const std::vector<Block>& body);
float bodyWidth(const std::vector<Block>& body);
float blockWidth(const Block& b) {
    const blocks::Def* d = blocks::find(b.op);
    if (!d) return 180;
    float w = rowWidth(b.args, *d);
    if (d->wraps) w = std::max(w, ARM + 10 + std::max(150.f, bodyWidth(b.kids)) + 8);
    if (d->wraps2) w = std::max(w, ARM + 10 + std::max(150.f, bodyWidth(b.kids2)) + 8);
    return w;
}
float bodyWidth(const std::vector<Block>& body) {
    float w = 0;
    for (const Block& b : body) w = std::max(w, blockWidth(b));
    return w;
}
float inner(const std::vector<Block>& kids) { return std::max(EMPTYK, measureBody(kids) + 4); }
float measureBlock(const Block& b) {
    const blocks::Def* d = blocks::find(b.op);
    if (d && d->wraps2) return ROW + inner(b.kids) + MID + inner(b.kids2) + FOOT;
    if (d && d->wraps) return ROW + inner(b.kids) + FOOT;
    return ROW;
}
float measureBody(const std::vector<Block>& body) {
    float h = 0;
    for (const Block& b : body) h += measureBlock(b) + GAP;
    return h;
}

// el texto y las casillas blancas de un bloque (como las "pills" de Forja 2D)
void drawRow(std::vector<std::string>& args, const blocks::Def& d, float x, float y, float h, bool interactive, Col slotCol) {
    while (args.size() < std::string(d.types).size()) args.push_back("");
    const auto parts = splitLabel(d.label);
    const float ty = y + (h - gfx::lineHeight(gfx::S16)) * 0.5f;
    float cx = x + 12;
    for (size_t i = 0; i < parts.size(); i++) {
        if (!parts[i].empty()) { gfx::text(cx, ty, parts[i], black(), gfx::S16, true); cx += gfx::textWidth(parts[i], gfx::S16, true); }
        if (i >= parts.size() - 1) break;
        cx += 6;
        const char t = d.types[i];
        std::string& v = args[i];
        const float sw = slotW(t, v), sh = 30, sy = y + (h - sh) * 0.5f;
        const bool list = std::string(LISTS).find(t) != std::string::npos;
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
        gfx::rect(cx, sy, sw, sh, over ? hex(0xEAF7FF) : Col(1, 1, 1), 10, 2, slotCol);
        gfx::text(cx + 8, sy + (sh - gfx::lineHeight(gfx::S16)) * 0.5f, slotText(t, v), black(), gfx::S16, true);
        if (list) {
            // la flechita gris de las listas
            gfx::rect(cx + sw - 22, sy + 7, 16, 16, hex(0xE6E6E6), 8);
            gfx::icon("m_down", cx + sw - 20, sy + 9, 12, hex(0x888888));
        }
        if (interactive) {
            if (over && ui::input().pressed[0]) slotPress = true;
            if (ui::clicked(cx, sy, sw, sh)) {
                undoStack.push_back(P->assetMut(assetId)->scripts); redoStack.clear();
                if (list) { dd.open = true; dd.target = &v; dd.type = t; dd.x = cx; dd.y = sy + sh + 4; }
                else { editing = &v; editId = idb; ui::focusField(idb); }
            }
        }
        cx += sw + 6;
    }
}

// un bloque con borde negro, esquinas redondas y la sombrita de abajo
void blockBox(float x, float y, float w, float h, Col c, float r) {
    gfx::rect(x, y + 3, w, h, Col(0, 0, 0, 0.42f), r);
    gfx::rect(x, y, w, h, c, r, 2, black());
}

float drawBody(std::vector<Block>& body, float x, float y, bool interactive);

float drawBlock(std::vector<Block>& body, size_t idx, float x, float y, bool interactive) {
    Block& b = body[idx];
    const blocks::Def* d = blocks::find(b.op);
    if (!d) {
        blockBox(x, y, 180, ROW, hex(0xCCCCCC), 12);
        gfx::text(x + 12, y + 14, "Bloque viejo", black(), gfx::S16, true);
        return ROW;
    }
    const BlkCol c = colorOf(*d);
    const float w = blockWidth(b);
    const float h = measureBlock(b);
    blockBox(x, y, w, h, c.fill, 12);
    if (d->wraps) {
        // el hueco de adentro (como .cbody: blanco transparente)
        const float k1 = inner(b.kids);
        gfx::rect(x + ARM, y + ROW, w - ARM - 2, k1, Col(1, 1, 1, 0.19f), 10);
        if (b.kids.empty()) gfx::text(x + ARM + 12, y + ROW + (k1 - gfx::lineHeight(gfx::S14)) * 0.5f, "pon bloques aquí", Col(0, 0, 0, 0.45f), gfx::S14);
        if (d->wraps2) {
            const float my = y + ROW + k1, k2 = inner(b.kids2);
            gfx::text(x + 12, my + (MID - gfx::lineHeight(gfx::S16)) * 0.5f, "si no", black(), gfx::S16, true);
            gfx::rect(x + ARM, my + MID, w - ARM - 2, k2, Col(1, 1, 1, 0.19f), 10);
            if (b.kids2.empty()) gfx::text(x + ARM + 12, my + MID + (k2 - gfx::lineHeight(gfx::S14)) * 0.5f, "pon bloques aquí", Col(0, 0, 0, 0.45f), gfx::S14);
        }
    }
    drawRow(b.args, *d, x, y, ROW, interactive, c.slot);
    if (interactive && !dg.on && ui::input().pressed[0] && ui::hover(x, y, w, ROW) && !slotPress) {
        pressBody = &body; pressIdx = idx; pressBX = x; pressBY = y;
    }
    if (d->wraps) {
        drawBody(b.kids, x + ARM + 8, y + ROW + 4, interactive);
        if (d->wraps2) drawBody(b.kids2, x + ARM + 8, y + ROW + inner(b.kids) + MID + 4, interactive);
    }
    return h;
}

float drawBody(std::vector<Block>& body, float x, float y, bool interactive) {
    const float y0 = y;
    for (size_t i = 0; i < body.size(); i++) {
        if (interactive) slots.push_back({&body, i, x, y});
        y += drawBlock(body, i, x, y, interactive) + GAP;
    }
    if (interactive) slots.push_back({&body, body.size(), x, y});
    return y - y0;
}

// la cabecera verde del script (el evento)
void drawHat(Script& s, int index, float x, float y, bool interactive, bool selected) {
    const blocks::Def* d = blocks::find(s.event);
    if (!d) return;
    const float w = std::max(rowWidth(s.args, *d) + 14, bodyWidth(s.body));
    const BlkCol c = colorOf(*d);
    if (selected) gfx::rect(x - 5, y - 5, w + 10, HAT + 10, Col(1, 1, 1), 19);
    blockBox(x, y, w, HAT, c.fill, 16);
    drawRow(s.args, *d, x + 2, y, HAT, interactive, c.slot);
    if (interactive && !dg.on && ui::input().pressed[0] && ui::hover(x, y, w, HAT) && !slotPress) {
        pressScript = index; pressBX = x; pressBY = y;
        pressBody = nullptr;
    }
}

// el script completo: cabecera, bloques y el lugar vacío para agregar
void drawScript(Script& s, int index, float x, float y, bool interactive, bool selected) {
    drawHat(s, index, x, y, interactive, selected);
    const float by = y + HAT + 8;
    if (s.body.empty()) {
        gfx::rect(x, by, 300, 40, Col(1, 1, 1, 0.19f), 10, 2, Col(0, 0, 0, 0.25f));
        gfx::text(x + 12, by + (40 - gfx::lineHeight(gfx::S14)) * 0.5f, "Toca un bloque de abajo o arrástralo aquí", Col(0, 0, 0, 0.55f), gfx::S14);
        if (interactive) slots.push_back({&s.body, 0, x, by});
    } else drawBody(s.body, x, by, interactive);
}

// cuando se arrastra un bloque suelto, a qué hueco iría
const Slot* nearestSlot(float bx, float by) {
    const Slot* best = nullptr;
    float bd = 50;
    for (const Slot& s : slots) {
        const float d = std::hypot(bx - s.x, by - s.y);
        if (d < bd) { bd = d; best = &s; }
    }
    return best;
}

float sbbHeight(float H) { return sbbCollapsed ? 46.f : std::round(H * 0.42f); }

// ----- la caja de bloques de abajo (SelectBlockBox de Forja 2D) -----
void drawPalette(float W, float H, Asset& a) {
    const ui::Input& in = ui::input();
    const float hh = sbbHeight(H), y0 = H - hh;
    gfx::rect(0, y0, W, hh, SBB);
    gfx::rect(0, y0, W, 28, SBBBAR);
    gfx::rect(W * 0.5f - 25, y0 + 12, 50, 4, hex(0x4D4D4D), 2);
    if (ui::clicked(0, y0, W, 28)) sbbCollapsed = !sbbCollapsed;
    if (sbbCollapsed) return;
    // categorías como chips (★ Todo, Eventos, Movimiento...)
    const auto& cats = blocks::categories();
    float cx = 10, cy = y0 + 34;
    const float chipH = 32;
    std::vector<std::pair<int, std::string>> chips = {{-1, "Todo"}};
    for (int i = 0; i < (int)cats.size(); i++) chips.push_back({i, cats[i].name});
    float rowsH = chipH + 12;
    {   // cuántas filas
        float tx = 10;
        for (auto& c : chips) { const float cw = gfx::textWidth(c.second, gfx::S14, true) + 28; if (tx + cw > W - 10) { tx = 10; rowsH += chipH + 6; } tx += cw + 6; }
    }
    gfx::rect(0, y0 + 28, W, rowsH, CHIPS);
    gfx::rect(0, y0 + 28 + rowsH - 2, W, 2, black());
    for (auto& c : chips) {
        const float cw = gfx::textWidth(c.second, gfx::S14, true) + 28;
        if (cx + cw > W - 10) { cx = 10; cy += chipH + 6; }
        const bool on = cat == c.first;
        gfx::rect(cx, cy, cw, chipH, on ? CHIPON : CHIP, 16, 2, black());
        gfx::textCentered(cx + cw * 0.5f, cy + chipH * 0.5f, c.second, on ? black() : hex(0xCCCCCC), gfx::S14, on || c.first < 0);
        if (ui::clicked(cx, cy, cw, chipH)) { cat = c.first; palScroll = 0; }
        cx += cw + 6;
    }
    // la lista de bloques, por categoría
    const float by0 = y0 + 28 + rowsH, bh = hh - 28 - rowsH;
    if (in.my > by0 && in.wheel != 0) palScroll = std::min(0.f, palScroll + in.wheel * 60);
    gfx::pushClip(0, by0, W, bh);
    float y = by0 + 6 + palScroll;
    const auto& defs = blocks::defs();
    for (int ci = 0; ci < (int)cats.size(); ci++) {
        if (cat >= 0 && cat != ci) continue;
        gfx::text(14, y + 6, cats[ci].name, hex(0xBEBEBE), gfx::S14);
        y += 30;
        for (int di = 0; di < (int)defs.size(); di++) {
            const blocks::Def& d = defs[di];
            if (d.cat != ci) continue;
            Block b = blocks::make(d);
            const float x = 14;
            float h;
            if (d.hat) {
                Script s; s.event = d.op; s.args = b.args;
                if (y < H && y + HAT > by0) drawHat(s, -1, x, y, false, false);
                h = HAT;
            } else {
                std::vector<Block> tmp{b};
                h = measureBlock(b);
                if (y < H && y + h > by0) drawBlock(tmp, 0, x, y, false);
            }
            const float w = d.hat ? rowWidth(b.args, d) + 14 : blockWidth(b);
            if (!dg.on && !pp.on && in.pressed[0] && in.my > by0 && ui::hover(x, y, w, d.hat ? HAT : ROW)) {
                pp.on = true; pp.def = di; pp.x = in.mx; pp.y = in.my; pp.bx = x; pp.by = y;
                ui::useMouse();
            }
            y += h + GAP + 4;
        }
    }
    gfx::popClip();
    {   // que no se pase de largo
        const float total = y - (by0 + 6 + palScroll);
        palScroll = std::max(palScroll, std::min(0.f, bh - 20 - total));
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
    if (id != assetId) { undoStack.clear(); redoStack.clear(); }
    assetId = id;
    scrollX = 24; scrollY = 24;
    selScript = 0;
    pp = PalPress();
    dg = Drag();
    editing = nullptr;
    dd = Dropdown();
    cat = -1;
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

    // ----- la hoja de bloques (azul con puntitos, como Forja 2D) -----
    const float sbbH = sbbHeight(H), canvasB = H - sbbH;
    gfx::rect(0, TOP, W, canvasB - TOP, CANVAS);
    for (float gx = std::fmod(scrollX, 24.f); gx < W; gx += 24)
        for (float gy = std::fmod(scrollY, 24.f); gy < canvasB - TOP; gy += 24)
            gfx::rect(gx - 1.6f, TOP + gy - 1.6f, 3.2f, 3.2f, DOTS, 1.6f);
    const float ox = scrollX, oy = TOP + scrollY;
    const float colX = W - 14 - 60;                       // la columna de botones de la derecha
    const bool overProps = propsOpen && in.mx > colX - 400 && in.mx < colX && in.my > TOP && in.my < canvasB;
    const bool overCol = in.mx > colX - 4 && in.my > TOP && in.my < canvasB;
    ui::setBlocked(dd.open || overProps || overCol);
    gfx::pushClip(0, TOP, W, canvasB - TOP);
    if (selScript >= (int)a.scripts.size()) selScript = (int)a.scripts.size() - 1;
    for (size_t i = 0; i < a.scripts.size(); i++) {
        Script& s = a.scripts[i];
        drawScript(s, (int)i, ox + s.x, oy + s.y, true, (int)i == selScript && a.scripts.size() > 1);
    }
    if (a.scripts.empty() && !dg.on) {
        const float cx = W * 0.5f, cy = TOP + (canvasB - TOP) * 0.42f;
        gfx::rect(cx - 260, cy - 50, 520, 100, Col(1, 1, 1, 0.22f), 14, 2, Col(0, 0, 0, 0.25f));
        gfx::textCentered(cx, cy - 14, "Toca un evento verde de abajo (o arrástralo aquí)", black(), gfx::S19, true);
        gfx::textCentered(cx, cy + 18, "y debajo pon lo que quieres que haga \"" + a.name + "\"", Col(0, 0, 0, 0.6f), gfx::S16);
    }
    // dónde caería el bloque que se arrastra
    if (dg.on && !dg.script && in.my < canvasB) {
        if (const Slot* s = nearestSlot(in.mx - dg.offX, in.my - dg.offY)) gfx::rect(s->x, s->y - 4, 180, 5, Col(1, 1, 1), 2.5f);
    }
    gfx::popClip();

    // tocar un bloque: empezar a arrastrarlo (con lo que tiene adentro), o mover la hoja
    const bool overCanvas = in.my > TOP && in.my < canvasB && !dd.open && !overProps && !overCol;
    if (overCanvas && in.pressed[0] && !dg.on && !slotPress && !ui::anyFieldFocused()) {
        if (pressBody && pressIdx < pressBody->size()) {
            undoStack.push_back(a.scripts); redoStack.clear();
            dg = Drag();
            dg.on = true;
            dg.blk = (*pressBody)[pressIdx];
            dg.fromBody = pressBody; dg.fromIdx = pressIdx;
            dg.offX = in.mx - pressBX; dg.offY = in.my - pressBY;
            pressBody->erase(pressBody->begin() + pressIdx);
            editing = nullptr;
            dirty = true;
        } else if (pressScript >= 0) {
            undoStack.push_back(a.scripts); redoStack.clear();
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

    // ----- la caja de bloques de abajo -----
    drawPalette(W, H, a);
    ui::setBlocked(false);
    // tocar un bloque de abajo: si se arrastra, se lleva; si no, se agrega al script elegido
    if (pp.on) {
        const blocks::Def& d = blocks::defs()[pp.def];
        if (std::hypot(in.mx - pp.x, in.my - pp.y) > 6) {
            undoStack.push_back(a.scripts); redoStack.clear();
            Block b = blocks::make(d);
            dg = Drag();
            dg.on = true;
            dg.offX = pp.x - pp.bx; dg.offY = pp.y - pp.by;
            if (d.hat) { dg.script = true; dg.sc.event = d.op; dg.sc.args = b.args; }
            else dg.blk = b;
            pp.on = false;
        } else if (!in.down[0]) {
            undoStack.push_back(a.scripts); redoStack.clear();
            Block b = blocks::make(d);
            if (d.hat) {
                Script sc; sc.event = d.op; sc.args = b.args;
                float yy = 24;
                for (const Script& q : a.scripts) yy = std::max(yy, q.y + HAT + 8 + std::max(40.f, measureBody(q.body)) + 30);
                sc.x = 24; sc.y = yy;
                a.scripts.push_back(sc);
                selScript = (int)a.scripts.size() - 1;
                scrollY = std::min(scrollY, (canvasB - TOP) * 0.5f - yy);
            } else if (a.scripts.empty()) {
                ui::toast("Primero toca un evento verde (por ejemplo \"Al empezar\")");
                undoStack.pop_back();
            } else {
                a.scripts[std::max(0, selScript)].body.push_back(b);
            }
            dirty = true;
            pp.on = false;
        }
    }

    // ----- soltar lo que se arrastra (con la papelera, como Forja 2D) -----
    if (dg.on) {
        const float bx = in.mx - dg.offX, by = in.my - dg.offY;
        const float tr = 37, tx = W - 16 - tr, ty = canvasB - 16 - tr;
        const bool hot = std::hypot(in.mx - tx, in.my - ty) < tr + 10 || in.my > canvasB;
        gfx::rect(tx - tr * (hot ? 1.25f : 1.f), ty - tr * (hot ? 1.25f : 1.f), tr * 2 * (hot ? 1.25f : 1.f), tr * 2 * (hot ? 1.25f : 1.f), hot ? hex(0xE2001A) : Col(0, 0, 0, 0.8f), tr * (hot ? 1.25f : 1.f));
        gfx::icon("i_trash", tx - 16, ty - 20, 32, Col(1, 1, 1));
        // el bloque en la mano
        if (dg.script) drawScript(dg.sc, -1, bx, by, false, false);
        else { std::vector<Block> tmp{dg.blk}; drawBlock(tmp, 0, bx, by, false); }
        if (!in.down[0]) {
            if (hot) {
                ui::toast("Borrado");
            } else if (dg.script) {
                dg.sc.x = bx - ox; dg.sc.y = by - oy;
                a.scripts.push_back(dg.sc);
                selScript = (int)a.scripts.size() - 1;
            } else if (const Slot* s = nearestSlot(bx, by)) {
                s->body->insert(s->body->begin() + s->idx, dg.blk);
            } else if (dg.fromBody) {
                dg.fromBody->insert(dg.fromBody->begin() + std::min(dg.fromIdx, dg.fromBody->size()), dg.blk);
                ui::toast("Pon el bloque debajo de otro bloque");
            } else if (!a.scripts.empty()) {
                a.scripts[std::max(0, selScript)].body.push_back(dg.blk);
            } else {
                ui::toast("Primero pon un evento verde (por ejemplo \"Al empezar\")");
            }
            dirty = true;
            dg = Drag();
        }
    }

    // ----- barra negra de arriba: volver, deshacer / rehacer y el nombre -----
    gfx::rect(0, 0, W, TOP, black());
    if (ui::button(10, 8, 64, 40, "", mint(), black(), "i_back")) result = Close;
    auto doUndo = [&]() { if (undoStack.empty()) return; redoStack.push_back(a.scripts); a.scripts = undoStack.back(); undoStack.pop_back(); editing = nullptr; dd.open = false; dirty = true; };
    auto doRedo = [&]() { if (redoStack.empty()) return; undoStack.push_back(a.scripts); a.scripts = redoStack.back(); redoStack.pop_back(); editing = nullptr; dd.open = false; dirty = true; };
    // las flechas azules de deshacer y rehacer (como en Forja 2D)
    const Col ua = undoStack.empty() ? hex(0x00AAFF).alpha(0.35f) : hex(0x00AAFF), ra = redoStack.empty() ? hex(0x00AAFF).alpha(0.35f) : hex(0x00AAFF);
    gfx::icon("i_deshacer", W * 0.5f - 44, 14, 28, Col(1, 1, 1, ua.a));
    gfx::iconFlipped("i_deshacer", W * 0.5f + 16, 14, 28, Col(1, 1, 1, ra.a));
    if (ui::clicked(W * 0.5f - 50, 6, 40, 44)) doUndo();
    if (ui::clicked(W * 0.5f + 10, 6, 40, 44)) doRedo();
    if (in.ctrl && in.keyPressed == 'Z' && !ui::anyFieldFocused()) doUndo();
    if (in.ctrl && in.keyPressed == 'Y' && !ui::anyFieldFocused()) doRedo();
    {
        const std::string rest = " · Bloques de Forja";
        const float rw = gfx::textWidth(rest, gfx::S14), nw = gfx::textWidth(a.name, gfx::S14, true);
        const float tx = W - 14 - rw - nw, ty = (TOP - gfx::lineHeight(gfx::S14)) * 0.5f;
        gfx::text(tx, ty, a.name, Col(1, 1, 1), gfx::S14, true);
        gfx::text(tx + nw, ty, rest, hex(0xBBBBBB), gfx::S14);
    }

    // ----- columna de botones de la derecha (Ajustes, Guardar, Probar) -----
    {
        float by = TOP + (canvasB - TOP) * 0.18f;
        if (ui::sideButton(colX, by, 60, 60, "i_gear", "Ajustes", mint(), propsOpen)) { propsOpen = !propsOpen; confirmDelete = false; }
        by += 68;
        if (ui::sideButton(colX, by, 60, 60, "i_save", "Guardar")) result = Save;
        by += 68;
        if (ui::sideButton(colX, by, 60, 60, "i_play", "Probar")) result = Play;
    }

    // ----- ajustes del recurso: tamaño, luz, modelo 3D, animaciones, borrar -----
    if (propsOpen) {
        const float pw = 380, px = colX - pw - 12, py = TOP + 12, ph = std::max(300.f, canvasB - TOP - 24);
        if (ui::hover(px, py, pw, ph)) ui::useMouse();
        gfx::shadowRect(px, py, pw, ph, 16);
        gfx::rect(px, py, pw, ph, sheet(), 16, 3, black());
        gfx::rect(px + 18, py + 16, 120, 120, card(), 12);
        world::drawAssetThumb(p, a, px + 18, py + 16, 120, 0x333336);
        if (ui::textField("assetname", px + 152, py + 18, pw - 170, 38, a.name, "Nombre")) dirty = true;
        gfx::text(px + 152, py + 64, kindName(a.kind), dim(), gfx::S16);
        if (a.kind == Kind::Actor) {
            const char* teams[] = {"jugador", "enemigo", "npc"};
            const char* names[] = {"Jugador", "Enemigo", "NPC"};
            float tx = px + 152;
            for (int i = 0; i < 3; i++) {
                const bool on = a.team == teams[i];
                const float bw = gfx::textWidth(names[i], gfx::S14, true) + 16;
                if (ui::button(tx, py + 94, bw, 32, names[i], on ? blue() : card(), on ? Col(1, 1, 1) : txt(), "", gfx::S14, true)) { a.team = teams[i]; dirty = true; }
                tx += bw + 4;
            }
        }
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
        if (h > H - TOP - 16) { h = H - TOP - 16; y = TOP + 8; }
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
