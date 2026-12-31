/* touch_apply_test LAUNCHER_FOLDER WORK_FOLDER : (SR8_ROOTS = test drive) applies themes with the button, progress bar included,
 * and compares every file with the same theme written without any drawing in between. */
#define TEST
#include "../src/themes_app.c"
static int same(const char *a, const char *b) { size_t n, m; char *x = slurp(a, &n), *y = slurp(b, &m); int r = x && y && n == m && !memcmp(x, y, n); free(x); free(y); return r; }
int main(int c, char **v)
{
    (void)c; int bad_ = 0; snprintf(dir, sizeof dir, "%s", v[1]); strcpy(ver, "2.0.0"); if (load_fonts() || gen_fonts()) return 1;
    PW = W = 1280; PH = H = 800; rot = 0; pit = PW * 4; map = calloc(PH, pit); if (canvas()) return 1;
    find_plugin(); mine_load(); current(); if (npl != 1) return 2;
    for (int own = 0; own < 2; own++) for (int i = 0; i < (own ? nmine : N); i++) {
        current(); start_at_current(); state = ST_PICK; edit = 0; leave = 0; draw(); act(own ? T_MINE : T_READY); draw(); act(i); draw();
        if (is_cur(tab, sel)) { act((i + 1) % (own ? nmine : N)); act(APPLY); current(); state = ST_PICK; leave = 0; act(i); }
        const char *nm = own ? mine[i].name : PAL[i].name; Recipe r = own ? mine[i].r : recipe_of(i); char note[600], ref[PATH_MAX], p[PATH_MAX], q[PATH_MAX];
        if (own) recipe_text(&r, nm, note, sizeof note); else snprintf(note, sizeof note, "%s\n", nm);
        act(APPLY); snprintf(ref, sizeof ref, "%s/ref", v[2]); remove_tree(ref); mkdir(ref, 0755); if (make_skin(&r, ref, note)) return 3;
        int n = 0, d = 0; DIR *o = opendir(ref); struct dirent *e; while ((e = readdir(o))) if (e->d_type == DT_REG) { snprintf(p, sizeof p, "%s/%s", ref, e->d_name); snprintf(q, sizeof q, "%s/Plugin Skins/%s", pl[0].path, e->d_name); n++; d += !same(p, q); } closedir(o); snprintf(p, sizeof p, "%s/browser_images/trackedit.png", ref); snprintf(q, sizeof q, "%s/Plugin Skins/browser_images/trackedit.png", pl[0].path); n++; d += !same(p, q);
        printf("%s %s: %d of %d files wrong\n", d ? "FAIL" : "ok  ", nm, d, n); bad_ |= d; fflush(stdout);
    }
    return !!bad_;
}
