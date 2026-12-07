// Forja 3D — el programa: abre la ventana, carga OpenGL y dibuja el editor cada cuadro.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "editor.h"
#include "gfx.h"
#include "glapi.h"
#include "plat.h"
#include "png.h"
#include "project.h"
#include "ui.h"
#include "world.h"
#include "game.h"
#include "packager.h"

static void appendUtf8(std::string& s, unsigned c) {
    if (c < 0x80) s += (char)c;
    else if (c < 0x800) { s += (char)(0xC0 | (c >> 6)); s += (char)(0x80 | (c & 63)); }
    else { s += (char)(0xE0 | (c >> 12)); s += (char)(0x80 | ((c >> 6) & 63)); s += (char)(0x80 | (c & 63)); }
}

int main(int, char**) {
    if (!plat::init("Forja 3D", 1366, 768)) { std::fprintf(stderr, "No se pudo abrir la ventana con OpenGL 3.3\n"); return 1; }
    if (!fglLoad() || !gfx::init() || !world::init()) { std::fprintf(stderr, "No se pudo preparar el dibujo\n"); return 1; }
    editor::init();

    // ¿este programa es un juego exportado? entonces se juega directo, sin editor
    Project embedded;
    const bool standalone = packager::loadEmbedded(embedded);
    if (standalone) {
        plat::setTitle(embedded.name);
        game::setStandalone(true);
        game::start(embedded, embedded.startScene);
    }

    // capturas automáticas (para revisar cómo se ve): FORJA_CAPTURA=archivo.png FORJA_PANTALLA=hub|nuevo|tablero|mapa
    const char* shot = std::getenv("FORJA_CAPTURA");
    const char* what = std::getenv("FORJA_PANTALLA");
    if (std::getenv("FORJA_DEMO")) {
        // crea proyectos de ejemplo si no hay (para las capturas)
        if (listProjects().empty()) {
            for (const char* t : {"plataformas", "primera", "rpg"}) {
                Project p = makeTemplate(t, "ejemplo", std::string(t) == "plataformas" ? "Mi primer juego" : (std::string(t) == "primera" ? "Aventura" : "Aldea"));
                saveProject(p);
            }
        }
    }
    if (what && !standalone) editor::debugOpen(what);
    int frames = 0;
    const int shotFrame = std::getenv("FORJA_CUADRO") ? std::atoi(std::getenv("FORJA_CUADRO")) : 4;

    ui::Input in;
    float k = 1.f;   // tamaño de la interfaz
    bool running = true;
    while (running) {
        for (int b = 0; b < 3; b++) { in.pressed[b] = false; in.released[b] = false; }
        in.wheel = 0; in.chars.clear(); in.keyPressed = 0;
        plat::Event e;
        while (plat::poll(e)) {
            switch (e.type) {
                case plat::Event::QUIT: if (standalone || editor::wantsQuit()) running = false; break;
                case plat::Event::MOUSE_MOVE: in.mx = e.x / k; in.my = e.y / k; break;
                case plat::Event::MOUSE_DOWN: in.mx = e.x / k; in.my = e.y / k; in.down[e.button] = true; in.pressed[e.button] = true; break;
                case plat::Event::MOUSE_UP: in.mx = e.x / k; in.my = e.y / k; in.down[e.button] = false; in.released[e.button] = true; break;
                case plat::Event::WHEEL: in.wheel += e.wheel; break;
                case plat::Event::CHAR: appendUtf8(in.chars, e.ch); break;
                case plat::Event::KEY_DOWN: in.keyPressed = e.key; in.ctrl = e.ctrl; in.shift = e.shift; break;
                case plat::Event::KEY_UP: in.ctrl = e.ctrl; in.shift = e.shift; break;
                default: break;
            }
        }
        in.ctrl = plat::keyDown(plat::KEY_CTRL);
        in.shift = plat::keyDown(plat::KEY_SHIFT);
        int w, h;
        plat::size(w, h);
        if (w < 1 || h < 1) { plat::swap(); continue; }
        glClearColor(0.08f, 0.08f, 0.09f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        k = standalone ? 1.f : editor::uiScale();
        gfx::begin(w, h, k);
        ui::beginFrame(in);
        if (standalone) { if (!game::frame((float)gfx::viewW(), (float)gfx::viewH(), ui::input())) running = false; ui::drawToast(); }
        else editor::frame(gfx::viewW(), gfx::viewH());
        ui::endFrame();
        gfx::end();
        if (shot && ++frames == shotFrame) {
            std::vector<uint8_t> px((size_t)w * h * 4);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
            plat::writeFile(shot, pngEncode(w, h, px.data(), true));
            running = false;
        }
        plat::swap();
    }
    plat::shutdown();
    return 0;
}
