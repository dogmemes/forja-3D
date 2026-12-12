// Forja 3D — ver world.h
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <vector>
#include "gfx.h"
#include "glapi.h"
#include "model.h"
#include "files.h"
#include "imagedec.h"
#include "plat.h"

V3 Camera::eye() const {
    const float cp = std::cos(pitch);
    return target + V3(std::sin(yaw) * cp, std::sin(pitch), std::cos(yaw) * cp) * dist;
}
M4 Camera::view() const { return lookAt(eye(), target, V3(0, 1, 0)); }
M4 Camera::proj(float aspect) const { return perspective(fov, aspect, 0.1f, 600.f); }

namespace {
const char* VS = R"(#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNor;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aCol;
layout(location=4) in vec4 aJoint;
layout(location=5) in vec4 aWeight;
layout(location=6) in vec4 aTan;
uniform mat4 uVP;
uniform mat4 uModel;
uniform int uSkinned;
uniform sampler2D uBones;
uniform vec4 uTint;
uniform mat4 uLVP;
uniform int uWave;
uniform float uTime;
out vec3 vNor; out vec2 vUV; out vec4 vCol; out vec3 vPos; out vec4 vLPos; out vec4 vTan;
mat4 bone(float i) {
    int r = int(i + 0.5);
    return mat4(texelFetch(uBones, ivec2(0, r), 0), texelFetch(uBones, ivec2(1, r), 0), texelFetch(uBones, ivec2(2, r), 0), texelFetch(uBones, ivec2(3, r), 0));
}
void main() {
    vec4 q = vec4(aPos, 1.0);
    vec3 nn = aNor;
    vec3 tt = aTan.xyz;
    if (uSkinned == 1) {
        // los huesos se calculan acá, en la tarjeta de video
        float ws = aWeight.x + aWeight.y + aWeight.z + aWeight.w;
        mat4 sk = bone(aJoint.x) * aWeight.x + bone(aJoint.y) * aWeight.y + bone(aJoint.z) * aWeight.z + bone(aJoint.w) * aWeight.w;
        if (ws > 0.0001) sk = sk * (1.0 / ws); else sk = bone(0.0);
        q = sk * q; nn = mat3(sk) * nn; tt = mat3(sk) * tt;
    } else { q = uModel * q; nn = mat3(uModel) * nn; tt = mat3(uModel) * tt; }
    vTan = vec4(tt, aTan.w);
    vec3 p = q.xyz;
    if (uWave == 1 && aNor.y > 0.5) p.y += sin(p.x * 1.7 + uTime * 2.0) * 0.04 + cos(p.z * 1.3 + uTime * 1.6) * 0.04;
    gl_Position = uVP * vec4(p, 1.0);
    vNor = nn; vUV = aUV; vCol = aCol * uTint; vPos = p;
    vLPos = uLVP * vec4(p, 1.0);
})";

// uLit: 0 sin luz (líneas, sombritas), 1 con luz y normal (bloques, modelos), 2 con luz sin normal (dibujos parados)
const char* FS = R"(#version 330 core
in vec3 vNor; in vec2 vUV; in vec4 vCol; in vec3 vPos; in vec4 vLPos; in vec4 vTan;
uniform sampler2D uTex;
uniform int uPBR;                       // 1 = modelo con material (brillo, relieve, emisivo)
uniform sampler2D uNormTex; uniform int uHasNorm;
uniform sampler2D uMRTex; uniform int uHasMR;
uniform sampler2D uEmTex; uniform int uHasEm;
uniform float uMetal; uniform float uRough; uniform vec3 uEmis;
uniform sampler2D uShadow;
uniform int uLit;
uniform int uShadowOn;
uniform vec3 uCam; uniform vec3 uFog; uniform float uFogFar;
uniform vec3 uSun; uniform vec3 uSunCol; uniform vec3 uAmb;
uniform int uNL; uniform vec4 uPL[8]; uniform vec3 uPLc[8];
out vec4 oCol;
float shadowAt(vec3 n) {
    if (uShadowOn == 0) return 1.0;
    vec3 p = vLPos.xyz / vLPos.w * 0.5 + 0.5;
    if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0 || p.z > 1.0) return 1.0;
    float bias = 0.0012 + 0.0025 * (1.0 - abs(dot(n, uSun)));
    float s = 0.0;
    vec2 ts = vec2(1.0 / 2048.0);
    for (int x = -1; x <= 1; x++)
        for (int y = -1; y <= 1; y++)
            s += (p.z - bias > texture(uShadow, p.xy + vec2(x, y) * ts).r) ? 0.0 : 1.0;
    return s / 9.0;
}
void main() {
    vec4 t = texture(uTex, vUV) * vCol;
    if (t.a < 0.08) discard;
    if (uLit != 0) {
        vec3 n = normalize(vNor);
        float metal = uMetal, rough = uRough;
        if (uPBR == 1) {
            if (uHasNorm == 1 && dot(vTan.xyz, vTan.xyz) > 1e-6) {
                vec3 T = normalize(vTan.xyz - n * dot(n, vTan.xyz));
                vec3 B = cross(n, T) * vTan.w;
                vec3 m = texture(uNormTex, vUV).xyz * 2.0 - 1.0;
                n = normalize(T * m.x + B * m.y + n * m.z);
            }
            if (uHasMR == 1) { vec4 mr = texture(uMRTex, vUV); rough *= mr.g; metal *= mr.b; }
        }
        float d = uLit == 1 ? max(dot(n, uSun), 0.0) : 0.55;
        float sh = shadowAt(uLit == 1 ? n : uSun);
        vec3 c = uAmb + uSunCol * d * sh;
        vec3 spec = vec3(0.0);
        if (uPBR == 1) {
            // brillo: más fuerte y chico si es liso, suave y grande si es rugoso; el metal brilla con su color
            vec3 V = normalize(uCam - vPos);
            vec3 H = normalize(uSun + V);
            float shin = mix(180.0, 6.0, clamp(rough, 0.0, 1.0));
            float k = mix(0.06, 1.0, metal) * (1.0 - clamp(rough, 0.0, 1.0) * 0.75);
            vec3 tint = mix(vec3(1.0), t.rgb, metal);
            spec = tint * uSunCol * pow(max(dot(n, H), 0.0), shin) * k * sh * 2.5;
            c *= (1.0 - metal * 0.6);
        }
        for (int i = 0; i < 8; i++) {
            if (i >= uNL) break;
            vec3 L = uPL[i].xyz - vPos;
            float k = clamp(1.0 - length(L) / uPL[i].w, 0.0, 1.0);
            float f = uLit == 1 ? max(dot(n, normalize(L)), 0.0) * 0.7 + 0.3 : 1.0;
            c += uPLc[i] * k * k * f;
        }
        t.rgb = t.rgb * c + spec;
        if (uPBR == 1) t.rgb += uEmis * (uHasEm == 1 ? texture(uEmTex, vUV).rgb : vec3(1.0));
        float fo = clamp((length(vPos - uCam) - uFogFar * 0.55) / (uFogFar * 0.45), 0.0, 1.0);
        t.rgb = mix(t.rgb, uFog, fo * 0.85);
    }
    oCol = t;
})";

using V = MVert;

GLuint prog = 0, vao = 0, vbo = 0, whiteTex = 0, blobTex = 0, shadowFbo = 0, shadowTex = 0, boneTex = 0;
GLint uModelL, uSkinnedL, uBonesL, uTintL, uPBRL, uNormTexL, uHasNormL, uMRTexL, uHasMRL, uEmTexL, uHasEmL, uMetalL, uRoughL, uEmisL;
const int MAXBONES = 1024;
GLint uVP, uTex, uLit, uCam, uFog, uFogFar, uLVP, uShadow, uShadowOn, uSun, uSunCol, uAmb, uNL, uPL, uPLc, uWave, uTime;
const int SM = 2048;
// una malla por escena (la del editor y las de las miniaturas): bloques y agua aparte
struct Group { std::string tex; size_t first = 0, count = 0; };   // caras con tu textura
// el mapa va en pedazos de 16x16x16: al pintar solo se rehace el pedazo tocado, y lo que no se ve no se dibuja
struct Chunk { GLuint vao = 0, vbo = 0, wvao = 0, wvbo = 0; size_t count = 0, wcount = 0; std::vector<Group> groups; unsigned long long sig = 0; V3 lo, hi; };
struct Mesh { std::map<long long, Chunk> chunks; size_t blocks = (size_t)-1; bool dirty = true, force = true; };
const int CH = 16;
long long chunkKey(int cx, int cy, int cz) { return ((long long)(cx & 0x1FFFFF) << 42) | ((long long)(cy & 0x1FFFFF) << 21) | (long long)(cz & 0x1FFFFF); }
int chunkOf(int v) { return v >= 0 ? v / CH : -((-v + CH - 1) / CH); }
std::map<std::string, GLuint> tileTex;
std::map<const Scene*, Mesh> meshes;
const std::vector<world::Particle>* particles = nullptr;
bool boxOn = false, boxErase = false;
Cell boxA, boxB;

GLuint sh(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[1024]; glGetShaderInfoLog(s, sizeof log, nullptr, log); std::fprintf(stderr, "shader 3D: %s\n", log); }
    return s;
}

void setupVao(GLuint a, GLuint b) {
    glBindVertexArray(a);
    glBindBuffer(GL_ARRAY_BUFFER, b);
    const GLsizei st = sizeof(V);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (void*)(3 * 4));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, st, (void*)(6 * 4));
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, st, (void*)(8 * 4));
}

void artUV(const std::string& art, float& u0, float& v0, float& u1, float& v1) {
    int i = gfx::artIndex(art);
    if (i < 0) i = 0;
    gfx::artAtlasUV(i, u0, v0, u1, v1);
    const float eps = (u1 - u0) / 160.f;
    u0 += eps; u1 -= eps;
}

// un cubo: 6 caras; `mask` dice qué caras dibujar (bits: +x -x +y -y +z -z)
void cube(std::vector<V>& out, float x, float y, float z, float sx, float sy, float sz, const std::string& art, int mask, float alpha, bool grassTop) {
    float u0, v0, u1, v1;
    artUV(art, u0, v0, u1, v1);
    struct Face { V3 n; V3 c[4]; float shade; };
    const V3 p0(x, y, z), p1(x + sx, y + sy, z + sz);
    const Face faces[6] = {
        {{1, 0, 0}, {{p1.x, p0.y, p1.z}, {p1.x, p0.y, p0.z}, {p1.x, p1.y, p0.z}, {p1.x, p1.y, p1.z}}, 0.86f},
        {{-1, 0, 0}, {{p0.x, p0.y, p0.z}, {p0.x, p0.y, p1.z}, {p0.x, p1.y, p1.z}, {p0.x, p1.y, p0.z}}, 0.86f},
        {{0, 1, 0}, {{p0.x, p1.y, p1.z}, {p1.x, p1.y, p1.z}, {p1.x, p1.y, p0.z}, {p0.x, p1.y, p0.z}}, 1.0f},
        {{0, -1, 0}, {{p0.x, p0.y, p0.z}, {p1.x, p0.y, p0.z}, {p1.x, p0.y, p1.z}, {p0.x, p0.y, p1.z}}, 0.55f},
        {{0, 0, 1}, {{p0.x, p0.y, p1.z}, {p1.x, p0.y, p1.z}, {p1.x, p1.y, p1.z}, {p0.x, p1.y, p1.z}}, 0.93f},
        {{0, 0, -1}, {{p1.x, p0.y, p0.z}, {p0.x, p0.y, p0.z}, {p0.x, p1.y, p0.z}, {p1.x, p1.y, p0.z}}, 0.78f},
    };
    for (int f = 0; f < 6; f++) {
        if (!(mask & (1 << f))) continue;
        const Face& F = faces[f];
        float fu0 = u0, fv0 = v0, fu1 = u1, fv1 = v1;
        if (grassTop && f == 2) { fv0 = v0 + (v1 - v0) * 0.0625f; fv1 = v0 + (v1 - v0) * 0.125f; }   // arriba del pasto: una fila verde
        if (grassTop && f == 3) { artUV("tierra", fu0, fv0, fu1, fv1); }
        const float U[4] = {fu0, fu1, fu1, fu0}, Vv[4] = {fv1, fv1, fv0, fv0};
        const int idx[6] = {0, 1, 2, 0, 2, 3};
        for (int k : idx) out.push_back({F.c[k].x, F.c[k].y, F.c[k].z, F.n.x, F.n.y, F.n.z, U[k], Vv[k], F.shade, F.shade, F.shade, alpha});
    }
}

bool waterTile(const Project& p, const std::string& tile) {
    const Asset* a = p.asset(tile);
    return (a ? a->art : tile) == "agua";
}

void upload(GLuint& va, GLuint& vb, const std::vector<V>& verts) {
    if (!va) { glGenVertexArrays(1, &va); glGenBuffers(1, &vb); setupVao(va, vb); }
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(V)), verts.data(), GL_STATIC_DRAW);
}

GLuint loadTileTex(const std::string& path) {
    auto it = tileTex.find(path);
    if (it != tileTex.end()) return it->second;
    GLuint t = 0;
    std::string bytes;
    Image img;
    if (files::read(path, bytes) && decodeImage(bytes, img)) {
        glGenTextures(1, &t);
        glBindTexture(GL_TEXTURE_2D, t);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        const bool pixel = img.w <= 64 && img.h <= 64;   // pixel art: nítido
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, pixel ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, pixel ? GL_NEAREST : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    tileTex[path] = t;
    return t;
}

void buildChunk(const Project& p, const Scene& s, const std::vector<std::pair<Cell, std::string>>& cells, Chunk& ch, std::map<std::string, bool>& isWater) {
    std::vector<V> verts, water;
    std::map<std::string, std::vector<V>> custom;   // por textura
    verts.reserve(cells.size() * 12);
    auto wat = [&](const std::string& t) { auto it = isWater.find(t); if (it != isWater.end()) return it->second; return isWater[t] = waterTile(p, t); };
    for (const auto& [c, tile] : cells) {
        const Asset* a = p.asset(tile);
        const std::string art = a ? a->art : tile;
        const bool w = wat(tile);
        int mask = 0;
        const Cell nb[6] = {{c.x + 1, c.y, c.z}, {c.x - 1, c.y, c.z}, {c.x, c.y + 1, c.z}, {c.x, c.y - 1, c.z}, {c.x, c.y, c.z + 1}, {c.x, c.y, c.z - 1}};
        for (int f = 0; f < 6; f++) {
            auto it = s.blocks.find(nb[f]);
            // el agua deja ver lo de atrás; entre agua y agua no hay cara
            if (it == s.blocks.end() || (!w && wat(it->second))) mask |= 1 << f;
        }
        if (!mask) continue;
        if (a && a->customTile()) {
            // tu textura: arriba, lados y abajo
            std::vector<V> tmp;
            cube(tmp, (float)c.x, (float)c.y, (float)c.z, 1, 1, 1, "", mask, 1.f, false);
            int fi = 0;
            for (int f = 0; f < 6; f++) {
                if (!(mask & (1 << f))) continue;
                const std::string& rel = f == 2 && !a->textureTop.empty() ? a->textureTop : (f == 3 && !a->textureBottom.empty() ? a->textureBottom : a->texture);
                auto& dst = custom[p.filePath(rel)];
                const float U[6] = {0, 1, 1, 0, 1, 0}, Vv[6] = {1, 1, 0, 1, 0, 0};
                for (int k = 0; k < 6; k++) { V v = tmp[fi * 6 + k]; v.u = U[k]; v.v = Vv[k]; dst.push_back(v); }
                fi++;
            }
            continue;
        }
        if (w) {
            const bool top = !s.blocks.count(nb[2]);
            cube(water, (float)c.x, (float)c.y, (float)c.z, 1, top ? 0.86f : 1.f, 1, art, mask, 0.72f, false);
        } else cube(verts, (float)c.x, (float)c.y, (float)c.z, 1, 1, 1, art, mask, 1.f, art == "pasto");
    }
    ch.groups.clear();
    const size_t atlasCount = verts.size();
    for (auto& [tex, vs] : custom) {
        Group g; g.tex = tex; g.first = verts.size(); g.count = vs.size();
        verts.insert(verts.end(), vs.begin(), vs.end());
        ch.groups.push_back(g);
    }
    upload(ch.vao, ch.vbo, verts);
    upload(ch.wvao, ch.wvbo, water);
    ch.count = atlasCount; ch.wcount = water.size();
}

void freeChunk(Chunk& c) {
    if (c.vao) { glDeleteVertexArrays(1, &c.vao); glDeleteBuffers(1, &c.vbo); }
    if (c.wvao) { glDeleteVertexArrays(1, &c.wvao); glDeleteBuffers(1, &c.wvbo); }
}

void buildMesh(const Project& p, const Scene& s, Mesh& m) {
    // agrupar los bloques por pedazo y sacar una "firma" de cada uno
    std::map<long long, std::vector<std::pair<Cell, std::string>>> byChunk;
    std::map<long long, unsigned long long> sig;
    std::map<long long, Cell> coord;
    std::hash<std::string> hs;
    for (const auto& [c, tile] : s.blocks) {
        const int cx = chunkOf(c.x), cy = chunkOf(c.y), cz = chunkOf(c.z);
        const long long k = chunkKey(cx, cy, cz);
        byChunk[k].push_back({c, tile});
        coord[k] = {cx, cy, cz};
        unsigned long long& h = sig[k];
        h = h * 1099511628211ull ^ ((unsigned long long)(c.x * 73856093) ^ (unsigned long long)(c.y * 19349663) ^ (unsigned long long)(c.z * 83492791) ^ hs(tile));
        h += 0x9E3779B97F4A7C15ull;
    }
    // pedazos que ya no tienen bloques
    for (auto it = m.chunks.begin(); it != m.chunks.end();) {
        if (!byChunk.count(it->first)) { freeChunk(it->second); it = m.chunks.erase(it); }
        else ++it;
    }
    // cuáles cambiaron (y sus vecinos, por las caras del borde)
    std::vector<long long> todo;
    std::map<long long, bool> mark;
    for (auto& [k, cells] : byChunk) {
        auto it = m.chunks.find(k);
        if (m.force || it == m.chunks.end() || it->second.sig != sig[k]) {
            const Cell c = coord[k];
            for (int d = 0; d < 7; d++) {
                const int dx = d == 1 ? 1 : d == 2 ? -1 : 0, dy = d == 3 ? 1 : d == 4 ? -1 : 0, dz = d == 5 ? 1 : d == 6 ? -1 : 0;
                const long long nk = chunkKey(c.x + dx, c.y + dy, c.z + dz);
                if (byChunk.count(nk) && !mark[nk]) { mark[nk] = true; todo.push_back(nk); }
            }
        }
    }
    std::map<std::string, bool> isWater;
    for (long long k : todo) {
        Chunk& ch = m.chunks[k];
        buildChunk(p, s, byChunk[k], ch, isWater);
        ch.sig = sig[k];
        const Cell c = coord[k];
        ch.lo = V3((float)c.x * CH, (float)c.y * CH, (float)c.z * CH);
        ch.hi = ch.lo + V3((float)CH, (float)CH, (float)CH);
    }
    m.blocks = s.blocks.size(); m.dirty = false; m.force = false;
}

// los 6 planos de lo que ve la cámara (para no dibujar pedazos fuera de pantalla)
struct Frustum { float pl[6][4]; };
Frustum frustumOf(const M4& vp) {
    Frustum f;
    auto row = [&](int r, int c) { return vp.at(r, c); };
    for (int i = 0; i < 3; i++)
        for (int sgn = -1; sgn <= 1; sgn += 2) {
            float* q = f.pl[i * 2 + (sgn > 0)];
            for (int c = 0; c < 4; c++) q[c] = row(3, c) + sgn * row(i, c);
        }
    return f;
}
bool boxVisible(const Frustum& f, V3 lo, V3 hi) {
    for (const auto& q : f.pl) {
        const V3 pv(q[0] >= 0 ? hi.x : lo.x, q[1] >= 0 ? hi.y : lo.y, q[2] >= 0 ? hi.z : lo.z);
        if (q[0] * pv.x + q[1] * pv.y + q[2] * pv.z + q[3] < 0) return false;
    }
    return true;
}

void drawStream(const std::vector<V>& verts, GLenum mode) {
    if (verts.empty()) return;
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(V)), verts.data(), GL_STREAM_DRAW);
    glDrawArrays(mode, 0, (GLsizei)verts.size());
}

float groundUnder(const Scene& s, float x, float y, float z) {
    const int cx = (int)std::floor(x), cz = (int)std::floor(z);
    for (int cy = (int)std::floor(y + 0.01f) - 1; cy > -40; cy--)
        if (s.blocks.count({cx, cy, cz})) return (float)cy + 1;
    return -1000;
}

GLuint texForModel(const model::Model* m, int tex) {
    if (!m || tex < 0 || (size_t)tex >= m->texs.size()) return whiteTex;
    model::Tex& t = const_cast<model::Tex&>(m->texs[tex]);
    if (!t.gl && t.img.w > 0) {
        glGenTextures(1, &t.gl);
        glBindTexture(GL_TEXTURE_2D, t.gl);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.img.w, t.img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.img.rgba.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        // texturas chicas (pixel art) se ven nítidas
        const bool pixel = t.img.w <= 64 && t.img.h <= 64;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, pixel ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, pixel ? GL_NEAREST : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    return t.gl ? t.gl : whiteTex;
}

// dibuja los pedazos del mapa que se ven (water: el agua aparte)
void drawChunks(const Mesh& mesh, const Frustum* fr, bool water) {
    for (const auto& [k, ch] : mesh.chunks) {
        if (fr && !boxVisible(*fr, ch.lo - V3(1, 1, 1), ch.hi + V3(1, 1, 1))) continue;
        if (water) {
            if (!ch.wcount) continue;
            glBindVertexArray(ch.wvao);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)ch.wcount);
            continue;
        }
        glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
        glBindVertexArray(ch.vao);
        if (ch.count) glDrawArrays(GL_TRIANGLES, 0, (GLsizei)ch.count);
        for (const Group& g : ch.groups) {
            const GLuint t = loadTileTex(g.tex);
            glBindTexture(GL_TEXTURE_2D, t ? t : whiteTex);
            glDrawArrays(GL_TRIANGLES, (GLint)g.first, (GLsizei)g.count);
        }
    }
    glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
}

// ---------- modelos en la tarjeta de video: se suben una vez, los huesos se mueven en el shader ----------
struct GVert { MVert v; float j[4], w[4], t[4]; };
struct GPrim { GLuint vao = 0, vbo = 0; GLsizei count = 0; bool skinned = false; };
std::map<const model::Prim*, GPrim> gprims;

GPrim& gpuPrim(const model::Prim& p) {
    GPrim& g = gprims[&p];
    if (g.vao) return g;
    std::vector<GVert> vs(p.verts.size());
    g.skinned = p.joints.size() == p.verts.size() * 4 && !p.verts.empty();
    for (size_t i = 0; i < p.verts.size(); i++) {
        vs[i].v = p.verts[i];
        for (int k = 0; k < 4; k++) {
            vs[i].j[k] = g.skinned ? (float)p.joints[i * 4 + k] : 0.f;
            vs[i].w[k] = g.skinned ? p.weights[i * 4 + k] : (k == 0 ? 1.f : 0.f);
            vs[i].t[k] = p.tangents.size() == p.verts.size() * 4 ? p.tangents[i * 4 + k] : (k == 0 || k == 3 ? 1.f : 0.f);
        }
    }
    glGenVertexArrays(1, &g.vao);
    glGenBuffers(1, &g.vbo);
    glBindVertexArray(g.vao);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vs.size() * sizeof(GVert)), vs.data(), GL_STATIC_DRAW);
    const GLsizei st = sizeof(GVert);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, st, (void*)(3 * 4));
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, st, (void*)(6 * 4));
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, st, (void*)(8 * 4));
    glEnableVertexAttribArray(4); glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, st, (void*)(12 * 4));
    glEnableVertexAttribArray(5); glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, st, (void*)(16 * 4));
    glEnableVertexAttribArray(6); glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, st, (void*)(20 * 4));
    g.count = (GLsizei)vs.size();
    return g;
}

// un modelo listo para dibujar en este cuadro
struct ModelDraw {
    const model::Model* m = nullptr;
    M4 inst;                          // del modelo al mundo
    std::vector<M4> nodes;            // pose de cada nodo (espacio del modelo)
    std::vector<M4> rest;             // pose en reposo (para ragdoll)
    const std::vector<M4>* skin = nullptr;
    float tint = 1;
};

void drawModels(const std::vector<ModelDraw>& list) {
    M4 id;
    std::vector<float> bones;
    for (const ModelDraw& d : list) {
        const model::Model& m = *d.m;
        for (size_t ni = 0; ni < m.nodes.size(); ni++) {
            const model::Node& nd = m.nodes[ni];
            if (nd.mesh < 0 || (size_t)nd.mesh >= m.meshes.size()) continue;
            const model::Skin* sk = nd.skin >= 0 && (size_t)nd.skin < m.skins.size() ? &m.skins[nd.skin] : nullptr;
            bool bonesReady = false;
            for (const model::Prim& p : m.meshes[nd.mesh]) {
                GPrim& g = gpuPrim(p);
                if (!g.count) continue;
                if (sk && g.skinned) {
                    if (!bonesReady) {
                        const size_t nb = std::min(sk->joints.size(), (size_t)MAXBONES);
                        bones.assign(nb * 16, 0.f);
                        for (size_t k = 0; k < nb; k++) {
                            const int j = sk->joints[k];
                            const bool okj = j >= 0 && (size_t)j < m.nodes.size();
                            const M4 b = okj ? (d.skin ? (*d.skin)[j] * d.rest[j] : d.inst * d.nodes[j]) * sk->inv[k] : d.inst;
                            std::memcpy(&bones[k * 16], b.m, 64);
                        }
                        glActiveTexture(GL_TEXTURE2);
                        glBindTexture(GL_TEXTURE_2D, boneTex);
                        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
                        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, (GLsizei)nb, GL_RGBA, GL_FLOAT, bones.data());
                        glActiveTexture(GL_TEXTURE0);
                        bonesReady = true;
                    }
                    glUniform1i(uSkinnedL, 1);
                } else {
                    const M4 mm = d.skin ? (*d.skin)[ni] * d.rest[ni] : d.inst * d.nodes[ni];
                    glUniformMatrix4fv(uModelL, 1, GL_FALSE, mm.m);
                    glUniform1i(uSkinnedL, 0);
                }
                const model::Mat* mt = p.mat >= 0 && (size_t)p.mat < m.mats.size() ? &m.mats[p.mat] : nullptr;
                const float c[4] = {mt ? mt->col[0] * d.tint : d.tint, mt ? mt->col[1] * d.tint : d.tint, mt ? mt->col[2] * d.tint : d.tint, mt ? mt->col[3] : 1.f};
                glUniform4f(uTintL, c[0], c[1], c[2], c[3]);
                // material: relieve, metal/rugosidad, emisivo
                glUniform1i(uPBRL, 1);
                glUniform1f(uMetalL, mt ? mt->metal : 0.f);
                glUniform1f(uRoughL, mt ? mt->rough : 1.f);
                glUniform3f(uEmisL, mt ? mt->emissive[0] : 0.f, mt ? mt->emissive[1] : 0.f, mt ? mt->emissive[2] : 0.f);
                const int nt = mt ? mt->normalTex : -1, mrt = mt ? mt->mrTex : -1, et = mt ? mt->emTex : -1;
                glUniform1i(uHasNormL, nt >= 0); glUniform1i(uHasMRL, mrt >= 0); glUniform1i(uHasEmL, et >= 0);
                glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, nt >= 0 ? texForModel(&m, nt) : whiteTex);
                glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, mrt >= 0 ? texForModel(&m, mrt) : whiteTex);
                glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, et >= 0 ? texForModel(&m, et) : whiteTex);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, texForModel(&m, mt ? mt->tex : -1));
                glBindVertexArray(g.vao);
                glDrawArrays(GL_TRIANGLES, 0, g.count);
            }
        }
    }
    glUniform1i(uSkinnedL, 0);
    glUniform1i(uPBRL, 0);
    glUniformMatrix4fv(uModelL, 1, GL_FALSE, id.m);
    glUniform4f(uTintL, 1, 1, 1, 1);
}

M4 ortho(float l, float r, float b, float t, float n, float f) {
    M4 m;
    m.at(0, 0) = 2 / (r - l); m.at(1, 1) = 2 / (t - b); m.at(2, 2) = -2 / (f - n);
    m.at(0, 3) = -(r + l) / (r - l); m.at(1, 3) = -(t + b) / (t - b); m.at(2, 3) = -(f + n) / (f - n);
    return m;
}

// la hora del día: de dónde viene el sol, de qué color, y la luz de ambiente
struct Light { V3 sun; Col sunCol, amb; float skyK; Col skyTint; };
Light lightFor(const Scene& s) {
    if (s.light == "noche") return {norm(V3(-0.35f, 0.8f, 0.45f)), Col(0.30f, 0.36f, 0.58f), Col(0.20f, 0.23f, 0.36f), 0.30f, Col(0.05f, 0.07f, 0.2f)};
    if (s.light == "tarde") return {norm(V3(0.85f, 0.42f, 0.3f)), Col(0.95f, 0.62f, 0.38f), Col(0.48f, 0.40f, 0.42f), 0.75f, Col(1.f, 0.55f, 0.3f)};
    return {norm(V3(0.45f, 0.85f, 0.35f)), Col(0.48f, 0.46f, 0.42f), Col(0.60f, 0.61f, 0.64f), 1.f, Col(1, 1, 1)};
}

}  // namespace

void world::setBoxPreview(bool on, Cell a, Cell b, bool erase) { boxOn = on; boxA = a; boxB = b; boxErase = erase; }

void world::setParticles(const std::vector<Particle>* list) { particles = list; }

bool world::init() {
    prog = glCreateProgram();
    glAttachShader(prog, sh(GL_VERTEX_SHADER, VS));
    glAttachShader(prog, sh(GL_FRAGMENT_SHADER, FS));
    glLinkProgram(prog);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) { char log[1024]; glGetProgramInfoLog(prog, sizeof log, nullptr, log); std::fprintf(stderr, "programa 3D: %s\n", log); }
    auto U = [](const char* n) { return glGetUniformLocation(prog, n); };
    uVP = U("uVP"); uTex = U("uTex"); uLit = U("uLit"); uCam = U("uCam"); uFog = U("uFog"); uFogFar = U("uFogFar");
    uLVP = U("uLVP"); uShadow = U("uShadow"); uShadowOn = U("uShadowOn"); uSun = U("uSun"); uSunCol = U("uSunCol"); uAmb = U("uAmb");
    uNL = U("uNL"); uPL = U("uPL"); uPLc = U("uPLc"); uWave = U("uWave"); uTime = U("uTime");
    uModelL = U("uModel"); uSkinnedL = U("uSkinned"); uBonesL = U("uBones"); uTintL = U("uTint");
    uPBRL = U("uPBR"); uNormTexL = U("uNormTex"); uHasNormL = U("uHasNorm"); uMRTexL = U("uMRTex"); uHasMRL = U("uHasMR");
    uEmTexL = U("uEmTex"); uHasEmL = U("uHasEm"); uMetalL = U("uMetal"); uRoughL = U("uRough"); uEmisL = U("uEmis");
    // la textura con las matrices de los huesos (4 pixeles por hueso)
    glGenTextures(1, &boneTex);
    glBindTexture(GL_TEXTURE_2D, boneTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, MAXBONES, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); setupVao(vao, vbo);
    const unsigned char white[4] = {255, 255, 255, 255};
    glGenTextures(1, &whiteTex);
    glBindTexture(GL_TEXTURE_2D, whiteTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    // la sombrita redonda bajo los objetos
    std::vector<unsigned char> blob(32 * 32 * 4);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            const float dx = (x + 0.5f) / 16.f - 1, dy = (y + 0.5f) / 16.f - 1;
            const float d = std::sqrt(dx * dx + dy * dy);
            unsigned char* q = &blob[(y * 32 + x) * 4];
            q[0] = q[1] = q[2] = 0;
            q[3] = (unsigned char)(std::max(0.f, 1.f - d) * std::min(1.f, (1.f - d) * 3.f) * 150);
        }
    glGenTextures(1, &blobTex);
    glBindTexture(GL_TEXTURE_2D, blobTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, blob.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // el mapa de sombras del sol
    glGenTextures(1, &shadowTex);
    glBindTexture(GL_TEXTURE_2D, shadowTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SM, SM, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &shadowFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void world::markDirty(const Scene* s) {
    if (!s) { for (auto& [k, m] : meshes) { m.dirty = true; m.force = true; } return; }
    meshes[s].dirty = true;
}

void world::draw(const Project& p, const Scene& s, const Camera& cam, int x, int y, int w, int h, int winH,
                 const RayHit* hover, const std::string& placingAsset, bool showGrid, int selectedObject) {
    if (w <= 0 || h <= 0) return;
    gfx::flush();
    {   // de la interfaz (con su escala) a pixeles de verdad
        const float k = gfx::scale();
        const int x1 = (int)std::lround((x + w) * k), y1 = (int)std::lround((y + h) * k);
        x = (int)std::lround(x * k); y = (int)std::lround(y * k); w = x1 - x; h = y1 - y;
        winH = gfx::pixelH();
        if (w <= 0 || h <= 0) return;
    }
    Mesh& mesh = meshes[&s];
    if (mesh.dirty || mesh.blocks != s.blocks.size()) buildMesh(p, s, mesh);
    const Light L = lightFor(s);
    const float now = (float)plat::now();

    // los modelos 3D de este cuadro (con su animación)
    std::vector<ModelDraw> models;
    std::vector<bool> isModel(s.objects.size(), false);
    for (size_t i = 0; i < s.objects.size(); i++) {
        const Object& o = s.objects[i];
        const Asset* a = p.asset(o.asset);
        if (!a || a->model.empty()) continue;
        const model::Model& m = model::get(p.modelPath(*a));
        if (!m.ok) continue;
        isModel[i] = true;
        model::Pose ps;
        ps.anim = o.anim; ps.time = o.animTime; ps.anim2 = o.anim2; ps.time2 = o.animTime2; ps.blend = o.blend;
        if (ps.anim == -2) {
            ps.anim = model::findAnim(m, "quieto");
            if (ps.anim < 0) ps.anim = model::findAnim(m, "idle");
            ps.time = now; ps.blend = 0;
        }
        ModelDraw d;
        d.m = &m;
        const M4 fit = model::fit(m, (o.size > 0 ? o.size : a->size) * o.scale);
        d.inst = o.hasXform ? o.xform * fit : translate(o.pos) * rotY(o.rotY) * fit;
        d.tint = ((int)i == selectedObject ? 1.25f : 1.f) * o.bright;
        if (o.nodeSkin) {
            d.skin = o.nodeSkin;
            model::pose(m, model::Pose(), d.rest);
        } else model::pose(m, ps, d.nodes);
        models.push_back(std::move(d));
    }

    // luces de las antorchas
    float pl[32] = {}, plc[24] = {};
    int nl = 0;
    for (const Object& o : s.objects) {
        const Asset* a = p.asset(o.asset);
        if (!a || a->light <= 0 || nl >= 8) continue;
        const float flick = 1.f + 0.08f * std::sin(now * 9.f + nl * 2.3f);
        pl[nl * 4] = o.pos.x; pl[nl * 4 + 1] = o.pos.y + (o.size > 0 ? o.size : a->size) * 0.8f; pl[nl * 4 + 2] = o.pos.z; pl[nl * 4 + 3] = a->light * flick;
        plc[nl * 3] = 1.0f; plc[nl * 3 + 1] = 0.62f; plc[nl * 3 + 2] = 0.28f;
        nl++;
    }

    glUseProgram(prog);
    glUniform1i(uTex, 0);
    glUniform1i(uShadow, 1);
    glUniform1i(uBonesL, 2);
    glUniform1i(uNormTexL, 3); glUniform1i(uMRTexL, 4); glUniform1i(uEmTexL, 5);
    glUniform1i(uPBRL, 0);
    {
        M4 id;
        glUniformMatrix4fv(uModelL, 1, GL_FALSE, id.m);
        glUniform1i(uSkinnedL, 0);
        glUniform4f(uTintL, 1, 1, 1, 1);
    }
    glUniform1i(uWave, 0);
    glUniform1f(uTime, now);
    glUniform3f(uSun, L.sun.x, L.sun.y, L.sun.z);
    glUniform3f(uSunCol, L.sunCol.r, L.sunCol.g, L.sunCol.b);
    glUniform3f(uAmb, L.amb.r, L.amb.g, L.amb.b);
    glUniform1i(uNL, nl);
    glUniform4fv(uPL, 8, pl);
    glUniform3fv(uPLc, 8, plc);

    // ----- sombras del sol (solo en vistas grandes: las miniaturas no las necesitan) -----
    const bool shadows = s.shadows && (long)w * h > 250000;
    M4 lvp;
    if (shadows) {
        const float R = std::clamp(cam.dist * 1.5f, 22.f, 70.f);
        const V3 c = cam.target;
        const V3 up = std::fabs(L.sun.y) > 0.98f ? V3(0, 0, 1) : V3(0, 1, 0);
        lvp = ortho(-R, R, -R, R, 1.f, 260.f) * lookAt(c + L.sun * 120.f, c, up);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
        glViewport(0, 0, SM, SM);
        glDisable(GL_SCISSOR_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glUniformMatrix4fv(uVP, 1, GL_FALSE, lvp.m);
        glUniform1i(uLit, 0);
        glUniform1i(uShadowOn, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        glActiveTexture(GL_TEXTURE0);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.5f, 2.f);
        glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
        drawChunks(mesh, nullptr, false);
        drawModels(models);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    glUniformMatrix4fv(uLVP, 1, GL_FALSE, lvp.m);
    glUniform1i(uShadowOn, shadows ? 1 : 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadows ? shadowTex : whiteTex);
    glActiveTexture(GL_TEXTURE0);

    glViewport(x, winH - y - h, w, h);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, winH - y - h, w, h);
    const Col base = hex(s.sky);
    const Col sky = Col(base.r * L.skyK, base.g * L.skyK, base.b * L.skyK).mix(L.skyTint, s.light == "dia" ? 0.f : 0.25f);
    glClearColor(sky.r, sky.g, sky.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const V3 eye = cam.eye();
    glUniform3f(uCam, eye.x, eye.y, eye.z);
    const Col fog = sky.mix(Col(1, 1, 1), s.light == "noche" ? 0.08f : 0.3f);
    glUniform3f(uFog, fog.r, fog.g, fog.b);
    glUniform1f(uFogFar, 140.f);

    // cielo: degradado de arriba (más fuerte) a abajo (más claro); de noche, estrellas
    {
        M4 id;
        glUniformMatrix4fv(uVP, 1, GL_FALSE, id.m);
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        const Col top = sky.mix(Col(0.15f, 0.35f, 0.75f).mix(L.skyTint, 0.3f), 0.35f), bot = fog;
        std::vector<V> q = {
            {-1, -1, 0, 0, 0, 1, 0, 0, bot.r, bot.g, bot.b, 1}, {1, -1, 0, 0, 0, 1, 0, 0, bot.r, bot.g, bot.b, 1}, {1, 1, 0, 0, 0, 1, 0, 0, top.r, top.g, top.b, 1},
            {-1, -1, 0, 0, 0, 1, 0, 0, bot.r, bot.g, bot.b, 1}, {1, 1, 0, 0, 0, 1, 0, 0, top.r, top.g, top.b, 1}, {-1, 1, 0, 0, 0, 1, 0, 0, top.r, top.g, top.b, 1}};
        if (s.light == "noche") {
            unsigned r = 12345;
            for (int i = 0; i < 120; i++) {
                r = r * 1103515245u + 12345u; const float sx = ((r >> 8) % 2000) / 1000.f - 1;
                r = r * 1103515245u + 12345u; const float sy = ((r >> 8) % 1000) / 1000.f;
                const float sz = 2.5f / w, szy = 2.5f / h, a = 0.5f + 0.5f * std::sin(now * 1.5f + i);
                const V st[6] = {{sx, sy, 0, 0, 0, 1, 0, 0, 1, 1, 1, a}, {sx + sz, sy, 0, 0, 0, 1, 0, 0, 1, 1, 1, a}, {sx + sz, sy + szy, 0, 0, 0, 1, 0, 0, 1, 1, 1, a},
                                 {sx, sy, 0, 0, 0, 1, 0, 0, 1, 1, 1, a}, {sx + sz, sy + szy, 0, 0, 0, 1, 0, 0, 1, 1, 1, a}, {sx, sy + szy, 0, 0, 0, 1, 0, 0, 1, 1, 1, a}};
                q.insert(q.end(), st, st + 6);
            }
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        drawStream(q, GL_TRIANGLES);
    }

    const M4 vp = cam.proj((float)w / (float)h) * cam.view();
    glUniformMatrix4fv(uVP, 1, GL_FALSE, vp.m);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // bloques
    glUniform1i(uLit, 1);
    glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    const Frustum fr = frustumOf(vp);
    drawChunks(mesh, &fr, false);
    glDisable(GL_CULL_FACE);

    // tus modelos
    drawModels(models);

    // grilla en el suelo (y = 0) alrededor del centro de la cámara
    if (showGrid) {
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        std::vector<V> lines;
        const int cx = (int)std::floor(cam.target.x), cz = (int)std::floor(cam.target.z), R = 40;
        for (int i = -R; i <= R; i++) {
            const float a = (i % 5 == 0) ? 0.30f : 0.14f;
            lines.push_back({(float)(cx - R), 0.003f, (float)(cz + i), 0, 1, 0, 0, 0, 1, 1, 1, a});
            lines.push_back({(float)(cx + R), 0.003f, (float)(cz + i), 0, 1, 0, 0, 0, 1, 1, 1, a});
            lines.push_back({(float)(cx + i), 0.003f, (float)(cz - R), 0, 1, 0, 0, 0, 1, 1, 1, a});
            lines.push_back({(float)(cx + i), 0.003f, (float)(cz + R), 0, 1, 0, 0, 0, 1, 1, 1, a});
        }
        glDepthMask(GL_FALSE);
        drawStream(lines, GL_LINES);
        glDepthMask(GL_TRUE);
    }

    // sombritas bajo los dibujos (los modelos ya tienen sombra de verdad)
    {
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, blobTex);
        std::vector<V> q;
        for (size_t i = 0; i < s.objects.size(); i++) {
            const Object& o = s.objects[i];
            const Asset* a = p.asset(o.asset);
            if (!a || a->kind == Kind::Deco || (isModel[i] && shadows) || o.nodeSkin) continue;
            const float gy = groundUnder(s, o.pos.x, o.pos.y + 0.5f, o.pos.z) + 0.01f;
            if (gy < -999) continue;
            const float r = 0.42f * (o.size > 0 ? o.size : a->size) * o.scale * std::max(0.35f, 1.f - (o.pos.y - gy) * 0.12f);
            const Col c = (int)i == selectedObject ? Col(0.1f, 0.65f, 1.f, 1) : Col(1, 1, 1, 1);
            const V3 c0(o.pos.x - r, gy, o.pos.z - r), c1(o.pos.x + r, gy, o.pos.z + r);
            q.push_back({c0.x, gy, c0.z, 0, 1, 0, 0, 0, c.r, c.g, c.b, 1}); q.push_back({c1.x, gy, c0.z, 0, 1, 0, 1, 0, c.r, c.g, c.b, 1});
            q.push_back({c1.x, gy, c1.z, 0, 1, 0, 1, 1, c.r, c.g, c.b, 1});
            q.push_back({c0.x, gy, c0.z, 0, 1, 0, 0, 0, c.r, c.g, c.b, 1}); q.push_back({c1.x, gy, c1.z, 0, 1, 0, 1, 1, c.r, c.g, c.b, 1});
            q.push_back({c0.x, gy, c1.z, 0, 1, 0, 0, 1, c.r, c.g, c.b, 1});
        }
        glDepthMask(GL_FALSE);
        drawStream(q, GL_TRIANGLES);
        glDepthMask(GL_TRUE);
    }

    // objetos: sus dibujos parados en el mundo, mirando siempre a la cámara (como en Forja 2D)
    {
        glUniform1i(uLit, 2);
        glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
        // mirando a la cámara de frente (también desde arriba), con los pies en su lugar
        const V3 look = norm(cam.target - eye);
        const V3 right = norm(cross(look, V3(0, 1, 0)));
        const V3 up = norm(cross(right, look));
        std::vector<V> q, boxes;
        for (size_t i = 0; i < s.objects.size(); i++) {
            const Object& o = s.objects[i];
            const Asset* a = p.asset(o.asset);
            if (!a || isModel[i]) continue;
            float u0, v0, u1, v1;
            artUV(o.art.empty() ? a->art : o.art, u0, v0, u1, v1);
            const float sz = (o.size > 0 ? o.size : a->size) * o.scale;
            if (o.hasXform || a->physics == "caja") {
                // una caja de verdad, con el dibujo en sus 6 caras (y gira con la física)
                const M4 M = o.hasXform ? o.xform : translate(o.pos) * rotY(o.rotY);
                std::vector<V> c;
                cube(c, -sz * 0.5f, 0, -sz * 0.5f, sz, sz, sz, o.art.empty() ? a->art : o.art, 63, 1.f, false);
                const float k = ((int)i == selectedObject ? 1.15f : 1.f) * o.bright;
                for (V& v : c) {
                    const V3 pp(M.at(0, 0) * v.x + M.at(0, 1) * v.y + M.at(0, 2) * v.z + M.at(0, 3), M.at(1, 0) * v.x + M.at(1, 1) * v.y + M.at(1, 2) * v.z + M.at(1, 3),
                                M.at(2, 0) * v.x + M.at(2, 1) * v.y + M.at(2, 2) * v.z + M.at(2, 3));
                    const V3 nn(M.at(0, 0) * v.nx + M.at(0, 1) * v.ny + M.at(0, 2) * v.nz, M.at(1, 0) * v.nx + M.at(1, 1) * v.ny + M.at(1, 2) * v.nz,
                                M.at(2, 0) * v.nx + M.at(2, 1) * v.ny + M.at(2, 2) * v.nz);
                    v.x = pp.x; v.y = pp.y; v.z = pp.z; v.nx = nn.x; v.ny = nn.y; v.nz = nn.z;
                    v.r = v.g = v.b = k;
                }
                boxes.insert(boxes.end(), c.begin(), c.end());
                continue;
            }
            const float hw = sz * 0.5f, hh = sz;
            const V3 b = o.pos;
            const V3 A = b - right * hw, B = b + right * hw, C = B + up * hh, D = A + up * hh;
            const float k = ((int)i == selectedObject ? 1.15f : 1.f) * o.bright;
            const V vs[6] = {{A.x, A.y, A.z, 0, 0, 1, u0, v1, k, k, k, 1}, {B.x, B.y, B.z, 0, 0, 1, u1, v1, k, k, k, 1}, {C.x, C.y, C.z, 0, 0, 1, u1, v0, k, k, k, 1},
                             {A.x, A.y, A.z, 0, 0, 1, u0, v1, k, k, k, 1}, {C.x, C.y, C.z, 0, 0, 1, u1, v0, k, k, k, 1}, {D.x, D.y, D.z, 0, 0, 1, u0, v0, k, k, k, 1}};
            q.insert(q.end(), vs, vs + 6);
        }
        drawStream(q, GL_TRIANGLES);
        if (!boxes.empty()) { glUniform1i(uLit, 1); drawStream(boxes, GL_TRIANGLES); }
    }

    // lo que se va a poner (o borrar) bajo el mouse
    if (hover && hover->hit) {
        std::vector<V> q;
        const Asset* a = p.asset(placingAsset);
        if (a && a->kind == Kind::Tile) {
            glUniform1i(uLit, 1);
            glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
            cube(q, hover->place.x + 0.0f, (float)hover->place.y, (float)hover->place.z, 1, 1, 1, a->art, 63, 0.55f, a->art == "pasto");
            glDepthMask(GL_FALSE);
            drawStream(q, GL_TRIANGLES);
            glDepthMask(GL_TRUE);
        } else if (placingAsset == "#borrar" && !hover->ground && hover->objectIndex < 0) {
            glUniform1i(uLit, 0);
            glBindTexture(GL_TEXTURE_2D, whiteTex);
            std::vector<V> l;
            const float x0 = hover->cell.x - 0.01f, y0 = hover->cell.y - 0.01f, z0 = hover->cell.z - 0.01f, s1 = 1.02f;
            const V3 c[8] = {{x0, y0, z0}, {x0 + s1, y0, z0}, {x0 + s1, y0, z0 + s1}, {x0, y0, z0 + s1}, {x0, y0 + s1, z0}, {x0 + s1, y0 + s1, z0}, {x0 + s1, y0 + s1, z0 + s1}, {x0, y0 + s1, z0 + s1}};
            const int e[24] = {0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7};
            for (int k : e) l.push_back({c[k].x, c[k].y, c[k].z, 0, 1, 0, 0, 0, 1, 0.35f, 0.4f, 1});
            glDisable(GL_DEPTH_TEST);
            drawStream(l, GL_LINES);
            glEnable(GL_DEPTH_TEST);
        }
    }

    // la caja de "Rellenar" mientras se arrastra
    if (boxOn) {
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        const float x0 = (float)std::min(boxA.x, boxB.x) - 0.01f, x1 = (float)std::max(boxA.x, boxB.x) + 1.01f;
        const float y0 = (float)std::min(boxA.y, boxB.y) - 0.01f, y1 = (float)std::max(boxA.y, boxB.y) + 1.01f;
        const float z0 = (float)std::min(boxA.z, boxB.z) - 0.01f, z1 = (float)std::max(boxA.z, boxB.z) + 1.01f;
        std::vector<V> q;
        cube(q, x0, y0, z0, x1 - x0, y1 - y0, z1 - z0, "", 63, 0.28f, false);
        for (V& v : q) { v.u = v.v = 0.5f; if (boxErase) { v.r = 1; v.g = 0.3f; v.b = 0.35f; } else { v.r = 0.25f; v.g = 0.7f; v.b = 1; } }
        glDepthMask(GL_FALSE);
        drawStream(q, GL_TRIANGLES);
        glDepthMask(GL_TRUE);
    }

    // el agua (transparente, con olitas)
    if (true) {
        glUniform1i(uLit, 1);
        glUniform1i(uWave, 1);
        glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
        glDepthMask(GL_FALSE);
        drawChunks(mesh, &fr, true);
        glDepthMask(GL_TRUE);
        glUniform1i(uWave, 0);
    }

    // partículas (chispas, polvo...)
    if (particles && !particles->empty()) {
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        const V3 look = norm(cam.target - eye);
        const V3 right = norm(cross(look, V3(0, 1, 0)));
        const V3 up = norm(cross(right, look));
        std::vector<V> q;
        for (const Particle& pt : *particles) {
            const V3 r = right * (pt.size * 0.5f), u = up * (pt.size * 0.5f);
            const V3 A = pt.p - r - u, B = pt.p + r - u, C = pt.p + r + u, D = pt.p - r + u;
            const V vs[6] = {{A.x, A.y, A.z, 0, 0, 1, 0, 0, pt.r, pt.g, pt.b, pt.a}, {B.x, B.y, B.z, 0, 0, 1, 0, 0, pt.r, pt.g, pt.b, pt.a}, {C.x, C.y, C.z, 0, 0, 1, 0, 0, pt.r, pt.g, pt.b, pt.a},
                             {A.x, A.y, A.z, 0, 0, 1, 0, 0, pt.r, pt.g, pt.b, pt.a}, {C.x, C.y, C.z, 0, 0, 1, 0, 0, pt.r, pt.g, pt.b, pt.a}, {D.x, D.y, D.z, 0, 0, 1, 0, 0, pt.r, pt.g, pt.b, pt.a}};
            q.insert(q.end(), vs, vs + 6);
        }
        glDepthMask(GL_FALSE);
        drawStream(q, GL_TRIANGLES);
        glDepthMask(GL_TRUE);
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, gfx::pixelW(), gfx::pixelH());
}

unsigned world::tileTexture(const std::string& fullPath) { return fullPath.empty() ? 0 : loadTileTex(fullPath); }
void world::forgetTexture(const std::string& fullPath) { tileTex.erase(fullPath); markDirty(); }

void world::drawAssetThumb(const Project& p, const Asset& a, float x, float y, float size, unsigned bg) {
    if (a.customTile()) {
        // un cubo de verdad con tu textura
        static std::map<std::string, Scene> cubes;
        static Project tp;
        tp.dir = p.dir;
        tp.assets.assign(1, a);
        Scene& sc = cubes[a.id];
        sc.sky = bg; sc.shadows = false; sc.light = "dia";
        if (sc.blocks.size() != 1 || sc.blocks.begin()->second != a.id) { sc.blocks.clear(); sc.blocks[{0, 0, 0}] = a.id; markDirty(&sc); }
        Camera c;
        c.target = V3(0.5f, 0.5f, 0.5f); c.dist = 2.9f; c.yaw = -0.62f; c.pitch = 0.5f; c.fov = 0.75f;
        world::draw(tp, sc, c, (int)x, (int)y, (int)size, (int)size, gfx::viewH(), nullptr, "", false, -1);
        return;
    }
    if (!a.model.empty() && model::get(p.modelPath(a)).ok) {
        static std::map<std::string, Scene> scenes;
        static Project tp;   // un proyecto chiquito solo con este recurso (sirve aunque aún no esté en el juego)
        tp.dir = p.dir;
        tp.assets.assign(1, a);
        tp.assets[0].scripts.clear();
        Scene& sc = scenes[a.id];
        sc.sky = bg; sc.shadows = false; sc.light = "dia";
        Object o;
        o.asset = a.id; o.rotY = (float)plat::now() * 0.8f;
        sc.objects = {o};
        Camera c;
        c.target = V3(0, a.size * 0.5f, 0); c.dist = a.size * 2.4f; c.yaw = -0.5f; c.pitch = 0.25f; c.fov = 0.75f;
        world::draw(tp, sc, c, (int)x, (int)y, (int)size, (int)size, gfx::viewH(), nullptr, "", false, -1);
        return;
    }
    gfx::art(gfx::artIndex(a.art), x + size * 0.12f, y + size * 0.08f, size * 0.76f, size * 0.76f);
}

RayHit world::pick(const Project& p, const Scene& s, const Camera& cam, float mx, float my, int x, int y, int w, int h, bool objects) {
    RayHit r;
    if (w <= 0 || h <= 0) return r;
    const float nx = (mx - x) / w * 2 - 1, ny = 1 - (my - y) / h * 2;
    const M4 inv = inverse(cam.proj((float)w / h) * cam.view());
    const V3 a = mulPoint(inv, V3(nx, ny, -1)), b = mulPoint(inv, V3(nx, ny, 1));
    const V3 o = a, d = norm(b - a);
    float best = 1e9f;
    // objetos (como cajitas)
    if (objects) {
        for (size_t i = 0; i < s.objects.size(); i++) {
            const Object& ob = s.objects[i];
            const Asset* as = p.asset(ob.asset);
            const float hs = (as ? as->size * 0.4f : 0.4f) * ob.scale, hh = (as ? as->size : 1.f) * ob.scale;
            const V3 lo(ob.pos.x - hs, ob.pos.y, ob.pos.z - hs), hi(ob.pos.x + hs, ob.pos.y + hh, ob.pos.z + hs);
            float t0 = 0, t1 = 1e9f;
            bool miss = false;
            for (int k = 0; k < 3; k++) {
                const float od = k == 0 ? o.x : (k == 1 ? o.y : o.z), dd = k == 0 ? d.x : (k == 1 ? d.y : d.z);
                const float l = k == 0 ? lo.x : (k == 1 ? lo.y : lo.z), hgh = k == 0 ? hi.x : (k == 1 ? hi.y : hi.z);
                if (std::fabs(dd) < 1e-8f) { if (od < l || od > hgh) miss = true; continue; }
                float ta = (l - od) / dd, tb = (hgh - od) / dd;
                if (ta > tb) std::swap(ta, tb);
                t0 = std::max(t0, ta); t1 = std::min(t1, tb);
            }
            if (!miss && t0 <= t1 && t0 < best) { best = t0; r.hit = true; r.objectIndex = (int)i; r.t = t0; }
        }
    }
    // bloques: recorrido por la grilla (DDA)
    int cx = (int)std::floor(o.x), cy = (int)std::floor(o.y), cz = (int)std::floor(o.z);
    const int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    const float dx = std::fabs(d.x) > 1e-8f ? std::fabs(1 / d.x) : 1e9f, dy = std::fabs(d.y) > 1e-8f ? std::fabs(1 / d.y) : 1e9f, dz = std::fabs(d.z) > 1e-8f ? std::fabs(1 / d.z) : 1e9f;
    float tx = std::fabs(d.x) > 1e-8f ? ((sx > 0 ? (cx + 1 - o.x) : (o.x - cx)) * dx) : 1e9f;
    float ty = std::fabs(d.y) > 1e-8f ? ((sy > 0 ? (cy + 1 - o.y) : (o.y - cy)) * dy) : 1e9f;
    float tz = std::fabs(d.z) > 1e-8f ? ((sz > 0 ? (cz + 1 - o.z) : (o.z - cz)) * dz) : 1e9f;
    Cell prev{cx, cy, cz};
    float t = 0;
    for (int step = 0; step < 900 && t < best && t < 400; step++) {
        if (s.blocks.count({cx, cy, cz})) {
            r = RayHit(); r.hit = true; r.cell = {cx, cy, cz}; r.place = prev; r.t = t;
            return r;
        }
        prev = {cx, cy, cz};
        if (tx < ty && tx < tz) { cx += sx; t = tx; tx += dx; }
        else if (ty < tz) { cy += sy; t = ty; ty += dy; }
        else { cz += sz; t = tz; tz += dz; }
    }
    if (r.hit) return r;
    // el suelo invisible (y = 0): ahí van los bloques del primer piso
    if (std::fabs(d.y) > 1e-6f) {
        const float tp = -o.y / d.y;
        if (tp > 0 && tp < 400) {
            const V3 q = o + d * tp;
            r.hit = true; r.ground = true; r.t = tp;
            r.cell = {(int)std::floor(q.x), -1, (int)std::floor(q.z)};
            r.place = {(int)std::floor(q.x), 0, (int)std::floor(q.z)};
        }
    }
    return r;
}

bool world::rayPlane(const Camera& cam, float mx, float my, int x, int y, int w, int h, float planeY, float& outX, float& outZ) {
    if (w <= 0 || h <= 0) return false;
    const float nx = (mx - x) / w * 2 - 1, ny = 1 - (my - y) / h * 2;
    const M4 inv = inverse(cam.proj((float)w / h) * cam.view());
    const V3 a = mulPoint(inv, V3(nx, ny, -1)), b = mulPoint(inv, V3(nx, ny, 1));
    const V3 d = norm(b - a);
    if (std::fabs(d.y) < 1e-6f) return false;
    const float t = (planeY - a.y) / d.y;
    if (t <= 0 || t > 500) return false;
    outX = a.x + d.x * t; outZ = a.z + d.z * t;
    return true;
}
