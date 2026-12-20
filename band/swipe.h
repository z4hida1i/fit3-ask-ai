/* Finds the word that was meant: from the line a finger drew over the keys, or from the keys that were tapped. SPDX-License-Identifier: Apache-2.0
 * A line: the drawn line and the line through the keys of a word are cut into the same number of equal steps; the closest wins (the idea of SHARK2, Kristensson and Zhai, 2004).
 * Taps: how far each tap lies from the key it should have hit; one letter too many, missing or swapped is seen too. How common a word is, the user's own words and what usually follows the
 * word before count in both. Whole numbers only: an app is linked without a maths library. Distances are 16ths of a pixel; a row counts as SW_ROW pixels, whatever the height of the keys.
 * The dictionary (d.bin, tools/make_words.py) stays in its file: only the words that begin and end near the two ends of the line are read. Without it the few WORDS are used. */
#include "words.h"
#define f_seek(fd, off) F(0x2c1430c4, long long, (i32, long long, i32))(fd, off, 0)
#ifndef SW_STEPS
#define SW_STEPS 24
#endif
#define SW_POINTS 96u
#ifndef SW_ROW
#define SW_ROW 62
#endif
#ifndef SW_WORST
#define SW_WORST (32 * 16)
#endif
#ifndef SW_NEAR
#define SW_NEAR 36                 /* the same in the first search */
#endif
#ifndef SW_FAR
#define SW_FAR 64                  /* pixels: so far from the line may a word begin and end in the second search */
#endif
#ifndef SW_LOOSE
#define SW_LOOSE 2                 /* and so many times further from it lie */
#endif
#define SW_RARE_MS 300u            /* the rare words are searched for this long at most */
#define SW_MS 1200u                /* and all of them */
#define NO_PREV 0x10000u           /* no word has this hash */
#ifndef W_PLACE
#define W_PLACE 1
#endif
#ifndef W_SHAPE
#define W_SHAPE 1
#endif
#ifndef W_COMMON
#define W_COMMON 8                 /* cost of one step (of 31) less common: lines */
#endif
#ifndef W_OUT
#define W_OUT 249u                 /* a drawn letter that looks less alike is another one */
#endif
#ifndef W_Q
#define W_Q 4                       /* quarters: how much the look of a drawn letter counts against how common a word is */
#endif
#ifndef W_FIRST
#define W_FIRST 100u               /* the same for the first letter: each one more is another part of the dictionary to read */
#endif
#define T_COMMON 14                /* the same for taps */
#define OWN 256u
#define PAIRS 384u
#define RD 4096u
#define WL 24u                     /* a word and its zero: at most 20 letters in the dictionary */
typedef struct { char w[21]; u8 n, how, pad; } Own;                   /* n: times used; how: 1 a name, 2 capitals, 3 Roman Urdu, 4 not in the dictionary */
typedef struct { u16 prev, next, n; } Pair;                           /* the word before (a hash), the index of the word, times */
typedef struct { u32 magic, crc, at; i32 aim[2]; Own w[OWN]; Pair p[PAIRS]; } Mem;
typedef struct {
    i32 x[26], y[26]; u16 far[26][26];                                /* the middles of the letter keys, and how far they are apart */
    i32 px[SW_POINTS], py[SW_POINTS], len; u32 n, on;                 /* the finger's line */
    i32 ax[SW_STEPS], ay[SW_STEPS], bx[SW_STEPS], by[SW_STEPS], kx[WL], ky[WL], seg[SW_POINTS], all;
    u32 ok, pos[2][677], size, ed, loose, pairs_at, pairs_len, rp, re, left, t0, took; i32 fd; u8 rd[RD + 8u];
    char best[4][WL], fix[WL]; i32 cost[4], c_fix, c_more; u8 how[4], h_fix; u32 found, mode, known, h_known, k_fix;
    u8 wc[WL][26]; u32 wm;                                            /* letters drawn on the Write page (bits): what each of the alphabet costs there */
    char tw[WL]; i32 tx[WL], ty[WL]; u32 tn;                          /* the word that is being tapped */
    char next[3][WL]; u8 h_next[3]; u32 n_next, prev; Mem mem;
} Swipe;
enum { M_LINE = 0, M_TAPS, M_KNOWN };

static i32 apart(i32 dx, i32 dy) { i32 a, b; dx = dx < 0 ? -dx : dx; dy = dy < 0 ? -dy : dy; a = dx > dy ? dx : dy; b = dx > dy ? dy : dx; return b * 2 > a ? (a * 27 + b * 18) / 32 : (a * 31 + b * 9) / 32; }      /* within 3% */
static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static u32 hash16(const char *w) { u32 h = 7; while (*w) h = h * 31u + (u8)*w++; return (h ^ h >> 16) & 0xffffu; }
static Own *own_find(Swipe *s, const char *w) { u32 i; for (i = 0; i < OWN; i++) if (s->mem.w[i].w[0] == w[0] && s->mem.w[i].n && same(s->mem.w[i].w, w)) return &s->mem.w[i]; return 0; }
/* the user's own words and what follows the word before: how much cheaper */
static i32 bonus(Swipe *s, const char *w) {
    i32 b = 0; u32 i; Own *o = own_find(s, w);
    if (o) { b = o->how & 4 && o->n < 2 ? -30 : 10 + 8 * (o->n > 6 ? 6 : o->n); for (i = 0; i < PAIRS; i++) if (s->mem.p[i].n && s->mem.p[i].prev == s->prev && &s->mem.w[s->mem.p[i].next] == o) b += 30 + 6 * (s->mem.p[i].n > 5 ? 5 : s->mem.p[i].n); }
    for (i = 0; i < s->n_next; i++) if (same(s->next[i], w)) { b += 25; break; }
    return b;
}
static void sw_offer(Swipe *s, const char *w, i32 cost, u32 how) {
    i32 i, k; for (i = 0; i < (i32)s->found; i++) if (same(s->best[i], w)) { if (cost >= s->cost[i]) return; for (k = i; k + 1 < (i32)s->found; k++) { mcopy(s->best[k], s->best[k + 1], WL); s->cost[k] = s->cost[k + 1]; s->how[k] = s->how[k + 1]; } s->found--; break; }
    for (i = 0; i < 4; i++) if (i >= (i32)s->found || cost < s->cost[i]) break;
    if (i == 4) return;
    if (s->found < 4u) s->found++;
    for (k = (i32)s->found - 1; k > i; k--) { mcopy(s->best[k], s->best[k - 1], WL); s->cost[k] = s->cost[k - 1]; s->how[k] = s->how[k - 1]; }
    put(s->best[i], w); s->cost[i] = cost; s->how[i] = (u8)(how & 3u);
}

/* ---- lines ---- */
static void sw_cut(const i32 *x, const i32 *y, const i32 *seg, i32 all, u32 n, i32 *ox, i32 *oy) {
    i32 done = 0, want = all / (SW_STEPS - 1); u32 i, k = 1; ox[0] = x[0]; oy[0] = y[0];
    for (i = 1; i < n && k < SW_STEPS; i++) {
        i32 d = seg[i]; while (k < SW_STEPS && want <= done + d) { i32 t = want - done; if (d) { ox[k] = x[i - 1] + (x[i] - x[i - 1]) * t / d; oy[k] = y[i - 1] + (y[i] - y[i - 1]) * t / d; } else { ox[k] = x[i]; oy[k] = y[i]; } k++; want = all * (i32)k / (SW_STEPS - 1); }
        done += d;
    }
    for (; k < SW_STEPS; k++) { ox[k] = x[n - 1]; oy[k] = y[n - 1]; }
}
static void line_word(Swipe *s, const char *w, u32 common, u32 how) {
    u32 n = 0, i; i32 d = 0, f = 0, mx = 0, my = 0, all = 0, e, seg[WL], lim; int c = -1, k;
    for (i = 0; w[i]; i++) if (w[i] != '\'' && (k = w[i] - 'a') != c) { if (c >= 0) all += s->far[c][k]; seg[n] = c >= 0 ? s->far[c][k] : 0; s->kx[n] = s->x[k]; s->ky[n++] = s->y[k]; c = k; }
    e = all - s->all; e = e < 0 ? -e : e; if (n < 2 || e > (s->loose ? s->all / 2 + 960 : s->all / 3 + 480)) return;
    sw_cut(s->kx, s->ky, seg, all, n, s->bx, s->by); lim = SW_WORST * SW_STEPS * (s->loose ? SW_LOOSE : 1);
    for (i = 0; i < SW_STEPS; i++) { i32 q = apart(s->ax[i] - s->bx[i], s->ay[i] - s->by[i]); d += i && i < SW_STEPS - 1 ? q : q * 2; if (d > lim) return; mx += s->ax[i] - s->bx[i]; my += s->ay[i] - s->by[i]; }
    mx /= SW_STEPS; my /= SW_STEPS; for (i = 0; i < SW_STEPS; i++) f += apart(s->ax[i] - s->bx[i] - mx, s->ay[i] - s->by[i] - my);      /* the shape alone: the same line a little beside the keys */
    d = (d * W_PLACE + f * W_SHAPE) / (W_PLACE + W_SHAPE);
    sw_offer(s, w, d / SW_STEPS + e / 40 + (31 - (i32)common) * W_COMMON + ((how & 3u) == 2u ? 100 : 0) - bonus(s, w), how);
}

/* ---- taps ---- */
#ifndef W_EXTRA
#define W_EXTRA 140                /* one drawn letter was taken for two */
#endif
#ifndef W_MISS
#define W_MISS 170                 /* two were taken for one, or one was left out */
#endif
/* a drawn word against c with at most one letter more or less at any place; big: they are different */
static i32 drawn(const Swipe *s, const char *c, i32 m) {
    i32 d[3], i, k, n = (i32)s->tn, big = 99999; d[0] = big; d[1] = 0; d[2] = W_MISS;      /* d[k]: i letters drawn, i + k - 1 of the word */
    for (i = 1; i <= n; i++) {
        i32 e[3], low = big; for (k = 0; k < 3; k++) {
            i32 j = i + k - 1, v = big, q; e[k] = big; if (j < 0 || j > m) continue;
            if (j) { q = s->wc[i - 1][c[j - 1] - 'a']; if (c[j - 1] == s->tw[i - 1]) q = 0; if (q <= (i32)W_OUT) v = d[k] + q * W_Q / 4; }
            if (k < 2 && d[k + 1] + W_EXTRA < v) v = d[k + 1] + W_EXTRA;
            if (k && e[k - 1] + W_MISS < v) v = e[k - 1] + W_MISS;
            e[k] = v; if (v < low) low = v;
        }
        if (low > 420) return big;
        for (k = 0; k < 3; k++) d[k] = e[k];
    }
    k = m - n + 1; return k < 0 || k > 2 ? big : d[k];
}
static void taps_word(Swipe *s, const char *w, u32 common, u32 how) {
    char c[WL]; u32 m = 0, i, j, bad = 0, wrong = 0, n = s->tn; i32 cost = 0; int done = 1;
    for (i = 0; w[i]; i++) if (w[i] != '\'') c[m++] = w[i];
    c[m] = 0; if (m + 1u < n) return;
    if (m >= n) for (i = 0; i < n; i++) { if (c[i] == s->tw[i]) continue; if (s->wm >> i & 1u) { u32 q = s->wc[i][c[i] - 'a']; if (q > W_OUT) { done = 0; break; } cost += (i32)q * W_Q / 4; continue; } i32 d = apart(s->tx[i] - s->x[c[i] - 'a'], s->ty[i] - s->y[c[i] - 'a']); if (++bad > 1u + n / 5u || (d > 46 * 16 && (wrong++ || m != n || n < 5))) { done = 0; break; } cost += d > 46 * 16 ? 190 : 70 + d / 3; }
    if (m < n || !done) {                                             /* one letter too many, missing, or two swapped */
        if (n < 3 || m > n + 1u) return;
        if (s->wm) { cost = drawn(s, c, (i32)m); if (cost > 420) return; m = n; goto found; }
        for (i = 0; i < n && i < m && c[i] == s->tw[i]; i++) {}
        if (m == n) { if (i + 1u >= n || c[i] != s->tw[i + 1] || c[i + 1] != s->tw[i]) return; i += 2; j = i; } else if (m > n) j = i + 1u; else { j = i; i++; }
        while (i < n && j < m && s->tw[i] == c[j]) { i++; j++; }
        if (i < n || j < m) return;
        cost = 170; m = n;
    }
found:
    if (w[m]) cost += 5;                                             /* an apostrophe */
    cost += (31 - (i32)common) * T_COMMON + ((how & 3u) == 2u ? 60 : 0) - bonus(s, w) * 2;
    if (m == n) { if (!same(w, s->tw) && cost < s->c_fix) { s->c_fix = cost; s->h_fix = (u8)(how & 3u); s->k_fix = common; put(s->fix, w); } }
    else {
        cost += 60 + 10 * (i32)(m - n); if (m == n + 1u && cost + 60 < s->c_fix) { s->c_fix = cost + 60; s->h_fix = (u8)(how & 3u); s->k_fix = common; put(s->fix, w); }      /* only the last letter is missing */
        if (m > n + 1u && !bad && cost < s->c_more) s->c_more = cost;      /* not finished yet: nothing to correct */
    }
    sw_offer(s, w, cost, how);
}
static void sw_word(Swipe *s, const char *w, u32 common, u32 how) {
    if (s->mode == M_LINE) line_word(s, w, common, how); else if (s->mode == M_TAPS) taps_word(s, w, common, how);
    else if (same(w, s->tw)) { s->known = common + 1u; s->h_known = how & 3u; }
}

/* ---- the dictionary ---- */
static int dict_open(Swipe *s) {
    u32 h[8], end = 0, i; i32 fd = f_open("/user/ask/d.bin", "r"); s->ok = 0; if (fd < 0) return 0;
    if (f_read(fd, h, 32) == 32 && h[0] == DICT_MAGIC && h[1] == DICT_VERSION && h[2] > 5500u && h[2] < 4000000u && h[4] + h[5] + 4u == h[2]) {
        u32 got = 0; while (got < sizeof s->pos) { i32 r = f_read(fd, (u8 *)s->pos + got, sizeof s->pos - got); if (r <= 0) break; got += (u32)r; }
        s->size = h[2]; s->ed = h[6];
        if (got == sizeof s->pos && f_seek(fd, h[2] - 4u) == (long long)(h[2] - 4u) && f_read(fd, &end, 4) == 4 && end == DICT_MAGIC) {      /* it arrived whole */
            s->ok = 1; s->pairs_at = h[4]; s->pairs_len = h[5]; for (i = 1; i < 1354u; i++) if (((u32 *)s->pos)[i] < ((u32 *)s->pos)[i - 1] || ((u32 *)s->pos)[i] > h[4]) s->ok = 0;
        }
    }
    f_close(fd); return (int)s->ok;
}
/* for a search; the phone may have put another one there since: then it is read afresh in a moment */
static i32 dict_fd(Swipe *s) {
    u32 h[8]; i32 fd = f_open("/user/ask/d.bin", "r"); if (fd < 0) return fd;
    if (f_read(fd, h, 32) == 32 && h[0] == DICT_MAGIC && h[2] == s->size && h[6] == s->ed) return fd;
    f_close(fd); s->ok = 0; return -1;
}
static void rd_more(Swipe *s) {
    u32 i, n = s->re - s->rp; i32 r; for (i = 0; i < n; i++) s->rd[i] = s->rd[s->rp + i];
    s->rp = 0; s->re = n; while (s->left && s->re < RD) { n = RD - s->re; if (n > s->left) n = s->left; r = f_read(s->fd, s->rd + s->re, n); if (r <= 0) { s->left = 0; s->ok = 0; return; } s->re += (u32)r; s->left -= (u32)r; }
}
/* the words from bucket `a` up to `b` (not included) of one part */
static void dict_part(Swipe *s, u32 tier, u32 a, u32 b) {
    u32 k, in, i, m, h; char w[WL + 16u]; const u32 *pos = s->pos[tier]; if (pos[b] == pos[a]) return;
    if (f_seek(s->fd, pos[a]) != (long long)pos[a]) return;
    s->left = pos[b] - pos[a]; s->rp = s->re = 0;
    for (k = a; k < b; k++) {
        w[0] = (char)('a' + k / 26u);
        for (in = pos[k + 1] - pos[k]; in;) {
            if (s->re - s->rp < 20u && s->left) rd_more(s);
            h = s->rd[s->rp]; m = h >> 4; i = h & 15u; if (i + 2u > in || s->re - s->rp < i + 2u || m + i > 18u) { s->ok = 0; return; }
            h = s->rd[s->rp + 1]; in -= i + 2u; s->rp += 2; while (i--) { u8 c = s->rd[s->rp++]; w[1u + m++] = c > 25u ? '\'' : (char)('a' + c); }
            { char keep = w[m + 1u]; w[m + 1u] = (char)('a' + k % 26u); w[m + 2u] = 0; sw_word(s, w, h >> 3, h & 3u); w[m + 1u] = keep; }
        }
        if (s->mode != M_KNOWN && lv_tick_get() - s->t0 > (tier ? SW_RARE_MS : SW_MS)) return;
    }
}
/* every word that begins with one of `from` and ends with one of `to` (bits) */
static void sw_run(Swipe *s, u32 mode, u32 from, u32 to, int rare) {
    u32 p = 0, i, n, k, t, g; char w[WL + 16u]; s->mode = mode; s->t0 = lv_tick_get(); if (mode != M_KNOWN) s->found = 0;
    for (i = 0; mode != M_KNOWN && i < OWN; i++) { Own *o = &s->mem.w[i]; if (o->n && o->how & 4) { for (n = 0; o->w[n]; n++) {} if (n && from >> (o->w[0] - 'a') & 1u && to >> (o->w[n - 1] - 'a') & 1u) sw_word(s, o->w, 16, o->how); } }
    if (s->ok && (s->fd = dict_fd(s)) >= 0) {
        for (t = 0; t < 2u && s->ok; t++) {
            if (t && (!rare || (mode == M_KNOWN && s->known))) break;
            for (k = 0; k < 26u; k++) if (from >> k & 1u) for (i = 0; i < 26u; i++) if (to >> i & 1u) { for (n = i; n < 26u && to >> n & 1u; n++) {} dict_part(s, t, k * 26u + i, k * 26u + n); i = n; }
        }
        f_close(s->fd); t = lv_tick_get() - s->t0; if (t > s->took) s->took = t;
        if (s->ok) return;
    }
    while (p < WORDS_SIZE) {
        k = WORDS[p] >> 4; n = WORDS[p++] & 15u; g = WORDS[p] >> 5;
        for (i = 0; i < n; i++) { u8 c = WORDS[p++] & 31u; w[k + i] = c == 26u ? '\'' : (char)('a' + c); }
        w[k + n] = 0; if (from >> (w[0] - 'a') & 1u && to >> (w[k + n - 1u] - 'a') & 1u) sw_word(s, w, 22u - 3u * g, w[0] == 'i' && w[1] == '\'');
    }
}

/* ---- what usually comes next ---- */
static void next_add(Swipe *s, const char *w, u32 how) { u32 i; for (i = 0; i < s->n_next; i++) if (same(s->next[i], w)) return; if (s->n_next < 3u) { s->h_next[s->n_next] = (u8)(how & 3u); put(s->next[s->n_next++], w); } }
static void next_find(Swipe *s, const char *prev) {
    u32 i, j, k, n, last = 0x10000u; i32 fd, r; char w[WL], c; s->n_next = 0; s->prev = hash16(prev);
    for (j = 0; j < 3u; j++) { u32 b = PAIRS; for (i = 0; i < PAIRS; i++) { Pair *q = &s->mem.p[i]; if (q->n && q->prev == s->prev && q->n * 512u + i < last && (b == PAIRS || q->n >= s->mem.p[b].n)) b = i; } if (b == PAIRS) break; last = s->mem.p[b].n * 512u + b; { Own *o = &s->mem.w[s->mem.p[b].next]; if (o->n) next_add(s, o->w, o->how); } }
    if (!s->ok || s->n_next == 3u || (fd = dict_fd(s)) < 0) return;
    if (f_seek(fd, s->pairs_at) == (long long)s->pairs_at) {
        n = s->pairs_len > RD ? RD : s->pairs_len; for (r = 0; (u32)r < n; r += (i32)k) { i32 g = f_read(fd, s->rd + r, n - (u32)r); if (g <= 0) break; k = (u32)g; }
        for (i = 0; r > 0 && i < (u32)r;) {                           /* lines: a word and those that follow it */
            for (k = 0; prev[k] && i + k < (u32)r && s->rd[i + k] == (u8)prev[k]; k++) {}
            if (!prev[k] && i + k < (u32)r && s->rd[i + k] == ' ') { i += k + 1u; for (j = 0; i < (u32)r; i++) { c = (char)s->rd[i]; if (c == ' ' || c == '\n') { w[j] = 0; if (j) next_add(s, w, w[0] == 'i' && (!w[1] || w[1] == '\'')); j = 0; if (c == '\n') break; } else if (j < WL - 1u) w[j++] = c; } break; }
            while (i < (u32)r && s->rd[i++] != '\n') {}
        }
    }
    f_close(fd);
}
static int sw_known(Swipe *s, const char *w) {
    u32 n = 0; if (w != s->tw) put(s->tw, w);
    while (w[n]) n++;
    s->known = s->h_known = 0; if (n < 2u || w[n - 1] == '\'' || w[0] == '\'') return 0; sw_run(s, M_KNOWN, 1u << (w[0] - 'a'), 1u << (w[n - 1] - 'a'), 1); return s->known != 0;
}

/* ---- the memory ---- */
static Own *learn(Swipe *s, const char *w, u32 times) {
    Mem *m = &s->mem; Own *o = own_find(s, w); u32 i, j, n = 0; while (w[n]) n++;
    if (n < 2u || n > 20u || w[0] < 'a' || w[0] > 'z' || w[n - 1] == '\'') return 0;
    if (!o) {
        int in = sw_known(s, w); for (j = i = 0; i < OWN; i++) { u32 a = (m->at + i) % OWN, b = (m->at + j) % OWN; if (m->w[a].n < m->w[b].n) j = i; }
        j = (m->at + j) % OWN; m->at = (j + 1u) % OWN; o = &m->w[j]; for (i = 0; i < PAIRS; i++) if (m->p[i].next == j) m->p[i].n = 0;
        fill8(o, 0, sizeof *o); put(o->w, w); o->how = (u8)(in ? s->h_known : 4u);
    }
    if (o->n + times > 250u) for (i = 0; i < OWN; i++) if (m->w[i].n > 1u) m->w[i].n /= 2u;
    o->n = (u8)(o->n + times); return o;
}
static void learn_pair(Swipe *s, u32 prev, Own *o) {
    Mem *m = &s->mem; u32 i, b = 0, next = (u32)(o - m->w); for (i = 0; i < PAIRS; i++) { if (m->p[i].n && m->p[i].prev == prev && m->p[i].next == next) { if (m->p[i].n < 60000u) m->p[i].n++; return; } if (m->p[i].n < m->p[b].n) b = i; }
    m->p[b].prev = (u16)prev; m->p[b].next = (u16)next; m->p[b].n = 1;
}

/* ---- from outside ---- */
/* the keys' middles are given in pixels, pitch is the height of a row */
static void sw_keys(Swipe *s, i32 pitch) { u32 i, k; for (i = 0; i < 26u; i++) { s->x[i] *= 16; s->y[i] = s->y[i] * 16 * SW_ROW / pitch; } for (i = 0; i < 26u; i++) for (k = 0; k < 26u; k++) s->far[i][k] = (u16)apart(s->x[i] - s->x[k], s->y[i] - s->y[k]); }
static void sw_start(Swipe *s, i32 x, i32 y) { s->n = 1; s->on = 0; s->len = 0; s->px[0] = x; s->py[0] = y; }
static int sw_add(Swipe *s, i32 x, i32 y) {                          /* 1: the finger moved on */
    i32 d = apart(x - s->px[s->n - 1], y - s->py[s->n - 1]); u32 i; if (d < 4) return 0;
    s->len += d; if (s->n == SW_POINTS) { for (i = 1; i < SW_POINTS / 2u; i++) { s->px[i] = s->px[2u * i]; s->py[i] = s->py[2u * i]; } s->n = SW_POINTS / 2u; }
    s->px[s->n] = x; s->py[s->n++] = y; return 1;
}
/* returns how many words it offers, the best first */
static u32 sw_guess(Swipe *s, i32 pitch) {
    u32 i, from = 0, to = 0; s->all = 0; s->seg[0] = 0; for (i = 0; i < s->n; i++) { s->px[i] = s->px[i] * 16 - s->mem.aim[0]; s->py[i] = s->py[i] * 16 * SW_ROW / pitch - s->mem.aim[1]; if (i) { s->seg[i] = apart(s->px[i] - s->px[i - 1], s->py[i] - s->py[i - 1]); s->all += s->seg[i]; } }
    sw_cut(s->px, s->py, s->seg, s->all, s->n, s->ax, s->ay);
    for (s->loose = 0; s->loose < (SW_FAR ? 2u : 1u); s->loose++) {   /* a fast finger cuts corners and ends beside its letter: nothing found, so once more and less strict */
        i32 r = (s->loose ? SW_FAR : SW_NEAR) * 16;
        for (i = 0; i < 26u; i++) { if (apart(s->x[i] - s->ax[0], s->y[i] - s->ay[0]) < r) from |= 1u << i; if (apart(s->x[i] - s->ax[SW_STEPS - 1], s->y[i] - s->ay[SW_STEPS - 1]) < r) to |= 1u << i; }
        sw_run(s, M_LINE, from, to, !s->loose); if (s->found) break;
    }
    return s->found;
}
/* s->tw, tx, ty hold the word so far: the best words for it, and s->fix if it should be corrected */
static void sw_taps(Swipe *s) {
    u32 i, from = 1u << (s->tw[0] - 'a'), k = 26; i32 m = 0, d; s->c_fix = s->c_more = 100000; s->fix[0] = 0;
    if (s->tx[0] - s->x[s->tw[0] - 'a'] > 5 * 16 || s->x[s->tw[0] - 'a'] - s->tx[0] > 5 * 16) { for (i = 0; i < 26u; i++) if (!(from >> i & 1u)) { d = apart(s->x[i] - s->tx[0], s->y[i] - s->ty[0]); if (k == 26u || d < m) { k = i; m = d; } } from |= 1u << k; }      /* near the edge of a key: the one beside it too */
    if (s->wm & 1u) for (i = 0; i < 26u; i++) if (s->wc[0][i] < W_FIRST) from |= 1u << i;
    sw_run(s, M_TAPS, from, 0x3ffffffu, s->tn > 3u);
}
/* the word of a line was kept: where this finger usually lies beside the keys, at most 8 pixels */
static void sw_aim(Swipe *s, const char *w) {
    u32 n = 0, i; i32 k, c = -1, all = 0, seg[WL], mx = 0, my = 0, *m = s->mem.aim; char l;
    for (i = 0; w[i]; i++) { l = w[i] >= 'A' && w[i] <= 'Z' ? (char)(w[i] + 32) : w[i]; if (l != '\'' && (k = l - 'a') != c) { seg[n] = c >= 0 ? s->far[c][k] : 0; all += seg[n]; s->kx[n] = s->x[k]; s->ky[n++] = s->y[k]; c = k; } }
    if (n < 3u) return;
    sw_cut(s->kx, s->ky, seg, all, n, s->bx, s->by); for (i = 0; i < SW_STEPS; i++) { mx += s->ax[i] - s->bx[i]; my += s->ay[i] - s->by[i]; }
    m[0] += mx / SW_STEPS / 12; m[1] += my / SW_STEPS / 12; for (i = 0; i < 2u; i++) m[i] = m[i] > 128 ? 128 : m[i] < -128 ? -128 : m[i];
}
