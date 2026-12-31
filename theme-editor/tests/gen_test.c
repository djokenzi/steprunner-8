/* gen_test APP_FOLDER OUT [theme ...]: makes the ready themes with the drawing engine */
#define TEST
#include "../src/themes_app.c"
int main(int c, char **v)
{
    snprintf(dir, sizeof dir, "%s", v[1]); if (gen_fonts()) return 1; char p[PATH_MAX];
    for (int i = 0; i < N; i++) { int want = c < 4; for (int k = 3; k < c; k++) want |= !strcmp(v[k], PAL[i].name); if (!want) continue; snprintf(p, sizeof p, "%s/%s", v[2], PAL[i].name); if (remove_tree(p) || mkdir(p, 0755)) return 1; Recipe r = recipe_of(i); long t = now(); if (make_skin(&r, p, PAL[i].name)) { lg("%s", err); return 1; } lg("%s %ld ms", PAL[i].name, now() - t); }
    return 0;
}
