"""Themes with rendered materials: every screen gets its own lit scene (skin/themes/themes.py builds them like the others).
All surfaces are computed here (height map -> normals -> light); no photographs and no real product's design are used."""
import math, os
import cv2, numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
Z = 2; W, H = 1280, 628; OY = 86      # the scenes are drawn at twice the size; OY: the picture's top edge in layout.conf
F = np.float32
def c3(h): return np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)], F)
def blur(a, s): return cv2.GaussianBlur(a, (0, 0), s) if s > .2 else a
def smooth(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)

# the REAL themes: base / plate / tray name the materials below; cap: the neutral button, capink its text, seg: the selected one
REAL = {
 "Foundry":     dict(font=("barlow-condensed", 500, 700), bg="3a3b3d", panel="26272a", line="141416", ink="f3f1ea", dim="b4b2ab", lcd="120d04", a="ffc21f", e="3fd4e6", t="c08cff", u="86e05f", g="35c98a", c="ff4a3d", grey="4b4d51", cap="35373b", capink="ecebe6", seg_="efece2", style="rubber", knob=("1b1c1e", "steel", "ffc21f", "c9c7c0"), r=6),
 "Bunker":      dict(font=("space-grotesk", 500, 700), bg="8f8d88", panel="2b2c2e", line="151617", ink="f2f0ec", dim="b3b0aa", lcd="17110d", a="ff6a2b", e="34c6d8", t="b38bff", u="7fd466", g="33bf86", c="ff5d52", grey="d3d0c9", cap="cbc8c1", capink="23211f", seg_="1f2022", style="satin", knob=("d9d6cf", "plain", "ff6a2b", "b3b0aa"), r=5),
 "Container":   dict(font=("barlow-condensed", 500, 700), bg="1f6f7d", panel="e3dccb", line="9b927e", ink="26221d", dim="5d564b", lcd="2a1d14", ro="ffb765", a="c9481b", e="0c7d8c", t="7a47b0", u="4d8426", g="2c8657", c="bb2525", grey="4d5a5e", cap="54636a", capink="ffffff", seg_="26221d", style="satin", knob=("23282a", "steel", "c9481b", "5d564b"), r=5),
 "Field-Radio": dict(font=("chakra-petch", 500, 700), bg="4b5136", panel="23261b", line="12140d", ink="ece8d2", dim="aeb08f", lcd="0c1206", ro="a8f05a", a="ffab1a", e="4fd3c4", t="c79bff", u="a4e35a", g="4cc47a", c="ff5a3c", grey="3a3d30", cap="2b2d26", capink="ece8d2", seg_="ece8d2", style="rubber", knob=("15160f", "black", "ece8d2", "aeb08f"), r=5),
 "Weave":       dict(font=("chakra-petch", 500, 700), bg="17181a", panel="0d0e10", line="2f3236", ink="f2f5f0", dim="a3a8a0", lcd="050605", a="b9f22e", e="33d6ea", t="c08aff", u="4fe08a", g="2fcf8e", c="ff4354", grey="2f3236", cap="24262a", capink="f2f5f0", seg_="f4f6f1", style="gloss", knob=("101113", "steel", "b9f22e", "7d827a"), r=8),
 "Circuit":     dict(font=("share-tech-mono", 400, 400), bg="0c4a33", panel="0b1512", line="c69b3c", ink="f3efdc", dim="b5b094", lcd="030a07", a="ffc84a", e="46dbe0", t="cf94ff", u="8bea62", g="3ed38d", c="ff5a48", grey="26302c", cap="1f2624", capink="f3efdc", seg_="f3efdc", style="satin", knob=("0f1513", "gold", "0f1513", "c69b3c"), r=4),
 "Downpour":    dict(font=("inter", 500, 700), bg="0b1020", panel="0c1322", line="4a5c80", ink="f0f5ff", dim="a9b7d2", lcd="050912", a="3fc8ff", e="ffc053", t="ff86d8", u="7fe6a0", g="35d09a", c="ff5a5f", grey="33415f", cap="2a3650", capink="f0f5ff", seg_="f0f5ff", style="gloss", knob=("111a2d", "plain", "3fc8ff", "7f90b3"), r=10),
 "Foxtrot":     dict(font=("jost", 500, 700), bg="5b3218", panel="d8cbb0", line="8e7e5e", ink="2a1e14", dim="5e4c37", lcd="2b170b", ro="ffb765", a="cf4a1c", e="14777c", t="80468a", u="5a7a24", g="3a7a50", c="b22a24", grey="4b3a2c", cap="f2e8d0", capink="2a1e14", seg_="3a2a1e", style="rocker", knob=("1d1713", "steel", "f4ecd8", "2a1e14"), r=4),
 "Eighty-Two":  dict(font=("jost", 500, 700), bg="1d2747", panel="131a31", line="3a4a7c", ink="f4ecd9", dim="a9adc4", lcd="170509", ro="ff5a55", a="2fd3c2", e="ffd043", t="f483d2", u="9be05c", g="58d68a", c="ff5a55", grey="e6dcc6", cap="e6dcc6", capink="1d2036", seg_="ffd043", style="satin", knob=("e6dcc6", "plain", "f4ecd9", "a9adc4"), r=5),
 "Twelve-Bit":  dict(font=("inter", 500, 700), bg="b9b4a6", panel="cfcbbf", line="8f8b7f", ink="24262a", dim="55564f", lcd="a7bd6c", ro="1b2a10", a="2b5fd0", e="0b7a78", t="7a3fbf", u="3b7a1e", g="177a56", c="c4322f", grey="6c6d6b", cap="4b4d51", capink="ffffff", seg_="24262a", style="rubber", knob=("3d3f42", "plain", "ffffff", "55564f"), r=6),
 "Patchbay":    dict(font=("space-grotesk", 500, 700), bg="1a1b1d", panel="17181a", line="4a4b4e", ink="f2f2ef", dim="aeaeaa", lcd="0a0a0a", a="ff7f35", e="35c9e6", t="b792ff", u="7fdc62", g="35c98d", c="ff4d58", grey="3e4043", cap="3a3c40", capink="f2f2ef", seg_="f2f2ef", style="gloss", knob=("202124", "plain", "f2f2ef", "aeaeaa"), r=6),
}

# ---- noise and light
def fbm(h, w, sx, sy=None, octv=4, seed=0, gain=.5):
    r = np.random.default_rng(seed); sy = sy or sx; out = np.zeros((h, w), F); amp = tot = 1.0; tot = 0
    for _ in range(octv):
        gh, gw = max(2, int(h / sy) + 3), max(2, int(w / sx) + 3); g = r.normal(0, 1, (gh, gw)).astype(F)
        big = cv2.resize(g, (max(w, int(gw * sx)) + 1, max(h, int(gh * sy)) + 1), interpolation=cv2.INTER_CUBIC); oy, ox = (big.shape[0] - h) // 2, (big.shape[1] - w) // 2
        out += amp * big[oy:oy + h, ox:ox + w]; tot += amp * amp; amp *= gain; sx = max(1, sx / 2); sy = max(1, sy / 2)
    return out / math.sqrt(tot)
L = np.array([-.42, -.62, .66], F); L /= np.linalg.norm(L); HV = L + np.array([0, 0, 1], F); HV /= np.linalg.norm(HV)
def light(alb, hgt, ks=.25, p=24, amb=.45, env=0.0, k=1.0):
    """alb h,w,3 in 0..1, hgt in pixels; ks/p: highlight; env: how much a softly lit room mirrors in it (metal)"""
    gx = cv2.Sobel(hgt, cv2.CV_32F, 1, 0, ksize=3) / 8 * k; gy = cv2.Sobel(hgt, cv2.CV_32F, 0, 1, ksize=3) / 8 * k; q = 1 / np.sqrt(gx * gx + gy * gy + 1); nx, ny = -gx * q, -gy * q
    d = np.maximum(nx * L[0] + ny * L[1] + q * L[2], 0) / L[2]; s = np.maximum(nx * HV[0] + ny * HV[1] + q * HV[2], 0) ** p; f = HV[2] ** p
    o = alb * (amb + (1 - amb) * d)[..., None] + (ks * (s - f))[..., None]
    if env: o = o * (1 + env * (np.sin(ny * 5 + .6) - math.sin(.6)))[..., None]
    return o
def lines(h, w, n, seed, lmin, lmax, wd=1, ang=None):
    r = np.random.default_rng(seed); m = np.zeros((h, w), np.uint8)
    for _ in range(n):
        x, y, l = r.uniform(0, w), r.uniform(0, h), r.uniform(lmin, lmax); a = r.uniform(0, math.pi) if ang is None else ang + r.normal(0, .06)
        cv2.line(m, (int(x * 8), int(y * 8)), (int((x + l * math.cos(a)) * 8), int((y + l * math.sin(a)) * 8)), int(r.integers(40, 200)), wd, cv2.LINE_AA, 3)
    return m.astype(F) / 255
def grid(h, w): return np.mgrid[0:h, 0:w].astype(F)

# ---- materials: (h, w, seed) -> lit colour
def steel(h, w, seed, col="8b8d90", rough=1.0, scr=60):
    n = fbm(h, w, 260, 1.2, 2, seed); a = c3(col) * (1 + .055 * rough * n[..., None] + .05 * fbm(h, w, 500, 300, 2, seed + 1)[..., None]); a += (lines(h, w, scr, seed + 2, 30, 260) * .10)[..., None]; return a
def flatcol(h, w, seed, col, grain=.012, grime=.06): return c3(col) * (1 + grain * np.random.default_rng(seed).normal(0, 1, (h, w)).astype(F) + grime * fbm(h, w, 420, None, 4, seed))[..., None]
def tread(h, w, seed):
    P = 46 * Z; yy, xx = grid(h, w); hg = np.zeros((h, w), F)
    for k, (ox, oy) in enumerate(((0, 0), (P / 2, P / 2))):
        u, v = (xx + ox) % P - P / 2, (yy + oy) % P - P / 2; t = math.radians(45 if k == 0 else -45); a, b = u * math.cos(t) + v * math.sin(t), -u * math.sin(t) + v * math.cos(t)
        q = 1 - np.sqrt((a / (P * .33)) ** 2 + (b / (P * .085)) ** 2); hg = np.maximum(hg, smooth(0, .55, q) * 5.5 * Z)
    n = fbm(h, w, 160 * Z, None, 5, seed); fine = fbm(h, w, 3, None, 2, seed + 1); alb = c3("55575a") * (1 + .16 * n + .05 * fine)[..., None]
    top = smooth(3.5 * Z, 5.4 * Z, hg)[..., None]; alb = alb * (1 - top) + c3("a9abad") * (1 + .08 * fine)[..., None] * top     # worn bright on the ridges
    ao = np.clip(1 - .55 * (blur(hg, 5 * Z) - hg).clip(0) / Z, .35, 1); rust = smooth(.9, 1.9, fbm(h, w, 70 * Z, None, 5, seed + 4)) * (1 - top[..., 0]); alb = alb * (1 - .6 * rust[..., None]) + c3("5b3018") * .6 * rust[..., None]
    alb += (lines(h, w, 260, seed + 3, 20, 220) * .10)[..., None]; return light(alb * ao[..., None], hg + .12 * fine, .55, 22, .38, .25)
def concrete(h, w, seed):
    r = np.random.default_rng(seed); n = fbm(h, w, 240 * Z, None, 6, seed, .62); f = fbm(h, w, 5, None, 3, seed + 1); st = fbm(h, w, 60 * Z, 420 * Z, 4, seed + 2); alb = c3("a3a09a") * (1 + .085 * n + .035 * f - .06 * smooth(.4, 1.8, st))[..., None]; hg = .16 * f + 1.6 * n
    por = np.zeros((h, w), np.uint8)
    for _ in range(1100): cv2.ellipse(por, (int(r.uniform(0, w)), int(r.uniform(0, h))), (int(r.pareto(2.2) * 1.3 * Z + 1), int(r.pareto(2.4) * Z + 1)), r.uniform(0, 180), 0, 360, int(r.integers(120, 255)), -1, cv2.LINE_AA)
    por = blur(por.astype(F) / 255, .8); hg -= 4 * Z * por; alb = alb * (1 - .45 * por[..., None])
    yy, xx = grid(h, w)
    for x in (508 * Z, ): g = np.exp(-((xx - x) / (1.6 * Z)) ** 2); hg -= 5 * g; alb = alb * (1 - .45 * g[..., None])
    for y in (54 * Z - 8, 392 * Z): g = np.exp(-((yy - y) / (1.4 * Z)) ** 2); hg -= 4 * g; alb = alb * (1 - .35 * g[..., None])
    cr = np.zeros((h, w), np.uint8)
    for x, y, a, nn in ((1275, 380, 2.8, 26), (3, 470, .15, 20), (640, 2, 1.2, 14)):   # hairline cracks
        x *= Z; y *= Z
        for _ in range(nn): x2, y2 = x + math.cos(a) * 11 * Z, y + math.sin(a) * 11 * Z; cv2.line(cr, (int(x), int(y)), (int(x2), int(y2)), 255, 2, cv2.LINE_AA); x, y = x2, y2; a += r.normal(0, .38)
    cr = blur(cr.astype(F) / 255, .7); return light(alb * (1 + .05 * fbm(h, w, 1.6, None, 1, seed + 7))[..., None] * (1 - .6 * cr[..., None]), hg - 3 * cr, .05, 10, .42)
def hammer(h, w, seed, col, amp=2.6, size=9):
    n = fbm(h, w, size * Z, None, 2, seed); hg = amp * Z * np.sqrt(np.abs(n) + .02); return light(flatcol(h, w, seed + 1, col, .008, .07), blur(hg, 1.6), .32, 30, .5)
def chips(h, w, seed, thr, edge=None):
    n = fbm(h, w, 46 * Z, None, 6, seed, .62); n = n + (edge if edge is not None else 0); return smooth(thr, thr + .05, n), smooth(thr - .5, thr + .1, n)
def corrugated(h, w, seed):
    yy, xx = grid(h, w); P = 92 * Z; u = (xx % P) / P; prof = smooth(.08, .22, u) - smooth(.58, .72, u); hg = prof * 15 * Z; n = fbm(h, w, 300 * Z, None, 4, seed); f = fbm(h, w, 4, None, 2, seed + 1); drip = fbm(h, w, 9 * Z, 260 * Z, 3, seed + 6)
    alb = c3("1f7584") * (1 + .10 * n + .015 * f - .10 * smooth(.3, 2, drip))[..., None]; m, halo = chips(h, w, seed + 2, 1.55); rust = c3("7a3d1b") * (1 + .35 * fbm(h, w, 14, None, 4, seed + 3))[..., None]
    run = np.zeros((h, w), F); acc = np.zeros(w, F)
    for y in range(h): acc = np.maximum(acc * .994, m[y]); run[y] = acc
    run = blur(run, 1.5) * .38 * (1 - m); alb = alb * (1 - .35 * halo[..., None]); alb = alb * (1 - run[..., None]) + c3("6b3618") * run[..., None]; alb = alb * (1 - m[..., None]) + rust * m[..., None]
    ao = np.clip(1 - .022 * (blur(hg, 12 * Z) - hg).clip(0), .45, 1); return light(alb * ao[..., None], blur(hg, 2) - 2.2 * m + .25 * f + .5 * m * fbm(h, w, 6, None, 3, seed + 5), .22, 26, .42)
def carbon(h, w, seed):
    T = 9 * Z; yy, xx = grid(h, w); i, j = np.floor(xx / T), np.floor(yy / T); warp = ((i + j) % 4) < 2; u, v = (xx / T) % 1, (yy / T) % 1; r = np.random.default_rng(seed)
    fx, fy = np.repeat(r.normal(0, 1, (1, w)), h, 0).astype(F), np.repeat(r.normal(0, 1, (h, 1)), w, 1).astype(F); prof = np.where(warp, np.sin(u * math.pi), np.sin(v * math.pi)) ** .6
    q = (xx * .8 + yy * 1.5) / (700 * Z); b1 = .5 + .5 * np.sin(q * 6.28 + .3 + .35 * fbm(h, w, 600 * Z, None, 2, seed)); b2 = .5 + .5 * np.sin(q * 6.28 + 3.0); g = np.where(warp, .055 + .30 * b1 ** 2, .055 + .30 * b2 ** 2) * (.45 + .55 * prof) * (1 + .13 * np.where(warp, fx, fy)); o = g[..., None] * np.array([.97, 1, 1.06], F)
    gl = np.exp(-(((xx - .95 * w + yy * .9) / (150 * Z)) ** 2)) * .10 + np.exp(-(((xx - .30 * w + yy * .9) / (60 * Z)) ** 2)) * .06; return o + gl[..., None]
def pcb(h, w, seed):
    r = np.random.default_rng(seed); tr = Image.new("L", (w, h), 0); d = ImageDraw.Draw(tr); pad = Image.new("L", (w, h), 0); e = ImageDraw.Draw(pad); hole = Image.new("L", (w, h), 0); f = ImageDraw.Draw(hole); G = 9 * Z
    occ = np.zeros((h // G + 2, w // G + 2), bool); dirs = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]
    for n in range(1500):   # traces that keep apart on a grid, with 45 degree corners and a via at each end
        x, y, k = int(r.integers(0, w // G + 1)), int(r.integers(0, h // G + 1)), int(r.integers(0, 4)) * 2; pts = [(x, y)]
        if occ[y, x]: continue
        for _ in range(int(r.integers(6, 60))):
            if r.random() < .16: k = (k + int(r.choice([-1, 1]))) % 8
            x2, y2 = x + dirs[k][0], y + dirs[k][1]
            if not (0 <= x2 < occ.shape[1] and 0 <= y2 < occ.shape[0]) or occ[y2, x2]: break
            x, y = x2, y2; pts.append((x, y))
        if len(pts) < 4: continue
        for a, b in pts: occ[b, a] = True
        wd = int(r.choice([2, 2, 3, 5]) * Z); P = [(a * G, b * G) for a, b in pts]; d.line(P, fill=255, width=wd, joint="curve")
        for a, b in (P[0], P[-1]): R = 3.4 * Z; e.ellipse([a - R, b - R, a + R, b + R], fill=255); f.ellipse([a - 1.5 * Z, b - 1.5 * Z, a + 1.5 * Z, b + 1.5 * Z], fill=255)
    t, p, o = (blur(np.asarray(m, F) / 255, .7) for m in (tr, pad, hole)); alb = c3("0b4630") * (1 + .05 * fbm(h, w, 400, None, 3, seed) + .02 * fbm(h, w, 2, None, 1, seed + 1))[..., None]; alb = alb * (1 - t[..., None]) + c3("17794f") * t[..., None]
    alb = alb * (1 - p[..., None]) + c3("d8a842") * p[..., None]; alb = alb * (1 - o[..., None]) + c3("06100c") * o[..., None]; return light(alb, 2.2 * t + 1.2 * p - 3 * o, .45, 40, .5)
def walnut(h, w, seed, col=("3a1d0d", "8a4f26")):
    yy, xx = grid(h, w); wr = fbm(h, w, 420 * Z, 70 * Z, 4, seed); v = yy / (17 * Z) + 1.9 * wr + .35 * fbm(h, w, 150 * Z, 14 * Z, 3, seed + 1); g = .5 + .5 * np.sin(v * 2.1); g = .55 * g ** 1.5 + .45 * (.5 + .5 * np.sin(v * .63 + 1)); fib = fbm(h, w, 90 * Z, 1.3, 2, seed + 2); por = smooth(1.5, 2.4, fbm(h, w, 26 * Z, 1.6, 1, seed + 3))
    alb = c3(col[0]) + (c3(col[1]) - c3(col[0])) * np.clip(g + .10 * fib, 0, 1.2)[..., None]; alb = alb * (1 - .5 * por[..., None]); return light(alb, .30 * fib - 1.2 * por, .16, 20, .55)
def plastic(h, w, seed, col, tex=.55): f = blur(np.random.default_rng(seed).normal(0, 1, (h, w)).astype(F), .75) * 1.7; return light(flatcol(h, w, seed + 1, col, .004, .022), tex * f, .12, 14, .55)
def night(h, w, seed):
    """street lights out of focus, seen through a wet window"""
    r = np.random.default_rng(seed); yy, xx = grid(h, w); a = np.stack([.020 + .05 * yy / h, .030 + .045 * yy / h, .075 + .07 * yy / h], 2).astype(F); pal = [c3(x) for x in ("ff8a2a", "ffb25a", "ff3f6e", "3fb8ff", "7a5cff", "ff5a3a", "35e0c0", "ffd9a0")]
    for n in range(230):
        big = n < 110; R = (r.uniform(24, 62) if big else r.uniform(9, 24)) * Z; x, y = r.uniform(-20, w + 20), np.clip(r.normal(.50 if n % 3 else .85, .26), -.05, 1.05) * h; c = pal[int(r.integers(len(pal)))]; k = r.uniform(.22, .62) if big else r.uniform(.35, .95)
        x0, x1, y0, y1 = int(max(0, x - R - 4)), int(min(w, x + R + 4)), int(max(0, y - R - 4)), int(min(h, y + R + 4))
        if x1 <= x0 or y1 <= y0: continue
        q = np.hypot(xx[y0:y1, x0:x1] - x, yy[y0:y1, x0:x1] - y) / R; m = (1 - smooth(.93, 1.0, q)) * (.72 + .28 * smooth(.6, .97, q)) * k; a[y0:y1, x0:x1] = 1 - (1 - a[y0:y1, x0:x1]) * (1 - m[..., None] * c)
    return np.clip(a, 0, 1)
def rain(h, w, seed):
    r = np.random.default_rng(seed); a = night(h, w, seed); fog = blur(a, 9 * Z) * .80 + np.array([.030, .040, .060], F); out = a * .35 + fog * .65; clear = np.zeros((h, w), F); drops = []
    for _ in range(16):   # drops that ran down and wiped the mist away
        x, y0, y1 = r.uniform(0, w), r.uniform(-.2, .5) * h, r.uniform(.45, 1.1) * h; R = r.uniform(4, 7.5) * Z; y = y0; px = x
        while y < y1: cv2.circle(clear, (int(px), int(y)), int(R * .8), 1.0, -1, cv2.LINE_AA); y += R * .5; px += r.normal(0, .5) * Z * .6; (r.random() < .10) and drops.append((px + r.normal(0, 2), y, r.uniform(1.2, 2.6) * Z, 1.0))
        drops.append((px, y1, R * 1.25, 1.35))
    clear = blur(clear, 1.5)[..., None] * .8; out = out * (1 - clear) + a * clear
    for _ in range(2600): drops.append((r.uniform(0, w), r.uniform(0, h), min(13, .9 + r.pareto(1.9) * 1.7) * Z, r.uniform(.95, 1.25)))
    flip = cv2.flip(blur(a, 3 * Z), -1); drops.sort(key=lambda q: q[2])
    for x, y, R, el in drops:   # each one a small lens: it shows the street upside down, with a dark rim and a glint
        p = int(R * 1.6) + 3; x0, y0 = int(x) - p, int(y) - p
        if x0 < 0 or y0 < 0 or x0 + 2 * p >= w or y0 + 2 * p >= h: continue
        gy, gx = np.mgrid[0:2 * p, 0:2 * p].astype(F); u, v = (gx + x0 - x) / R, (gy + y0 - y) / (R * el); q = np.sqrt(u * u + v * v) * (1 + .06 * np.sin(3 * np.arctan2(v, u) + x)); m = 1 - smooth(1 - 1.6 / R, 1, q)
        sx = np.clip(w - x + u * 130 * Z, 0, w - 1); sy = np.clip(h - y + v * 130 * Z, 0, h - 1); l = cv2.remap(flip, sx, sy, cv2.INTER_LINEAR); l = l * (1.25 - .95 * np.clip(q, 0, 1) ** 4)[..., None] * (1.0 + .45 * v)[..., None] + .02
        l += (np.exp(-(((u + .35) / .16) ** 2 + ((v + .42) / .13) ** 2)) * .75)[..., None]; t = out[y0:y0 + 2 * p, x0:x0 + 2 * p]; sh = 1 - .30 * (1 - smooth(.9, 1.35, np.sqrt(u * u + (v - .18) ** 2)))[..., None] * (1 - m[..., None]); t[:] = t * sh * (1 - m[..., None]) + l * m[..., None]
    return out

# ---- a scene: a canvas and the things that sit on it. Coordinates: pixels of layout.conf (OY is taken off here)
class Scene:
    def __init__(s, base): s.a = base.astype(F).copy()
    def win(s, x, y, w, h, pad):
        X0, Y0, X1, Y1 = int((x - pad) * Z), int((y - OY - pad) * Z), int((x + w + pad) * Z), int((y - OY + h + pad) * Z); x0, y0, x1, y1 = max(0, X0), max(0, Y0), min(W * Z, X1), min(H * Z, Y1); return slice(y0, y1), slice(x0, x1)
    def sdf(s, sl, x, y, w, h, r):
        yy, xx = np.mgrid[sl[0], sl[1]].astype(F); qx = np.abs(xx + .5 - (x + w / 2) * Z) - (w / 2 - r) * Z; qy = np.abs(yy + .5 - (y - OY + h / 2) * Z) - (h / 2 - r) * Z; return (np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r * Z) / Z   # < 0 inside
    def shadow(s, x, y, w, h, r, dx=3, dy=6, b=9, k=.6): sl = s.win(x + dx, y + dy, w, h, 3 * b); d = s.sdf(sl, x + dx, y + dy, w, h, r); s.a[sl] *= (1 - k * (1 - smooth(-b, b, d)))[..., None]
    def plate(s, x, y, w, h, r, mat, bevel=2.2, hi=.5, shadow=.6, dy=6, alpha=1.0, edge=None):
        """a sheet lying on the base: shadow, lit bevel; mat: h,w,seed -> colour (or an array of the window)"""
        if shadow: s.shadow(x, y, w, h, r, 2, dy, 9, shadow)
        sl = s.win(x, y, w, h, 2); d = s.sdf(sl, x, y, w, h, r); m = np.clip(.5 - d * Z, 0, 1)[..., None] * alpha; t = mat(d.shape[0], d.shape[1], int(x + y * 3)) if callable(mat) else mat
        hg = smooth(0, bevel, -d) * bevel * Z; gx, gy = cv2.Sobel(hg, cv2.CV_32F, 1, 0, ksize=3) / 8, cv2.Sobel(hg, cv2.CV_32F, 0, 1, ksize=3) / 8; b = -(gx * -L[0] + gy * -L[1]); t = t * (1 - .5 * np.clip(b, 0, 1) * 1.2)[..., None] + (hi * np.clip(-b, 0, 1))[..., None]
        if edge is not None: e = np.exp(-((d + 1.0) / .7) ** 2)[..., None]; t = t * (1 - e) + c3(edge) * e
        s.a[sl] = s.a[sl] * (1 - m) + t * m
    def recess(s, x, y, w, h, r, col, depth=6, lip=.35, mat=None):
        sl = s.win(x, y, w, h, 3); d = s.sdf(sl, x, y, w, h, r); m = np.clip(.5 - d * Z, 0, 1)[..., None]; yy, xx = np.mgrid[sl[0], sl[1]].astype(F); d2 = s.sdf(sl, x + depth * .45, y + depth, w + depth, h + depth, r); t = (mat(d.shape[0], d.shape[1], int(x * 7 + y)) if mat else flatcol(d.shape[0], d.shape[1], int(x + y), col, .012, .03)) * (1 - .62 * smooth(-depth, depth * .4, d2))[..., None]
        rim = np.exp(-((d - .6) / .8) ** 2) * smooth(-.4, 1, ((yy / Z + OY - y - h / 2) / (h / 2) + (xx / Z - x - w / 2) / (w / 2)) * .7); s.a[sl] = s.a[sl] * (1 - m) + t * m; s.a[sl] += (lip * rim)[..., None]
    def screw(s, x, y, R=7, kind="slot", col="b9bbbe", ang=None):
        ang = (x * 7 + y * 13) % 180 if ang is None else ang; s.shadow(x - R, y - R, 2 * R, 2 * R, R, .8, 1.6, 2.2, .75); sl = s.win(x - R, y - R, 2 * R, 2 * R, 2); yy, xx = np.mgrid[sl[0], sl[1]].astype(F); u, v = (xx + .5) / Z - x, (yy + .5) / Z + OY - y; t = math.radians(ang); a, b = u * math.cos(t) + v * math.sin(t), -u * math.sin(t) + v * math.cos(t); q = np.hypot(u, v)
        if kind == "hex": q = np.maximum(np.maximum(np.abs(a), np.abs(a * .5 + b * .866)), np.abs(a * .5 - b * .866)) * 1.08
        hg = np.sqrt(np.clip(1 - (q / R) ** 2 * (.5 if kind == "hex" else .85), 0, 1)) * R * .55 * Z; cut = np.zeros_like(q)
        if kind == "slot": cut = 1 - smooth(R * .11, R * .19, np.abs(b))
        if kind == "cross": cut = np.maximum(1 - smooth(R * .10, R * .18, np.abs(b)), 1 - smooth(R * .10, R * .18, np.abs(a))) * (1 - smooth(R * .62, R * .7, q))
        if kind == "allen": cut = 1 - smooth(R * .46, R * .52, np.maximum(np.maximum(np.abs(a), np.abs(a * .5 + b * .866)), np.abs(a * .5 - b * .866)))
        alb = c3(col) * (1 + .10 * np.cos(2 * np.arctan2(v, u) - 1.2))[..., None] * (1 - .78 * cut[..., None]); t = light(alb, hg - 3 * cut, .5, 18, .35, .25); m = np.clip((R - q) * Z + .5, 0, 1)[..., None]; s.a[sl] = s.a[sl] * (1 - m) + t * m
    def screws(s, x, y, w, h, i=11, **k):
        for a in (x + i, x + w - i):
            for b in (y + i, y + h - i): s.screw(a, b, **k)
    def layer(s, draw, relief=0.0, col=None, k=1.0, ks=.2):
        """draw(ImageDraw at the scene's size, f): white on black = where the colour goes; relief: raised (+) or engraved (-)"""
        im = Image.new("L", (W * Z, H * Z), 0); draw(ImageDraw.Draw(im), lambda v, y=False: (v - (OY if y else 0)) * Z); m = np.asarray(im, F) / 255
        if relief:
            g = blur(m, .9) * relief * Z; e = -(cv2.Sobel(g, cv2.CV_32F, 1, 0, ksize=3) * L[0] * -1 + cv2.Sobel(g, cv2.CV_32F, 0, 1, ksize=3) * L[1] * -1) / 8; s.a = s.a + (np.clip(-e, -1, 1) * ks)[..., None] * (-1 if relief < 0 else 1) * (1 if relief > 0 else -1)
        if col: s.a = s.a * (1 - m[..., None] * k) + c3(col) * m[..., None] * k
    def text(s, x, y, t, font, size, col, k=1.0, relief=0.0, sp=0.0, anchor="mm", ks=.5):
        f = ImageFont.truetype(font, int(size * Z)); wd = [f.getlength(c) + sp * Z for c in t]; tot = sum(wd) - sp * Z
        def dr(d, X):
            px = X(x) - (tot / 2 if anchor[0] == "m" else tot if anchor[0] == "r" else 0)
            for c, q in zip(t, wd): d.text((px, X(y, 1)), c, font=f, fill=255, anchor="l" + anchor[1]); px += q
        s.layer(dr, relief, col, k, ks); return tot / Z
    def vents(s, x, y, w, h, n, col="08090a", vert=True, r=2.5):
        for i in range(n):
            if vert: p = w / n; s.recess(x + i * p + p * .22, y, p * .56, h, min(r, p * .28), col, 3, .25)
            else: p = h / n; s.recess(x, y + i * p + p * .22, w, p * .56, min(r, p * .28), col, 3, .25)
    def stripes(s, x, y, w, h, r, seed=1, wear=1.15, P=26):
        sl = s.win(x, y, w, h, 2); d = s.sdf(sl, x, y, w, h, r); yy, xx = np.mgrid[sl[0], sl[1]].astype(F); q = ((xx + yy) / Z % P) / P; b = smooth(.48, .52, q) - smooth(.97, 1, q) + (1 - smooth(0, .02, q)) * 0; t = c3("f2b705") * (1 - b[..., None]) + c3("17171a") * b[..., None]; hh, ww = d.shape; n = fbm(hh, ww, 30 * Z, None, 5, seed, .62)
        t = t * (1 + .05 * n)[..., None]; w_ = smooth(wear, wear + .12, n)[..., None]; t = t * (1 - w_) + c3("6d6f72") * w_; m = np.clip(.5 - d * Z, 0, 1)[..., None] * .96; s.a[sl] = s.a[sl] * (1 - m) + t * m
    def done(s, vig=.20):
        yy, xx = grid(H * Z, W * Z); q = 1.06 - vig * (((xx / (W * Z) - .42) * 1.1) ** 2 + ((yy / (H * Z) - .30) * 1.05) ** 2); a = np.clip(s.a * q[..., None], 0, 1); a = cv2.resize(a, (W, H), interpolation=cv2.INTER_AREA); n = np.random.default_rng(3).normal(0, .5, (H, W, 1)); return Image.fromarray(np.clip(a * 255 + n, 0, 255).astype(np.uint8), "RGB")

# ---- where things are, per screen: the big panels, and the rows of buttons that get a tray
PANELS = {"PROGRAM": [(24, 140, 476, 335), (516, 140, 740, 335)], "PERFORM": [(24, 157, 1065, 274)], "SETUP": [(24, 96, 764, 142), (804, 96, 452, 466)]}
TRAYS = {"PROGRAM": [(24, 578, 1232, 126)], "PERFORM": [(24, 675, 1232, 29)], "SETUP": []}
LABELS = {"PROGRAM": [(514, 487, 118, 34), (862, 487, 208, 34)], "PERFORM": [(1102, 240, 154, 70)], "SETUP": []}   # small plates under text that would lie on the base
BADGE = {"PROGRAM": (512, 92, 288, 42), "PERFORM": (1102, 318, 154, 108), "SETUP": None}

def scene(t, tab, base):
    """one screen of theme t"""
    s = Scene(base); n = t.name; bold, reg = t.f[1], t.f[0]; P, B = PANELS[tab], BADGE[tab]; T = TRAYS[tab] + (LABELS[tab] if tab != "PROGRAM" else []); pan, ink = t.hexes["panel"], t.hexes["ink"]
    def corners(R, kind, col, i=9):
        for x, y, w, h in P + TRAYS[tab]:
            if h > 60: s.screws(x, y, w, h, i, R=R, kind=kind, col=col)
    if n == "Foundry":
        mat = lambda h, w, q: light(steel(h, w, q, "2b2c2f", 1.3, 90) , fbm(h, w, 90, 2, 2, q) * .2, .2, 20, .6)
        for q in P + T: s.plate(*q, 5, mat, 2.4, .42, .75, 8)
        corners(6, "hex", "8f9194", 9)
        if tab == "PROGRAM": s.stripes(512, 96, 288, 34, 3, 4); s.plate(560, 99, 192, 28, 2, mat, 1.2, .3, .5, 2); s.text(656, 113.5, "STEPRUNNER-8", bold, 21, "ffc21f", .95, 0, 2.4)
        if tab == "PERFORM": s.stripes(1102, 322, 154, 100, 3, 6); s.plate(1116, 340, 126, 64, 2, mat, 1.2, .3, .5, 2); s.text(1179, 360, "KEEP HANDS", bold, 15, "ffc21f", .95, 0, 1.2); s.text(1179, 382, "ON THE BEAT", bold, 15, "f3f1ea", .95, 0, 1.2)
    if n == "Bunker":
        mat = lambda h, w, q: light(flatcol(h, w, q, "2b2c2e", .014, .04), fbm(h, w, 2.4, None, 1, q) * .22, .12, 14, .6)
        for q in P + T: s.recess(q[0] - 5, q[1] - 5, q[2] + 10, q[3] + 10, 3, "1b1b1c", 7, .30); s.plate(*q, 2, mat, 1.4, .22, .6, 3)
        corners(4.5, "allen", "77797c", 9)
        if tab == "PROGRAM":
            s.text(656, 114, "STEPRUNNER-8", bold, 27, "55524d", .55, -2.2, 3.0, ks=.9)
            for x in (212, 330): s.recess(x - 9, 104, 18, 18, 9, "3a3835", 8, .3)
        if tab == "PERFORM": s.text(1179, 372, "08", bold, 88, "55524d", .5, -3.0, 0, ks=.9)
    if n == "Container":
        def mat(h, w, q):
            yy, xx = grid(h, w); ed = np.minimum(np.minimum(xx, w - xx), np.minimum(yy, h - yy)) / Z; m, hl = chips(h, w, q, 3.1 if h > 70 * Z else 9, 2.1 * np.exp(-ed / 9)); a = flatcol(h, w, q, "e3dccb", .008, .025); a = a * (1 - .16 * hl[..., None]); ru = c3("80451f") * (1 + .3 * fbm(h, w, 10, None, 3, q))[..., None]; return light(a * (1 - m[..., None]) + ru * m[..., None], -2.0 * m, .14, 20, .55)
        for q in P + T: s.plate(*q, 4, mat, 2, .3, .7, 9)
        corners(5, "dome", "9a9488", 8)
        if tab == "PROGRAM": s.text(656, 114, "STEPRUNNER-8", bold, 34, "efe9dc", .86, 0, 4)
        if tab == "PERFORM": s.text(1179, 352, "SRNU 160864 8", bold, 19, "efe9dc", .85, 0, 1.0); s.text(1179, 378, "16 STEPS  8 TRK", bold, 16, "efe9dc", .8, 0, .8); s.text(1179, 402, "MAX 64", bold, 19, "efe9dc", .85, 0, 1.0)
    if n == "Field-Radio":
        mat = lambda h, w, q: hammer(h, w, q, "24271b", .55, 4)
        for q in P + T: s.plate(*q, 6, mat, 2.4, .35, .7, 7)
        corners(6, "slot", "8c8d80", 10)
        if tab == "PROGRAM": s.plate(540, 95, 232, 36, 3, lambda h, w, q: steel(h, w, q, "1a1b16", 1, 20), 1.4, .3, .6, 3, edge="b9b79a"); s.text(656, 107, "SEQUENCER SET  SR-8", bold, 13, "ece8d2", .92, 0, 1.2); s.text(656, 121, "8 TRACKS  64 STEPS  STEPRUNNER", reg, 8.5, "ece8d2", .8, 0, .8); [s.screw(x, 113, 3, "slot", "b9b79a") for x in (549, 763)]
        if tab == "PERFORM": grille(s, 1179, 371, 50, "10120b")
    if n == "Weave":
        blk = lambda h, w, q: (lambda g: c3("0c0d0f") * (1 + .0 * g)[..., None] + (.055 * smooth(0, 1, 1 - g))[..., None])((grid(h, w)[0] + grid(h, w)[1] * .35) / (h + w * .35))
        for q in P + T: s.plate(*q, 10, blk, 1.6, .55, .8, 8, .80, edge="6a7077")
        corners(5.5, "allen", "b2a894", 13)
        if tab == "PROGRAM": s.text(656, 114, "STEPRUNNER-8", bold, 27, "e9ede6", .95, 1.6, 4); s.layer(lambda d, X: d.rectangle([X(560), X(130, 1), X(752), X(131.5, 1)], fill=255), 0, "b9f22e")
        if tab == "PERFORM": s.text(1179, 362, "SR", bold, 46, "e9ede6", .95, 1.6, 2); s.layer(lambda d, X: d.polygon([(X(1124), X(396, 1)), (X(1238), X(396, 1)), (X(1232), X(402, 1)), (X(1118), X(402, 1))], fill=255), 0, "b9f22e")
    if n == "Circuit":
        blk = lambda h, w, q: light(flatcol(h, w, q, "0c1613", .01, .04), fbm(h, w, 3, None, 1, q) * .1, .2, 24, .6)
        for x, y, w, h, l in ((300, 97, 120, 30, "SR8-CPU"),) if tab == "PROGRAM" else (): chip(s, x, y, w, h, l, reg)
        for q in P + T: s.plate(*q, 4, blk, 1.2, .2, .6, 5, edge="d9aa45")
        for x, y, w, h in [q for q in P + T if q[3] > 100]:
            for a in (x + 9, x + w - 9):
                for b in (y + 9, y + h - 9): s.layer(lambda d, X: d.ellipse([X(a - 5), X(b - 5, 1), X(a + 5), X(b + 5, 1)], fill=255), .6, "d9aa45"); s.recess(a - 2.4, b - 2.4, 4.8, 4.8, 2.4, "050807", 2, .2)
        if tab == "PROGRAM": s.layer(lambda d, X: d.rectangle([X(540), X(96, 1), X(772), X(131, 1)], fill=255), 0, "0b4630", .92); s.layer(lambda d, X: d.rectangle([X(540), X(96, 1), X(772), X(131, 1)], outline=255, width=2 * Z), 0, "f3efdc", .9); s.text(656, 114, "STEPRUNNER-8 REV 2", bold, 18, "f3efdc", .95)
        if tab == "PERFORM": chip(s, 1129, 336, 100, 72, "SR-8", bold)
    if n == "Downpour":
        soft = blur(s.a, 16 * Z)
        for x, y, w, h in P + T:   # smoked glass in front of the window
            s.shadow(x, y, w, h, 12, 0, 8, 12, .45); sl = s.win(x, y, w, h, 2); g = soft[sl] * .34 + c3("0c1322") * .74; gh, gw = g.shape[:2]; yy, xx = grid(gh, gw); g += (.045 * smooth(.55, 0, (yy + xx * .12) / gh))[..., None]; s.plate(x, y, w, h, 12, g, 1.4, .5, 0, 0, .95, edge="5b6f98")
        if tab == "PROGRAM": s.text(656, 114, "StepRunner-8", bold, 27, "f0f5ff", .92, 0, .3)
        if tab == "PERFORM": s.text(1179, 371, "SR-8", bold, 38, "f0f5ff", .85, 0, .5)
    if n == "Foxtrot":
        alu = lambda h, w, q: steel(h, w, q, "d8cbb0", .55, 10) * (1.04 - .10 * grid(h, w)[0] / h)[..., None]
        for q in P + T: s.plate(*q, 4, alu, 2.0, .45, .75, 7)
        corners(5, "slot", "c9bb98", 9)
        if tab == "PROGRAM": s.plate(536, 94, 240, 38, 3, lambda h, w, q: steel(h, w, q, "caa75c", .9, 12), 2.0, .6, .7, 4); s.text(656, 112.5, "StepRunner Eight", bold, 21, "2a1608", .92, -.8, 1.2)
        if tab == "PERFORM": cloth(s, 1104, 320, 150, 104)
    if n == "Eighty-Two":
        mat = lambda h, w, q: plastic(h, w, q, "131a31", .35)
        for q in P + T: s.plate(*q, 5, mat, 1.8, .25, .55, 5)
        if tab == "PROGRAM":
            for i, c in enumerate(("2fd3c2", "ffd043", "f483d2")): s.layer(lambda d, X: d.rectangle([X(1096), X(494 + i * 8, 1), X(1256), X(497.5 + i * 8, 1)], fill=255), 0, c, .95)
        if tab == "PROGRAM":
            for i, c in enumerate(("2fd3c2", "ffd043", "f483d2")): s.layer(lambda d, X: (d.rectangle([X(186), X(103 + i * 8, 1), X(346), X(106.5 + i * 8, 1)], fill=255), d.rectangle([X(508), X(103 + i * 8, 1), X(538), X(106.5 + i * 8, 1)], fill=255), d.rectangle([X(774), X(103 + i * 8, 1), X(804), X(106.5 + i * 8, 1)], fill=255)), 0, c, .95)
            s.text(656, 114, "StepRunner-8", bold, 30, "f4ecd9", .97, 0, 1.0)
        if tab == "PERFORM": s.vents(1108, 322, 142, 74, 9, "070a14"); s.text(1179, 413, "RHYTHM COMPUTER", bold, 13, "f4ecd9", .95, 0, 1.0)
    if n == "Twelve-Bit":
        mat = lambda h, w, q: plastic(h, w, q, "cfcbbf", .22)
        for q in P + T: s.recess(q[0] - 3, q[1] - 3, q[2] + 6, q[3] + 6, 7, "8d897c", 4, .35); s.plate(*q, 5, mat, 1.2, .25, .3, 2)
        if tab == "PROGRAM":
            s.recess(536, 95, 240, 36, 3, "24262a", 3, .4); s.text(646, 113.5, "StepRunner", bold, 20, "f2f0e8", .97, 0, .5); s.layer(lambda d, X: d.rectangle([X(722), X(101, 1), X(764), X(125, 1)], fill=255), 0, "2b5fd0"); s.text(743, 113.5, "12", bold, 18, "ffffff", .97); s.vents(190, 96, 150, 34, 12, "4c4a43")
        if tab == "PERFORM": floppy(s, 1106, 346, 146, 34); s.text(1179, 402, "SAMPLING STEP COMPUTER", bold, 9, "24262a", .85, 0, .2)
    if n == "Patchbay":
        mat = lambda h, w, q: steel(h, w, q, "191a1c", .8, 14)
        cables(s, tab, P, T, B)
        for q in P + T: s.plate(*q, 2, mat, 1.3, .32, .75, 8)
        corners(5, "cross", "c4c6c9", 9)
        if tab == "PROGRAM": s.plate(556, 95, 200, 37, 2, lambda h, w, q: steel(h, w, q, "d2d3d3", .7, 10), 1.3, .35, .6, 4); s.text(656, 113.5, "STEPRUNNER-8", bold, 18, "1a1b1d", .95, 0, 1.0)
    if tab == "PROGRAM":   # holders for the two messages that are only there at times (SCAN for SHIFT, REC PADS)
        for x, y, w, h in LABELS[tab]: s.recess(x, y, w, h, 4, t.hexes["panel"], 3, .30)
    return s.done()

# ---- props
def grille(s, cx, cy, R, col):
    s.plate(cx - R - 4, cy - R - 4, 2 * R + 8, 2 * R + 8, R + 4, lambda h, w, q: steel(h, w, q, "3a3d30", .6, 4), 3, .5, .7, 5)
    for i in range(-6, 7):
        for j in range(-6, 7):
            x, y = cx + (i + (j % 2) * .5) * 8, cy + j * 7
            if math.hypot(x - cx, y - cy) < R - 4: s.recess(x - 2.4, y - 2.4, 4.8, 4.8, 2.4, col, 2, .3)
def chip(s, x, y, w, h, label, font):
    n = int(w / 9)
    for i in range(n):
        px = x + 6 + i * (w - 12) / (n - 1)
        for py in (y - 6, y + h - 1): s.plate(px - 2, py, 4, 7, .8, lambda a, b, q: np.ones((a, b, 1), F) * c3("c9ccce"), .8, .5, .3, 2)
    s.plate(x, y, w, h, 2, lambda a, b, q: light(flatcol(a, b, q, "1b1c1e", .02, .05), fbm(a, b, 2.2, None, 1, q) * .3, .15, 16, .6), 1.6, .3, .6, 4); s.recess(x + 6, y + h - 13, 7, 7, 3.5, "0c0d0e", 2, .2); s.text(x + w / 2, y + h / 2, label, font, min(20, h * .5), "a8aaa6", .8, 0, 1)
def cloth(s, x, y, w, h):   # woven speaker cloth in a brass frame
    s.plate(x, y, w, h, 5, lambda a, b, q: steel(a, b, q, "b9954e", .8, 6), 2.4, .55, .7, 5)
    def m(a, b, q): yy, xx = grid(a, b); u, v = xx / (2.4 * Z), yy / (2.4 * Z); hg = np.where((np.floor(u) + np.floor(v)) % 2 > 0, np.sin(u % 1 * math.pi), np.sin(v % 1 * math.pi)); al = np.where((np.floor(u) % 6 < 1)[..., None], c3("d8a94a"), c3("6d4a2a")); return light(al * (1 + .1 * fbm(a, b, 3, None, 2, q))[..., None], hg * 2, .15, 14, .45)
    s.recess(x + 6, y + 6, w - 12, h - 12, 3, "000000", 5, .3, m)
def floppy(s, x, y, w, h): s.recess(x, y, w, h, 3, "9b978a", 3, .4); s.recess(x + 8, y + 11, w - 44, 7, 2, "15161a", 4, .3); s.plate(x + w - 28, y + 9, 18, 12, 2, lambda a, b, q: plastic(a, b, q, "77787a", .2), 1.6, .4, .5, 2); s.layer(lambda d, X: d.rectangle([X(x + 9), X(y + 24, 1), X(x + 17), X(y + 28, 1)], fill=255), 0, "c4322f")
def jack(s, x, y, R=10):
    s.screw(x, y, R, "hex", "c4c6c9", 15); s.plate(x - R * .72, y - R * .72, R * 1.44, R * 1.44, R * .72, lambda a, b, q: np.ones((a, b, 1), F) * c3("aeb0b3"), 1.4, .5, 0, 0); s.recess(x - R * .42, y - R * .42, R * .84, R * .84, R * .42, "050505", 3, .2)
def cable(s, p0, p1, sag, col, R=4.2):
    n = 260; t = np.linspace(0, 1, n); pts = [((p0[0] + (p1[0] - p0[0]) * q), p0[1] + (p1[1] - p0[1]) * q + sag * 4 * q * (1 - q)) for q in t]; Q = [(int(x * Z * 8), int((y - OY) * Z * 8)) for x, y in pts]
    def ln(wd, dx=0, dy=0): m = np.zeros((H * Z, W * Z), np.uint8); cv2.polylines(m, [np.array([(a + int(dx * Z * 8), b + int(dy * Z * 8)) for a, b in Q])], False, 255, int(round(wd * Z)), cv2.LINE_AA, 3); return m.astype(F) / 255
    s.a *= (1 - .6 * blur(ln(2 * R, 3, 7), 4 * Z))[..., None]; m = ln(2 * R); c = c3(col); d = blur(ln(R * 1.3, -.7, -.9), .9 * Z); g = blur(ln(R * .35, -1.1, -1.5), .5 * Z); s.a = s.a * (1 - m[..., None]) + (c * (.34 + .75 * d[..., None]) + .45 * g[..., None]) * m[..., None]
    for x, y in (p0, p1): s.shadow(x - 7, y - 7, 14, 14, 7, 2, 4, 4, .6); s.plate(x - 7, y - 7, 14, 14, 7, lambda a, b, q: np.ones((a, b, 1), F) * c * .55, 4, .6, 0, 0); s.plate(x - 4, y - 4, 8, 8, 4, lambda a, b, q: np.ones((a, b, 1), F) * c * .9, 2, .6, 0, 0)
def cables(s, tab, P, T, B):
    C = ("ff7f35", "35c9e6", "f2f2ef", "ff4d8d", "ffd23f", "7fdc62", "8f7bff")
    if tab == "PROGRAM":
        for x in range(200, 541, 38): jack(s, x, 113)
        for x in (776, ): jack(s, x, 113)
        for i, (a, b, g) in enumerate(((200, 352, 34), (276, 466, 26), (314, 776, 60), (238, 540, 48))): cable(s, (a, 113), (b, 113), g, C[i])
    if tab == "PERFORM":
        for x in (1118, 1159, 1200, 1241):
            for y in (328, 366, 404): jack(s, x, y)
        for i, (a, b, g) in enumerate((((1118, 328), (1241, 366), 40), ((1200, 328), (1118, 404), 22), ((1159, 366), (1241, 404), 34))): cable(s, a, b, g, C[i + 3])

BASES = {"Foundry": tread, "Bunker": concrete, "Container": corrugated, "Field-Radio": lambda h, w, q: hammer(h, w, q, "59603f"), "Weave": carbon, "Circuit": pcb, "Downpour": rain, "Foxtrot": walnut, "Eighty-Two": lambda h, w, q: plastic(h, w, q, "2b3a6b", .8), "Twelve-Bit": lambda h, w, q: plastic(h, w, q, "aca797", .9),
         "Patchbay": lambda h, w, q: rack(h, w, q)}
def rack(h, w, q):   # module fronts of brushed aluminium between two rails
    a = steel(h, w, q, "b9bbbd", .8, 40); yy, xx = grid(h, w)
    for x in (188, 566, 800, 1096): g = np.exp(-((xx - x * Z) / (1.3 * Z)) ** 2)[..., None]; a = a * (1 - .8 * g)
    return a

# ---- buttons and knobs
def cap(w, h, col, lit, press, style, r, SS=3, inset=1.0):
    """one button, seen from above, in its hole; returns RGBA at SS times the size"""
    gw, gh = w * SS, h * SS; yy, xx = np.mgrid[0:gh, 0:gw].astype(F); X, Y = (xx + .5) / SS, (yy + .5) / SS
    def sd(i, r, dy=0): qx = np.abs(X - w / 2) - (w / 2 - i - r); qy = np.abs(Y - h / 2 - dy) - (h / 2 - i - r); return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    r = min(r, h / 2 - 2); hole = np.clip(.5 - sd(.3, r + 1) * SS, 0, 1); d = sd(inset + 1.4, r, 0); m = np.clip(.5 - d * SS, 0, 1); bev = dict(rubber=3.2, satin=2.4, gloss=2.0, rocker=2.2)[style]; hg = smooth(0, 1, np.clip(-d / bev, 0, 1)) * bev * SS * (.45 if press else 1)
    gx, gy = cv2.Sobel(hg, cv2.CV_32F, 1, 0, ksize=3) / 8, cv2.Sobel(hg, cv2.CV_32F, 0, 1, ksize=3) / 8; b = gx * L[0] + gy * L[1]; v = (Y - h / 2) / (h / 2); c = np.array(col, F) / 255; B = float(c @ np.array([.21, .72, .07], F)); o = np.repeat(c[None, None], gh, 0).repeat(gw, 1)
    if style == "rubber": o = o * (1.05 - .13 * v)[..., None] + (.02 * np.random.default_rng(w * h).normal(0, 1, (gh, gw)).astype(F))[..., None] * .5
    if style == "satin": o = o * (1.05 - .09 * v)[..., None]
    if style == "gloss": o = o * (1.04 - .14 * v)[..., None] + ((.10 if B < .5 else .16) * smooth(.06, -.02, v + .02 * np.cos(X / w * 3)) * (1 - .55 * (v + 1)))[..., None]
    if style == "rocker": o = o * np.where(v < 0, 1.07 + .05 * v, .95 - .05 * v)[..., None]
    if lit: q = np.exp(-(((X - w / 2) / (w * .46)) ** 2 + (v / 1.05) ** 2)); o = o * (.90 + .16 * q)[..., None] + (.13 * q)[..., None]
    if press: o = o * .86
    o = o * (1 - .62 * np.clip(b, 0, 1))[..., None] + ((.42 if B > .25 else .26) * np.clip(-b, 0, 1))[..., None]; hc = np.array([.03, .03, .035], F)
    if lit: hc = hc + c * .35      # light that leaks into the gap
    rgb = hc * (1 - m[..., None]) + o * m[..., None]; return Image.fromarray((np.dstack([np.clip(rgb, 0, 1), np.maximum(hole * .92, m)]) * 255).astype(np.uint8), "RGBA")

def knobs(t, path):
    N, D = 128, 78; S = D * 4; body, top, ptr, tick = t.knob; yy, xx = np.mgrid[0:S, 0:S].astype(F); u, v = (xx + .5) / 4 - 39, (yy + .5) / 4 - 39; q = np.hypot(u, v); an = np.arctan2(u, -v); out = Image.new("RGBA", (D, D * N), (0, 0, 0, 0)); tk = c3(tick); p = c3(ptr); bd = c3(body); ring = c3(t.hexes["a"])
    sh = np.zeros((S, S), F); cv2.circle(sh, (int((39 + 1) * 4), int((39 + 3.5) * 4)), 28 * 4, 1, -1); sh = blur(sh, 9) * .55; topcol = {"steel": c3("b4b7ba"), "gold": c3("d3a546"), "black": bd * 1.25}.get(top, bd * 1.06)
    for n in range(N):
        f = n / (N - 1); a = math.radians(-135 + 270 * f); col = np.zeros((S, S, 3), F); al = sh.copy()
        def over(m, c): nonlocal col, al; m = np.clip(m, 0, 1); na = m + al * (1 - m); col = (c * m[..., None] + col * (al * (1 - m))[..., None]) / np.maximum(na, 1e-4)[..., None]; al = na
        rel = (an + math.pi) % (2 * math.pi) - math.pi; band = np.clip((q - 33.2) * 4, 0, 1) * np.clip((37.2 - q) * 4, 0, 1); lim = math.radians(135); inr = np.clip((lim - np.abs(rel)) * 40 + .5, 0, 1); over(band * inr * .55, tk * np.where(t.light, 1.0, .45) * np.ones((S, S, 1), F)); over(band * inr * np.clip((a - rel) * 40 + .5, 0, 1), ring * np.ones((S, S, 1), F))
        R = 28.2 - .9 * (.5 + .5 * np.cos((an - a) * 26)); hg = smooth(0, 4, R - q) * 4 * 4 + .9 * (.5 + .5 * np.cos((an - a) * 26)) * -3 * smooth(6, 0, R - q); over((R - q) * 4 + .5, light(np.repeat(np.repeat(bd[None, None], S, 0), S, 1), hg, .28, 14, .45))
        Rt = 20.5; sk = 1 + ((.22 * np.cos(2 * an - 1.1) + .08 * np.cos(5 * an + .4) + .02 * np.sin(q * 9)) if top in ("steel", "gold") else -.10 * v / 20); c = topcol * sk[..., None]; hg = smooth(0, 2, Rt - q) * 2 * 4; over((Rt + .8 - q) * 4 + .5, bd[None, None] * .35 * np.ones((S, S, 1), F)); over((Rt - q) * 4 + .5, light(c.astype(F), hg, .4, 16, .5))
        la, lb = u * math.sin(a) - v * math.cos(a), u * math.cos(a) + v * math.sin(a); dark = top in ("steel",) or (top == "plain" and float(bd.mean()) > .6 and float(p.mean()) > .75); pc = c3("141414") if dark else p; over(np.minimum((1.7 - np.abs(lb)) * 4, np.minimum((la - 6) * 4, (19 - la) * 4)) + .5, pc * np.ones((S, S, 1), F)); over(np.minimum((1.4 - np.abs(lb)) * 4, np.minimum((la - 22) * 4, (26.5 - la) * 4)) + .5, (p if float(np.abs(p - bd).mean()) > .2 else c3("141414")) * np.ones((S, S, 1), F))
        im = Image.fromarray((np.dstack([np.clip(col, 0, 1), np.clip(al, 0, 1)]) * 255).astype(np.uint8), "RGBA"); out.paste(im.resize((D, D), Image.LANCZOS), (0, n * D))
    out.save(path)
