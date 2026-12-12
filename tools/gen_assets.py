#!/usr/bin/env python3
"""Forja 3D: arma src/gen/assets.h con la letra (Roboto), los íconos de Forja y los dibujos de fábrica.
Todo queda dentro del .exe. Uso: python3 tools/gen_assets.py  (necesita Pillow y rsvg-convert)"""
import os, subprocess, tempfile, glob
from PIL import Image, ImageFont, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "src", "gen", "assets.h")
CHARS = [chr(c) for c in range(32, 127)] + list("áéíóúñÁÉÍÓÚÑ¿¡üÜ°·…←→↑↓×÷♪★")
FONTS = [("regular", "Regular", [14, 16, 19, 24, 32]), ("bold", "Bold", [14, 16, 19, 24, 32])]

out = ["// Generado por tools/gen_assets.py. No lo edites.", "#pragma once", "#include <cstdint>", ""]

def carr(name, data):
    rows = []
    for i in range(0, len(data), 24):
        rows.append(",".join(str(b) for b in data[i:i + 24]))
    return f"static const uint8_t {name}[{len(data)}] = {{\n" + ",\n".join(rows) + "\n};"

# ---------------- letra: un atlas de 1 canal por fuente y tamaño ----------------
font_entries, glyph_rows = [], []
fi = 0
for key, style, sizes in FONTS:
    for size in sizes:
        f = ImageFont.truetype(os.path.join(ROOT, "tools", "Roboto.ttf"), size)
        try: f.set_variation_by_name(style)
        except Exception: pass
        ascent, descent = f.getmetrics()
        cells = []
        for ch in CHARS:
            bbox = f.getbbox(ch)
            w, h = max(1, bbox[2] - bbox[0]), max(1, bbox[3] - bbox[1])
            img = Image.new("L", (w + 2, h + 2), 0)
            ImageDraw.Draw(img).text((1 - bbox[0], 1 - bbox[1]), ch, font=f, fill=255)
            cells.append((ch, img, bbox, f.getlength(ch)))
        # empaquetar en filas
        W = 512; x = y = rowh = 0; places = []
        for ch, img, bbox, adv in cells:
            if x + img.width > W: x = 0; y += rowh + 1; rowh = 0
            places.append((x, y)); x += img.width + 1; rowh = max(rowh, img.height)
        H = y + rowh + 1
        atlas = Image.new("L", (W, H), 0)
        for (ch, img, bbox, adv), (px, py) in zip(cells, places):
            atlas.paste(img, (px, py))
            glyph_rows.append(f"  {{{fi}, {ord(ch)}, {px}, {py}, {img.width}, {img.height}, {bbox[0] - 1}, {bbox[1] - 1}, {adv:.3f}f}},")
        out.append(carr(f"kFontAtlas{fi}", atlas.tobytes()))
        font_entries.append(f"  {{\"{key}\", {size}, {W}, {H}, {ascent}, {descent}, kFontAtlas{fi}}},")
        fi += 1
out.append("struct GenFont { const char* style; int size, w, h, ascent, descent; const uint8_t* alpha; };")
out.append("static const GenFont kFonts[] = {\n" + "\n".join(font_entries) + "\n};")
out.append("struct GenGlyph { int font; unsigned code; int x, y, w, h, ox, oy; float adv; };")
out.append("static const GenGlyph kGlyphs[] = {\n" + "\n".join(glyph_rows) + "\n};")

# ---------------- íconos (SVG propios de Forja 2D) y logo ----------------
def render_svg(path, size):
    with tempfile.TemporaryDirectory() as t:
        png = os.path.join(t, "i.png")
        subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), path, "-o", png], check=True)
        return Image.open(png).convert("RGBA")
icons = sorted(glob.glob(os.path.join(ROOT, "tools", "icons", "*.svg")))
S = 64; cols = 16
rowsn = (len(icons) + cols - 1) // cols
atlas = Image.new("RGBA", (cols * S, rowsn * S), (0, 0, 0, 0))
names = []
for i, p in enumerate(icons):
    atlas.paste(render_svg(p, S), ((i % cols) * S, (i // cols) * S))
    names.append(os.path.basename(p)[:-4])
out.append(carr("kIconAtlas", atlas.tobytes()))
out.append(f"static const int kIconAtlasW = {atlas.width}, kIconAtlasH = {atlas.height}, kIconSize = {S}, kIconCols = {cols};")
out.append("static const char* const kIconNames[] = {" + ", ".join(f'"{n}"' for n in names) + "};")
out.append(f"static const int kIconCount = {len(names)};")
logo = render_svg(os.path.join(ROOT, "arte", "forja3d-logo.svg"), 128)
out.append(carr("kLogo", logo.tobytes()))

# ---------------- dibujos de fábrica (16x16) ----------------
arts = sorted(glob.glob(os.path.join(ROOT, "arte", "*.png")))
art_rows = []
for p in arts:
    im = Image.open(p).convert("RGBA"); n = os.path.basename(p)[:-4]
    out.append(carr(f"kArt_{n}", im.tobytes()))
    art_rows.append(f'  {{"{n}", {im.width}, {im.height}, kArt_{n}}},')
out.append("struct GenArt { const char* name; int w, h; const uint8_t* rgba; };")
out.append("static const GenArt kArts[] = {\n" + "\n".join(art_rows) + "\n};")
os.makedirs(os.path.dirname(OUT), exist_ok=True)
# ícono del .exe
with tempfile.TemporaryDirectory() as t:
    pngs = []
    for sz in (16, 24, 32, 48, 64, 256):
        pth = os.path.join(t, f"{sz}.png")
        subprocess.run(["rsvg-convert", "-w", str(sz), "-h", str(sz), os.path.join(ROOT, "arte", "forja3d-logo.svg"), "-o", pth], check=True)
        pngs.append(pth)
    subprocess.run(["convert"] + pngs + [os.path.join(ROOT, "src", "gen", "forja3d.ico")], check=True)
open(OUT, "w").write("\n".join(out) + "\n")
print("ok", OUT, os.path.getsize(OUT) // 1024, "KB,", fi, "fuentes,", len(names), "íconos,", len(arts), "dibujos")
