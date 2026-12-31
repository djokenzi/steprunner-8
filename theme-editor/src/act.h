/* What a touch does. */
static void start_at_current(void) { if (cur_mine >= 0) { tab = 1; sel = cur_mine; } else { tab = 0; sel = cur_ready >= 0 ? cur_ready : 0; } }
static void set_col(Col c) { work.c[pick] = c; }
static void slide(int id, int X) { Box b = box(id); if (pick < 0 || !b.w) return; hsv[id - SLIDER] = sat(((X - OX) / K - b.x) / b.w); if (id == SLIDER && hsv[0] > .999f) hsv[0] = .999f; set_col(from_hsv(hsv[0], hsv[1], hsv[2])); }
static void settle(void) { }
static void step_theme(int d) { if (edit || state != ST_PICK) return; int n = tab ? nmine : N; if (n) sel = (sel + d + n) % n; sure = 0; }
static void use_now(void)
{
    Recipe r = chosen(); char note[600]; if (tab) recipe_text(&r, mine[sel].name, note, sizeof note); else snprintf(note, sizeof note, "%s\n", PAL[sel].name);
    snprintf(busy, sizeof busy, "%s", tab ? mine[sel].name : PAL[sel].name); state = ST_BUSY; gen_i = 0; draw(); show(); on_step = on_progress; int e = apply(&r, note); on_step = 0;
    if (e) { state = ST_ERROR; char k[sizeof err]; strcpy(k, err); for (int i = 0; i < npl; i++) recover(pl[i].path); strcpy(err, k); current(); }
    else { state = ST_DONE; draw(); show(); sleep(1); leave = 1; }
}
static int save(void) { int k = mine_save(editing, &work); if (k < 0) { state = ST_ERROR; edit = 0; pick = -1; return -1; } edit = 0; pick = -1; tab = 1; sel = k; current(); return 0; }
static void reset_part(int p)                        /* TAKE FROM: the whole part as in that theme */
{
    Recipe z = recipe_of(0); int a = p == 0 ? C_GROUND : p == 1 ? C_MAIN : p == 2 ? C_LIT : p == 3 ? C_BODY : C_IBACK, b = p == 0 ? C_PANEL : p == 1 ? C_IDLE : p == 2 ? C_DARK : p == 3 ? C_POINTER : C_I3; for (int i = a; i <= b; i++) work.c[i] = NONE_C;
    if (p == 0) work.back = z.back, work.hfont = z.hfont; if (p == 1) work.bkind = z.bkind, work.bround = 0, work.bfont = z.bfont; if (p == 2) work.skind = z.skind, work.sround = 0; if (p == 3) work.body = work.ring = work.ptr = -1; if (p == 4) work.isym = work.ishape = work.iground = work.ipaint = work.iedge = -1;
}
static void act(int id)
{
    if (state == ST_ERROR) { state = ST_PICK; if (id == APPLY) return; }
    if (id != DEL) sure = 0;
    static const signed char nextv[NVIEW] = { VW_STEP, VW_PATTERN, VW_TRACK, VW_EUCL, VW_PERFORM };
    if (id == V_PROGRAM) view = VW_PATTERN; else if (id == V_PERFORM) view = VW_PERFORM; else if (id >= V_STEP && id <= V_EUCL) view = VW_STEP + id - V_STEP; else if (id == PICTURE) view = nextv[view];
    else if (edit) {
        Row o[12]; int n = rows(o);
        if (id == BACK) { edit = 0; pick = -1; }
        else if (id >= PART && id < PART + 5) { part = id - PART; pick = -1; }
        else if (id >= ROW && id < ROW + 2 * n) { Row *w = &o[(id - ROW) / 2]; if (w->col < 0) { int v = real_value(w); *w->v = (v + (id & 1 ? 1 : w->n - 1)) % w->n; if (w == &o[0]) reset_part(part); } }
        else if (id >= SWATCH && id < SWATCH + NCOL) { pick = id - SWATCH; if (pick == C_STEP) view = VW_STEP; else if (pick == C_TRACK) view = VW_TRACK; else if (pick == C_EUCL) view = VW_EUCL; else if (pick == C_MAIN && view != VW_PERFORM) view = VW_PATTERN; hsv[0] = 0; to_hsv(shown_col(pick), hsv); }
        else if (id >= PALETTE && id < PALETTE + 56) { set_col(palette(id - PALETTE)); to_hsv(work.c[pick], hsv); }
        else if (id == C_RESET) { work.c[pick] = NONE_C; to_hsv(shown_col(pick), hsv); } else if (id == C_DONE) pick = -1;
        else if (id == MAKE) save(); else if (id == APPLY && npl) { if (!save()) use_now(); }
    }
    else if (id == BACK) leave = 1;
    else if (id == T_READY || id == T_MINE) { tab = id == T_MINE; sel = tab ? cur_mine >= 0 ? cur_mine : 0 : cur_ready >= 0 ? cur_ready : 0; }
    else if (id >= 0 && id < (tab ? nmine : N)) sel = id;
    else if (id == NEW || id == MAKE) {
        if (!tab && nmine >= MAXMINE) { tab = 1; sel = 0; snprintf(err, sizeof err, "There is room for %d own themes. Delete one first.", MAXMINE); state = ST_ERROR; return; }
        editing = tab && id == MAKE ? sel : -1; work = id == NEW ? recipe_of(cur_ready >= 0 ? cur_ready : 0) : chosen(); edit = 1; part = 0; pick = -1;
    }
    else if (id == DEL && tab && sel < nmine) { if (!sure) sure = 1; else { sure = 0; mine_delete(sel); if (sel >= nmine) sel = nmine ? nmine - 1 : 0; current(); } }
    else if (id == APPLY && npl && state == ST_PICK && (!tab || sel < nmine)) use_now();
}
