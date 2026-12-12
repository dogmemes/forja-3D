// Forja 3D — ver gfx.h
#include "gfx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include "gen/assets.h"

namespace {

const char* VS = R"(#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aCol;
layout(location=3) in vec4 aRect;    // local x, y, ancho, alto
layout(location=4) in vec4 aShape;   // modo, radio, borde, desenfoque
layout(location=5) in vec4 aBorder;
uniform vec2 uView;
out vec2 vUV; out vec4 vCol; out vec4 vRect; out vec4 vShape; out vec4 vBorder;
void main() {
    gl_Position = vec4(aPos.x / uView.x * 2.0 - 1.0, 1.0 - aPos.y / uView.y * 2.0, 0.0, 1.0);
    vUV = aUV; vCol = aCol; vRect = aRect; vShape = aShape; vBorder = aBorder;
})";

const char* FS = R"(#version 330 core
in vec2 vUV; in vec4 vCol; in vec4 vRect; in vec4 vShape; in vec4 vBorder;
uniform sampler2D uTex;
out vec4 oCol;
float sdRound(vec2 p, vec2 b, float r) { vec2 q = abs(p) - b + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
void main() {
    int mode = int(vShape.x + 0.5);
    if (mode == 0 || mode == 3) {
        vec2 hs = vRect.zw * 0.5;
        float d = sdRound(vRect.xy - hs, hs, min(vShape.y, min(hs.x, hs.y)));
        if (mode == 3) { float a = 1.0 - smoothstep(-vShape.w, vShape.w, d); oCol = vec4(vCol.rgb, vCol.a * a); return; }
        float aa = 0.75;
        float inside = 1.0 - smoothstep(-aa, aa, d);
        float bw = vShape.z;
        vec4 c = vCol;
        if (bw > 0.0) { float b = smoothstep(-bw - aa, -bw + aa, d); c = mix(vCol, vBorder, b); }
        oCol = vec4(c.rgb, c.a * inside);
    } else if (mode == 1) {
        oCol = vec4(vCol.rgb, vCol.a * texture(uTex, vUV).r);
    } else {
        oCol = texture(uTex, vUV) * vCol;
    }
})";

struct Vtx { float x, y, u, v, r, g, b, a, lx, ly, rw, rh, mode, radius, border, blur, br, bg, bb, ba; };

GLuint prog = 0, vao = 0, vbo = 0, whiteTex = 0, iconTex = 0, artTex = 0, logoTex = 0;
GLint uView = -1;
GLuint boundTex = 0;
std::vector<Vtx> verts;
int vw = 1280, vh = 720;   // tamaño de la interfaz (ya dividido por la escala)
int pw = 1280, ph = 720;   // pixeles de verdad
float uiScale = 1.f;
struct Clip { int x, y, w, h; };
std::vector<Clip> clips;

struct FontData {
    GLuint tex = 0;
    int size = 0, w = 0, h = 0, ascent = 0, descent = 0;
    bool bold = false;
    std::unordered_map<unsigned, const GenGlyph*> glyphs;
};
FontData fonts[10];
std::unordered_map<std::string, int> iconIndex;
const int ART_CELL = 16;
int artN = 0;

GLuint compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(s, sizeof log, nullptr, log); std::fprintf(stderr, "shader: %s\n", log); }
    return s;
}

GLuint makeTex(int w, int h, GLenum fmt, const void* data, bool smooth) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, fmt == GL_RED ? GL_R8 : GL_RGBA8, w, h, 0, fmt, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, smooth ? GL_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

void useTex(GLuint t) {
    if (t == boundTex) return;
    gfx::flush();
    boundTex = t;
}

void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, Col c, float mode, float radius = 0, float border = 0, Col bc = Col(), float blur = 0, float pad = 0) {
    const float X0 = x - pad, Y0 = y - pad, X1 = x + w + pad, Y1 = y + h + pad;
    auto V = [&](float px, float py, float u, float v) {
        verts.push_back({px, py, u, v, c.r, c.g, c.b, c.a, px - x, py - y, w, h, mode, radius, border, blur, bc.r, bc.g, bc.b, bc.a});
    };
    V(X0, Y0, u0, v0); V(X1, Y0, u1, v0); V(X1, Y1, u1, v1);
    V(X0, Y0, u0, v0); V(X1, Y1, u1, v1); V(X0, Y1, u0, v1);
}

const FontData& font(gfx::FontSize s, bool bold) { return fonts[(bold ? 5 : 0) + (int)s]; }

unsigned nextCode(const std::string& s, size_t& i) {
    const unsigned char c = (unsigned char)s[i];
    if (c < 0x80) { i++; return c; }
    if ((c >> 5) == 6 && i + 1 < s.size()) { unsigned r = ((c & 31) << 6) | (s[i + 1] & 63); i += 2; return r; }
    if ((c >> 4) == 14 && i + 2 < s.size()) { unsigned r = ((c & 15) << 12) | ((s[i + 1] & 63) << 6) | (s[i + 2] & 63); i += 3; return r; }
    if (i + 3 < s.size()) { unsigned r = ((c & 7) << 18) | ((s[i + 1] & 63) << 12) | ((s[i + 2] & 63) << 6) | (s[i + 3] & 63); i += 4; return r; }
    i++;
    return '?';
}
}

bool gfx::init() {
    GLuint vs = compile(GL_VERTEX_SHADER, VS), fs = compile(GL_FRAGMENT_SHADER, FS);
    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) return false;
    uView = glGetUniformLocation(prog, "uView");
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLsizei st = sizeof(Vtx);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, st, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, st, (void*)(2 * 4));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, st, (void*)(4 * 4));
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, st, (void*)(8 * 4));
    glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, st, (void*)(12 * 4));
    glEnableVertexAttribArray(5); glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, st, (void*)(16 * 4));
    const unsigned char white[4] = {255, 255, 255, 255};
    whiteTex = makeTex(1, 1, GL_RGBA, white, false);
    // letras
    for (int f = 0; f < 10; f++) {
        const GenFont& g = kFonts[f];
        FontData& d = fonts[f];
        d.tex = makeTex(g.w, g.h, GL_RED, g.alpha, true);
        d.size = g.size; d.w = g.w; d.h = g.h; d.ascent = g.ascent; d.descent = g.descent;
        d.bold = std::strcmp(g.style, "bold") == 0;
    }
    for (const GenGlyph& gl : kGlyphs) fonts[gl.font].glyphs[gl.code] = &gl;
    // íconos, dibujos y logo
    iconTex = makeTex(kIconAtlasW, kIconAtlasH, GL_RGBA, kIconAtlas, true);
    for (int i = 0; i < kIconCount; i++) iconIndex[kIconNames[i]] = i;
    artN = (int)(sizeof(kArts) / sizeof(kArts[0]));
    std::vector<unsigned char> strip((size_t)artN * ART_CELL * ART_CELL * 4, 0);
    for (int i = 0; i < artN; i++) {
        const GenArt& a = kArts[i];
        for (int y = 0; y < std::min(a.h, ART_CELL); y++)
            for (int x = 0; x < std::min(a.w, ART_CELL); x++)
                std::memcpy(&strip[((size_t)y * artN * ART_CELL + (size_t)i * ART_CELL + x) * 4], &a.rgba[((size_t)y * a.w + x) * 4], 4);
    }
    artTex = makeTex(artN * ART_CELL, ART_CELL, GL_RGBA, strip.data(), false);
    logoTex = makeTex(128, 128, GL_RGBA, kLogo, true);
    return true;
}

void gfx::begin(int w, int h, float scale) {
    uiScale = scale > 0.3f ? scale : 1.f;
    pw = w; ph = h;
    vw = (int)std::lround(w / uiScale); vh = (int)std::lround(h / uiScale);
    glViewport(0, 0, w, h);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    verts.clear();
    boundTex = whiteTex;
    clips.clear();
    glDisable(GL_SCISSOR_TEST);
}

void gfx::flush() {
    if (verts.empty()) return;
    glUseProgram(prog);
    glUniform2f(uView, (float)vw, (float)vh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, boundTex);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(Vtx)), verts.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts.size());
    verts.clear();
}

void gfx::end() { flush(); glDisable(GL_SCISSOR_TEST); }
int gfx::viewW() { return vw; }
int gfx::viewH() { return vh; }
int gfx::pixelW() { return pw; }
int gfx::pixelH() { return ph; }
float gfx::scale() { return uiScale; }

void gfx::rect(float x, float y, float w, float h, Col fill, float radius, float border, Col bc) {
    if (w <= 0 || h <= 0) return;
    useTex(whiteTex);
    quad(x, y, w, h, 0, 0, 1, 1, fill, 0, radius, border, bc, 0, 1);
}

void gfx::shadowRect(float x, float y, float w, float h, float radius, float offsetY) {
    useTex(whiteTex);
    quad(x, y + offsetY, w, h, 0, 0, 1, 1, Col(0, 0, 0, 0.35f), 3, radius, 0, Col(), 3, 4);
}

float gfx::lineHeight(FontSize s) { const FontData& f = font(s, false); return (float)(f.ascent + f.descent); }

float gfx::textWidth(const std::string& s, FontSize size, bool bold) {
    const FontData& f = font(size, bold);
    float w = 0;
    for (size_t i = 0; i < s.size();) {
        const unsigned c = nextCode(s, i);
        auto it = f.glyphs.find(c);
        if (it == f.glyphs.end()) it = f.glyphs.find('?');
        if (it != f.glyphs.end()) w += it->second->adv;
    }
    return w;
}

float gfx::text(float x, float y, const std::string& s, Col c, FontSize size, bool bold) {
    const FontData& f = font(size, bold);
    useTex(f.tex);
    float px = std::floor(x + 0.5f);
    const float py = std::floor(y + 0.5f);
    for (size_t i = 0; i < s.size();) {
        const unsigned code = nextCode(s, i);
        auto it = f.glyphs.find(code);
        if (it == f.glyphs.end()) it = f.glyphs.find('?');
        if (it == f.glyphs.end()) continue;
        const GenGlyph& g = *it->second;
        if (code != ' ') {
            const float gx = std::floor(px + g.ox + 0.5f), gy = py + g.oy;
            quad(gx, gy, (float)g.w, (float)g.h, (float)g.x / f.w, (float)g.y / f.h, (float)(g.x + g.w) / f.w, (float)(g.y + g.h) / f.h, c, 1);
        }
        px += g.adv;
    }
    return px - x;
}

void gfx::textCentered(float cx, float cy, const std::string& s, Col c, FontSize size, bool bold) {
    const float w = textWidth(s, size, bold);
    const FontData& f = font(size, bold);
    text(cx - w * 0.5f, cy - (f.ascent + f.descent) * 0.5f, s, c, size, bold);
}

std::string gfx::ellipsize(const std::string& s, float maxW, FontSize size, bool bold) {
    if (textWidth(s, size, bold) <= maxW) return s;
    std::string t = s;
    while (!t.empty() && textWidth(t + "…", size, bold) > maxW) {
        t.pop_back();
        while (!t.empty() && (t.back() & 0xC0) == 0x80) t.pop_back();
        if (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0xC0) t.pop_back();
    }
    return t + "…";
}

bool gfx::hasIcon(const std::string& name) { return iconIndex.count(name) > 0; }

void gfx::icon(const std::string& name, float x, float y, float size, Col tint) {
    auto it = iconIndex.find(name);
    if (it == iconIndex.end()) return;
    useTex(iconTex);
    const int i = it->second;
    const float cs = (float)kIconSize;
    const float u0 = (i % kIconCols) * cs / kIconAtlasW, v0 = (i / kIconCols) * cs / kIconAtlasH;
    quad(x, y, size, size, u0, v0, u0 + cs / kIconAtlasW, v0 + cs / kIconAtlasH, tint, 2);
}

void gfx::iconFlipped(const std::string& name, float x, float y, float size, Col tint) {
    auto it = iconIndex.find(name);
    if (it == iconIndex.end()) return;
    useTex(iconTex);
    const int i = it->second;
    const float cs = (float)kIconSize;
    const float u0 = (i % kIconCols) * cs / kIconAtlasW, v0 = (i / kIconCols) * cs / kIconAtlasH;
    quad(x, y, size, size, u0 + cs / kIconAtlasW, v0, u0, v0 + cs / kIconAtlasH, tint, 2);
}

int gfx::artIndex(const std::string& name) {
    for (int i = 0; i < artN; i++) if (name == kArts[i].name) return i;
    return -1;
}
int gfx::artCount() { return artN; }
std::string gfx::artName(int i) { return i >= 0 && i < artN ? kArts[i].name : ""; }
GLuint gfx::artAtlasTexture() { return artTex; }
void gfx::artAtlasUV(int i, float& u0, float& v0, float& u1, float& v1) {
    u0 = (float)i / artN; u1 = (float)(i + 1) / artN; v0 = 0; v1 = 1;
}
void gfx::art(int i, float x, float y, float w, float h, Col tint) {
    if (i < 0 || i >= artN) return;
    useTex(artTex);
    float u0, v0, u1, v1;
    artAtlasUV(i, u0, v0, u1, v1);
    quad(x, y, w, h, u0, v0, u1, v1, tint, 2);
}
void gfx::logo(float x, float y, float size) { useTex(logoTex); quad(x, y, size, size, 0, 0, 1, 1, Col(), 2); }
void gfx::image(GLuint tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, Col tint) {
    useTex(tex);
    quad(x, y, w, h, u0, v0, u1, v1, tint, 2);
}

void gfx::pushClip(float x, float y, float w, float h) {
    flush();
    Clip c{(int)std::floor(x), (int)std::floor(y), (int)std::ceil(w), (int)std::ceil(h)};
    if (!clips.empty()) {
        const Clip& p = clips.back();
        const int x0 = std::max(c.x, p.x), y0 = std::max(c.y, p.y);
        const int x1 = std::min(c.x + c.w, p.x + p.w), y1 = std::min(c.y + c.h, p.y + p.h);
        c = {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
    }
    clips.push_back(c);
    glEnable(GL_SCISSOR_TEST);
    glScissor((int)std::floor(c.x * uiScale), (int)std::floor(ph - (c.y + c.h) * uiScale), (int)std::ceil(c.w * uiScale), (int)std::ceil(c.h * uiScale));
}

void gfx::popClip() {
    flush();
    if (!clips.empty()) clips.pop_back();
    if (clips.empty()) { glDisable(GL_SCISSOR_TEST); return; }
    const Clip& c = clips.back();
    glScissor((int)std::floor(c.x * uiScale), (int)std::floor(ph - (c.y + c.h) * uiScale), (int)std::ceil(c.w * uiScale), (int)std::ceil(c.h * uiScale));
}
