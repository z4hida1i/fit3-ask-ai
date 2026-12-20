/* A stand-in for the few firmware calls ask.c makes, so the app's own C code runs on a PC (WebAssembly, 32-bit like the band).
 * ui.h is compiled with F() looking the address up here instead of jumping to it. This checks the app's logic and memory use, not the firmware. */
#define HEAP_MAX (16u * 1024u * 1024u)
#define IMP(n) __attribute__((import_module("env"), import_name(#n)))
extern int js_open(const char *, const char *) IMP(open);
extern int js_read(int, void *, unsigned) IMP(read);
extern int js_write(int, const void *, unsigned) IMP(write);
extern unsigned js_close(int) IMP(close);
extern unsigned js_mkdir(const char *) IMP(mkdir);
extern unsigned js_tick(void) IMP(tick);
extern void js_count(int) IMP(count);                     /* 0 vibration, 1 keep awake, 2 redraw */
extern void js_fail(int) IMP(fail);                       /* a broken rule: stops the test */
void *sim_fn(unsigned addr);
#define SIM 1
static unsigned calls_made; __attribute__((export_name("calls"))) unsigned calls(void) { return calls_made; }
#include "ui_sim.h"
#undef APP_EXPORT
#define APP_EXPORT(id, nm, ic, cr, bk, de) static const App the_app = { nm, 0, cr, bk, de };
#include "ask_sim.c"
#ifndef EV_PRESSING
#define EV_PRESSING 2
#define EV_RELEASED 8
#endif

/* ---- heap with guard words ---- */
extern unsigned char __heap_base;
typedef struct Blk { struct Blk *next; u32 size, used, guard; } Blk;
static Blk *blks; static u32 top, live, peak, big, fail_at;
static void *s_malloc(u32 n) {
    Blk *b; u32 need = (n + 7u) & ~7u;
    if (fail_at && n >= fail_at) return 0;
    live += n; if (live > peak) peak = live;
    if (n > big) big = n;
    for (b = blks; b; b = b->next) if (!b->used && b->size == need) break;
    if (!b) {
        if (!top) top = ((u32)&__heap_base + 15u) & ~15u;
        b = (Blk *)top; top += sizeof(Blk) + need + 8u; if (top > (u32)&__heap_base + HEAP_MAX) js_fail(1);
        b->next = blks; blks = b; b->size = need;
    }
    b->used = n ? n : 1; b->guard = 0xC0DEC0DEu; for (u32 i = 0; i < need; i++) ((u8 *)(b + 1))[i] = 0xA5;
    *(u32 *)((u8 *)(b + 1) + need) = 0xFEEDBEEFu;
    return b + 1;
}
static void s_free(void *p) {
    Blk *b = (Blk *)p - 1; if (!p || b->guard != 0xC0DEC0DEu || !b->used) js_fail(2);
    if (*(u32 *)((u8 *)p + b->size) != 0xFEEDBEEFu) js_fail(3);
    live -= b->used; b->used = 0; for (u32 i = 0; i < b->size; i++) ((u8 *)p)[i] = 0xDD;
}
__attribute__((export_name("heap_check"))) u32 heap_check(void) { Blk *b; for (b = blks; b; b = b->next) if (b->guard != 0xC0DEC0DEu || *(u32 *)((u8 *)(b + 1) + b->size) != 0xFEEDBEEFu) js_fail(4); return live; }
__attribute__((export_name("heap_peak"))) u32 heap_peak(void) { return peak; }
__attribute__((export_name("heap_fail_at"))) void heap_fail_at(u32 n) { fail_at = n; }

/* ---- objects ---- */
#define MAXO 300
struct lv_obj { lv_obj_t *parent; i32 used, kind, x, y, w, h, radius, opa, sy, align, font; u32 flags, color, tcolor; const void *src; void (*cb[2])(lv_event_t *); void *ud[2]; i32 ncb; char text[480]; };
struct lv_event { u32 code; lv_obj_t *target; void *ud; };
struct lv_timer { u32 a, b, c; void *ud; void (*cb)(lv_timer_t *); i32 used; };
static lv_obj_t obj[MAXO]; static struct lv_timer tim[4]; static i32 px, py, in_event; static u32 gest;
static lv_obj_t *O(lv_obj_t *o) { if (o < obj || o >= obj + MAXO || !o->used) js_fail(5); return o; }
static lv_obj_t *mk(lv_obj_t *p, i32 kind) {
    i32 i; if (p) O(p);
    for (i = 0; i < MAXO && obj[i].used; i++) {}
    if (i == MAXO) js_fail(6);
    fill8(&obj[i], 0, sizeof obj[i]); obj[i].used = 1 + (i32)(top & 0); obj[i].parent = p; obj[i].kind = kind; obj[i].flags = FL_SCROLLABLE | (kind ? 0 : FL_CLICKABLE); obj[i].w = 100; obj[i].h = 50; obj[i].opa = kind ? 0 : 255; obj[i].font = 24; return &obj[i];
}
static lv_obj_t *s_create(lv_obj_t *p) { return mk(p, 0); }
static lv_obj_t *s_label(lv_obj_t *p) { return mk(p, 1); }
static lv_obj_t *s_img(lv_obj_t *p) { return mk(p, 2); }
static void s_clean(lv_obj_t *o) { i32 i; if (in_event) js_fail(7); for (i = 0; i < MAXO; i++) if (obj[i].used && obj[i].parent == o) { s_clean(&obj[i]); obj[i].used = 0; } }
static void s_size(lv_obj_t *o, i32 w, i32 h) { O(o); o->w = w; o->h = h; }
static void s_width(lv_obj_t *o, i32 w) { O(o)->w = w; }
static void s_pos(lv_obj_t *o, i32 x, i32 y) { O(o); o->x = x; o->y = y; }
static void s_addf(lv_obj_t *o, u32 f) { O(o)->flags |= f; }
static void s_clrf(lv_obj_t *o, u32 f) { O(o)->flags &= ~f; }
static void s_scroll(lv_obj_t *o, i32 y, u32 a) { (void)a; O(o)->sy = y; }
static void s_bar(lv_obj_t *o, u32 m) { (void)m; O(o); }
static void *s_addcb(lv_obj_t *o, void (*cb)(lv_event_t *), u32 code, void *ud) { O(o); if (o->ncb == 2) js_fail(8); (void)code; o->cb[o->ncb] = cb; o->ud[o->ncb++] = ud; return o; }
static u32 s_code(lv_event_t *e) { return e->code; }
static lv_obj_t *s_target(lv_event_t *e) { return e->target; }
static void *s_ud(lv_event_t *e) { return e->ud; }
static void s_text(lv_obj_t *o, const char *t) { u32 i; if (O(o)->kind != 1) js_fail(9); for (i = 0; i < 479 && t[i]; i++) o->text[i] = t[i]; o->text[i] = 0; }
static void s_src(lv_obj_t *o, const void *d) { O(o)->src = d; o->w = SCREEN_W; o->h = SCREEN_H; }
static lv_timer_t *s_timer(void (*cb)(lv_timer_t *), u32 ms, void *ud) { i32 i; (void)ms; for (i = 0; i < 4 && tim[i].used; i++) {} if (i == 4) js_fail(10); tim[i].ud = ud; tim[i].cb = cb; tim[i].used = 1; return &tim[i]; }
static void s_timer_del(lv_timer_t *t) { if (!t->used) js_fail(11); t->used = 0; }
static lv_indev_t *s_indev(void) { return (lv_indev_t *)4; }
static u32 s_gest(lv_indev_t *i) { (void)i; return gest; }
static void s_point(lv_indev_t *i, void *p) { (void)i; ((i32 *)p)[0] = px; ((i32 *)p)[1] = py; }
static u32 s_motor(u32 id, i32 f) { (void)id; (void)f; js_count(0); return 0; }
static void s_awake(void) { js_count(1); }
static void s_inval(lv_obj_t *o) { O(o); js_count(2); }
static void s_bg(lv_obj_t *o, u16 c, u32 s) { (void)s; O(o)->color = c; }
static void s_opa(lv_obj_t *o, u32 v, u32 s) { (void)s; O(o)->opa = (i32)v; }
static void s_nop3(lv_obj_t *o, i32 v, u32 s) { (void)v; (void)s; O(o); }
static void s_rad(lv_obj_t *o, i32 v, u32 s) { (void)s; O(o)->radius = v; }
static void s_tcol(lv_obj_t *o, u16 c, u32 s) { (void)s; O(o)->tcolor = c; }
static void s_font(lv_obj_t *o, const void *f, u32 s) { (void)s; O(o)->font = (i32)f; }
static void s_align(lv_obj_t *o, u32 a, u32 s) { (void)s; O(o)->align = (i32)a; }
extern unsigned js_linked(void) IMP(linked); extern unsigned js_group(void *, unsigned, void *) IMP(group); extern void js_notice(void *, unsigned, unsigned, void *) IMP(notice); extern unsigned js_reply(unsigned, const char *, unsigned) IMP(reply);
static u32 s_group(void *r, u32 a, u32 b, u32 c, u32 o, void *n) { if (a != 1 || b || c) js_fail(20); return js_group(r, o, n); }
static void s_notice(void *r, u32 a, u32 k, u32 i, void *n) { if (a != 1) js_fail(21); js_notice(r, k, i, n); }
/* a label's height: letters of about half the line height, broken at spaces */
extern int js_seek(int, int) IMP(seek);
static long long s_seek(i32 fd, long long at, i32 whence) { if (whence) js_fail(22); return js_seek(fd, (int)at); }
static const u8 SIZES[11] = { 86, 48, 44, 40, 36, 32, 30, 28, 24, 23, 20 };
static void s_layout(const lv_obj_t *o) { (void)o; }
static i32 s_height(const lv_obj_t *o) {
    i32 fs = o->font >= 0 && o->font < 11 ? SIZES[o->font] : 20, max = o->w * 5 / (2 * fs), n = 0, word = 0, lines = 1; const char *p;
    if (o->kind != 1) return o->h;
    for (p = o->text; *p; p++) { if (*p == '\n') { lines++; n = word = 0; continue; } n++; word = *p == ' ' ? 0 : word + 1; if (n > max) { lines++; n = word; } }
    return lines * (fs * 117 / 100);
}
void *sim_fn(unsigned a) {
    calls_made++;
    switch (a) {
    case 0x2c278d2c: return s_layout; case 0x2c277d90: return s_height;
    case 0x2c0e6ef4: return js_linked; case 0x2c0eb840: return s_group; case 0x2c0ed1f8: return s_notice; case 0x2c112f58: return js_reply;
    case 0x2c27cb84: return s_create; case 0x2c28de90: return s_label; case 0x2c2905ac: return s_img; case 0x2c27b1e8: return s_clean; case 0x2c277b2c: return s_size; case 0x2c277a5c: return s_width;
    case 0x2c277a24: return s_pos; case 0x2c27cbb8: return s_addf; case 0x2c27cc5c: return s_clrf; case 0x2c27be64: return s_scroll; case 0x2c27b5c8: return s_bar; case 0x2c27d9cc: return s_addcb;
    case 0x2c27d988: return s_code; case 0x2c27d980: return s_target; case 0x2c27d994: return s_ud; case 0x2c28e98c: return s_text; case 0x2c29064c: return s_src; case 0x2c28a3f0: return s_timer;
    case 0x2c28a448: return s_timer_del; case 0x2c279240: return s_indev; case 0x2c279336: return s_gest; case 0x2c279310: return s_point; case 0x2c288ef4: return js_tick; case 0x2c0eb00c: return s_malloc;
    case 0x2c0eb018: return s_free; case 0x2c0c575c: return js_open; case 0x2c142dcc: return js_read; case 0x2c142ee0: return js_write; case 0x2c142c24: return js_close; case 0x2c1430c4: return s_seek; case 0x2c1435e0: return js_mkdir;
    case 0x2c1423f8: return s_motor; case 0x2c224f2c: return s_awake; case 0x2c2782a8: return s_inval; case 0x2c27d53c: return s_bg; case 0x2c27d55c: return s_opa; case 0x2c27d5ae: return s_nop3;
    case 0x2c27d6f6: return s_rad; case 0x2c27d69a: return s_tcol; case 0x2c27d6c4: return s_font; case 0x2c27d6ec: return s_align;
    case 0x2c27d500: case 0x2c27d50a: case 0x2c27d514: case 0x2c27d51e: return s_nop3;
    }
    js_fail((int)a); return 0;
}

/* ---- what the test drives ---- */
#define EXP(n) __attribute__((export_name(#n)))
static void *state; static lv_obj_t *root, *down; static i32 dsx, dsy, moved;
EXP(app_open) u32 app_open(void) { root = mk(0, 0); root->w = SCREEN_W; root->h = SCREEN_H; state = the_app.create(root); return (u32)state; }
EXP(app_close) void app_close(void) { the_app.destroy(state); state = 0; s_clean(root); root->used = 0; }
EXP(app_back) i32 app_back(void) { return the_app.back(state); }
EXP(run_timers) void run_timers(void) { i32 i; for (i = 0; i < 4; i++) if (tim[i].used) tim[i].cb(&tim[i]); }
static void absxy(lv_obj_t *o, i32 *x, i32 *y) { *x = *y = 0; while (o) { *x += o->x; *y += o->y; o = o->parent; if (o) *y -= o->sy; } }
static int vis(lv_obj_t *o) { while (o) { if (o->flags & FL_HIDDEN) return 0; o = o->parent; } return 1; }
/* LVGL's order: the last child on top, so the deepest, latest clickable object under the point */
static lv_obj_t *hit(lv_obj_t *p, i32 x, i32 y) {
    i32 i, ax, ay; lv_obj_t *h;
    absxy(p, &ax, &ay); if ((p->flags & FL_HIDDEN) || x < ax || y < ay || x >= ax + p->w || y >= ay + p->h) return 0;
    for (i = MAXO - 1; i >= 0; i--) if (obj[i].used && obj[i].parent == p) { h = hit(&obj[i], x, y); if (h) return h; }
    return p->flags & FL_CLICKABLE ? p : 0;
}
static void fire(lv_obj_t *o, u32 code) { lv_event_t e; i32 i; e.code = code; e.target = o; in_event++; for (i = 0; i < o->ncb; i++) { e.ud = o->ud[i]; o->cb[i](&e); } in_event--; }
EXP(touch) void touch(i32 kind, i32 x, i32 y) {           /* 0 down, 1 move, 2 up, 3 long press */
    px = x; py = y;
    if (kind == 0) { down = hit(root, x, y); dsx = x; dsy = y; moved = 0; if (down) { fire(down, EV_PRESSED); fire(down, EV_PRESSING); } return; }
    if (!down) return;
    if ((x - dsx) * (x - dsx) + (y - dsy) * (y - dsy) > 100) moved = 1;
    if (kind == 1) fire(down, EV_PRESSING);
    else if (kind == 3) fire(down, EV_LONG_PRESSED);
    else { lv_obj_t *d = down; down = 0; fire(d, EV_RELEASED); if (!moved) fire(d, EV_CLICKED); }
}
EXP(objs) u32 objs(void) { return (u32)obj; }
EXP(objsize) u32 objsize(void) { return sizeof obj[0]; }
EXP(obj_abs) u32 obj_abs(u32 i) { static i32 r[4]; if (!obj[i].used || !vis(&obj[i])) return 0; absxy(&obj[i], r, r + 1); return (u32)r; }
EXP(scratch) u32 scratch(void) { static u8 b[2048]; return (u32)b; }
EXP(sim_malloc) void *sim_malloc(u32 n) { return s_malloc(n); }
EXP(sim_free) void sim_free(void *p) { s_free(p); }
