/* Letters drawn with a finger. SPDX-License-Identifier: Apache-2.0
 * A letter is one to four strokes. They are brought to one size, and 64 points spread evenly along them are counted on a grid of 5 x 5: how much line runs level, upright, and along the two
 * diagonals in each part. A small neural network (net.h, learned from the letters of 60 people: tools/net) turns that into a cost for every letter, so that the dictionary can decide between
 * those that look alike. One more answer of it is "not one letter": that keeps the strokes of two letters apart. The letters a user has drawn once on the lesson page count in as well. */
#include "net.h"
#define WS 4u                      /* strokes of a letter at most */
#define WN_S 8u                    /* strokes that are looked at together */
#define FP 64                      /* points along a letter */
#define NO_LETTER 36u
#ifndef W_PAUSE
#define W_PAUSE 50                 /* how much the pause between two strokes counts: for one letter when it is short, against it when it is long */
#endif
#ifndef W_MOST
#define W_MOST 90
#endif
#ifndef W_T0
#define W_T0 80
#endif
#ifndef W_TV
#define W_TV 120000                /* a usual pause between letters, in ms: W_T0 + this / the speed of the finger in pixels a second */
#endif
#ifndef W_SIDE
#define W_SIDE 12                  /* against one letter: the new stroke stands beside the others */
#endif
#ifndef W_OWN
#define W_OWN 4                    /* how much the user's own letter counts */
#endif
#ifndef W_OWN_T
#define W_OWN_T 60                 /* and how far from it a drawn one may be */
#endif
#define W_GAP_MS 1200u             /* after such a pause a new letter begins */
#define WR 40u                     /* points kept of a stroke */
#define MAGIC_L (0x314c5341u ^ NET_ID)      /* "ASL1", and which network: its view of a letter is what is kept */
typedef struct { short x[WR], y[WR]; u32 n; } Stroke;
typedef struct { u32 magic, crc, have; u8 v[26][NH / 2]; } Letters;   /* l.bin: how the user draws each letter, as the network sees it, 4 bits each */
typedef struct { Letters own; Stroke s[WN_S]; u32 ns, t_up, speed, from, end; i32 cost[37]; u8 f[NF], see[NH];
    i32 c[WN_S][WS], gaps[WN_S]; char l[WN_S][WS]; u8 w[WN_S][WS][26], take[WN_S], cut[WN_S + 1u]; } Write;      /* for the last 1..4 strokes up to each one: how well they are a letter, which, and the cost of the others */

static i32 wr_len(i32 dx, i32 dy) { i32 a, b; dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy; a = dx > dy ? dx : dy; b = dx > dy ? dy : dx; return b * 2 > a ? (a * 27 + b * 18) / 32 : (a * 31 + b * 9) / 32; }
#define FG 5
#define FTOP ((FG - 1) * 64)
/* v (0..64) shared between the four parts of the grid around x, y (0..FTOP) */
static void splat(u8 *f, i32 x, i32 y, u32 ch, i32 v) {
    i32 cx = x >> 6, cy = y >> 6, fx = x & 63, fy = y & 63, i, j;
    for (j = 0; j < 2; j++) for (i = 0; i < 2; i++) { i32 w = (i ? fx : 64 - fx) * (j ? fy : 64 - fy) / 64 * v / 48, t; u8 *p; if (!w || cx + i >= FG || cy + j >= FG) continue; p = &f[((cy + j) * FG + cx + i) * 4 + (i32)ch]; t = *p + w; *p = t > 255 ? 255 : (u8)t; }
}
static i32 wr_at(i32 v, i32 mid2, i32 size) { return ((2 * v - mid2) * 128 / size + 128) * (FTOP - 1) / 256; }
static void wr_feat(const Stroke *s, u32 ns, u8 *f) {
    i32 x0 = 32000, x1 = -32000, y0 = 32000, y1 = -32000, all = 0, done = 0, want, w, h, ww, hh, k = 0, m; u32 i, j; const Stroke *b = &s[ns - 1u];
    fill8(f, 0, NF);
    for (i = 0; i < ns; i++) for (j = 0; j < s[i].n; j++) {
        i32 x = s[i].x[j], y = s[i].y[j]; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y;
        if (j) all += wr_len(x - s[i].x[j - 1], y - s[i].y[j - 1]);
    }
    w = ww = x1 - x0; h = hh = y1 - y0; if (w < h / 2) w = h / 2; if (h < w / 2) h = w / 2; if (w < 1) w = 1; if (h < 1) h = 1; if (!all) all = 1;      /* broad and narrow hands alike, but an l stays thin */
    x0 += x1; y0 += y1; want = all / (2 * FP);
    for (i = 0; i < ns; i++) for (j = 1; j < s[i].n; j++) {
        i32 ax = s[i].x[j - 1], ay = s[i].y[j - 1], dx = s[i].x[j] - ax, dy = s[i].y[j] - ay, d = wr_len(dx, dy), nx = dx * 256 / w, ny = dy * 256 / h, nd = wr_len(nx, ny), q; if (!d) continue;
        if (!nd) nd = 1;
        nx = nx * 64 / nd; ny = ny * 64 / nd; q = nx * ny / 45;
        while (k < FP && want <= done + d) {
            i32 t = want - done, x = wr_at(ax + dx * t / d, x0, w), y = wr_at(ay + dy * t / d, y0, h);
            splat(f, x, y, 0, nx * nx / 64); splat(f, x, y, 1, ny * ny / 64); splat(f, x, y, q > 0 ? 2 : 3, q > 0 ? q : -q);
            k++; want = all * (2 * k + 1) / (2 * FP);
        }
        done += d;
    }
    f += FG * FG * 4; f[ns > 2u ? 2 : ns - 1u] = 128; m = ww + hh; if (m < 1) m = 1; f[3] = (u8)(ww * 255 / m); m = all * 48 / m; f[4] = m > 255 ? 255 : (u8)m;
#define AT(i, p, j) f[i] = (u8)(wr_at((p)->x[j], x0, w) * 255 / FTOP); f[i + 1] = (u8)(wr_at((p)->y[j], y0, h) * 255 / FTOP)
    AT(5, s, 0); AT(7, b, b->n - 1u); AT(9, b, 0); f[11] = 128;
}
static i32 nib(const u8 *p, u32 i) { i32 v = p[i >> 1] >> (i & 1u ? 4 : 0) & 15; return v > 7 ? v - 16 : v; }
/* the cost of every letter (or digit) for these strokes, 0 for the best of them; returns that one. *doubt: how much rather they are not one letter. A cost of 12 is a factor of e */
static u32 wr_read(Write *w, const Stroke *s, u32 ns, int digits, i32 *doubt) {
    i32 z[NH], top = -0x7fffffff; u32 i, j, best, a = digits ? 26u : 0, e = digits ? 36u : 26u; const u8 *p = NET1; wr_feat(s, ns, w->f);
    for (i = 0; i < NH; i++) { i32 v = NETB[i]; for (j = 0; j < NF; j++) v += nib(p, j) * w->f[j]; p += NF / 2; if (v < 0) v = 0; z[i] = v >> 3; v >>= NET_SEE; w->see[i] = v > 15 ? 15 : (u8)v; }
    for (p = NET2, i = 0; i < 37u; i++) { i32 v = 0; for (j = 0; j < NH; j++) v += nib(p, j) * z[j]; p += NH / 2; w->cost[i] = (v >> 6) * NETM[i] / 4096 + NETC[i]; }
    for (i = a; i < e; i++) if (w->cost[i] > top) top = w->cost[i];
    *doubt = w->cost[NO_LETTER] > top ? w->cost[NO_LETTER] - top : 0;      /* the user's letters do not speak here: a part of one looks like another too easily */
    if (!digits) for (i = 0; i < 26u; i++) if (w->own.have >> i & 1u) {
        i32 d = 0; for (j = 0; j < NH; j++) { i32 q = (w->own.v[i][j >> 1] >> (j & 1u ? 4 : 0) & 15) - w->see[j]; d += q < 0 ? -q : q; }
        if (d < W_OWN_T) w->cost[i] += (W_OWN_T - d) * W_OWN;
    }
    for (top = -0x7fffffff, best = a, i = a; i < e; i++) if (w->cost[i] > top) { top = w->cost[i]; best = i; }
    for (i = a; i < e; i++) w->cost[i] = top - w->cost[i];
    return best;
}
static void wr_box(const Stroke *s, i32 *b) { u32 j; b[0] = b[1] = 32000; b[2] = b[3] = -32000; for (j = 0; j < s->n; j++) { i32 x = s->x[j], y = s->y[j]; if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (x > b[2]) b[2] = x; if (y > b[3]) b[3] = y; } }
/* the stroke w->s[w->ns], drawn `gap` ms after the one before, joins the others: as a part of the last letter or as a new one */
static void wr_add(Write *w, u32 gap, int digits) {
    u32 k = w->ns++, m, i; i32 join, sum = 0, all[WN_S + 1], usual = W_T0 + W_TV / (i32)(w->speed ? w->speed : 900u);
    for (m = 0; m < WS && m <= k; m++) {
        u32 b; i32 doubt; if (m && w->cut[k - m + 1u]) break;
        b = wr_read(w, &w->s[k - m], m + 1u, digits, &doubt);
        if (m > 1u) sum += w->gaps[k - m + 1u];
        if (m == 1) { i32 p[4], q[4]; wr_box(&w->s[k - 1u], p); wr_box(&w->s[k], q); join = ((i32)gap - usual) * W_PAUSE / usual; if (join > W_MOST) join = W_MOST; if (q[0] > p[2] + (p[3] - p[1]) / 3) join += W_SIDE; w->gaps[k] = sum = join; }
        w->c[k][m] = doubt + sum; w->l[k][m] = (char)(b < 26u ? 'a' + b : '0' + b - 26u);
        for (i = 0; i < 26u && !digits; i++) w->w[k][m][i] = w->cost[i] > 250 ? 250u : (u8)w->cost[i];
    }
    for (; m < WS; m++) w->c[k][m] = 0xffffff;
    all[0] = 0; for (i = 0; i <= k; i++) { all[i + 1u] = 0x7fffffff; for (m = 0; m < WS && m <= i; m++) if (all[i - m] + w->c[i][m] < all[i + 1u]) { all[i + 1u] = all[i - m] + w->c[i][m]; w->take[i] = (u8)m; } }
}
/* which stroke ends the first letter; the strokes of the others follow */
static u32 wr_first(Write *w) { u32 i = w->ns - 1u; while (i > w->take[i]) i -= w->take[i] + 1u; return i; }
static void wr_drop(Write *w) {                                       /* the first letter stays as it is: room for more */
    u32 n = wr_first(w) + 1u, i, m; for (i = n; i < w->ns; i++) { mcopy(&w->s[i - n], &w->s[i], sizeof(Stroke)); w->take[i - n] = w->take[i]; w->gaps[i - n] = w->gaps[i]; for (m = 0; m < WS; m++) { w->c[i - n][m] = m <= i - n ? w->c[i][m] : 0xffffff; w->l[i - n][m] = w->l[i][m]; mcopy(w->w[i - n][m], w->w[i][m], 26); } }
    for (i = 0; i <= WN_S; i++) w->cut[i] = i + n <= WN_S ? w->cut[i + n] : 0;
    w->ns -= n; w->from++;
}
/* these strokes are how the user draws this letter */
static void wr_own(Write *w, u32 ns, u32 letter) {
    i32 d; u32 j; u8 *v = w->own.v[letter]; w->own.have &= ~(1u << letter); (void)wr_read(w, w->s, ns, 0, &d); for (j = 0; j < NH; j += 2u) v[j >> 1] = (u8)(w->see[j] | w->see[j + 1u] << 4);
    w->own.have |= 1u << letter;
}
