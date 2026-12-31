/* icons APP_FOLDER OUT_FOLDER : 16 variations of the icon for each ready theme, one strip per theme (128 pixels each), and at real size */
#define TEST
#include "../src/themes_app.c"
int main(int c, char **v)
{
    (void)c; snprintf(dir, sizeof dir, "%s", v[1]); if (gen_fonts()) return 1;
    static const signed char q[16][5] = {
        { I_STEPS, S_CIRCLE, G_PANEL, T_THREE, E_QUIET }, { I_STEPS, S_CIRCLE, G_PANEL, T_ONE, E_COLOUR }, { I_STEPS, S_CIRCLE, G_MAIN, T_PLAIN, E_NONE }, { I_STEPS, S_CIRCLE, G_TWO, T_PLAIN, E_NONE },
        { I_WORD, S_CIRCLE, G_MAIN, T_PLAIN, E_NONE }, { I_WORDSTEPS, S_CIRCLE, G_PANEL, T_THREE, E_COLOUR }, { I_SR8, S_CIRCLE, G_PANEL, T_ONE, E_QUIET }, { I_PADS, S_CIRCLE, G_PANEL, T_THREE, E_NONE },
        { I_RING, S_CIRCLE, G_PANEL, T_THREE, E_NONE }, { I_GRID, S_SQUARE, G_PANEL, T_THREE, E_QUIET }, { I_EUCLID, S_CIRCLE, G_PANEL, T_THREE, E_QUIET }, { I_STAIRS, S_SQUARE, G_TWO, T_PLAIN, E_NONE },
        { I_RUN, S_CIRCLE, G_PANEL, T_THREE, E_COLOUR }, { I_KNOB, S_CIRCLE, G_PANEL, T_THREE, E_QUIET }, { I_PULSE, S_SQUARE, G_PANEL, T_THREE, E_QUIET }, { I_STEPS, S_CIRCLE, G_SURFACE, T_PLAIN, E_QUIET } };
    for (int z = 1; z <= 2; z++) for (int t = 0; t < N; t++) {
        Img o = img_new(16 * 64 * z, 64 * z); for (int i = 0; i < 16; i++) { Recipe r = recipe_of(t); r.isym = q[i][0]; r.ishape = q[i][1]; r.iground = q[i][2]; r.ipaint = q[i][3]; r.iedge = q[i][4]; if (i == 15 && PAL[t].back < B_BOREALIS && PAL[t].back != B_GLOW && PAL[t].back != B_WOOD && PAL[t].back != B_BRUSHED) { r.isym = I_PULSE; r.iground = G_MAIN; r.iedge = E_NONE; }
            use_recipe(&r); Img m = make_icon(&r, z); over(&o, &m, i * 64 * z, 0); img_free(&m); }
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s-%d.png", v[2], PAL[t].name, z); if (put_png(&o, p)) return 1; img_free(&o);
    }
    return 0;
}
