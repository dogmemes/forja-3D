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
        {"msg", 0, "Al recibir el mensaje {}", "T", {"empezar"}, true},
        {"hit", 0, "Al recibir daño", "", {}, true},
        {"land", 0, "Al tocar el suelo", "", {}, true},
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
        {"path", 1, "Buscar el camino al jugador velocidad {}", "N", {"2.5"}},
        {"tpplayer", 1, "Llevar al jugador a x {} y {} z {}", "NNN", {"0", "2", "0"}},
        // Control
        {"wait", 2, "Esperar {} segundos", "N", {"1"}},
        {"repeat", 2, "Repetir {} veces", "N", {"3"}, false, true},
        {"forever", 2, "Por siempre", "", {}, false, true},
        {"if", 2, "Si {} {} {}", "VCN", {"monedas", "=", "5"}, false, true},
        {"ifelse", 2, "Si {} {} {}", "VCN", {"vidas", "<", "2"}, false, true, true},
        {"iftouch", 2, "Si toca {}", "A", {"jugador"}, false, true},
        {"ifnear", 2, "Si el jugador está a menos de {} bloques", "N", {"5"}, false, true},
        {"ifground", 2, "Si está en el suelo", "", {}, false, true},
        {"ifwater", 2, "Si está en el agua", "", {}, false, true},
        {"ifchance", 2, "Con probabilidad {} %", "N", {"50"}, false, true},
        {"until", 2, "Repetir hasta que {} {} {}", "VCN", {"puntos", ">", "9"}, false, true},
        {"waituntil", 2, "Esperar hasta que {} {} {}", "VCN", {"monedas", "=", "4"}},
        {"stopthis", 2, "Detener estos bloques", "", {}},
        {"send", 2, "Enviar el mensaje {}", "T", {"empezar"}},
        {"ifkey", 2, "Si está apretada {}", "K", {"Espacio"}, false, true},
        // Datos
        {"set", 3, "Fijar {} a {}", "VN", {"monedas", "0"}},
        {"add", 3, "Sumar {} a {}", "NV", {"1", "monedas"}},
        {"mult", 3, "Multiplicar {} por {}", "VN", {"puntos", "2"}},
        {"calc", 3, "Fijar {} a {} {} {}", "VVON", {"puntos", "puntos", "+", "1"}},
        {"savegame", 3, "Guardar la partida", "", {}},
        {"loadgame", 3, "Cargar la partida", "", {}},
        {"random", 3, "Fijar {} al azar entre {} y {}", "VNN", {"puntos", "1", "10"}},
        // Apariencia
        {"say", 4, "Decir {} por {} s", "TN", {"¡Hola!", "2"}},
        {"art", 4, "Cambiar dibujo a {}", "R", {"heroe"}},
        {"size", 4, "Tamaño {}", "N", {"1.5"}},
        {"hide", 4, "Esconderse", "", {}},
        {"show", 4, "Mostrarse", "", {}},
        {"anim", 4, "Animar {}", "T", {"caminar"}},
        {"heal", 4, "Curarse {} de vida", "N", {"1"}},
        {"hurt", 4, "Quitarse {} de vida", "N", {"1"}},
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
        {"music", 5, "Poner música {}", "U", {""}},
        {"stopmusic", 5, "Parar la música", "", {}},
        {"slowmo", 5, "Velocidad del juego {} %", "N", {"50"}},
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
        case 'M':
            for (const std::string& n : sound::names()) o.push_back({n, n});
            for (const std::string& f : p.sounds) o.push_back({f, "♪ " + soundName(f)});
            o.push_back({"#importar", "+ Traer mi sonido (.wav)"});
            break;
        case 'U':
            for (const std::string& f : p.sounds) o.push_back({f, "♪ " + soundName(f)});
            o.push_back({"#importar", "+ Traer mi música (.mp3 o .wav)"});
            break;
        case 'O': o = {{"+", "+"}, {"-", "-"}, {"*", "×"}, {"/", "÷"}, {"%", "resto de ÷"}}; break;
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

std::string blocks::soundName(const std::string& rel) {
    std::string n = rel;
    const size_t a = n.find_last_of("/\\");
    if (a != std::string::npos) n = n.substr(a + 1);
    const size_t d = n.find_last_of('.');
    return d == std::string::npos ? n : n.substr(0, d);
}

std::string blocks::shown(char type, const std::string& value, const Project& p) {
    if ((type == 'M' || type == 'U') && value.find('/') != std::string::npos) return "♪ " + soundName(value);
    if (type == 'U' && value.empty()) return "elige";
    if (type == 'O' && value == "*") return "×";
    if (type == 'O' && value == "/") return "÷";
    if (type == 'O' && value == "%") return "resto";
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
