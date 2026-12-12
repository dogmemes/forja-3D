// Forja 3D — ver blocks.h
#include "blocks.h"
#include "sound.h"

const std::vector<blocks::Category>& blocks::categories() {
    static const std::vector<Category> c = {
        {"Eventos", 0xFFC93C, "m_play"},
        {"Movimiento", 0x4C97FF, "m_p_move"},
        {"Control", 0xFFAB19, "m_reorder"},
        {"Datos", 0xFF6680, "m_num"},
        {"Apariencia", 0x9966FF, "m_eye"},
        {"Escena", 0x59C059, "m_star"},
    };
    return c;
}

const std::vector<blocks::Def>& blocks::defs() {
    static const std::vector<Def> d = {
        // Eventos
        {"start", 0, "Al empezar", "", {}, true},
        {"tick", 0, "Siempre (cada momento)", "", {}, true},
        {"every", 0, "Cada {} segundos", "N", {"1"}, true},
        {"touch", 0, "Al tocar {}", "A", {"jugador"}, true},
        {"key", 0, "Al apretar {}", "K", {"Espacio"}, true},
        {"die", 0, "Al ser destruido", "", {}, true},
        // Movimiento
        {"walk", 1, "Caminar hacia {} velocidad {}", "DN", {"derecha", "3"}},
        {"stop", 1, "Detenerse", "", {}},
        {"jump", 1, "Saltar con fuerza {}", "N", {"10"}},
        {"follow", 1, "Seguir al jugador velocidad {}", "N", {"2"}},
        {"face", 1, "Mirar al jugador", "", {}},
        {"push", 1, "Empujar hacia {} fuerza {}", "DN", {"adelante", "8"}},
        {"turn", 1, "Girar {} grados", "N", {"90"}},
        {"moveby", 1, "Moverse {} bloques hacia {}", "ND", {"1", "arriba"}},
        {"goto", 1, "Ir a x {} y {} z {}", "NNN", {"0", "2", "0"}},
        // Control
        {"wait", 2, "Esperar {} segundos", "N", {"1"}},
        {"repeat", 2, "Repetir {} veces", "N", {"3"}, false, true},
        {"forever", 2, "Por siempre", "", {}, false, true},
        {"if", 2, "Si {} {} {}", "VCN", {"monedas", "=", "5"}, false, true},
        {"iftouch", 2, "Si toca {}", "A", {"jugador"}, false, true},
        {"ifkey", 2, "Si está apretada {}", "K", {"Espacio"}, false, true},
        // Datos
        {"set", 3, "Fijar {} a {}", "VN", {"monedas", "0"}},
        {"add", 3, "Sumar {} a {}", "NV", {"1", "monedas"}},
        {"mult", 3, "Multiplicar {} por {}", "VN", {"puntos", "2"}},
        {"random", 3, "Fijar {} al azar entre {} y {}", "VNN", {"puntos", "1", "10"}},
        // Apariencia
        {"say", 4, "Decir {} por {} s", "TN", {"¡Hola!", "2"}},
        {"art", 4, "Cambiar dibujo a {}", "R", {"heroe"}},
        {"size", 4, "Tamaño {}", "N", {"1.5"}},
        {"hide", 4, "Esconderse", "", {}},
        {"show", 4, "Mostrarse", "", {}},
        {"anim", 4, "Animar {}", "T", {"caminar"}},
        {"ragdoll", 4, "Caer como muñeco (ragdoll)", "", {}},
        {"particles", 4, "Echar chispas {}", "P", {"amarillo"}},
        // Escena
        {"shoot", 5, "Disparar {}", "A", {"bola_fuego"}},
        {"spawn", 5, "Crear {} aquí", "A", {"moneda"}},
        {"destroy", 5, "Destruirse", "", {}},
        {"message", 5, "Mostrar mensaje {}", "T", {"¡Muy bien!"}},
        {"win", 5, "Ganar el juego", "", {}},
        {"lose", 5, "Perder el juego", "", {}},
        {"scene", 5, "Ir a la escena {}", "S", {""}},
        {"sound", 5, "Sonar {}", "M", {"moneda"}},
        {"shake", 5, "Sacudir la cámara {} s", "N", {"0.5"}},
        {"daytime", 5, "Poner la hora {}", "H", {"noche"}},
    };
    return d;
}

const blocks::Def* blocks::find(const std::string& op) {
    for (const Def& d : defs()) if (op == d.op) return &d;
    return nullptr;
}

Col blocks::color(const Def& d) { return hex(categories()[d.cat].color); }

std::vector<std::pair<std::string, std::string>> blocks::options(char type, const Project& p) {
    std::vector<std::pair<std::string, std::string>> o;
    switch (type) {
        case 'D': for (const char* s : {"derecha", "izquierda", "adelante", "atrás", "arriba", "abajo"}) o.push_back({s, s}); break;
        case 'K': for (const char* s : {"Espacio", "Arriba", "Abajo", "Izquierda", "Derecha", "Enter", "Z", "X", "C", "E", "F", "Q", "R"}) o.push_back({s, s}); break;
        case 'C': o = {{"=", "="}, {"<", "<"}, {">", ">"}}; break;
        case 'P': for (const char* c : {"amarillo", "rojo", "azul", "verde", "blanco", "morado", "naranja"}) o.push_back({c, c}); break;
        case 'M': for (const std::string& n : sound::names()) o.push_back({n, n}); break;
        case 'H': o = {{"dia", "día"}, {"tarde", "tarde"}, {"noche", "noche"}}; break;
        case 'V': for (const Var& v : p.vars) o.push_back({v.name, v.name}); break;
        case 'A':
            o.push_back({"jugador", "Jugador"});
            for (const Asset& a : p.assets) if (a.kind != Kind::Tile) o.push_back({a.id, a.name});
            break;
        case 'S': for (const Scene& s : p.scenes) o.push_back({s.name, s.name}); break;
        case 'R': for (int i = 0; i < gfx::artCount(); i++) o.push_back({gfx::artName(i), gfx::artName(i)}); break;
        default: break;
    }
    return o;
}

std::string blocks::shown(char type, const std::string& value, const Project& p) {
    if (type == 'A') {
        if (value == "jugador") return "Jugador";
        if (const Asset* a = p.asset(value)) return a->name;
    }
    if (type == 'H' && value == "dia") return "día";
    if (value.empty()) return type == 'S' ? "elige" : "";
    return value;
}

Block blocks::make(const Def& d) {
    Block b;
    b.op = d.op;
    for (const char* s : d.defaults) b.args.push_back(s);
    return b;
}
