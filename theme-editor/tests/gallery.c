/* gallery APP_FOLDER OUT.ppm : every surface, button style and knob part */
#define TEST
#include "../src/themes_app.c"
int main(int c, char **v)
{
    (void)c; snprintf(dir, sizeof dir, "%s", v[1]); if (gen_fonts()) return 1; Img m = img_new(1900, 1720); rr(&m, 0, 0, 1900, 1720, 0, 0x101113, 1);
    static const Col pg[] = { 0x26304a, 0x123038, 0x4b2a2a, 0x2c3a22, 0x3a2a4a, 0x8a3b2a, 0x20242a, 0x16324a };
    for (int i = 0; i < NBACK; i++) { Recipe r = recipe_of(0); r.back = i; r.c[C_GROUND] = pg[i]; r.bkind = i % NKIND; r.skind = (i + 3) % NKIND; r.body = 1 + i; r.ring = 1 + i % 8; r.ptr = 1 + i % 7; r.bfont = r.hfont = i % NFONT; r.c[C_MAIN] = palette(16 + (i * 3 + 1) % 24); r.c[C_LIT] = palette(16 + (i * 5 + 3) % 24); r.c[C_LIGHT] = palette(16 + (i * 5 + 3) % 24); Img p = page(&r, i & 1); for (int y = 0; y < 230; y++) for (int x = 0; x < 468; x++) { float q[4] = { 0 }; for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) { int X = (int)((x + b / 3.f) * 1280 / 468), Y = (int)((y + a / 3.f) * 628 / 230); for (int z = 0; z < 4; z++) q[z] += p.p[((size_t)Y * 1280 + X) * 4 + z] / 9; } memcpy(m.p + ((size_t)(y + i / 4 * 238) * 1900 + x + i % 4 * 475) * 4, q, 16); } img_free(&p); }
    for (int i = 0; i < NRING; i++) for (int b = 0; b < NBODY; b++) { Recipe r = recipe_of(b % 2 ? 0 : 4); r.body = b; r.ring = i; r.ptr = (i + b) % NPTR; r.c[C_LIGHT] = palette(24 + (i + b) % 8); if (b > 2 && i % 3 == 1) r.c[C_BODY] = palette(24 + 8 + (i * 3 + b) % 16); use_recipe(&r); float x = b * 118 + 4, y = 486 + i * 118; rr(&m, x, y, x + 112, y + 112, 6, GB.panel, 1); knob(&m, x + 56, y + 56, 1.25f, .68f, &r); }
    for (int k = 0; k < NKIND; k++) for (int q = 0; q < 4; q++) { Recipe r = recipe_of(0); r.bkind = r.skind = k; r.bround = r.sround = q + 1; r.c[C_MAIN] = palette(24 + (k * 2 + q) % 8); r.c[C_LIT] = r.c[C_MAIN]; r.c[C_IDLE] = q == 3 ? 0xd8d2c4 : NONE_C; use_recipe(&r); Img t = img_new(290, 90); rr(&t, 0, 0, 290, 90, 0, GB.bg, 1); btn(&t, &BT, 4, 4, 132, 39, "RND VEL", "a", 0, 15); btn(&t, &BT, 4, 47, 132, 39, "PRINT", "grey", 0, 15); cell(&t, &ST, 144, 3, 1); cell(&t, &ST, 216, 3, 0); over(&m, &t, 1306 + (q & 1) * 296, 486 + k * 200 + (q / 2) * 96); img_free(&t); }
    int op; unsigned char *b = to_bytes(&m, &op); FILE *f = fopen(v[2], "wb"); fprintf(f, "P6 1900 1720 255\n"); fwrite(b, op ? 3 : 4, 1900 * 1720, f); fclose(f); return 0;
}
