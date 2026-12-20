#define WS 4u
#define WR 40u
#define FG 5                       /* the grid of the features is FG x FG */
#define FN (FG * FG * 8 + 12)
#define FP 64                      /* points along the letter */
typedef struct { short x[WR], y[WR]; u32 n; } Stroke;
static i32 wr_len(i32 dx, i32 dy) { i32 a, b; dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy; a = dx > dy ? dx : dy; b = dx > dy ? dy : dx; return b * 2 > a ? (a * 27 + b * 18) / 32 : (a * 31 + b * 9) / 32; }
static void splat(u8 *f, i32 x, i32 y, u32 ch, i32 v) {     /* x, y: 0..(FG-1)*64; v 0..64 */
    i32 cx = x >> 6, cy = y >> 6, fx = x & 63, fy = y & 63, i, j;
    for (j = 0; j < 2; j++) for (i = 0; i < 2; i++) { i32 w = (i ? fx : 64 - fx) * (j ? fy : 64 - fy) / 64 * v / 48, t; u8 *p; if (!w || cx + i >= FG || cy + j >= FG) continue; p = &f[((cy + j) * FG + cx + i) * 8 + ch]; t = *p + w; *p = t > 255 ? 255 : (u8)t; }
}
static void wr_feat(const Stroke *s, u32 ns, u8 *f) {
    i32 x0 = 32000, x1 = -32000, y0 = 32000, y1 = -32000, all = 0, done = 0, want, w, h, W, H, k = 0; u32 i, j;
    for (i = 0; i < FN; i++) f[i] = 0;
    for (i = 0; i < ns; i++) for (j = 0; j < s[i].n; j++) {
        i32 x = s[i].x[j], y = s[i].y[j]; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
        if (j) all += wr_len(x - s[i].x[j - 1], y - s[i].y[j - 1]);
    }
    w = W = x1 - x0; h = H = y1 - y0; if (w < h / 2) w = h / 2; if (h < w / 2) h = w / 2; if (!w) w = 1; if (!h) h = 1; if (!all) all = 1;
#define PX(v) (((2 * (v) - x0 - x1) * 128 / w + 128) * ((FG - 1) * 64 - 1) / 256)
#define PY(v) (((2 * (v) - y0 - y1) * 128 / h + 128) * ((FG - 1) * 64 - 1) / 256)
    want = all / (2 * FP);
    for (i = 0; i < ns; i++) for (j = 1; j < s[i].n; j++) {
        i32 ax = s[i].x[j - 1], ay = s[i].y[j - 1], dx = s[i].x[j] - ax, dy = s[i].y[j] - ay, d = wr_len(dx, dy), nx = dx * 256 / w, ny = dy * 256 / h, nd = wr_len(nx, ny); if (!d) continue;
        if (!nd) nd = 1;
        nx = nx * 64 / nd; ny = ny * 64 / nd;
        while (k < FP && want <= done + d) {
            i32 t = want - done, x = PX(ax + dx * t / d), y = PY(ay + dy * t / d), q = nx * ny / 45;
            if (nx > 0) splat(f, x, y, 0, nx); else splat(f, x, y, 1, -nx);
            if (ny > 0) splat(f, x, y, 2, ny); else splat(f, x, y, 3, -ny);
            splat(f, x, y, 4, nx * nx / 64); splat(f, x, y, 5, ny * ny / 64); splat(f, x, y, q > 0 ? 6 : 7, q > 0 ? q : -q);
            k++; want = all * (2 * k + 1) / (2 * FP);
        }
        done += d;
    }
    f += FG * FG * 8; f[0] = ns == 1u ? 128 : 0; f[1] = ns == 2u ? 128 : 0; f[2] = ns > 2u ? 128 : 0; { i32 m = W + H ? W + H : 1, q; f[3] = (u8)(W * 255 / m); q = all * 48 / m; f[4] = q > 255 ? 255 : (u8)q; }
    if (ns) { const Stroke *a = &s[0], *b = &s[ns - 1u]; f[5] = (u8)(PX(a->x[0]) * 255 / ((FG - 1) * 64)); f[6] = (u8)(PY(a->y[0]) * 255 / ((FG - 1) * 64)); f[7] = (u8)(PX(b->x[b->n - 1u]) * 255 / ((FG - 1) * 64)); f[8] = (u8)(PY(b->y[b->n - 1u]) * 255 / ((FG - 1) * 64));
        f[9] = (u8)(PX(b->x[0]) * 255 / ((FG - 1) * 64)); f[10] = (u8)(PY(b->y[0]) * 255 / ((FG - 1) * 64)); f[11] = 128; }
}
