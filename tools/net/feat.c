typedef unsigned char u8; typedef unsigned u32; typedef int i32;
#include "feat.h"
static Stroke st[WS]; static u8 out[FN];
#define E(n) __attribute__((export_name(#n)))
E(clear) void c(void) { for (u32 i = 0; i < WS; i++) st[i].n = 0; }
E(pt) void pt(u32 s, i32 x, i32 y) { Stroke *q = &st[s]; if (q->n < WR) { q->x[q->n] = (short)x; q->y[q->n++] = (short)y; } }
E(feat) u8 *ft(u32 n) { wr_feat(st, n, out); return out; }
E(size) u32 sz(void) { return FN; }
E(memcpy) void *memcpy(void *d, const void *s, unsigned long n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; return d; }
