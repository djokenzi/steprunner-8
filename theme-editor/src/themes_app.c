/* StepRunner-8 Theme Editor: a full-screen theme chooser for Akai MPC standalone (MPC OS 3.11 launcher).
 * start.sh stops MPC, runs this, and starts MPC again whatever happens here.
 * Screen: plain DRM dumb buffer. Touch: evdev. No libraries. The DRM and input code comes from the owner's own bootsel.c.
 *
 *   themes_app DIR                        run (DIR = the launcher's folder, with skin/ and fonts/). The pictures of every
 *                                         theme are drawn here (gen.h), none is stored. Own themes: DIR/../SR-8 My Themes/
 *   themes_app DIR --self-test            check that every theme, picture and font is there; no hardware, MPC keeps running
 *   themes_app DIR --apply NAME           change the theme without a screen
 *   themes_app DIR --shot F.ppm W H [tap ...]   draw one screen to a file after touching these controls (tests)
 * SR8_ROOTS=a:b replaces the list of drives to search (tests). Exit 0 = fine, 1 = error. */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <time.h>
#include <math.h>
#include <signal.h>
#include <dirent.h>
#include <limits.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <linux/input.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image_write.h"
#include "stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

/* ------------------------------------------------------------------ themes */
#define N 22                                         /* themes in the list */
#define NPAL 29                                      /* and all palettes */
static const char *const about[N] = {
    "Dark grey, orange. The default theme.",
    "Navy, light blue.",
    "Warm brown, amber.",
    "Black and white.",
    "Light and warm, orange.",
    "Light and cool, blue.",
    "White and black.",
    "Light, raspberry.",
    "Dark violet with neon glow.",
    "Brushed metal, backlit rubber pads.",
    "Cream panel, wooden sides.",
    "Black glass, glowing cyan.",
    "Aurora: green and violet lights, stars.",
    "Aurora, light: violet, blue, pink, peach.",
    "Ethereal: silk veils on deep violet.",
    "Ethereal, light: pale pearl veils.",
    "Vaporwave: striped sun, neon grid.",
    "Vaporwave, light: pastel clouds.",
    "Organic: glowing coral in deep water.",
    "Organic, light: a leaf in the sun.",
    "Desert: warm sand, terracotta.",
    "Club: blue and violet beams in haze." };
static char dir[PATH_MAX - 512], ver[32];            /* launcher folder; the plugin version the skin files are made for */
#define SKINS "Plugin Skins"
static void lg(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); fputc('\n', stderr); fflush(stderr); }

/* ------------------------------------------------------------------- files */
static char err[200];                                /* what went wrong, for the screen */
static int fail(const char *what, const char *path)
{
    int e = errno; const char *why = e == ENOSPC ? "the drive is full" : e == EROFS ? "the drive is read-only" : strerror(e);
    snprintf(err, sizeof err, "%s: %s", what, why); lg("%s (%s)", err, path); return -1;
}
static char *slurp(const char *p, size_t *len)
{
    int f = open(p, O_RDONLY | O_CLOEXEC); struct stat s; if (f < 0) return 0;
    char *b = 0; size_t n = 0;
    if (!fstat(f, &s) && S_ISREG(s.st_mode) && (b = malloc(s.st_size + 1))) {
        ssize_t r; while (n < (size_t)s.st_size && (r = read(f, b + n, s.st_size - n)) > 0) n += r;
        if (n != (size_t)s.st_size) { free(b); b = 0; } else b[n] = 0;
    }
    close(f); if (len) *len = n; return b;
}
static int same_file(const char *a, const char *b)
{
    size_t n, m; char *x = slurp(a, &n), *y = slurp(b, &m); int r = x && y && n == m && !memcmp(x, y, n); free(x); free(y); return r;
}
static int exists(const char *p) { struct stat s; return !lstat(p, &s); }
static int is_dir(const char *p) { struct stat s; return !lstat(p, &s) && S_ISDIR(s.st_mode); }
#define P(b, ...) do { if (snprintf(b, sizeof b, __VA_ARGS__) >= (int)sizeof b) { errno = ENAMETOOLONG; return fail("Path too long", b); } } while (0)
static int remove_tree(const char *p)                /* never follows a link */
{
    struct stat s; if (lstat(p, &s)) return errno == ENOENT ? 0 : -1;
    if (!S_ISDIR(s.st_mode)) return unlink(p);
    DIR *d = opendir(p); if (!d) return -1;
    struct dirent *e; int r = 0; char q[PATH_MAX];
    while ((e = readdir(d))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) {
        if (snprintf(q, sizeof q, "%s/%s", p, e->d_name) >= (int)sizeof q || remove_tree(q)) r = -1;
    }
    closedir(d); return rmdir(p) ? -1 : r;
}
static int copy_file(const char *a, const char *b)
{
    static char buf[1 << 17]; int i = open(a, O_RDONLY | O_CLOEXEC); if (i < 0) return fail("Cannot read the theme", a);
    int o = open(b, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644); if (o < 0) { fail("Cannot write the theme", b); close(i); return -1; }
    ssize_t n = 0; int bad = 0;
    while (!bad && (n = read(i, buf, sizeof buf)) > 0) for (ssize_t w = 0; w < n;) { ssize_t k = write(o, buf + w, n - w); if (k <= 0) { bad = 1; break; } w += k; }
    if (bad) fail("Cannot write the theme", b); else if (n < 0) { bad = 1; fail("Cannot read the theme", a); }
    close(i); if (close(o) && !bad) { bad = 1; fail("Cannot write the theme", b); }
    return bad ? -1 : 0;
}
static int sync_dir(const char *p) { int f = open(p, O_RDONLY | O_DIRECTORY | O_CLOEXEC), r; if (f < 0) return -1; alarm(240); fsync(f); r = syncfs(f); close(f); return r; }

#include "gen.h"

/* ------------------------------------------------------------- own themes */
#define MAXMINE 13
static struct { Recipe r; char name[32], file[32]; } mine[MAXMINE]; static int nmine;
static const char *mine_dir(void) { static char p[PATH_MAX]; snprintf(p, sizeof p, "%s/../SR-8 My Themes", dir); return p; }
static void recipe_text(const Recipe *r, const char *name, char *o, int cap)
{
    int n = snprintf(o, cap, "SR8-THEME 1\nname=%s\nfrom=%s,%s,%s,%s\nstyle=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\ncolours=", name, PAL[r->bg].name, PAL[r->bt].name, PAL[r->st].name, PAL[r->kn].name, r->back, r->hfont, r->bkind, r->bround, r->bfont, r->skind, r->sround, r->body, r->ring, r->ptr);
    for (int i = 0; i < NCOLA && n < cap - 10; i++) n += r->c[i] == NONE_C ? snprintf(o + n, cap - n, "%s-", i ? "," : "") : snprintf(o + n, cap - n, "%s%06x", i ? "," : "", r->c[i]);
    n += snprintf(o + n, cap - n, "\nicon=%s,%d,%d,%d,%d,%d\niconcolours=", r->ic ? PAL[r->ic - 1].name : "-", r->isym, r->ishape, r->iground, r->ipaint, r->iedge);
    for (int i = NCOLA; i < NCOL && n < cap - 10; i++) n += r->c[i] == NONE_C ? snprintf(o + n, cap - n, "%s-", i > NCOLA ? "," : "") : snprintf(o + n, cap - n, "%s%06x", i > NCOLA ? "," : "", r->c[i]);
    snprintf(o + n, cap - n, "\n");
}
static int pal_no(const char *s, int n) { for (int i = 0; i < NPAL; i++) if ((int)strlen(PAL[i].name) == n && !strncmp(s, PAL[i].name, n)) return i; return -1; }
static int recipe_read(const char *t, Recipe *r, char *name, int cap)       /* only values that exist are taken */
{
    if (strncmp(t, "SR8-THEME 1\n", 12)) return -1;
    const char *p = strstr(t, "\nname="), *q; if (!p) return -1; p += 6; int n = strcspn(p, "\r\n"); snprintf(name, cap, "%.*s", n, p); for (char *z = name; *z; z++) if (*z < 32 || *z > 126) *z = '?';
    *r = recipe_of(0); int *f[] = { &r->bg, &r->bt, &r->st, &r->kn }; if (!(p = strstr(t, "\nfrom="))) return -1; p += 6;
    for (int i = 0; i < 4; i++) { n = strcspn(p, ",\r\n"); if ((*f[i] = pal_no(p, n)) < 0) return -1; p += n; if (*p == ',') p++; }
    int *g[] = { &r->back, &r->hfont, &r->bkind, &r->bround, &r->bfont, &r->skind, &r->sround, &r->body, &r->ring, &r->ptr }; static const int lo[] = { -1, -1, -1, 0, -1, -1, 0, -1, -1, -1 }, hi[] = { NBACK, NFONT, NKIND, 5, NFONT, NKIND, 5, NBODY, NRING, NPTR };
    if (!(p = strstr(t, "\nstyle="))) return -1; p += 7; for (int i = 0; i < 10; i++) { char *e; long v = strtol(p, &e, 10); if (e == p || v < lo[i] || v >= hi[i]) return -1; *g[i] = (int)v; p = *e == ',' ? e + 1 : e; }
    if (!(p = strstr(t, "\ncolours="))) return -1; p += 9; for (int i = 0; i < NCOLA; i++) { n = strcspn(p, ",\r\n"); if (n == 6) { char *e; r->c[i] = (Col)strtoul(p, &e, 16) & 0xffffff; if (e != p + 6) return -1; } else if (n != 1 || *p != '-') return -1; q = p + n; p = *q == ',' ? q + 1 : q; }
    r->isym = r->ishape = r->iground = r->ipaint = 0; r->iedge = E_QUIET;      /* own themes keep the icon they had when the defaults changed (1.3.1) */
    if ((p = strstr(t, "\nicon="))) {                 /* themes from before 1.3.0 have no icon of their own */
        int *h[] = { &r->ic, &r->isym, &r->ishape, &r->iground, &r->ipaint, &r->iedge }; static const int up[] = { 0, NICON, NSHAPE, NGROUND, NPAINT, NEDGE }; p += 6;
        static const char *const was[] = { "Nightlight", "Harbour", "Ember", "Carbon", "Daylight", "Frost", "Paper", "Blossom", "Hairline", "Afterhours", "Rack", "Walnut", "Glass", "Borealis", "Daybreak", "Seraph", "Halo", "Plaza", "Mirage", "Abyss", "Chlorophyll" };       /* 1.3.x wrote a number: 0 or the place in this list */
        n = strcspn(p, ",\r\n"); if (*p >= '0' && *p <= '9') { int k = atoi(p); if (k > 21) return -1; r->ic = k ? pal_no(was[k - 1], strlen(was[k - 1])) + 1 : 0; } else if (n == 1 && *p == '-') r->ic = 0; else if ((r->ic = pal_no(p, n) + 1) < 1) return -1;
        p += n; if (*p == ',') p++;
        for (int i = 1; i < 6; i++) { char *e; long v = strtol(p, &e, 10); if (e == p || v < -1 || v >= up[i]) return -1; if (v >= 0) *h[i] = (int)v; p = *e == ',' ? e + 1 : e; }
        if (!(p = strstr(t, "\niconcolours="))) return -1; p += 13; for (int i = NCOLA; i < NCOL; i++) { n = strcspn(p, ",\r\n"); if (n == 6) { char *e; r->c[i] = (Col)strtoul(p, &e, 16) & 0xffffff; if (e != p + 6) return -1; } else if (n != 1 || *p != '-') return -1; q = p + n; p = *q == ',' ? q + 1 : q; }
    }
    return 0;
}
static int by_file(const void *a, const void *b) { return strcmp((const char *)a + offsetof(__typeof__(mine[0]), file), (const char *)b + offsetof(__typeof__(mine[0]), file)); }
static void mine_load(void)
{
    nmine = 0; DIR *d = opendir(mine_dir()); if (!d) return;
    struct dirent *e; while (nmine < MAXMINE && (e = readdir(d))) { int l = strlen(e->d_name); char p[PATH_MAX]; if (l < 7 || l > 30 || e->d_name[0] == '.' || strcmp(e->d_name + l - 6, ".theme")) continue; snprintf(p, sizeof p, "%s/%s", mine_dir(), e->d_name); char *t = slurp(p, 0); if (!t) continue; if (!recipe_read(t, &mine[nmine].r, mine[nmine].name, sizeof mine[0].name)) snprintf(mine[nmine++].file, sizeof mine[0].file, "%s", e->d_name); else lg("not a theme: %s", p); free(t); }
    closedir(d); qsort(mine, nmine, sizeof mine[0], by_file);
}
static int mine_save(int i, const Recipe *src)       /* i = -1: a new one. Returns its place */
{
    Recipe full = *src; const Recipe *r = &full; int is[5]; icon_style(src, is); full.isym = is[0]; full.ishape = is[1]; full.iground = is[2]; full.ipaint = is[3]; full.iedge = is[4];   /* written out, so that later defaults do not change it */
    char p[PATH_MAX], q[PATH_MAX], t[600], name[32], file[32]; mkdir(mine_dir(), 0755);
    if (i < 0) { if (nmine >= MAXMINE) { snprintf(err, sizeof err, "There is room for %d own themes. Delete one first.", MAXMINE); return -1; } for (int k = 1;; k++) { snprintf(file, sizeof file, "%02d.theme", k); snprintf(p, sizeof p, "%s/%s", mine_dir(), file); snprintf(name, sizeof name, "My theme %d", k); if (!exists(p)) break; } }
    else { strcpy(name, mine[i].name); strcpy(file, mine[i].file); }
    recipe_text(r, name, t, sizeof t); snprintf(p, sizeof p, "%s/%s", mine_dir(), file); snprintf(q, sizeof q, "%s.new", p);
    if (put_file(q, t, strlen(t)) || (rename(q, p) && fail("Cannot save the theme", p))) { unlink(q); return -1; }
    sync_dir(mine_dir()); mine_load(); for (int k = 0; k < nmine; k++) if (!strcmp(mine[k].file, file)) return k;
    snprintf(err, sizeof err, "The theme could not be saved"); return -1;
}
static void mine_delete(int i) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", mine_dir(), mine[i].file); if (unlink(p)) fail("Cannot delete the theme", p); sync_dir(mine_dir()); mine_load(); }

/* ------------------------------------------------------- the installed plugin */
static struct { char path[PATH_MAX - 256]; dev_t dev; ino_t ino; } pl[8]; static int npl; static char other[32];   /* other = a version the themes are not made for */
static int json_str(const char *s, const char *key, char *out, int cap)
{
    char k[40]; snprintf(k, sizeof k, "\"%s\"", key); const char *p = strstr(s, k); if (!p) return -1;
    p += strlen(k); while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p++ != ':') return -1;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p++ != '"') return -1;
    int n = 0; while (*p && *p != '"' && n < cap - 1) out[n++] = *p++;
    out[n] = 0; return 0;
}
static int recover(const char *plug)                 /* the power went during a change: finish or undo it */
{
    char s[PATH_MAX], o[PATH_MAX], n[PATH_MAX]; P(s, "%s/" SKINS, plug); P(o, "%s.old", s); P(n, "%s.new", s);
    if (!exists(s) && is_dir(o)) { if (rename(o, s)) return fail("Cannot restore the theme", s); lg("restored after an interrupted change: %s", s); sync_dir(plug); }
    if (exists(s)) { if (exists(o)) remove_tree(o); if (exists(n)) remove_tree(n); }
    return 0;
}
static void scan_folder(const char *root, const char *sub)
{
    char v[PATH_MAX]; if (snprintf(v, sizeof v, "%s/%sVST2 Plugins", strcmp(root, "/") ? root : "", sub) >= (int)sizeof v) return;
    DIR *d = opendir(v); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        char p[PATH_MAX], j[PATH_MAX], uid[16], ve[32]; struct stat s; if (e->d_name[0] == '.') continue;
        if (snprintf(p, sizeof p, "%s/%s", v, e->d_name) >= (int)sizeof pl[0].path || snprintf(j, sizeof j, "%s/plugin.json", p) >= (int)sizeof j) continue;
        char *t = slurp(j, 0); if (!t) continue;
        int is = !json_str(t, "uid", uid, sizeof uid) && (!strcmp(uid, "SR-8") || !strcasecmp(uid, "0x53522d38")) && !json_str(t, "version", ve, sizeof ve); free(t);   /* the hex form is what the Open MPC installers write */
        if (!is || stat(p, &s)) continue;
        if (strcmp(ve, ver)) { lg("found version %s, not %s: %s", ve, ver, p); snprintf(other, sizeof other, "%s", ve); continue; }
        /* the first test build of the SDK version (2026-12-27) also said 2.0.0, with other parameters: a skin made for 2.0 would press the wrong controls. It had no presets. */
        if (snprintf(j, sizeof j, "%s/Presets", p) >= (int)sizeof j || !is_dir(j)) { lg("found an early test build that is also called %s: %s", ve, p); snprintf(other, sizeof other, "an early test build of %.8s", ve); continue; }
        int dup = 0; for (int i = 0; i < npl; i++) dup |= pl[i].dev == s.st_dev && pl[i].ino == s.st_ino;       /* one drive, two names */
        if (dup || npl == 8) continue;
        strcpy(pl[npl].path, p); pl[npl].dev = s.st_dev; pl[npl++].ino = s.st_ino; lg("found: %s", p);
    }
    closedir(d);
}
static void scan_root(const char *r) { scan_folder(r, ""); scan_folder(r, "MPC Documents/"); scan_folder(r, "Force Documents/"); }
static void find_plugin(void)
{
    npl = 0; other[0] = 0; const char *t = getenv("SR8_ROOTS");
    if (t) { char *b = strdup(t); for (char *s, *q = strtok_r(b, ":", &s); q; q = strtok_r(0, ":", &s)) scan_root(q); free(b); }
    else {
        static const char *fix[] = { "/sdcard", "/data", "/nvme" }; for (int i = 0; i < 3; i++) scan_root(fix[i]);
        DIR *d = opendir("/media"); struct dirent *e; char p[PATH_MAX];
        while (d && (e = readdir(d))) if (e->d_name[0] != '.') { snprintf(p, sizeof p, "/media/%s", e->d_name); scan_root(p); }
        if (d) closedir(d);
        snprintf(p, sizeof p, "%s/../..", dir); scan_root(p);                                                 /* the launcher's own drive */
    }
    for (int i = 0; i < npl; i++) recover(pl[i].path);
}
static int cur_ready = -1, cur_mine = -1;             /* the theme in use */
static void current(void)
{
    char a[PATH_MAX]; cur_ready = cur_mine = -1; if (!npl) return;
    snprintf(a, sizeof a, "%s/" SKINS "/sr8-theme.txt", pl[0].path); char *t = slurp(a, 0);
    if (t && !strstr(t, "\n" MADE)) { lg("the skin was made by the old development version 1.1.0 or 1.2.0, which could mix up the colours"); free(t); return; }
    if (t) { if (!strncmp(t, "SR8-THEME 1\n", 12)) { Recipe r; char nm[32], x[600], y[600]; if (!recipe_read(t, &r, nm, sizeof nm)) { recipe_text(&r, "", x, sizeof x); for (int i = 0; i < nmine; i++) { recipe_text(&mine[i].r, "", y, sizeof y); if (!strcmp(x, y)) cur_mine = i; } } } else if ((cur_ready = pal_no(t, strcspn(t, "\r\n"))) >= N) cur_ready = -1; free(t); return; }
    /* a skin from before this version, or copied by hand: every theme has its own Track Edit icon */
    int w, h, c; float best = 7; snprintf(a, sizeof a, "%s/" SKINS "/browser_images/trackedit.png", pl[0].path); unsigned char *p = stbi_load(a, &w, &h, &c, 4); if (!p) return;
    if (w == 64 && h == 64) for (int i = 0; i < NPAL; i++) { Recipe r = recipe_of(i); Img m; int op; use_recipe(&r); old_icon(&m); unsigned char *b = to_bytes(&m, &op); float d = 0; for (int k = 0; k < 4096; k++) for (int z = 0; z < 4; z++) d += abs(p[k * 4 + z] * (z < 3 ? p[k * 4 + 3] : 255) / 255 - b[k * 4 + z] * (z < 3 ? b[k * 4 + 3] : 255) / 255); d /= 16384; free(b); img_free(&m); if (d < best) { best = d; cur_ready = i; } }
    stbi_image_free(p); if (cur_ready >= N) cur_ready = -1;                     /* a theme that is no longer in the list */
}
/* The new folder is complete on the drive before the old one is moved away, so there is always one whole theme. */
static int apply_one(const Recipe *r, const char *note, const char *plug)
{
    char s[PATH_MAX], o[PATH_MAX], n[PATH_MAX]; P(s, "%s/" SKINS, plug); P(o, "%s.old", s); P(n, "%s.new", s);
    if (remove_tree(n)) return fail("Cannot clear an unfinished change", n);
    if (mkdir(n, 0755)) return fail("Cannot write the theme", n);
    if (make_skin(r, n, note) || (sync_dir(n) && fail("Cannot write the theme", n))) { char k[sizeof err]; strcpy(k, err); remove_tree(n); strcpy(err, k); return -1; }
    if (remove_tree(o)) return fail("Cannot clear an old theme", o);
    if (exists(s) && rename(s, o)) { fail("Cannot replace the theme", s); remove_tree(n); return -1; }
    if (rename(n, s)) { fail("Cannot replace the theme", n); if (exists(o) && rename(o, s)) lg("the old theme could not be put back: %s", o); remove_tree(n); return -1; }
    sync_dir(plug);
    if (remove_tree(o)) lg("could not remove %s; the next start tries again", o);
    sync_dir(plug); alarm(0); lg("changed: %s", s); return 0;
}
static int apply(const Recipe *r, const char *note)
{
    if (!npl) { snprintf(err, sizeof err, "StepRunner-8 %s was not found", ver); return -1; }
    for (int i = 0; i < npl; i++) if (apply_one(r, note, pl[i].path)) return -1;
    return 0;
}

/* ----------------------------------------------------------------- drawing */
static int W = 1280, H = 800; static uint32_t *cv; static float K = 1; static int OX, OY;                      /* design is 1280 x 800, drawn at the screen's own resolution */
enum { BG = 0x1b1c1f, PANEL = 0x26282c, LINE = 0x3a3d43, INK = 0xf1efea, DIM = 0xa8a6a0, ACC = 0xf0803c, BAD = 0xf06a62 };
static uint32_t mix(uint32_t a, uint32_t b, int t) { uint32_t r = 0; for (int s = 0; s < 24; s += 8) r |= ((((a >> s) & 255) * (255 - t) + ((b >> s) & 255) * t) / 255) << s; return r; }
static int sx(float x) { return OX + (int)lroundf(x * K); }
static int sy(float y) { return OY + (int)lroundf(y * K); }
static void rect(float fx, float fy, float fw, float fh, float fr, uint32_t c)
{
    int x0 = sx(fx), y0 = sy(fy), x1 = sx(fx + fw), y1 = sy(fy + fh); float r = fr * K, w = x1 - x0, h = y1 - y0; if (r > h / 2) r = h / 2;
    for (int y = y0 < 0 ? 0 : y0; y < y1 && y < H; y++) for (int x = x0 < 0 ? 0 : x0; x < x1 && x < W; x++) {
        float px = x - x0 + .5f, py = y - y0 + .5f, dx = px < r ? r - px : px > w - r ? px - (w - r) : 0, dy = py < r ? r - py : py > h - r ? py - (h - r) : 0; int a = 255;
        if (dx > 0 && dy > 0) { float d = r - sqrtf(dx * dx + dy * dy) + .5f; a = d <= 0 ? 0 : d >= 1 ? 255 : (int)(d * 255); }
        if (a) cv[y * W + x] = a == 255 ? c : mix(cv[y * W + x], c, a);
    }
}
static stbtt_fontinfo fo[2];
static float text_w(int f, float px, const char *s)
{
    float k = stbtt_ScaleForPixelHeight(&fo[f], px * K), w = 0; int a, l;
    for (; *s; s++) { stbtt_GetCodepointHMetrics(&fo[f], (unsigned char)*s, &a, &l); w += a * k; if (s[1]) w += stbtt_GetCodepointKernAdvance(&fo[f], (unsigned char)*s, (unsigned char)s[1]) * k; }
    return w / K;
}
static void text(int f, float px, float fx, float fy, uint32_t c, int al, const char *s)                       /* fy = middle of the capitals; al 0 left, 1 centre, 2 right */
{
    float k = stbtt_ScaleForPixelHeight(&fo[f], px * K), x = OX + (fx - (al ? text_w(f, px, s) * (al == 1 ? .5f : 1) : 0)) * K; int x0, y0, x1, y1, a, l;
    stbtt_GetCodepointBox(&fo[f], 'H', &x0, &y0, &x1, &y1); float base = roundf(OY + fy * K + y1 * k / 2);
    for (; *s; s++) {
        float fl = floorf(x); int w, h, bx, by; unsigned char *b = stbtt_GetCodepointBitmapSubpixel(&fo[f], k, k, x - fl, 0, (unsigned char)*s, &w, &h, &bx, &by);
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int X = (int)fl + bx + i, Y = (int)base + by + j; if (b[j * w + i] && X >= 0 && X < W && Y >= 0 && Y < H) cv[Y * W + X] = mix(cv[Y * W + X], c, b[j * w + i]); }
        stbtt_FreeBitmap(b, 0); stbtt_GetCodepointHMetrics(&fo[f], (unsigned char)*s, &a, &l); x += a * k;
        if (s[1]) x += stbtt_GetCodepointKernAdvance(&fo[f], (unsigned char)*s, (unsigned char)s[1]) * k;
    }
}
static int load_fonts(void)
{
    static const char *n[2] = { "inter-500.ttf", "inter-700.ttf" }; char p[PATH_MAX];
    for (int i = 0; i < 2; i++) { snprintf(p, sizeof p, "%s/fonts/%s", dir, n[i]); char *b = slurp(p, 0); if (!b || !stbtt_InitFont(&fo[i], (unsigned char *)b, 0)) { lg("font missing: %s", p); return -1; } }
    return 0;
}
#include "ui.h"

static void show(void); static void on_progress(void); static volatile sig_atomic_t leave;
#include "act.h"

/* ------------------------------------------------------------ screen (DRM) */
static int fd = -1, rot = 270; static uint32_t fb; static uint32_t *map; static int PW, PH, pit;
static int bad(const char *s) { lg("%s: %s", s, strerror(errno)); return -1; }
static int panel_rotation(void)                      /* what MPC itself reads; -1 = not there */
{
    static const char *f[] = { "/sys/firmware/devicetree/base/inmusic,panel-rotation", "/proc/device-tree/inmusic,panel-rotation" };
    for (int i = 0; i < 2; i++) { int k = open(f[i], O_RDONLY | O_CLOEXEC); unsigned char v[4]; if (k < 0) continue; int r = read(k, v, 4); close(k); if (r == 4) return v[2] << 8 | v[3]; }
    return -1;
}
static int drm_try(void)
{
    if (fd >= 0) close(fd);
    if ((fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC)) < 0) return bad("card0");
    ioctl(fd, DRM_IOCTL_SET_MASTER, 0);
    static uint32_t cr[16], co[16], en[16], fbs[64]; struct drm_mode_card_res r = { 0 };
    if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &r)) return bad("resources");
    if (r.count_crtcs > 16 || r.count_connectors > 16 || r.count_encoders > 16 || r.count_fbs > 64) return -1;
    r.crtc_id_ptr = (uintptr_t)cr; r.connector_id_ptr = (uintptr_t)co; r.encoder_id_ptr = (uintptr_t)en; r.fb_id_ptr = (uintptr_t)fbs;
    if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &r)) return bad("resources");
    for (unsigned k = 0; k < r.count_connectors; k++) {
        static struct drm_mode_modeinfo m[32]; static uint32_t ce[16], pr[128]; static uint64_t pv[128]; struct drm_mode_get_connector c = { .connector_id = co[k] };
        if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c) || c.connection != 1 || !c.count_modes || c.count_modes > 32 || c.count_encoders > 16 || c.count_props > 128) continue;
        c.modes_ptr = (uintptr_t)m; c.encoders_ptr = (uintptr_t)ce; c.props_ptr = (uintptr_t)pr; c.prop_values_ptr = (uintptr_t)pv;
        if (ioctl(fd, DRM_IOCTL_MODE_GETCONNECTOR, &c) || !c.count_encoders) continue;
        struct drm_mode_get_encoder e = { .encoder_id = c.encoder_id ? c.encoder_id : ce[0] }; if (ioctl(fd, DRM_IOCTL_MODE_GETENCODER, &e)) continue;
        uint32_t crtc = e.crtc_id; for (unsigned i = 0; !crtc && i < r.count_crtcs; i++) if (e.possible_crtcs >> i & 1) crtc = cr[i];
        if (!crtc) continue;
        PW = m[0].hdisplay; PH = m[0].vdisplay;
        struct drm_mode_create_dumb d = { .width = PW, .height = PH, .bpp = 32 }; if (ioctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &d)) return bad("dumb"); pit = d.pitch;
        struct drm_mode_fb_cmd f = { .width = PW, .height = PH, .pitch = pit, .bpp = 32, .depth = 24, .handle = d.handle }; if (ioctl(fd, DRM_IOCTL_MODE_ADDFB, &f)) return bad("addfb"); fb = f.fb_id;
        struct drm_mode_map_dumb md = { .handle = d.handle }; if (ioctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &md)) return bad("map");
        map = mmap(0, d.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, md.offset); if (map == MAP_FAILED) return bad("mmap"); memset(map, 0, d.size);
        uint32_t cid = co[k]; struct drm_mode_crtc s = { .set_connectors_ptr = (uintptr_t)&cid, .count_connectors = 1, .crtc_id = crtc, .fb_id = fb, .mode_valid = 1, .mode = m[0] };
        if (ioctl(fd, DRM_IOCTL_MODE_SETCRTC, &s)) return bad("setcrtc");
        int q = panel_rotation(); rot = PW < PH ? (q == 90 ? 90 : 270) : (q == 180 ? 180 : 0);
        W = PW < PH ? PH : PW; H = PW < PH ? PW : PH; lg("screen %dx%d, turned %d (device says %d)", PW, PH, rot, q); return 0;
    }
    lg("no connected screen"); return -1;
}
static void to_land(int px, int py, int *x, int *y)  /* panel pixel -> picture pixel; also used for touch */
{
    if (rot == 270) { *x = W - 1 - py; *y = px; } else if (rot == 90) { *x = py; *y = H - 1 - px; } else if (rot == 180) { *x = W - 1 - px; *y = H - 1 - py; } else { *x = px; *y = py; }
}
static void show(void)
{
    if (!map) return;
    static uint32_t line[8192];
    for (int py = 0; py < PH; py++) { int x0, y0, x1, y1; to_land(0, py, &x0, &y0); to_land(1, py, &x1, &y1); long st = (long)(y1 - y0) * W + x1 - x0; uint32_t *s = cv + (long)y0 * W + x0; for (int px = 0; px < PW; px++, s += st) line[px] = *s; memcpy((char *)map + (size_t)pit * py, line, PW * 4); }
    struct drm_mode_fb_dirty_cmd d = { .fb_id = fb }; ioctl(fd, DRM_IOCTL_MODE_DIRTYFB, &d);
}
static int canvas(void) { K = fminf(W / 1280.f, H / 800.f); OX = (int)((W - 1280 * K) / 2); OY = (int)((H - 800 * K) / 2); return (cv = malloc((size_t)W * H * 4)) ? 0 : -1; }
static long now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000; }
static void on_progress(void) { static long last; long t = now(); alarm(60); if (t - last < 200) return; last = t; Pal g = GB, b = BT, s = ST, k = KN; int m = mixed, o = on_page; draw(); show(); GB = g; BT = b; ST = s; KN = k; mixed = m; on_page = o; }   /* drawing the cards sets the colours the skin is being made with */

/* ------------------------------------------------------------------- input */
static struct pollfd in[32]; static int nin, tfd = -1, mt = 1, ax0, ay0, aw = 1, ah = 1, tx, ty, slot, down;
static void open_input(void)
{
    for (int i = 0; i < 32; i++) {
        char n[32]; snprintf(n, sizeof n, "/dev/input/event%d", i); int e = open(n, O_RDONLY | O_NONBLOCK | O_CLOEXEC); if (e < 0) continue;
        unsigned char k[KEY_MAX / 8 + 1] = { 0 }; struct input_absinfo a, b; int use = 0; char nm[64] = ""; ioctl(e, EVIOCGNAME(sizeof nm), nm); ioctl(e, EVIOCGBIT(EV_KEY, sizeof k), k);
#define HAS(q) (k[(q) / 8] >> ((q) % 8) & 1)
        int m = !ioctl(e, EVIOCGABS(ABS_MT_POSITION_X), &a) && a.maximum > a.minimum && !ioctl(e, EVIOCGABS(ABS_MT_POSITION_Y), &b) && b.maximum > b.minimum;
        int s = !m && HAS(BTN_TOUCH) && !ioctl(e, EVIOCGABS(ABS_X), &a) && a.maximum > a.minimum && !ioctl(e, EVIOCGABS(ABS_Y), &b) && b.maximum > b.minimum;
        if (tfd < 0 && (m || s)) {
            tfd = e; mt = m; use = 1; ax0 = a.minimum; aw = a.maximum - a.minimum + 1; ay0 = b.minimum; ah = b.maximum - b.minimum + 1; tx = a.value; ty = b.value;
            if (m) {   /* the kernel leaves out values that did not change, so start from slot 0's own */
                struct { uint32_t code; int32_t v[32]; } q = { ABS_MT_POSITION_X, { 0 } }; if (ioctl(e, EVIOCGMTSLOTS(sizeof q), &q) >= 0) tx = q.v[0];
                q.code = ABS_MT_POSITION_Y; if (ioctl(e, EVIOCGMTSLOTS(sizeof q), &q) >= 0) ty = q.v[0];
                if (!ioctl(e, EVIOCGABS(ABS_MT_SLOT), &a)) slot = a.value;
            }
            lg("touch: %s, %d x %d", nm, aw, ah);
        }
        if (HAS(KEY_VOLUMEUP) || HAS(KEY_VOLUMEDOWN) || HAS(KEY_POWER)) use = 1;
        if (!use) { close(e); continue; }
        ioctl(e, EVIOCGRAB, 1); in[nin].fd = e; in[nin++].events = POLLIN;
    }
    if (tfd < 0) lg("no touch screen found");
}
static void on_sig(int s) { (void)s; leave = 1; }
static int loop_once;                                 /* for the tests: stop when there is nothing more to read */
static void loop(void);
static int run(void)
{
    int ok = 0; for (int i = 0; i < 20 && !ok && !leave; i++) { ok = !drm_try(); if (!ok) usleep(250000); }                 /* MPC may still be letting go of the screen */
    if (!ok || canvas()) return 1;
    open_input(); loop();
    if (map) { memset(map, 0, (size_t)pit * PH); struct drm_mode_fb_dirty_cmd d = { .fb_id = fb }; ioctl(fd, DRM_IOCTL_MODE_DIRTYFB, &d); }
    ioctl(fd, DRM_IOCTL_DROP_MASTER, 0); close(fd); return 0;
}
static void loop(void)
{
    long last = now(); int dirty = 1;
    while (!leave) {
        alarm(60);                                                                                                       /* a hang ends the program, and start.sh starts MPC */
        if (dirty) { draw(); show(); dirty = 0; }
        if (now() - last > (edit ? 900000 : 180000)) { lg("no touch for a while"); break; }
        if (poll(in, nin, loop_once ? 0 : 500) <= 0) { if (loop_once) break; continue; }
        for (int i = 0; i < nin && !leave; i++) {
            if (!(in[i].revents & POLLIN)) { if (in[i].revents) in[i].fd = -1; continue; }
            struct input_event e[64]; alarm(60); int n = read(in[i].fd, e, sizeof e) / (int)sizeof *e; last = now();
            for (int k = 0; k < n && !leave; k++) {
                int t = e[k].type, c = e[k].code, v = e[k].value;
                if (in[i].fd == tfd) {
                    if (t == EV_ABS && mt) { if (c == ABS_MT_SLOT) slot = v; else if (!slot) { if (c == ABS_MT_POSITION_X) tx = v; else if (c == ABS_MT_POSITION_Y) ty = v; else if (c == ABS_MT_TRACKING_ID) down = v >= 0 ? 1 : 2; } }
                    else if (t == EV_ABS) { if (c == ABS_X) tx = v; else if (c == ABS_Y) ty = v; }
                    else if (t == EV_KEY && c == BTN_TOUCH && !mt) down = v ? 1 : 2;
                    else if (t == EV_SYN && c == SYN_REPORT && down) {
                        int x, y; to_land((int)((long long)(tx - ax0) * PW / aw), (int)((long long)(ty - ay0) * PH / ah), &x, &y); int h = hit(x, y);
                        static int first = 1, start; if (first) { start = h; first = 0; }
                        if (down == 1) { if (is_slider(start)) { slide(start, x); dirty = 1; } else { int q = h == start ? h : NONE; if (q != press) { press = q; dirty = 1; } } }
                        else { int q = press; press = NONE; down = 0; first = 1; dirty = 1; if (q != NONE && h == q) act(q); else if (is_slider(start)) settle(); }
                    }
                } else if (t == EV_KEY && v == 1) {                                                                      /* volume keys = other theme, power = back */
                    if (c == KEY_VOLUMEUP) step_theme(-1); else if (c == KEY_VOLUMEDOWN) step_theme(1); else if (c == KEY_POWER) leave = 1; else continue;
                    dirty = 1;
                }
            }
        }
    }
}
static int self_test(void)
{
    int bad_ = 0; char p[PATH_MAX]; static const char *f[] = { "skin.tbl", "scene.tbl", "TUI.json", "Q-Links.json", "Q-Links - 8by1.json", "soundsmode.png" };
    for (int k = 0; k < 6; k++) { snprintf(p, sizeof p, "%s/skin/%s", dir, f[k]); if (access(p, R_OK)) { lg("missing: %s", p); bad_ = 1; } }
    for (int k = 0; k < NBACK - B_BOREALIS; k++) { snprintf(p, sizeof p, "%s/skin/pictures/%s.jpg", dir, picture_n[k]); if (access(p, R_OK)) { lg("missing: %s", p); bad_ = 1; } }
    snprintf(p, sizeof p, "%s/skin/skin.tbl", dir); char *t = slurp(p, 0); int n = 0; for (char *c = t; c && *c; c++) n += *c == '\n'; free(t); if (n != NPICS) { lg("skin.tbl has %d pictures, not %d", n, NPICS); bad_ = 1; }
    lg(bad_ ? "self-test FAILED" : "self-test ok, themes for %s", ver); return bad_;
}
#ifndef TEST
int main(int c, char **v)
{
    for (int i = 3; i < 1024; i++) close(i);         /* nothing of MPC's may stay open here, above all not the screen */
    if (c < 2) { fprintf(stderr, "themes_app DIR [--self-test | --apply NAME]\n"); return 1; }
    snprintf(dir, sizeof dir, "%s", v[1]); char p[PATH_MAX]; snprintf(p, sizeof p, "%s/skin/version.txt", dir); char *s = slurp(p, 0);
    if (!s || sscanf(s, "%31s", ver) != 1) { lg("missing: %s", p); return 1; }
    if (load_fonts() || gen_fonts()) return 1;
    const char *m = c > 2 ? v[2] : "";
    if (!strcmp(m, "--self-test")) return self_test();
    find_plugin(); mine_load(); current(); start_at_current(); lg("in use: %s; own themes: %d", cur_ready >= 0 ? PAL[cur_ready].name : cur_mine >= 0 ? mine[cur_mine].name : "none of these", nmine);
    if (!strcmp(m, "--apply") && c > 3) { Recipe r; int k = pal_no(v[3], strlen(v[3])); char t[600]; if (k >= 0) { r = recipe_of(k); snprintf(t, sizeof t, "%s\n", PAL[k].name); } else { for (k = 0; k < nmine; k++) if (!strcmp(mine[k].name, v[3])) break; if (k == nmine) { lg("no such theme"); return 1; } r = mine[k].r; recipe_text(&r, mine[k].name, t, sizeof t); } k = apply(&r, t); if (k) lg("%s", err); return k ? 1 : 0; }
    if (!strcmp(m, "--shot") && c > 5) {
        W = atoi(v[4]); H = atoi(v[5]); if (canvas()) return 1;
        draw(); for (int i = 6; i < c; i++) { int id = atoi(v[i]); char *e = strchr(v[i], ':'); if (e) { Box b = box(id); slide(id, sx(b.x + b.w * atof(e + 1))); settle(); } else act(id); draw(); }
        FILE *f = fopen(v[3], "wb"); if (!f) return 1; fprintf(f, "P6 %d %d 255\n", W, H); for (int i = 0; i < W * H; i++) { fputc(cv[i] >> 16, f); fputc(cv[i] >> 8, f); fputc(cv[i], f); } return fclose(f) ? 1 : 0;
    }
    if (m[0]) { lg("unknown: %s", m); return 1; }
    signal(SIGTERM, on_sig); signal(SIGINT, on_sig); return run();
}
#endif
