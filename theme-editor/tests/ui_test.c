/* Touch, rotation, choosing and applying, with a pipe as the touch screen and memory as the panel.
 * ui_test LAUNCHER_FOLDER, with SR8_ROOTS set to a test drive that holds the plugin. */
#define TEST
#include "../src/themes_app.c"
#include <assert.h>
static int pfd[2];
static void ev(int t, int c, int v) { struct input_event e = { 0 }; e.type = t; e.code = c; e.value = v; assert(write(pfd[1], &e, sizeof e) == sizeof e); }
static void panel_of(int x, int y, int *px, int *py)      /* the inverse of to_land, written on its own */
{
    if (rot == 270) { *px = y; *py = W - 1 - x; } else if (rot == 90) { *px = H - 1 - y; *py = x; }
    else if (rot == 180) { *px = W - 1 - x; *py = H - 1 - y; } else { *px = x; *py = y; }
}
static void at(int id) { int x, y; Box b = box(id); panel_of(sx(b.x + b.w / 2), sy(b.y + b.h / 2), &x, &y); ev(EV_ABS, ABS_MT_POSITION_X, x * 2048 / PW + 1); ev(EV_ABS, ABS_MT_POSITION_Y, y * 2048 / PH + 1); }
static void tap(int from, int to)
{
    ev(EV_ABS, ABS_MT_TRACKING_ID, 5); at(from); ev(EV_SYN, SYN_REPORT, 0);
    if (to != from) { at(to); ev(EV_SYN, SYN_REPORT, 0); }
    ev(EV_ABS, ABS_MT_TRACKING_ID, -1); ev(EV_SYN, SYN_REPORT, 0);
}
static void go(void) { leave = 0; tap(BACK, BACK); loop(); }
int main(int c, char **v)
{
    assert(c == 2); snprintf(dir, sizeof dir, "%s", v[1]); strcpy(ver, "2.0.0"); assert(!load_fonts() && !gen_fonts() && !self_test());
    static const struct { int w, h, r; } pn[] = { { 1080, 2280, 270 }, { 800, 1280, 270 }, { 800, 1280, 90 }, { 1280, 800, 0 }, { 1280, 800, 180 } };
    for (int q = 0; q < 5; q++) {
        PW = pn[q].w; PH = pn[q].h; rot = pn[q].r; W = PW < PH ? PH : PW; H = PW < PH ? PW : PH; pit = PW * 4 + 64; map = calloc(PH, pit); assert(!canvas());
        find_plugin(); assert(npl == 1); mine_load(); current(); start_at_current(); edit = view = 0; state = ST_PICK; draw(); show();
        for (int y = 0; y < H; y += 7) for (int x = 0; x < W; x += 7) { int a, b; panel_of(x, y, &a, &b); assert(*(uint32_t *)((char *)map + (size_t)pit * b + a * 4) == cv[y * W + x]); }
        assert(!pipe2(pfd, O_NONBLOCK)); in[0].fd = tfd = pfd[0]; in[0].events = POLLIN; nin = 1; mt = 1; ax0 = ay0 = 0; aw = ah = 2048; slot = 0;
        tap(T_READY, T_READY); go(); assert(!tab); draw();
        for (int i = 0; i < N; i += 3) { tap(i, i); go(); assert(sel == i); draw(); }
        for (int i = 0; i < 3; i++) { tap(V_STEP + i, V_STEP + i); go(); assert(view == VW_STEP + i); draw(); } for (int i = 0, was = view; i < NVIEW; i++) { tap(PICTURE, PICTURE); go(); draw(); assert((view == was) == (i == NVIEW - 1)); }
        tap(V_PERFORM, V_PERFORM); go(); assert(view == 1); draw();
        tap(APPLY, 3); go(); assert(state == ST_PICK);                                                   /* the finger slid off the button */
        /* make an own theme: buttons from the next theme, a colour with the slider, save and use */
        draw(); int from = sel; act(MAKE); assert(edit && editing < 0 && work.bt == from); draw(); act(PART + 1); draw(); act(ROW + 1); assert(work.bt == (from + 1) % N && work.bg == from); draw(); act(SWATCH + C_STEP); assert(view == VW_STEP); draw(); act(C_DONE); draw(); act(SWATCH + C_EUCL); assert(view == VW_EUCL); draw(); act(C_DONE); draw(); act(SWATCH + C_MAIN); assert(view == VW_PATTERN); draw();
        Box b = box(SLIDER); int x, y; panel_of(sx(b.x + b.w * .2f), sy(b.y + b.h / 2), &x, &y); ev(EV_ABS, ABS_MT_TRACKING_ID, 6); ev(EV_ABS, ABS_MT_POSITION_X, x * 2048 / PW + 1); ev(EV_ABS, ABS_MT_POSITION_Y, y * 2048 / PH + 1); ev(EV_SYN, SYN_REPORT, 0);
        panel_of(sx(b.x + b.w * .6f), sy(b.y + b.h / 2), &x, &y); ev(EV_ABS, ABS_MT_POSITION_X, x * 2048 / PW + 1); ev(EV_ABS, ABS_MT_POSITION_Y, y * 2048 / PH + 1); ev(EV_SYN, SYN_REPORT, 0); ev(EV_ABS, ABS_MT_TRACKING_ID, -1); ev(EV_SYN, SYN_REPORT, 0);
        leave = 0; loop_once = 1; loop(); loop_once = 0; assert(fabsf(hsv[0] - .6f) < .02f && work.c[C_MAIN] != NONE_C);
        int had = nmine; leave = 0; draw(); act(APPLY); current(); assert(state == ST_DONE && leave && nmine == had + 1 && cur_mine == sel && tab);
        printf("panel %dx%d turned %d: ok, %s in use\n", PW, PH, rot, mine[cur_mine].name); fflush(stdout); close(pfd[0]); close(pfd[1]); free(map); free(cv);
    }
    return 0;
}
