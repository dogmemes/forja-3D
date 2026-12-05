#!/usr/bin/env python3
"""Forja 3D: mete los Lua de Forja dentro del código (no se copian a los proyectos).
- editor/resources/forja/ForjaKit_lua.h: ForjaLang.lua (el editor convierte C#/Python/Java/C++/bloques a Lua)
- engine/core/script/ForjaRuntime_lua.h: Forja.lua (el motor lo da en  require("Forja"), también en los juegos exportados)
Corre esto después de cambiar esos archivos."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
DIR = ROOT / "editor/resources/forja"
OUTPUTS = [
    (DIR / "ForjaKit_lua.h", [("forja_lang_lua", "ForjaLang.lua")]),
    (ROOT / "engine/core/script/ForjaRuntime_lua.h", [("forja_runtime_lua", "Forja.lua")]),
]

for target, files in OUTPUTS:
    out = ["// Generado por tools/forja/gen_kit_header.py desde editor/resources/forja/*.lua. No lo edites.",
           "// SPDX-License-Identifier: MIT", "", "#pragma once", ""]
    for symbol, name in files:
        data = (DIR / name).read_bytes().replace(b"\r\n", b"\n")
        rows = [", ".join(f"0x{b:02x}" for b in data[i:i + 16]) for i in range(0, len(data), 16)]
        out.append(f"inline const unsigned char {symbol}[] = {{\n  " + ",\n  ".join(rows) + "\n};")
        out.append(f"inline const unsigned int {symbol}_len = {len(data)};")
        out.append("")
    target.write_text("\n".join(out))
    print("ok", target.relative_to(ROOT), [(n, (DIR / n).stat().st_size) for _, n in files])
