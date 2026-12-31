#!/usr/bin/env python3
"""Other looks for the same screen. Every theme redraws all of the skin's pictures (through gen_cell_imgs.py, whose drawing
functions are replaced here), the knobs, the panels and the page background, and maps the layout's colours. Positions and sizes
come from ../layout.conf untouched, so the one layout serves every skin.
Usage: themes.py [--knob-names] <mpc-vst-plugins checkout> <output folder> [theme ...]
--knob-names: the knobs' names as pictures in the theme's own font. The MPC draws a knob's live name label in its own font only, so
that label is replaced by a picture of the parameter's name. Values stay live text."""
import base64, json, math, os, re, shutil, subprocess, sys
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); SKIN = os.path.dirname(HERE); SS = 3
def rgb(h): return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))
def hx(c): return "%02x%02x%02x" % tuple(int(max(0, min(255, v))) for v in c[:3])
def mix(a, b, t): return tuple(int(round(x + (y - x) * t)) for x, y in zip(a[:3], b[:3]))
W_, K_ = (255, 255, 255), (0, 0, 0)
def lum(c): return (0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]) / 255
def vgrad(w, h, stops):
    ys = np.linspace(0, 1, h); a = np.stack([np.interp(ys, [s[0] for s in stops], [s[1][k] for s in stops]) for k in range(3)], 1)
    return Image.fromarray(np.repeat(a[:, None, :], w, 1).round().astype(np.uint8), "RGB")
def mask(w, h, box, r): m = Image.new("L", (w, h), 0); ImageDraw.Draw(m).rounded_rectangle(box, radius=r, fill=255); return m
def paste(im, col, m, a=1.0): im.alpha_composite(Image.merge("RGBA", (*Image.new("RGB", im.size, col).split(), m.point(lambda v: int(v * a)))))

# ---- six themes. a: normal (was orange), e: STEP EDIT, t: TRACK EDIT, u: EUCLIDIAN, g: COMMIT / SCAN, c: clear / mute
THEMES = {
 "Hairline":   dict(kind="line",   font=("space-grotesk", 500, 700), bg="0e0f11", panel="0e0f11", line="2c2f34", ink="eceef0", dim="8a9099", lcd="0e0f11", a="f5a524", e="22c3d6", t="a78bfa", u="5fd068", g="35c48d", c="f0524f", grey="6d747e", off="15171a", offline="383c42", knob="ring", r=4),
 "Daylight":   dict(kind="flat",   font=("inter", 500, 700),         bg="eceae5", panel="f8f7f4", line="d2cec5", ink="24262b", dim="6d6a63", lcd="ffffff", a="d9601a", e="0b8494", t="7446c8", u="2f8a3c", g="1b8a5f", c="cc3636", grey="7c7a75", off="dcd8d0", offline="c3beb4", knob="disc", r=9),
 "Afterhours": dict(kind="glow",   font=("chakra-petch", 500, 700),  bg="0d0a1c", panel="15102b", line="352a63", ink="f0ebff", dim="9d92c9", lcd="0a0716", a="ff7a45", e="2fe0e8", t="c77dff", u="7df06b", g="2bd9a0", c="ff4d6d", grey="4a3f7c", off="1a1435", offline="3a2e6e", knob="neon", r=10),
 "Rack":       dict(kind="rubber", font=("barlow-condensed", 500, 700), bg="4a4d51", panel="3a3c40", line="222326", ink="f1f1ee", dim="b9bbbd", lcd="1c0f05", a="ff9a2e", e="35cfe0", t="b58cff", u="78dc5f", g="2fbf83", c="ff5147", grey="5d6064", off="26272a", offline="131416", knob="metal", r=6),
 "Walnut":     dict(kind="key",    font=("jost", 500, 700),          bg="e6dcc4", panel="ddd1b4", line="a3946f", ink="2b231a", dim="6b5b43", lcd="33251a", ro="ffb765", a="cf5a1e", e="1b7f86", t="7a4a8c", u="5c7f2a", g="3f7a4f", c="b5312a", grey="4a4238", off="f3ecd9", offline="a99b7a", knob="skirt", r=5),
 "Glass":      dict(kind="tube",   font=("share-tech-mono", 400, 400), bg="050a0b", panel="081112", line="173638", ink="9ff5ea", dim="6db5af", lcd="030708", a="5ff2dc", e="ffc65c", t="ff8f5a", u="a6f55f", g="5fe39a", c="ff5b4d", grey="4d918c", off="071213", offline="1b4745", knob="leds", r=3),
 # the Daylight family: light, then dark
 "Frost": dict(kind="flat", font=("inter", 500, 700), bg="e4eaf0", panel="f6f9fc", line="c8d2dc", ink="1b2632", dim="55626f", lcd="ffffff", a="1f5fd0", e="0a7a74", t="8a3fc0", u="3b7a1e", g="177a56", c="c8323f", grey="64707c", off="d2dbe4", offline="b2becb", knob="disc", r=9),
 "Paper": dict(kind="flat", font=("inter", 500, 700), bg="f1f1f1", panel="ffffff", line="d6d6d6", ink="111111", dim="636363", lcd="ffffff", a="222222", hot="ff8a3c", e="0067c0", t="7a3fd0", u="2b7a34", g="18785a", c="cc2f2f", grey="737373", off="dedede", offline="c2c2c2", knob="disc", r=9),
 "Blossom": dict(kind="flat", font=("inter", 500, 700), bg="f1e3e1", panel="fcf5f3", line="e0cac7", ink="33222a", dim="78606a", lcd="ffffff", a="b8306a", e="1c7587", t="6a4bbf", u="4a772c", g="2a7a5c", c="c23a17", grey="80686f", off="e6d3d0", offline="cfb5b2", knob="disc", r=9),
 "Nightlight": dict(kind="flat", font=("inter", 500, 700), bg="1b1c1f", panel="26282c", line="3a3d43", ink="f1efea", dim="a8a6a0", lcd="131416", a="f0803c", e="2bb5c4", t="a684f0", u="62c46c", g="3cbf8b", c="f06a62", grey="4d5057", off="35383e", offline="4c5058", knob="disc", r=9),
 "Harbour": dict(kind="flat", font=("inter", 500, 700), bg="0f1a2b", panel="17253a", line="2a3d58", ink="eaf1fa", dim="96a8c0", lcd="0a1320", a="5aa9ff", e="3fd0c0", t="c19bff", u="9ad45f", g="3fc492", c="ff7a78", grey="3e5270", off="22344e", offline="38516f", knob="disc", r=9),
 "Ember": dict(kind="flat", font=("inter", 500, 700), bg="221a18", panel="2e2421", line="46372f", ink="f7ece2", dim="b8a494", lcd="181110", a="ffb454", e="5cc4b5", t="d79be8", u="a6c95a", g="63bd8c", c="f2705c", grey="5d4c44", off="3d302b", offline="5a483f", knob="disc", r=9),
 "Carbon": dict(kind="flat", font=("inter", 500, 700), bg="000000", panel="101011", line="2b2b2d", ink="f5f5f5", dim="9b9b9f", lcd="000000", a="dedede", hot="ffa53a", e="4db8ff", t="b794ff", u="6fd07a", g="3fc492", c="ff6b66", grey="3d3d40", off="1f1f21", offline="3a3a3d", knob="disc", r=9),
}
import real, soft
THEMES.update({n: dict(v, kind="rubber", offline="000000", off=v["cap"], hexes=v) for n, v in {**real.REAL, **soft.SOFT}.items()})   # v2.19.0: themes with rendered materials
class Theme:
    def __init__(s, name):
        s.name = name; s.__dict__.update({k: rgb(v) if isinstance(v, str) and re.fullmatch("[0-9a-f]{6}", v) else v for k, v in THEMES[name].items()}); s.light = lum(s.bg) > .5
        s.f = [os.path.join(HERE, "fonts", "%s-%d.ttf" % (s.font[0], w)) for w in s.font[1:]]
    white = True    # white text on the red buttons of muted tracks (owner, v2.17.0); every other lit button has black text on its bright colour (owner, v2.19.0)
    def deep(s, col):   # the colour of a button with white text: as dark as it takes to read it
        def ratio(c): f = lambda v: v / 12.92 if v <= .03928 else ((v + .055) / 1.055) ** 2.4; return 1.05 / (sum(k * f(v / 255) for k, v in zip((.2126, .7152, .0722), c)) + .05)
        n = 0
        while s.white and tuple(col) != s.a and ratio(mix(col, K_, n)) < 3.6 and n < .5: n += .01
        return mix(col, K_, n) if n else col
    def on(s, col): return (20, 18, 16) if lum(col) > (.56 if s.light else .42) else (255, 255, 255)   # readable text on a lit colour
    def face(s, w, h, col, lit, press=False, inset=1.5, glow=True, fill=.30):
        """One control: col is its colour, lit whether it shines."""
        W, H = w * SS, h * SS; im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im); R = min(s.r * SS, H // 2); k = s.kind; i = int(inset * SS)
        box = [i, i, W - 1 - i, H - 1 - i]; m = mask(W, H, box, R)
        if k == "line":
            if lit: d.rounded_rectangle(box, R, fill=col + (255,))
            else: d.rounded_rectangle(box, R, fill=mix(s.bg, col, .22 if press else .07) + (255,), outline=(col if press else mix(s.bg, col, .75)) + (255,), width=int(1.4 * SS))
        elif k == "flat":
            sh = mask(W, H, [i, i + SS, W - 1 - i, H - 1], R).filter(ImageFilter.GaussianBlur(SS)); paste(im, (90, 80, 60) if s.light else K_, sh, .28 if s.light else .5)
            box[3] -= SS; d.rounded_rectangle(box, R, fill=(mix(col, K_, .12) if press else col) + (255,))
        elif k == "glow":
            if lit:
                if glow: paste(im, col, mask(W, H, [2 * i, 2 * i, W - 1 - 2 * i, H - 1 - 2 * i], R).filter(ImageFilter.GaussianBlur(3 * SS)), .9)
                g = vgrad(W, H, [(0, mix(col, W_, .35)), (.5, col), (1, mix(col, s.t if col != s.t else s.e, .35))]).convert("RGBA"); g.putalpha(mask(W, H, [2 * i, 2 * i, W - 1 - 2 * i, H - 1 - 2 * i], R)); im.alpha_composite(g)
            else:
                g = vgrad(W, H, [(0, mix(s.off, col, .34 if press else .20)), (1, mix(s.off, col, .10))]).convert("RGBA"); g.putalpha(m); im.alpha_composite(g); d = ImageDraw.Draw(im); d.rounded_rectangle(box, R, outline=mix(s.off, col, .62) + (255,), width=SS)
        elif k == "rubber":
            d.rounded_rectangle([0, 0, W - 1, H - 1], R + SS, fill=(18, 19, 20, 255)); d.line([R, H - 1, W - R, H - 1], fill=(104, 107, 111, 255), width=SS)   # the hole in the panel
            box = [2 * SS, 2 * SS, W - 1 - 2 * SS, H - 1 - 2 * SS]; m = mask(W, H, box, R); base = mix(col, K_, .08 if press else 0)
            g = vgrad(W, H, [(0, mix(base, W_, .16)), (.12, mix(base, W_, .04)), (.85, mix(base, K_, .10)), (1, mix(base, K_, .32))]).convert("RGBA"); g.putalpha(m); im.alpha_composite(g)
            if lit:   # a lamp behind the rubber
                yy, xx = np.mgrid[0:H, 0:W]; q = np.exp(-(((xx - W / 2) / (W * .42)) ** 2 + ((yy - H / 2) / (H * .48)) ** 2)); l = Image.fromarray((q * 255).astype(np.uint8), "L"); paste(im, mix(col, W_, .55), ImageChops.multiply(l, m), .75)
        elif k == "key":
            dep = 0 if press else 3 * SS; low = mix(col, K_, .42)
            d.rounded_rectangle([0, SS, W - 1, H - 1], R, fill=low + (255,)); top = [SS, SS + (2 * SS if press else 0), W - 1 - SS, H - 1 - SS - dep]
            g = vgrad(W, H, [(0, mix(col, W_, .30)), (.35, mix(col, W_, .08)), (1, mix(col, K_, .06))]).convert("RGBA"); g.putalpha(mask(W, H, top, R)); im.alpha_composite(g); d = ImageDraw.Draw(im); d.line([top[0] + R, top[1] + SS // 2, top[2] - R, top[1] + SS // 2], fill=mix(col, W_, .6) + (255,), width=max(1, SS // 2))
        else:   # tube: glowing segments behind black glass
            d.rounded_rectangle(box, R, fill=s.off + (255,)); c = col if lit or press else mix(s.off, col, .50)
            if lit:
                d.rounded_rectangle(box, R, fill=mix(s.off, col, fill) + (255,)); paste(im, col, ImageChops.subtract(mask(W, H, box, R), mask(W, H, [box[0] + 2 * SS, box[1] + 2 * SS, box[2] - 2 * SS, box[3] - 2 * SS], R)).filter(ImageFilter.GaussianBlur(2.2 * SS)), 1); d = ImageDraw.Draw(im)
            d.rounded_rectangle(box, R, outline=c + (255,), width=int((2 if lit else 1) * SS))
        return im
    def ink_for(s, col, lit):
        k = s.kind
        if k == "line": return s.on(col) if lit else mix(col, W_, .35)
        if k == "glow": return s.on(col) if lit else mix(col, W_, .72)
        if k == "tube": return mix(col, W_, .45) if lit else mix(col, W_, .30)
        return s.on(col)
    def write(s, im, text, ink, size, bold=True, dy=0.0, glow=None):
        d = ImageDraw.Draw(im); W, H = im.size; lines = text.split("\n"); size *= {"barlow-condensed": 1.18, "jost": 1.04, "inter": .90, "space-grotesk": .95, "share-tech-mono": 1.05}.get(s.font[0], 1)
        while True:
            f = ImageFont.truetype(s.f[1 if bold else 0], max(6, int(size * SS))); tr = (0.02 if s.font[0] in ("inter", "share-tech-mono") else 0.06) * size * SS
            wid = [sum(d.textlength(c, font=f) for c in l) + tr * max(len(l) - 1, 0) for l in lines]
            if max(wid) <= W - 8 * SS or size < 8: break
            size *= .94
        asc = f.getbbox("H")[3] - f.getbbox("H")[1]; lay = Image.new("RGBA", im.size, (0, 0, 0, 0)); e = ImageDraw.Draw(lay)
        for n, l in enumerate(lines):
            x = (W - wid[n]) / 2; y = H / 2 + dy * SS + (n - (len(lines) - 1) / 2) * size * 1.12 * SS + asc / 2
            for c in l: e.text((x, y), c, font=f, fill=ink + (255,), anchor="ls"); x += d.textlength(c, font=f) + tr
        if glow: paste(im, glow, lay.getchannel("A").filter(ImageFilter.GaussianBlur(1.6 * SS)), .8)
        im.alpha_composite(lay); return im
    def lit_glow(s, col): return col if s.kind == "tube" else None
    def small(s, im, w, h): return im.resize((w, h), Image.LANCZOS)
    @property
    def dy(s): return -1.5 if s.kind == "key" else 0.0
    # ---- the pictures (the same signatures as gen_cell_imgs.py)
    def btn(s, text, col, pressed, ink=None, BTN_W=132, BTN_H=39, size=15):
        neutral = tuple(col) in (s.grey, DIM); dimmed = tuple(col) in (DIM, (40, 70, 40)); col = s.u if tuple(col) == (40, 70, 40) else s.grey if tuple(col) == DIM else tuple(col)
        lit = not neutral and not dimmed; c = mix(col, s.panel, .62) if dimmed else col
        if s.kind in ("rubber", "key") and neutral and not dimmed: c = s.grey if s.kind == "key" else (62, 64, 68)
        im = s.face(BTN_W, BTN_H, c, lit, pressed, glow=BTN_H > 30); k = mix(s.dim, s.panel, .35) if dimmed else s.ink_for(c, lit)
        return s.small(s.write(im, text, k, size, dy=s.dy, glow=s.lit_glow(col) if lit else None) if text else im, BTN_W, BTN_H)
    def seg(s, on, text="STEP EDIT", BW=144):
        BH = 44; k = s.kind; nav = (s.ink if not s.light else s.ink); c = {"line": s.ink, "flat": s.ink, "glow": s.t, "rubber": (236, 234, 226), "key": (58, 48, 38), "tube": s.a}[k]
        off = {"line": s.grey, "flat": s.off, "glow": s.grey, "rubber": (48, 50, 53), "key": (240, 232, 212), "tube": s.grey}[k]
        im = s.face(BW, BH, c if on else off, on, inset=1.0); ink = s.ink_for(c, True) if on else ({"flat": s.ink, "key": s.ink, "rubber": (214, 214, 210)}.get(k) or s.ink_for(off, False))
        return s.small(s.write(im, text, ink, 14, dy=s.dy, glow=s.lit_glow(c) if on else None) if text else im, BW, BH)
    def segm(s, on, text, BW):   # T1-T8 of a muted track (owner, v2.17.0): white on red; the selected one red on white
        BH = 44
        if not on: return s.small(s.write(s.face(BW, BH, s.deep(s.c), True, inset=1.0), text, W_ if s.white else s.on(s.c), 14, dy=s.dy), BW, BH)
        if s.kind in ("glow", "tube"): return s.small(s.write(s.face(BW, BH, s.ink, True, inset=1.0, fill=.88), text, (185, 20, 24), 14, dy=s.dy), BW, BH)   # their lit colour is no ground for red
        im = s.seg(on, "", BW); f = im.getpixel((BW // 2, BH // 2))[:3]; r = (205, 35, 28) if lum(f) > .5 else (255, 118, 106) if isinstance(s, Real) else (255, 92, 82)
        return s.small(s.write(im.resize((BW * SS, BH * SS), Image.LANCZOS), text, r, 14, dy=s.dy), BW, BH)
    def cellface(s, W, H, col, on, bar=None, barlow=False):
        im = s.face(W, H, col if on else s.off, on, inset=2, fill=.72)
        if s.kind in ("line", "tube", "glow", "flat") and not on: ImageDraw.Draw(im).rounded_rectangle([2 * SS, 2 * SS, (W - 2) * SS - 1, (H - 2) * SS - 1 - (SS if s.kind == "flat" else 0)], s.r * SS, outline=s.offline + (255,), width=SS)
        if bar:
            y = H - 18 if barlow else 9; b = [11 * SS, y * SS, (W - 11) * SS, (y + 8) * SS]
            if s.kind in ("glow", "tube"): paste(im, bar, mask(*im.size, b, 4 * SS).filter(ImageFilter.GaussianBlur(3 * SS)), .9)
            ImageDraw.Draw(im).rounded_rectangle(b, 4 * SS, fill=bar + (255,))
        return im
    def cell(s, state):
        W, H = 68, 84; trig, play, sel, mode = state & 1, state & 2, state & 4, state >> 3; col = (s.a, s.e, s.t, s.u)[mode]
        c = s.hot if trig and play and not mode and hasattr(s, 'hot') else mix(col, W_, .62) if trig and play else col if trig else (mix(s.dim, W_, .25) if not s.light else mix(s.dim, W_, .30))
        im = s.cellface(W, H, c, bool(trig or play), None if not play else (mix(col, K_, .5) if trig else (255, 255, 255)))
        if sel: ImageDraw.Draw(im).rounded_rectangle([2 * SS, 2 * SS, (W - 2) * SS - 1, (H - 2) * SS - 1], max(s.r, 4) * SS, outline=(s.ink if s.kind in ("line", "tube") else s.c) + (255,), width=4 * SS)
        return s.small(im, W, H)
    def patcell(s, fill, bar, k, ink):
        st = PATSTATE[(tuple(fill), tuple(bar) if bar else None)]; col = {1: mix(s.a, s.panel if s.light else W_, .55), 2: s.a, 3: mix(s.a, s.panel if s.light else W_, .55), 4: mix(s.a, s.panel if s.light else W_, .55)}.get(st)
        im = s.cellface(68, 84, col or s.off, st > 0, {2: W_, 3: s.grey, 4: getattr(s, 'hot', s.a) if not s.light else mix(s.a, K_, .2)}.get(st), True)
        return s.small(s.write(im, str(k), (s.on(col) if s.kind == "tube" else s.ink_for(col, True)) if col else s.dim, 29, dy=-6), 68, 84)
    def pad(s, text, fill_on, on, name, size=22):
        k = s.kind; col = tuple(fill_on) if on else {"rubber": (44, 46, 49), "key": s.off, "flat": s.off, "line": s.grey}.get(k, s.grey)
        im = s.face(140, 64, col, on, inset=1.5); ink = s.ink_for(col, True) if on else {"flat": s.ink, "key": s.ink, "rubber": (206, 207, 205)}.get(k) or s.ink_for(col, False)
        s.small(s.write(im, text, ink, size * .92, dy=s.dy, glow=s.lit_glow(col) if on else None), 140, 64).save("images/%s.png" % name)
    def tile(s, state):
        W, H = 172, 72; on = state >= 2; k = s.kind
        if state == 0:
            im = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0)); ImageDraw.Draw(im).rounded_rectangle([2 * SS, 2 * SS, (W - 2) * SS, (H - 2) * SS], s.r * SS, fill=mix(s.panel, s.bg, .5) + (255,), outline=mix(s.panel, s.line, .6) + (255,), width=SS); return s.small(im, W, H)
        im = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(im); base = s.lcd   # the name on it is live text in the readout colour: keep the readout's ground
        d.rounded_rectangle([SS, SS, (W - 1) * SS - 1, (H - 1) * SS - 1], (s.r + 1) * SS, fill=(mix(base, s.a, .22 if lum(base) < .5 else .14) if on else base) + (255,), outline=(s.a if on else s.offline) + (255,), width=(3 if on else 1) * SS)
        if on:
            c = s.face(58, 24, s.a, True, glow=False); s.write(c, ("PAN" if state == 10 else "CC %d" % (state - 1)), s.ink_for(s.a, True), 14, dy=s.dy); im.alpha_composite(c, ((W - 66) * SS, (H - 32) * SS))
        return s.small(im, W, H)
    def panel_img(s, w, h):
        im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(im); b = [0, 0, w * SS - 1, h * SS - 1]; d.rounded_rectangle(b, s.r * SS, fill=s.panel + (255,), outline=s.line + (255,), width=SS)
        if s.kind in ("rubber", "key"): d.line([s.r * SS, h * SS - 1, (w - s.r) * SS, h * SS - 1], fill=mix(s.bg, W_, .35) + (255,), width=SS)
        return s.small(im, w, h)
    def row_img(s):   # v2.9.0: behind the lane the next link goes to
        W, H = 440, 46; im = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))
        ImageDraw.Draw(im).rounded_rectangle([SS, SS, (W - 1) * SS - 1, (H - 1) * SS - 1], (s.r + 1) * SS, fill=s.a + (36,), outline=s.a + (255,), width=3 * SS); return s.small(im, W, H)
    def knobs(s, path):
        N, D, R = 128, 78, 34; Z = 4; S = D * Z; c = S / 2; k = s.knob; out = Image.new("RGBA", (D, D * N), (0, 0, 0, 0)); st = Image.new("RGBA", (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(st)
        def disc(dd, r, **a): dd.ellipse([c - r * Z, c - r * Z, c + r * Z, c + r * Z], **a)
        def shadow(r, a, off=2): m = Image.new("L", (S, S), 0); ImageDraw.Draw(m).ellipse([c - r * Z, c - (r - off) * Z, c + r * Z, c + (r + off) * Z], fill=255); paste(st, K_, m.filter(ImageFilter.GaussianBlur(2.2 * Z)), a)
        def ticks(col, r0, r1, n=11, w=1.3):
            for q in range(n): t = math.radians(-135 + 270 * q / (n - 1)); d.line([c + math.sin(t) * r0 * Z, c - math.cos(t) * r0 * Z, c + math.sin(t) * r1 * Z, c - math.cos(t) * r1 * Z], fill=col + (255,), width=int(w * Z))
        if k == "disc": shadow(26, .30); d = ImageDraw.Draw(st); disc(d, 26, fill=(W_ if s.light else mix(s.panel, W_, .20)) + (255,), outline=(mix(s.line, W_, .1) if s.light else mix(s.panel, W_, .32)) + (255,), width=Z)
        if k == "neon": disc(d, 24, fill=s.off + (255,), outline=s.offline + (255,), width=Z)
        if k == "metal":
            ticks((205, 207, 209), 34, 38); shadow(28, .6, 3); d = ImageDraw.Draw(st); disc(d, 29, fill=(20, 21, 22, 255))
            for q in range(40): t = math.radians(q * 9); x, y = c + math.sin(t) * 28.6 * Z, c - math.cos(t) * 28.6 * Z; d.ellipse([x - 1.5 * Z, y - 1.5 * Z, x + 1.5 * Z, y + 1.5 * Z], fill=(34, 35, 37, 255))
            yy, xx = np.mgrid[0:S, 0:S]; an = np.arctan2(yy - c, xx - c); v = 172 + 42 * np.cos(2 * an - 1.1) + 14 * np.cos(5 * an + .4); cap = Image.fromarray(np.clip(np.stack([v, v * 1.0, v * 1.01], 2), 0, 255).astype(np.uint8), "RGB").convert("RGBA"); cm = Image.new("L", (S, S), 0); ImageDraw.Draw(cm).ellipse([c - 21 * Z, c - 21 * Z, c + 21 * Z, c + 21 * Z], fill=255); cap.putalpha(cm); st.alpha_composite(cap); d = ImageDraw.Draw(st); disc(d, 21, outline=(70, 72, 75, 255), width=Z)
        if k == "skirt":
            ticks(s.ink, 34, 38); shadow(30, .42, 3); d = ImageDraw.Draw(st); disc(d, 31, fill=(26, 22, 19, 255), outline=(12, 10, 8, 255), width=Z); disc(d, 21.5, fill=(48, 41, 35, 255)); g = Image.new("L", (S, S), 0); ImageDraw.Draw(g).ellipse([c - 17 * Z, c - 19 * Z, c + 9 * Z, c + 2 * Z], fill=120); paste(st, (150, 134, 116), g.filter(ImageFilter.GaussianBlur(5 * Z)), .5)
        for n in range(N):
            f = st.copy(); d = ImageDraw.Draw(f); p = n / (N - 1); ang = -135 + 270 * p; t = math.radians(ang); sx, cy = math.sin(t), -math.cos(t)
            def arc(r, w, col, a0=-135, a1=ang): d.arc([c - r * Z, c - r * Z, c + r * Z, c + r * Z], a0 - 90, a1 - 90 + .01, fill=col + (255,), width=int(w * Z))
            def ray(r0, r1, w, col): d.line([c + sx * r0 * Z, c + cy * r0 * Z, c + sx * r1 * Z, c + cy * r1 * Z], fill=col + (255,), width=int(w * Z))
            def dot(r, q, col): x, y = c + sx * r * Z, c + cy * r * Z; d.ellipse([x - q * Z, y - q * Z, x + q * Z, y + q * Z], fill=col + (255,))
            if k == "ring": arc(32, 1.4, s.offline, -135, 135); arc(32, 3.2, s.a); ray(13, 27, 2, s.ink)
            elif k == "disc": arc(34, 4, s.line if s.light else s.offline, -135, 135); arc(34, 4, s.a); ray(12, 21, 3.4, s.ink)
            elif k == "neon":
                arc(33, 4, s.offline, -135, 135); g = Image.new("RGBA", (S, S), (0, 0, 0, 0)); e = ImageDraw.Draw(g)
                for q in range(int(p * 60)): a0 = -135 + q * 4.5; e.arc([c - 33 * Z, c - 33 * Z, c + 33 * Z, c + 33 * Z], a0 - 90, a0 - 90 + 5, fill=mix(s.t, s.a, q / 59) + (255,), width=4 * Z)
                b = g.filter(ImageFilter.GaussianBlur(2.4 * Z)); f.alpha_composite(b); f.alpha_composite(g); d = ImageDraw.Draw(f); dot(17, 3.2, mix(s.t, s.a, p))
            elif k == "metal": ray(8, 20, 3, (24, 25, 27)); ray(23, 28, 2.6, s.a)
            elif k == "skirt": ray(5, 20, 3.2, (244, 236, 216)); ray(23, 30, 2.4, (244, 236, 216))
            elif k == "leds":
                g = Image.new("RGBA", (S, S), (0, 0, 0, 0)); e = ImageDraw.Draw(g)
                for q in range(25): a = math.radians(-135 + 270 * q / 24); on = q / 24 <= p + .001; x0, y0, x1, y1 = c + math.sin(a) * 27 * Z, c - math.cos(a) * 27 * Z, c + math.sin(a) * 35 * Z, c - math.cos(a) * 35 * Z; (e if on else d).line([x0, y0, x1, y1], fill=(s.a if on else s.offline) + (255,), width=int(2.6 * Z))
                f.alpha_composite(g.filter(ImageFilter.GaussianBlur(1.8 * Z))); f.alpha_composite(g); d = ImageDraw.Draw(f); dot(17, 3, mix(s.a, W_, .4)); d.ellipse([c - 22 * Z, c - 22 * Z, c + 22 * Z, c + 22 * Z], outline=s.offline + (255,), width=Z)
            out.paste(f.resize((D, D), Image.LANCZOS), (0, n * D))
        out.save(path)
    def background(s, path):
        W, H = 1280, 628; r = np.random.default_rng(8); a = np.ones((H, W, 3)) * np.array(s.bg, float)
        if s.kind == "glow":
            yy, xx = np.mgrid[0:H, 0:W]
            for x, y, q, col, k in ((160, 60, 420, (110, 40, 170), .42), (1150, 560, 460, (170, 50, 90), .34), (700, 330, 520, (30, 60, 150), .25)):
                g = np.exp(-(((xx - x) / q) ** 2 + ((yy - y) / (q * .75)) ** 2))[..., None] * k; a = a * (1 - g) + np.array(col, float) * g
            a += r.normal(0, .8, (H, W, 1))
        if s.kind == "rubber":   # brushed metal
            n = r.normal(0, 1, (H, W + 240)); cs = np.cumsum(n, 1); n = (cs[:, 240:] - cs[:, :-240]) / 15.5; a += n[..., None] * 3.0 + np.linspace(9, -9, H)[:, None, None]
        if s.kind == "key": a += r.normal(0, 1.6, (H, W, 1)) + np.linspace(3, -4, H)[:, None, None]
        im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGB").convert("RGBA"); d = ImageDraw.Draw(im)
        if s.kind == "key":   # wooden cheeks
            for x0 in (0, W - 18):
                yy, xx = np.mgrid[0:H, 0:18]; g = np.sin(xx * .9 + 2.2 * np.sin(yy / 61 + x0) + yy / 190.) + .5 * np.sin(xx * 2.1 + yy / 37 + 1.7 * np.sin(yy / 23.)); w = np.array((104, 62, 34), float) + g[..., None] * np.array((15, 10, 6)) + r.normal(0, 2, (H, 18, 1)); im.paste(Image.fromarray(np.clip(w, 0, 255).astype(np.uint8), "RGB"), (x0, 0))
            d.line([18, 0, 18, H], fill=(70, 50, 32, 255), width=2); d.line([W - 19, 0, W - 19, H], fill=(70, 50, 32, 255), width=2)
        if s.kind == "rubber":
            for x, y, q in ((12, 14, 20), (W - 12, 14, 70), (12, H - 14, 130), (W - 12, H - 14, 45)):
                d.ellipse([x - 8, y - 8, x + 8, y + 8], fill=(150, 152, 155, 255), outline=(34, 35, 37, 255), width=1); t = math.radians(q); d.line([x - 6 * math.cos(t), y - 6 * math.sin(t), x + 6 * math.cos(t), y + 6 * math.sin(t)], fill=(40, 41, 44, 255), width=2)
        im.convert("RGB").save(path)
class Real(Theme):
    """Buttons, knobs and backgrounds from real.py; the panels are part of the background, one picture per screen."""
    def __init__(s, name): super().__init__(name); s.light = lum(s.panel) > .5; s.offline = mix(s.cap, K_, .45)
    def on(s, col): return (20, 18, 16) if lum(col) > .42 else W_
    def face(s, w, h, col, lit, press=False, inset=1.5, glow=True, fill=.3): return real.cap(w, h, col, lit, press, s.style, s.r, SS, max(0, inset - 1))
    def btn(s, text, col, pressed, ink=None, BTN_W=132, BTN_H=39, size=15):
        dimmed = tuple(col) in (DIM, (40, 70, 40)); neutral = tuple(col) in (s.grey, DIM); base = s.u if tuple(col) == (40, 70, 40) else s.cap if neutral else tuple(col); c = mix(base, s.panel, .62) if dimmed else base
        im = s.face(BTN_W, BTN_H, c, not neutral and not dimmed, pressed); k = mix(s.dim, s.panel, .35) if dimmed else s.on(c)
        return s.small(s.write(im, text, k, size) if text else im, BTN_W, BTN_H)
    def seg(s, on, text="STEP EDIT", BW=144):
        c = tuple(getattr(s, "seg_")) if on else s.cap; im = s.face(BW, 44, c, on, inset=1.0); return s.small(s.write(im, text, s.on(c), 14) if text else im, BW, 44)
    def patcell(s, fill, bar, k, ink):
        st = PATSTATE[(tuple(fill), tuple(bar) if bar else None)]; pale = mix(s.a, W_, .55); col = {0: s.cap, 2: s.a}.get(st, pale); im = s.cellface(68, 84, col, st > 0, {2: W_, 3: s.grey if lum(s.grey) < .5 else (100, 98, 94), 4: s.a}.get(st), True)
        return s.small(s.write(im, str(k), s.on(col) if st else mix(s.on(col), col, .38), 29, dy=-6), 68, 84)
    def pad(s, text, fill_on, on, name, size=22): c = tuple(fill_on) if on else s.cap; s.small(s.write(s.face(140, 64, c, on), text, s.on(c), size * .92), 140, 64).save("images/%s.png" % name)
    def tile(s, state):
        if state: return super().tile(state)
        W, H = 172, 72; im = Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0)); ImageDraw.Draw(im).rounded_rectangle([2 * SS, 2 * SS, (W - 2) * SS, (H - 2) * SS], s.r * SS, fill=mix(s.panel, K_, .18) + (255,), outline=mix(s.panel, K_, .5) + (255,), width=SS); return s.small(im, W, H)
    def panel_img(s, w, h): return Image.new("RGBA", (w, h), (0, 0, 0, 0))
    def knobs(s, path): real.knobs(s, path)
    def background(s, path):
        b = real.BASES[s.name](real.H * real.Z, real.W * real.Z, 11)
        for tab in real.PANELS: real.scene(s, tab, b).save(path.replace(".png", "_%s.png" % tab))
class Soft(Real):
    """Aurora, ethereal, vaporwave, organic (soft.py): glass panels, buttons one can see through"""
    def face(s, w, h, col, lit, press=False, inset=1.5, glow=True, fill=.3): return soft.face(s, w, h, col, not lit and tuple(col) == tuple(s.cap), press, SS)
    def on(s, col): return (20, 18, 16) if lum(col) > (.55 if s.light else .42) else W_
    def cellface(s, W, H, col, on, bar=None, barlow=False):
        im = s.face(W, H, col if on else s.cap, on)
        if bar: y = H - 18 if barlow else 9; ImageDraw.Draw(im).rounded_rectangle([14 * SS, y * SS, (W - 14) * SS, (y + 6) * SS], 3 * SS, fill=bar + (255,))
        return im
    def tile(s, state):
        if state: return Theme.tile(s, state)
        W, H = 172, 72; return s.small(soft.face(s, W, H, mix(s.panel, s.cap, .6), False, False, SS), W, H)
    def knobs(s, path): soft.knobs(s, path)
    def background(s, path):
        b = soft.BASES[s.name](soft.H * soft.Z, soft.W * soft.Z)
        for tab in soft.GLASS: soft.scene(s, tab, b).save(path.replace(".png", "_%s.png" % tab))
def make(name): return (Soft if name in soft.SOFT else Real if name in real.REAL else Theme)(name)
DIM = (52, 52, 52); O = dict(OFF=(38, 38, 38), TRIG=(240, 160, 32), PLAY_TRIG=(255, 236, 170))
PATSTATE = {}

def images(s, work, mv):
    """gen_cell_imgs.py with this theme's colours and drawing functions, in work/images"""
    src = open(os.path.join(SKIN, "gen_cell_imgs.py")).read()
    def sub(a, b, n=None):
        nonlocal src
        assert (src.count(a) > 0 if n is None else src.count(a) == n), a; src = src.replace(a, b)
    src = re.sub(r"def (cell|seg|btn|pad|patcell|tile)\(", r"def _\1(", src)
    src = src.replace("\ndef _cell(state):", "\nglobals().update(THEME_COLOURS)\ndef _cell(state):", 1)
    sub("((28, 26, 23) if on else (143, 136, 120)) + (255,)", "(NAV_ON if on else NAV_OFF) + (255,)"); sub("fill=(58, 55, 50, 255)", "fill=NAV_DIM + (255,)"); sub("fill=(253, 243, 234, 255)", "fill=ARROW + (255,)")
    sub("((90, 86, 78) if on else (150, 144, 132)) + (255,)", "(NAV_ON if on else NAV_OFF) + (255,)"); sub("outline=(150, 150, 150, 255), width=2", "outline=ARROWLINE + (255,), width=2"); src = src.replace("CLR_RED = (200, 48, 48)", "CLR_RED = None"); sub("(200, 48, 48)", "CLR_RED")
    sub("fill=(22, 22, 22, 255), outline=(42, 42, 42, 255), width=1)", "fill=PANEL + (255,), outline=LINE + (255,), width=1)")
    sub("outline=(255, 255, 255, 255), width=3", "outline=INK_ + (255,), width=3")
    ground = s.seg(False, ""); on = s.seg(True, ""); g = lambda im: im.getpixel((im.width // 2, im.height // 2))[:3]
    contrast = lambda c, a, b: a if abs(lum(a) - lum(c)) > abs(lum(b) - lum(c)) else b
    PATSTATE.clear(); PATSTATE.update({(O["OFF"], None): 0, (O["PLAY_TRIG"], None): 1, (s.a, (255, 255, 255)): 2, (O["PLAY_TRIG"], (120, 116, 108)): 3, (O["PLAY_TRIG"], s.a): 4})
    ns = {"__file__": os.path.join(SKIN, "gen_cell_imgs.py"), "__name__": "x", "cell": s.cell, "seg": s.seg, "btn": s.btn, "pad": s.pad, "patcell": s.patcell, "tile": s.tile,
          "THEME_COLOURS": dict(TRIG=s.a, EDIT=s.e, TRACKC=s.t, EUC=s.u, GREY=s.grey, BTN_GREEN=s.g, CLR_RED=s.c, PANEL=s.panel, LINE=s.line, LCD_=s.lcd, INK_=s.ink, DIM_=s.dim,
                                NAV_ON=s.on(g(on)), NAV_OFF=mix(s.on(s.cap), s.cap, .12) if hasattr(s, "cap") else contrast(g(ground), s.ink, s.dim) if s.light else mix(s.ink, s.dim, .5), NAV_DIM=mix(s.cap, s.on(s.cap), .25) if hasattr(s, "cap") else mix(g(ground), s.dim, .30), ARROW=s.on(s.cap) if hasattr(s, "cap") else s.ink_for(s.grey, False) if s.kind not in ("flat", "key", "rubber") else W_, ARROWLINE=s.dim)}
    os.environ["MPC_VST"] = mv; cwd = os.getcwd(); os.chdir(work); shutil.rmtree("images", ignore_errors=True); os.makedirs("images")
    f = os.path.join(mv, "tools", "html_art", "fonts"); code = src.replace('FONT = os.path.join(MPC_VST, "tools", "html_art", "fonts", "TitilliumWeb-SemiBold.ttf")', 'FONT = %r' % os.path.join(work, "F-SemiBold.ttf")); assert code != src
    shutil.copy(s.f[0], "F-SemiBold.ttf"); shutil.copy(s.f[1], "F-Bold.ttf")
    exec(compile(code, "gen_cell_imgs.py", "exec"), ns)
    for i in range(1, 9): s.segm(False, "T%d" % i, 72).save("images/trk%dm_off.png" % i); s.segm(True, "T%d" % i, 72).save("images/trk%dm_on.png" % i)
    s.panel_img(1065, 274).save("images/pf_panel.png"); s.panel_img(764, 142).save("images/lk_panel.png"); s.row_img().save("images/lk_row.png"); s.knobs("images/knob.png"); s.background("images/bg.png"); os.chdir(cwd)

def knob_names(s, skin):
    """Give every knob a definition of its own per name: a copy whose live Name label is a picture of that name, same place and size.
    (Not baked into the page: the tools crop each panel's text to one opaque box, which then covers the panel heading.)"""
    P = (lambda j: j if isinstance(j, list) else j["params"])(json.load(open(os.path.join(SKIN, "params.json")))); p = os.path.join(skin, "TUI.json"); o = json.load(open(p, encoding="utf-8"))
    L = o["pageData"]["componentDefinitions"]["localComponentDefinitions"]; defs = {c["key"]: c for c in L if str(c.get("key", "")).startswith("shKnob")}; made, n = {}, 0
    def walk(x):
        nonlocal n
        if isinstance(x, list): [walk(v) for v in x]
        elif isinstance(x, dict):
            cd = x.get("componentData")
            if isinstance(cd, dict) and cd.get("type") in defs:
                name = P[int(next(m["value"] for m in x["handle remapping"]["map"] if m["key"] == "Data").split()[-1])]["name"]; key = cd["type"] + "_" + re.sub(r"\W", "", name)
                if key not in made: made[key] = named(defs[cd["type"]], key, name)
                cd["type"] = key; n += 1
            [walk(v) for v in x.values()]
    def named(d, key, name):
        d = json.loads(json.dumps(d)); d["key"] = key; img = "sh_name_%s" % re.sub(r"\W", "", name)
        for c in d["value"]["componentsData"]:
            if c["componentData"].get("data", {}).get("type") == "Name":
                w, h = map(int, c["bounds"]["bounds"].split()[2:]); assert (w, h) == (130, 23)
                c["componentData"]["type"] = "Image"; c["componentData"]["data"] = {"version": 2, "imageType": "Regular", "colour": "0", "image": img + ".png"}
                s.small(s.write(Image.new("RGBA", (w * SS, h * SS), s.ink + (0,)), name, s.ink, NAME_SIZE, bold=False), w, h).save(os.path.join(skin, img + ".png"))
        return d
    walk(o["pageData"]); L[:] = list(made.values()) + [c for c in L if c.get("key") not in defs]; assert n
    json.dump(o, open(p, "w", encoding="utf-8"), indent=4)

def icon(s, path):   # v2.14.0: the TRACK EDIT button's picture: eight steps in a circle (the owner's choice: design 5, style C)
    S = 8; im = Image.new("RGBA", (64 * S, 64 * S), (0, 0, 0, 0)); d = ImageDraw.Draw(im); d.ellipse([.5 * S, .5 * S, 63.5 * S, 63.5 * S], fill=s.panel + (255,), outline=mix(s.panel, s.ink, .45) + (255,), width=int(2.5 * S))
    for k in range(8): x, y = 11 + k % 4 * 11, 21.5 + k // 4 * 11; d.rounded_rectangle([x * S, y * S, (x + 9) * S, (y + 9) * S], 2 * S, fill={0: s.a, 5: s.e, 3: s.t}.get(k, mix(s.panel, s.ink, .20)) + (255,))
    im.resize((64, 64), Image.LANCZOS).save(path)

NAME_SIZE = 15.5   # Theme.write scales this by the font: Inter ends up at 14 px
def layout(s, work):
    t = open(os.path.join(SKIN, "layout.conf")).read()
    m = {"f0a020": s.a, "19b3c6": s.e, "a064e8": s.t, "58c24f": s.u, "b8b0a4": s.dim, "a8a094": s.dim, "e8e0d4": s.ink, "ff5c52": (255, 92, 82) if not s.light else (200, 30, 30)}
    t = re.sub(r"color=([0-9a-f]{6})", lambda q: "color=" + (hx(m[q[1]]) if q[1] in m else q[1]), t)
    segon, segoff = {"line": (s.ink, s.off), "flat": (s.t, s.off), "glow": (s.t, s.off), "rubber": (s.t, mix(s.panel, K_, .14) if s.light else (48, 50, 53)), "key": (s.t, s.off), "tube": (mix(s.off, s.t, .35), s.off)}[s.kind]
    ro = getattr(s, "ro", s.a)   # live text in the boxes
    top = dict(bg=s.bg, ink=s.ink, ink_dim=s.dim, accent=ro, accent_hi=ro, line=s.line, lcd=s.lcd, seg_active=segon, seg_inactive=segoff, seg_active_tx=s.on(segon) if s.kind != "tube" else mix(s.t, W_, .4), btn_text=s.ink, box=s.panel)
    t = t.replace("theme_accent=f0a020\ntheme_bg=141414\n", "".join("theme_%s=%s\n" % (k, hx(v)) for k, v in top.items()) + "knob_strip=images/knob.png\nknob_frames=128\nart_css=theme.css\n"); assert "knob_strip" in t
    t = re.sub(r"(\[tab [A-Z]+\]\n)", r"\1art file=images/bg.png x=0 y=86 w=1280 h=628 fit=stretch\n", t)
    if isinstance(s, Soft): t = t.replace("color=c83030", "color=" + hx(s.c))
    if isinstance(s, Real): t = re.sub(r"(\[tab ([A-Z]+)\]\nart file=images/bg)", r"\1_\2", t)
    open(os.path.join(work, "layout.conf"), "w").write(t)
    face = "".join('@font-face{font-family:"Skin";font-weight:%d;src:url(data:font/ttf;base64,%s)}\n' % (w, base64.b64encode(open(f, "rb").read()).decode()) for w, f in ((600, s.f[0]), (400, s.f[0]), (700, s.f[1])))
    k = s.kind; rad = {"flat": 9, "glow": 8, "key": 4, "rubber": 5}.get(k, 2)
    css = face + ':root{--font:"Skin","Titillium Web",sans-serif;--title-font:"Skin";--radius:%dpx;--sheen:%s;%s}\n' % (s.r, "0.08" if k in ("rubber", "glow") else "0", "--shadow:none;" if k in ("line", "flat", "tube") else "")
    css += ".frame-border{fill:#%s;fill-opacity:%s;rx:%dpx;stroke:#%s}\n.box{rx:%dpx}\n.seg-bg{rx:%dpx}\n.arrow{fill:#%s}\n" % (hx(s.panel), ".72" if k == "glow" else "1", rad, hx(s.line), rad, min(rad, 5), hx(ro))
    if k == "tube": css += "text{filter:drop-shadow(0 0 3px currentColor)}\n"
    if isinstance(s, Real): css += ".frame-border{fill-opacity:0;stroke-opacity:0}\n"
    if isinstance(s, Soft): css += ".box{fill-opacity:%s;stroke-opacity:.35}\n" % (".62" if s.light else ".55")
    open(os.path.join(work, "theme.css"), "w").write(css)

if __name__ == "__main__":
    av = [a for a in sys.argv[1:] if a != "--knob-names"]; baked = len(av) < len(sys.argv) - 1; mv, out = os.path.abspath(av[0]), os.path.abspath(av[1])
    for name in av[2:] or [n for n in THEMES if n not in real.REAL]:   # real.REAL: the owner did not like these (2026-12-28)
        s = make(name); work = os.path.join(out, "work", name); os.makedirs(work, exist_ok=True); images(s, work, mv); layout(s, work)
        for f in ("vst.json", "params.json", "knob_text.py", "skin_dedupe.py"): shutil.copy(os.path.join(SKIN, f), work)
        r = subprocess.run([sys.executable, os.path.join(mv, "tools", "gen_vst.py"), "vst.json"], cwd=work, capture_output=True, text=True)
        if r.returncode: sys.exit(r.stdout[-1500:] + r.stderr[-3000:])
        k = [os.path.join(r_, "Plugin Skins") for r_, ds, _ in os.walk(os.path.join(work, "build", "skin")) if "Plugin Skins" in ds][0]
        for tool in ("knob_text.py", "skin_dedupe.py"): subprocess.run([sys.executable, tool, k], cwd=work, check=True, stdout=subprocess.DEVNULL)
        if baked: knob_names(s, k)
        dst = os.path.join(out, name, "Plugin Skins"); shutil.rmtree(dst, ignore_errors=True); shutil.copytree(k, dst); icon(s, os.path.join(out, name, "trackedit.png")); print(name, len(os.listdir(dst)), "files", sum(os.path.getsize(os.path.join(dst, x)) for x in os.listdir(dst)) >> 20, "MB")
