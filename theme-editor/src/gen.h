/* The drawing engine: makes every picture of a StepRunner-8 skin from a recipe (styles and colours). A port of the skin's own
 * themes.py. Nothing is stored but skin.tbl (what is on each picture), the fonts and the page file TUI.json. */
typedef uint32_t Col;                                /* 0xRRGGBB */
typedef struct { int w, h; float *p; } Img;          /* premultiplied RGBA, 0..1 */
enum { FLAT, LINED, GLOW, RUBBER, KEY, TUBE, FROST, NKIND };
enum { B_PLAIN, B_GLOW, B_BRUSHED, B_WOOD, B_FADE, B_POWDER, B_WEAVE, B_GRID, B_BOREALIS, B_DAYBREAK, B_SERAPH, B_HALO, B_PLAZA, B_MIRAGE, B_ABYSS, B_LEAF, B_NEBULA, B_DUNE, B_CITYLIGHTS, B_LAGOON, B_ECLIPSE, B_SUMI, B_CONTOUR, B_LASER, NBACK };
enum { K_NONE, K_DISC, K_DARK, K_DOME, K_SOFT, K_METAL, K_CHROME, K_KNURL, K_SKIRT, K_FLUTED, K_RIM, K_PEARL, NBODY };
enum { R_NONE, R_THIN, R_THICK, R_NEON, R_LEDS, R_DOTS, R_PIE, R_TICKS, R_BAR, R_LIGHT, NRING };
enum { P_NONE, P_LINE, P_LONG, P_SPLIT, P_DOT, P_GLOWDOT, P_NOTCH, P_WEDGE, P_PEBBLE, NPTR };
enum { F_INTER, F_GROTESK, F_CHAKRA, F_BARLOW, F_JOST, F_MONO, NFONT };
static const char *const kind_n[] = { "FLAT", "OUTLINE", "NEON", "RUBBER PAD", "PIANO KEY", "GLASS TUBE", "FROSTED" };
static const char *const back_n[] = { "PLAIN", "COLOUR GLOW", "BRUSHED METAL", "WOOD SIDES", "FADE", "POWDER COAT", "CARBON WEAVE", "GRID", "NORTHERN LIGHTS", "DAWN COLOURS", "DARK SILK", "PALE SILK", "NEON SUNSET", "PASTEL CLOUDS", "CORAL", "LEAF", "GAS CLOUDS", "SAND DUNES", "CITY LIGHTS", "WATER", "BLACK SUN", "INK MOUNTAINS", "HEIGHT LINES", "LASER BEAMS" };
static const char *const picture_n[] = { "borealis", "daybreak", "seraph", "halo", "plaza", "mirage", "abyss", "chlorophyll", "nebula", "dune", "citylights", "lagoon", "eclipse", "sumi", "contour", "laser" };
static const char *const body_n[] = { "NO BODY", "FLAT DISC", "DARK DISC", "DOME", "SOFT RUBBER", "BRUSHED CAP", "CHROME", "KNURLED", "BAKELITE", "FLUTED", "RIM ONLY", "PEARL" };
static const char *const ring_n[] = { "NO RING", "THIN LINE", "THICK LINE", "NEON", "LED BARS", "LED DOTS", "PIE", "PRINTED TICKS", "WIDE BAND", "RING OF LIGHT" };
static const char *const ptr_n[] = { "NO POINTER", "LINE", "LONG LINE", "SPLIT LINE", "DOT", "LIT DOT", "NOTCH", "WEDGE", "BIG DOT" };
static const char *const font_n[] = { "INTER", "GROTESK", "CHAKRA", "BARLOW", "JOST", "MONO" };
static const char *const round_n[] = { "AS STYLE", "SQUARE", "SOFT", "ROUND", "PILL" };
typedef struct {                                     /* a palette and a style, as in themes.py */
    const char *name; int kind, font, r, back, body, ring, ptr; Col bg, panel, line, ink, dim, lcd, a, e, t, u, g, c, grey, off, offline, hot, ro, arc; float tint; int recol;   /* arc: where the ring of light starts; tint: how solid the glass over a picture is; recol: the picture takes the colour of bg */
} Pal;
#define NONE_C 0xff000000u
static const Pal PAL[] = {
#include "palettes.inc"
};
enum { T_AFTERHOURS = 8, T_RACK = 9, T_WALNUT = 10 };       /* places in palettes.inc */
_Static_assert(sizeof PAL / sizeof *PAL == NPAL, "NPAL");
/* One theme: four parts, each from a ready theme, with changes. NONE_C / -1 = as in that theme. */
enum { C_GROUND, C_PANEL, C_MAIN, C_STEP, C_TRACK, C_EUCL, C_IDLE, C_LIT, C_DARK, C_BODY, C_LIGHT, C_POINTER, NCOLA, C_IBACK = NCOLA, C_I1, C_I2, C_I3, NCOL };   /* the last four belong to the icon */
typedef struct { int bg, bt, st, kn; int back, hfont, bkind, bround, bfont, skind, sround, body, ring, ptr; int ic, isym, ishape, iground, ipaint, iedge; Col c[NCOL]; } Recipe;   /* ic: 0 = the icon goes with this theme, k = as theme k - 1 */
static Recipe recipe_of(int t) { Recipe r = { t, t, t, t, -1, -1, -1, 0, -1, -1, 0, -1, -1, -1, 0, -1, -1, -1, -1, -1, { 0 } }; for (int i = 0; i < NCOL; i++) r.c[i] = NONE_C; return r; }

/* ---- colours */
static Col mixc(Col a, Col b, float t) { Col r = 0; for (int s = 0; s < 24; s += 8) { float x = a >> s & 255, y = b >> s & 255; r |= (Col)(x + (y - x) * t + .5f) << s; } return r; }
static float lum(Col c) { return (.2126f * (c >> 16 & 255) + .7152f * (c >> 8 & 255) + .0722f * (c & 255)) / 255; }
static float rlum(Col c) { float r = 0; static const float k[] = { .0722f, .7152f, .2126f }; for (int i = 0; i < 3; i++) { float v = (c >> 8 * i & 255) / 255.f; r += k[i] * (v <= .03928f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f)); } return r; }
static float contrast(Col a, Col b) { float x = rlum(a), y = rlum(b); return x > y ? (x + .05f) / (y + .05f) : (y + .05f) / (x + .05f); }
static Col readable(Col c, Col on, float want) { Col to = rlum(on) > .18f ? 0 : 0xffffff; for (float t = 0; t < 1; t += .04f) { Col q = mixc(c, to, t); if (contrast(q, on) >= want) return q; } return to; }
#define WHITE 0xffffff

/* ---- drawing: shapes by distance, so edges are smooth without drawing larger */
static Img img_new(int w, int h) { Img m = { w, h, calloc((size_t)w * h * 4, sizeof(float)) }; if (!m.p) { lg("out of memory"); exit(1); } return m; }
static void img_free(Img *m) { free(m->p); m->p = 0; }
static void px(Img *m, int x, int y, Col c, float a) { if (a <= 0) return; if (a > 1) a = 1; float *p = m->p + ((size_t)y * m->w + x) * 4, q = 1 - a, k = a / 255; p[0] = p[0] * q + (c >> 16 & 255) * k; p[1] = p[1] * q + (c >> 8 & 255) * k; p[2] = p[2] * q + (c & 255) * k; p[3] = p[3] * q + a; }
static float sat(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float sd_rr(float x, float y, float x0, float y0, float x1, float y1, float r) { float hw = (x1 - x0) / 2, hh = (y1 - y0) / 2; if (r > hh) r = hh; if (r > hw) r = hw; float dx = fabsf(x - (x0 + hw)) - hw + r, dy = fabsf(y - (y0 + hh)) - hh + r; float ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0; return sqrtf(ox * ox + oy * oy) + fminf(fmaxf(dx, dy), 0) - r; }
#define EACH(m, X0, Y0, X1, Y1) for (int y = (int)fmaxf(0, floorf(Y0)), ye_ = (int)fminf((m)->h, ceilf(Y1)); y < ye_; y++) for (int x = (int)fmaxf(0, floorf(X0)), xe_ = (int)fminf((m)->w, ceilf(X1)); x < xe_; x++)
static void rr(Img *m, float x0, float y0, float x1, float y1, float r, Col c, float a) { EACH(m, x0, y0, x1, y1) px(m, x, y, c, a * sat(.5f - sd_rr(x + .5f, y + .5f, x0, y0, x1, y1, r))); }
static void rr_line(Img *m, float x0, float y0, float x1, float y1, float r, float w, Col c, float a) { EACH(m, x0, y0, x1, y1) { float d = sd_rr(x + .5f, y + .5f, x0, y0, x1, y1, r); px(m, x, y, c, a * (sat(.5f - d) - sat(.5f - d - w))); } }
static float soft(float d, float s) { float t = d / (s * 1.41421f); return .5f * erfcf(t); }
static void rr_soft(Img *m, float x0, float y0, float x1, float y1, float r, float s, Col c, float a) { float e = 3 * s; EACH(m, x0 - e, y0 - e, x1 + e, y1 + e) px(m, x, y, c, a * soft(sd_rr(x + .5f, y + .5f, x0, y0, x1, y1, r), s)); }
typedef struct { float t; Col c; } Stop;
static void rr_grad(Img *m, float x0, float y0, float x1, float y1, float r, const Stop *s, int n, float top, float bot) { EACH(m, x0, y0, x1, y1) { float t = (y + .5f - top) / (bot - top); int i = 0; while (i < n - 2 && t > s[i + 1].t) i++; px(m, x, y, mixc(s[i].c, s[i + 1].c, sat((t - s[i].t) / (s[i + 1].t - s[i].t))), sat(.5f - sd_rr(x + .5f, y + .5f, x0, y0, x1, y1, r))); } }
static void seg_line(Img *m, float ax, float ay, float bx, float by, float w, Col c, float a) { float dx = bx - ax, dy = by - ay, l = sqrtf(dx * dx + dy * dy); if (l < .01f) return; dx /= l; dy /= l; float e = w / 2 + 1; EACH(m, fminf(ax, bx) - e, fminf(ay, by) - e, fmaxf(ax, bx) + e, fmaxf(ay, by) + e) { float u = (x + .5f - ax) * dx + (y + .5f - ay) * dy, v = fabsf((y + .5f - ay) * dx - (x + .5f - ax) * dy), d = fmaxf(v - w / 2, fmaxf(-u, u - l)); px(m, x, y, c, a * sat(.5f - d)); } }
static void disc(Img *m, float cx, float cy, float r, Col c, float a) { EACH(m, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1) { float dx = x + .5f - cx, dy = y + .5f - cy; px(m, x, y, c, a * sat(.5f - (sqrtf(dx * dx + dy * dy) - r))); } }
static void ring(Img *m, float cx, float cy, float r, float w, Col c, float a) { EACH(m, cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1) { float dx = x + .5f - cx, dy = y + .5f - cy, d = sqrtf(dx * dx + dy * dy) - r; px(m, x, y, c, a * (sat(.5f - d) - sat(.5f - d - w))); } }
static void tri(Img *m, const float *v, Col c, float a) { float x0 = fminf(v[0], fminf(v[2], v[4])), x1 = fmaxf(v[0], fmaxf(v[2], v[4])), y0 = fminf(v[1], fminf(v[3], v[5])), y1 = fmaxf(v[1], fmaxf(v[3], v[5])); float s = (v[2] - v[0]) * (v[5] - v[1]) - (v[4] - v[0]) * (v[3] - v[1]) > 0 ? 1 : -1;
    EACH(m, x0 - 1, y0 - 1, x1 + 1, y1 + 1) { float d = 1e9f; for (int i = 0; i < 3; i++) { const float *p = v + i * 2, *q = v + (i + 1) % 3 * 2; float ex = q[0] - p[0], ey = q[1] - p[1], l = sqrtf(ex * ex + ey * ey); d = fminf(d, s * (ex * (y + .5f - p[1]) - ey * (x + .5f - p[0])) / l); } px(m, x, y, c, a * sat(d + .5f)); } }
static void over(Img *d, const Img *s, int ox, int oy) { for (int y = 0; y < s->h; y++) if (y + oy >= 0 && y + oy < d->h) for (int x = 0; x < s->w; x++) if (x + ox >= 0 && x + ox < d->w) { float *q = s->p + ((size_t)y * s->w + x) * 4, *p = d->p + ((size_t)(y + oy) * d->w + x + ox) * 4, k = 1 - q[3]; for (int i = 0; i < 4; i++) p[i] = p[i] * k + q[i]; } }

/* ---- text */
static stbtt_fontinfo gf[NFONT][2];
static const char *const font_file[NFONT][2] = { { "inter-500", "inter-700" }, { "space-grotesk-500", "space-grotesk-700" }, { "chakra-petch-500", "chakra-petch-700" }, { "barlow-condensed-500", "barlow-condensed-700" }, { "jost-500", "jost-700" }, { "share-tech-mono-400", "share-tech-mono-400" } };
static int gen_fonts(void) { char p[PATH_MAX]; for (int i = 0; i < NFONT; i++) for (int b = 0; b < 2; b++) { snprintf(p, sizeof p, "%s/fonts/%s.ttf", dir, font_file[i][b]); char *d = slurp(p, 0); if (!d || !stbtt_InitFont(&gf[i][b], (unsigned char *)d, 0)) { lg("font missing: %s", p); return -1; } } return 0; }
static int kern;                                      /* page labels are kerned, the writing on buttons is not */
static float kn_(stbtt_fontinfo *f, const char *s, int i, int n) { return kern && i + 1 < n ? stbtt_GetCodepointKernAdvance(f, (unsigned char)s[i], (unsigned char)s[i + 1]) : 0; }
static float gw(stbtt_fontinfo *f, float k, const char *s, int n, float tr) { float w = 0; int a, l; for (int i = 0; i < n; i++) { stbtt_GetCodepointHMetrics(f, (unsigned char)s[i], &a, &l); w += (a + kn_(f, s, i, n)) * k + tr; } return w; }
static void gtext(Img *m, stbtt_fontinfo *f, float k, float x, float base, const char *s, int n, float tr, Col c, float a)
{
    float by = floorf(base), sy = base - by;
    for (int i = 0; i < n; i++) {
        float fl = floorf(x); int w, h, bx, y0, ad, l; unsigned char *b = stbtt_GetCodepointBitmapSubpixel(f, k, k, x - fl, sy, (unsigned char)s[i], &w, &h, &bx, &y0);
        for (int j = 0; j < h; j++) for (int q = 0; q < w; q++) { int X = (int)fl + bx + q, Y = (int)by + y0 + j; if (b[j * w + q] && X >= 0 && X < m->w && Y >= 0 && Y < m->h) px(m, X, Y, c, a * b[j * w + q] / 255); }
        stbtt_FreeBitmap(b, 0); stbtt_GetCodepointHMetrics(f, (unsigned char)s[i], &ad, &l); x += (ad + kn_(f, s, i, n)) * k + tr;
    }
}
static void blur(Img *m, float s)
{
    int r = (int)ceilf(3 * s); float k[32], sum = 0; if (r > 15) r = 15; for (int i = -r; i <= r; i++) sum += k[i + r] = expf(-i * i / (2 * s * s)); for (int i = 0; i <= 2 * r; i++) k[i] /= sum;
    int n = m->w > m->h ? m->w : m->h; float *t = malloc(n * 4 * sizeof(float));
    for (int pass = 0; pass < 2; pass++) { int L = pass ? m->h : m->w, O = pass ? m->w : m->h; size_t st = pass ? (size_t)m->w * 4 : 4, so = pass ? 4 : (size_t)m->w * 4;
        for (int o = 0; o < O; o++) { float *p = m->p + o * so; for (int i = 0; i < L; i++) memcpy(t + i * 4, p + i * st, 16); for (int i = 0; i < L; i++) { float v[4] = { 0 }; for (int q = -r; q <= r; q++) { int j = i + q; if (j < 0 || j >= L) continue; for (int z = 0; z < 4; z++) v[z] += t[j * 4 + z] * k[q + r]; } memcpy(p + i * st, v, 16); } } }
    free(t);
}
static void glow_text(Img *m, stbtt_fontinfo *f, float k, float x, float base, const char *s, int n, float tr, Col c, float sg, float a) { int w = (int)gw(f, k, s, n, tr) + 24, h = 44, ox = (int)x - 12, oy = (int)base - 30; Img t = img_new(w, h); gtext(&t, f, k, x - ox, base - oy, s, n, tr, c, 1); blur(&t, sg); for (size_t i = 0; i < (size_t)w * h * 4; i++) t.p[i] *= a; over(m, &t, ox, oy); img_free(&t); }
/* the writing on a button: centred by its capitals, smaller if it does not fit */
static void write_on(Img *m, float ox, float oy, float W_, float H_, const char *s, int font, int bold, Col c, float size, float dy, Col glow)
{
    static const float fk[NFONT] = { .90f, .95f, 1, 1.18f, 1.04f, 1.05f }; size *= fk[font]; stbtt_fontinfo *f = &gf[font][bold]; const char *ln[3]; int len[3], n = 0, x0, y0, x1, y1; float wd[3], k, tr;
    for (const char *q = s; n < 3;) { const char *e = strstr(q, "\\n"); ln[n] = q; len[n++] = e ? (int)(e - q) : (int)strlen(q); if (!e) break; q = e + 2; }
    for (;;) { float px_ = floorf(size * 3) / 3; k = stbtt_ScaleForMappingEmToPixels(f, px_); tr = (font == F_INTER || font == F_MONO ? .02f : .06f) * size; float mx = 0; for (int i = 0; i < n; i++) { wd[i] = gw(f, k, ln[i], len[i], tr) - tr; if (wd[i] > mx) mx = wd[i]; } if (mx <= W_ - 8 || size < 8) break; size *= .94f; }
    stbtt_GetCodepointBox(f, 'H', &x0, &y0, &x1, &y1); float asc = (y1 - y0) * k;
    for (int i = 0; i < n; i++) { float x = ox + (W_ - wd[i]) / 2, y = oy + H_ / 2 + dy + (i - (n - 1) / 2.f) * size * 1.12f + asc / 2; if (glow != NONE_C) glow_text(m, f, k, x, y, ln[i], len[i], tr, glow, 1.6f, .8f); gtext(m, f, k, x, y, ln[i], len[i], tr, c, 1); }
}
/* a label of the page: cy = middle of the line, as a browser places it */
static void label(Img *m, float cx, float cy, float size, int bold, float sp, int al, Col c, int font, int glow, const char *s)
{
    stbtt_fontinfo *f = &gf[font][bold]; float k = stbtt_ScaleForMappingEmToPixels(f, size); int a, d, g, n = (int)strlen(s); stbtt_GetFontVMetrics(f, &a, &d, &g); kern = 1; float w = gw(f, k, s, n, sp), x = cx - (al == 1 ? w / 2 : al == 2 ? w : 0), y = cy + (a + d) * k / 2;
    if (glow) glow_text(m, f, k, x, y, s, n, sp, c, 3, 1); gtext(m, f, k, x, y, s, n, sp, c, 1); kern = 0;
}

/* ---- the parts of the theme being drawn */
static int mixed, on_page;                           /* mixed: not one of the ready themes as it is, so text is checked against what is under it */
static Pal GB, BT, ST, KN;                           /* background, buttons, steps, knobs */
static const int rounds[] = { -1, 1, 5, 12, 99 };
static Col on_col(Col c, int light) { return lum(c) > (light ? .56f : .42f) ? 0x141210 : WHITE; }
static int is_pic(void) { return GB.back >= B_BOREALIS; }
static int light(const Pal *s) { return lum(s->bg) > .5f; }
static void use_recipe(const Recipe *r)
{
#define SET(P, F, V) do { if ((V) != NONE_C) P.F = (V); } while (0)
    mixed = r->bg != r->bt || r->bg != r->st || r->bg != r->kn || r->back >= 0; for (int i = 0; i < NCOLA; i++) mixed |= r->c[i] != NONE_C;
    GB = PAL[r->bg]; BT = PAL[r->bt]; ST = PAL[r->st]; KN = PAL[r->kn]; const Col *c = r->c;
    if (r->back >= 0 && r->back != GB.back) { GB.back = r->back; if (is_pic()) for (int i = 0; i < NPAL; i++) if (PAL[i].back == r->back) { Pal o = PAL[i]; GB.bg = o.bg; GB.panel = o.panel; GB.line = o.line; GB.ink = o.ink; GB.dim = o.dim; GB.lcd = o.lcd; GB.off = o.off; GB.offline = o.offline; GB.tint = o.tint; GB.ro = NONE_C; } }   /* a picture brings the colours that can be read on it */
    if (r->hfont >= 0) GB.font = r->hfont;
    GB.recol = c[C_GROUND] != NONE_C; if (GB.recol || c[C_PANEL] != NONE_C) GB.tint = fmaxf(GB.tint, .66f);
    if (c[C_GROUND] != NONE_C || c[C_PANEL] != NONE_C) {   /* everything written on it is worked out again so that it can be read */
        if (c[C_GROUND] != NONE_C) { GB.bg = c[C_GROUND]; GB.panel = mixc(GB.bg, lum(GB.bg) > .5f ? 0xffffff : 0xffffff, lum(GB.bg) > .5f ? .5f : .055f); }
        SET(GB, panel, c[C_PANEL]); int lt = lum(GB.panel) > .45f; Col far = lt ? 0x000000 : 0xffffff;
        GB.ink = readable(mixc(GB.panel, far, .86f), GB.panel, 9); GB.dim = readable(mixc(GB.panel, far, .52f), GB.panel, 4.5f); GB.line = mixc(GB.panel, far, .16f);
        GB.lcd = lt ? mixc(GB.panel, 0xffffff, .8f) : mixc(GB.panel, 0, .48f); GB.off = mixc(GB.panel, far, .09f); GB.offline = mixc(GB.panel, far, .22f); GB.ro = NONE_C;
    }
    if (r->bkind >= 0) { BT.kind = r->bkind; for (int i = 0; i < NPAL; i++) if (PAL[i].kind == r->bkind) { BT.r = PAL[i].r; break; } }
    if (r->bround) BT.r = rounds[r->bround];
    if (r->bfont >= 0) BT.font = r->bfont;
    SET(BT, a, c[C_MAIN]); SET(BT, e, c[C_STEP]); SET(BT, t, c[C_TRACK]); SET(BT, u, c[C_EUCL]);
    if (c[C_IDLE] != NONE_C) { BT.grey = c[C_IDLE]; BT.off = mixc(c[C_IDLE], GB.bg, .35f); BT.offline = mixc(c[C_IDLE], WHITE, .1f); if ((r->bkind >= 0 ? r->bkind : BT.kind) == FROST) BT.off = c[C_IDLE]; }
    if (r->skind >= 0) { ST.kind = r->skind; for (int i = 0; i < NPAL; i++) if (PAL[i].kind == r->skind) { ST.r = PAL[i].r; break; } }
    if (r->sround) ST.r = rounds[r->sround];
    if (c[C_LIT] != NONE_C) { ST.a = c[C_LIT]; ST.hot = NONE_C; }
    if (c[C_DARK] != NONE_C) { ST.off = c[C_DARK]; ST.offline = mixc(c[C_DARK], lum(c[C_DARK]) > .5f ? 0 : WHITE, .14f); ST.dim = mixc(c[C_DARK], lum(c[C_DARK]) > .5f ? 0 : WHITE, .5f); }
    if (r->bt != r->st || c[C_STEP] != NONE_C || c[C_TRACK] != NONE_C || c[C_EUCL] != NONE_C) { ST.e = BT.e; ST.t = BT.t; ST.u = BT.u; }   /* the colours of the edit modes are the same on steps and buttons */
    ST.font = BT.font;
    if (r->body >= 0) KN.body = r->body;
    if (r->ring >= 0) KN.ring = r->ring;
    if (r->ptr >= 0) KN.ptr = r->ptr;
    SET(KN, a, c[C_LIGHT]);
    if (GB.bg != BT.bg || GB.panel != BT.panel) { Col i = BT.ink; BT.bg = GB.bg; BT.panel = GB.panel; if (BT.kind == LINED || BT.kind == TUBE) { BT.off = mixc(GB.panel, 0, .15f); BT.ink = GB.ink; if (BT.kind == LINED) BT.grey = c[C_IDLE] != NONE_C ? c[C_IDLE] : GB.dim; } else BT.ink = i; }
    if (GB.bg != ST.bg) { ST.bg = GB.bg; ST.panel = GB.panel; if (ST.kind == LINED && c[C_DARK] == NONE_C) { ST.off = mixc(GB.bg, GB.ink, .04f); ST.offline = GB.offline; ST.grey = GB.dim; ST.ink = GB.ink; } }
}
static Col text_col(const Img *m, float x, float y, Col c, float want)
{
    if (!mixed) return c; if (is_pic()) want *= 1.5f;
    Col u = on_page ? GB.bg : GB.panel; int X = (int)x, Y = (int)y; if (X >= 0 && Y >= 0 && X < m->w && Y < m->h) { const float *p = m->p + ((size_t)Y * m->w + X) * 4; if (p[3] > .99f) u = (Col)(p[0] * 255) << 16 | (Col)(p[1] * 255) << 8 | (Col)(p[2] * 255); }
    return readable(c, u, want);
}
static Col readout_col(void) { return GB.ro == NONE_C || GB.ro == GB.a ? mixed ? readable(BT.a, GB.lcd, 3) : BT.a : GB.ro; }

/* ---- one control */
static float smooth(float a, float b, float x) { float t = sat((x - a) / (b - a)); return t * t * (3 - 2 * t); }
static void frost(Img *m, const Pal *s, float X, float Y, float W_, float H_, Col col, int neutral, int press)      /* glass: idle ones can be seen through */
{
    int lt = light(s); float r = fminf(s->r, H_ / 2 - 3), c[3] = { (col >> 16 & 255) / 255.f, (col >> 8 & 255) / 255.f, (col & 255) / 255.f }; static const float ls[3] = { .227f, .188f, .376f };
    EACH(m, X, Y, X + W_, Y + H_) {
        float near_ = fabsf(sd_rr(x + .5f, y + .5f, X + 2.2f, Y + 2.2f, X + W_ - 2.2f, Y + H_ - 2.2f, r)); int n = near_ < 4.5f ? 3 : 1; float q[4] = { 0 };
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
            float u = x + (i + .5f) / n, w = y + (j + .5f) / n, v = (w - Y) / H_, d = sd_rr(u, w, X + 2.2f, Y + 2.2f, X + W_ - 2.2f, Y + H_ - 2.2f, r), k = sat(.5f - d * 3), e = 1.1f - fabsf(d + .6f) * 1.6f; e = sat(e); float al, hi, g;
            if (neutral) { al = k * ((lt ? .80f : .72f) + (press ? .12f : 0)); g = (lt ? 1 : 1.62f - .34f * v) * (press ? lt ? .90f : 1.25f : 1); hi = (lt ? .55f : .42f) * e * (1 - .55f * v); } else { al = k; g = press ? .88f : 1; hi = .32f * e * (1 - v); }
            al = fmaxf(al, k * hi); float sh = sat(1 - smooth(-1, 2.6f, sd_rr(u, w - 1, X + 2.2f, Y + 2.2f, X + W_ - 2.2f, Y + H_ - 2.2f, r))) * (lt ? .16f : .30f) * (neutral ? .6f : 1) * (1 - al);
            for (int z = 0; z < 3; z++) { float o = neutral ? c[z] * g : ((c[z] + (1 - c[z]) * .20f) * (1 - v) + c[z] * .97f * v) * g; o = sat(o + hi * (1 - o)); q[z] += o * al + (neutral ? lt ? ls[z] : 0 : c[z] * .45f) * sh; } q[3] += al + sh;
        }
        float *p = m->p + ((size_t)y * m->w + x) * 4, f = 1.f / (n * n), k = 1 - q[3] * f; for (int z = 0; z < 4; z++) p[z] = p[z] * k + q[z] * f;
    }
}
static void face(Img *m, const Pal *s, float X, float Y, float W_, float H_, Col col, int lit, int press, float in, int glow, float fill)
{
    float x0 = X + in, y0 = Y + in, x1 = X + W_ - in, y1 = Y + H_ - in, R = fminf(s->r, floorf(H_ / 2)); int lt = light(s);
    switch (s->kind) {
    case FROST: frost(m, s, X, Y, W_, H_, col, !lit && col == s->off, press); break;
    case LINED: if (lit) rr(m, x0, y0, x1, y1, R, col, 1); else { rr(m, x0, y0, x1, y1, R, mixc(s->bg, col, press ? .22f : .07f), 1); rr_line(m, x0, y0, x1, y1, R, 1.4f, press ? col : mixc(s->bg, col, .75f), 1); } break;
    case FLAT: rr_soft(m, x0, y0 + 1, x1, Y + H_ - .3f, R, 1, lt ? 0x5a503c : 0, lt ? .28f : .5f); rr(m, x0, y0, x1, y1 - 1, R, press ? mixc(col, 0, .12f) : col, 1); break;
    case GLOW: if (lit) { float a = X + 2 * in, b = Y + 2 * in, c = X + W_ - 2 * in, d = Y + H_ - 2 * in; if (glow) rr_soft(m, a, b, c, d, R, 3, col, .9f); Stop g[] = { { 0, mixc(col, WHITE, .35f) }, { .5f, col }, { 1, mixc(col, col != s->t ? s->t : s->e, .35f) } }; rr_grad(m, a, b, c, d, R, g, 3, Y, Y + H_); }
        else { Stop g[] = { { 0, mixc(s->off, col, press ? .34f : .20f) }, { 1, mixc(s->off, col, .10f) } }; rr_grad(m, x0, y0, x1, y1, R, g, 2, Y, Y + H_); rr_line(m, x0, y0, x1, y1, R, 1, mixc(s->off, col, .62f), 1); } break;
    case RUBBER: { rr(m, X, Y, X + W_, Y + H_, R + 1, 0x121314, 1); seg_line(m, X + R, Y + H_ - .5f, X + W_ - R, Y + H_ - .5f, 1, 0x686b6f, 1); Col b = press ? mixc(col, 0, .08f) : col; Stop g[] = { { 0, mixc(b, WHITE, .16f) }, { .12f, mixc(b, WHITE, .04f) }, { .85f, mixc(b, 0, .10f) }, { 1, mixc(b, 0, .32f) } }; rr_grad(m, X + 2, Y + 2, X + W_ - 2, Y + H_ - 2, R, g, 4, Y, Y + H_);
        if (lit) { Col l = mixc(col, WHITE, .55f); EACH(m, X + 2, Y + 2, X + W_ - 2, Y + H_ - 2) { float u = (x + .5f - X - W_ / 2) / (W_ * .42f), v = (y + .5f - Y - H_ / 2) / (H_ * .48f); px(m, x, y, l, .75f * expf(-(u * u + v * v)) * sat(.5f - sd_rr(x + .5f, y + .5f, X + 2, Y + 2, X + W_ - 2, Y + H_ - 2, R))); } } break; }
    case KEY: { float dep = press ? 0 : 3, t = Y + 1 + (press ? 2 : 0), b = Y + H_ - 1 - dep; rr(m, X, Y + 1, X + W_, Y + H_, R, mixc(col, 0, .42f), 1); Stop g[] = { { 0, mixc(col, WHITE, .30f) }, { .35f, mixc(col, WHITE, .08f) }, { 1, mixc(col, 0, .06f) } }; rr_grad(m, X + 1, t, X + W_ - 1, b, R, g, 3, Y, Y + H_); seg_line(m, X + 1 + R, t + .5f, X + W_ - 1 - R, t + .5f, .5f, mixc(col, WHITE, .6f), 1); break; }
    default: { rr(m, x0, y0, x1, y1, R, s->off, 1); Col c = lit || press ? col : mixc(s->off, col, .5f); if (lit) { rr(m, x0, y0, x1, y1, R, mixc(s->off, col, fill), 1); EACH(m, X, Y, X + W_, Y + H_) { float d = sd_rr(x + .5f, y + .5f, x0, y0, x1, y1, R); px(m, x, y, col, soft(d, 2.2f) - soft(d + 2, 2.2f)); } } rr_line(m, x0, y0, x1, y1, R, lit ? 2 : 1, c, 1); } }
}
static Col ink_for(const Pal *s, Col c, int lit)
{
    int l = light(s); if (s->kind == FLAT || s->kind == RUBBER || s->kind == KEY || s->kind == FROST || (lit && s->kind != TUBE)) return on_col(c, l);
    Col i = s->kind == LINED ? readable(mixc(c, WHITE, .35f), s->bg, 3) : s->kind == GLOW ? mixc(c, WHITE, .72f) : mixc(c, WHITE, lit ? .45f : .30f);
    return mixed ? readable(i, s->kind == LINED ? mixc(s->bg, c, .07f) : s->kind == GLOW ? mixc(s->off, c, .15f) : lit ? mixc(s->off, c, .30f) : s->off, lit ? 4.0f : 5.5f) : i;
}
static float dy_of(const Pal *s) { return s->kind == KEY ? -1.5f : 0; }
static Col role(const Pal *s, const char *r) { static const char *n[] = { "a", "e", "t", "u", "g", "c", "grey" }; Col v[] = { s->a, s->e, s->t, s->u, s->g, s->c, s->grey }; for (int i = 0; i < 7; i++) if (!strcmp(r, n[i])) return v[i]; return s->grey; }
static void btn(Img *m, const Pal *s, float x, float y, float w, float h, const char *t, const char *r, int press, float size)
{
    int neutral = !strcmp(r, "grey") || !strcmp(r, "dimgrey"), dim = !strncmp(r, "dim", 3); Col col = !strcmp(r, "dimu") ? s->u : role(s, r), c; if (s->kind == FROST && neutral) col = s->off; c = dim ? mixc(col, s->panel, .62f) : col; int lit = !neutral && !dim;
    if (s->kind == RUBBER && neutral && !dim && col == PAL[T_RACK].grey) c = 0x3e4044;
    face(m, s, x, y, w, h, c, lit, press, 1.5f, h > 30, .30f);
    if (*t) write_on(m, x, y, w, h, t, s->font, 1, dim ? mixc(s->dim, s->panel, .35f) : ink_for(s, c, lit), size, dy_of(s), s->kind == TUBE && lit ? col : NONE_C);
}
static Col seg_col(const Pal *s, int on) { Col of[] = { s->off, s->grey, s->grey, s->off == 0x26272a ? 0x303235 : s->off, s->off == PAL[T_WALNUT].off ? 0xf0e8d4 : s->off, s->grey, s->off }, n[] = { s->ink, s->ink, s->t, 0xeceae2, light(s) ? 0x3a3026 : 0xf4ecd8, s->a, s->ink }; return on ? s->kind == FLAT && contrast(s->ink, s->off) < 2 ? (lum(s->off) > .5f ? 0x24262b : 0xf1efea) : n[s->kind] : of[s->kind]; }
static Col seg_ink(const Pal *s, int on) { Col c = seg_col(s, on); if (on || s->kind == FROST) return ink_for(s, c, 1); if (s->kind == RUBBER && lum(c) < .42f) return 0xd6d6d2; if (s->kind == FLAT || s->kind == KEY || s->kind == RUBBER) return contrast(s->ink, c) >= 3 ? s->ink : on_col(c, 0); return ink_for(s, c, 0); }
static void seg(Img *m, const Pal *s, float x, float y, float w, float h, const char *t, int on) { face(m, s, x, y, w, h, seg_col(s, on), on, 0, 1, 1, .30f); if (*t) write_on(m, x, y, w, h, t, s->font, 1, seg_ink(s, on), 14, dy_of(s), s->kind == TUBE && on ? seg_col(s, 1) : NONE_C); }
static Col deep(const Pal *s, Col c) { float n = 0; while (c != s->a && 1.05f / (rlum(mixc(c, 0, n)) + .05f) < 3.6f && n < .5f) n += .01f; return n > 0 ? mixc(c, 0, n) : c; }
static void segm(Img *m, const Pal *s, float w, float h, const char *t, int on)
{
    if (!on) { face(m, s, 0, 0, w, h, deep(s, s->c), 1, 0, 1, 1, .30f); write_on(m, 0, 0, w, h, t, s->font, 1, WHITE, 14, dy_of(s), NONE_C); return; }
    if (s->kind == GLOW || s->kind == TUBE) { face(m, s, 0, 0, w, h, s->ink, 1, 0, 1, 1, .88f); write_on(m, 0, 0, w, h, t, s->font, 1, 0xb91418, 14, dy_of(s), NONE_C); return; }
    seg(m, s, 0, 0, w, h, "", 1); write_on(m, 0, 0, w, h, t, s->font, 1, lum(seg_col(s, 1)) > .5f ? 0xcd231c : 0xff5c52, 14, dy_of(s), NONE_C);
}
static void cellface(Img *m, const Pal *s, float x, float y, Col c, int on, Col bar, int low)
{
    float W_ = 68, H_ = 84; face(m, s, x, y, W_, H_, on ? c : s->off, on, 0, 2, 1, .72f); float r = fminf(s->r, 30);
    if (!on && s->kind != RUBBER && s->kind != KEY && s->kind != FROST) rr_line(m, x + 2, y + 2, x + W_ - 2, y + H_ - 2 - (s->kind == FLAT), r, 1, s->offline, 1);
    if (bar != NONE_C && s->kind == FROST) rr(m, x + 14, y + (low ? 66 : 9), x + 54, y + (low ? 72 : 15), 3, bar, 1);
    else if (bar != NONE_C) { float t = y + (low ? H_ - 18 : 9), in = r > 14 ? 16 : 11; if (r > 14) t += low ? -4 : 4; if (s->kind == GLOW || s->kind == TUBE) rr_soft(m, x + in, t, x + W_ - in, t + 8, 4, 3, bar, .9f); rr(m, x + in, t, x + W_ - in, t + 8, 4, bar, 1); }
}
static void cell(Img *m, const Pal *s, float x, float y, int st)
{
    int trig = st & 1, play = st & 2, sl = st & 4, mode = st >> 3; Col md[] = { s->a, s->e, s->t, s->u }, col = md[mode], c = s->hot != NONE_C && trig && play && !mode ? s->hot : trig && play ? mixc(col, WHITE, .62f) : trig ? col : mixc(s->dim, WHITE, light(s) ? .30f : .25f);
    cellface(m, s, x, y, c, trig || play, !play ? NONE_C : trig ? mixc(col, 0, .5f) : WHITE, 0);
    if (sl) rr_line(m, x + 2, y + 2, x + 66, y + 82, fminf(fmaxf(s->r, 4), 30), 4, s->kind == LINED || s->kind == TUBE ? s->ink : s->c, 1);
}
static void patcell(Img *m, const Pal *s, const char *t, int st)
{
    int l = light(s); Col p = mixc(s->a, l ? s->panel : WHITE, .55f), col = st == 2 ? s->a : p, bar = st == 2 ? WHITE : st == 3 ? s->grey : st == 4 ? l ? mixc(s->a, 0, .2f) : s->hot != NONE_C ? s->hot : s->a : NONE_C;
    cellface(m, s, 0, 0, st ? col : s->off, st > 0, bar, 1); write_on(m, 0, 0, 68, 84, t, s->font, 1, st ? s->kind == TUBE ? on_col(col, l) : ink_for(s, col, 1) : s->kind == FROST ? mixc(on_col(s->off, l), s->off, .38f) : contrast(s->dim, s->off) < 1.8f ? on_col(s->off, 0) : s->dim, 29, -6, NONE_C);
}
static void pad(Img *m, const Pal *s, const char *t, const char *r, int on, float size)
{
    Col of[] = { s->off, s->grey, s->grey, s->off == 0x26272a ? 0x2c2e31 : s->off, s->off, s->grey, s->off }, c = on ? role(s, r) : of[s->kind], i = on || s->kind == FROST ? ink_for(s, c, 1) : s->kind == RUBBER && lum(c) < .42f ? 0xcecfcd : s->kind == FLAT || s->kind == KEY || s->kind == RUBBER ? contrast(s->ink, c) >= 3 ? s->ink : on_col(c, 0) : ink_for(s, c, 0);
    face(m, s, 0, 0, 140, 64, c, on, 0, 1.5f, 1, .30f); write_on(m, 0, 0, 140, 64, t, s->font, 1, i, size * .92f, dy_of(s), s->kind == TUBE && on ? c : NONE_C);
}
static void arrow(Img *m, float cx, float cy, float hw, float hh, int left, Col c) { float d = left ? 1 : -1, v[] = { cx - d * hw, cy, cx + d * hw, cy - hh, cx + d * hw, cy + hh }; tri(m, v, c, 1); }
static float grad_(int back) { static const float r[] = { 9, 8, 5, 4, 9, 9, 5, 2 }; return back >= B_BOREALIS ? 5 : r[back]; }
static float box_r(void) { return GB.back == B_PLAIN && (GB.kind == LINED || GB.kind == TUBE) ? 2 : grad_(GB.back); }
static void tile(Img *m, float x, float y, int st)
{
    float r = fminf(GB.r, 14); int on = st >= 2; char t[8]; Col a = BT.a;
    if (!st && is_pic()) { frost(m, &GB, x, y, 172, 72, mixc(GB.panel, GB.off, .6f), 0, 0); return; }
    if (!st) { rr(m, x + 2, y + 2, x + 170, y + 70, r, mixc(GB.panel, GB.bg, .5f), 1); rr_line(m, x + 2, y + 2, x + 170, y + 70, r, 1, mixc(GB.panel, GB.line, .6f), 1); return; }
    rr(m, x + 1, y + 1, x + 171, y + 71, r + 1, on ? mixc(GB.lcd, a, lum(GB.lcd) < .5f ? .22f : .14f) : GB.lcd, 1); rr_line(m, x + 1, y + 1, x + 171, y + 71, r + 1, on ? 3 : 1, on ? a : GB.offline, 1);
    if (on) { snprintf(t, sizeof t, st == 10 ? "PAN" : "CC %d", st - 1); face(m, &BT, x + 106, y + 40, 58, 24, a, 1, 0, 1.5f, 0, .30f); write_on(m, x + 106, y + 40, 58, 24, t, BT.font, 1, ink_for(&BT, a, 1), 14, dy_of(&BT), NONE_C); }
}

/* ---- the page: P = one primitive from skin.tbl */
static void prim(Img *m, char *p)
{
    char *f[12]; int n = 0; char *q = p; while (n < 12) { f[n++] = q; q = strchr(q, ','); if (!q) break; *q++ = 0; }
#define N_(i) ((float)atof(f[i]))
    float r = box_r(); int tube = GB.kind == TUBE && GB.back == B_PLAIN;
    switch (p[0]) {
    case 'T': { Col c = !strcmp(f[7], "dim") ? GB.dim : !strcmp(f[7], "ink") ? GB.ink : !strcmp(f[7], "warn") ? light(&GB) ? 0xc81e1e : 0xff5c52 : !strcmp(f[7], "rec") ? is_pic() ? BT.c : 0xc83030 : role(&BT, f[7]); c = text_col(m, N_(1), N_(2), c, !strcmp(f[7], "ink") ? 4.5f : 3); for (char *z = f[8]; (z = strstr(z, " ;"));) { *z = ','; memmove(z + 1, z + 2, strlen(z + 1)); } label(m, N_(1), N_(2), N_(3), atoi(f[4]) >= 700, N_(5), atoi(f[6]), c, GB.font, tube, f[8]); break; }
    case 'R': rr(m, N_(1), N_(2), N_(1) + N_(3), N_(2) + N_(4), r, GB.lcd, !is_pic() ? 1 : light(&GB) ? .62f : .55f); rr_line(m, N_(1) - .5f, N_(2) - .5f, N_(1) + N_(3) + .5f, N_(2) + N_(4) + .5f, r, 1, GB.line, is_pic() ? .35f : 1); break;
    case 'V': { float x = N_(1), y = N_(2), v[] = { x - 9, y - 4, x + 9, y - 4, x, y + 6 }; tri(m, v, readout_col(), 1); break; }
    case 'F': if (is_pic()) { seg_line(m, N_(1) + 18, N_(2) + 36.5f, N_(1) + N_(3) - 18, N_(2) + 36.5f, 1, GB.line, 1); break; } rr(m, N_(1), N_(2), N_(1) + N_(3), N_(2) + N_(4), r, GB.panel, GB.back == B_GLOW ? .72f : 1); rr_line(m, N_(1), N_(2), N_(1) + N_(3), N_(2) + N_(4), r, 1.5f, GB.line, 1); seg_line(m, N_(1) + 18, N_(2) + 36.5f, N_(1) + N_(3) - 18, N_(2) + 36.5f, 1, GB.line, 1); break;
    case 'G': if (is_pic()) break; rr(m, N_(1), N_(2), N_(1) + N_(3), N_(2) + N_(4), fminf(GB.r, 14), GB.panel, 1); rr_line(m, N_(1), N_(2), N_(1) + N_(3), N_(2) + N_(4), fminf(GB.r, 14), 1, GB.line, 1); break;
    case 'H': rr_line(m, N_(1), N_(2), N_(1) + N_(3), N_(2) + N_(4), 8, 3, GB.ink, 1); break;
    case 'I': rr(m, N_(1) + 1, N_(2) + 1, N_(1) + N_(3) - 1, N_(2) + N_(4) - 1, GB.r + 1, BT.a, 36 / 255.f); rr_line(m, N_(1) + 1, N_(2) + 1, N_(1) + N_(3) - 1, N_(2) + N_(4) - 1, GB.r + 1, 3, BT.a, 1); break;
    case 'C': cell(m, &ST, N_(1), N_(2), atoi(f[3])); break;
    case 'D': tile(m, N_(1), N_(2), atoi(f[3])); break;
    case 'P': { int on = atoi(f[4]); float x = N_(1), y = N_(2); seg(m, &ST, x, y, 90, 44, f[3], on); if (atoi(f[5])) rr(m, x + 10, y + 38, x + 80, y + 41, 0, seg_ink(&ST, on), 1); break; }
    }
}
static uint32_t rs = 8; static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.f; }
static float gauss(void) { return (rnd() + rnd() + rnd() + rnd() + rnd() + rnd() - 3) * 1.4142f; }
/* a painted background (skin/pictures) with frosted glass where the panels are */
static float *soft_copy(const Img *m, int *w, int *h)  /* blurred by 15 pixels, at a quarter of the size */
{
    int W4 = m->w / 4, H4 = m->h / 4; Img q = img_new(W4, H4); for (int y = 0; y < H4; y++) for (int x = 0; x < W4; x++) { float *o = q.p + ((size_t)y * W4 + x) * 4; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { const float *p = m->p + ((size_t)(y * 4 + j) * m->w + x * 4 + i) * 4; for (int z = 0; z < 4; z++) o[z] += p[z] / 16; } }
    blur(&q, 3.7f); for (size_t i = 0; i < (size_t)W4 * H4; i++) { float a = q.p[i * 4 + 3]; for (int z = 0; z < 3; z++) q.p[i * 4 + z] /= a > .01f ? a : 1; } *w = W4; *h = H4; return q.p;
}
static void soft_at(const float *q, int w, int h, int x, int y, float *o) { float u = (x + .5f) / 4 - .5f, v = (y + .5f) / 4 - .5f; if (u < 0) u = 0; if (v < 0) v = 0; if (u > w - 1.001f) u = w - 1.001f; if (v > h - 1.001f) v = h - 1.001f; int i = (int)u, j = (int)v; float a = u - i, b = v - j; const float *p = q + ((size_t)j * w + i) * 4, *r = p + w * 4; for (int z = 0; z < 3; z++) o[z] = (p[z] * (1 - a) + p[z + 4] * a) * (1 - b) + (r[z] * (1 - a) + r[z + 4] * a) * b; }
static int bare;                                      /* 1: only the picture, for the icon */
static int picture(Img *m, int tab)
{
    static unsigned char *im; static int have = -1; char p[PATH_MAX]; int w, h, c, lt = light(&GB); float pn[3] = { (GB.panel >> 16 & 255) / 255.f, (GB.panel >> 8 & 255) / 255.f, (GB.panel & 255) / 255.f };
    if (have != GB.back) { if (im) stbi_image_free(im); have = -1; snprintf(p, sizeof p, "%s/skin/pictures/%s.jpg", dir, picture_n[GB.back - B_BOREALIS]); im = stbi_load(p, &w, &h, &c, 3); if (!im || w != m->w || h != m->h) { lg("picture missing: %s", p); if (im) stbi_image_free(im); im = 0; return -1; } have = GB.back; }
    size_t n = (size_t)m->w * m->h; float g[3] = { (GB.bg >> 16 & 255) / 255.f, (GB.bg >> 8 & 255) / 255.f, (GB.bg & 255) / 255.f }, mean = 0; if (GB.recol) { for (size_t i = 0; i < n; i++) mean += (.2126f * im[i * 3] + .7152f * im[i * 3 + 1] + .0722f * im[i * 3 + 2]) / 255; mean = fmaxf(mean / n, .02f); }
    for (size_t i = 0; i < n; i++) { float *q = m->p + i * 4, v[3] = { im[i * 3] / 255.f, im[i * 3 + 1] / 255.f, im[i * 3 + 2] / 255.f };
        if (GB.recol) { float l = (.2126f * v[0] + .7152f * v[1] + .0722f * v[2]) - mean; for (int z = 0; z < 3; z++) { float base = l > 0 ? g[z] + (1 - g[z]) * l * .55f + g[z] * l * .5f : g[z] * (1 + l / mean * .75f); v[z] = sat(base * .86f + (v[z] - mean) * .14f + g[z] * .14f); } }   /* its light and shade in the chosen colour */
        q[0] = v[0]; q[1] = v[1]; q[2] = v[2]; q[3] = 1; }
    if (bare) return 0;
    int sw, sh; float *sf = soft_copy(m, &sw, &sh), s[3];
    static const float glass[3][3][4] = { { { 24, 54, 476, 335 }, { 516, 54, 740, 335 }, { 24, 492, 1232, 126 } }, { { 24, 71, 1065, 274 } }, { { 24, 10, 764, 142 }, { 804, 10, 452, 466 } } }, quiet[3][2][4] = { { { 520, 408, 106, 20 }, { 905, 408, 122, 20 } }, { { 40, 594, 1200, 18 }, { 1112, 164, 116, 56 } }, { { 0 } } };
    for (int k = 0; k < 2; k++) { const float *b = quiet[tab][k]; if (b[2]) EACH(m, b[0] - 56, b[1] - 56, b[0] + b[2] + 56, b[1] + b[3] + 56) { float a = (1 - smooth(-10, 52, sd_rr(x + .5f, y + .5f, b[0], b[1], b[0] + b[2], b[1] + b[3], 9))) * (lt ? .34f : .62f), *q = m->p + ((size_t)y * m->w + x) * 4; soft_at(sf, sw, sh, x, y, s); for (int z = 0; z < 3; z++) q[z] = q[z] * (1 - a) + (s[z] * .35f + pn[z] * .65f) * a; } }
    for (int k = 0; k < 3; k++) { const float *b = glass[tab][k]; float R = GB.r + 4; if (!b[2]) continue;
        EACH(m, b[0] - 39, b[1] - 31, b[0] + b[2] + 39, b[1] + b[3] + 47) { float a = 1 - (lt ? .16f : .42f) * (1 - smooth(-13, 13, sd_rr(x + .5f, y + .5f - 8, b[0], b[1], b[0] + b[2], b[1] + b[3], R))), *q = m->p + ((size_t)y * m->w + x) * 4; for (int z = 0; z < 3; z++) q[z] *= a; }
        EACH(m, b[0] - 1, b[1] - 1, b[0] + b[2] + 1, b[1] + b[3] + 1) { float d = sd_rr(x + .5f, y + .5f, b[0], b[1], b[0] + b[2], b[1] + b[3], R), a = sat(.5f - d), v = (y + .5f - b[1]) / b[3], e = (d + .9f) / .85f, *q = m->p + ((size_t)y * m->w + x) * 4; if (a <= 0) continue; e = expf(-e * e) * (lt ? .75f - .35f * v : .30f - .18f * v) * .92f; soft_at(sf, sw, sh, x, y, s); for (int z = 0; z < 3; z++) { float o = s[z] * (1 - GB.tint) + pn[z] * GB.tint + (lt ? 0 : .03f * (1 - v)); q[z] = q[z] * (1 - a) + (o * (1 - e) + e) * a; } } }
    free(sf); rs = 3; for (int y = 0; y < m->h; y++) for (int x = 0; x < m->w; x++) { float u = ((x + .5f) / m->w - .42f) * 1.1f, v = ((y + .5f) / m->h - .30f) * 1.05f, f = (1.06f - (lt ? .03f : .14f) * (u * u + v * v)) / (lt ? 1.06f : 1), *q = m->p + ((size_t)y * m->w + x) * 4, z_ = gauss() * .5f / 255; for (int z = 0; z < 3; z++) q[z] = sat(q[z] * f + z_); }
    return 0;
}
static void ground(Img *m, int tab)
{
    if (is_pic()) { if (!picture(m, tab)) return; GB.back = B_PLAIN; }
    int W_ = m->w, H_ = m->h; rs = 8; float b[3] = { (GB.bg >> 16 & 255), (GB.bg >> 8 & 255), (GB.bg & 255) }, amp = .35f + lum(GB.bg); if (amp > 1) amp = 1; float *run = calloc(W_ + 240, sizeof(float));
    Col cl[3] = { 0x6e28aa, 0xaa325a, 0x1e3c96 }; if (GB.bg != PAL[T_AFTERHOURS].bg) { cl[0] = BT.t; cl[1] = BT.a; cl[2] = BT.e; }
    static const float cp[3][4] = { { 160, 60, 420, .42f }, { 1150, 560, 460, .34f }, { 700, 330, 520, .25f } };
    for (int y = 0; y < H_; y++) {
        float sum = 0, v = (float)y / (H_ - 1); if (GB.back == B_BRUSHED) { for (int x = 0; x < W_ + 240; x++) run[x] = gauss(); for (int x = 0; x < 240; x++) sum += run[x]; }
        for (int x = 0; x < W_; x++) {
            float c[3] = { b[0], b[1], b[2] }, d = 0;
            switch (GB.back) {
            case B_GLOW: for (int i = 0; i < 3; i++) { float u = (x - cp[i][0]) / cp[i][2], w = (y - cp[i][1]) / (cp[i][2] * .75f), g = expf(-(u * u + w * w)) * cp[i][3]; for (int k = 0; k < 3; k++) c[k] = c[k] * (1 - g) + (cl[i] >> (16 - 8 * k) & 255) * g; } d = gauss() * .8f; break;
            case B_BRUSHED: sum += run[x + 240] - run[x]; d = sum / 15.5f * 3 + 9 - 18 * v; break;
            case B_WOOD: d = gauss() * 1.6f + 3 - 7 * v; break;
            case B_FADE: d = (light(&GB) ? 14 : 22) * (.5f - v) + (rnd() - .5f); break;
            case B_POWDER: d = gauss() * (3 + 5 * amp); break;
            case B_WEAVE: { int i = x / 6 + y / 6, o = (x / 6) % 2 == (y / 6) % 2; float t = o ? (y % 6) / 5.f : (x % 6) / 5.f; d = (o ? 5 : -5) * (.6f + amp) + 9 * amp * (.5f - fabsf(t - .5f)) - (i % 4 == 0 ? 2 : 0); break; }
            case B_GRID: d = (x % 20 == 0 || y % 20 == 0) ? (light(&GB) ? -9 : 9) : 0; if (x % 100 == 0 || y % 100 == 0) d *= 2; break; }
            float *p = m->p + ((size_t)y * W_ + x) * 4; for (int k = 0; k < 3; k++) p[k] = sat((c[k] + d) / 255); p[3] = 1;
        }
    }
    free(run);
    if (GB.back == B_WOOD) for (int s = 0; s < 2; s++) { int x0 = s ? W_ - 18 : 0; for (int y = 0; y < H_; y++) for (int x = 0; x < 18; x++) { float g = sinf(x * .9f + 2.2f * sinf(y / 61.f + x0) + y / 190.f) + .5f * sinf(x * 2.1f + y / 37.f + 1.7f * sinf(y / 23.f)), n = gauss() * 2; float *p = m->p + ((size_t)y * W_ + x0 + x) * 4; p[0] = sat((104 + g * 15 + n) / 255); p[1] = sat((62 + g * 10 + n) / 255); p[2] = sat((34 + g * 6 + n) / 255); } seg_line(m, s ? W_ - 19 : 19, 0, s ? W_ - 19 : 19, H_, 2, 0x463220, 1); }
    if (GB.back == B_BRUSHED) { static const int q[4] = { 20, 70, 130, 45 }; for (int i = 0; i < 4; i++) { float x = i & 1 ? W_ - 12 : 12, y = i > 1 ? H_ - 14 : 14, t = q[i] * .0174533f; disc(m, x, y, 8, 0x222325, 1); disc(m, x, y, 7, 0x96989b, 1); seg_line(m, x - 6 * cosf(t), y - 6 * sinf(t), x + 6 * cosf(t), y + 6 * sinf(t), 2, 0x28292c, 1); } }
}

/* ---- knobs: a body, a ring that shows the value, and a pointer. Drawn at any size (R = 39 is the picture's half width). */
static Col knob_body_col(Col user) { static const Col d[NBODY] = { 0, 0, 0, 0x4a4d52, 0x2c2e31, 0xacacae, 0xc8ccd0, 0x2a2b2d, 0x1a1613, 0x1c1c1e, 0, 0 }; if (user != NONE_C) return user; if (KN.body == K_DISC) return light(&KN) ? WHITE : mixc(KN.panel, WHITE, .20f); if (KN.body == K_DARK || KN.body == K_PEARL) return KN.off; if (KN.body == K_RIM) return KN.offline; return d[KN.body]; }
static float ang_(float p) { return (-135 + 270 * p) * .0174533f; }
static void arc_band(Img *m, float cx, float cy, float r, float w, float a0, float a1, Col c, Col c2, float glow, float a)
{
    float e = r + glow * 3 + 1, am = (a0 + a1) / 2, ah = (a1 - a0) / 2; if (ah <= .001f) return;
    EACH(m, cx - e, cy - e, cx + e, cy + e) { float dx = x + .5f - cx, dy = y + .5f - cy, d = sqrtf(dx * dx + dy * dy), t = atan2f(dx, -dy), u = fabsf(t - am); if (u > 3.14159f) u = 6.28318f - u; float dr = fabsf(d - (r - w / 2)) - w / 2, da = (u - ah) * d; if (d < r - w - glow * 3 - 1) continue; float s = fmaxf(dr, da); if (dr > 0 && da > 0) s = sqrtf(dr * dr + da * da); px(m, x, y, c2 == c ? c : mixc(c, c2, sat((t - a0) / 4.712f)), a * (glow > 0 ? soft(s, glow) : sat(.5f - s))); }
}
static void knob_body(Img *m, float cx, float cy, float z, Col user)
{
    Col b = knob_body_col(user), hi = mixc(b, WHITE, .45f), lo = mixc(b, 0, .5f); float R = 0;
#define SHADOW(rad, a, o) do { R = (rad); EACH(m, cx - (R + 8) * z, cy - (R + 8) * z, cx + (R + 8) * z, cy + (R + 10) * z) { float dx = x + .5f - cx, dy = y + .5f - cy - (o) * z; px(m, x, y, 0, (a) * soft(sqrtf(dx * dx + dy * dy) - R * z, 2.2f * z)); } } while (0)
#define SHADE(rad, EXPR) EACH(m, cx - (rad) * z - 1, cy - (rad) * z - 1, cx + (rad) * z + 1, cy + (rad) * z + 1) { float dx = (x + .5f - cx) / z, dy = (y + .5f - cy) / z, d = sqrtf(dx * dx + dy * dy), an = atan2f(dy, dx); (void)an; Col q; EXPR; px(m, x, y, q, sat(.5f - (d - (rad)) * z)); }
    switch (KN.body) {
    case K_DISC: SHADOW(26, .30f, 2); disc(m, cx, cy, 26 * z, user != NONE_C ? mixc(b, lum(b) > .5f ? 0 : WHITE, .15f) : light(&KN) ? mixc(KN.line, WHITE, .1f) : mixc(KN.panel, WHITE, .32f), 1); disc(m, cx, cy, 25 * z, b, 1); break;
    case K_DARK: disc(m, cx, cy, 24 * z, user != NONE_C ? mixc(b, WHITE, .2f) : KN.offline, 1); disc(m, cx, cy, 23 * z, b, 1); break;
    case K_DOME: SHADOW(26, .5f, 3); SHADE(26, float l = expf(-((dx + 8) * (dx + 8) + (dy + 11) * (dy + 11)) / 210); q = mixc(mixc(b, 0, sat(d / 26) * .45f), WHITE, l * .55f)) ring(m, cx, cy, 26 * z, 1 * z, lo, .8f); break;
    case K_SOFT: SHADOW(27, .45f, 2); SHADE(27, q = mixc(b, dy < 0 ? WHITE : 0, sat((d - 21) / 6) * fabsf(dy) / 27 * .5f)) disc(m, cx, cy, 20 * z, mixc(b, 0, .12f), 1); ring(m, cx, cy, 20 * z, 1 * z, lo, .7f); break;
    case K_METAL: SHADOW(28, .6f, 3); disc(m, cx, cy, 29 * z, 0x141516, 1); for (int q = 0; q < 40; q++) { float t = q * .15708f; disc(m, cx + sinf(t) * 28.6f * z, cy - cosf(t) * 28.6f * z, 1.5f * z, 0x222325, 1); } SHADE(21, float v = 42 * cosf(2 * an - 1.1f) + 14 * cosf(5 * an + .4f); q = v > 0 ? mixc(b, WHITE, v / 83) : mixc(b, 0, -v / 172)) ring(m, cx, cy, 21 * z, 1 * z, 0x46484b, 1); break;
    case K_CHROME: SHADOW(27, .55f, 3); SHADE(27, float v = sinf(dy / 27 * 5.2f + .7f) * .5f + .5f; if (d > 23) v = 1 - v; q = v > .5f ? mixc(b, WHITE, (v - .5f) * 1.5f) : mixc(b, 0x101418, (.5f - v) * 1.5f)) ring(m, cx, cy, 23 * z, .8f * z, lo, .6f); ring(m, cx, cy, 27 * z, .8f * z, 0x202224, .9f); break;
    case K_KNURL: SHADOW(28, .5f, 3); SHADE(28, float k = sinf(an * 44) * .5f + .5f; q = d > 21 ? mixc(mixc(b, 0, .25f), WHITE, k * .28f * (1 - dy / 56)) : mixc(b, WHITE, .10f - dy / 21 * .10f)) ring(m, cx, cy, 21 * z, 1 * z, lo, .9f); break;
    case K_SKIRT: SHADOW(30, .42f, 3); disc(m, cx, cy, 31 * z, mixc(b, 0, .5f), 1); disc(m, cx, cy, 30 * z, b, 1); { Col c = mixc(b, WHITE, .10f); SHADE(21.5f, float l = expf(-((dx + 4) * (dx + 4) + (dy + 8.5f) * (dy + 8.5f)) / 130); q = mixc(c, 0x968674, l * .25f)) } break;
    case K_FLUTED: SHADOW(29, .5f, 3); EACH(m, cx - 31 * z, cy - 31 * z, cx + 31 * z, cy + 31 * z) { float dx = (x + .5f - cx) / z, dy = (y + .5f - cy) / z, d = sqrtf(dx * dx + dy * dy), an = atan2f(dy, dx), f = cosf(an * 12), e = 27.5f + 2 * f; px(m, x, y, d > 20 ? mixc(b, WHITE, sat((f + 1) * .16f * (1 - dy / 40))) : mixc(b, WHITE, .16f - dy / 20 * .1f), sat(.5f - (d - e) * z)); } ring(m, cx, cy, 20 * z, .9f * z, hi, .35f); break;
    case K_RIM: ring(m, cx, cy, 22 * z, 1 * z, b, 1); break;
    case K_PEARL: { int lt = lum(b) > .5f; EACH(m, cx - 30 * z, cy - 29 * z, cx + 30 * z, cy + 32 * z) { float dx = x + .5f - cx, dy = y + .5f - cy - 1.6f * z; px(m, x, y, lt ? 0x3a3060 : 0, (lt ? .20f : .38f) * (1 - smooth(-2, 4, sqrtf(dx * dx + dy * dy) / z - 24.5f))); }
        Col t = 0, u = mixc(b, 0, lt ? .05f : .15f); for (int i = 0; i < 24; i += 8) { float v = b >> i & 255; v = lt ? 255 - (255 - v) * .4f : v * 1.55f; t |= (Col)(v > 255 ? 255 : v) << i; }
        SHADE(24.5f, float k = dy / 49 + .5f; float e = sat(1.1f - fabsf(d - 23.8f) * 1.6f) * (1 - k) * (lt ? .8f : .38f); q = mixc(mixc(t, u, sat(k)), WHITE, sat(e))) break; } }
}
static void knob_value(Img *m, float cx, float cy, float z, float p)
{
    float an = ang_(p), a0 = ang_(0), a1 = ang_(1); Col a = KN.a, track = KN.body == K_DISC && light(&KN) ? KN.line : KN.offline;
    if (contrast(track, GB.panel) < 1.15f) track = mixc(GB.panel, GB.ink, .2f);
    switch (KN.ring) {
    case R_THIN: arc_band(m, cx, cy, 32 * z, 1.4f * z, a0, a1, track, track, 0, 1); arc_band(m, cx, cy, 32 * z, 3.2f * z, a0, an, a, a, 0, 1); break;
    case R_THICK: arc_band(m, cx, cy, 34 * z, 4 * z, a0, a1, track, track, 0, 1); arc_band(m, cx, cy, 34 * z, 4 * z, a0, an, a, a, 0, 1); break;
    case R_BAR: arc_band(m, cx, cy, 38 * z, 8 * z, a0, a1, track, track, 0, 1); arc_band(m, cx, cy, 38 * z, 8 * z, a0, an, a, a, 0, 1); break;
    case R_NEON: { Col s = KN.a == PAL[T_AFTERHOURS].a ? KN.t : mixc(KN.a, KN.t, .5f); arc_band(m, cx, cy, 33 * z, 4 * z, a0, a1, track, track, 0, 1); arc_band(m, cx, cy, 33 * z, 4 * z, a0, an, s, a, 2.4f * z, .9f); arc_band(m, cx, cy, 33 * z, 4 * z, a0, an, s, a, 0, 1); break; }
    case R_LEDS: case R_DOTS: { int n = KN.ring == R_LEDS ? 25 : 15; for (int g = 1; g >= 0; g--) for (int q = 0; q < n; q++) { float t = ang_(q / (n - 1.f)), s = sinf(t), k = -cosf(t); int on = q / (n - 1.f) <= p + .001f; if (g && !on) continue; Col c = on ? a : track; if (KN.ring == R_LEDS) { if (g) { EACH(m, cx + s * 31 * z - 8 * z, cy + k * 31 * z - 8 * z, cx + s * 31 * z + 8 * z, cy + k * 31 * z + 8 * z) { float u = (x + .5f - cx - s * 31 * z), v = (y + .5f - cy - k * 31 * z); px(m, x, y, c, .5f * soft(sqrtf(u * u + v * v) - 1.6f * z, 1.8f * z)); } } else seg_line(m, cx + s * 27 * z, cy + k * 27 * z, cx + s * 35 * z, cy + k * 35 * z, 2.6f * z, c, 1); } else if (g) EACH(m, cx + s * 34 * z - 8 * z, cy + k * 34 * z - 8 * z, cx + s * 34 * z + 8 * z, cy + k * 34 * z + 8 * z) { float u = (x + .5f - cx - s * 34 * z), v = (y + .5f - cy - k * 34 * z); px(m, x, y, c, .5f * soft(sqrtf(u * u + v * v) - 2 * z, 1.8f * z)); } else disc(m, cx + s * 34 * z, cy + k * 34 * z, 2.3f * z, c, 1); } break; }
    case R_LIGHT: { int lt = light(&GB); Col a0c = KN.arc ? KN.arc : KN.e; float R = 33 * z, hw = 2 * z;
        for (int g = 0; g < 3; g++) { if (g == 1 && lt) continue; float b = g ? an : a1; EACH(m, cx - 39 * z, cy - 39 * z, cx + 39 * z, cy + 39 * z) { float dx = x + .5f - cx, dy = y + .5f - cy, t = atan2f(dx, -dy), d = t >= a0 && t <= b ? fabsf(sqrtf(dx * dx + dy * dy) - R) : 1e9f; float ex = dx - sinf(a0) * R, ey = dy + cosf(a0) * R; d = fminf(d, sqrtf(ex * ex + ey * ey)); ex = dx - sinf(b) * R; ey = dy + cosf(b) * R; d = fminf(d, sqrtf(ex * ex + ey * ey)) - hw; if (d > 8 * z) continue;
            if (!g) px(m, x, y, lt ? GB.ink : WHITE, (lt ? .16f : .20f) * sat(.5f - d)); else { Col c = mixc(a0c, a, sat((t - a0) / (a1 - a0))); float q = fmaxf(d, 0) / (2 * z); px(m, x, y, c, g == 1 ? .42f * expf(-q * q) : sat(.5f - d)); } } } break; }
    case R_PIE: arc_band(m, cx, cy, 36 * z, 36 * z, a0, a1, track, track, 0, .45f); arc_band(m, cx, cy, 36 * z, 36 * z, a0, an, a, a, 0, 1); break;
    case R_TICKS: for (int q = 0; q < 11; q++) { float t = ang_(q / 10.f); seg_line(m, cx + sinf(t) * 34 * z, cy - cosf(t) * 34 * z, cx + sinf(t) * 38 * z, cy - cosf(t) * 38 * z, 1.3f * z, KN.body == K_METAL && !light(&GB) ? 0xcdcfd1 : GB.ink, 1); } break; }
}
static void knob_ptr(Img *m, float cx, float cy, float z, float p, Col user, Col bodyc)
{
    float an = ang_(p), s = sinf(an), k = -cosf(an), top = KN.body == K_SKIRT || KN.body == K_METAL ? 20 : KN.body == K_NONE ? 27 : 21; Col under = KN.body == K_NONE || KN.body == K_RIM ? KN.ring == R_PIE ? KN.a : GB.panel : knob_body_col(bodyc), c = user != NONE_C ? user : KN.body == K_METAL ? 0x18191b : KN.body == K_SKIRT ? 0xf4ecd8 : KN.ptr == P_GLOWDOT ? KN.a : readable(KN.ink, under, 3);
#define RAY(a, b, w, C) seg_line(m, cx + s * (a) * z, cy + k * (a) * z, cx + s * (b) * z, cy + k * (b) * z, (w) * z, C, 1)
    switch (KN.ptr) {
    case P_LINE: RAY(KN.body == K_NONE ? 13 : 12, top, KN.body == K_NONE ? 2 : 3.4f, c); break;
    case P_LONG: RAY(3, top + 4, 3, c); break;
    case P_SPLIT: RAY(KN.body == K_SKIRT ? 5 : 8, 20, 3, c); RAY(23, KN.body == K_SKIRT ? 30 : 28, 2.5f, KN.body == K_METAL && user == NONE_C ? KN.a : c); break;
    case P_DOT: disc(m, cx + s * 16 * z, cy + k * 16 * z, 3 * z, c, 1); break;
    case P_GLOWDOT: { Col q = user != NONE_C ? user : KN.ring == R_NEON && KN.a == PAL[T_AFTERHOURS].a ? mixc(KN.t, KN.a, p) : KN.ring == R_LEDS ? mixc(KN.a, WHITE, .4f) : KN.a; if (KN.ring != R_NEON && KN.ring != R_LEDS) EACH(m, cx - 30 * z, cy - 30 * z, cx + 30 * z, cy + 30 * z) { float u = x + .5f - cx - s * 17 * z, v = y + .5f - cy - k * 17 * z; px(m, x, y, q, .6f * soft(sqrtf(u * u + v * v) - 3 * z, 2.2f * z)); } disc(m, cx + s * 17 * z, cy + k * 17 * z, 3.2f * z, q, 1); break; }
    case P_NOTCH: RAY(top - 6, top + (KN.body == K_NONE ? 0 : 4), 4.5f, c); break;
    case P_PEBBLE: disc(m, cx + s * 16.5f * z, cy + k * 16.5f * z, 3 * z, user != NONE_C ? user : readable(lum(under) > .5f ? KN.a : mixc(KN.a, WHITE, .25f), under, 2), 1); break;
    case P_WEDGE: { float v[] = { cx + s * (top + 2) * z, cy + k * (top + 2) * z, cx + s * 9 * z + k * 5 * z, cy + k * 9 * z - s * 5 * z, cx + s * 9 * z - k * 5 * z, cy + k * 9 * z + s * 5 * z }; tri(m, v, c, 1); break; } }
}
static void knob(Img *m, float cx, float cy, float z, float p, const Recipe *r) { if (KN.ring == R_PIE) { knob_value(m, cx, cy, z, p); knob_body(m, cx, cy, z, r->c[C_BODY]); } else { knob_body(m, cx, cy, z, r->c[C_BODY]); knob_value(m, cx, cy, z, p); } knob_ptr(m, cx, cy, z, p, r->c[C_POINTER], r->c[C_BODY]); }

/* ---- one line of skin.tbl -> its picture */
static Img make(char *ln, const Recipe *r, char *file, int cap)
{
    char *f[90]; int n = 0; for (char *q = ln; n < 90;) { f[n++] = q; q = strchr(q, '|'); if (!q) break; *q++ = 0; }
    if (file) snprintf(file, cap, "%s", f[0]);
#define I(i) atoi(f[i])
    const char *k = f[1]; Img m = { 0, 0, 0 };
    on_page = !strncmp(f[0], "sh_mode_1_", 10) || !strncmp(f[0], "sh_mode_0_9", 11); if (!strcmp(k, "btn")) { m = img_new(I(5), I(6)); btn(&m, &BT, 0, 0, m.w, m.h, f[2], f[3], I(4), I(7)); }
    else if (!strcmp(k, "seg")) { m = img_new(I(4), 44); seg(&m, &BT, 0, 0, m.w, m.h, f[2], I(3)); }
    else if (!strcmp(k, "segm")) { m = img_new(I(4), 44); segm(&m, &BT, m.w, m.h, f[2], I(3)); }
    else if (!strcmp(k, "shiftbtn")) { m = img_new(120, 44); seg(&m, &BT, 0, 0, 120, 44, "SHIFT", I(2)); rr_line(&m, 0, 0, 120, 44, 0, 2, BT.dim, 1); }
    else if (!strcmp(k, "nav")) { m = img_new(I(4), I(5)); int s = I(3); seg(&m, &BT, 0, 0, m.w, m.h, "", s == 1); Col g = seg_col(&BT, s == 1), i = s == 1 ? on_col(g, light(&BT)) : light(&BT) ? contrast(BT.ink, g) > contrast(BT.dim, g) ? BT.ink : BT.dim : mixc(BT.ink, BT.dim, .5f); if (BT.kind == FROST && !s) i = mixc(on_col(g, light(&BT)), g, .12f); if (s == 2) i = mixc(g, BT.dim, .30f); else if (contrast(i, g) < 2.5f) i = on_col(g, 0); arrow(&m, m.w / 2.f, m.h / 2.f, 6, 8, f[2][0] == 'l', i); }
    else if (!strcmp(k, "tri")) { m = img_new(I(4), I(5)); btn(&m, &BT, 0, 0, m.w, m.h, "", "grey", I(3), 15); arrow(&m, m.w / 2.f, m.h / 2.f, 9, 9, f[2][0] == 'l', BT.kind == FLAT || BT.kind == KEY || BT.kind == RUBBER ? contrast(WHITE, BT.grey) >= 2.2f ? WHITE : 0x141210 : ink_for(&BT, BT.kind == FROST ? BT.off : BT.grey, 0)); }
    else if (!strcmp(k, "pad")) { m = img_new(140, 64); pad(&m, &BT, f[2], f[3], I(4), I(5)); }
    else if (!strcmp(k, "pat")) { m = img_new(68, 84); patcell(&m, &ST, f[2], I(3)); }
    else if (!strcmp(k, "hit")) { m = img_new(I(2), I(3)); for (size_t i = 0; i < (size_t)m.w * m.h * 4; i++) m.p[i] = 1 / 255.f; }
    else if (!strcmp(k, "layer")) { m = img_new(I(2), I(3)); for (int i = 4; i < n; i++) prim(&m, f[i]); }
    else if (!strcmp(k, "bg")) { m = img_new(1280, 628); ground(&m, f[0][6] - '0'); for (int i = 3; i < n; i++) prim(&m, f[i]); }
    else if (!strcmp(k, "opt")) { m = img_new(I(4), I(5)); int on = I(3), pop = I(6); Col of = pop ? GB.lcd : seg_col(&BT, 0) == BT.grey ? BT.off : seg_col(&BT, 0), c = on ? BT.kind == LINED ? BT.ink : BT.kind == TUBE ? mixc(BT.off, BT.t, .35f) : BT.t : of; rr(&m, 0, 0, m.w, m.h, 5, c, 1); Col i = on ? BT.kind == TUBE ? mixc(BT.t, WHITE, .4f) : on_col(c, light(&BT)) : readable(pop ? GB.ink : BT.dim, c, 3); label(&m, m.w / 2.f, m.h / 2.f, 14, 0, .7f, 1, i, pop ? GB.font : BT.font, 0, f[2]); }
    else if (!strcmp(k, "pop")) { m = img_new(I(2), I(3)); rr(&m, 0, 0, m.w, m.h, 0, readout_col(), 1); rr(&m, 2, 2, m.w - 2, m.h - 2, 0, GB.lcd, 1); }
    else if (!strcmp(k, "name")) { m = img_new(130, 23); write_on(&m, 0, 0, 130, 23, f[2], GB.font, 0, GB.ink, 15.5f, 0, NONE_C); }
    else if (!strcmp(k, "knob")) {
        int d = I(3), N1 = I(4) / d; float z = d / 78.f; m = img_new(d, d * N1); Img b = img_new(d, d); if (KN.ring != R_PIE) knob_body(&b, d / 2.f, d / 2.f, z, r->c[C_BODY]);
        for (int i = 0; i < N1; i++) { Img c = { d, d, m.p + (size_t)i * d * d * 4 }; memcpy(c.p, b.p, (size_t)d * d * 16); float p = i / (N1 - 1.f); if (KN.ring == R_PIE) knob(&c, d / 2.f, d / 2.f, z, p, r); else { knob_value(&c, d / 2.f, d / 2.f, z, p); knob_ptr(&c, d / 2.f, d / 2.f, z, p, r->c[C_POINTER], r->c[C_BODY]); } }
        img_free(&b);
    } else lg("unknown picture: %s", k);
    return m;
}
static unsigned char *to_bytes(const Img *m, int *opaque)
{
    size_t n = (size_t)m->w * m->h; unsigned char *o = malloc(n * 4); *opaque = 1;
    for (size_t i = 0; i < n; i++) { float a = m->p[i * 4 + 3]; o[i * 4 + 3] = (unsigned char)(sat(a) * 255 + .5f); if (o[i * 4 + 3] != 255) *opaque = 0; for (int k = 0; k < 3; k++) o[i * 4 + k] = a > .001f ? (unsigned char)(sat(m->p[i * 4 + k] / a) * 255 + .5f) : 0; }
    if (*opaque) for (size_t i = 0; i < n; i++) { o[i * 3] = o[i * 4]; o[i * 3 + 1] = o[i * 4 + 1]; o[i * 3 + 2] = o[i * 4 + 2]; }
    return o;
}
#include "icon.h"
/* the icon of the skins made before this program, only to recognise them */
static void old_icon(Img *m) { *m = img_new(64, 64); Col g = GB.panel; disc(m, 32, 32, 31.5f, mixc(g, GB.ink, .45f), 1); disc(m, 32, 32, 29, g, 1); for (int k = 0; k < 8; k++) { float x = 11 + k % 4 * 11, y = 21.5f + k / 4 * 11; rr(m, x, y, x + 9, y + 9, 2, k == 0 ? BT.a : k == 5 ? BT.e : k == 3 ? BT.t : mixc(g, GB.ink, .20f), 1); } }
static int put_file(const char *p, const void *b, size_t n) { int f = open(p, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644); if (f < 0) return fail("Cannot write the theme", p); const char *c = b; while (n) { ssize_t k = write(f, c, n); if (k <= 0) { fail("Cannot write the theme", p); close(f); return -1; } c += k; n -= k; } if (close(f)) return fail("Cannot write the theme", p); return 0; }
static int put_png(const Img *m, const char *p) { int op, n, r; unsigned char *b = to_bytes(m, &op), *z = stbi_write_png_to_mem(b, m->w * (op ? 3 : 4), m->w, m->h, op ? 3 : 4, &n); free(b); if (!z) { errno = ENOMEM; return fail("Cannot write the theme", p); } r = put_file(p, z, n); STBIW_FREE(z); return r; }
static void (*on_step)(void); static int gen_n, gen_i;
/* a whole Plugin Skins folder, made new in d (d exists and is empty) */
#define MADE "made="                              /* last line of sr8-theme.txt; without it the note cannot be trusted */
static int make_skin(const Recipe *r, const char *d, const char *note)
{
    char p[PATH_MAX], q[PATH_MAX], name[128]; use_recipe(r); gen_i = 0; stbi_write_png_compression_level = 5;
    snprintf(p, sizeof p, "%s/skin/skin.tbl", dir); char *t = slurp(p, 0); if (!t) return fail("Cannot read the app's files", p);
    gen_n = 0; for (char *c = t; *c; c++) gen_n += *c == '\n';
    for (char *l = t, *e; *l; l = e + 1) { e = strchr(l, '\n'); if (!e) break; *e = 0; Img m = make(l, r, name, sizeof name); if (!m.p) { free(t); snprintf(err, sizeof err, "The app's files are damaged"); return -1; } snprintf(p, sizeof p, "%s/%s", d, name); int bad = put_png(&m, p); img_free(&m); if (bad) { free(t); return -1; } gen_i++; if (on_step) on_step(); }
    free(t); size_t n; snprintf(p, sizeof p, "%s/skin/TUI.json", dir); t = slurp(p, &n); if (!t) return fail("Cannot read the app's files", p);
    static const char *from[] = { "\"ffa8a6a0\"", "\"fff0803c\"", "\"ff1b1c1f\"" }; Col to[] = { GB.dim, readout_col(), GB.bg };
    for (int i = 0; i < 3; i++) { char h[16]; snprintf(h, sizeof h, "\"FF%06x\"", to[i]); for (char *c = t; (c = strstr(c, from[i])); c += 10) memcpy(c, h, 10); }
    for (char *c = t; (c = strstr(c, "\"FF")); c += 3) memcpy(c, "\"ff", 3);
    snprintf(p, sizeof p, "%s/TUI.json", d); int bad = put_file(p, t, n); free(t); if (bad) return -1;
    static const char *cp[] = { "Q-Links.json", "Q-Links - 8by1.json" }; for (int i = 0; i < 2; i++) { snprintf(q, sizeof q, "%s/skin/%s", dir, cp[i]); snprintf(p, sizeof p, "%s/%s", d, cp[i]); if (copy_file(q, p)) return -1; }
    snprintf(p, sizeof p, "%s/browser_images", d); if (mkdir(p, 0755)) return fail("Cannot write the theme", p);
    snprintf(q, sizeof q, "%s/skin/soundsmode.png", dir); snprintf(p, sizeof p, "%s/browser_images/soundsmode.png", d); if (copy_file(q, p)) return -1;
    Img m = make_icon(r, 1); snprintf(p, sizeof p, "%s/browser_images/trackedit.png", d); bad = put_png(&m, p); img_free(&m); if (bad) return -1;
    snprintf(p, sizeof p, "%s/sr8-theme.txt", d); char nt[700]; snprintf(nt, sizeof nt, "%s" MADE "1.0.0\n", note); return put_file(p, nt, strlen(nt));
}
