/* mixes APP_FOLDER OUT.ppm : the painted backgrounds with other parts and in other colours; the glass parts on other pages */
#define TEST
#include "../src/themes_app.c"
int main(int c, char **v)
{
    (void)c; snprintf(dir, sizeof dir, "%s", v[1]); if (gen_fonts()) return 1; W = 1296; H = 16 * 212; Img o = img_new(W, H); int n = 0;
    static const char *const bt[] = { "Nightlight", "Afterhours", "Glass", "Daylight", "Walnut", "Rack", "Hairline", "Ember" }; static const Col g[] = { 0x7a1020, 0x202020, 0xd8b060, 0x103a80, 0x2f6b3a, 0xffffff, 0x8a5cc0, 0xe08030 };
#define TH(q) pal_no(bt[(q) % 8], strlen(bt[(q) % 8]))
#define ADD do { Img m = page(&r, n % 2); for (int y = 0; y < 209; y++) for (int x = 0; x < 426; x++) for (int z = 0; z < 4; z++) { float s = 0; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) s += m.p[((size_t)(y * 3 + j) * 1280 + x * 3 + i) * 4 + z]; o.p[((size_t)(n / 3 * 212 + y) * W + n % 3 * 432 + x) * 4 + z] = s / 9; } img_free(&m); n++; } while (0)
    for (int i = 0; i < 16; i++) { Recipe r = recipe_of(TH(i)); r.back = B_BOREALIS + i; ADD; r = recipe_of(TH(i + 3)); r.back = B_BOREALIS + i; r.st = TH(i + 1); r.kn = TH(i + 5); ADD; r = recipe_of(TH(i)); r.back = B_BOREALIS + i; r.bkind = r.skind = FROST; r.c[C_GROUND] = g[i % 8]; ADD; }
    FILE *f = fopen(v[2], "wb"); fprintf(f, "P6 %d %d 255\n", W, H); for (int i = 0; i < W * H; i++) for (int z = 0; z < 3; z++) fputc((int)(sat(o.p[i * 4 + z]) * 255), f); return fclose(f);
}
