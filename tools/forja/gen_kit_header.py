#!/usr/bin/env python3
"""Forja 3D: mete Forja.lua, ForjaLang.lua y ForjaMenu.lua en editor/resources/forja/ForjaKit_lua.h
(el editor los copia a la carpeta Lua de cada proyecto). Corre esto después de cambiar esos archivos."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
DIR = ROOT / "editor/resources/forja"
FILES = [("forja_runtime_lua", "Forja.lua"), ("forja_lang_lua", "ForjaLang.lua"), ("forja_menu_lua", "ForjaMenu.lua")]

out = ["// Generado por tools/forja/gen_kit_header.py desde editor/resources/forja/*.lua. No lo edites.",
       "// SPDX-License-Identifier: MIT", "", "#pragma once", ""]
for symbol, name in FILES:
    data = (DIR / name).read_bytes().replace(b"\r\n", b"\n")
    rows = [", ".join(f"0x{b:02x}" for b in data[i:i + 16]) for i in range(0, len(data), 16)]
    out.append(f"inline const unsigned char {symbol}[] = {{\n  " + ",\n  ".join(rows) + "\n};")
    out.append(f"inline const unsigned int {symbol}_len = {len(data)};")
    out.append("")
(DIR / "ForjaKit_lua.h").write_text("\n".join(out))
print("ok", [(n, (DIR / n).stat().st_size) for _, n in FILES])
