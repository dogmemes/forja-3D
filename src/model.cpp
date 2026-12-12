// Forja 3D — ver model.h
#include "model.h"
#include <algorithm>
#include <array>
#include <functional>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include "files.h"
#include "json.h"

namespace {

std::map<std::string, model::Model> cache;

// ---------- matemática ----------
M4 quatM(const float q[4]) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    M4 r;
    r.at(0, 0) = 1 - 2 * (y * y + z * z); r.at(0, 1) = 2 * (x * y - z * w); r.at(0, 2) = 2 * (x * z + y * w);
    r.at(1, 0) = 2 * (x * y + z * w); r.at(1, 1) = 1 - 2 * (x * x + z * z); r.at(1, 2) = 2 * (y * z - x * w);
    r.at(2, 0) = 2 * (x * z - y * w); r.at(2, 1) = 2 * (y * z + x * w); r.at(2, 2) = 1 - 2 * (x * x + y * y);
    return r;
}
M4 trs(V3 t, const float q[4], V3 s) { return translate(t) * quatM(q) * scaleM(s); }
V3 xform(const M4& m, V3 p) {
    return V3(m.at(0, 0) * p.x + m.at(0, 1) * p.y + m.at(0, 2) * p.z + m.at(0, 3),
              m.at(1, 0) * p.x + m.at(1, 1) * p.y + m.at(1, 2) * p.z + m.at(1, 3),
              m.at(2, 0) * p.x + m.at(2, 1) * p.y + m.at(2, 2) * p.z + m.at(2, 3));
}
V3 xdir(const M4& m, V3 p) {
    return V3(m.at(0, 0) * p.x + m.at(0, 1) * p.y + m.at(0, 2) * p.z, m.at(1, 0) * p.x + m.at(1, 1) * p.y + m.at(1, 2) * p.z,
              m.at(2, 0) * p.x + m.at(2, 1) * p.y + m.at(2, 2) * p.z);
}
M4 fromArray(const Json& a) { M4 m; for (int i = 0; i < 16; i++) m.m[i] = (float)a[i].num(i % 5 == 0 ? 1 : 0); return m; }

void flatNormals(std::vector<MVert>& v) {
    for (size_t i = 0; i + 2 < v.size(); i += 3) {
        const V3 a(v[i].x, v[i].y, v[i].z), b(v[i + 1].x, v[i + 1].y, v[i + 1].z), c(v[i + 2].x, v[i + 2].y, v[i + 2].z);
        const V3 n = norm(cross(b - a, c - a));
        for (int k = 0; k < 3; k++) { v[i + k].nx = n.x; v[i + k].ny = n.y; v[i + k].nz = n.z; }
    }
}

std::string urlDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) { o += (char)std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
        else o += s[i];
    }
    return o;
}
std::string base64(const std::string& s) {
    std::string o;
    int val = 0, bits = -8;
    for (unsigned char c : s) {
        int d;
        if (c >= 'A' && c <= 'Z') d = c - 'A';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
        else if (c >= '0' && c <= '9') d = c - '0' + 52;
        else if (c == '+' || c == '-') d = 62;
        else if (c == '/' || c == '_') d = 63;
        else continue;
        val = (val << 6) | d; bits += 6;
        if (bits >= 0) { o += (char)((val >> bits) & 255); bits -= 8; }
    }
    return o;
}
bool readUri(const std::string& dir, const std::string& uri, std::string& out) {
    if (uri.rfind("data:", 0) == 0) {
        const size_t c = uri.find(',');
        if (c == std::string::npos) return false;
        out = base64(uri.substr(c + 1));
        return true;
    }
    return files::read(files::join(dir, urlDecode(uri)), out);
}

// ---------- OBJ ----------
void loadMtl(model::Model& m, const std::string& dir, const std::string& file, std::map<std::string, int>& byName) {
    std::string text;
    if (!files::read(files::join(dir, file), text)) return;
    std::istringstream in(text);
    std::string line;
    int cur = -1;
    while (std::getline(in, line)) {
        std::istringstream l(line);
        std::string k;
        l >> k;
        if (k == "newmtl") {
            std::string n; std::getline(l >> std::ws, n);
            while (!n.empty() && (n.back() == '\r' || n.back() == ' ')) n.pop_back();
            m.mats.push_back(model::Mat());
            cur = (int)m.mats.size() - 1;
            byName[n] = cur;
        } else if (cur >= 0 && k == "Kd") {
            l >> m.mats[cur].col[0] >> m.mats[cur].col[1] >> m.mats[cur].col[2];
        } else if (cur >= 0 && (k == "d" || k == "Tr")) {
            float d = 1; l >> d;
            m.mats[cur].col[3] = k == "d" ? d : 1 - d;
            if (m.mats[cur].col[3] < 0.99f) m.mats[cur].blend = true;
        } else if (cur >= 0 && k == "map_Kd") {
            std::string rest; std::getline(l >> std::ws, rest);
            while (!rest.empty() && (rest.back() == '\r' || rest.back() == ' ')) rest.pop_back();
            // puede traer opciones (-s 1 1 1 ...): el archivo es lo último
            const size_t sp = rest.find_last_of(' ');
            std::string fileName = rest;
            if (rest[0] == '-' && sp != std::string::npos) fileName = rest.substr(sp + 1);
            std::string bytes;
            model::Tex t;
            if (readUri(dir, fileName, bytes) && decodeImage(bytes, t.img)) {
                m.texs.push_back(t);
                m.mats[cur].col[0] = m.mats[cur].col[1] = m.mats[cur].col[2] = 1;
                m.mats[cur].tex = (int)m.texs.size() - 1;
            }
        }
    }
}

bool loadObj(model::Model& m, const std::string& path) {
    std::string text;
    if (!files::read(path, text)) { m.error = "No se pudo leer el archivo"; return false; }
    const std::string dir = files::dirOf(path);
    std::vector<V3> P, N, C;
    std::vector<V2> T;
    std::map<std::string, int> mats;
    model::Node node;
    node.mesh = 0;
    m.nodes.push_back(node);
    m.meshes.push_back({});
    auto& prims = m.meshes[0];
    std::map<int, int> primOf;   // material -> prim
    int curMat = -1;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (line.size() < 2) continue;
        const char* s = line.c_str();
        if (s[0] == 'v' && s[1] == ' ') {
            float x = 0, y = 0, z = 0, r = -1, g = -1, b = -1;
            const int n = std::sscanf(s + 2, "%f %f %f %f %f %f", &x, &y, &z, &r, &g, &b);
            P.push_back(V3(x, y, z));
            C.push_back(n >= 6 ? V3(r, g, b) : V3(1, 1, 1));
        } else if (s[0] == 'v' && s[1] == 't') {
            V2 t; std::sscanf(s + 3, "%f %f", &t.x, &t.y); T.push_back(t);
        } else if (s[0] == 'v' && s[1] == 'n') {
            V3 n; std::sscanf(s + 3, "%f %f %f", &n.x, &n.y, &n.z); N.push_back(n);
        } else if (!std::strncmp(s, "mtllib", 6)) {
            std::string f = line.substr(7);
            while (!f.empty() && (f.back() == '\r' || f.back() == ' ')) f.pop_back();
            loadMtl(m, dir, f, mats);
        } else if (!std::strncmp(s, "usemtl", 6)) {
            std::string n = line.substr(7);
            while (!n.empty() && (n.back() == '\r' || n.back() == ' ')) n.pop_back();
            curMat = mats.count(n) ? mats[n] : -1;
        } else if (s[0] == 'f' && s[1] == ' ') {
            struct Ix { int p, t, n; };
            std::vector<Ix> face;
            std::istringstream l(line.substr(2));
            std::string tok;
            while (l >> tok) {
                Ix ix{0, 0, 0};
                int* dst[3] = {&ix.p, &ix.t, &ix.n};
                size_t st = 0;
                for (int k = 0; k < 3 && st <= tok.size(); k++) {
                    const size_t e = tok.find('/', st);
                    const std::string part = tok.substr(st, e == std::string::npos ? std::string::npos : e - st);
                    if (!part.empty()) *dst[k] = std::atoi(part.c_str());
                    if (e == std::string::npos) break;
                    st = e + 1;
                }
                auto fix = [](int i, size_t n) { return i < 0 ? (int)n + i : i - 1; };
                ix.p = fix(ix.p, P.size()); ix.t = ix.t ? fix(ix.t, T.size()) : -1; ix.n = ix.n ? fix(ix.n, N.size()) : -1;
                face.push_back(ix);
            }
            if (!primOf.count(curMat)) { primOf[curMat] = (int)prims.size(); prims.push_back({}); prims.back().mat = curMat; }
            auto& vs = prims[primOf[curMat]].verts;
            bool needN = false;
            for (size_t k = 1; k + 1 < face.size(); k++) {
                const Ix tri[3] = {face[0], face[k], face[k + 1]};
                for (const Ix& ix : tri) {
                    MVert v{};
                    if (ix.p >= 0 && (size_t)ix.p < P.size()) { v.x = P[ix.p].x; v.y = P[ix.p].y; v.z = P[ix.p].z; v.r = C[ix.p].x; v.g = C[ix.p].y; v.b = C[ix.p].z; }
                    else { v.r = v.g = v.b = 1; }
                    v.a = 1;
                    if (ix.t >= 0 && (size_t)ix.t < T.size()) { v.u = T[ix.t].x; v.v = 1 - T[ix.t].y; }
                    if (ix.n >= 0 && (size_t)ix.n < N.size()) { v.nx = N[ix.n].x; v.ny = N[ix.n].y; v.nz = N[ix.n].z; } else needN = true;
                    vs.push_back(v);
                }
            }
            if (needN) { std::vector<MVert> last(vs.end() - (face.size() - 2) * 3, vs.end()); flatNormals(last); std::copy(last.begin(), last.end(), vs.end() - last.size()); }
        }
    }
    if (prims.empty()) { m.error = "El .obj no tiene caras"; return false; }
    return true;
}

// ---------- glTF / GLB ----------
struct Gltf {
    Json j;
    std::vector<std::string> buffers;
    std::string dir;

    bool view(int idx, const uint8_t*& data, size_t& len, size_t& stride) {
        const Json& bv = j["bufferViews"][idx];
        const int b = bv["buffer"].integer();
        if (b < 0 || (size_t)b >= buffers.size()) return false;
        const size_t off = (size_t)bv["byteOffset"].num(), l = (size_t)bv["byteLength"].num();
        if (off + l > buffers[b].size()) return false;
        data = (const uint8_t*)buffers[b].data() + off; len = l; stride = (size_t)bv["byteStride"].num();
        return true;
    }
    // un accessor como números (float), `comps` por elemento
    bool read(int acc, std::vector<float>& out, int& comps) {
        const Json& a = j["accessors"][acc];
        const std::string type = a["type"].str();
        comps = type == "SCALAR" ? 1 : type == "VEC2" ? 2 : type == "VEC3" ? 3 : type == "VEC4" ? 4 : type == "MAT4" ? 16 : 1;
        const int ct = a["componentType"].integer();
        const size_t count = (size_t)a["count"].num();
        const bool normalized = a["normalized"].boolean();
        const size_t csize = (ct == 5120 || ct == 5121) ? 1 : (ct == 5122 || ct == 5123) ? 2 : 4;
        out.assign(count * comps, 0.f);
        if (!a.has("bufferView")) return true;
        const uint8_t* d; size_t len, stride;
        if (!view(a["bufferView"].integer(), d, len, stride)) return false;
        const size_t off = (size_t)a["byteOffset"].num();
        if (!stride) stride = csize * comps;
        for (size_t i = 0; i < count; i++)
            for (int c = 0; c < comps; c++) {
                const size_t p = off + i * stride + c * csize;
                if (p + csize > len) return false;
                const uint8_t* q = d + p;
                float v = 0;
                switch (ct) {
                    case 5126: std::memcpy(&v, q, 4); break;
                    case 5125: { uint32_t x; std::memcpy(&x, q, 4); v = (float)x; break; }
                    case 5123: { uint16_t x; std::memcpy(&x, q, 2); v = normalized ? x / 65535.f : x; break; }
                    case 5122: { int16_t x; std::memcpy(&x, q, 2); v = normalized ? std::max(x / 32767.f, -1.f) : x; break; }
                    case 5121: v = normalized ? *q / 255.f : *q; break;
                    case 5120: v = normalized ? std::max(*(const int8_t*)q / 127.f, -1.f) : *(const int8_t*)q; break;
                    default: break;
                }
                out[i * comps + c] = v;
            }
        return true;
    }
};

bool loadGltf(model::Model& m, const std::string& path) {
    std::string bytes;
    if (!files::read(path, bytes)) { m.error = "No se pudo leer el archivo"; return false; }
    Gltf g;
    g.dir = files::dirOf(path);
    std::string jsonText, bin;
    if (bytes.size() >= 12 && !std::memcmp(bytes.data(), "glTF", 4)) {
        size_t pos = 12;
        while (pos + 8 <= bytes.size()) {
            uint32_t len, type;
            std::memcpy(&len, bytes.data() + pos, 4); std::memcpy(&type, bytes.data() + pos + 4, 4);
            if (pos + 8 + len > bytes.size()) break;
            if (type == 0x4E4F534A) jsonText = bytes.substr(pos + 8, len);
            else if (type == 0x004E4942) bin = bytes.substr(pos + 8, len);
            pos += 8 + ((len + 3) & ~3u);
        }
    } else jsonText = bytes;
    bool ok = false;
    g.j = Json::parse(jsonText, &ok);
    if (!ok) { m.error = "El glTF está dañado"; return false; }
    const Json& J = g.j;
    for (size_t i = 0; i < J["buffers"].size(); i++) {
        const Json& b = J["buffers"][i];
        std::string data;
        if (b.has("uri")) { if (!readUri(g.dir, b["uri"].str(), data)) { m.error = "Falta el archivo " + b["uri"].str(); return false; } }
        else data = bin;
        g.buffers.push_back(data);
    }
    // texturas
    std::vector<int> texOfImage(J["images"].size(), -1);
    for (size_t i = 0; i < J["images"].size(); i++) {
        const Json& im = J["images"][i];
        std::string data;
        if (im.has("uri")) readUri(g.dir, im["uri"].str(), data);
        else if (im.has("bufferView")) {
            const uint8_t* d; size_t len, st;
            if (g.view(im["bufferView"].integer(), d, len, st)) data.assign((const char*)d, len);
        }
        model::Tex t;
        if (!data.empty() && decodeImage(data, t.img)) { m.texs.push_back(t); texOfImage[i] = (int)m.texs.size() - 1; }
    }
    for (size_t i = 0; i < J["materials"].size(); i++) {
        const Json& mt = J["materials"][i];
        model::Mat mat;
        const Json& pbr = mt["pbrMetallicRoughness"];
        for (int k = 0; k < 4; k++) mat.col[k] = (float)pbr["baseColorFactor"][k].num(1);
        if (pbr.has("baseColorTexture")) {
            const int ti = pbr["baseColorTexture"]["index"].integer(-1);
            if (ti >= 0) {
                const int src = J["textures"][ti]["source"].integer(-1);
                if (src >= 0 && (size_t)src < texOfImage.size()) mat.tex = texOfImage[src];
            }
        }
        mat.blend = mt["alphaMode"].str() == "BLEND";
        auto texOf = [&](const Json& t) -> int {
            const int ti = t["index"].integer(-1);
            if (ti < 0) return -1;
            const int src = J["textures"][ti]["source"].integer(-1);
            return src >= 0 && (size_t)src < texOfImage.size() ? texOfImage[src] : -1;
        };
        if (mt.has("normalTexture")) mat.normalTex = texOf(mt["normalTexture"]);
        if (pbr.has("metallicRoughnessTexture")) mat.mrTex = texOf(pbr["metallicRoughnessTexture"]);
        if (mt.has("emissiveTexture")) mat.emTex = texOf(mt["emissiveTexture"]);
        // si no dice nada de metal, se toma como no-metal (es lo más común en modelos de juegos)
        mat.metal = (float)pbr["metallicFactor"].num(pbr.has("metallicRoughnessTexture") ? 1.0 : 0.0);
        mat.rough = (float)pbr["roughnessFactor"].num(1);
        for (int k = 0; k < 3; k++) mat.emissive[k] = (float)mt["emissiveFactor"][k].num(0);
        if (mat.emTex >= 0 && mat.emissive[0] + mat.emissive[1] + mat.emissive[2] == 0) mat.emissive[0] = mat.emissive[1] = mat.emissive[2] = 1;
        m.mats.push_back(mat);
    }
    // mallas
    for (size_t i = 0; i < J["meshes"].size(); i++) {
        std::vector<model::Prim> prims;
        const Json& ps = J["meshes"][i]["primitives"];
        for (size_t k = 0; k < ps.size(); k++) {
            const Json& pr = ps[k];
            const int mode = pr["mode"].integer(4);
            if (mode != 4 && mode != 5 && mode != 6) continue;
            const Json& at = pr["attributes"];
            if (!at.has("POSITION")) continue;
            std::vector<float> P, N, T, C, Jn, W, I;
            int cp, cn = 0, ctx = 0, cc = 0, cj = 0, cw = 0, ci;
            g.read(at["POSITION"].integer(), P, cp);
            if (at.has("NORMAL")) g.read(at["NORMAL"].integer(), N, cn);
            if (at.has("TEXCOORD_0")) g.read(at["TEXCOORD_0"].integer(), T, ctx);
            if (at.has("COLOR_0")) g.read(at["COLOR_0"].integer(), C, cc);
            if (at.has("JOINTS_0")) g.read(at["JOINTS_0"].integer(), Jn, cj);
            if (at.has("WEIGHTS_0")) g.read(at["WEIGHTS_0"].integer(), W, cw);
            const size_t nv = P.size() / 3;
            std::vector<uint32_t> idx;
            if (pr.has("indices")) { g.read(pr["indices"].integer(), I, ci); for (float f : I) idx.push_back((uint32_t)f); }
            else for (size_t v = 0; v < nv; v++) idx.push_back((uint32_t)v);
            std::vector<uint32_t> tri;
            if (mode == 4) tri = idx;
            else if (mode == 5) for (size_t v = 2; v < idx.size(); v++) { if (v % 2) { tri.push_back(idx[v - 1]); tri.push_back(idx[v - 2]); } else { tri.push_back(idx[v - 2]); tri.push_back(idx[v - 1]); } tri.push_back(idx[v]); }
            else for (size_t v = 2; v < idx.size(); v++) { tri.push_back(idx[0]); tri.push_back(idx[v - 1]); tri.push_back(idx[v]); }
            model::Prim prim;
            prim.mat = pr["material"].integer(-1);
            const bool skinned = cj == 4 && cw == 4;
            for (uint32_t v : tri) {
                if (v >= nv) continue;
                MVert x{};
                x.x = P[v * 3]; x.y = P[v * 3 + 1]; x.z = P[v * 3 + 2];
                if (cn == 3) { x.nx = N[v * 3]; x.ny = N[v * 3 + 1]; x.nz = N[v * 3 + 2]; }
                if (ctx == 2) { x.u = T[v * 2]; x.v = T[v * 2 + 1]; }
                x.r = x.g = x.b = x.a = 1;
                if (cc >= 3) { x.r = C[v * cc]; x.g = C[v * cc + 1]; x.b = C[v * cc + 2]; if (cc == 4) x.a = C[v * cc + 3]; }
                prim.verts.push_back(x);
                if (skinned) for (int q = 0; q < 4; q++) { prim.joints.push_back((int)Jn[v * 4 + q]); prim.weights.push_back(W[v * 4 + q]); }
            }
            if (cn != 3) flatNormals(prim.verts);
            m.tris += (int)prim.verts.size() / 3;
            prims.push_back(std::move(prim));
        }
        m.meshes.push_back(std::move(prims));
    }
    // nodos
    for (size_t i = 0; i < J["nodes"].size(); i++) {
        const Json& n = J["nodes"][i];
        model::Node node;
        if (n.has("matrix")) { node.hasMatrix = true; node.matrix = fromArray(n["matrix"]); }
        if (n.has("translation")) node.t = V3((float)n["translation"][0].num(), (float)n["translation"][1].num(), (float)n["translation"][2].num());
        if (n.has("rotation")) for (int k = 0; k < 4; k++) node.r[k] = (float)n["rotation"][k].num(k == 3 ? 1 : 0);
        if (n.has("scale")) node.s = V3((float)n["scale"][0].num(1), (float)n["scale"][1].num(1), (float)n["scale"][2].num(1));
        node.mesh = n["mesh"].integer(-1);
        node.skin = n["skin"].integer(-1);
        for (size_t k = 0; k < n["children"].size(); k++) node.kids.push_back(n["children"][k].integer());
        m.nodes.push_back(node);
    }
    for (size_t i = 0; i < m.nodes.size(); i++)
        for (int k : m.nodes[i].kids) if (k >= 0 && (size_t)k < m.nodes.size()) m.nodes[k].parent = (int)i;
    // huesos
    for (size_t i = 0; i < J["skins"].size(); i++) {
        const Json& s = J["skins"][i];
        model::Skin sk;
        for (size_t k = 0; k < s["joints"].size(); k++) sk.joints.push_back(s["joints"][k].integer());
        sk.inv.assign(sk.joints.size(), M4());
        if (s.has("inverseBindMatrices")) {
            std::vector<float> f; int c;
            if (g.read(s["inverseBindMatrices"].integer(), f, c) && c == 16)
                for (size_t k = 0; k < sk.joints.size() && (k + 1) * 16 <= f.size(); k++) std::memcpy(sk.inv[k].m, &f[k * 16], 64);
        }
        m.skins.push_back(sk);
    }
    // animaciones
    for (size_t i = 0; i < J["animations"].size(); i++) {
        const Json& a = J["animations"][i];
        model::Anim an;
        an.name = a["name"].str("Animación " + std::to_string(i + 1));
        for (size_t k = 0; k < a["channels"].size(); k++) {
            const Json& ch = a["channels"][k];
            const std::string path = ch["target"]["path"].str();
            if (path != "translation" && path != "rotation" && path != "scale") continue;
            const Json& sm = a["samplers"][ch["sampler"].integer()];
            model::Chan c;
            c.node = ch["target"]["node"].integer(-1);
            if (c.node < 0) continue;
            c.path = path == "translation" ? 0 : path == "rotation" ? 1 : 2;
            int ct, cv;
            g.read(sm["input"].integer(), c.t, ct);
            g.read(sm["output"].integer(), c.v, cv);
            const std::string interp = sm["interpolation"].str("LINEAR");
            c.step = interp == "STEP";
            const int w = c.path == 1 ? 4 : 3;
            if (interp == "CUBICSPLINE") {   // se queda con el valor del medio
                std::vector<float> v;
                for (size_t q = 0; q < c.t.size(); q++) for (int e = 0; e < w; e++) v.push_back(c.v[(q * 3 + 1) * w + e]);
                c.v = v;
            }
            if (c.v.size() < c.t.size() * w || c.t.empty()) continue;
            an.length = std::max(an.length, c.t.back());
            an.ch.push_back(c);
        }
        m.anims.push_back(an);
    }
    if (m.meshes.empty() || m.tris == 0) { m.error = "El modelo no tiene triángulos"; return false; }
    // si no hay escena con nodos, una malla suelta
    if (m.nodes.empty()) { model::Node n; n.mesh = 0; m.nodes.push_back(n); }
    return true;
}

// los valores de una animación en un momento: mover / girar / escalar de cada nodo
void sampleAnim(const model::Model& m, int anim, float time, std::vector<V3>& T, std::vector<std::array<float, 4>>& R, std::vector<V3>& S, std::vector<bool>& animated) {
    const size_t n = m.nodes.size();
    if (anim < 0 || (size_t)anim >= m.anims.size()) return;
    const model::Anim& a = m.anims[anim];
    const float t = a.length > 0 ? std::fmod(std::max(0.f, time), a.length) : 0;
    for (const model::Chan& c : a.ch) {
        if ((size_t)c.node >= n) continue;
        animated[c.node] = true;
        const int w = c.path == 1 ? 4 : 3;
        size_t k = 0;
        while (k + 1 < c.t.size() && c.t[k + 1] <= t) k++;
        float f = 0;
        if (k + 1 < c.t.size() && !c.step && t > c.t[k]) f = (t - c.t[k]) / std::max(1e-6f, c.t[k + 1] - c.t[k]);
        const size_t k2 = std::min(k + 1, c.t.size() - 1);
        if (c.path == 1) {
            float a0[4], a1[4], d = 0, v[4], l = 0;
            for (int e = 0; e < 4; e++) { a0[e] = c.v[k * 4 + e]; a1[e] = c.v[k2 * 4 + e]; d += a0[e] * a1[e]; }
            if (d < 0) for (float& e : a1) e = -e;
            for (int e = 0; e < 4; e++) { v[e] = a0[e] + (a1[e] - a0[e]) * f; l += v[e] * v[e]; }
            l = std::sqrt(l);
            for (int e = 0; e < 4; e++) R[c.node][e] = v[e] / (l > 1e-6f ? l : 1);
        } else {
            float v[3];
            for (int e = 0; e < 3; e++) v[e] = c.v[k * w + e] + (c.v[k2 * w + e] - c.v[k * w + e]) * f;
            (c.path == 0 ? T : S)[c.node] = V3(v[0], v[1], v[2]);
        }
    }
}

void restTRS(const model::Model& m, std::vector<V3>& T, std::vector<std::array<float, 4>>& R, std::vector<V3>& S) {
    const size_t n = m.nodes.size();
    T.resize(n); S.resize(n); R.resize(n);
    for (size_t i = 0; i < n; i++) { T[i] = m.nodes[i].t; S[i] = m.nodes[i].s; for (int k = 0; k < 4; k++) R[i][k] = m.nodes[i].r[k]; }
}

void poseImpl(const model::Model& m, const model::Pose& ps, std::vector<M4>& world) {
    const size_t n = m.nodes.size();
    std::vector<V3> T, S;
    std::vector<std::array<float, 4>> R;
    restTRS(m, T, R, S);
    std::vector<bool> animated(n, false);
    sampleAnim(m, ps.anim, ps.time, T, R, S, animated);
    // mezcla suave con la animación anterior
    if (ps.blend > 0.001f && ps.anim2 != ps.anim) {
        std::vector<V3> T2, S2;
        std::vector<std::array<float, 4>> R2;
        restTRS(m, T2, R2, S2);
        std::vector<bool> an2(n, false);
        sampleAnim(m, ps.anim2, ps.time2, T2, R2, S2, an2);
        const float w = std::min(1.f, ps.blend);
        for (size_t i = 0; i < n; i++) {
            if (!animated[i] && !an2[i]) continue;
            animated[i] = true;
            T[i] = T[i] + (T2[i] - T[i]) * w;
            S[i] = S[i] + (S2[i] - S[i]) * w;
            float d = 0, l = 0;
            for (int e = 0; e < 4; e++) d += R[i][e] * R2[i][e];
            const float sg = d < 0 ? -1.f : 1.f;
            for (int e = 0; e < 4; e++) { R[i][e] = R[i][e] + (R2[i][e] * sg - R[i][e]) * w; l += R[i][e] * R[i][e]; }
            l = std::sqrt(l);
            for (int e = 0; e < 4; e++) R[i][e] /= l > 1e-6f ? l : 1;
        }
    }
    world.assign(n, M4());
    std::vector<bool> done(n, false);
    for (size_t i = 0; i < n; i++) {
        int k = (int)i;
        std::vector<int> chain;
        while (k >= 0 && !done[k]) { chain.push_back(k); k = m.nodes[k].parent; }
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
            const int q = *it;
            const model::Node& nd = m.nodes[q];
            const M4 local = nd.hasMatrix && !animated[q] ? nd.matrix : trs(T[q], R[q].data(), S[q]);
            world[q] = nd.parent >= 0 ? world[nd.parent] * local : local;
            done[q] = true;
        }
    }
}

void pose(const model::Model& m, int anim, float time, std::vector<M4>& world) {
    model::Pose ps; ps.anim = anim; ps.time = time;
    poseImpl(m, ps, world);
}

// recorre los triángulos ya puestos en la pose (sin el ajuste de tamaño)
template <class F>
void eachPosed(const model::Model& m, int anim, float time, F f) {
    std::vector<M4> world;
    pose(m, anim, time, world);
    for (size_t i = 0; i < m.nodes.size(); i++) {
        const model::Node& nd = m.nodes[i];
        if (nd.mesh < 0 || (size_t)nd.mesh >= m.meshes.size()) continue;
        std::vector<M4> jm;
        const model::Skin* sk = nd.skin >= 0 && (size_t)nd.skin < m.skins.size() ? &m.skins[nd.skin] : nullptr;
        if (sk) { jm.resize(sk->joints.size()); for (size_t k = 0; k < jm.size(); k++) jm[k] = (sk->joints[k] >= 0 && (size_t)sk->joints[k] < world.size() ? world[sk->joints[k]] : M4()) * sk->inv[k]; }
        for (const model::Prim& p : m.meshes[nd.mesh]) {
            const bool skin = sk && p.joints.size() == p.verts.size() * 4;
            for (size_t v = 0; v < p.verts.size(); v++) {
                MVert o = p.verts[v];
                V3 pos(o.x, o.y, o.z), nor(o.nx, o.ny, o.nz);
                if (skin) {
                    V3 sp, sn;
                    float wsum = 0;
                    for (int q = 0; q < 4; q++) {
                        const float w = p.weights[v * 4 + q];
                        const int j = p.joints[v * 4 + q];
                        if (w <= 0 || j < 0 || (size_t)j >= jm.size()) continue;
                        sp += xform(jm[j], pos) * w; sn += xdir(jm[j], nor) * w; wsum += w;
                    }
                    if (wsum > 0) { pos = sp * (1 / wsum); nor = sn; }
                } else { pos = xform(world[i], pos); nor = xdir(world[i], nor); }
                nor = norm(nor);
                o.x = pos.x; o.y = pos.y; o.z = pos.z; o.nx = nor.x; o.ny = nor.y; o.nz = nor.z;
                f(p, o);
            }
        }
    }
}
}  // namespace

// tangentes (para el relieve de los normal maps), una por triángulo
void computeTangents(model::Prim& p) {
    p.tangents.assign(p.verts.size() * 4, 0.f);
    for (size_t i = 0; i + 2 < p.verts.size(); i += 3) {
        const MVert &a = p.verts[i], &b = p.verts[i + 1], &c = p.verts[i + 2];
        const V3 e1(b.x - a.x, b.y - a.y, b.z - a.z), e2(c.x - a.x, c.y - a.y, c.z - a.z);
        const float du1 = b.u - a.u, dv1 = b.v - a.v, du2 = c.u - a.u, dv2 = c.v - a.v;
        const float det = du1 * dv2 - du2 * dv1;
        V3 t = std::fabs(det) > 1e-9f ? (e1 * dv2 - e2 * dv1) * (1.f / det) : e1;
        V3 bt = std::fabs(det) > 1e-9f ? (e2 * du1 - e1 * du2) * (1.f / det) : e2;
        for (int k = 0; k < 3; k++) {
            const MVert& v = p.verts[i + k];
            const V3 n(v.nx, v.ny, v.nz);
            V3 tt = t - n * dot(n, t);
            tt = len(tt) > 1e-8f ? norm(tt) : V3(1, 0, 0);
            const float w = dot(cross(n, tt), bt) < 0 ? -1.f : 1.f;
            p.tangents[(i + k) * 4] = tt.x; p.tangents[(i + k) * 4 + 1] = tt.y; p.tangents[(i + k) * 4 + 2] = tt.z; p.tangents[(i + k) * 4 + 3] = w;
        }
    }
}

const model::Model& model::get(const std::string& path) {
    auto it = cache.find(path);
    if (it != cache.end()) return it->second;
    Model& m = cache[path];
    const std::string e = files::ext(path);
    if (e == ".obj") m.ok = loadObj(m, path);
    else if (e == ".gltf" || e == ".glb") m.ok = loadGltf(m, path);
    else m.error = "Formato no soportado (usa .obj, .gltf o .glb)";
    if (m.ok) {
        for (auto& ps : m.meshes) for (auto& pr : ps) computeTangents(pr);
        if (m.tris == 0) for (auto& ps : m.meshes) for (auto& p : ps) m.tris += (int)p.verts.size() / 3;
        V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
        eachPosed(m, -1, 0, [&](const Prim&, const MVert& v) {
            lo = V3(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
            hi = V3(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
        });
        if (lo.x > hi.x) { lo = V3(0, 0, 0); hi = V3(1, 1, 1); }
        m.lo = lo; m.hi = hi;
    }
    return m;
}

void model::forget(const std::string& path) { cache.erase(path); }

int model::findAnim(const Model& m, const std::string& name) {
    if (name.empty()) return -1;
    std::string low = name;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    for (size_t i = 0; i < m.anims.size(); i++) {
        std::string n = m.anims[i].name;
        std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        if (n == low) return (int)i;
    }
    for (size_t i = 0; i < m.anims.size(); i++) {
        std::string n = m.anims[i].name;
        std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        if (n.find(low) != std::string::npos) return (int)i;
    }
    return -1;
}

void model::pose(const Model& m, const Pose& ps, std::vector<M4>& world) { poseImpl(m, ps, world); }

M4 model::fit(const Model& m, float size) {
    const float hy = m.hi.y - m.lo.y;
    const float h = hy > 1e-4f ? hy : std::max(1e-4f, std::max(m.hi.x - m.lo.x, m.hi.z - m.lo.z));
    const float k = size / h;
    return scaleM(V3(k, k, k)) * translate(V3(-(m.lo.x + m.hi.x) * 0.5f, -m.lo.y, -(m.lo.z + m.hi.z) * 0.5f));
}
