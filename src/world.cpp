// Forja 3D — ver world.h
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>
#include "gfx.h"
#include "glapi.h"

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
uniform mat4 uVP;
out vec3 vNor; out vec2 vUV; out vec4 vCol; out vec3 vPos;
void main() { gl_Position = uVP * vec4(aPos, 1.0); vNor = aNor; vUV = aUV; vCol = aCol; vPos = aPos; })";

const char* FS = R"(#version 330 core
in vec3 vNor; in vec2 vUV; in vec4 vCol; in vec3 vPos;
uniform sampler2D uTex;
uniform int uLit;
uniform vec3 uCam; uniform vec3 uFog; uniform float uFogFar;
out vec4 oCol;
void main() {
    vec4 t = texture(uTex, vUV) * vCol;
    if (t.a < 0.08) discard;
    if (uLit == 1) {
        vec3 L = normalize(vec3(0.45, 0.85, 0.35));
        float d = max(dot(normalize(vNor), L), 0.0);
        t.rgb *= 0.62 + 0.45 * d;
        float f = clamp((length(vPos - uCam) - uFogFar * 0.55) / (uFogFar * 0.45), 0.0, 1.0);
        t.rgb = mix(t.rgb, uFog, f * 0.85);
    }
    oCol = t;
})";

struct V { float x, y, z, nx, ny, nz, u, v, r, g, b, a; };

GLuint prog = 0, vao = 0, vbo = 0, whiteTex = 0, blobTex = 0;
GLint uVP, uTex, uLit, uCam, uFog, uFogFar;
// una malla por escena (la del editor y las de las miniaturas)
struct Mesh { GLuint vao = 0, vbo = 0; size_t count = 0, blocks = (size_t)-1; bool dirty = true; };
std::map<const Scene*, Mesh> meshes;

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

void setupVao(GLuint a, GLuint b);
void buildMesh(const Project& p, const Scene& s, Mesh& m) {
    std::vector<V> verts;
    verts.reserve(s.blocks.size() * 12);
    for (const auto& [c, tile] : s.blocks) {
        const Asset* a = p.asset(tile);
        const std::string art = a ? a->art : tile;
        int mask = 0;
        const Cell nb[6] = {{c.x + 1, c.y, c.z}, {c.x - 1, c.y, c.z}, {c.x, c.y + 1, c.z}, {c.x, c.y - 1, c.z}, {c.x, c.y, c.z + 1}, {c.x, c.y, c.z - 1}};
        for (int f = 0; f < 6; f++) if (!s.blocks.count(nb[f])) mask |= 1 << f;
        if (mask) cube(verts, (float)c.x, (float)c.y, (float)c.z, 1, 1, 1, art, mask, 1.f, art == "pasto");
    }
    if (!m.vao) { glGenVertexArrays(1, &m.vao); glGenBuffers(1, &m.vbo); setupVao(m.vao, m.vbo); }
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(V)), verts.data(), GL_STATIC_DRAW);
    m.count = verts.size(); m.blocks = s.blocks.size(); m.dirty = false;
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
}

bool world::init() {
    prog = glCreateProgram();
    glAttachShader(prog, sh(GL_VERTEX_SHADER, VS));
    glAttachShader(prog, sh(GL_FRAGMENT_SHADER, FS));
    glLinkProgram(prog);
    uVP = glGetUniformLocation(prog, "uVP"); uTex = glGetUniformLocation(prog, "uTex"); uLit = glGetUniformLocation(prog, "uLit");
    uCam = glGetUniformLocation(prog, "uCam"); uFog = glGetUniformLocation(prog, "uFog"); uFogFar = glGetUniformLocation(prog, "uFogFar");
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
    return true;
}

void world::markDirty(const Scene* s) {
    if (!s) { for (auto& [k, m] : meshes) m.dirty = true; return; }
    meshes[s].dirty = true;
}

void world::draw(const Project& p, const Scene& s, const Camera& cam, int x, int y, int w, int h, int winH,
                 const RayHit* hover, const std::string& placingAsset, bool showGrid, int selectedObject) {
    if (w <= 0 || h <= 0) return;
    gfx::flush();
    Mesh& mesh = meshes[&s];
    if (mesh.dirty || mesh.blocks != s.blocks.size()) buildMesh(p, s, mesh);
    glViewport(x, winH - y - h, w, h);
    glEnable(GL_SCISSOR_TEST);
    glScissor(x, winH - y - h, w, h);
    const Col sky = hex(s.sky);
    glClearColor(sky.r, sky.g, sky.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(prog);
    glUniform1i(uTex, 0);
    glActiveTexture(GL_TEXTURE0);
    const V3 eye = cam.eye();
    glUniform3f(uCam, eye.x, eye.y, eye.z);
    glUniform3f(uFog, sky.r, sky.g, sky.b);
    glUniform1f(uFogFar, 140.f);

    // cielo: degradado de arriba (más fuerte) a abajo (más claro)
    {
        M4 id;
        glUniformMatrix4fv(uVP, 1, GL_FALSE, id.m);
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, whiteTex);
        glDisable(GL_DEPTH_TEST);
        const Col top = sky.mix(Col(0.15f, 0.35f, 0.75f), 0.35f), bot = sky.mix(Col(1, 1, 1), 0.45f);
        std::vector<V> q = {
            {-1, -1, 0, 0, 0, 1, 0, 0, bot.r, bot.g, bot.b, 1}, {1, -1, 0, 0, 0, 1, 0, 0, bot.r, bot.g, bot.b, 1}, {1, 1, 0, 0, 0, 1, 0, 0, top.r, top.g, top.b, 1},
            {-1, -1, 0, 0, 0, 1, 0, 0, bot.r, bot.g, bot.b, 1}, {1, 1, 0, 0, 0, 1, 0, 0, top.r, top.g, top.b, 1}, {-1, 1, 0, 0, 0, 1, 0, 0, top.r, top.g, top.b, 1}};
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
    glBindVertexArray(mesh.vao);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)mesh.count);
    glDisable(GL_CULL_FACE);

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

    // sombritas bajo los objetos
    {
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, blobTex);
        std::vector<V> q;
        for (size_t i = 0; i < s.objects.size(); i++) {
            const Object& o = s.objects[i];
            const Asset* a = p.asset(o.asset);
            if (!a || a->kind == Kind::Deco) continue;
            const float gy = groundUnder(s, o.pos.x, o.pos.y + 0.5f, o.pos.z) + 0.01f;
            if (gy < -999) continue;
            const float r = 0.42f * (o.size > 0 ? o.size : a->size) * std::max(0.35f, 1.f - (o.pos.y - gy) * 0.12f);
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
        glUniform1i(uLit, 0);
        glBindTexture(GL_TEXTURE_2D, gfx::artAtlasTexture());
        // mirando a la cámara de frente (también desde arriba), con los pies en su lugar
        const V3 look = norm(cam.target - eye);
        const V3 right = norm(cross(look, V3(0, 1, 0)));
        const V3 up = norm(cross(right, look));
        std::vector<V> q;
        for (size_t i = 0; i < s.objects.size(); i++) {
            const Object& o = s.objects[i];
            const Asset* a = p.asset(o.asset);
            if (!a) continue;
            float u0, v0, u1, v1;
            artUV(o.art.empty() ? a->art : o.art, u0, v0, u1, v1);
            const float sz = o.size > 0 ? o.size : a->size;
            const float hw = sz * 0.5f, hh = sz;
            const V3 b = o.pos;
            const V3 A = b - right * hw, B = b + right * hw, C = B + up * hh, D = A + up * hh;
            const float k = ((int)i == selectedObject ? 1.15f : 1.f) * o.bright;
            const V vs[6] = {{A.x, A.y, A.z, 0, 0, 1, u0, v1, k, k, k, 1}, {B.x, B.y, B.z, 0, 0, 1, u1, v1, k, k, k, 1}, {C.x, C.y, C.z, 0, 0, 1, u1, v0, k, k, k, 1},
                             {A.x, A.y, A.z, 0, 0, 1, u0, v1, k, k, k, 1}, {C.x, C.y, C.z, 0, 0, 1, u1, v0, k, k, k, 1}, {D.x, D.y, D.z, 0, 0, 1, u0, v0, k, k, k, 1}};
            q.insert(q.end(), vs, vs + 6);
        }
        drawStream(q, GL_TRIANGLES);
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

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    int vw, vh;
    vw = gfx::viewW(); vh = gfx::viewH();
    glViewport(0, 0, vw, vh);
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
            const float hs = as ? as->size * 0.4f : 0.4f, hh = as ? as->size : 1.f;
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
