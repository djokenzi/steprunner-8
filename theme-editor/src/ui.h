/* The screens: the list of themes, the editor, the colour picker. Everything that can be touched is noted while it is drawn. */
enum { NONE = -1, BACK = 100, APPLY, V_PROGRAM, V_PERFORM, PICTURE, T_READY, T_MINE, MAKE, DEL, NEW, V_STEP = 112, V_TRACK, V_EUCL, PART = 120, ROW = 200, SWATCH = 300, PALETTE = 320, SLIDER = 400, C_RESET = 410, C_DONE };
enum { ST_PICK, ST_BUSY, ST_DONE, ST_ERROR };
enum { PX = 424, PY = 92, PW_ = 824, PH_ = 404, NPICS = 638 };
typedef struct { float x, y, w, h; } Box;
static struct { int id; Box b; } tb[160]; static int ntb;
static int tab, sel, view, press = NONE, state = ST_PICK, edit, editing = -1, part, pick = -1, sure; static Recipe work; static char busy[48]; static float hsv[3];
static Box box(int id) { for (int i = 0; i < ntb; i++) if (tb[i].id == id) return tb[i].b; return (Box) { 0, 0, 0, 0 }; }
static void touch(int id, float x, float y, float w, float h) { if (ntb < 160) { tb[ntb].id = id; tb[ntb++].b = (Box) { x, y, w, h }; } }
static int hit(int X, int Y) { float x = (X - OX) / K, y = (Y - OY) / K; for (int i = ntb - 1; i >= 0; i--) if (x >= tb[i].b.x && x < tb[i].b.x + tb[i].b.w && y >= tb[i].b.y && y < tb[i].b.y + tb[i].b.h) return tb[i].id; return NONE; }
static int is_slider(int id) { return id >= SLIDER && id < SLIDER + 3; }
static void button(int id, float x, float y, float w, float h, const char *s, uint32_t f, uint32_t ink, float px_) { rect(x, y, w, h, 10, press == id ? mix(f, 0xffffff, 40) : f); text(1, px_, x + w / 2, y + h / 2, ink, 1, s); touch(id, x, y, w, h); }
static void wedge(float cx, float cy, float s, int left, uint32_t c) { for (int y = (int)(cy * K - s * K); y <= cy * K + s * K; y++) for (int x = (int)(cx * K - s * K); x <= cx * K + s * K; x++) { float u = ((left ? 1 : -1) * (x + .5f - cx * K)) / (s * K) * .5f + .5f, v = fabsf(y + .5f - cy * K) / (s * K); float a = sat((u - v) * s * K * .7f + .5f) * (u <= 1); int X = x + OX, Y = y + OY; if (a > 0 && X >= 0 && X < W && Y >= 0 && Y < H) cv[Y * W + X] = mix(cv[Y * W + X], c, (int)(a * 255)); } }
static void blit(const Img *m, float fx, float fy, float fw, float fh)      /* scaled by area average, or enlarged softly */
{
    int x0 = sx(fx), y0 = sy(fy), w = sx(fx + fw) - x0, h = sy(fy + fh) - y0;
    for (int y = 0; y < h; y++) { float t0 = (float)y * m->h / h, t1 = (float)(y + 1) * m->h / h; for (int x = 0; x < w; x++) { float l = (float)x * m->w / w, r = (float)(x + 1) * m->w / w, q[3] = { 0 }, s = 0;
        for (int j = (int)t0; j < (int)ceilf(t1) && j < m->h; j++) { float wy = fminf(j + 1, t1) - fmaxf(j, t0); for (int i = (int)l; i < (int)ceilf(r) && i < m->w; i++) { float a = wy * (fminf(i + 1, r) - fmaxf(i, l)); const float *z = m->p + ((size_t)j * m->w + i) * 4; q[0] += z[0] * a; q[1] += z[1] * a; q[2] += z[2] * a; s += a; } }
        if (s > 0) { int X = x0 + x, Y = y0 + y; if (X >= 0 && X < W && Y >= 0 && Y < H) cv[Y * W + X] = (uint32_t)(sat(q[0] / s) * 255 + .5f) << 16 | (uint32_t)(sat(q[1] / s) * 255 + .5f) << 8 | (uint32_t)(sat(q[2] / s) * 255 + .5f); } } }
}

enum { VW_PATTERN, VW_PERFORM, VW_STEP, VW_TRACK, VW_EUCL, NVIEW };
/* ---- the preview: the pages and modes in scene.tbl, put together from the same pictures as the skin */
static char *tbl_line(const char *f)                 /* a copy of a picture's line in skin.tbl */
{
    static char *t; if (!t) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/skin/skin.tbl", dir); t = slurp(p, 0); if (!t) return 0; }
    size_t n = strlen(f); for (char *l = t; l && *l; l = strchr(l, '\n'), l += l ? 1 : 0) if (!strncmp(l, f, n) && l[n] == '|') { size_t e = strcspn(l, "\n"); char *c = malloc(e + 1); memcpy(c, l, e); c[e] = 0; return c; }
    return 0;
}
static Img page(const Recipe *r, int v)
{
    static char *sc; char p[PATH_MAX], nm[32]; use_recipe(r);
    static Img bg[2]; static Pal kg[2], kb[2]; static int have[2]; int t = v == VW_PERFORM;           /* the empty page is kept: it is most of the work */
    if (!have[t] || memcmp(&kg[t], &GB, sizeof GB) || kb[t].a != BT.a || kb[t].e != BT.e || kb[t].t != BT.t) { if (have[t]) img_free(&bg[t]); snprintf(nm, sizeof nm, "sh_bg_%d.png", t); char *l = tbl_line(nm); bg[t] = make(l, r, 0, 0); free(l); kg[t] = GB; kb[t] = BT; have[t] = 1; }
    Img m = img_new(1280, 628); memcpy(m.p, bg[t].p, (size_t)1280 * 628 * 16);
    if (!sc) { snprintf(p, sizeof p, "%s/skin/scene.tbl", dir); sc = slurp(p, 0); if (!sc) return m; }
    for (const char *l = sc; *l;) {
        size_t n = strcspn(l, "\n"); char b[256]; snprintf(b, sizeof b, "%.*s", (int)n, l); l += n + (l[n] == '\n'); if (b[1] != '0' + v) continue;
        char *f[6] = { 0 }; int k = 0; for (char *q = b; k < 5;) { f[k++] = q; q = strchr(q, '|'); if (!q) break; *q++ = 0; }
        if (k < 4) continue;
        if (b[0] == 'S') { char *t = tbl_line(f[1]); if (t) { Img o = make(t, r, 0, 0); over(&m, &o, atoi(f[2]), atoi(f[3])); img_free(&o); free(t); } }
        else if (b[0] == 'L') prim(&m, f[3]);
        else if (k == 5) { float x = atof(f[2]), y = atof(f[3]), at = .5f; char *vl = strchr(f[4], '~'); if (vl) { *vl++ = 0; char *q = strchr(vl, '~'); if (q) { *q++ = 0; at = atof(q); } } knob(&m, x, y, atoi(f[1]) == 34 ? 1 : .95f, at, r); write_on(&m, x - 65, y + 33, 130, 23, f[4], GB.font, 0, GB.ink, 15.5f, 0, NONE_C); label(&m, x, y + 72, 18, 0, .5f, 1, GB.dim, F_INTER, 0, vl ? vl : ""); }
    }
    return m;
}
static void preview(const Recipe *r, int v)
{
    static struct { Recipe r; int v, used; Img m; } c[6]; static int nx; int i = 0;
    for (; i < 6; i++) if (c[i].used && c[i].v == v && !memcmp(&c[i].r, r, sizeof *r)) break;
    if (i == 6) { i = nx; nx = (nx + 1) % 6; if (c[i].used) img_free(&c[i].m); c[i].r = *r; c[i].v = v; c[i].m = page(r, v); c[i].used = 1; }
    blit(&c[i].m, PX, PY, PW_, PH_);
}

/* ---- the editor's controls. A row is a choice (value on the row, arrows) or a colour. */
typedef struct { const char *label; int *v, lo, n; const char *const *names; int half, col; } Row;
static const char *const pal_names[] = { "NIGHTLIGHT", "HARBOUR", "EMBER", "CARBON", "DAYLIGHT", "FROST", "PAPER", "BLOSSOM", "AFTERHOURS", "RACK", "WALNUT", "GLASS", "BOREALIS", "DAYBREAK", "SERAPH", "HALO", "PLAZA", "MIRAGE", "ABYSS", "CHLOROPHYLL", "DUNE", "LASER", "HAIRLINE", "NEBULA", "CITYLIGHTS", "LAGOON", "ECLIPSE", "SUMI", "CONTOUR" };
static const char *const part_n[] = { "BACKGROUND", "BUTTONS", "STEPS", "KNOBS", "ICON" };
static const char *const from_n[] = { "THIS THEME", "NIGHTLIGHT", "HARBOUR", "EMBER", "CARBON", "DAYLIGHT", "FROST", "PAPER", "BLOSSOM", "AFTERHOURS", "RACK", "WALNUT", "GLASS", "BOREALIS", "DAYBREAK", "SERAPH", "HALO", "PLAZA", "MIRAGE", "ABYSS", "CHLOROPHYLL", "DUNE", "LASER", "HAIRLINE", "NEBULA", "CITYLIGHTS", "LAGOON", "ECLIPSE", "SUMI", "CONTOUR" };
static const char *const col_n[] = { "Page", "Panels", "Normal", "STEP EDIT", "TRACK EDIT", "EUCLIDIAN", "Idle", "Lit", "Dark", "Body", "Light", "Pointer", "Back", "First", "Second", "Third" };
static int rows(Row *o)
{
    Recipe *r = &work; int n = 0;
#define CH(L, V, LO, CNT, NM) o[n++] = (Row) { L, &r->V, LO, CNT, NM, 0, -1 }
#define CO(C) o[n++] = (Row) { col_n[C], 0, 0, 0, 0, 1, C }
    if (part == 0) { CH("TAKE FROM", bg, 0, N, pal_names); CH("SURFACE", back, -1, NBACK, back_n); CH("LETTERING", hfont, -1, NFONT, font_n); CO(C_GROUND); CO(C_PANEL); }
    if (part == 1) { CH("TAKE FROM", bt, 0, N, pal_names); CH("STYLE", bkind, -1, NKIND, kind_n); CH("CORNERS", bround, 0, 5, round_n); CH("LETTERING", bfont, -1, NFONT, font_n); CO(C_MAIN); CO(C_STEP); CO(C_TRACK); CO(C_EUCL); CO(C_IDLE); }
    if (part == 2) { CH("TAKE FROM", st, 0, N, pal_names); CH("STYLE", skind, -1, NKIND, kind_n); CH("CORNERS", sround, 0, 5, round_n); CO(C_LIT); CO(C_DARK); }
    if (part == 3) { CH("TAKE FROM", kn, 0, N, pal_names); CH("BODY", body, -1, NBODY, body_n); CH("RING", ring, -1, NRING, ring_n); CH("POINTER", ptr, -1, NPTR, ptr_n); CO(C_BODY); CO(C_LIGHT); CO(C_POINTER); }
    if (part == 4) { CH("COLOURS OF", ic, 0, N + 1, from_n); CH("SYMBOL", isym, -1, NICON, icon_n); CH("SHAPE", ishape, -1, NSHAPE, shape_n); CH("BACK", iground, -1, NGROUND, ground_n); CH("SYMBOL COLOURS", ipaint, -1, NPAINT, paint_n); CH("EDGE", iedge, -1, NEDGE, edge_n); CO(C_IBACK); CO(C_I1); CO(C_I2); CO(C_I3); }
    return n;
}
static int real_value(const Row *w) { if (*w->v >= 0) return *w->v; const Recipe *r = &work; int s[5]; icon_style(r, s); if (w->v >= &r->isym && w->v <= &r->iedge) return s[w->v - &r->isym]; return w->v == &r->back ? PAL[r->bg].back : w->v == &r->hfont ? PAL[r->bg].font : w->v == &r->bkind ? PAL[r->bt].kind : w->v == &r->bfont ? PAL[r->bt].font : w->v == &r->skind ? PAL[r->st].kind : w->v == &r->body ? PAL[r->kn].body : w->v == &r->ring ? PAL[r->kn].ring : PAL[r->kn].ptr; }
static Col shown_col(int c)                          /* the colour as it is now, also when it comes from the theme */
{
    if (work.c[c] != NONE_C) return work.c[c];
    use_recipe(&work); switch (c) { case C_GROUND: return GB.bg; case C_PANEL: return GB.panel; case C_MAIN: return BT.a; case C_STEP: return BT.e; case C_TRACK: return BT.t; case C_EUCL: return BT.u; case C_IDLE: return BT.kind == FROST ? BT.off : BT.grey; case C_LIT: return ST.a; case C_DARK: return ST.off; case C_BODY: return KN.body == K_NONE ? GB.panel : knob_body_col(NONE_C); case C_LIGHT: return KN.a; case C_IBACK: case C_I1: case C_I2: case C_I3: { const Pal *a = work.ic ? &PAL[work.ic - 1] : &GB, *b = work.ic ? a : &BT; int s[5]; icon_style(&work, s); return c == C_IBACK ? s[2] == G_PANEL || s[2] == G_SURFACE ? a->panel : b->a : c == C_I1 || s[3] == T_ONE ? work.c[C_I1] != NONE_C ? work.c[C_I1] : b->a : c == C_I2 ? b->e : b->t; } default: return KN.body == K_METAL ? 0x18191b : KN.body == K_SKIRT ? 0xf4ecd8 : KN.ptr == P_GLOWDOT ? KN.a : KN.ink; }
}
static Col from_hsv(float h, float s, float v) { float c = v * s, x = c * (1 - fabsf(fmodf(h * 6, 2) - 1)), m = v - c, r = 0, g = 0, b = 0; switch ((int)(h * 6) % 6) { case 0: r = c; g = x; break; case 1: r = x; g = c; break; case 2: g = c; b = x; break; case 3: g = x; b = c; break; case 4: r = x; b = c; break; default: r = c; b = x; } return (Col)((r + m) * 255 + .5f) << 16 | (Col)((g + m) * 255 + .5f) << 8 | (Col)((b + m) * 255 + .5f); }
static void to_hsv(Col c, float *o) { float r = (c >> 16 & 255) / 255.f, g = (c >> 8 & 255) / 255.f, b = (c & 255) / 255.f, mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b)), d = mx - mn; if (d > .001f) { float h = mx == r ? fmodf((g - b) / d + 6, 6) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4; o[0] = h / 6; } o[1] = mx > 0 ? d / mx : 0; o[2] = mx; }
static Col palette(int i)                            /* 8 x 7: greys, then six rows from pale to deep */
{
    static const float hue[8] = { 0, .06f, .12f, .28f, .47f, .57f, .73f, .90f }, sv[6][2] = { { .28f, 1 }, { .55f, 1 }, { .82f, .97f }, { .80f, .72f }, { .70f, .42f }, { .55f, .20f } };
    int x = i % 8, y = i / 8; if (!y) { float v = 1 - x / 7.f; return from_hsv(0, 0, v * v * .35f + v * .65f); }
    return from_hsv(hue[x], sv[y - 1][0], sv[y - 1][1]);
}
static void draw_picker(void)
{
    char b[48]; Col c = shown_col(pick); rect(32, 214, 364, 48, 10, PANEL); rect(40, 220, 60, 36, 8, 0x6b6e75); rect(41, 221, 58, 34, 7, c); text(1, 21, 112, 238, INK, 0, col_n[pick]); snprintf(b, sizeof b, "%06X", c); text(0, 18, 384, 238, DIM, 2, b);
    for (int i = 0; i < 56; i++) { float x = 32 + i % 8 * 46, y = 272 + i / 8 * 40; Col q = palette(i); rect(x, y, 42, 36, 6, q == c ? ACC : 0x55585f); rect(x + (q == c ? 3 : 1), y + (q == c ? 3 : 1), q == c ? 36 : 40, q == c ? 30 : 34, 5, q); touch(PALETTE + i, x, y, 46, 40); }
    static const char *n[] = { "HUE", "SATURATION", "BRIGHTNESS" };
    for (int s = 0; s < 3; s++) {
        float y = 558 + s * 48; int x0 = sx(32), x1 = sx(396), y0 = sy(y + 14), y1 = sy(y + 40); (void)n;
        for (int x = x0; x < x1; x++) { float t = (float)(x - x0) / (x1 - x0); Col q = s == 0 ? from_hsv(t, .85f, .95f) : s == 1 ? from_hsv(hsv[0], t, fmaxf(hsv[2], .35f)) : from_hsv(hsv[0], hsv[1], t); for (int yy = y0; yy < y1; yy++) if (x >= 0 && x < W && yy >= 0 && yy < H) cv[yy * W + x] = q; }
        text(1, 14, 32, y + 4, DIM, 0, n[s]); float px_ = 32 + 364 * hsv[s]; if (px_ < 37) px_ = 37; if (px_ > 391) px_ = 391; rect(px_ - 7, y + 9, 14, 36, 5, 0x101114); rect(px_ - 5, y + 11, 10, 32, 4, WHITE); touch(SLIDER + s, 32, y - 2, 364, 50);
    }
    button(C_RESET, 32, 710, 176, 54, "As in theme", LINE, INK, 21); button(C_DONE, 220, 710, 176, 54, "Done", ACC, 0x141210, 23);
}
static const Img *icon_big(const Recipe *r, int z)    /* kept, as a surface takes time */
{
    static struct { Recipe r; Img m; int used, z; } c[3]; static int nx; for (int i = 0; i < 3; i++) if (c[i].used && c[i].z == z && !memcmp(&c[i].r, r, sizeof *r)) return &c[i].m;
    int i = nx; nx = (nx + 1) % 3; if (c[i].used) img_free(&c[i].m); use_recipe(r); c[i].m = make_icon(r, z); c[i].r = *r; c[i].z = z; c[i].used = 1; return &c[i].m;
}
static void draw_icon(const Recipe *r, float x, float y, float size, uint32_t on, int z)
{
    const Img *m = icon_big(r, z); Img o = img_new(m->w, m->h); rr(&o, 0, 0, o.w, o.h, 0, on, 1); over(&o, m, 0, 0); blit(&o, x, y, size, size); img_free(&o);
}
static Recipe chosen(void) { return edit ? work : tab ? sel < nmine ? mine[sel].r : recipe_of(0) : recipe_of(sel); }
static void draw_editor(void)
{
    char b[64]; text(1, 34, 32, 46, INK, 0, editing < 0 ? "New theme" : mine[editing].name); button(BACK, 1056, 18, 192, 56, "Cancel", LINE, INK, 24);
    for (int i = 0; i < 5; i++) button(PART + i, i < 3 ? 32 + i * 124 : 32 + (i - 3) * 186, 92 + i / 3 * 58, i < 3 ? 116 : 178, 50, part_n[i], i == part ? INK : PANEL, i == part ? BG : DIM, i < 3 ? 15 : 18);
    if (pick >= 0) draw_picker();
    else {
        Row o[12]; int n = rows(o), hx_ = 0; float y = 222;
        for (int i = 0; i < n; i++) {
            if (o[i].col < 0) { rect(32, y, 364, 60, 10, PANEL); text(1, 14, 214, y + 16, DIM, 1, o[i].label); int v = real_value(&o[i]); text(1, 21, 214, y + 40, INK, 1, o[i].names[v]);
                for (int s = 0; s < 2; s++) { float x = s ? 332 : 32; int id = ROW + i * 2 + s; rect(x, y, 64, 60, 10, press == id ? ACC : LINE); wedge(x + 32, y + 30, 11, !s, INK); touch(id, x, y, 64, 60); } y += 68; }
            else { float x = 32 + hx_ * 188; int id = SWATCH + o[i].col; rect(x, y, 176, 56, 10, press == id ? LINE : PANEL); rect(x + 10, y + 10, 36, 36, 8, 0x6b6e75); rect(x + 11, y + 11, 34, 34, 7, shown_col(o[i].col)); text(1, strlen(o[i].label) > 8 ? 17 : 20, x + 56, y + 28, INK, 0, o[i].label); touch(id, x, y, 176, 56); hx_ ^= 1; if (!hx_) y += 64; }
        }
    }
    if (part == 3) { Img m = img_new(520, 170); use_recipe(&work); rr(&m, 0, 0, 520, 170, 10, GB.panel, 1); for (int i = 0; i < 3; i++) knob(&m, 100 + i * 160, 86, 1.75f, .15f + i * .35f, &work); blit(&m, PX, 590, 480, 157); img_free(&m); }
    else if (part == 4) { draw_icon(&work, PX, 590, 160, BG, 3); rect(PX + 200, 624, 194, 70, 8, 0x53565b); draw_icon(&work, PX + 265, 627, 64, 0x53565b, 1); text(0, 18, PX + 200, 722, DIM, 0, "On MPC's TRACK EDIT button"); }
    else { snprintf(b, sizeof b, "%s", part_n[part]); static const char *h[] = { "Page, panels, headings and labels. The letters stay readable by themselves.", "All buttons, and the colours of the edit modes. Tap a colour to see its mode.", "The 16 steps, the page buttons and the pattern buttons.", "" }; char l[90]; snprintf(l, sizeof l, "%s", h[part]); char *q = strchr(l, '.'); if (q && q[1]) { *q = 0; text(0, 21, PX, 656, DIM, 0, q + 2); } text(0, 21, PX, 626, DIM, 0, l); }
    button(MAKE, 1008, 512, 240, 56, "Save", LINE, INK, 24);
    if (npl) button(APPLY, 936, 596, 312, 84, "Save and use", ACC, 0x141210, 28);
}
static int is_cur(int t, int i) { return t ? cur_mine == i : cur_ready == i; }
static void draw_list(void)
{
    char b[160]; int n = tab ? nmine + (nmine < MAXMINE) : N; text(1, 34, 32, 46, INK, 0, "StepRunner-8 Theme Editor");
    if (state == ST_PICK || state == ST_ERROR) button(BACK, 1056, 18, 192, 56, "Back to MPC", LINE, INK, 24);
    button(T_READY, 32, 88, 176, 50, "READY", tab ? PANEL : INK, tab ? DIM : BG, 20); button(T_MINE, 220, 88, 176, 50, "MINE", tab ? INK : PANEL, tab ? BG : DIM, 20);
    for (int i = 0; i < n; i++) {
        int per = tab ? 7 : 11; float x = 32 + i / per * 188, y = 152 + i % per * (tab ? 88 : 57), h = tab ? 78 : 49; int id = i;
        if (tab && i == nmine) { rect(x, y, 176, 78, 10, press == NEW ? LINE : PANEL); text(1, 24, x + 88, y + 39, ACC, 1, "+ New"); touch(NEW, x, y, 176, 78); continue; }
        Recipe r = tab ? mine[i].r : recipe_of(i); use_recipe(&r); Col sw[4] = { GB.panel, BT.a, ST.a == BT.a ? BT.e : ST.a, KN.a == BT.a ? BT.t : KN.a };
        if (i == sel) rect(x - 4, y - 4, 184, h + 8, 14, ACC);
        rect(x, y, 176, h, 10, press == id ? LINE : PANEL);
        if (!tab) { text(1, 20, x + 12, y + 19, INK, 0, PAL[i].name); for (int k = 0; k < 4; k++) { rect(x + 12 + k * 38, y + 34, 36, 8, 4, 0x6b6e75); rect(x + 13 + k * 38, y + 35, 34, 6, 3, sw[k]); } if (is_cur(0, i)) text(1, 14, x + 166, y + 19, ACC, 2, "IN USE"); touch(id, x, y, 176, h + 4); continue; }
        text(1, 23, x + 14, y + 25, INK, 0, mine[i].name); for (int k = 0; k < 4; k++) { rect(x + 14 + k * 24, y + 46, 20, 20, 10, 0x6b6e75); rect(x + 15 + k * 24, y + 47, 18, 18, 9, sw[k]); }
        if (is_cur(tab, i)) text(1, 17, x + 164, y + 56, ACC, 2, "IN USE"); touch(id, x, y, 176, 78);
    }
    if (tab && !nmine) { text(1, 30, PX, 618, INK, 0, "No themes of your own yet"); text(0, 22, PX, 656, DIM, 0, "Tap + New, or choose a ready theme and tap Make my own."); return; }
    { Recipe r = chosen(); draw_icon(&r, PX, 582, 64, BG, 1); }
    text(1, 38, PX + 80, 615, INK, 0, tab ? mine[sel].name : PAL[sel].name);
    if (tab) { Recipe r = mine[sel].r; snprintf(b, sizeof b, "Made of %s, %s, %s, %s.", PAL[r.bg].name, PAL[r.bt].name, PAL[r.st].name, PAL[r.kn].name); if (r.bg == r.bt && r.bt == r.st && r.st == r.kn) snprintf(b, sizeof b, "Made from %s.", PAL[r.bg].name); } else snprintf(b, sizeof b, "%s", about[sel]);
    text(0, text_w(0, 24, b) > 500 ? 18 : 24, PX, 670, DIM, 0, b);
    if (state == ST_BUSY || state == ST_DONE) { float f = state == ST_DONE ? 1 : gen_n ? (float)gen_i / gen_n : 0; rect(PX, 716, PW_, 10, 5, PANEL); if (f > .02f) rect(PX, 716, PW_ * f, 10, 5, ACC); if (state == ST_DONE) snprintf(b, sizeof b, "%s is in place. MPC is starting.", busy); else snprintf(b, sizeof b, "Drawing %s. Do not switch off.", busy); text(state == ST_DONE, 24, PX, 756, INK, 0, b); return; }
    if (tab) { button(MAKE, 1140, 512, 108, 56, "Edit", LINE, INK, 22); button(DEL, 1008, 512, 126, 56, sure ? "Tap again" : "Delete", sure ? BAD : LINE, sure ? 0x141210 : INK, 20); } else button(MAKE, 1008, 512, 240, 56, "Make my own", LINE, INK, 24);
    if (state == ST_ERROR) { text(1, 24, PX, 724, BAD, 0, err); text(0, 24, PX, 756, DIM, 0, "The theme you had is still in place."); return; }
    if (!npl) { if (other[0]) snprintf(b, sizeof b, "These themes are for StepRunner-8 %s. You have %s.", ver, other); else snprintf(b, sizeof b, "StepRunner-8 %s was not found on any drive.", ver); text(1, 24, PX, 724, BAD, 0, b); text(0, 24, PX, 756, DIM, 0, "You can make themes, but not use them."); return; }
    if (is_cur(tab, sel)) button(APPLY, 936, 596, 312, 84, "In use: write again", LINE, INK, 24); else button(APPLY, 936, 596, 312, 84, "Use this theme", ACC, 0x141210, 28);
    text(0, 22, PX, 740, DIM, 0, "MPC starts again when you use a theme or go back.");
}
static void draw(void)
{
    ntb = 0; for (int i = 0; i < W * H; i++) cv[i] = BG;
    if (edit) draw_editor(); else draw_list();
    if (edit || !tab || nmine) {
        Recipe r = chosen(); rect(PX - 2, PY - 2, PW_ + 4, PH_ + 4, 3, LINE); preview(&r, view); touch(PICTURE, PX, PY, PW_, PH_);
        static const struct { int id, v; const char *n; } b[NVIEW] = { { V_PROGRAM, VW_PATTERN, "PATTERN" }, { V_STEP, VW_STEP, "STEP" }, { V_TRACK, VW_TRACK, "TRACK" }, { V_EUCL, VW_EUCL, "EUCLIDIAN" }, { V_PERFORM, VW_PERFORM, "PERFORM" } };
        for (int i = 0; i < NVIEW; i++) button(b[i].id, PX + i * 115, 512, 109, 56, b[i].n, view == b[i].v ? INK : PANEL, view == b[i].v ? BG : DIM, 17);
    }
}
