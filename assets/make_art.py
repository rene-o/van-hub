#!/usr/bin/env python3
"""Pictures, fonts and icons for the hub's screen (320 x 170), all drawn here: no outside images.
  assets/make_art.py OUT_DIR              PNG previews
  assets/make_art.py OUT_DIR --firmware   also writes firmware/van_hub/art.cpp and fonts.cpp
Needs Python with Pillow, plus Montserrat.ttf (OFL) and mdi.ttf + mdi.css (Material Design Icons, Apache 2.0) in FONT_DIR.
VAN_COLOUR below is the paint of the van in the picture."""
import math, os, random, re, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H, S = 320, 170, 4
VAN_COLOUR = ('ccd5df', 'ffffff')          # shade, light (white van)
FONT_DIR = Path(os.environ.get('FONT_DIR', Path.home() / 'colab-work/ref-fonts'))
out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
fw = Path(__file__).resolve().parent.parent / 'firmware/van_hub'
hexc = lambda h, a=255: tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (a,)
mix = lambda a, b, t: tuple(round(x + (y - x) * t) for x, y in zip(a, b))
sc = lambda pts: [(x * S, y * S) for x, y in pts]
BULBS = [hexc(c) for c in ('ff5a4f', 'ffc53d', '4fd37a', '53b4ff', 'ff8ad1')]


def glow(img, x, y, r, col, blur):
    a = Image.new('L', img.size); ImageDraw.Draw(a).ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=col[3])
    l = Image.new('RGBA', img.size, col[:3] + (0,)); l.putalpha(a.filter(ImageFilter.GaussianBlur(blur * S))); img.alpha_composite(l)


def gradient(stops, size):
    g = Image.new('RGBA', (1, size[1]))
    for y in range(size[1]):
        t = y / (size[1] - 1)
        for (a, ca), (b, cb) in zip(stops, stops[1:]):
            if a <= t <= b: g.putpixel((0, y), mix(ca, cb, (t - a) / (b - a))); break
    return g.resize(size)


def mountains(img, rng, y0, amp, step, col, shade, snow, depth):
    pts, x, up = [], -20, True
    while x < W + 40:
        pts.append((x, y0 + (rng.uniform(-amp, -amp * 0.45) if up else rng.uniform(amp * 0.1, amp * 0.5)))); x += rng.uniform(step * 0.6, step * 1.25); up = not up
    d = ImageDraw.Draw(img); d.polygon(sc(pts + [(W + 60, H), (-40, H)]), fill=col)
    for (xa, ya), (x, y), (xb, yb) in zip(pts, pts[1:], pts[2:]):
        if y < ya and y < yb:                                    # a peak: shaded right face + snow cap
            d.polygon(sc([(x, y), (xb, yb), (x + (xb - x) * 0.25, yb + 14)]), fill=shade)
            if snow:
                l, r = (x + (xa - x) * depth, y + (ya - y) * depth), (x + (xb - x) * depth, y + (yb - y) * depth)
                edge = [(l[0] + (r[0] - l[0]) * k / 6, l[1] + (r[1] - l[1]) * k / 6 + (3 if k % 2 else -2) * (0 < k < 6)) for k in range(7)]
                d.polygon(sc([(x, y)] + edge[::-1]), fill=snow); d.polygon(sc([(x, y)] + [e for e in edge if e[0] >= x - 0.5][::-1]), fill=mix(snow, shade, 0.35))


def pine(d, x, y, h, col, snow=None):
    d.rectangle([(x - h * 0.035) * S, (y - h * 0.12) * S, (x + h * 0.035) * S, y * S], fill=hexc('3a2a20'))
    for k in range(4):
        top, bot, w = y - h + h * 0.19 * k, y - h * 0.62 + h * 0.18 * k, h * (0.15 + 0.065 * k)
        d.polygon(sc([(x, top), (x + w, bot), (x + w * 0.5, bot - h * 0.03), (x, bot + h * 0.015), (x - w * 0.5, bot - h * 0.03), (x - w, bot)]), fill=mix(col, (0, 0, 0, 255), 0.10 * (4 - k) / 4))
        if snow: d.polygon(sc([(x, top), (x + w * 0.52, top + (bot - top) * 0.52), (x + w * 0.2, top + (bot - top) * 0.44), (x - w * 0.12, top + (bot - top) * 0.6), (x - w * 0.5, top + (bot - top) * 0.5)]), fill=snow)


def van(night, xmas):
    """High-roof Sprinter-like van, side view, nose to the right. Own canvas 330 x 150; ground at y=125, rear at x=20, 230 long."""
    img = Image.new('RGBA', (330 * S, 150 * S), (0, 0, 0, 0)); x, y = 20, 125
    P = lambda pts: sc([(x + a, y - b) for a, b in pts])
    R = lambda d, a, b, c, e, r, f: d.rounded_rectangle([(x + a) * S, (y - b) * S, (x + c) * S, (y - e) * S], r * S, fill=f)
    lo, hi = (hexc(c) for c in VAN_COLOUR)
    if night: lo, hi = mix(lo, hexc('2c3a5c'), 0.42), mix(hi, hexc('6c7fa8'), 0.22)
    sh = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(sh).ellipse([(x - 4) * S, (y - 5) * S, (x + 234) * S, (y + 7) * S], fill=(0, 0, 0, 110)); img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(3 * S)))
    body = [(3, 13), (1, 38), (3, 88), (6, 97), (14, 101), (140, 103), (156, 101), (167, 94), (190, 62), (207, 55), (222, 47), (228, 38), (230, 26), (229, 14), (222, 10), (6, 10)]
    m = Image.new('L', img.size); ImageDraw.Draw(m).polygon(P(body), fill=255); m = m.filter(ImageFilter.GaussianBlur(S * 1.3)).point(lambda v: 255 if v > 127 else 0)
    paint = gradient([(0, hi), (0.15, hi), (0.55, mix(hi, lo, 0.45)), (0.85, lo), (1, lo)], img.size); img.paste(paint, (0, 0), m); d = ImageDraw.Draw(img)
    seam, dark, warm = mix(lo, (0, 0, 0, 255), 0.28), hexc('17202e'), hexc('ffd98a')
    d.polygon(P([(2, 20), (1, 11), (222, 10), (230, 16), (230, 23), (204, 20)]), fill=hexc('2b313b')); d.line(P([(5, 37), (140, 38), (196, 38)]), fill=hexc('49515d'), width=2 * S)   # sills, side moulding
    d.line(P([(143, 96), (143, 14)]), fill=seam, width=S); d.line(P([(190, 60), (189, 24)]), fill=seam, width=S); d.line(P([(88, 95), (88, 14)]), fill=seam, width=S); d.line(P([(18, 50), (88, 50)]), fill=seam, width=S)
    glass = mix(dark, warm, 0.5) if night else hexc('33475c')
    d.polygon(P([(147, 88), (163, 87), (185, 60), (147, 58)]), fill=glass); d.polygon(P([(166, 91), (170, 87), (192, 59), (188, 58)]), fill=hexc('22303f'))
    win = warm if night else hexc('3b5168')
    for a, b, c, e in ((95, 86, 138, 60), (26, 86, 72, 62)):     # sliding-door and rear windows
        R(d, a, b, c, e, 4, hexc('20262f')); R(d, a + 1.6, b - 1.6, c - 1.6, e + 1.6, 3, win)
        if night:
            for q in (a + 2, c - 9): d.polygon(P([(q, b - 2), (q + 7, b - 2), (q + 5, e + 2), (q, e + 2)]), fill=mix(warm, hexc('c9803a'), 0.45))
        else: d.polygon(P([(a + 7, b - 2), (a + 18, b - 2), (a + 10, e + 2), (a + 2, e + 2)]), fill=hexc('5d7a96'))
    if night:                                                    # two people inside
        for q in (109, 124): d.ellipse([(x + q - 4.2) * S, (y - 78) * S, (x + q + 4.2) * S, (y - 69.5) * S], fill=hexc('5a3a22')); d.pieslice([(x + q - 8) * S, (y - 70) * S, (x + q + 8) * S, (y - 54.5) * S], 180, 360, fill=hexc('5a3a22'))
    d.polygon(P([(208, 53), (221, 46), (226, 37), (212, 41)]), fill=hexc('fff6d8') if night else hexc('eef4f9')); d.rectangle([(x + 1) * S, (y - 58) * S, (x + 4.5) * S, (y - 34) * S], fill=hexc('c8372f'))
    d.line(P([(222, 34), (229, 33)]), fill=hexc('20262f'), width=2 * S); d.line(P([(221, 29), (229, 28)]), fill=hexc('20262f'), width=2 * S); R(d, 180, 74, 187, 58, 2, hexc('232a33'))
    d.rectangle([(x + 18) * S, (y - 105) * S, (x + 76) * S, (y - 102.4) * S], fill=hexc('22324d')); R(d, 86, 108, 104, 102.5, 2, hexc('c9d1db' if not night else '9aa5b8')); R(d, 14, 98, 138, 93.5, 2, hexc('5b6572' if not night else '4a5364'))
    for q in (46, 186):
        d.pieslice([(x + q - 19) * S, (y - 34) * S, (x + q + 19) * S, (y + 4) * S], 180, 360, fill=hexc('151a21')); d.ellipse([(x + q - 15) * S, (y - 30) * S, (x + q + 15) * S, y * S], fill=hexc('0c0f13'))
        d.ellipse([(x + q - 9) * S, (y - 24) * S, (x + q + 9) * S, (y - 6) * S], fill=hexc('98a3b0')); d.ellipse([(x + q - 3) * S, (y - 18) * S, (x + q + 3) * S, (y - 12) * S], fill=hexc('3b434e'))
        for k in range(6): a = k * math.pi / 3; d.ellipse([(x + q + 6 * math.cos(a) - 1.5) * S, (y - 15 + 6 * math.sin(a) - 1.5) * S, (x + q + 6 * math.cos(a) + 1.5) * S, (y - 15 + 6 * math.sin(a) + 1.5) * S], fill=hexc('3b434e'))
    if night:
        glow(img, x + 225, y - 45, 9, hexc('ffedb0', 170), 6); glow(img, x + 116, y - 70, 24, hexc('ffc870', 60), 12)
        b = Image.new('RGBA', img.size, (0, 0, 0, 0)); ImageDraw.Draw(b).polygon(P([(224, 50), (224, 40), (308, 2), (308, 66)]), fill=hexc('ffe9b0', 46)); img.alpha_composite(b.filter(ImageFilter.GaussianBlur(7 * S)))
    if xmas:                                                     # snow on the roof, lights along the awning
        d = ImageDraw.Draw(img); d.polygon(P([(9, 100), (18, 107), (44, 109.5), (80, 108), (95, 112), (108, 108), (126, 110), (146, 107), (159, 101), (150, 102)]), fill=hexc('f4f8ff'))
        pts = [(12 + i * 9.8, 92 - 4.5 * abs(math.sin(i * math.pi / 3))) for i in range(14)]; d.line(P(pts), fill=hexc('26402f'), width=S)
        for i, (a, b) in enumerate(pts): glow(img, x + a, y - b + 1.5, 3, BULBS[i % 5][:3] + (210,), 2.6); ImageDraw.Draw(img).ellipse([(x + a - 2) * S, (y - b - 0.4) * S, (x + a + 2) * S, (y - b + 4) * S], fill=mix(BULBS[i % 5], (255, 255, 255, 255), 0.35))
    return img


def scene(kind):
    rng = random.Random(23); night, xmas = kind != 'day', kind == 'xmas'; full = (W * S, H * S)
    if night: img = gradient([(0, hexc('03050d')), (0.45, hexc('0c1730')), (0.8, hexc('20355c')), (1, hexc('2a4068'))], full)
    else: img = gradient([(0, hexc('3f8fd6')), (0.55, hexc('9fd0ef')), (0.85, hexc('e9f4fa')), (1, hexc('f4f7f2'))], full)
    d = ImageDraw.Draw(img)
    if night:
        for _ in range(90): a, b, r = rng.uniform(0, W), rng.uniform(0, 92), rng.choice((0.35, 0.45, 0.6, 0.8)); d.ellipse([(a - r) * S, (b - r) * S, (a + r) * S, (b + r) * S], fill=hexc('dfe8ff', rng.randint(110, 255)))
        glow(img, 282, 30, 15, hexc('cfe0ff', 90), 10); d = ImageDraw.Draw(img); d.ellipse([272 * S, 20 * S, 292 * S, 40 * S], fill=hexc('f1f4ff')); d.ellipse([276 * S, 25 * S, 280.5 * S, 29.5 * S], fill=hexc('d9e0f2')); d.ellipse([284 * S, 32 * S, 287 * S, 35 * S], fill=hexc('d9e0f2'))
        mountains(img, rng, 108, 42, 44, hexc('1b2c4c'), hexc('15233f'), hexc('8fa6cf'), 0.34); mountains(img, rng, 122, 34, 33, hexc('14223c'), hexc('0f1b31'), hexc('6d84ae') if xmas else None, 0.30)
    else:
        glow(img, 282, 30, 18, hexc('fff3c4', 200), 11); ImageDraw.Draw(img).ellipse([270 * S, 18 * S, 294 * S, 42 * S], fill=hexc('fff4c9'))
        mountains(img, rng, 108, 42, 44, hexc('7f9fc0'), hexc('6b8bae'), hexc('ffffff'), 0.34); mountains(img, rng, 122, 34, 33, hexc('5f86a0'), hexc('50768f'), None, 0.3)
    d = ImageDraw.Draw(img); back = {'xmas': '1a3140', 'night': '10231f', 'day': '3e7a58'}[kind]
    for _ in range(20): pine(d, rng.uniform(-5, W + 5), rng.uniform(137, 143), rng.uniform(16, 29), hexc(back), hexc('9db4d6') if xmas else None)
    ground = {'xmas': ('c9d8f2', '7f96c0'), 'night': ('1c2f2a', '0e1a18'), 'day': ('86b36a', '5f8d4d')}[kind]
    m = Image.new('L', full); ImageDraw.Draw(m).polygon(sc([(i, 141 + 3.5 * math.sin(i / 48) + 1.8 * math.sin(i / 16 + 1)) for i in range(-4, W + 8, 4)] + [(W + 8, H), (-4, H)]), fill=255)
    img.paste(gradient([(0, hexc(ground[0])), (0.80, hexc(ground[0])), (1, hexc(ground[1]))], full), (0, 0), m)
    if night: glow(img, 206, 154, 24, hexc('ffca78', 60 if xmas else 34), 10)
    k = 0.70; v = van(night, xmas); v = v.resize((int(v.width * k), int(v.height * k)), Image.LANCZOS); gx, gy = 124, 157
    img.alpha_composite(v, (int((gx - 20 * k) * S), int((gy - 125 * k) * S))); d = ImageDraw.Draw(img)
    if xmas:
        pine(d, 98, 159, 54, hexc('1f5a3c')); r2 = random.Random(5)
        for i in range(14): q = r2.uniform(0.14, 0.86); a, b = 98 + r2.uniform(-1, 1) * 15 * q, 159 - 54 + 46 * q; glow(img, a, b, 1.7, BULBS[i % 5][:3] + (220,), 1.6); ImageDraw.Draw(img).ellipse([(a - 1.1) * S, (b - 1.1) * S, (a + 1.1) * S, (b + 1.1) * S], fill=mix(BULBS[i % 5], (255, 255, 255, 255), 0.4))
        glow(img, 98, 103, 5, hexc('ffe38a', 200), 4); ImageDraw.Draw(img).polygon(sc([(98 + (5 if q % 2 == 0 else 2.1) * math.sin(q * math.pi / 5), 103 - (5 if q % 2 == 0 else 2.1) * math.cos(q * math.pi / 5)) for q in range(10)]), fill=hexc('ffe9a3'))
    else: pine(d, 100, 158, 44, hexc('17332a' if night else '2f6b48')); pine(d, 84, 160, 32, hexc('132b24' if night else '37784f'))
    img = img.convert('RGB').resize((W, H), Image.LANCZOS); img.save(out / f'scene_{kind}.png'); return img


def gift():
    """Wrapped box and its lid with a bow."""
    bw, bh, lw, lh = 116, 66, 130, 52
    b = Image.new('RGBA', (bw * S, bh * S)); m = Image.new('L', b.size); ImageDraw.Draw(m).rounded_rectangle([3 * S, -10 * S, (bw - 3) * S, (bh - 1) * S], 5 * S, fill=255); p = Image.new('RGBA', b.size); d = ImageDraw.Draw(p)
    for i in range(bw * S): d.line([(i, 0), (i, bh * S)], fill=mix(hexc('1f8f8a'), hexc('0c4b55'), (i / (bw * S)) ** 1.5))
    for i in range(-1, 9):
        for j in range(4): a, c = (i * 17 + (8 if j % 2 else 0) + 6) * S, (j * 18 + 12) * S; d.ellipse([a - 2.4 * S, c - 2.4 * S, a + 2.4 * S, c + 2.4 * S], fill=hexc('8fd8cf'))
    d.rectangle([(bw / 2 - 8) * S, 0, (bw / 2 + 8) * S, bh * S], fill=hexc('f2c14e')); d.rectangle([(bw / 2 + 4) * S, 0, (bw / 2 + 8) * S, bh * S], fill=hexc('cf9a2c')); d.rectangle([0, 0, bw * S, 4 * S], fill=(4, 30, 34, 255)); b.paste(p, (0, 0), m); b = b.resize((bw, bh), Image.LANCZOS)
    l = Image.new('RGBA', (lw * S, lh * S)); d = ImageDraw.Draw(l); y, c = 32, lw / 2
    for i in range((lw - 6) * S): d.line([(3 * S + i, y * S), (3 * S + i, (lh - 1) * S)], fill=mix(hexc('2aa9a2'), hexc('126069'), (i / ((lw - 6) * S)) ** 1.5))
    d.rectangle([(c - 8) * S, y * S, (c + 8) * S, (lh - 1) * S], fill=hexc('f2c14e')); d.rectangle([(c + 4) * S, y * S, (c + 8) * S, (lh - 1) * S], fill=hexc('cf9a2c'))
    for g in (-1, 1):
        for r, col in ((1, 'f7cc5c'), (0.55, 'b9811f')): d.ellipse([(c + g * 17 - 15 * r) * S, (19 - 11 * r) * S, (c + g * 17 + 15 * r) * S, (19 + 11 * r) * S], fill=hexc(col))
        d.polygon(sc([(c, 24), (c + g * 19, 34), (c + g * 12, 35), (c + g * 10, 39), (c, 30)]), fill=hexc('e0ac3a'))
    d.rounded_rectangle([(c - 6) * S, 16 * S, (c + 6) * S, 29 * S], 4 * S, fill=hexc('ffdb7d')); l = l.resize((lw, lh), Image.LANCZOS)
    b.save(out / 'gift_box.png'); l.save(out / 'gift_lid.png'); return b, l


def words(vals, per=24): return ',\n'.join(','.join(vals[i:i + per]) for i in range(0, len(vals), per))
def picture(name, img, alpha):
    rng = random.Random(3); v = []; a = []
    for p in img.getdata():
        n = rng.random() - 0.5; r, g, b = (min(255, max(0, c + n * q)) for c, q in zip(p[:3], (7, 3.5, 7))); v.append(str((int(r) >> 3) << 11 | (int(g) >> 2) << 5 | int(b) >> 3)); a.append(str(p[3]) if alpha else '')
    s = f'static const uint16_t {name}_px[] = {{{words(v)}}};\n'
    if alpha: s += f'static const uint8_t {name}_a[] = {{{words(a, 40)}}};\n'
    return s + f'const Picture {name} = {{{img.width}, {img.height}, {name}_px, {name + "_a" if alpha else "nullptr"}}};\n'


LATIN = list(range(0x20, 0x7F)) + list(range(0xA0, 0x180)) + [0x2013, 0x2019, 0x2212, 0x2022, 0x2026]
def font(name, path, size, cps, weight=None):
    f = ImageFont.truetype(str(path), size)
    if weight: f.set_variation_by_axes([weight])
    asc, desc = f.getmetrics(); data, gl = [], []
    for cp in sorted(set(cps)):
        ch = chr(cp); x0, y0, x1, y1 = f.getbbox(ch); w, h = max(0, x1 - x0), max(0, y1 - y0); off = len(data)
        if w and h:
            im = Image.new('L', (w, h)); ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255); px = [min(15, (p + 8) // 17) for p in im.getdata()]
            px += [0] * (len(px) % 2); data += [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
        gl.append(f'{{{cp},{off},{w},{h},{x0},{y0},{round(f.getlength(ch) * 16)}}}')
    return f'static const uint8_t {name}_d[] = {{{words([str(b) for b in data], 40)}}};\nstatic const Glyph {name}_g[] = {{{words(gl, 8)}}};\nconst Font {name} = {{{asc + desc}, {len(gl)}, {name}_g, {name}_d}};\n'


pics = [(f'scene_{k}', scene(k), False) for k in ('xmas', 'night', 'day')]; b, l = gift(); pics += [('gift_box', b, True), ('gift_lid', l, True)]
if '--firmware' in sys.argv:
    note = '// Generated by assets/make_art.py, do not edit by hand.\n#include "ui.h"\n'
    (fw / 'art.cpp').write_text(note + ''.join(picture(*p) for p in pics))
    css = (FONT_DIR / 'mdi.css').read_text(); cp = lambda n: int(re.search(r'\.mdi-' + n + r'::before\s*{\s*content:\s*"\\([0-9A-F]+)"', css).group(1), 16)
    icons = dict(SOLAR='solar-power-variant', PLUG='power-plug', ENGINE='engine', BATTERY='battery-high', THERMO='thermometer', DROP='water-percent', WIFI='wifi', NOWIFI='wifi-off', PHONE='cellphone', WARN='alert', BOLT='lightning-bolt', CLOCK='clock-outline', HOME='home-outline', SHORE='power-plug-outline')
    pts = {k: cp(v) for k, v in icons.items()}; mt, md = FONT_DIR / 'Montserrat.ttf', FONT_DIR / 'mdi.ttf'
    digits = [ord(c) for c in '0123456789-.:%°'] + [0x2212]
    (fw / 'fonts.cpp').write_text(note + '// Montserrat (SIL Open Font License), Material Design Icons (Apache 2.0)\n' + font('f13', mt, 13, LATIN, 500) + font('f16', mt, 16, LATIN, 600) + font('f22', mt, 22, LATIN, 600) + font('f30', mt, 30, digits + LATIN[:95], 600) + font('f54', mt, 54, digits, 600) + font('i20', md, 20, pts.values()) + font('i28', md, 28, pts.values()))
    (fw / 'icons.h').write_text('// Generated by assets/make_art.py: Material Design Icons (Apache 2.0)\n#pragma once\n' + ''.join('#define IC_%s "%s"\n' % (k, ''.join('\\x%02X' % c for c in chr(v).encode())) for k, v in pts.items()))
