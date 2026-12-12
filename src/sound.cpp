// Forja 3D — ver sound.h
#include "sound.h"
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include "plat.h"
#include "files.h"

namespace {
const int RATE = 22050;

std::string wav(const std::vector<float>& s) {
    std::string out(44 + s.size() * 2, '\0');
    auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&out[at], &v, 4); };
    auto put16 = [&](size_t at, uint16_t v) { std::memcpy(&out[at], &v, 2); };
    std::memcpy(&out[0], "RIFF", 4); put32(4, (uint32_t)(36 + s.size() * 2)); std::memcpy(&out[8], "WAVEfmt ", 8);
    put32(16, 16); put16(20, 1); put16(22, 1); put32(24, RATE); put32(28, RATE * 2); put16(32, 2); put16(34, 16);
    std::memcpy(&out[36], "data", 4); put32(40, (uint32_t)(s.size() * 2));
    for (size_t i = 0; i < s.size(); i++) {
        const int16_t v = (int16_t)std::lround(std::fmax(-1.f, std::fmin(1.f, s[i])) * 26000);
        std::memcpy(&out[44 + i * 2], &v, 2);
    }
    return out;
}

// un tono que va de f0 a f1; onda: 0 cuadrada, 1 triangular, 2 ruido
void tone(std::vector<float>& s, float dur, float f0, float f1, int wave, float vol) {
    const int n = (int)(dur * RATE);
    float ph = 0;
    unsigned r = 22222;
    float noise = 0;
    for (int i = 0; i < n; i++) {
        const float t = (float)i / n;
        const float f = f0 + (f1 - f0) * t;
        ph += f / RATE;
        ph -= std::floor(ph);
        float v;
        if (wave == 0) v = ph < 0.5f ? 1.f : -1.f;
        else if (wave == 1) v = 4 * std::fabs(ph - 0.5f) - 1;
        else { if ((i % std::max(1, (int)(RATE / std::fmax(f, 50.f)))) == 0) { r = r * 1103515245u + 12345u; noise = ((r >> 16) & 0x7fff) / 16384.f - 1; } v = noise; }
        const float env = std::fmin(1.f, t * 40) * (1 - t);
        s.push_back(v * env * vol);
    }
}

std::string make(const std::string& n) {
    std::vector<float> s;
    if (n == "moneda") { tone(s, 0.06f, 988, 988, 0, 0.25f); tone(s, 0.22f, 1319, 1319, 0, 0.25f); }
    else if (n == "salto") tone(s, 0.18f, 300, 700, 0, 0.22f);
    else if (n == "golpe") { tone(s, 0.08f, 400, 120, 0, 0.3f); tone(s, 0.12f, 300, 60, 2, 0.3f); }
    else if (n == "disparo") tone(s, 0.16f, 900, 200, 2, 0.25f);
    else if (n == "explosion") tone(s, 0.45f, 500, 40, 2, 0.4f);
    else if (n == "vida") { tone(s, 0.08f, 523, 523, 1, 0.4f); tone(s, 0.08f, 659, 659, 1, 0.4f); tone(s, 0.16f, 784, 784, 1, 0.4f); }
    else if (n == "ganar") { for (float f : {523.f, 659.f, 784.f, 1047.f}) tone(s, 0.12f, f, f, 0, 0.22f); tone(s, 0.4f, 1047, 1047, 1, 0.35f); }
    else if (n == "perder") { for (float f : {392.f, 330.f, 262.f}) tone(s, 0.18f, f, f, 1, 0.35f); tone(s, 0.4f, 196, 150, 1, 0.35f); }
    else if (n == "pisar") tone(s, 0.12f, 600, 150, 1, 0.4f);
    else tone(s, 0.1f, 660, 660, 1, 0.3f);
    return wav(s);
}
std::map<std::string, std::string> bank;
}

const std::vector<std::string>& sound::names() {
    static const std::vector<std::string> n = {"moneda", "salto", "golpe", "disparo", "explosion", "vida", "pisar", "ganar", "perder"};
    return n;
}

void sound::play(const std::string& name) {
    auto it = bank.find(name);
    if (it == bank.end()) {
        std::string data;
        // tu sonido (.wav del proyecto) o uno hecho con ondas
        if (name.find('/') != std::string::npos) { if (!files::read(name, data)) return; }
        else data = make(name);
        it = bank.emplace(name, data).first;
    }
    plat::playWav(it->second);
}
