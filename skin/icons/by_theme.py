#!/usr/bin/env python3
"""v2.10.0: icon 5 in the colours of each theme, three ways: A the accent as ground, B the theme's own ground with a ring, C as B with the three mode
colours. by_theme.py <out dir>"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "themes"))
from PIL import Image, ImageDraw
import themes as T
from icons import F, INK
from colours import icon
hx = lambda c: "%02x%02x%02x" % tuple(int(v) for v in c[:3])
ORDER = ["Nightlight", "Harbour", "Ember", "Carbon", "Daylight", "Frost", "Paper", "Blossom", "Hairline", "Afterhours", "Rack", "Walnut", "Glass"]
def three(name):
    s = T.Theme(name); a = s.a; lit = (255, 255, 255) if T.lum(a) < .62 else (27, 28, 31); g = s.panel; off = T.mix(g, s.ink, .2)
    if max(a) - min(a) < 40 and T.lum(a) > .5: pass
    ring = hx(a)
    return [(name, hx(a), hx(lit), hx(T.mix(a, (0, 0, 0) if T.lum(a) > .12 else (255, 255, 255), .34))), (name, hx(g), hx(a), hx(off), ring), (name, hx(g), (hx(s.a), hx(s.t), hx(s.e)), hx(off), hx(T.mix(g, s.ink, .45)))]
if __name__ == "__main__":
    out = sys.argv[1]; os.makedirs(out, exist_ok=True); N = [n for n in ORDER if n in T.THEMES]; print(N, [n for n in T.THEMES if n not in N])
    n = 3; cw, ch = 420, 236; rows = -(-len(N) // n); sh = Image.new("RGB", (20 + n * cw, 20 + rows * ch), (24, 25, 28)); d = ImageDraw.Draw(sh)
    for k, name in enumerate(N):
        x, y = 20 + k % n * cw, 20 + k // n * ch; d.rounded_rectangle([x, y, x + cw - 14, y + ch - 14], 10, fill=(40, 42, 47)); d.text((x + 14, y + 10), name, font=F("inter-700.ttf", 20), fill=INK)
        for q, v in enumerate(three(name)):
            big = icon(v); im = big.resize((64, 64), Image.LANCZOS); im.save(os.path.join(out, "%s-%s.png" % (name, "ABC"[q]))); cx = x + 72 + q * 131; d.text((cx - 54, y + 46), "ABC"[q], font=F("inter-700.ttf", 16), fill=(170, 172, 180))
            b = big.resize((84, 84), Image.LANCZOS); sh.paste(b, (cx - 42, y + 44), b); d.rounded_rectangle([cx - 60, y + 140, cx + 60, y + 210], 6, fill=(74, 76, 80)); sh.paste(im, (cx - 32, y + 143), im)
    sh.save(os.path.join(out, "StepRunner-8-icons-by-theme.png"))
