// Forja 3D — ver ui.h
#include "ui.h"
#include <cmath>

namespace {
ui::Input cur;
bool used = false;
bool blocked = false;
std::string focused;           // id del campo de texto con el cursor
size_t caret = 0;
std::string toastMsg;
double toastUntil = 0;
double blinkStart = 0;

bool inside(float x, float y, float w, float h, float px, float py) { return px >= x && py >= y && px < x + w && py < y + h; }
}

void ui::beginFrame(const Input& in) {
    cur = in;
    used = false;
    if (cur.pressed[0]) { cur.pressX = cur.mx; cur.pressY = cur.my; }
    static float px = 0, py = 0;
    if (in.pressed[0]) { px = in.mx; py = in.my; }
    cur.pressX = px; cur.pressY = py;
}
void ui::endFrame() {}
const ui::Input& ui::input() { return cur; }
bool ui::mouseUsed() { return used; }
void ui::useMouse() { used = true; }
void ui::setBlocked(bool b) { blocked = b; }

bool ui::hover(float x, float y, float w, float h) { return !blocked && inside(x, y, w, h, cur.mx, cur.my); }

bool ui::clicked(float x, float y, float w, float h) {
    const bool over = hover(x, y, w, h);
    if (over && (cur.pressed[0] || cur.down[0] || cur.released[0])) used = true;
    return cur.released[0] && over && inside(x, y, w, h, cur.pressX, cur.pressY);
}

bool ui::button(float x, float y, float w, float h, const std::string& label, Col bg, Col fg, const std::string& icon, gfx::FontSize size, bool bold) {
    const bool over = hover(x, y, w, h);
    const bool pressing = over && cur.down[0] && inside(x, y, w, h, cur.pressX, cur.pressY);
    const float sink = pressing ? 2.f : 0.f;
    gfx::rect(x, y + 3, w, h, Col(0, 0, 0, 0.45f), 10);                       // la sombra dura de abajo
    Col c = over ? bg.mix(Col(1, 1, 1, bg.a), 0.12f) : bg;
    gfx::rect(x, y + sink, w, h, c, 10, 2.5f, theme::black());
    const float isz = h * 0.58f;
    float tw = gfx::textWidth(label, size, bold);
    float content = tw + (icon.empty() ? 0 : isz + (label.empty() ? 0 : 8));
    float cx = x + (w - content) * 0.5f;
    if (!icon.empty()) { gfx::icon(icon, cx, y + sink + (h - isz) * 0.5f, isz, icon[0] == 'm' ? fg : Col()); cx += isz + 8; }
    if (!label.empty()) gfx::text(cx, y + sink + (h - gfx::lineHeight(size)) * 0.5f, label, fg, size, bold);
    return clicked(x, y, w, h);
}

bool ui::sideButton(float x, float y, float w, float h, const std::string& icon, const std::string& label, Col bg, bool on) {
    const bool over = hover(x, y, w, h);
    const bool pressing = over && cur.down[0] && inside(x, y, w, h, cur.pressX, cur.pressY);
    const float sink = pressing ? 2.f : 0.f;
    Col c = on ? theme::blue() : (over ? bg.mix(Col(1, 1, 1), 0.15f) : bg);
    gfx::rect(x, y + sink, w, h, c, 6, 2.5f, theme::black());
    const float isz = h * 0.42f;
    gfx::icon(icon, x + (w - isz) * 0.5f, y + sink + h * 0.14f, isz, icon[0] == 'm' ? theme::black() : Col());
    const float tw = gfx::textWidth(label, gfx::S14);
    gfx::text(x + (w - tw) * 0.5f, y + sink + h * 0.64f, label, theme::black(), gfx::S14);
    return clicked(x, y, w, h);
}

bool ui::iconButton(float x, float y, float size, const std::string& icon, Col bg, bool on, Col tint) {
    const bool over = hover(x, y, size, size);
    Col c = on ? theme::blue() : (over ? bg.mix(Col(1, 1, 1), 0.12f) : bg);
    gfx::rect(x, y, size, size, c, 9, 2.5f, theme::black());
    const float isz = size * 0.6f;
    gfx::icon(icon, x + (size - isz) * 0.5f, y + (size - isz) * 0.5f, isz, icon[0] == 'm' ? (on ? Col() : tint) : Col());
    return clicked(x, y, size, size);
}

bool ui::tab(float x, float y, const std::string& label, bool on, float& outW) {
    const float tw = gfx::textWidth(label, gfx::S19);
    outW = tw + 28;
    const bool over = hover(x, y, outW, 40);
    gfx::text(x + 14, y + 8, label, on ? theme::txt() : (over ? theme::txt().alpha(0.8f) : theme::dim()), gfx::S19);
    if (on) gfx::rect(x + 6, y + 36, outW - 12, 4, theme::blue(), 2);
    return clicked(x, y, outW, 40);
}

bool ui::anyFieldFocused() { return !focused.empty(); }
void ui::blurFields() { focused.clear(); }
void ui::focusField(const std::string& id) { focused = id; caret = std::string::npos; blinkStart = plat::now(); }
bool ui::fieldFocused(const std::string& id) { return focused == id; }

bool ui::textField(const std::string& id, float x, float y, float w, float h, std::string& value, const std::string& hint) {
    const bool isFocused = focused == id;
    if (clicked(x, y, w, h)) { focused = id; caret = value.size(); blinkStart = plat::now(); }
    else if (cur.pressed[0] && !hover(x, y, w, h) && isFocused) focused.clear();
    bool changed = false;
    if (focused == id) {
        if (!cur.chars.empty()) { value.insert(caret, cur.chars); caret += cur.chars.size(); changed = true; blinkStart = plat::now(); }
        if (cur.keyPressed == plat::KEY_BACKSPACE && caret > 0) {
            size_t p = caret - 1;
            while (p > 0 && ((unsigned char)value[p] & 0xC0) == 0x80) p--;
            value.erase(p, caret - p); caret = p; changed = true;
        }
        if (cur.keyPressed == plat::KEY_LEFT && caret > 0) { caret--; while (caret > 0 && ((unsigned char)value[caret] & 0xC0) == 0x80) caret--; }
        if (cur.keyPressed == plat::KEY_RIGHT && caret < value.size()) { caret++; while (caret < value.size() && ((unsigned char)value[caret] & 0xC0) == 0x80) caret++; }
        if (cur.keyPressed == plat::KEY_HOME) caret = 0;
        if (cur.keyPressed == plat::KEY_END) caret = value.size();
        if (cur.keyPressed == plat::KEY_ENTER || cur.keyPressed == plat::KEY_ESCAPE) focused.clear();
    }
    if (caret > value.size()) caret = value.size();
    gfx::rect(x, y, w, h, theme::sheet(), 10, 2, focused == id ? theme::blue() : theme::black());
    const float ty = y + (h - gfx::lineHeight(gfx::S16)) * 0.5f;
    gfx::pushClip(x + 4, y, w - 8, h);
    if (value.empty() && focused != id) gfx::text(x + 12, ty, hint, theme::dim());
    gfx::text(x + 12, ty, value, theme::txt());
    if (focused == id && std::fmod(plat::now() - blinkStart, 1.0) < 0.55) {
        const float cxp = x + 12 + gfx::textWidth(value.substr(0, caret));
        gfx::rect(cxp, ty, 2, gfx::lineHeight(gfx::S16), theme::txt());
    }
    gfx::popClip();
    return changed;
}

void ui::toast(const std::string& msg) { toastMsg = msg; toastUntil = plat::now() + 2.6; }

void ui::drawToast() {
    if (toastMsg.empty() || plat::now() > toastUntil) return;
    const float k = (float)std::fmin(1.0, (toastUntil - plat::now()) * 3.0);
    const float tw = gfx::textWidth(toastMsg, gfx::S16) + 40;
    const float x = (gfx::viewW() - tw) * 0.5f, y = gfx::viewH() - 90.f;
    gfx::rect(x, y, tw, 44, Col(0.08f, 0.08f, 0.09f, 0.95f * k), 22, 2, Col(0, 0, 0, k));
    gfx::text(x + 20, y + (44 - gfx::lineHeight(gfx::S16)) * 0.5f, toastMsg, theme::txt().alpha(k));
}
