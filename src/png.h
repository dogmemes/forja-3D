// Forja 3D — escribir PNG sin librerías (sin compresión: sirve para capturas y portadas)
#pragma once
#include <cstdint>
#include <string>
#include <vector>

inline std::string pngEncode(int w, int h, const uint8_t* rgba, bool flipY) {
    static uint32_t crcTable[256];
    static bool crcReady = false;
    if (!crcReady) {
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t c = n;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            crcTable[n] = c;
        }
        crcReady = true;
    }
    auto crc = [&](const std::string& s) { uint32_t c = 0xFFFFFFFFu; for (unsigned char b : s) c = crcTable[(c ^ b) & 255] ^ (c >> 8); return c ^ 0xFFFFFFFFu; };
    auto be32 = [](uint32_t v) { std::string s(4, 0); s[0] = (char)(v >> 24); s[1] = (char)(v >> 16); s[2] = (char)(v >> 8); s[3] = (char)v; return s; };
    auto chunk = [&](const char* type, const std::string& data) { std::string t = std::string(type) + data; return be32((uint32_t)data.size()) + t + be32(crc(t)); };
    std::string raw;
    raw.reserve((size_t)(w * 4 + 1) * h);
    for (int y = 0; y < h; y++) {
        raw += '\0';
        const int sy = flipY ? h - 1 - y : y;
        raw.append((const char*)rgba + (size_t)sy * w * 4, (size_t)w * 4);
    }
    // zlib con bloques "stored"
    std::string z = "\x78\x01";
    uint32_t a = 1, b = 0;
    for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size(); i += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - i);
        z += (char)(i + n >= raw.size() ? 1 : 0);
        z += (char)(n & 255); z += (char)(n >> 8); z += (char)(~n & 255); z += (char)((~n >> 8) & 255);
        z.append(raw, i, n);
    }
    z += be32((b << 16) | a);
    std::string ihdr = be32((uint32_t)w) + be32((uint32_t)h) + std::string("\x08\x06\x00\x00\x00", 5);
    return std::string("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", ihdr) + chunk("IDAT", z) + chunk("IEND", "");
}
