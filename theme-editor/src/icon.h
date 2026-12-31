/* The picture on MPC's TRACK EDIT button (browser_images/trackedit.png, 64 x 64): a symbol on a ground, in the theme's colours. */
enum { I_STEPS, I_WORD, I_WORDSTEPS, I_PADS, I_RING, I_SR8, I_GRID, I_EUCLID, I_STAIRS, I_RUN, I_KNOB, I_PULSE, NICON };
enum { S_CIRCLE, S_SQUARE, S_NONE, NSHAPE }; enum { G_PANEL, G_MAIN, G_TWO, G_SURFACE, NGROUND }; enum { T_THREE, T_ONE, T_PLAIN, NPAINT }; enum { E_NONE, E_QUIET, E_COLOUR, NEDGE };
static const char *const icon_n[] = { "EIGHT STEPS", "SR-8", "SR-8 AND STEPS", "PADS AND ARROW", "STEP RING", "SR OVER 8", "SIXTEEN STEPS", "EUCLIDIAN", "STAIRS", "RUNNER", "KNOB", "PULSE" };
static const char *const shape_n[] = { "CIRCLE", "ROUNDED SQUARE", "NO SHAPE" }, *const ground_n[] = { "PANEL COLOUR", "MAIN COLOUR", "TWO COLOURS", "SURFACE" }, *const paint_n[] = { "THREE COLOURS", "ONE COLOUR", "BLACK OR WHITE" }, *const edge_n[] = { "NONE", "QUIET", "COLOURED" };
static const signed char icon_def[NPAL][5] = {          /* symbol, shape, ground, colours, edge of each ready theme */
#include "icon_defaults.inc"
};
static int icon_theme(const Recipe *r) { return r->ic ? r->ic - 1 : r->bg; }
static void icon_style(const Recipe *r, int *o) { const int v[] = { r->isym, r->ishape, r->iground, r->ipaint, r->iedge }; for (int i = 0; i < 5; i++) o[i] = v[i] >= 0 ? v[i] : icon_def[icon_theme(r)][i]; }

/* a piece of the theme's surface, d x d; of a painted one so much that it can be recognised */
static void icon_surface(Img *m)
{
    Img g = img_new(1280, 628); int cut = 628, x0 = 204, y0 = 0; Pal keep = GB;
    if (is_pic()) { bare = 1; picture(&g, 1); bare = 0; if (GB.back == B_CONTOUR) cut = 400, x0 = 0; if (GB.back == B_ABYSS) cut = 330, x0 = 700, y0 = 60; } else { if (GB.back == B_BRUSHED || GB.back == B_POWDER || GB.back == B_WEAVE || GB.back == B_GRID) cut = 200, x0 = 300, y0 = 330; if (GB.back == B_WOOD) cut = 128, x0 = 0, y0 = 300; if (GB.back == B_GLOW) x0 = 652; ground(&g, 1); }
    GB = keep; int d = m->w; for (int y = 0; y < d; y++) for (int x = 0; x < d; x++) { int a = x0 + x * cut / d, b = x0 + (x + 1) * cut / d, c = y0 + y * cut / d, e = y0 + (y + 1) * cut / d, n = 0; float q[3] = { 0 }; if (b <= a) b = a + 1; if (e <= c) e = c + 1; for (int j = c; j < e; j++) for (int i = a; i < b; i++, n++) for (int k = 0; k < 3; k++) q[k] += g.p[((size_t)j * 1280 + i) * 4 + k]; float *p = m->p + ((size_t)y * d + x) * 4; for (int k = 0; k < 3; k++) p[k] = q[k] / n; p[3] = 1; }
    img_free(&g);
}
static float icon_sd(int shape, float x, float y, float z) { return shape == S_SQUARE ? sd_rr(x, y, .5f * z, .5f * z, 63.5f * z, 63.5f * z, 15 * z) : hypotf(x - 32 * z, y - 32 * z) - 31.5f * z; }
static Col avg(const Img *m) { float q[3] = { 0 }; int n = m->w * m->h; for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) q[k] += m->p[i * 4 + k]; return (Col)(sat(q[0] / n) * 255) << 16 | (Col)(sat(q[1] / n) * 255) << 8 | (Col)(sat(q[2] / n) * 255); }
static void icon_word(Img *m, float z, float cy, float size, const char *s, int font, Col c) { write_on(m, 0, (cy - 20) * z, 64 * z, 40 * z, s, font, 1, c, size * z, 0, NONE_C); }
/* call use_recipe first. z = 1 gives the 64 x 64 picture; larger for the editor */
static Img make_icon(const Recipe *r, float z)
{
    int st[5], d = (int)(64 * z + .5f); icon_style(r, st); Img m = img_new(d, d), s = img_new(d, d); Pal kg = GB, kb = BT; if (r->ic) GB = BT = PAL[r->ic - 1];
    int shape = st[1], gr = st[2]; const Col *c = r->c; Col on = GB.panel, two = NONE_C, fg = GB.ink; float dim_ = .20f, ed = .45f; int own = c[C_IBACK] != NONE_C;
    if (own && gr != G_TWO) { on = c[C_IBACK]; gr = G_MAIN; } else if (gr == G_MAIN) on = BT.a; else if (gr == G_TWO) { on = own ? c[C_IBACK] : BT.a; two = own ? mixc(on, lum(on) > .3f ? 0 : WHITE, .45f) : BT.t; }
    if (shape == S_NONE) { on = 0x53565b; gr = G_MAIN; two = NONE_C; }                                                /* about the grey of MPC's button */
    else if (gr == G_SURFACE) { icon_surface(&m); on = avg(&m); }
    else if (two != NONE_C) { Stop g[2] = { { 0, on }, { 1, two } }; rr_grad(&m, 0, 0, d, d, 0, g, 2, 0, d); on = mixc(on, two, .5f); }
    else rr(&m, 0, 0, d, d, 0, on, 1);
    if (gr != G_PANEL) { fg = contrast(WHITE, on) >= 2.6f ? WHITE : 0x141210; dim_ = .28f; ed = .5f; } Col un = fg; if (gr == G_SURFACE) { un = fg == WHITE ? 0x101114 : WHITE; dim_ = .45f; }
    Col lit[3] = { BT.a, BT.e, BT.t }; if (st[3] == T_ONE) lit[1] = lit[2] = lit[0]; if (st[3] == T_PLAIN || (st[2] == G_TWO && !own)) lit[0] = lit[1] = lit[2] = fg;
    for (int i = 0; i < 3; i++) { if (c[C_I1 + i] != NONE_C) lit[i] = c[C_I1 + i]; else if (contrast(lit[i], on) < 1.7f) lit[i] = st[3] == T_ONE || gr == G_MAIN ? fg : readable(lit[i], on, 2.2f); }
    if (c[C_I1] != NONE_C && st[3] != T_THREE) for (int i = 1; i < 3; i++) if (c[C_I1 + i] == NONE_C) lit[i] = lit[0];
#define CELL(X, Y, W_, H_, R, L) do { int l_ = (L); rr(&s, (X) * z, (Y) * z, ((X) + (W_)) * z, ((Y) + (H_)) * z, (R) * z, l_ < 0 ? un : lit[l_], l_ < 0 ? dim_ : 1); } while (0)
    int f = r->ic ? PAL[r->ic - 1].font : GB.font;
    switch (st[0]) {
    case I_STEPS: for (int k = 0; k < 8; k++) CELL(11 + k % 4 * 11, 21.5f + k / 4 * 11, 9, 9, 2, k == 0 ? 0 : k == 5 ? 1 : k == 3 ? 2 : -1); break;
    case I_WORD: icon_word(&s, z, 32, 21, "SR-8", f, lit[0]); break;
    case I_WORDSTEPS: icon_word(&s, z, 25.5f, 18, "SR-8", f, fg); for (int k = 0; k < 4; k++) CELL(14.5f + k * 9, 38.5f, 7.5f, 7.5f, 1.6f, k == 0 ? 0 : k == 1 ? -1 : k - 1); break;
    case I_PADS: { static const int p[5] = { 18, 9, 21, 12, 18 }; for (int j = 0; j < 5; j++) for (int k = 0; k < 5; k++) CELL(2.6f + k * 12, 2.6f + j * 12, 10.6f, 10.6f, 2.4f, p[j] >> (4 - k) & 1 ? j % 3 : -1);
        Col ar = lum(on) > .5f ? 0x141210 : WHITE; for (int q = 0; q < 2; q++) { float w = (q ? 5 : 9) * z, e = 12.5f, h = 9; Col k = q ? ar : lum(on) > .5f ? WHITE : 0x101114; float a = q ? 1 : .55f; const float v[4][4] = { { 32 - e, 32, 32 + e, 32 }, { 32 + e - h, 32 - h, 32 + e, 32 }, { 32 + e - h, 32 + h, 32 + e, 32 } }; for (int i = 0; i < 3; i++) { seg_line(&s, v[i][0] * z, v[i][1] * z, v[i][2] * z, v[i][3] * z, w, k, a); if (q) { disc(&s, v[i][0] * z, v[i][1] * z, w / 2, k, 1); disc(&s, v[i][2] * z, v[i][3] * z, w / 2, k, 1); } } } break; }
    case I_RING: for (int k = 0; k < 8; k++) { int l = k == 0 ? 0 : k == 3 ? 1 : k == 6 ? 2 : -1; EACH(&s, 0, 0, d, d) { float dx = x + .5f - 32 * z, dy = y + .5f - 32 * z, q = hypotf(dx, dy), t = atan2f(dx, -dy) * 57.29578f; if (t < 0) t += 360; t -= k * 45 + 22.5f; if (t > 180) t -= 360; if (t < -180) t += 360; float e = fmaxf(fabsf(q - 25 * z) - 3.8f * z, (fabsf(t) - 18.5f) / 57.29578f * q); px(&s, x, y, l < 0 ? un : lit[l], (l < 0 ? dim_ : 1) * sat(.5f - e)); } } icon_word(&s, z, 32, 30, "8", f, fg); break;
    case I_SR8: icon_word(&s, z, 23.5f, 22, "SR", f, fg); CELL(15, 37, 34, 14, 3, 0); icon_word(&s, z, 44, 13.5f, "8", f, contrast(WHITE, lit[0]) >= 2.6f ? WHITE : 0x141210); break;
    case I_GRID: { static const signed char p[16] = { 0, -1, -1, -1, 0, -1, 1, -1, 0, -1, -1, 2, 0, -1, 1, -1 }; for (int k = 0; k < 16; k++) CELL(11.75f + k % 4 * 10.5f, 11.75f + k / 4 * 10.5f, 9, 9, 2, p[k / 4 + k % 4 * 4]); break; }
    case I_EUCLID: { float a[8][2]; for (int k = 0; k < 8; k++) { a[k][0] = (32 + sinf(k * .785398f) * 19) * z; a[k][1] = (32 - cosf(k * .785398f) * 19) * z; } static const int p[3] = { 0, 3, 6 }; for (int k = 0; k < 3; k++) seg_line(&s, a[p[k]][0], a[p[k]][1], a[p[(k + 1) % 3]][0], a[p[(k + 1) % 3]][1], 2 * z, fg, .45f); for (int k = 0; k < 8; k++) { int l = k == 0 ? 0 : k == 3 ? 1 : k == 6 ? 2 : -1; if (l < 0) disc(&s, a[k][0], a[k][1], 3.6f * z, un, dim_ + .1f); else disc(&s, a[k][0], a[k][1], 5.4f * z, lit[l], 1); } break; }
    case I_STAIRS: { static const signed char p[5] = { 0, 0, 1, 1, 2 }; for (int k = 0; k < 5; k++) CELL(12.5f + k * 8, 41 - k * 7, 6.5f, 9 + k * 7, 1.8f, p[k]); break; }
    case I_RUN: { CELL(11, 25.5f, 7, 13, 2, 2); CELL(21, 21.5f, 7, 21, 2, 1); float v[] = { 32 * z, 17 * z, 55 * z, 32 * z, 32 * z, 47 * z }; tri(&s, v, lit[0], 1); break; }
    case I_KNOB: { float q = 2.35619f; arc_band(&s, 32 * z, 32 * z, 22 * z, 5 * z, -q, q, un, un, 0, dim_); arc_band(&s, 32 * z, 32 * z, 22 * z, 5 * z, -q, .9f, lit[0], lit[0], 0, 1); disc(&s, 32 * z, 32 * z, 14 * z, lit[1], 1); Col k = contrast(WHITE, lit[1]) >= 2.6f ? WHITE : 0x141210; seg_line(&s, (32 + sinf(.9f) * 4) * z, (32 - cosf(.9f) * 4) * z, (32 + sinf(.9f) * 12) * z, (32 - cosf(.9f) * 12) * z, 3.4f * z, k, 1); break; }
    case I_PULSE: { static const signed char h[7] = { 8, 20, 34, 16, 28, 12, 6 }, p[7] = { 0, 0, 0, 1, 1, 2, 2 }; for (int k = 0; k < 7; k++) CELL(9.5f + k * 6.6f, 32 - h[k] / 2.f, 5, h[k], 2.5f, p[k]); break; }
    }
    over(&m, &s, 0, 0); img_free(&s);
    if (shape != S_NONE) EACH(&m, 0, 0, d, d) {
        float q = icon_sd(shape, x + .5f, y + .5f, z), a = sat(.5f - q), e = st[4] ? a - sat(.5f - q - 2.5f * z) : 0; if (e > 0) px(&m, x, y, st[4] == E_COLOUR ? lit[0] : fg, st[4] == E_COLOUR ? e / a : ed * e / a);
        float *p = m.p + ((size_t)y * d + x) * 4; for (int k = 0; k < 4; k++) p[k] *= a;
    }
    GB = kg; BT = kb; return m;
}
