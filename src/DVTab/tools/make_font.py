# Genera ../font_big.h: Poppins Bold in due misure per nominativo, TG e orologio.
import os
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
TTF = "/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf"      # licenza SIL Open Font License
def gen(name, size, first=32, last=90):
    f = ImageFont.truetype(TTF, size); base = f.getmetrics()[0]; bits = []; gl = []
    for c in range(first, last + 1):
        ch = chr(c); x0, y0, x1, y1 = f.getbbox(ch); w, h = max(0, x1 - x0), max(0, y1 - y0); adv = round(f.getlength(ch))
        if ch == ' ' or not w or not h: gl.append((len(bits) // 8, 0, 0, adv, 0, 0)); continue
        im = Image.new("L", (w, h), 0); ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255)
        off = len(bits) // 8; px = im.load()
        for y in range(h):
            for x in range(w): bits.append(1 if px[x, y] > 110 else 0)
        while len(bits) % 8: bits.append(0)
        gl.append((off, w, h, adv, x0, y0 - base))
    by = [int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8)]
    s = "static const uint8_t %s_bits[] PROGMEM = {\n" % name
    for i in range(0, len(by), 32): s += "  " + ",".join("0x%02X" % b for b in by[i:i + 32]) + ",\n"
    s += "};\nstatic const lgfx::GFXglyph %s_gl[] PROGMEM = {\n" % name
    for c, g in enumerate(gl): s += "  {%d,%d,%d,%d,%d,%d},\n" % (g[:5] + (max(-128, g[5]),))   # yOffset e' un int8
    s += "};\nstatic const lgfx::GFXfont %s((uint8_t *)%s_bits, (lgfx::GFXglyph *)%s_gl, %d, %d, %d);\n" % (name, name, name, first, last, min(255, round(size * 1.2)))
    print(name, len(by), "byte"); return s
open(os.path.join(HERE, "..", "font_big.h"), "w").write("// GENERATO da tools/make_font.py (Poppins Bold, SIL OFL)\n#pragma once\n" + gen("FBig", 148) + gen("FMid", 50))
