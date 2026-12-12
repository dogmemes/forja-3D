# Forja 3D — crea los modelos de ejemplo (un árbol .obj y un robot .glb con huesos y animaciones)
import json, math, os, struct, io
from PIL import Image

OUT = os.path.join(os.path.dirname(__file__), "..", "ejemplos")
os.makedirs(OUT, exist_ok=True)

def box(cx, cy, cz, sx, sy, sz):
    x0, x1, y0, y1, z0, z1 = cx - sx/2, cx + sx/2, cy, cy + sy, cz - sz/2, cz + sz/2
    faces = [((1,0,0), [(x1,y0,z1),(x1,y0,z0),(x1,y1,z0),(x1,y1,z1)]), ((-1,0,0), [(x0,y0,z0),(x0,y0,z1),(x0,y1,z1),(x0,y1,z0)]),
             ((0,1,0), [(x0,y1,z1),(x1,y1,z1),(x1,y1,z0),(x0,y1,z0)]), ((0,-1,0), [(x0,y0,z0),(x1,y0,z0),(x1,y0,z1),(x0,y0,z1)]),
             ((0,0,1), [(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)]), ((0,0,-1), [(x1,y0,z0),(x0,y0,z0),(x0,y1,z0),(x1,y1,z0)])]
    return faces

# ---------- árbol .obj + .mtl + textura ----------
tex = Image.new("RGB", (32, 32))
for y in range(32):
    for x in range(32):
        if x < 16: tex.putpixel((x, y), (110 + (x*7 + y*3) % 20, 72 + (y*5) % 14, 40))           # corteza
        else: tex.putpixel((x, y), (60 + (x*13 + y*7) % 40, 150 + (x*5 + y*11) % 50, 60))        # hojas
tex.save(os.path.join(OUT, "arbol.png"))
with open(os.path.join(OUT, "arbol.mtl"), "w") as f:
    f.write("newmtl madera_y_hojas\nKd 1 1 1\nmap_Kd arbol.png\n")
lines = ["mtllib arbol.mtl", "usemtl madera_y_hojas"]
vi = 1; ni = 1
uvs = [(0.02,0.02),(0.48,0.02),(0.48,0.98),(0.02,0.98),(0.52,0.02),(0.98,0.02),(0.98,0.98),(0.52,0.98)]
for (u, v) in uvs: lines.append(f"vt {u} {v}")
parts = [(box(0, 0, 0, 0.5, 1.6, 0.5), 0), (box(0, 1.4, 0, 1.8, 1.2, 1.8), 4), (box(0, 2.5, 0, 1.1, 0.8, 1.1), 4)]
for faces, uvo in parts:
    for n, quad in faces:
        for p in quad: lines.append("v %.3f %.3f %.3f" % p)
        lines.append("vn %d %d %d" % n)
        lines.append("f " + " ".join(f"{vi+k}/{uvo+k+1}/{ni}" for k in range(4)))
        vi += 4; ni += 1
open(os.path.join(OUT, "arbol.obj"), "w").write("\n".join(lines) + "\n")

# ---------- robot .glb con 3 huesos y 2 animaciones ----------
pos, nor, col, jnt, wgt, idx = [], [], [], [], [], []
def add(faces, color, joint):
    for n, quad in faces:
        b = len(pos)
        for p in quad: pos.append(p); nor.append(n); col.append(color); jnt.append((joint, 0, 0, 0)); wgt.append((1, 0, 0, 0))
        idx.extend([b, b+1, b+2, b, b+2, b+3])
add(box(0, 0.9, 0, 0.9, 0.9, 0.55), (0.30, 0.62, 0.95, 1), 0)      # cuerpo
add(box(0, 1.8, 0, 0.62, 0.55, 0.55), (0.85, 0.88, 0.92, 1), 0)    # cabeza
add(box(0.14, 1.95, 0.28, 0.12, 0.12, 0.04), (0.1, 0.1, 0.1, 1), 0)
add(box(-0.14, 1.95, 0.28, 0.12, 0.12, 0.04), (0.1, 0.1, 0.1, 1), 0)
add(box(0.22, 0.0, 0, 0.3, 0.9, 0.35), (0.25, 0.25, 0.3, 1), 1)    # pierna izq
add(box(-0.22, 0.0, 0, 0.3, 0.9, 0.35), (0.25, 0.25, 0.3, 1), 2)   # pierna der
blob = io.BytesIO()
def put(fmt, data):
    off = blob.tell()
    for d in data: blob.write(struct.pack(fmt, *d) if isinstance(d, tuple) else struct.pack(fmt, d))
    while blob.tell() % 4: blob.write(b"\0")
    return off, blob.tell() - off
views, accs = [], []
def acc(fmt, data, ctype, typ, count, target=None, mm=False):
    off, ln = put(fmt, data)
    v = {"buffer": 0, "byteOffset": off, "byteLength": ln}
    if target: v["target"] = target
    views.append(v)
    a = {"bufferView": len(views) - 1, "componentType": ctype, "count": count, "type": typ}
    if mm:
        a["min"] = [min(p[i] for p in data) for i in range(3)]; a["max"] = [max(p[i] for p in data) for i in range(3)]
    accs.append(a); return len(accs) - 1
aP = acc("<3f", pos, 5126, "VEC3", len(pos), 34962, True)
aN = acc("<3f", nor, 5126, "VEC3", len(nor), 34962)
aC = acc("<4f", col, 5126, "VEC4", len(col), 34962)
aJ = acc("<4H", jnt, 5123, "VEC4", len(jnt), 34962)
aW = acc("<4f", wgt, 5126, "VEC4", len(wgt), 34962)
aI = acc("<I", idx, 5125, "SCALAR", len(idx), 34963)
def ident_t(tx, ty, tz): return (1,0,0,0, 0,1,0,0, 0,0,1,0, -tx,-ty,-tz,1)
aIB = acc("<16f", [ident_t(0,0,0), ident_t(0.22,0.9,0), ident_t(-0.22,0.9,0)], 5126, "MAT4", 3)
def qx(a): return (math.sin(a/2), 0, 0, math.cos(a/2))
times = [i * 0.2 for i in range(5)]
aT = acc("<f", times, 5126, "SCALAR", 5)
angs = [0, 0.6, 0, -0.6, 0]
aL = acc("<4f", [qx(a) for a in angs], 5126, "VEC4", 5)
aR = acc("<4f", [qx(-a) for a in angs], 5126, "VEC4", 5)
aT2 = acc("<f", [0, 0.8, 1.6], 5126, "SCALAR", 3)
aB = acc("<3f", [(0,0,0), (0,0.06,0), (0,0,0)], 5126, "VEC3", 3)
binary = blob.getvalue()
gl = {
    "asset": {"version": "2.0", "generator": "Forja 3D ejemplos"},
    "scene": 0, "scenes": [{"nodes": [0, 3]}],
    "nodes": [{"name": "raiz", "children": [1, 2]}, {"name": "pierna_izq", "translation": [0.22, 0.9, 0]},
              {"name": "pierna_der", "translation": [-0.22, 0.9, 0]}, {"name": "robot", "mesh": 0, "skin": 0}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": aP, "NORMAL": aN, "COLOR_0": aC, "JOINTS_0": aJ, "WEIGHTS_0": aW}, "indices": aI, "material": 0}]}],
    "materials": [{"pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1]}}],
    "skins": [{"joints": [0, 1, 2], "inverseBindMatrices": aIB}],
    "animations": [
        {"name": "caminar", "samplers": [{"input": aT, "output": aL}, {"input": aT, "output": aR}],
         "channels": [{"sampler": 0, "target": {"node": 1, "path": "rotation"}}, {"sampler": 1, "target": {"node": 2, "path": "rotation"}}]},
        {"name": "quieto", "samplers": [{"input": aT2, "output": aB}], "channels": [{"sampler": 0, "target": {"node": 0, "path": "translation"}}]},
    ],
    "buffers": [{"byteLength": len(binary)}], "bufferViews": views, "accessors": accs,
}
js = json.dumps(gl).encode()
while len(js) % 4: js += b" "
with open(os.path.join(OUT, "robot.glb"), "wb") as f:
    f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(binary)))
    f.write(struct.pack("<II", len(js), 0x4E4F534A)); f.write(js)
    f.write(struct.pack("<II", len(binary), 0x004E4942)); f.write(binary)
print("ok")

# ---------- texturas para un tile propio (lados y arriba) ----------
import random
random.seed(3)
side = Image.new("RGB", (32, 32))
for y in range(32):
    for x in range(32):
        row = y // 8
        off = 8 if row % 2 else 0
        edge = (y % 8 == 0) or ((x + off) % 16 == 0)
        n = random.randint(-10, 10)
        side.putpixel((x, y), (70, 70, 80) if edge else (150 + n, 92 + n, 210 + n))
side.save(os.path.join(OUT, "cristal_lados.png"))
top = Image.new("RGB", (32, 32))
for y in range(32):
    for x in range(32):
        d = max(abs(x - 15.5), abs(y - 15.5))
        n = random.randint(-8, 8)
        top.putpixel((x, y), (70, 70, 80) if d > 14.5 else ((255, 220, 120) if d < 5 else (180 + n, 120 + n, 235 + n)))
top.save(os.path.join(OUT, "cristal_arriba.png"))
print("texturas ok")
