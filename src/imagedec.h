// Forja 3D — leer imágenes PNG y JPG (propio, sin librerías), para las texturas de los modelos.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;   // fila de arriba primero
};

// lee PNG o JPG (baseline) desde los bytes del archivo; false si no se pudo
bool decodeImage(const std::string& bytes, Image& out, std::string* err = nullptr);
// zlib (lo usa el PNG)
bool inflateZlib(const uint8_t* data, size_t n, std::vector<uint8_t>& out);
