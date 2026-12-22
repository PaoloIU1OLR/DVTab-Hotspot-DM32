# Schermata d'avvio di DVTab nello stile di CW Sense e YaesuTab:
# portatile DMR -> Tab5 con la dashboard -> rete mondiale, Morse "DE IU1OLR".
# Uscita: splash_dvtab.png/.jpg e ../splash_image.h (JPEG per drawJpg).
import math, random, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops
random.seed(7)
HERE = os.path.dirname(os.path.abspath(__file__))
W, H = 1280, 720; S = 2; w, h = W * S, H * S
# sfondo blu-nero con alone centrale e griglia tenue (come CW Sense)
yy, xx = np.mgrid[0:H, 0:W]
d = np.sqrt(((xx - 640) / 700) ** 2 + ((yy - 300) / 430) ** 2)
base = np.array([16, 20, 24], float); glowc = np.array([10, 48, 58], float)
t = np.clip(1 - d, 0, 1) ** 2
bg = base[None, None, :] * (1 - t[..., None]) + glowc[None, None, :] * t[..., None]
img = Image.fromarray(bg.astype(np.uint8)).resize((w, h))
dr = ImageDraw.Draw(img)
for x in range(0, w, 80): dr.line([(x, 0), (x, h)], fill=(20, 30, 36), width=1)
for y in range(0, h, 80): dr.line([(0, y), (w, y)], fill=(20, 30, 36), width=1)

lay = Image.new("RGB", (w, h), (0, 0, 0)); ld = ImageDraw.Draw(lay)
TEAL = (60, 235, 205); TEAL2 = (63, 182, 255); YEL = (255, 209, 102)
def col(x):
    f = min(1, max(0, (x - 300) / 700))
    return tuple(int(TEAL[i] * (1 - f) + TEAL2[i] * f) for i in range(3))
def dim(c, k): return tuple(int(v * k) for v in c)
def P(*v): return [a * S for a in v]
FM = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
FMB = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"


def wave(cx, cy, a0, a1, c, n=3, r0=26, dr_=22):
    for k in range(n):
        r = r0 + k * dr_
        ld.arc(P(cx - r, cy - r, cx + r, cy + r), start=a0, end=a1, fill=dim(c, 1 - k * 0.22), width=4 * S)
fs = ImageFont.truetype(FM, 15 * S); fsb = ImageFont.truetype(FMB, 17 * S)

# --- portatile DMR
HX0, HY0, HX1, HY1 = 190, 190, 300, 420
ld.rounded_rectangle(P(HX0 + 12, 84, HX0 + 30, HY0), radius=8 * S, outline=TEAL, width=4 * S)                 # antenna
ld.rounded_rectangle(P(HX1 - 34, HY0 - 18, HX1 - 12, HY0), radius=5 * S, outline=dim(TEAL, 0.8), width=3 * S)  # manopola
ld.rounded_rectangle(P(HX0, HY0, HX1, HY1), radius=18 * S, outline=TEAL, width=4 * S)
ld.rounded_rectangle(P(HX0 + 14, HY0 + 18, HX1 - 14, HY0 + 84), radius=6 * S, outline=TEAL2, width=3 * S)
ld.text(P(HX0 + 24, HY0 + 26), "433.0", font=fsb, fill=YEL)
ld.text(P(HX0 + 24, HY0 + 52), "TG 222", font=fs, fill=TEAL2)
for r in range(4):
    for c in range(3):
        bx = HX0 + 18 + c * 27; by = HY0 + 104 + r * 28
        ld.rounded_rectangle(P(bx, by, bx + 20, by + 17), radius=4 * S, outline=dim(TEAL, 0.75), width=2 * S)
# Morse "DE IU1OLR" che entra nel portatile
morse = "-.. .  .. ..-"
x = 20; yM = 300
for ch in morse:
    if ch == ' ': x += 9; continue
    c = dim(TEAL, 0.3 + 0.7 * min(1, x / 150))
    if ch == '.': ld.ellipse(P(x, yM - 4, x + 8, yM + 4), fill=c); x += 13
    else: ld.rounded_rectangle(P(x, yM - 4, x + 20, yM + 4), radius=4 * S, fill=c); x += 25
    if x > HX0 - 24: break
ld.line(P(x, yM, HX0 - 6, yM), fill=(40, 140, 130), width=2 * S)
ld.ellipse(P(HX0 - 7, yM - 6, HX0 + 5, yM + 6), fill=TEAL)

# --- Tab5 con la dashboard
TX0, TY0, TX1, TY1 = 415, 130, 855, 420
wave(HX1 + 6, 250, -38, 38, TEAL)
ld.rounded_rectangle(P(TX0, TY0, TX1, TY1), radius=26 * S, outline=TEAL, width=4 * S)
ld.rounded_rectangle(P(TX0 + 16, TY0 + 16, TX1 - 16, TY1 - 16), radius=12 * S, outline=dim(TEAL2, 0.8), width=2 * S)
ld.rounded_rectangle(P(TX0 + 30, TY0 + 30, TX0 + 286, TY0 + 158), radius=10 * S, outline=TEAL2, width=3 * S)    # chi parla
ld.rounded_rectangle(P(TX0 + 44, TY0 + 42, TX0 + 116, TY0 + 60), radius=5 * S, fill=dim(TEAL2, 0.55))
ld.text(P(TX0 + 44, TY0 + 66), "IU1OLR", font=ImageFont.truetype(FMB, 46 * S), fill=YEL)
ld.text(P(TX0 + 46, TY0 + 126), "TG 222  Italia", font=fs, fill=TEAL2)
for i in range(4):                                                                                            # stato
    by = TY0 + 30 + i * 33
    ld.rounded_rectangle(P(TX0 + 298, by, TX1 - 30, by + 28), radius=6 * S, outline=dim(TEAL2, 0.75), width=2 * S)
    ld.ellipse(P(TX0 + 307, by + 9, TX0 + 317, by + 19), fill=TEAL if i != 3 else YEL)
    ld.rounded_rectangle(P(TX0 + 325, by + 11, TX0 + 325 + [58, 70, 46, 62][i], by + 17), radius=3 * S, fill=dim(TEAL2, 0.6))
for i in range(6):                                                                                            # talkgroup
    bx = TX0 + 30 + i * 64
    ld.rounded_rectangle(P(bx, TY0 + 170, bx + 58, TY0 + 194), radius=6 * S, outline=dim(TEAL, 1 if i == 0 else 0.55), width=(3 if i == 0 else 2) * S)
for i in range(3):                                                                                            # ascoltati
    by = TY0 + 210 + i * 18
    for bx, bw in ((TX0 + 32, 40), (TX0 + 84, 72), (TX0 + 170, 96), (TX0 + 284, 48), (TX0 + 350, 56)):
        ld.rounded_rectangle(P(bx, by, bx + bw - (i * 7) % 15, by + 6), radius=3 * S, fill=dim(TEAL2, 0.55 - i * 0.12))

# --- rete mondiale
GX, GY, GR = 1078, 265, 118
wave(TX1 + 6, 265, -38, 38, TEAL2)
ld.ellipse(P(GX - GR, GY - GR, GX + GR, GY + GR), outline=TEAL2, width=4 * S)
for k in (0.38, 0.74): ld.ellipse(P(GX - GR * k, GY - GR, GX + GR * k, GY + GR), outline=dim(TEAL2, 0.35), width=2 * S)
for k in (-0.55, 0, 0.55):
    hw = GR * math.sqrt(1 - k * k); ld.line(P(GX - hw, GY + GR * k, GX + hw, GY + GR * k), fill=dim(TEAL2, 0.35), width=2 * S)
nodes = []
while len(nodes) < 22:
    a = random.uniform(0, 2 * math.pi); r = math.sqrt(random.uniform(0, 1)) * (GR - 12)
    x, y = GX + r * math.cos(a), GY + r * math.sin(a)
    if all((x - p) ** 2 + (y - q) ** 2 > 24 ** 2 for p, q in nodes): nodes.append((x, y))
for x, y in nodes:
    for j in sorted(range(len(nodes)), key=lambda j: (nodes[j][0] - x) ** 2 + (nodes[j][1] - y) ** 2)[1:3]:
        ld.line(P(x, y, *nodes[j]), fill=dim(TEAL2, 0.7), width=2 * S)
for i, (x, y) in enumerate(nodes):
    rr = random.choice([3, 4, 5]); ld.ellipse(P(x - rr, y - rr, x + rr, y + rr), fill=YEL if i == 0 else (220, 255, 250))
fm = ImageFont.truetype(FM, 26 * S)
tw = fm.getlength("DE IU1OLR") / S
ld.text(P(GX - tw / 2, GY + GR + 16), "DE", font=fm, fill=(111, 200, 255))
ld.text(P(GX - tw / 2 + fm.getlength("DE ") / S, GY + GR + 16), "IU1OLR", font=fm, fill=YEL)

# bagliore
glow = lay.filter(ImageFilter.GaussianBlur(14 * S))
glow2 = lay.filter(ImageFilter.GaussianBlur(4 * S))
out = ImageChops.add(img, glow.point(lambda v: min(255, int(v * 1.6))))
out = ImageChops.add(out, glow2)
out = ImageChops.add(out, lay)

# --- titolo DV TAB
F = ImageFont.truetype("/usr/share/fonts/truetype/google-fonts/Poppins-Bold.ttf", 118 * S)
t1, t2 = "DV ", "TAB"
w1 = F.getlength(t1); w2 = F.getlength(t2)
x0 = (w - (w1 + w2)) / 2; y0 = 470 * S
sh = Image.new("L", (w, h), 0); ImageDraw.Draw(sh).text((x0, y0), t1 + t2, font=F, fill=200)
out.paste(Image.new("RGB", (w, h), (0, 0, 0)), (0, 0), sh.filter(ImageFilter.GaussianBlur(10 * S)))
ImageDraw.Draw(out).text((x0, y0), t1, font=F, fill=(240, 244, 246))
tm = Image.new("L", (w, h), 0); ImageDraw.Draw(tm).text((x0 + w1, y0), t2, font=F, fill=255)
gd = np.zeros((h, w, 3), np.uint8); xs = np.linspace(0, 1, w)[None, :]
for i in range(3): gd[..., i] = (TEAL[i] * (1 - xs) + TEAL2[i] * xs).astype(np.uint8)
grad = Image.fromarray(gd)
tg = Image.new("RGB", (w, h), (0, 0, 0)); tg.paste(grad, (0, 0), tm)
out = ImageChops.add(out, tg.filter(ImageFilter.GaussianBlur(8 * S)).point(lambda v: int(v * 0.6)))
out.paste(grad, (0, 0), tm)
out = out.resize((W, H), Image.LANCZOS)
out.save(os.path.join(HERE, "splash_dvtab.png"))
jp = os.path.join(HERE, "splash_dvtab.jpg")
out.save(jp, quality=88, optimize=False, progressive=False)
data = open(jp, "rb").read()
with open(os.path.join(HERE, "..", "splash_image.h"), "w") as f:
    f.write("// GENERATO da tools/make_splash.py: immagine d'avvio 1280x720 (JPEG)\n#pragma once\n")
    f.write("static const uint8_t kSplashJpg[] PROGMEM = {\n")
    for i in range(0, len(data), 24):
        f.write("  " + ",".join("0x%02X" % b for b in data[i:i + 24]) + ",\n")
    f.write("};\nstatic const uint32_t kSplashJpgLen = %d;\n" % len(data))
print("jpg", len(data))
