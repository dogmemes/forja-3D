// Forja 3D — JSON propio (leer y escribir), para los proyectos.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Json {
    enum Type { NUL, BOOL, NUM, STR, ARR, OBJ } type = NUL;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> a;
    std::vector<std::pair<std::string, Json>> o;   // orden de inserción

    Json() = default;
    Json(double v) : type(NUM), n(v) {}
    Json(int v) : type(NUM), n(v) {}
    Json(bool v) : type(BOOL), b(v) {}
    Json(const char* v) : type(STR), s(v) {}
    Json(const std::string& v) : type(STR), s(v) {}
    static Json array() { Json j; j.type = ARR; return j; }
    static Json object() { Json j; j.type = OBJ; return j; }

    bool isNull() const { return type == NUL; }
    const Json& operator[](const std::string& k) const;
    Json& operator[](const std::string& k);   // crea la clave (y vuelve el valor un objeto)
    const Json& operator[](size_t i) const { static Json nul; return type == ARR && i < a.size() ? a[i] : nul; }
    size_t size() const { return type == ARR ? a.size() : (type == OBJ ? o.size() : 0); }
    void push(const Json& v) { if (type != ARR) { type = ARR; a.clear(); } a.push_back(v); }
    bool has(const std::string& k) const { for (auto& p : o) if (p.first == k) return true; return false; }

    double num(double def = 0) const { return type == NUM ? n : (type == BOOL ? (b ? 1 : 0) : def); }
    int integer(int def = 0) const { return type == NUM ? (int)n : def; }
    bool boolean(bool def = false) const { return type == BOOL ? b : (type == NUM ? n != 0 : def); }
    std::string str(const std::string& def = "") const { return type == STR ? s : def; }

    static Json parse(const std::string& text, bool* ok = nullptr);
    std::string dump(int indent = -1) const;
};
