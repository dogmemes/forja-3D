// Forja 3D: el editor de bloques de Forja (ver ForjaBlocksEditor.h)
// SPDX-License-Identifier: MIT

#include "ForjaBlocksEditor.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace jasperengine::editor;
using Json = nlohmann::json;

namespace {

    // ------------------------------------------------------------------ colores (como Forja)
    ImU32 rgb(int r, int g, int b, int a = 255) { return IM_COL32(r, g, b, a); }
    const ImU32 kBlack = rgb(0, 0, 0);
    const ImU32 kSelect = rgb(255, 220, 40);
    const ImVec4 kInk = ImVec4(0.06f, 0.06f, 0.08f, 1.0f);     // texto de los bloques
    const ImVec4 kWhite = ImVec4(1, 1, 1, 1);

    ImU32 catColor(const std::string& cat) {
        if (cat == "Eventos") return rgb(127, 247, 196);       // menta
        if (cat == "Movimiento") return rgb(102, 205, 255);    // azul claro
        if (cat == "Control") return rgb(255, 196, 92);        // naranja
        if (cat == "Variables") return rgb(255, 150, 110);
        if (cat == "Objetos") return rgb(190, 160, 255);       // morado
        if (cat == "Sonido y animación") return rgb(255, 150, 210);
        if (cat == "Escena") return rgb(110, 232, 221);
        return rgb(200, 200, 205);
    }

    Json D(std::initializer_list<std::pair<const char*, Json>> kv) { Json o = Json::object(); for (auto& p : kv) o[p.first] = p.second; return o; }
    Json Num(double v) { return D({{"e", "num"}, {"v", v}}); }
    Json Str(const std::string& v) { return D({{"e", "str"}, {"v", v}}); }
    Json Bool(bool v) { return D({{"e", "bool"}, {"v", v}}); }
    Json Self() { return D({{"e", "self"}}); }
    Json Act(const std::string& fn, std::vector<Json> args) { return D({{"t", "call"}, {"target", Self()}, {"fn", "Unity." + fn}, {"args", Json(args)}}); }
    Json Sys(const std::string& fn, std::vector<Json> args) { return D({{"t", "call"}, {"target", D({{"e", "sys"}})}, {"fn", "System." + fn}, {"args", Json(args)}}); }

    struct BlockDef {
        const char* cat;
        const char* label;
        const char* tpl;
        std::function<Json(bool is2D)> make;
        const char* tip;
    };

    const char* kCats[] = {"Movimiento", "Control", "Variables", "Objetos", "Sonido y animación", "Escena"};

    // en 2D el motor mide en píxeles: los números de fábrica son más grandes
    double U(bool is2D, double v3d, double v2d) { return is2D ? v2d : v3d; }

    const std::vector<BlockDef>& blocks() {
        static const std::vector<BlockDef> list = {
            {"Movimiento", "Caminar con flechas/WASD", "{target} camina con flechas/WASD a velocidad {a0}", [](bool d) { return Act("walk", {Num(U(d, 5, 240))}); }, "Ponlo en \"Cada cuadro\". En 3D camina con WASD en x y z"},
            {"Movimiento", "Mover", "Mover {target}  x {a0}  y {a1}  z {a2}", [](bool d) { return Act("move", {Num(U(d, 0.1, 4)), Num(0), Num(0)}); }, nullptr},
            {"Movimiento", "Girar", "Girar {target}  x {a0}  y {a1}  z {a2} grados", [](bool d) { return Act("rotate", {Num(0), Num(d ? 0 : 90), Num(d ? 90 : 0)}); }, nullptr},
            {"Movimiento", "Ir a posición", "Llevar {target} a  x {a0}  y {a1}  z {a2}", [](bool) { return Act("moveTo", {Num(0), Num(0), Num(0)}); }, nullptr},
            {"Movimiento", "Avanzar hacia", "{target} avanza hacia {a0} a velocidad {a1}", [](bool d) { return Act("moveToward", {D({{"e", "player"}}), Num(U(d, 3, 120))}); }, "En \"Cada cuadro\" persigue al objeto"},
            {"Movimiento", "Mirar a", "{target} mira a {a0}", [](bool) { return Act("lookAt", {D({{"e", "player"}})}); }, nullptr},
            {"Movimiento", "Saltar", "{target} salta con fuerza {a0}", [](bool d) { return Act("jump", {Num(U(d, 6, 420))}); }, "Necesita un Rigidbody (3D) o Rigidbody 2D"},
            {"Movimiento", "Empujar", "Empujar {target}  x {a0}  y {a1}  z {a2}", [](bool d) { return Act("push", {Num(0), Num(U(d, 5, 300)), Num(0)}); }, "Necesita un Rigidbody"},
            {"Movimiento", "Cambiar velocidad", "Velocidad de {target}  x {a0}  y {a1}  z {a2}", [](bool) { return Act("velocity", {Num(0), Num(0), Num(0)}); }, nullptr},
            {"Movimiento", "Cambiar propiedad", "Poner {target} · {prop:prop} {op:op} {e:expr}", [](bool) { return D({{"t", "set"}, {"target", Self()}, {"prop", "Unity.x"}, {"op", "+="}, {"expr", Num(1)}}); }, nullptr},
            {"Control", "Esperar", "Esperar {e:secs} segundos", [](bool) { return D({{"t", "wait"}, {"secs", Num(1)}}); }, nullptr},
            {"Control", "Esperar hasta", "Esperar hasta que {e:cond}", [](bool) { return D({{"t", "waitUntil"}, {"cond", D({{"e", "keyDown"}, {"key", "Space"}})}}); }, nullptr},
            {"Control", "Si", "Si", [](bool) { return D({{"t", "if"}, {"branches", Json::array({D({{"cond", D({{"e", "cmp"}, {"op", ">"}, {"a", D({{"e", "gvar"}, {"name", "puntos"}})}, {"b", Num(10)}})}, {"body", Json::array()}})})}}); }, nullptr},
            {"Control", "Si / si no", "Si", [](bool) { return D({{"t", "if"}, {"branches", Json::array({D({{"cond", Bool(true)}, {"body", Json::array()}}), D({{"body", Json::array()}})})}}); }, nullptr},
            {"Control", "Repetir", "Repetir {e:n} veces", [](bool) { return D({{"t", "repeat"}, {"n", Num(10)}, {"body", Json::array()}}); }, nullptr},
            {"Control", "Contar", "Contar {s:name} de {e:from} a {e:to}", [](bool) { return D({{"t", "forVar"}, {"name", "i"}, {"from", Num(1)}, {"to", Num(10)}, {"body", Json::array()}}); }, nullptr},
            {"Control", "Para siempre", "Para siempre", [](bool) { return D({{"t", "forever"}, {"body", Json::array()}}); }, "Cada vuelta espera un cuadro"},
            {"Control", "Mientras", "Mientras {e:cond}", [](bool) { return D({{"t", "while"}, {"cond", D({{"e", "keyDown"}, {"key", "Space"}})}, {"body", Json::array()}}); }, nullptr},
            {"Control", "Para cada objeto", "Para cada {s:name} con etiqueta {s:value}", [](bool) { return D({{"t", "forEach"}, {"name", "objeto"}, {"filter", "tag"}, {"value", "Enemy"}, {"body", Json::array()}}); }, nullptr},
            {"Control", "Salir del ciclo", "Salir del ciclo", [](bool) { return D({{"t", "break"}}); }, nullptr},
            {"Control", "Siguiente vuelta", "Pasar a la siguiente vuelta", [](bool) { return D({{"t", "continue"}}); }, nullptr},
            {"Control", "Llamar función", "Llamar función {s:name} con {e:arg}", [](bool) { return D({{"t", "callFunc"}, {"target", Self()}, {"name", "miFuncion"}, {"arg", Num(0)}}); }, nullptr},
            {"Control", "Devolver valor", "Devolver {e:expr}", [](bool) { return D({{"t", "return"}, {"expr", Num(0)}}); }, "Para las funciones"},
            {"Control", "Enviar mensaje", "Enviar mensaje {a0} a todos", [](bool) { return Sys("broadcast", {Str("empezar")}); }, nullptr},
            {"Variables", "Variable local", "Crear {s:name} = {e:expr}", [](bool) { return D({{"t", "let"}, {"name", "valor"}, {"expr", Num(0)}}); }, nullptr},
            {"Variables", "Cambiar variable local", "Variable {var:target} {op:op} {e:expr}", [](bool) { return D({{"t", "set"}, {"target", D({{"e", "var"}, {"name", "valor"}})}, {"op", "+="}, {"expr", Num(1)}}); }, nullptr},
            {"Variables", "Cambiar variable global", "Global {gvar:target} {op:op} {e:expr}", [](bool) { return D({{"t", "set"}, {"target", D({{"e", "gvar"}, {"name", "puntos"}})}, {"op", "+="}, {"expr", Num(1)}}); }, "Las comparten todos los objetos"},
            {"Variables", "Variable del objeto", "Variable {s:vprop} de {target} {op:op} {e:expr}", [](bool) { return D({{"t", "set"}, {"target", Self()}, {"prop", "Var.vida"}, {"op", "-="}, {"expr", Num(1)}}); }, "Sale en el Inspector del objeto"},
            {"Variables", "Mostrar en consola", "Mostrar en consola {e:expr}", [](bool) { return D({{"t", "log"}, {"expr", Str("Hola")}}); }, nullptr},
            {"Objetos", "Crear objeto", "Crear {a0} junto a {target}  x {a1}  y {a2}  z {a3}", [](bool d) { return Act("spawn", {Str("prefabs/Bala.prefab"), Num(0), Num(U(d, 1, 32)), Num(0)}); }, "El nombre o la ruta del prefab"},
            {"Objetos", "Destruir", "Destruir {target} después de {a0} s", [](bool) { return Act("destroy", {Num(0)}); }, nullptr},
            {"Objetos", "Activar / desactivar", "Activar {target}: {a0}", [](bool) { return Act("setActive", {Bool(false)}); }, nullptr},
            {"Objetos", "Color", "Color de {target} {a0}", [](bool) { return Act("color", {D({{"e", "color"}, {"v", "#FF4040"}})}); }, nullptr},
            {"Objetos", "Tamaño", "Tamaño de {target} {a0}", [](bool) { return Act("scale", {Num(1.5)}); }, nullptr},
            {"Objetos", "Decir", "{target} dice {a0} durante {a1} s", [](bool) { return Act("say", {Str("¡Hola!"), Num(2)}); }, "Usa {puntos} para mostrar variables globales"},
            {"Objetos", "Texto", "Texto de {target} = {a0}", [](bool) { return Act("text", {Str("Puntos: {puntos}")}); }, "Para un objeto con Text"},
            {"Objetos", "Llamar a un script", "Llamar {a0} de {target} con {a1}", [](bool) { return Act("message", {Str("MiMetodo"), Num(0)}); }, "Llama un método de tus scripts (C#, Python...)"},
            {"Sonido y animación", "Sonido", "Sonido {a0} volumen {a1}", [](bool) { return Act("sound", {Str("sonidos/salto.ogg"), Num(1)}); }, "La ruta del sonido en tu proyecto"},
            {"Sonido y animación", "Animación", "Animación de {target} {a0}", [](bool) { return Act("anim", {Str("Correr")}); }, "Nombre del estado del Animator"},
            {"Sonido y animación", "Disparar trigger", "Animator de {target}: trigger {a0}", [](bool) { return Act("animTrigger", {Str("Saltar")}); }, nullptr},
            {"Sonido y animación", "Parámetro bool", "Animator de {target}: {a0} = {a1}", [](bool) { return Act("animBool", {Str("Corriendo"), Bool(true)}); }, nullptr},
            {"Sonido y animación", "Parámetro número", "Animator de {target}: {a0} = {a1}", [](bool) { return Act("animFloat", {Str("Velocidad"), Num(1)}); }, nullptr},
            {"Escena", "Cambiar de escena", "Ir a la escena {a0}", [](bool) { return Sys("scene", {Str("Nivel2")}); }, nullptr},
            {"Escena", "Reiniciar escena", "Reiniciar la escena", [](bool) { return Sys("restart", {}); }, nullptr},
            {"Escena", "Temblor de cámara", "Temblor de cámara fuerza {a0} durante {a1} s", [](bool) { return Sys("shake", {Num(0.3), Num(0.3)}); }, nullptr},
            {"Escena", "Velocidad del tiempo", "Velocidad del tiempo {a0}", [](bool) { return Sys("timeScale", {Num(0.5)}); }, nullptr},
        };
        return list;
    }

    const std::vector<std::pair<const char*, const char*>> kTriggers = {
        {"start", "Al empezar"}, {"update", "Cada cuadro"}, {"keydown", "Al pulsar una tecla"}, {"keyhold", "Mientras se mantiene una tecla"},
        {"keyup", "Al soltar una tecla"}, {"keynothold", "Mientras NO se pulsa una tecla"}, {"touch", "Al chocar / tocar"}, {"untouch", "Al dejar de tocar"},
        {"tap", "Al hacer clic en el objeto"}, {"every", "Cada X segundos"}, {"broadcast", "Al recibir un mensaje"}, {"func", "Función (se llama con bloques)"},
        {"destroy", "Al destruirse"}};

    const std::vector<std::pair<const char*, const char*>> kExprKinds = {
        {"num", "Número"}, {"str", "Texto"}, {"bool", "Verdadero / falso"}, {"var", "Variable local"}, {"gvar", "Variable global"},
        {"self", "Objetos/Yo (este objeto)"}, {"param", "Objetos/El otro (el que chocó)"}, {"player", "Objetos/Jugador (etiqueta Player)"}, {"obj", "Objetos/Objeto por nombre"}, {"findTag", "Objetos/Objeto con etiqueta"},
        {"prop", "Propiedad de un objeto (x, y, velocidad...)"}, {"vprop", "Variable de un objeto"},
        {"arith", "Operaciones/Suma, resta, multiplica, divide"}, {"mod", "Operaciones/Resto (%)"}, {"rand", "Operaciones/Al azar entre..."}, {"math", "Operaciones/Redondear, raíz, seno..."}, {"math2", "Operaciones/Mínimo, máximo, potencia..."}, {"clamp", "Operaciones/Limitar entre..."},
        {"cmp", "Condiciones/Comparar (=, >, <...)"}, {"and", "Condiciones/... y ..."}, {"or", "Condiciones/... o ..."}, {"not", "Condiciones/No ..."}, {"keyDown", "Condiciones/¿Tecla apretada?"}, {"keyPressed", "Condiciones/¿Tecla recién pulsada?"}, {"exists", "Condiciones/¿Existe?"}, {"isTeam", "Condiciones/¿Tiene la etiqueta...?"}, {"chance", "Condiciones/Probabilidad %"}, {"cond", "Condiciones/Si ... entonces ... si no ..."},
        {"axis", "Entrada/Eje Horizontal o Vertical"}, {"sysprop", "Entrada/Tiempo, ratón, pantalla..."},
        {"dist", "Distancia entre dos objetos"}, {"callf", "Resultado de una función"}, {"color", "Color"}, {"toStr", "Convertir a texto"}, {"len", "Largo de un texto"}};

    Json newExpr(const std::string& k) {
        if (k == "num") return Num(0);
        if (k == "str") return Str("");
        if (k == "bool") return Bool(true);
        if (k == "var") return D({{"e", "var"}, {"name", "valor"}});
        if (k == "gvar") return D({{"e", "gvar"}, {"name", "puntos"}});
        if (k == "self") return Self();
        if (k == "param") return D({{"e", "param"}, {"name", "Colisionador"}});
        if (k == "player") return D({{"e", "player"}});
        if (k == "obj") return D({{"e", "obj"}, {"name", "Cubo"}});
        if (k == "findTag") return D({{"e", "findTag"}, {"tag", "Enemy"}});
        if (k == "prop") return D({{"e", "prop"}, {"target", Self()}, {"prop", "Unity.x"}});
        if (k == "vprop") return D({{"e", "prop"}, {"target", Self()}, {"prop", "Var.vida"}});
        if (k == "arith") return D({{"e", "arith"}, {"op", "+"}, {"a", Num(1)}, {"b", Num(1)}});
        if (k == "mod") return D({{"e", "mod"}, {"a", Num(10)}, {"b", Num(3)}});
        if (k == "rand") return D({{"e", "rand"}, {"a", Num(1)}, {"b", Num(6)}});
        if (k == "math") return D({{"e", "math"}, {"fn", "round"}, {"a", Num(1.5)}});
        if (k == "math2") return D({{"e", "math2"}, {"fn", "max"}, {"a", Num(1)}, {"b", Num(2)}});
        if (k == "clamp") return D({{"e", "clamp"}, {"a", Num(5)}, {"b", Num(0)}, {"c", Num(10)}});
        if (k == "cmp") return D({{"e", "cmp"}, {"op", "="}, {"a", Num(1)}, {"b", Num(1)}});
        if (k == "and") return D({{"e", "and"}, {"a", Bool(true)}, {"b", Bool(true)}});
        if (k == "or") return D({{"e", "or"}, {"a", Bool(true)}, {"b", Bool(false)}});
        if (k == "not") return D({{"e", "not"}, {"a", Bool(false)}});
        if (k == "keyDown") return D({{"e", "keyDown"}, {"key", "Space"}});
        if (k == "keyPressed") return D({{"e", "keyPressed"}, {"key", "Space"}});
        if (k == "exists") return D({{"e", "exists"}, {"a", D({{"e", "player"}})}});
        if (k == "isTeam") return D({{"e", "isTeam"}, {"a", D({{"e", "param"}, {"name", "Colisionador"}})}, {"team", "Enemy"}});
        if (k == "chance") return D({{"e", "chance"}, {"a", Num(50)}});
        if (k == "cond") return D({{"e", "cond"}, {"c", Bool(true)}, {"a", Num(1)}, {"b", Num(0)}});
        if (k == "axis") return D({{"e", "axis"}, {"name", "Horizontal"}});
        if (k == "sysprop") return D({{"e", "sysprop"}, {"prop", "time"}});
        if (k == "dist") return D({{"e", "dist"}, {"a", Self()}, {"b", D({{"e", "player"}})}});
        if (k == "callf") return D({{"e", "callf"}, {"target", Self()}, {"name", "miFuncion"}, {"args", Json::array()}});
        if (k == "color") return D({{"e", "color"}, {"v", "#FFFFFF"}});
        if (k == "toStr") return D({{"e", "toStr"}, {"a", Num(1)}});
        if (k == "len") return D({{"e", "len"}, {"a", Str("hola")}});
        return Num(0);
    }

    const std::vector<std::pair<const char*, const char*>> kProps = {
        {"Unity.x", "posición x"}, {"Unity.y", "posición y"}, {"Unity.z", "posición z"}, {"Unity.rotX", "giro x"}, {"Unity.rotY", "giro y"}, {"Unity.rotZ", "giro z"},
        {"Unity.scale", "tamaño"}, {"Unity.velX", "velocidad x"}, {"Unity.velY", "velocidad y"}, {"Unity.velZ", "velocidad z"}, {"Unity.speed", "rapidez"},
        {"Unity.active", "activo"}, {"Unity.visible", "visible"}, {"Unity.name", "nombre"}, {"Unity.tag", "etiqueta"}, {"Unity.color", "color"}, {"Unity.text", "texto"}, {"Unity.grounded", "¿toca el suelo?"}};
    const std::vector<std::pair<const char*, const char*>> kOps = {{"=", "="}, {"+=", "+="}, {"-=", "-="}, {"*=", "×="}, {"/=", "÷="}};
    const std::vector<std::pair<const char*, const char*>> kParams = {{"Colisionador", "El otro (choque)"}, {"Mensaje", "Mensaje"}, {"Valor", "Valor"}, {"Valor 2", "Valor 2"}, {"Valor 3", "Valor 3"}, {"Quién llama", "Quién llama"}};
    const std::vector<std::pair<const char*, const char*>> kSys = {{"time", "tiempo de juego"}, {"deltaTime", "deltaTime"}, {"frame", "cuadro número"}, {"mouseX", "ratón x"}, {"mouseY", "ratón y"},
        {"screenW", "ancho de pantalla"}, {"screenH", "alto de pantalla"}, {"fps", "FPS"}, {"scene", "nombre de la escena"}, {"timeScale", "velocidad del tiempo"}};
    const std::vector<std::pair<const char*, const char*>> kMath = {{"round", "redondear"}, {"floor", "hacia abajo"}, {"ceil", "hacia arriba"}, {"abs", "valor absoluto"}, {"sqrt", "raíz"}, {"sin", "seno"}, {"cos", "coseno"}, {"tan", "tangente"}, {"sign", "signo"}, {"neg", "negativo"}};
    const std::vector<std::pair<const char*, const char*>> kMath2 = {{"min", "mínimo"}, {"max", "máximo"}, {"pow", "potencia"}, {"atan2", "ángulo (atan2)"}, {"hypot", "hipotenusa"}};
    const std::vector<std::pair<const char*, const char*>> kArith = {{"+", "+"}, {"-", "-"}, {"×", "×"}, {"÷", "÷"}};
    const std::vector<std::pair<const char*, const char*>> kCmp = {{"=", "="}, {"≠", "≠"}, {">", ">"}, {"<", "<"}, {"≥", "≥"}, {"≤", "≤"}};
    const std::vector<std::pair<const char*, const char*>> kAxis = {{"Horizontal", "Horizontal"}, {"Vertical", "Vertical"}};

    std::vector<std::pair<std::string, std::string>> keyList() {
        static std::vector<std::pair<std::string, std::string>> keys;
        if (keys.empty()) {
            keys = {{"Space", "Espacio"}, {"Enter", "Enter"}, {"Escape", "Esc"}, {"Tab", "Tab"}, {"Backspace", "Borrar"}, {"ArrowLeft", "Izquierda"}, {"ArrowRight", "Derecha"},
                {"ArrowUp", "Arriba"}, {"ArrowDown", "Abajo"}, {"ShiftLeft", "Shift"}, {"ControlLeft", "Ctrl"}, {"AltLeft", "Alt"}};
            for (char c = 'A'; c <= 'Z'; c++) keys.push_back({std::string("Key") + c, std::string(1, c)});
            for (char c = '0'; c <= '9'; c++) keys.push_back({std::string("Digit") + c, std::string(1, c)});
            keys.push_back({"Mouse0", "Clic izquierdo"});
            keys.push_back({"Mouse1", "Clic derecho"});
            keys.push_back({"any", "Cualquiera"});
        }
        return keys;
    }

    std::string S(const Json& j, const char* k, const std::string& def = "") {
        if (!j.is_object() || !j.contains(k)) return def;
        const Json& v = j[k];
        if (v.is_string()) return v.get<std::string>();
        if (v.is_number()) { char b[64]; std::snprintf(b, sizeof(b), "%g", v.get<double>()); return b; }
        if (v.is_boolean()) return v.get<bool>() ? "true" : "false";
        return def;
    }
    bool B(const Json& j, const char* k) { return j.is_object() && j.contains(k) && j[k].is_boolean() && j[k].get<bool>(); }

    std::string catOf(const Json& n) {
        const std::string t = S(n, "t");
        if (t == "call") {
            const std::string fn = S(n, "fn");
            for (const BlockDef& b : blocks()) { Json m = b.make(false); if (S(m, "fn") == fn) return b.cat; }
            return "Objetos";
        }
        if (t == "set") {
            const std::string ek = S(n.value("target", Json::object()), "e");
            return (ek == "gvar" || ek == "var" || S(n, "prop").rfind("Var.", 0) == 0) ? "Variables" : "Movimiento";
        }
        if (t == "let" || t == "log") return "Variables";
        return "Control";
    }

    std::string templateOf(const Json& n) {
        const std::string t = S(n, "t");
        if (t == "call") {
            const std::string fn = S(n, "fn");
            for (const BlockDef& b : blocks()) { Json m = b.make(false); if (S(m, "t") == "call" && S(m, "fn") == fn) return b.tpl; }
            return "Acción " + fn;
        }
        if (t == "set") {
            const std::string ek = S(n.value("target", Json::object()), "e");
            const std::string prop = S(n, "prop");
            if (prop.empty() && ek == "gvar") return "Global {gvar:target} {op:op} {e:expr}";
            if (prop.empty() && ek == "var") return "Variable {var:target} {op:op} {e:expr}";
            if (prop.rfind("Var.", 0) == 0) return "Variable {s:vprop} de {target} {op:op} {e:expr}";
            return "Poner {target} · {prop:prop} {op:op} {e:expr}";
        }
        if (t == "let") return "Crear {s:name} = {e:expr}";
        if (t == "wait") return "Esperar {e:secs} segundos";
        if (t == "waitUntil") return "Esperar hasta que {e:cond}";
        if (t == "repeat") return "Repetir {e:n} veces";
        if (t == "forVar") return "Contar {s:name} de {e:from} a {e:to}";
        if (t == "forever") return "Para siempre";
        if (t == "while") return "Mientras {e:cond}";
        if (t == "until") return "Repetir hasta que {e:cond}";
        if (t == "forEach") return "Para cada {s:name} con etiqueta {s:value}";
        if (t == "break") return "Salir del ciclo";
        if (t == "continue") return "Pasar a la siguiente vuelta";
        if (t == "callFunc") return "Llamar función {s:name} con {e:arg}";
        if (t == "return") return "Devolver {e:expr}";
        if (t == "log") return "Mostrar en consola {e:expr}";
        if (t == "region") return "Grupo {s:name}";
        return "Bloque \"" + t + "\"";
    }

    bool isContainer(const Json& n) {
        const std::string t = S(n, "t");
        return t == "repeat" || t == "forVar" || t == "forever" || t == "while" || t == "until" || t == "forEach" || t == "forList" || t == "region";
    }

    Json::json_pointer ptr(const std::string& p) { return Json::json_pointer(p); }

    // --------------------------------------------------------- dibujo de piezas
    // fondo con el tamaño del cuadro anterior (se dibuja antes que el contenido)
    void drawShape(ImDrawList* dl, ImVec2 p, std::pair<float, float> size, ImU32 fill, bool selected, float rounding = 9.0f) {
        if (size.first <= 0) return;
        const ImVec2 q(p.x + size.first, p.y + size.second);
        dl->AddRectFilled(ImVec2(p.x + 1, p.y + 3), ImVec2(q.x + 1, q.y + 3), IM_COL32(0, 0, 0, 90), rounding);
        dl->AddRectFilled(p, q, fill, rounding);
        dl->AddRect(p, q, selected ? kSelect : kBlack, rounding, 0, selected ? 3.0f : 2.0f);
    }

    float textWidth(const std::string& s) { return ImGui::CalcTextSize(s.c_str()).x; }

    void label(const std::string& s, bool bold = false) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(s.c_str());
        if (bold) {   // negrita "falsa": el mismo texto un píxel a la derecha
            const ImVec2 mn = ImGui::GetItemRectMin();
            ImGui::GetWindowDrawList()->AddText(ImVec2(mn.x + 1, mn.y), ImGui::GetColorU32(ImGuiCol_Text), s.c_str());
        }
        ImGui::SameLine(0, 5);
    }

    // los colores del tema dentro de un menú (los bloques usan tinta oscura)
    struct ThemeText {
        ThemeText() { ImGui::PushStyleColor(ImGuiCol_Text, kWhite); ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.16f, 0.16f, 0.18f, 1)); }
        ~ThemeText() { ImGui::PopStyleColor(2); }
    };

    bool combo(const char* id, std::string& value, const std::vector<std::pair<const char*, const char*>>& options) {
        std::string shown = value;
        for (auto& o : options) if (value == o.first) shown = o.second;
        ImGui::SetNextItemWidth(textWidth(shown) + ImGui::GetFrameHeight() + 12);
        bool changed = false;
        if (ImGui::BeginCombo(id, shown.c_str())) {
            ThemeText theme;
            for (auto& o : options) {
                if (ImGui::Selectable(o.second, value == o.first)) { value = o.first; changed = true; }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine(0, 5);
        return changed;
    }

    bool textField(const char* id, Json& node, const char* key, float minWidth = 40) {
        std::string v = S(node, key);
        char buf[256];
        std::snprintf(buf, sizeof(buf), "%s", v.c_str());
        ImGui::SetNextItemWidth(std::max(minWidth, textWidth(v) + 16));
        bool changed = false;
        if (ImGui::InputText(id, buf, sizeof(buf))) { node[key] = std::string(buf); changed = true; }
        ImGui::SameLine(0, 5);
        return changed;
    }

}

// =====================================================================================================
ForjaBlocksEditor::ForjaBlocksEditor(std::string path, std::string text, SaveFn save, GenerateFn generate)
    : filePath(std::move(path)), saveFn(std::move(save)), generateFn(std::move(generate)) {
    const size_t slash = filePath.find_last_of("/\\");
    std::string file = slash == std::string::npos ? filePath : filePath.substr(slash + 1);
    const size_t dot = file.find_last_of('.');
    className = dot == std::string::npos ? file : file.substr(0, dot);
    doc = Json::parse(text, nullptr, false);
    if (!doc.is_object()) doc = Json::parse(newFileText(false));
    if (!doc.contains("triggers") || !doc["triggers"].is_array()) doc["triggers"] = Json::array();
}

std::string ForjaBlocksEditor::newFileText(bool is2D) {
    Json d = D({{"version", 1}, {"is2D", is2D}, {"triggers", Json::array({
        D({{"trig", "start"}, {"body", Json::array({D({{"t", "log"}, {"expr", Str("¡Hola desde los bloques!")}})})}}),
        D({{"trig", "update"}, {"body", Json::array()}})})}});
    return d.dump(1);
}

bool ForjaBlocksEditor::is2D() const { return doc.value("is2D", false); }

std::string ForjaBlocksEditor::title() const {
    const size_t slash = filePath.find_last_of("/\\");
    std::string file = slash == std::string::npos ? filePath : filePath.substr(slash + 1);
    return (dirty ? "* " : "") + file;
}

void ForjaBlocksEditor::pushUndo() {
    undoStack.push_back(doc.dump());
    if (undoStack.size() > 200) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void ForjaBlocksEditor::changed() {
    dirty = true;
    changedAt = static_cast<float>(ImGui::GetTime());
    if (!codeLang.empty()) codeText = generateFn ? generateFn(doc.dump(1), className, codeLang) : "";
}

void ForjaBlocksEditor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(doc.dump());
    doc = Json::parse(undoStack.back());
    undoStack.pop_back();
    selected.clear(); selectedList.clear();
    changed();
}

void ForjaBlocksEditor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(doc.dump());
    doc = Json::parse(redoStack.back());
    redoStack.pop_back();
    selected.clear(); selectedList.clear();
    changed();
}

bool ForjaBlocksEditor::save() {
    if (!saveFn) return false;
    if (!saveFn(filePath, doc.dump(1) + "\n")) return false;
    dirty = false;
    changedAt = -1;
    return true;
}

void ForjaBlocksEditor::reloadFrom(const std::string& text) {
    if (dirty) return;
    Json d = Json::parse(text, nullptr, false);
    if (!d.is_object()) return;
    if (d == doc) return;
    doc = d;
    if (!doc.contains("triggers") || !doc["triggers"].is_array()) doc["triggers"] = Json::array();
    selected.clear(); selectedList.clear();
}

// ---------------------------------------------------------------- dibujo principal
void ForjaBlocksEditor::draw() {
    // una edición con el teclado (un número, un texto) es un paso de deshacer
    const std::string before = doc.dump();

    drawToolbar();
    ImGui::Separator();

    const float paletteWidth = 230.0f * ImGui::GetFontSize() / 16.0f;
    ImGui::BeginChild("##forjaPalette", ImVec2(paletteWidth, 0), ImGuiChildFlags_Borders);
    drawPalette();
    ImGui::EndChild();
    ImGui::SameLine();
    if (!codeLang.empty()) {
        const float w = ImGui::GetContentRegionAvail().x;
        ImGui::BeginChild("##forjaCanvas", ImVec2(w * 0.55f, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
        drawCanvas();
        ImGui::EndChild();
        ImGui::SameLine();
        ImGui::BeginChild("##forjaCode", ImVec2(0, 0), ImGuiChildFlags_Borders);
        drawCode();
        ImGui::EndChild();
    } else {
        ImGui::BeginChild("##forjaCanvas", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
        drawCanvas();
        ImGui::EndChild();
    }

    // cambios de estructura (mover, borrar, poner) después de dibujar
    if (!pending.empty()) {
        undoStack.push_back(before);
        redoStack.clear();
        auto actions = std::move(pending);
        pending.clear();
        for (auto& a : actions) a();
        changed();
    } else if (doc.dump() != before) {
        // lo que cambió un campo de texto, un número o una lista: un paso de deshacer al soltarlo
        if (beforeEdit.empty()) beforeEdit = before;
        changed();
    }
    if (!ImGui::IsAnyItemActive() && !beforeEdit.empty()) {
        undoStack.push_back(beforeEdit);
        redoStack.clear();
        beforeEdit.clear();
    }

    // atajos
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        const bool ctrl = ImGui::GetIO().KeyCtrl;
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) save();
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Z, false) && !ImGui::IsAnyItemActive()) { if (ImGui::GetIO().KeyShift) redo(); else undo(); }
        if (ctrl && ImGui::IsKeyPressed(ImGuiKey_Y, false) && !ImGui::IsAnyItemActive()) redo();
        if (ImGui::IsKeyPressed(ImGuiKey_Delete, false) && !selected.empty() && !ImGui::IsAnyItemActive()) {
            const size_t slash = selected.find_last_of('/');
            const std::string list = selected.substr(0, slash);
            const size_t idx = static_cast<size_t>(std::stoul(selected.substr(slash + 1)));
            pushUndo();
            Json& l = doc.at(ptr(list));
            if (idx < l.size()) l.erase(idx);
            selected.clear();
            changed();
        }
    }
    // se guarda solo un segundo después del último cambio (así no se pierde nada)
    if (dirty && changedAt >= 0 && !ImGui::IsAnyItemActive() && ImGui::GetTime() - changedAt > 1.0) save();
}

void ForjaBlocksEditor::drawToolbar() {
    if (ImGui::Button("+ Disparador")) ImGui::OpenPopup("##addTrigger");
    if (ImGui::BeginPopup("##addTrigger")) {
        for (auto& t : kTriggers) if (ImGui::MenuItem(t.second)) addTrigger(t.first);
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(undoStack.empty());
    if (ImGui::Button("Deshacer")) undo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(redoStack.empty());
    if (ImGui::Button("Rehacer")) redo();
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button(dirty ? "Guardar *" : "Guardado")) save();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    bool d2 = is2D();
    if (ImGui::RadioButton("Juego 3D", !d2)) { pushUndo(); doc["is2D"] = false; changed(); }
    ImGui::SameLine();
    if (ImGui::RadioButton("Juego 2D", d2)) { pushUndo(); doc["is2D"] = true; changed(); }
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    auto codeButton = [&](const char* text, const char* lang) {
        const bool on = codeLang == lang;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(text)) {
            codeLang = on ? "" : lang;
            codeText = codeLang.empty() || !generateFn ? "" : generateFn(doc.dump(1), className, codeLang);
        }
        if (on) ImGui::PopStyleColor();
        ImGui::SameLine();
    };
    codeButton("Ver C#", "cs");
    codeButton("Ver Lua", "lua");
    if (ImGui::Button("?")) ImGui::OpenPopup("##forjaHelp");
    if (ImGui::BeginPopup("##forjaHelp")) {
        ImGui::TextUnformatted("Programar con bloques");
        ImGui::Separator();
        ImGui::TextUnformatted("1. Pon un disparador (+ Disparador): \"Al empezar\", \"Cada cuadro\", \"Al chocar\"...");
        ImGui::TextUnformatted("2. Arrastra bloques de la izquierda debajo del disparador (o haz clic en uno:");
        ImGui::TextUnformatted("   se pone debajo del bloque elegido).");
        ImGui::TextUnformatted("3. Cambia los valores en los huecos blancos; la v cambia el tipo de valor.");
        ImGui::TextUnformatted("4. Se guarda solo. Pon el script (el .lua con el mismo nombre) en el objeto y dale a Play.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Clic derecho o \"...\" en un bloque: duplicar, copiar, subir, bajar, borrar.");
        ImGui::TextUnformatted("Saltar y Empujar necesitan un Rigidbody (3D) o un Rigidbody 2D.");
        ImGui::TextUnformatted("Ver C# muestra los mismos bloques escritos en C# estilo Unity.");
        ImGui::EndPopup();
    }
}

void ForjaBlocksEditor::drawPalette() {
    const bool d2 = is2D();
    for (const char* cat : kCats) {
        const bool open = category == cat;
        const ImU32 col = catColor(cat);
        ImVec4 c = ImGui::ColorConvertU32ToFloat4(col);
        if (!open) c = ImVec4(c.x * 0.45f + 0.12f, c.y * 0.45f + 0.12f, c.z * 0.45f + 0.12f, 1);
        ImGui::PushStyleColor(ImGuiCol_Button, c);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::ColorConvertU32ToFloat4(col));
        ImGui::PushStyleColor(ImGuiCol_Text, open ? kInk : kWhite);
        if (ImGui::Button(cat, ImVec2(-1, 0))) category = cat;
        ImGui::PopStyleColor(3);
        if (!open) continue;
        ImGui::Spacing();
        int i = 0;
        for (const BlockDef& b : blocks()) {
            i++;
            if (category != b.cat) continue;
            ImGui::PushID(i);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x;
            const float h = ImGui::GetFrameHeight() + 6;
            const bool clicked = ImGui::InvisibleButton("##block", ImVec2(w, h));
            const bool hovered = ImGui::IsItemHovered();
            ImDrawList* dl = ImGui::GetWindowDrawList();
            drawShape(dl, p, {w, h}, col, false, 8);
            if (hovered) dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(255, 255, 255, 40), 8);
            dl->AddText(ImVec2(p.x + 10, p.y + (h - ImGui::GetFontSize()) * 0.5f), ImGui::ColorConvertFloat4ToU32(kInk), b.label);
            if (clicked && ImGui::GetIO().MouseDragMaxDistanceSqr[0] < 36.0f) insertNew(b.make(d2));
            if (ImGui::BeginDragDropSource()) {
                const std::string payload = b.make(d2).dump();
                ImGui::SetDragDropPayload("FORJA_NEW", payload.c_str(), payload.size() + 1);
                ImGui::TextUnformatted(b.label);
                ImGui::EndDragDropSource();
            }
            if (hovered && b.tip) ImGui::SetTooltip("%s", b.tip);
            ImGui::PopID();
            ImGui::Dummy(ImVec2(0, 2));
        }
        ImGui::Spacing();
    }
}

void ForjaBlocksEditor::drawCanvas() {
    Json& triggers = doc["triggers"];
    if (triggers.empty()) {
        ImGui::Spacing();
        ImGui::TextWrapped("Este script todavía no hace nada. Toca \"+ Disparador\" arriba (por ejemplo \"Al empezar\").");
        if (ImGui::Button("+ Al empezar")) addTrigger("start");
        ImGui::SameLine();
        if (ImGui::Button("+ Cada cuadro")) addTrigger("update");
    }
    for (size_t i = 0; i < triggers.size(); i++) {
        drawTrigger(i);
        ImGui::Dummy(ImVec2(0, 10));
    }
    ImGui::Dummy(ImVec2(0, 120));
    // clic en el fondo: nada elegido
    if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered()) { selected.clear(); selectedList.clear(); }
}

void ForjaBlocksEditor::drawTrigger(size_t index) {
    const std::string path = "/triggers/" + std::to_string(index);
    Json& t = doc.at(ptr(path));
    ImGui::PushID(path.c_str());
    const bool off = B(t, "off");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    drawShape(dl, p0, sizes[path], off ? rgb(150, 150, 155) : catColor("Eventos"), selectedList == path + "/body" && selected.empty(), 12);
    ImGui::PushStyleColor(ImGuiCol_Text, kInk);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(1, 1, 1, 1));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.92f, 0.95f, 1, 1));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0.12f));
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(0, 2));
    ImGui::Indent(10);
    const std::string trig = S(t, "trig");
    std::string title = trig;
    for (auto& k : kTriggers) if (trig == k.first) title = k.second;
    label(title, true);
    const std::string key = S(t, "key", "Space");
    if (trig == "keydown" || trig == "keyup" || trig == "keyhold" || trig == "keynothold") {
        std::string k = key;
        std::vector<std::pair<std::string, std::string>> keys = keyList();
        std::vector<std::pair<const char*, const char*>> opts;
        for (auto& kv : keys) opts.push_back({kv.first.c_str(), kv.second.c_str()});
        if (combo("##key", k, opts)) t["key"] = k;
    } else if (trig == "touch" || trig == "untouch") {
        label("con etiqueta o nombre");
        textField("##filter", t, "filter", 60);
        ImGui::TextDisabled("(vacío = cualquiera)");
        ImGui::SameLine(0, 5);
    } else if (trig == "every") {
        float sec = static_cast<float>(t.value("sec", 1.0));
        ImGui::SetNextItemWidth(56);
        if (ImGui::DragFloat("##sec", &sec, 0.05f, 0.02f, 3600.0f, "%.2f")) t["sec"] = static_cast<double>(sec);
        ImGui::SameLine(0, 5);
        label("segundos");
    } else if (trig == "broadcast") {
        textField("##msg", t, "msg", 80);
    } else if (trig == "func") {
        label("llamada");
        textField("##fname", t, "fname", 80);
        ImGui::TextDisabled("(recibe Valor, Valor 2, Valor 3)");
        ImGui::SameLine(0, 5);
    }
    if (off) { label("(apagado)"); }
    if (ImGui::SmallButton("...")) ImGui::OpenPopup("##trigMenu");
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseHoveringRect(p0, ImVec2(p0.x + sizes[path].first, p0.y + ImGui::GetFrameHeight() + 6))) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) ImGui::OpenPopup("##trigMenu");
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered()) { selected.clear(); selectedList = path + "/body"; }
    }
    triggerMenu(index);
    if (!t.contains("body") || !t["body"].is_array()) t["body"] = Json::array();
    ImGui::Indent(14);
    drawList(path + "/body", 0);
    ImGui::Unindent(14);
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::Unindent(10);
    ImGui::EndGroup();
    ImGui::PopStyleColor(4);
    const ImVec2 mx = ImGui::GetItemRectMax();
    sizes[path] = {std::max(mx.x - p0.x + 10, 260.0f), mx.y - p0.y};
    ImGui::PopID();
}

void ForjaBlocksEditor::dropZone(const std::string& listPath, size_t index, float width) {
    ImGui::PushID(static_cast<int>(index) + 100000);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##drop", ImVec2(std::max(width, 120.0f), 7));
    if (ImGui::BeginDragDropTarget()) {
        const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("FORJA_NEW", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
        const ImGuiPayload* mv = pl ? nullptr : ImGui::AcceptDragDropPayload("FORJA_MOVE", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect);
        const ImGuiPayload* any = pl ? pl : mv;
        if (any) {
            ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x, p.y + 1), ImVec2(p.x + std::max(width, 120.0f), p.y + 6), kSelect, 3);
            if (any->IsDelivery()) {
                const std::string data(static_cast<const char*>(any->Data));
                if (pl) {
                    Json node = Json::parse(data, nullptr, false);
                    if (node.is_object()) pending.push_back([this, listPath, index, node]() {
                        Json& l = doc.at(ptr(listPath));
                        const size_t at = std::min(index, l.size());
                        l.insert(l.begin() + static_cast<long>(at), node);
                        selected = listPath + "/" + std::to_string(at);
                    });
                } else {
                    pending.push_back([this, data, listPath, index]() { move(data, listPath, index); });
                }
            }
        }
        ImGui::EndDragDropTarget();
    }
    ImGui::PopID();
}

void ForjaBlocksEditor::drawList(const std::string& listPath, int depth) {
    Json& list = doc.at(ptr(listPath));
    ImGui::PushID(listPath.c_str());
    if (list.empty()) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##empty", ImVec2(220, ImGui::GetFrameHeight()));
        const bool sel = selectedList == listPath;
        ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + 220, p.y + ImGui::GetFrameHeight()), sel ? kSelect : IM_COL32(0, 0, 0, 110), 6, 0, sel ? 2.5f : 1.5f);
        ImGui::GetWindowDrawList()->AddText(ImVec2(p.x + 10, p.y + ImGui::GetStyle().FramePadding.y), IM_COL32(0, 0, 0, 150), "arrastra bloques aquí");
        if (ImGui::IsItemClicked()) { selectedList = listPath; selected.clear(); }
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("FORJA_NEW")) {
                Json node = Json::parse(std::string(static_cast<const char*>(pl->Data)), nullptr, false);
                if (node.is_object()) pending.push_back([this, listPath, node]() { doc.at(ptr(listPath)).push_back(node); selected = listPath + "/0"; });
            }
            if (const ImGuiPayload* mv = ImGui::AcceptDragDropPayload("FORJA_MOVE")) {
                const std::string from(static_cast<const char*>(mv->Data));
                pending.push_back([this, from, listPath]() { move(from, listPath, 0); });
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::PopID();
        return;
    }
    float width = 200;
    for (size_t i = 0; i < list.size(); i++) {
        auto it = sizes.find(listPath + "/" + std::to_string(i));
        if (it != sizes.end()) width = std::max(width, it->second.first);
    }
    dropZone(listPath, 0, width);
    for (size_t i = 0; i < list.size(); i++) {
        drawStatement(listPath, i, depth);
        dropZone(listPath, i + 1, width);
    }
    ImGui::PopID();
}

void ForjaBlocksEditor::drawStatement(const std::string& listPath, size_t index, int depth) {
    const std::string path = listPath + "/" + std::to_string(index);
    Json& n = doc.at(ptr(path));
    ImGui::PushID(static_cast<int>(index));
    const bool off = B(n, "off");
    const std::string t = S(n, "t");
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    drawShape(dl, p0, sizes[path], off ? rgb(150, 150, 155) : catColor(catOf(n)), selected == path);
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(0, 1));
    ImGui::Indent(6);

    // agarradera: arrastrar para mover, clic para elegir, clic derecho para el menú
    auto grip = [&]() {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0.15f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0.25f));
        ImGui::Button("::##grip");
        ImGui::PopStyleColor(3);
        if (ImGui::IsItemClicked()) { selected = path; selectedList = listPath; }
        if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) ImGui::OpenPopup("##stmtMenu");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Arrastra para mover. Clic derecho: duplicar, copiar, borrar...");
        if (ImGui::BeginDragDropSource()) {
            ImGui::SetDragDropPayload("FORJA_MOVE", path.c_str(), path.size() + 1);
            ImGui::TextUnformatted("mover bloque");
            ImGui::EndDragDropSource();
        }
        ImGui::SameLine(0, 4);
    };

    if (t == "if") {
        if (!n.contains("branches") || !n["branches"].is_array() || n["branches"].empty())
            n["branches"] = Json::array({D({{"cond", Bool(true)}, {"body", Json::array()}})});
        Json& brs = n["branches"];
        for (size_t k = 0; k < brs.size(); k++) {
            Json& br = brs[k];
            ImGui::PushID(static_cast<int>(k) + 500);
            if (k == 0) grip();
            if (br.contains("cond")) {
                label(k == 0 ? "Si" : "Si no, si", true);
                slot(br["cond"], "cond");
                label("entonces");
            } else label("Si no", true);
            if (k == 0) { if (ImGui::SmallButton("...")) ImGui::OpenPopup("##stmtMenu"); }
            else if (ImGui::SmallButton("x")) { const size_t kk = k; pending.push_back([this, path, kk]() { Json& b = doc.at(ptr(path + "/branches")); if (kk < b.size()) b.erase(kk); }); }
            if (k == 0) statementMenu(listPath, index);
            if (!br.contains("body") || !br["body"].is_array()) br["body"] = Json::array();
            ImGui::Indent(16);
            drawList(path + "/branches/" + std::to_string(k) + "/body", depth + 1);
            ImGui::Unindent(16);
            ImGui::PopID();
        }
        if (ImGui::SmallButton("+ si no, si...")) {
            pending.push_back([this, path]() {
                Json& b = doc.at(ptr(path + "/branches"));
                size_t at = b.size();
                if (at > 0 && !b[at - 1].contains("cond")) at--;
                b.insert(b.begin() + static_cast<long>(at), D({{"cond", Bool(true)}, {"body", Json::array()}}));
            });
        }
        const bool hasElse = !brs.empty() && !brs[brs.size() - 1].contains("cond");
        if (!hasElse) {
            ImGui::SameLine();
            if (ImGui::SmallButton("+ si no")) pending.push_back([this, path]() { doc.at(ptr(path + "/branches")).push_back(D({{"body", Json::array()}})); });
        }
    } else {
        grip();
        drawTemplate(n, templateOf(n), path);
        if (ImGui::SmallButton("...")) ImGui::OpenPopup("##stmtMenu");
        statementMenu(listPath, index);
        if (isContainer(n)) {
            if (!n.contains("body") || !n["body"].is_array()) n["body"] = Json::array();
            ImGui::Indent(16);
            drawList(path + "/body", depth + 1);
            ImGui::Unindent(16);
        }
    }
    ImGui::Unindent(6);
    ImGui::Dummy(ImVec2(0, 1));
    ImGui::EndGroup();
    const ImVec2 mx = ImGui::GetItemRectMax();
    sizes[path] = {mx.x - p0.x + 8, mx.y - p0.y};
    ImGui::PopID();
}

void ForjaBlocksEditor::drawTemplate(Json& n, const std::string& tpl, const std::string& nodePath) {
    size_t i = 0;
    int slotIndex = 0;
    while (i < tpl.size()) {
        const size_t a = tpl.find('{', i);
        const std::string text = tpl.substr(i, a == std::string::npos ? std::string::npos : a - i);
        std::string trimmed = text;
        trimmed.erase(0, trimmed.find_first_not_of(' '));
        if (!trimmed.empty()) trimmed.erase(trimmed.find_last_not_of(' ') + 1);
        if (!trimmed.empty()) label(trimmed, slotIndex == 0 && i == 0);
        if (a == std::string::npos) break;
        const size_t b = tpl.find('}', a);
        const std::string inner = tpl.substr(a + 1, b - a - 1);
        i = b + 1;
        std::string kind, key = inner;
        const size_t colon = inner.find(':');
        if (colon != std::string::npos) { kind = inner.substr(0, colon); key = inner.substr(colon + 1); }
        ImGui::PushID(slotIndex++);
        if (key.size() >= 2 && key[0] == 'a' && std::isdigit(static_cast<unsigned char>(key[1]))) {
            const size_t idx = static_cast<size_t>(std::stoul(key.substr(1)));
            if (!n.contains("args") || !n["args"].is_array()) n["args"] = Json::array();
            while (n["args"].size() <= idx) n["args"].push_back(Num(0));
            slot(n["args"][idx], key);
        } else if (kind.empty() && key == "target") {
            if (!n.contains("target")) n["target"] = Self();
            slot(n["target"], "target");
        } else if (kind == "e") {
            if (!n.contains(key)) n[key] = Num(0);
            slot(n[key], key);
        } else if (kind == "s") {
            if (key == "vprop") {
                std::string p = S(n, "prop");
                Json tmp = D({{"v", p.rfind("Var.", 0) == 0 ? p.substr(4) : p}});
                if (textField("##vprop", tmp, "v", 50)) n["prop"] = "Var." + S(tmp, "v");
            } else textField(("##" + key).c_str(), n, key.c_str(), 50);
        } else if (kind == "op") {
            std::string op = S(n, key.c_str(), "=");
            if (combo("##op", op, kOps)) n[key] = op;
        } else if (kind == "prop") {
            std::string p = S(n, key.c_str(), "Unity.x");
            if (combo("##prop", p, kProps)) n[key] = p;
        } else if (kind == "var" || kind == "gvar") {
            if (!n.contains(key) || !n[key].is_object()) n[key] = D({{"e", kind}, {"name", "valor"}});
            textField("##name", n[key], "name", 60);
        }
        ImGui::PopID();
    }
    (void)nodePath;
}

// --------------------------------------------------------------- huecos de valores
bool ForjaBlocksEditor::slot(Json& v, const std::string& id) {
    if (!v.is_object() || !v.contains("e")) v = Num(0);
    const std::string k = S(v, "e");
    ImGui::PushID(id.c_str());
    ImU32 pill;
    if (k == "num" || k == "str" || k == "bool" || k == "color") pill = rgb(250, 250, 252);
    else if (k == "var" || k == "gvar") pill = rgb(255, 180, 130);
    else if (k == "self" || k == "param" || k == "player" || k == "obj" || k == "findTag") pill = rgb(215, 195, 255);
    else if (k == "cmp" || k == "and" || k == "or" || k == "not" || k == "keyDown" || k == "keyPressed" || k == "exists" || k == "chance" || k == "isTeam") pill = rgb(150, 235, 160);
    else pill = rgb(160, 215, 255);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const std::string key = "slot" + std::to_string(ImGui::GetID("##pill"));
    auto& sz = sizes[key];
    if (sz.first > 0) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(p0, ImVec2(p0.x + sz.first, p0.y + sz.second), pill, 7);
        dl->AddRect(p0, ImVec2(p0.x + sz.first, p0.y + sz.second), IM_COL32(0, 0, 0, 160), 7, 0, 1.5f);
    }
    ImGui::BeginGroup();
    ImGui::Dummy(ImVec2(2, 0));
    ImGui::SameLine(0, 3);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(1, 1, 1, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0.08f));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(1, 1, 1, 1));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    if (k == "num") {
        double d = v.value("v", 0.0);
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%g", d);
        ImGui::SetNextItemWidth(std::max(34.0f, textWidth(buf) + 14));
        if (ImGui::InputDouble("##n", &d, 0, 0, "%g")) v["v"] = d;
        ImGui::SameLine(0, 2);
    } else if (k == "str") {
        label("\"");
        ImGui::SameLine(0, 0);
        textField("##s", v, "v", 40);
        ImGui::SameLine(0, 0);
        label("\"");
    } else if (k == "bool") {
        std::string b = v.value("v", true) ? "1" : "0";
        if (combo("##b", b, {{"1", "verdadero"}, {"0", "falso"}})) v["v"] = b == "1";
    } else if (k == "color") {
        std::string hex = S(v, "v", "#FFFFFF");
        unsigned r = 255, g = 255, b = 255;
        if (hex.size() >= 7) std::sscanf(hex.c_str() + 1, "%02x%02x%02x", &r, &g, &b);
        float c[3] = {r / 255.0f, g / 255.0f, b / 255.0f};
        if (ImGui::ColorEdit3("##c", c, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
            char out[16];
            std::snprintf(out, sizeof(out), "#%02X%02X%02X", static_cast<int>(c[0] * 255 + 0.5f), static_cast<int>(c[1] * 255 + 0.5f), static_cast<int>(c[2] * 255 + 0.5f));
            v["v"] = std::string(out);
        }
        ImGui::SameLine(0, 2);
    } else if (k == "var") {
        textField("##v", v, "name", 50);
    } else if (k == "gvar") {
        label("global");
        textField("##g", v, "name", 50);
    } else if (k == "self") {
        label("Yo");
    } else if (k == "player") {
        label("Jugador");
    } else if (k == "param") {
        std::string p = S(v, "name", "Colisionador");
        if (combo("##p", p, kParams)) v["name"] = p;
    } else if (k == "obj") {
        label("Objeto");
        textField("##o", v, "name", 50);
    } else if (k == "findTag") {
        label("con etiqueta");
        textField("##t", v, "tag", 50);
    } else if (k == "prop") {
        if (!v.contains("target")) v["target"] = Self();
        slot(v["target"], "target");
        std::string p = S(v, "prop", "Unity.x");
        if (p.rfind("Var.", 0) == 0) {
            label("variable");
            Json tmp = D({{"v", p.substr(4)}});
            if (textField("##vp", tmp, "v", 50)) v["prop"] = "Var." + S(tmp, "v");
        } else {
            label("·");
            if (combo("##pp", p, kProps)) v["prop"] = p;
        }
    } else if (k == "arith" || k == "cmp") {
        if (!v.contains("a")) v["a"] = Num(0);
        if (!v.contains("b")) v["b"] = Num(0);
        slot(v["a"], "a");
        std::string op = S(v, "op", k == "arith" ? "+" : "=");
        if (op == "*") op = "×";
        if (op == "/") op = "÷";
        if (op == "==") op = "=";
        if (op == "!=") op = "≠";
        if (op == ">=") op = "≥";
        if (op == "<=") op = "≤";
        if (combo("##op", op, k == "arith" ? kArith : kCmp)) v["op"] = op;
        slot(v["b"], "b");
    } else if (k == "mod") {
        slot(v["a"], "a"); label("resto de dividir por"); slot(v["b"], "b");
    } else if (k == "and" || k == "or") {
        slot(v["a"], "a"); label(k == "and" ? "y" : "o", true); slot(v["b"], "b");
    } else if (k == "not") {
        label("no", true); slot(v["a"], "a");
    } else if (k == "rand") {
        label("al azar de"); slot(v["a"], "a"); label("a"); slot(v["b"], "b");
    } else if (k == "math") {
        std::string fn = S(v, "fn", "round");
        if (combo("##fn", fn, kMath)) v["fn"] = fn;
        slot(v["a"], "a");
    } else if (k == "math2") {
        std::string fn = S(v, "fn", "max");
        if (combo("##fn", fn, kMath2)) v["fn"] = fn;
        slot(v["a"], "a"); slot(v["b"], "b");
    } else if (k == "clamp") {
        label("limitar"); slot(v["a"], "a"); label("entre"); slot(v["b"], "b"); label("y"); slot(v["c"], "c");
    } else if (k == "cond") {
        label("si"); slot(v["c"], "c"); label("entonces"); slot(v["a"], "a"); label("si no"); slot(v["b"], "b");
    } else if (k == "keyDown" || k == "keyPressed") {
        label(k == "keyDown" ? "¿tecla" : "¿recién pulsó");
        std::string key = S(v, "key", "Space");
        std::vector<std::pair<std::string, std::string>> keys = keyList();
        std::vector<std::pair<const char*, const char*>> opts;
        for (auto& kv : keys) opts.push_back({kv.first.c_str(), kv.second.c_str()});
        if (combo("##k", key, opts)) v["key"] = key;
        label("?");
    } else if (k == "exists") {
        label("¿existe"); slot(v["a"], "a"); label("?");
    } else if (k == "isTeam") {
        slot(v["a"], "a"); label("¿tiene etiqueta"); textField("##team", v, "team", 50); label("?");
    } else if (k == "chance") {
        slot(v["a"], "a"); label("% de probabilidad");
    } else if (k == "axis") {
        label("eje");
        std::string ax = S(v, "name", "Horizontal");
        if (combo("##ax", ax, kAxis)) v["name"] = ax;
    } else if (k == "sysprop") {
        std::string p = S(v, "prop", "time");
        if (combo("##sp", p, kSys)) v["prop"] = p;
    } else if (k == "dist") {
        label("distancia de"); slot(v["a"], "a"); label("a"); slot(v["b"], "b");
    } else if (k == "callf") {
        label("función"); textField("##f", v, "name", 50); label("de");
        if (!v.contains("target")) v["target"] = Self();
        slot(v["target"], "target");
    } else if (k == "toStr") {
        label("texto de"); slot(v["a"], "a");
    } else if (k == "len") {
        label("largo de"); slot(v["a"], "a");
    } else {
        label("(" + k + ")");
    }
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    // la flechita: cambiar el tipo de valor
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0.12f));
    if (ImGui::SmallButton("v##kind")) ImGui::OpenPopup("##exprMenu");
    ImGui::PopStyleColor(2);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Cambiar el tipo de valor (número, variable, operación, condición...)");
    exprMenu(v);
    ImGui::EndGroup();
    const ImVec2 mx = ImGui::GetItemRectMax();
    sz = {mx.x - p0.x + 3, mx.y - p0.y};
    ImGui::SameLine(0, 5);
    ImGui::PopID();
    return false;
}

void ForjaBlocksEditor::exprMenu(Json& v) {
    if (!ImGui::BeginPopup("##exprMenu")) return;
    ThemeText theme;
    std::string openGroup;
    bool groupOpen = false;
    auto choose = [&](const std::string& k) {
        Json nv = newExpr(k);
        // el valor de antes va al primer hueco del nuevo (así no se pierde)
        if (nv.contains("a") && k != "dist" && k != "exists") nv["a"] = v;
        v = nv;
    };
    for (auto& kv : kExprKinds) {
        std::string labelText = kv.second;
        const size_t slash = labelText.find('/');
        if (slash != std::string::npos) {
            const std::string group = labelText.substr(0, slash);
            if (group != openGroup) {
                if (groupOpen) ImGui::EndMenu();
                openGroup = group;
                groupOpen = ImGui::BeginMenu(group.c_str());
            }
            if (groupOpen && ImGui::MenuItem(labelText.substr(slash + 1).c_str())) choose(kv.first);
        } else {
            if (groupOpen) { ImGui::EndMenu(); groupOpen = false; }
            openGroup.clear();
            if (ImGui::MenuItem(labelText.c_str())) choose(kv.first);
        }
    }
    if (groupOpen) ImGui::EndMenu();
    ImGui::Separator();
    if (ImGui::MenuItem("Copiar valor")) ImGui::SetClipboardText(v.dump().c_str());
    if (ImGui::MenuItem("Pegar valor")) {
        const char* c = ImGui::GetClipboardText();
        Json d = Json::parse(c ? c : "", nullptr, false);
        if (d.is_object() && d.contains("e")) v = d;
    }
    ImGui::EndPopup();
}

// ------------------------------------------------------------------- menús
void ForjaBlocksEditor::statementMenu(const std::string& listPath, size_t index) {
    if (!ImGui::BeginPopup("##stmtMenu")) return;
    ThemeText theme;
    const std::string path = listPath + "/" + std::to_string(index);
    Json& n = doc.at(ptr(path));
    const size_t count = doc.at(ptr(listPath)).size();
    if (ImGui::MenuItem("Duplicar")) pending.push_back([this, listPath, index]() { Json& l = doc.at(ptr(listPath)); l.insert(l.begin() + static_cast<long>(index) + 1, l[index]); });
    if (ImGui::MenuItem("Copiar")) { clipboard = n; ImGui::SetClipboardText(n.dump().c_str()); }
    if (!clipboard.is_null() && ImGui::MenuItem("Pegar debajo")) { Json c = clipboard; pending.push_back([this, listPath, index, c]() { Json& l = doc.at(ptr(listPath)); l.insert(l.begin() + static_cast<long>(index) + 1, c); }); }
    ImGui::Separator();
    if (index > 0 && ImGui::MenuItem("Subir")) pending.push_back([this, listPath, index]() { Json& l = doc.at(ptr(listPath)); std::swap(l[index], l[index - 1]); selected = listPath + "/" + std::to_string(index - 1); });
    if (index + 1 < count && ImGui::MenuItem("Bajar")) pending.push_back([this, listPath, index]() { Json& l = doc.at(ptr(listPath)); std::swap(l[index], l[index + 1]); selected = listPath + "/" + std::to_string(index + 1); });
    const bool off = B(n, "off");
    if (ImGui::MenuItem(off ? "Activar bloque" : "Desactivar bloque (no se ejecuta)")) pending.push_back([this, path, off]() { doc.at(ptr(path))["off"] = !off; });
    if (S(n, "t") == "while") {
        const bool nw = B(n, "noWait");
        if (ImGui::MenuItem("Sin esperar entre vueltas", nullptr, nw)) pending.push_back([this, path, nw]() { doc.at(ptr(path))["noWait"] = !nw; });
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Borrar")) pending.push_back([this, listPath, index]() { Json& l = doc.at(ptr(listPath)); if (index < l.size()) l.erase(index); selected.clear(); });
    ImGui::EndPopup();
}

void ForjaBlocksEditor::triggerMenu(size_t index) {
    if (!ImGui::BeginPopup("##trigMenu")) return;
    ThemeText theme;
    Json& t = doc["triggers"][index];
    const bool off = B(t, "off");
    const size_t count = doc["triggers"].size();
    if (ImGui::MenuItem(off ? "Encender" : "Apagar")) pending.push_back([this, index, off]() { doc["triggers"][index]["off"] = !off; });
    if (ImGui::MenuItem("Duplicar")) pending.push_back([this, index]() { Json& l = doc["triggers"]; l.insert(l.begin() + static_cast<long>(index) + 1, l[index]); });
    if (ImGui::MenuItem("Copiar")) ImGui::SetClipboardText(t.dump().c_str());
    if (index > 0 && ImGui::MenuItem("Subir")) pending.push_back([this, index]() { std::swap(doc["triggers"][index], doc["triggers"][index - 1]); });
    if (index + 1 < count && ImGui::MenuItem("Bajar")) pending.push_back([this, index]() { std::swap(doc["triggers"][index], doc["triggers"][index + 1]); });
    ImGui::Separator();
    if (ImGui::MenuItem("Borrar disparador")) pending.push_back([this, index]() { doc["triggers"].erase(index); selected.clear(); selectedList.clear(); });
    ImGui::EndPopup();
}

// ------------------------------------------------------------ cambios de estructura
void ForjaBlocksEditor::insertNew(const Json& node) {
    pending.push_back([this, node]() {
        if (!selected.empty()) {
            const size_t slash = selected.find_last_of('/');
            const std::string list = selected.substr(0, slash);
            const size_t idx = static_cast<size_t>(std::stoul(selected.substr(slash + 1)));
            Json& l = doc.at(ptr(list));
            const size_t at = std::min(idx + 1, l.size());
            l.insert(l.begin() + static_cast<long>(at), node);
            selected = list + "/" + std::to_string(at);
            return;
        }
        std::string list = selectedList;
        if (list.empty() || !doc.contains(ptr(list))) {
            if (doc["triggers"].empty()) doc["triggers"].push_back(D({{"trig", "start"}, {"body", Json::array()}}));
            list = "/triggers/" + std::to_string(doc["triggers"].size() - 1) + "/body";
        }
        Json& l = doc.at(ptr(list));
        l.push_back(node);
        selected = list + "/" + std::to_string(l.size() - 1);
    });
}

void ForjaBlocksEditor::addTrigger(const std::string& kind) {
    pending.push_back([this, kind]() {
        Json t = D({{"trig", kind}, {"body", Json::array()}});
        if (kind.rfind("key", 0) == 0) t["key"] = "Space";
        if (kind == "every") t["sec"] = 1.0;
        if (kind == "func") t["fname"] = "miFuncion";
        if (kind == "broadcast") t["msg"] = "empezar";
        if (kind == "touch" || kind == "untouch") t["filter"] = "";
        doc["triggers"].push_back(t);
        selected.clear();
        selectedList = "/triggers/" + std::to_string(doc["triggers"].size() - 1) + "/body";
    });
}

void ForjaBlocksEditor::move(const std::string& fromPath, const std::string& toList, size_t toIndex) {
    // no se puede meter un bloque dentro de sí mismo
    if (toList.rfind(fromPath + "/", 0) == 0) return;
    const size_t slash = fromPath.find_last_of('/');
    const std::string fromList = fromPath.substr(0, slash);
    const size_t fromIndex = static_cast<size_t>(std::stoul(fromPath.substr(slash + 1)));
    Json& src = doc.at(ptr(fromList));
    if (fromIndex >= src.size()) return;
    Json node = src[fromIndex];
    src.erase(fromIndex);
    // si la lista de destino está después en la misma lista de origen, su ruta cambió
    std::string target = toList;
    const std::string prefix = fromList + "/";
    if (target.rfind(prefix, 0) == 0) {
        const size_t end = target.find('/', prefix.size());
        const size_t i = static_cast<size_t>(std::stoul(target.substr(prefix.size(), end - prefix.size())));
        if (i > fromIndex) target = prefix + std::to_string(i - 1) + (end == std::string::npos ? "" : target.substr(end));
    }
    size_t at = toIndex;
    if (target == fromList && fromIndex < at) at--;
    Json& dst = doc.at(ptr(target));
    at = std::min(at, dst.size());
    dst.insert(dst.begin() + static_cast<long>(at), node);
    selected = target + "/" + std::to_string(at);
}

void ForjaBlocksEditor::drawCode() {
    ImGui::TextUnformatted(codeLang == "cs" ? "Tus bloques escritos en C# estilo Unity" : "El Lua que usa el motor");
    ImGui::SameLine();
    if (ImGui::SmallButton("Copiar")) ImGui::SetClipboardText(codeText.c_str());
    ImGui::Separator();
    ImGui::InputTextMultiline("##code", codeText.data(), codeText.size() + 1, ImVec2(-1, -1), ImGuiInputTextFlags_ReadOnly);
}
