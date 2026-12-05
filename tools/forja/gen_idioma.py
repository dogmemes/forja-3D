# Forja 3D: genera editor/resources/forja/ForjaIdioma_es.h desde tools/forja/idioma_es.txt
# (una línea por texto: "Inglés=Español"). Uso: python3 tools/forja/gen_idioma.py
import os
root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = os.path.join(root, "tools", "forja", "idioma_es.txt")
out = os.path.join(root, "editor", "resources", "forja", "ForjaIdioma_es.h")
pairs, seen = [], set()
for line in open(src, encoding="utf-8"):
    line = line.rstrip("\n")
    if not line.strip() or line.startswith("#") or "=" not in line:
        continue
    en, es = line.split("=", 1)
    if en in seen:
        continue
    seen.add(en)
    pairs.append((en, es))
def c(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
with open(out, "w", encoding="utf-8") as f:
    f.write("// Generado por tools/forja/gen_idioma.py desde tools/forja/idioma_es.txt: no lo edites a mano.\n#pragma once\n\n")
    f.write("static const char* const kForjaSpanish[][2] = {\n")
    for en, es in pairs:
        f.write("    {%s, %s},\n" % (c(en), c(es)))
    f.write("};\n")
print("ok", len(pairs))
