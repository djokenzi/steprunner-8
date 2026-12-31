#!/usr/bin/env python3
"""v2.10.0: icon 5 (eight steps in a circle) in many colours, for the owner to choose from. colours.py <out dir>"""
import os, sys
from PIL import Image, ImageDraw
from icons import S, canvas, circ, cell, F, INK
h = lambda c: tuple(int(c[i:i + 2], 16) for i in (0, 2, 4)); W_ = "ffffff"
# name: ground (one colour or top, bottom), lit step(s), unlit step, ring
V = [("Violet", "a684f0", W_, "684eb0"), ("Orange", "f0803c", W_, "a94f1c"), ("Teal", "2bb5a4", W_, "17776c"), ("Blue", "3f8cf0", W_, "2459a8"), ("Red", "e8504a", W_, "9c2c2a"), ("Pink", "ee5f9c", W_, "a5345f"),
     ("Green", "46b85a", W_, "277638"), ("Yellow", "f5c22e", "1b1c1f", "c2931a"), ("Lime", "b4dc3c", "1b1c1f", "83a622"), ("Sky", "62c8f0", "10324a", "3b98c0"), ("Coral", "ff8a73", "3a1414", "cf5e4a"), ("Mint", "8fe3c0", "123c2e", "5cb793"),
     ("White, orange", "f1efea", "f0803c", "cfccc4"), ("White, violet", "f1efea", "7c55dc", "cfccc4"), ("White, black", "f1efea", "1b1c1f", "cfccc4"), ("Dark, orange", "1b1c1f", "f0803c", "41444c", "f0803c"), ("Dark, violet", "1b1c1f", "a684f0", "41444c", "a684f0"), ("Dark, teal", "1b1c1f", "35d0ba", "41444c", "35d0ba"),
     ("Sunset", ("ffb03a", "ee3f6e"), W_, "00000048"), ("Dusk", ("ee5f9c", "5a45d8"), W_, "00000048"), ("Ocean", ("3fd6c4", "2b5fd0"), W_, "00000048"), ("Ember", ("f5a030", "c02c20"), "ffe9a8", "00000050"), ("Night", ("4a3f9e", "16182e"), "ffd257", "ffffff30"), ("Forest", ("8fcf4a", "12695a"), W_, "00000048"),
     ("Dark, mixed", "1b1c1f", ("f0803c", "a684f0", "35d0ba"), "41444c", "5a5d68"), ("White, mixed", "f1efea", ("f0803c", "7c55dc", "17a896"), "cfccc4"), ("Violet, yellow", "8a63e6", "ffd84a", "573aa6"), ("Violet, orange", "4b3290", "ff9a4d", "7356c4"), ("Orange, black", "f0803c", "1b1c1f", "c25a1e"), ("Navy, mint", "1f2f55", "7df0c8", "3c5088")]
def icon(v):
    im, d = canvas(); g = v[1]
    if isinstance(g, tuple):
        a, b = h(g[0]), h(g[1]); l = Image.new("RGBA", (1, 64 * S)); [l.putpixel((0, y), tuple(round(p + (q - p) * y / (64 * S - 1)) for p, q in zip(a, b)) + (255,)) for y in range(64 * S)]
        m = Image.new("L", im.size, 0); circ(ImageDraw.Draw(m), 31.5, 255); im.paste(l.resize(im.size), (0, 0), m)
    else: circ(d, 31.5, h(g) + (255,), h(v[4]) + (255,) if len(v) > 4 else None, 2.5)
    lit = v[2] if isinstance(v[2], tuple) else (v[2],) * 3; off = h(v[3][:6]) + (int(v[3][6:], 16) if len(v[3]) > 6 else 255,); o = Image.new("RGBA", im.size, (0, 0, 0, 0)); e = ImageDraw.Draw(o)
    for k in range(8): cell(e, 11 + k % 4 * 11, 21.5 + k // 4 * 11, 9, 9, h(lit[(0, 3, 5).index(k)]) + (255,) if k in (0, 3, 5) else off, 2)
    im.alpha_composite(o); return im
if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); n = 6; cw, ch = 214, 236; rows = -(-len(V) // n); sh = Image.new("RGB", (20 + n * cw, 20 + rows * ch), (24, 25, 28)); d = ImageDraw.Draw(sh)
    for k, v in enumerate(V):
        big = icon(v); im = big.resize((64, 64), Image.LANCZOS); im.save(os.path.join(out, "colour-%02d.png" % (k + 1))); x, y = 20 + k % n * cw, 20 + k // n * ch
        d.rounded_rectangle([x, y, x + cw - 14, y + ch - 14], 10, fill=(40, 42, 47)); d.text((x + 12, y + 8), str(k + 1), font=F("inter-700.ttf", 24), fill=INK); d.text((x + cw - 26, y + 14), v[0], font=F("inter-500.ttf", 13), fill=(170, 172, 180), anchor="ra")
        b = big.resize((92, 92), Image.LANCZOS); sh.paste(b, (x + 100 - 46, y + 40), b); d.rounded_rectangle([x + 3, y + 144, x + 197, y + 214], 6, fill=(74, 76, 80)); sh.paste(im, (x + 100 - 32, y + 147), im)
    sh.save(os.path.join(out, "StepRunner-8-icon-colours.png"))
