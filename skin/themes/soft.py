"""Atmospheric themes: aurora, ethereal, vaporwave, organic; a dark and a light one each. Clean glass panels and soft buttons
(Inter, like the Daylight family) over a painted background. Everything is computed here; uses real.py's noise and light."""
import math
import cv2, numpy as np
from PIL import Image, ImageDraw
from real import F, W, H, Z, OY, L, c3, blur, smooth, fbm, light, grid, Scene
I = ("inter", 500, 700)
SOFT = {
 "Borealis":    dict(font=I, bg="07121f", panel="0a1828", line="2f5060", ink="effaf7", dim="a9c2c9", lcd="040b14", a="62efb8", e="66cfff", t="b9a0ff", u="d6f07a", g="3fcf97", c="ff6f80", grey="2b4350", cap="223a48", seg_="f2fbf8", r=12, tint=.38, arc="66cfff"),
 "Daybreak":    dict(font=I, bg="f3ecfa", panel="ffffff", line="d9cfe8", ink="2a2342", dim="665d82", lcd="ffffff", a="7d55ea", e="0f82ad", t="c93d92", u="4a7f2c", g="1c8f6b", c="d63c50", grey="8d84a8", cap="fbf8ff", seg_="2a2342", r=12, tint=.36, arc="ff7ab8"),
 "Seraph":      dict(font=I, bg="0e0b1f", panel="15112b", line="463c68", ink="f8f3ff", dim="b7acd0", lcd="090716", a="f3aed4", e="9ad8ff", t="c3aeff", u="bdeab2", g="6fd6ae", c="ff7385", grey="3a3358", cap="312a4e", seg_="fbf7ff", r=14, tint=.38, arc="9ad8ff"),
 "Halo":        dict(font=I, bg="eceef6", panel="ffffff", line="cfd5e6", ink="29304a", dim="616a86", lcd="ffffff", a="4f74cf", e="12818f", t="9355c0", u="4d7c30", g="21896a", c="cf3f55", grey="848da8", cap="fafbff", seg_="29304a", r=14, tint=.34, arc="b48ae0"),
 "Plaza":       dict(font=I, bg="1a0a35", panel="1c0c3a", line="6a3a92", ink="fff2fc", dim="d0b0e2", lcd="0f0522", a="ff86d3", e="45e2f2", t="ab90ff", u="8ff2a6", g="3fd9ab", c="ff5f6a", grey="44266a", cap="3e2464", seg_="fff2fc", r=8, tint=.66, arc="45e2f2"),
 "Mirage":      dict(font=I, bg="f6d4e6", panel="fff6fb", line="e6bcd6", ink="3a2256", dim="705888", lcd="fffafd", a="d63a86", e="0b8b98", t="8450cf", u="43802f", g="1c9080", c="d8364e", grey="8f78a8", cap="fff8fc", seg_="3a2256", r=8, tint=.40, arc="2cc3cf"),
 "Abyss":       dict(font=I, bg="041619", panel="06191d", line="1f5257", ink="ecfaf6", dim="9fc4c1", lcd="020c0e", a="ff9e78", e="45e8d2", t="c5a2ff", u="c4ec6e", g="3ed19d", c="ff5f70", grey="1f4246", cap="1b3a3e", seg_="f0fbf8", r=16, tint=.52, arc="45e8d2"),
 "Chlorophyll": dict(font=I, bg="dfeccb", panel="fafdf2", line="c3d6ac", ink="1c2f1f", dim="51684f", lcd="fdfff8", a="2f8546", e="0b7f8a", t="8450b4", u="86700c", g="19806a", c="cb3b3b", grey="7b9072", cap="fbfef4", seg_="1c2f1f", r=16, tint=.52, arc="9ccc3c"),
}
def lerp(stops, t):   # colour along stops [(pos, hex)...]
    x = [s[0] for s in stops]; cs = np.array([c3(s[1]) for s in stops]); return np.stack([np.interp(t, x, cs[:, k]) for k in range(3)], -1).astype(F)
def screen(a, b): return 1 - (1 - np.clip(a, 0, 1)) * (1 - np.clip(b, 0, 1))
def stars(h, w, n, seed, ymax=1.0):
    r = np.random.default_rng(seed); s = np.zeros((h, w), F)
    for _ in range(n): x, y, q = r.uniform(0, w), r.uniform(0, h * ymax), r.pareto(2.6); cv2.circle(s, (int(x * 8), int(y * 8)), int(min(2.0, .55 + .35 * q) * 8 * Z / 2), float(min(1, .25 + .35 * q)), -1, cv2.LINE_AA, 3)
    return s + .6 * blur(s, 3 * Z)

def borealis(h, w):
    yy, xx = grid(h, w); u, v = xx / w, yy / h; a = lerp([(0, "050a1c"), (.45, "0a1a33"), (.8, "0d3040"), (1, "0a2a33")], v); a = a + (stars(h, w, 420, 4) * .75)[..., None]
    for k, (y0, amp, hh, seed, pow_, cols) in enumerate(((.60, .16, .52, 3, .95, ("39f5a0", "2fd6c0", "6a5cff", "c04bd8")), (.36, .12, .40, 9, .55, ("4af0b8", "3fb8ff", "8a5cff", "e060c8")), (.96, .10, .46, 14, .75, ("3df29a", "35d6d0", "5a78ff", "9a50e0")))):
        r = np.random.default_rng(seed); ph = r.uniform(0, 6.28, 4); base = y0 + amp * (np.sin(u * 5.2 + ph[0]) * .6 + np.sin(u * 11.0 + ph[1]) * .25 + np.sin(u * 2.1 + ph[2]) * .5); lean = u + (base - v) * .10 * math.sin(ph[3])   # rays lean a little
        ray1 = fbm(8, w * 2, 26 * Z, 999, 4, seed)[4]; ray2 = fbm(8, w * 2, 160 * Z, 999, 3, seed + 1)[4]; ix = np.clip(lean * w + w * .3, 0, w * 2 - 1).astype(int); rr = np.clip(.62 + .30 * ray1[ix], .08, 1.5) * np.clip(.65 + .42 * ray2[ix], 0, 1.5)
        d = (base - v) / hh; up = np.exp(-np.clip(d, 0, None) * 3.0) * smooth(1.35, .2, d); dn = np.exp(-(np.clip(-d, 0, None) / .045) ** 2); i = np.where(d >= 0, up, dn) * rr * pow_; c = lerp([(0, cols[0]), (.28, cols[1]), (.6, cols[2]), (1, cols[3])], np.clip(d, 0, 1)); a = screen(a, blur(c * i[..., None], 1.2 * Z)); a = screen(a, blur(c * i[..., None], 26 * Z) * .45)
    return a
def mesh(h, w, base, blobs, seed, warp=.09):   # soft overlapping fields of colour, stretched by a slow current
    yy, xx = grid(h, w); u, v = xx / w, yy / h; n1, n2 = fbm(h, w, 420 * Z, 260 * Z, 3, seed), fbm(h, w, 420 * Z, 260 * Z, 3, seed + 1); u2, v2 = u + warp * n1, v + warp * 1.4 * n2; a = np.ones((h, w, 3), F) * c3(base)
    for x, y, rx, ry, ang, c, k in blobs: t = math.radians(ang); p, q = (u2 - x) * math.cos(t) + (v2 - y) * math.sin(t), -(u2 - x) * math.sin(t) + (v2 - y) * math.cos(t); m = np.exp(-((p / rx) ** 2 + (q / ry) ** 2))[..., None] * k; a = a * (1 - m) + c3(c) * m
    return a
def daybreak(h, w):
    a = mesh(h, w, "f7eefb", [(.10, .10, .34, .40, 20, "a58bff", .85), (.42, .02, .34, .30, -10, "7fd8ff", .85), (.86, .12, .30, .42, 25, "ff9ccf", .85), (.98, .80, .36, .40, 0, "ffc48f", .85), (.55, .98, .42, .34, 8, "8fe9d2", .80), (.05, .92, .34, .40, -15, "ff9fc6", .75), (.55, .5, .22, .22, 0, "ffffff", .55)], 21)
    yy, xx = grid(h, w); q = yy / h + .16 * np.sin(xx / w * 5 + .5) + .05 * fbm(h, w, 500 * Z, None, 2, 5)
    for c0, wd, k in ((.18, .030, .30), (.30, .016, .22), (.80, .034, .28), (.92, .014, .20)): a = screen(a, np.exp(-((q - c0) / wd) ** 2)[..., None] * k * np.ones(3, F))
    return a
def veils(h, w, a, sheets, seed, k, add=True):
    """silk: hundreds of hair-thin curves, each a little different from the last, that fold where they crowd"""
    r = np.random.default_rng(seed); x = np.linspace(-.05, 1.05, 420)
    for (y0, amp, spread, cols, n, st) in sheets:
        p = r.uniform(0, 6.28, 8); f = r.uniform(.7, 1.5, 4); lay = np.zeros((h, w, 3), F); acc = np.zeros((h, w), F)
        for i in range(n):
            s = i / (n - 1); y = y0 + amp * (.55 * np.sin(x * 3.1 * f[0] + p[0] + s * 1.5) + .30 * np.sin(x * 6.3 * f[1] + p[1] - s * 2.3) + .14 * np.sin(x * 10.5 * f[2] + p[2] + s * 3.0)) + spread * (s - .5) * (1 + .9 * np.sin(x * 4.4 * f[3] + p[3] + s))
            m = np.zeros((h, w), np.uint8) if i % 14 == 0 else m; cv2.polylines(m, [np.stack([x * w * 8, y * h * 8], 1).astype(np.int32)], False, 255, 1, cv2.LINE_AA, 3)
            if i % 14 == 13 or i == n - 1: q = m.astype(F) / 255; e = .35 + .65 * math.sin(math.pi * s) ** .7; acc += q * e; lay += (q * e)[..., None] * lerp([(j / (len(cols) - 1), c) for j, c in enumerate(cols)], np.array(s))
        soft_ = blur(lay, 1.0 * Z) * .55 + lay * .45; glow = blur(lay, 10 * Z) * 1.0; t = (soft_ * k + glow * k * .9) * st
        a = screen(a, t) if add else a * (1 - np.clip(t, 0, .9)) if add is None else a + t
    return a
def seraph(h, w):
    a = mesh(h, w, "0c0a1d", [(.20, .15, .40, .40, 10, "2b2160", .9), (.85, .30, .36, .50, 0, "3a1d4e", .9), (.55, .95, .50, .40, 0, "14305a", .9), (.02, .85, .3, .4, 0, "2a1a4c", .8)], 31); a = a + (stars(h, w, 160, 8) * .35)[..., None]
    return veils(h, w, a, [(.16, .20, .30, ("8fd0ff", "c9b0ff", "ffb7dd"), 260, 1.0), (.62, .22, .34, ("ffb0d8", "bfa6ff", "8fdcff"), 280, .85), (.95, .16, .26, ("a7e8ff", "d6c4ff", "ffd8c0"), 220, .8)], 12, .34)
def halo(h, w):
    a = mesh(h, w, "eef0f8", [(.12, .12, .36, .42, 0, "c9d8fb", .9), (.60, .0, .34, .34, 0, "e6d6fa", .9), (.95, .28, .30, .46, 0, "fbdfea", .9), (.72, .95, .42, .36, 0, "cfe9f2", .9), (.08, .92, .34, .36, 0, "e9dcf8", .9), (.45, .42, .24, .26, 0, "ffffff", .8)], 41)
    t = 1 - veils(h, w, np.zeros((h, w, 3), F), [(.14, .20, .30, ("a88a30", "9a7a20", "508a30"), 260, .85), (.58, .22, .34, ("308a68", "8a6a18", "a87a2a"), 280, .75), (.93, .16, .26, ("7a8a20", "308a80", "a0702a"), 220, .75)], 12, .20); w_ = veils(h, w, np.zeros((h, w, 3), F), [(.10, .20, .26, ("ffffff", "ffffff"), 180, 1.0), (.70, .22, .30, ("ffffff", "ffffff"), 200, 1.0)], 77, .30); return screen(a * t, w_ * .8)
def sun(a, cx, cy, R, top, bot, bands=8, glow=None, gk=.5):
    h, w = a.shape[:2]; yy, xx = grid(h, w); d = np.hypot(xx - cx, yy - cy) / R; m = 1 - smooth(1 - 1.5 / R, 1 + 1.5 / R, d); v = (yy - cy + R) / (2 * R); c = lerp([(0, top), (1, bot)], v); g = np.zeros((h, w), F)
    for i in range(bands): y = .46 + i * .54 / bands; th = .006 + .034 * (i + 1) / bands; g = np.maximum(g, 1 - smooth(th - .002, th + .002, np.abs(v - y - .03)))
    if glow: a = screen(a, c3(glow) * (np.exp(-(np.clip(d - .9, 0, None) / .55) ** 1.2) * gk)[..., None])
    m = (m * (1 - g))[..., None]; return a * (1 - m) + c * m
def floor(a, hz, vx, draw):   # draw(u, v, depth) on a plane that runs to the horizon hz (0..1)
    h, w = a.shape[:2]; yy, xx = grid(h, w); y0 = int(hz * h); q = (yy[y0 + 1:] + .5 - hz * h) / (h - hz * h); d = 1 / np.maximum(q, 1e-3); u = (xx[y0 + 1:] - vx * w) / w * d; a[y0 + 1:] = draw(a[y0 + 1:], u, d, q); return a
def ridge(a, hz, seed, col, amp, line=None):
    h, w = a.shape[:2]; r = np.random.default_rng(seed); n = 40; xs = np.linspace(0, w, n); ys = hz * h - np.abs(r.normal(0, 1, n)) * amp * h * (.35 + .65 * np.abs(np.linspace(-1, 1, n)) ** 1.2); top = np.interp(np.arange(w), xs, ys); yy, _ = grid(h, w); m = (smooth(-1, 1, yy - top) * (yy < hz * h))[..., None]; a = a * (1 - m) + c3(col) * m
    if line: g = np.exp(-((yy - top) / (1.1 * Z)) ** 2) * (yy < hz * h); a = screen(a, c3(line) * (g + blur(g, 5 * Z) * .9)[..., None])
    return a
def plaza(h, w):
    yy, xx = grid(h, w); v = yy / h; hz = .64; a = lerp([(0, "140634"), (.25, "3a0f66"), (.45, "8a1f8c"), (.60, "ff5fa0"), (.64, "ffa06a"), (1, "1a0636")], v); a = a + (stars(h, w, 260, 6, .42) * .7)[..., None]
    a = sun(a, .405 * w, .33 * h, .36 * h, "ffe06a", "ff3fa8", 8, "ff5fb0", .55); a = ridge(a, hz, 5, "2a0a52", .16, "45e2f2")
    def g(s, u, d, q):
        wd = .010; z = d * 1.6; lx = np.abs((u * 3.4 + .5) % 1 - .5) / 3.4 / d; lz = np.abs((z + .5) % 1 - .5) / 1.6; f = np.exp(-(lx / .0011) ** 2) + np.exp(-(lz / (.0042 * d * d * .55 + .0005)) ** 2) * np.exp(-d * .05); f2 = np.exp(-(lx / .006) ** 2) * .4 + np.exp(-(lz / (.02 * d * d * .55 + .001)) ** 2) * .3
        b = lerp([(0, "ff6ab0"), (.10, "7a1f8c"), (.4, "2a0a58"), (1, "14052e")], q); return screen(b, (c3("ff5fd2") * (1 - q)[..., None] + c3("45e2f2") * q[..., None]) * np.clip(f + f2, 0, 1)[..., None] * .95)
    return floor(a, hz, .405, g)
def cloud(a, cx, cy, sx, sy, seed, col, k):
    h, w = a.shape[:2]; yy, xx = grid(h, w); n = fbm(h, w, 90 * Z, 60 * Z, 6, seed, .58); e = 1 - np.sqrt(((xx / w - cx) / sx) ** 2 + ((yy / h - cy) / sy) ** 2); m = smooth(.0, .75, e + .28 * n) * k; s = smooth(-.5, .8, (yy / h - cy) / sy + .3 * n); c = c3(col[0]) * (1 - s)[..., None] + c3(col[1]) * s[..., None]; return a * (1 - m[..., None]) + c * m[..., None]
def mirage(h, w):
    yy, xx = grid(h, w); v = yy / h; hz = .66; a = lerp([(0, "9fd8f0"), (.22, "c9c6f5"), (.42, "f7c2e4"), (.60, "ffd7cf"), (.66, "fff0d8"), (1, "f3c8e6")], v); a = sun(a, .405 * w, .34 * h, .33 * h, "fff3b8", "ff8fc0", 7, "fff0d0", .35)
    for q in ((.08, .30, .26, .20, 3), (.88, .20, .30, .22, 8), (.66, .52, .26, .13, 14), (.20, .58, .30, .10, 19)): a = cloud(a, *q[:4], q[4], ("fffafd", "efb9e2"), .92)
    def g(s, u, d, q): c = (np.floor(u * 4.2) + np.floor(d * 2.1)) % 2; k = np.exp(-d * .10); b = lerp([(0, "ffe6dc"), (.3, "f9d3ea"), (1, "f7d0ee")], q); t = lerp([(0, "ffd8dc"), (.3, "8fdce0"), (1, "62cdd6")], q); return b * (1 - (c * k)[..., None]) + t * (c * k)[..., None]
    return floor(a, hz, .405, g)
def turing(h, w, f, k, steps, seed, scale):   # Gray-Scott reaction: the growth behind coral, brain and shell patterns
    gh, gw = int(h / scale), int(w / scale); r = np.random.default_rng(seed); U = np.ones((gh, gw), F); V = np.zeros((gh, gw), F)
    for _ in range(int(gh * gw / 260)): y, x = r.integers(0, gh - 6), r.integers(0, gw - 6); V[y:y + 5, x:x + 5] = .5; U[y:y + 5, x:x + 5] = .4
    K = np.array([[.05, .2, .05], [.2, -1, .2], [.05, .2, .05]], F)
    for _ in range(steps): R = U * V * V; U += .9 * cv2.filter2D(U, -1, K, borderType=cv2.BORDER_REFLECT) * 1.0 - R + f * (1 - U); V += .45 * cv2.filter2D(V, -1, K, borderType=cv2.BORDER_REFLECT) + R - (f + k) * V
    V = (V - V.min()) / (np.ptp(V) + 1e-6); return blur(cv2.resize(V, (w, h), interpolation=cv2.INTER_CUBIC), scale * .55)
def abyss(h, w):   # soft growth in deep water, lit from inside
    v = turing(h, w, .0545, .062, 4200, 5, 8.2); m = smooth(.10, .80, v); hg = np.sqrt(np.clip(m, 0, 1)) * 24 * Z; hg = blur(hg, 3 * Z)
    q = mesh(h, w, "0a4a50", [(.15, .1, .4, .5, 0, "0f6a68", 1), (.8, .15, .35, .5, 0, "24528a", 1), (.95, .9, .4, .5, 0, "5d3a86", .95), (.45, .95, .4, .5, 0, "0f7a6c", 1), (.05, .95, .3, .4, 0, "8a4258", .85)], 51)
    ao = np.clip(1 - .020 * (blur(hg, 14 * Z) - hg).clip(0), .74, 1); a = light(q * (.66 + .36 * m)[..., None] * ao[..., None], hg, .14, 7, .66); core = smooth(.45, 1, v) * np.clip(.40 + .45 * fbm(h, w, 260 * Z, None, 3, 7), 0, 1.2); gc = mesh(h, w, "3fe8cf", [(.8, .2, .3, .5, 0, "66b8ff", 1), (.95, .9, .35, .5, 0, "c997ff", 1), (.05, .9, .3, .4, 0, "ff9a86", 1)], 52); e = core[..., None] * gc
    return screen(screen(a, blur(e, 3 * Z) * .30), blur(e, 16 * Z) * .34)
def leaf(h, w):
    """a leaf against the light: midrib, side veins, a fine net between them"""
    yy, xx = grid(h, w); t = math.radians(-13); u, v = (xx - .5 * w) / w, (yy - .56 * h) / w; p = u * math.cos(t) + v * math.sin(t); n = -u * math.sin(t) + v * math.cos(t) + .035 * np.sin(p * 3.2 + .6); wb = .006 * fbm(h, w, 220 * Z, None, 3, 3); side = np.where(n > 0, .5, 0); an = np.abs(n); S = .098
    f = (p + wb - .62 * an ** .86 - .25 * an ** 2) / S + side; fr = f - np.floor(f); dv = np.minimum(fr, 1 - fr) * S * .82; wd = .0019 * np.clip(1 - an * 1.6, .25, 1); vein = np.exp(-(dv / wd) ** 2) * smooth(.0, .012, an); halo_ = np.exp(-(dv / (wd * 5)) ** 2) * .30; rib = np.exp(-(an / .0034) ** 2); ribh = np.exp(-(an / .015) ** 2) * .35
    rg = np.random.default_rng(4); g = 4; sd = cv2.Subdiv2D((-9, -9, w // g + 18, h // g + 18)); [sd.insert((float(a), float(b))) for a, b in zip(rg.uniform(0, w // g, 3600), rg.uniform(0, h // g, 3600))]; d = np.zeros((h, w), np.uint8); [cv2.polylines(d, [(q * g * 8).astype(np.int32)], True, 255, 1, cv2.LINE_AA, 3) for q in sd.getVoronoiFacetList([])[0]]; net = blur(d.astype(F) / 255, .8) * .55
    a = mesh(h, w, "a8d67c", [(.15, .1, .4, .5, 0, "d3ea98", 1), (.85, .12, .35, .5, 0, "7cc464", 1), (.5, .95, .5, .4, 0, "6dbb78", 1), (.97, .95, .3, .4, 0, "e6e38c", .9), (.03, .92, .3, .4, 0, "8ccf98", 1)], 61); quilt = np.sin(fr * math.pi); a = a * (.93 + .11 * quilt + .015 * fbm(h, w, 30 * Z, None, 3, 9))[..., None]
    k = np.clip(vein * .75 + halo_ * .6 + rib + ribh + net * .20 * (1 - vein), 0, 1)[..., None] * .72; return a * (1 - k) + c3("f7fcd2") * k
BASES = {"Borealis": borealis, "Daybreak": daybreak, "Seraph": seraph, "Halo": halo, "Plaza": plaza, "Mirage": mirage, "Abyss": abyss, "Chlorophyll": leaf}

GLASS = {"PROGRAM": [(24, 140, 476, 335), (516, 140, 740, 335), (24, 578, 1232, 126)], "PERFORM": [(24, 157, 1065, 274)], "SETUP": [(24, 96, 764, 142), (804, 96, 452, 466)]}
QUIET = {"PROGRAM": [(520, 494, 106, 20), (905, 494, 122, 20)], "PERFORM": [(40, 680, 1200, 18), (1112, 250, 116, 56)], "SETUP": []}   # text on the bare background: calm the picture softly around it
def scene(t, tab, base):
    s = Scene(base); lt = t.light; pan = c3(t.hexes["panel"]); soft_ = blur(s.a, 15 * Z)
    for x, y, w, h in QUIET[tab]: sl = s.win(x, y, w, h, 56); d = s.sdf(sl, x, y, w, h, 9); m = (1 - smooth(-10, 52, d))[..., None] * (.34 if lt else .62); s.a[sl] = s.a[sl] * (1 - m) + (soft_[sl] * .35 + pan * .65) * m
    for x, y, w, h in GLASS[tab]:
        R = t.r + 4; s.shadow(x, y, w, h, R, 0, 8, 13, .16 if lt else .42); sl = s.win(x, y, w, h, 2); d = s.sdf(sl, x, y, w, h, R); m = np.clip(.5 - d * Z, 0, 1)[..., None]; g = soft_[sl] * (1 - t.tint) + pan * t.tint; yy = np.mgrid[sl[0], sl[1]][0].astype(F); q = (yy / Z + OY - y) / h; g = g + ((.0 if lt else .03) * (1 - q))[..., None]
        e = np.exp(-((d + .9) / .75) ** 2)[..., None] * ((.75 - .35 * q) if lt else (.30 - .18 * q))[..., None]; g = g * (1 - e) + e; s.a[sl] = s.a[sl] * (1 - m) + g * m
    s.a = s.a / 1.06 if lt else s.a; return s.done(.03 if lt else .14)

# ---- glass buttons and light-ring knobs
def face(t, w, h, col, neutral, press, SS=3, r=None):
    gw, gh = w * SS, h * SS; yy, xx = np.mgrid[0:gh, 0:gw].astype(F); X, Y = (xx + .5) / SS, (yy + .5) / SS; r = min(t.r if r is None else r, h / 2 - 3)
    def sd(i, dy=0): qx = np.abs(X - w / 2) - (w / 2 - i - r); qy = np.abs(Y - h / 2 - dy) - (h / 2 - i - r); return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    d = sd(2.2); m = np.clip(.5 - d * SS, 0, 1); v = Y / h; c = np.array(col, F) / 255; lt = t.light; edge = np.clip(1.1 - np.abs(d + .6) * 1.6, 0, 1)
    if neutral: al = m * ((.80 if lt else .72) + (.12 if press else 0)); o = c * (np.ones_like(v) if lt else (1.62 - .34 * v))[..., None]; o = o * (.90 if press and lt else 1.25 if press else 1); hi = (.55 if lt else .42) * edge * (1 - .55 * v)
    else: al = m; o = (c + (1 - c) * .20)[None, None] * (1 - v)[..., None] + (c * .97)[None, None] * v[..., None]; o = o * (.88 if press else 1); hi = .32 * edge * (1 - v)
    o = o + hi[..., None] * (1 - o); al = np.maximum(al, m * hi); sh = np.clip(1 - smooth(-1, 2.6, sd(2.2, 1.0)), 0, 1) * (.16 if lt else .30) * (.6 if neutral else 1); sc = (c * .45 if not neutral else c3("3a3060") if lt else np.zeros(3, F)); A = al + sh * (1 - al); o = (o * al[..., None] + sc * (sh * (1 - al))[..., None]) / np.maximum(A, 1e-4)[..., None]
    return Image.fromarray((np.dstack([np.clip(o, 0, 1), np.clip(A, 0, 1)]) * 255).astype(np.uint8), "RGBA")
def knobs(t, path):
    N, D = 128, 78; S = D * 4; yy, xx = np.mgrid[0:S, 0:S].astype(F); u, v = (xx + .5) / 4 - 39, (yy + .5) / 4 - 39; q = np.hypot(u, v); an = np.arctan2(u, -v); out = Image.new("RGBA", (D, D * N), (0, 0, 0, 0)); a0, a1 = c3(t.hexes["arc"]), c3(t.hexes["a"]); lt = t.light; lim = math.radians(135); ink = c3(t.hexes["ink"]); one = np.ones((S, S, 1), F)
    def ends(a, R, wd): x, y = math.sin(a) * R, -math.cos(a) * R; return np.hypot(u - x, v - y) - wd / 2
    for n in range(N):
        a = -lim + 2 * lim * n / (N - 1); col = np.zeros((S, S, 3), F); al = np.zeros((S, S), F)
        def over(m, c): nonlocal col, al; m = np.clip(m, 0, 1); na = m + al * (1 - m); col = (c * m[..., None] + col * (al * (1 - m))[..., None]) / np.maximum(na, 1e-4)[..., None]; al = na
        def arc(b, R, wd): return np.minimum(np.where((an >= -lim) & (an <= b), np.abs(q - R) - wd / 2, 99), np.minimum(ends(-lim, R, wd), ends(b, R, wd)))
        over(np.clip(.5 - arc(lim, 33, 4) * 4, 0, 1) * (.16 if lt else .20), ink * one if lt else one); g = np.clip((an + lim) / (2 * lim), 0, 1)[..., None]; c = a0 * (1 - g) + a1 * g; d = arc(a, 33, 4)
        if not lt: over(np.exp(-(np.clip(d, 0, None) / 2.0) ** 2) * .42, c)
        over(.5 - d * 4, c); ds = np.hypot(u, v - 1.6) - 24.5; over((1 - smooth(-2, 4, ds)) * (.20 if lt else .38), (c3("3a3060") if lt else np.zeros(3, F)) * one); dd = q - 24.5; k = (v / 24.5 * .5 + .5)[..., None]; b = c3(t.hexes["cap"]); body = (1 - (1 - b) * .4) * (1 - k) + b * .95 * k if lt else np.clip(b * 1.55, 0, 1) * (1 - k) + b * .85 * k; over(.5 - dd * 4, body); over(np.clip(1.1 - np.abs(dd + .7) * 1.6, 0, 1) * (1 - k[..., 0]) * (.8 if lt else .38), one); over(.5 - ends(a, 16.5, 6.0) * 4, (a1 if lt else (1 - (1 - a1) * .75)) * one)
        out.paste(Image.fromarray((np.dstack([np.clip(col, 0, 1), np.clip(al, 0, 1)]) * 255).astype(np.uint8), "RGBA").resize((D, D), Image.LANCZOS), (0, n * D))
    out.save(path)
