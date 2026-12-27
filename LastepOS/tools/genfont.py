#!/usr/bin/env python3
"""Генерирует font.h: сглаженные шрифты для LastepOS (4-битная альфа).
UI/bold - Inter (OFL), mono - DejaVu Sans Mono, big - Inter Light (только ASCII)."""
import sys
from PIL import Image, ImageDraw, ImageFont

INTER = "/usr/share/fonts/opentype/inter/"
MONT = "/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf"
FIRA = "/usr/share/fonts/truetype/google-fonts/ofl/firasans/FiraSans-"
MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"

cps = list(range(0x20, 0x7F)) + list(range(0x410, 0x450)) + [0x401, 0x451, 0x2116]
extra = [0xD7, 0xF7, 0x2212, 0x2013, 0x2014, 0x2022, 0x2026, 0xB7, 0xAB, 0xBB, 0xA1, 0xBF] + [c for c in range(0xC0, 0x100) if c not in (0xD7, 0xF7)]
allc = cps + extra

# (имя, файл, размер, базовая линия в рамке, ограничение набора, фикс. ширина)
FONTS = [
    ("ui",   INTER + "Inter-Regular.otf", 13, 12, None, None),
    ("bold", INTER + "Inter-SemiBold.otf", 13, 12, None, None),
    ("mono", MONO,                         13, 12, None, 8),
    ("big",  INTER + "Inter-Light.otf", 30, 24, range(0x20, 0x7F), None),
]

out = ["/* Сгенерировано tools/genfont.py. Не править руками. */",
       "typedef struct { unsigned short off; unsigned char adv, w, h; signed char xoff, yoff; } GInfo;",
       f"#define FONT_GLYPHS {len(allc)}",
       f"#define FONT_BASIC {len(cps)}",
       "static const unsigned short font_extra[] = {" + ",".join(hex(c) for c in extra) + "};"]
sizes = {}
for name, path, size, base, subset, fixed in FONTS:
    wt = None
    if '#' in path: path, wt = path.split('#'); wt = int(wt)
    f = ImageFont.truetype(path, size, layout_engine=ImageFont.Layout.BASIC)
    if wt: f.set_variation_by_axes([wt])
    data = bytearray(); infos = []
    for cp in allc:
        if subset is not None and cp not in subset:
            infos.append((0, 0, 0, 0, 0, 0)); continue
        ch = chr(cp)
        adv = fixed if fixed else max(1, round(f.getlength(ch)))
        im = Image.new("L", (size * 3, size * 3), 0)
        ImageDraw.Draw(im).text((size, size * 2), ch, font=f, fill=255, anchor="ls")
        bb = im.getbbox()
        if bb is None:
            infos.append((len(data), adv, 0, 0, 0, 0)); continue
        l, t, r, b = bb
        w, h = r - l, b - t
        xoff, yoff = l - size, t - size * 2           # относительно точки и базовой линии
        px = [im.getpixel((l + x, t + y)) >> 4 for y in range(h) for x in range(w)]
        off = len(data)
        for i in range(0, len(px), 2):
            hi = px[i]; lo = px[i + 1] if i + 1 < len(px) else 0
            data.append((hi << 4) | lo)
        infos.append((off, adv, w, h, xoff, yoff))
    assert len(data) < 65536, name
    sizes[name] = len(data)
    out.append(f"static const unsigned char font_{name}_data[] = {{" + ",".join(str(b) for b in data) + "};")
    out.append(f"static const GInfo font_{name}[FONT_GLYPHS] = {{")
    out += ["    {%d,%d,%d,%d,%d,%d}," % i for i in infos]
    out.append("};")
open("font.h", "w").write("\n".join(out) + "\n")
print("готово:", sizes, "глифов", len(allc))

# предпросмотр
def render(name, text, scale=3):
    info = {n: None for n, *_ in FONTS}
    exec_globals = {}
    return None
