#!/usr/bin/env python3
"""v2.10.0: suggestions for the picture on the MPC's TRACK EDIT button (browser_images/trackedit.png; the button is 194 x 70, the picture is not
scaled). icons.py <out dir> draws each one and a sheet."""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__)); F = lambda n, z: ImageFont.truetype(os.path.join(HERE, "..", "themes", "fonts", n), int(z))
S = 8; OR, VI, TE, INK, DK, OFF, LINE = (242, 131, 60), (166, 132, 240), (62, 192, 160), (241, 239, 233), (27, 28, 32), (62, 64, 74), (92, 95, 108)
def canvas(w=64, h=64): im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0)); return im, ImageDraw.Draw(im)
def circ(d, r, fill, line=None, lw=0, c=(32, 32)): d.ellipse([(c[0] - r) * S, (c[1] - r) * S, (c[0] + r) * S, (c[1] + r) * S], fill=fill, outline=line, width=int(lw * S))
def cell(d, x, y, w, h, col, r=2): d.rounded_rectangle([x * S, y * S, (x + w) * S, (y + h) * S], r * S, fill=col)
def word(d, x, y, t, z, col, f="inter-700.ttf"): d.text((x * S, y * S), t, font=F(f, z * S), fill=col, anchor="mm")
def arrow(d, x, y, L, w, col):
    q = [(x - L / 2, y), (x + L / 2, y)]; h = L * .36
    for a, b in ((q[0], q[1]), ((x + L / 2 - h, y - h), q[1]), ((x + L / 2 - h, y + h), q[1])):
        d.line([a[0] * S, a[1] * S, b[0] * S, b[1] * S], fill=col, width=int(w * S))
        for p in (a, b): d.ellipse([(p[0] - w / 2) * S, (p[1] - w / 2) * S, (p[0] + w / 2) * S, (p[1] + w / 2) * S], fill=col)
def clip(im, r=31.5): m = Image.new("L", im.size, 0); circ(ImageDraw.Draw(m), r, 255); o = Image.new("RGBA", im.size, (0, 0, 0, 0)); o.paste(im, (0, 0), Image.composite(im.getchannel("A"), Image.new("L", im.size, 0), m)); return o
def i1():
    im, d = canvas(); circ(d, 31.5, OR); word(d, 32, 32.5, "SR-8", 21.5, DK); return im
def i2():
    im, d = canvas(); circ(d, 31.5, DK, OR, 3); word(d, 32, 26.5, "SR-8", 18, INK)
    for k in range(4): cell(d, 14.5 + k * 9, 39.5, 7.5, 7.5, OR if k in (0, 3) else OFF, 1.6)
    return im
def i3():
    im, d = canvas(); circ(d, 31.5, (44, 46, 54)); 
    for r, (pat, col) in enumerate(((0b10010, OR), (0b01001, VI), (0b10101, TE), (0b01100, OR), (0b10010, VI))):
        for k in range(5): cell(d, 2.6 + k * 12, 2.6 + r * 12, 10.6, 10.6, col if pat >> (4 - k) & 1 else (66, 69, 80), 2.4)
    im = clip(im); g = Image.new("RGBA", im.size, (0, 0, 0, 0)); arrow(ImageDraw.Draw(g), 32, 32, 27, 9, (0, 0, 0, 230)); g = g.filter(ImageFilter.GaussianBlur(2.2 * S)); im.alpha_composite(clip(g)); arrow(ImageDraw.Draw(im), 32, 32, 25, 5, (255, 255, 255)); return im
def i4():
    im, d = canvas(); circ(d, 31.5, DK)
    for k in range(8): d.arc([1.5 * S, 1.5 * S, 62.5 * S, 62.5 * S], -90 + k * 45 + 4.5, -90 + k * 45 + 40.5, fill=OR if k in (0, 3, 6) else INK if k == 1 else OFF, width=8 * S)
    word(d, 32, 32.3, "8", 33, INK); return im
def i5():
    im, d = canvas(); circ(d, 31.5, VI)
    for k in range(8): cell(d, 11 + k % 4 * 11, 21.5 + k // 4 * 11, 9, 9, (255, 255, 255) if k in (0, 3, 5) else (104, 78, 176), 2)
    return im
def i6():
    im, d = canvas(); circ(d, 31.5, INK); word(d, 32, 27, "SR", 23, DK); cell(d, 15, 39.5, 34, 13, OR, 3); word(d, 32, 46.2, "8", 13.5, DK); return im
def i7():
    im, d = canvas(150, 56); d.rounded_rectangle([0, 0, 150 * S - 1, 56 * S - 1], 12 * S, fill=DK, outline=OR, width=2 * S); word(d, 75, 22, "SR-8", 25, INK)
    for k in range(8): cell(d, 21.5 + k * 13.6, 38.5, 11.6, 8, OR if k in (0, 3, 6) else OFF, 2)
    return im
def i8():
    im, d = canvas(150, 56); d.rounded_rectangle([0, 0, 150 * S - 1, 56 * S - 1], 12 * S, fill=OR); word(d, 58, 28.5, "SR-8", 33, DK); arrow(d, 122, 28, 21, 5, DK); return im
if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); A = []
    for k, f in enumerate((i1, i2, i3, i4, i5, i6, i7, i8)): im = f(); im = im.resize((im.width // S, im.height // S), Image.LANCZOS); im.save(os.path.join(out, "icon-%d.png" % (k + 1))); A.append((f(), im))
    W, H = 1240, 720; sh = Image.new("RGB", (W, H), (24, 25, 28)); d = ImageDraw.Draw(sh)
    for k, (big, im) in enumerate(A):
        x, y = 20 + k % 4 * 305, 20 + k // 4 * 345; d.rounded_rectangle([x, y, x + 290, y + 330], 12, fill=(40, 42, 47)); d.text((x + 16, y + 12), str(k + 1), font=F("inter-700.ttf", 26), fill=INK)
        z = 144 / big.height if big.width == big.height else 230 / big.width; b = big.resize((round(big.width * z), round(big.height * z)), Image.LANCZOS); sh.paste(b, (x + 145 - b.width // 2, y + 105 - b.height // 2), b)
        d.rounded_rectangle([x + 48, y + 205, x + 48 + 194, y + 275], 6, fill=(74, 76, 80)); sh.paste(im, (x + 145 - im.width // 2, y + 240 - im.height // 2), im); d.text((x + 145, y + 300), "real size, on the button", font=F("inter-500.ttf", 14), fill=(160, 162, 170), anchor="mm")
    sh.save(os.path.join(out, "StepRunner-8-icons.png"))
