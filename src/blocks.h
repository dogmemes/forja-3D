// Forja 3D — la lista de Bloques de Forja: qué dice cada bloque, de qué color es y qué casillas tiene.
// El editor de bloques los dibuja con esto y el juego (game.cpp) los ejecuta.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "gfx.h"
#include "project.h"

namespace blocks {

// las categorías, como en Forja 2D: Eventos, Movimiento, Control, Datos, Apariencia, Escena
struct Category { const char* name; unsigned color; const char* icon; };
const std::vector<Category>& categories();

// tipos de casilla:
//  N número (o el nombre de una variable)   T texto (con {variable})   V variable   A recurso u "jugador"
//  K tecla   D dirección   C comparación   S escena   R dibujo   P color   M sonido   H hora   O operación   U música
struct Def {
    const char* op;
    int cat;
    const char* label;                 // "Caminar hacia {} velocidad {}"
    const char* types;                 // una letra por casilla: "DN"
    std::vector<const char*> defaults;
    bool hat = false;                  // bloque amarillo de evento (va arriba)
    bool wraps = false;                // tiene un hueco adentro (Repetir, Si, Por siempre)
    bool wraps2 = false;               // y un segundo hueco ("si no")
};
const std::vector<Def>& defs();
const Def* find(const std::string& op);
Col color(const Def& d);

// opciones de una casilla de lista: (valor, lo que se ve)
std::vector<std::pair<std::string, std::string>> options(char type, const Project& p);
std::string shown(char type, const std::string& value, const Project& p);   // cómo se ve un valor guardado

Block make(const Def& d);
std::string soundName(const std::string& rel);   // "sonidos/salto.wav" -> "salto"              // bloque nuevo con sus valores por defecto
}
