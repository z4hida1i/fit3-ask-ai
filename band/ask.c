/* Ask AI on the Galaxy Fit3: type a question, the phone app asks an AI, the whole answer is shown here. SPDX-License-Identifier: Apache-2.0
 * Files in /user/ask (little endian, whole records with a CRC):
 *   q.bin    written here: the question (Short)
 *   a.bin    written by the phone: the answer to the question with the same id (Long)
 *   r.bin    written by the phone: the ready-made questions, one per line (Short)
 *   d.bin    written by the phone: the dictionary (swipe.h)
 *   s.bin    written here: the settings of the keyboard
 *   l.bin    written here: how the user draws each letter (write.h)
 *   w0.bin.. written here: the words the user types, for the suggestions, in pieces of at most 1 KB (large writes have restarted bands: fit3-toolkit, docs/details.md)
 *   hNN.bin  written here: the last 20 answers (Long), slot id % 20
 * The phone is told about a question by a reply to our phone app's notification (link.h): "ASK <id>". */
#include "ui.h"
#include "div.h"
#include "link.h"
#include "swipe.h"
#include "write.h"
#define keep_screen_on() F(0x2c224f2c, void, (void))()
#define lv_indev_get_point(i, p) F(0x2c279310, void, (lv_indev_t *, void *))(i, p)
#define lv_obj_get_height(o) F(0x2c277d90, i32, (const lv_obj_t *))(o)
#ifndef EV_PRESSING
#define EV_PRESSING 2
#define EV_RELEASED 8
#endif
#define EV_PRESS_LOST 3
#define FL_GESTURE_BUBBLE (1u << 15)
#ifndef ASK_VERSION
#define ASK_VERSION "dev"
#endif
#define DICT_ASK 0xd100u           /* in a question's pad: this band app uses a dictionary, and in the low bits which one it has, 0: none */
#define GOT_ASK 0x10000u           /* also in the pad: this band app reads receipts */
#define DIR "/user/ask"
#define MAGIC_G 0x474b5341u        /* "ASKG", g.bin: the phone has read the question with this id: magic, id, ~id */
#define MAGIC_Q 0x514b5341u        /* "ASKQ" */
#define MAGIC_A 0x414b5341u        /* "ASKA" */
#define Q_MAX 300u
#define HIST 20u
#define READY 8u
#define AGAIN_MS 30000u            /* no answer yet: signal again, twice (the phone does not ask the AI twice) */
#define GIVE_UP_MS 100000u
#define PART 420u                  /* a long answer is several labels of this many letters, so that drawing stays quick */
#define PARTS 16u
#define NONE 0xffffffffu

typedef struct { u32 magic, crc, id, prev, len, pad; char text[1000]; } Short;
typedef struct { u32 magic, crc, id, prev, status, qlen, alen, pad; char text[4064]; } Long;      /* text: question, 0, answer, 0. status 0: an answer, else what went wrong */
typedef short i16;
typedef char check_short[sizeof(Short) == 1024 ? 1 : -1];
typedef char check_long[sizeof(Long) == 4096 ? 1 : -1];

enum { HOME = 0, KEYS, WAIT, ANSWER, SETUP };
enum { S_SIZE = 0, S_FIX, S_ALL };  /* the settings: each a small number, 0 first */
static const u8 S_COUNT[S_ALL] = { 3, 2 };
#define THINK_MS 70u               /* words are looked up when no finger has touched for this long: the next key goes first */
#define MAGIC_W 0x58415341u        /* the memory of the keyboard, w0.bin ... */
#define WB 992u                    /* bytes of it in one file */
#define WN ((sizeof(Mem) - 8u + WB - 1u) / WB)
#define DOTS 14u
#define INK 40u                    /* dots of the ink on the Write page; the oldest are used again */
#define C_KEY 0x3186
#define C_SIDE 0x2104
#define STRIP 36                   /* the height of the line of suggestions */
#define MAGIC_S 0x334b5341u        /* "ASK3" */
typedef struct { u32 magic, crc, set, old[7]; } Saved;                 /* old: up to 1.4 typing by moving the hand was kept here */
enum { DO_ASK = 1, DO_FOLLOW, DO_SHORTER, DO_MORE, DO_AGAIN, DO_CLEAR, DO_SETUP, DO_HOME, DO_RESET, DO_FORGET, DO_TEACH, DO_READY = 16, DO_SET = 24, DO_HIST = 32 };
struct Ask;
typedef struct { struct Ask *a; u32 act; } Act;
typedef struct { i32 x, y, w; char c; } Key;                          /* c: the letter, or one of the codes below */
#define K_LAYER 1
#define K_SEND 2
#define K_DEL 8
#define KEYS_MAX 34u
#define KEYS_END 400               /* the keys end here */
typedef struct Ask {
    lv_obj_t *box, *pad, *field, *txt, *view, *l_head, *l_send, *l_x, *key_o[KEYS_MAX], *title; lv_timer_t *timer;
    u32 mode, go, act, n_act, layer, n_key, down, t0, t_poll, second, again, id, prev, len, clear, del_t, keep, got;
    u32 key_h, top, touch, t_touch, t_type; u8 set[S_ALL + 2];
    lv_obj_t *dot[DOTS], *strip, *chip[3], *l_chip[3], *bar[2], *b_x; char c_text[3][WL]; u32 n_chip, c_kind, w_from, sw_ok, think, asked, sure, fix, last; i32 hit[2]; u32 w_sum[16], w_go, t_mem, l_go, l_at, l_any, l_prev, urdu; i16 tap[Q_MAX + 4][2]; char undo[WL]; Swipe sw;
    lv_obj_t *b_wr, *l_wr, *ink[INK]; u32 wr, inking, n_ink, teach, taught; i32 at_ink[2]; Write w;
    i32 pt[2];
    Key key[KEYS_MAX]; Act acts[48]; u32 hist[HIST];
    char buf[Q_MAX + 4], ready[1000], t[PART + 8];
    Short q; Long a;
} Ask;

static const char DEFAULTS[] = "Tell me an interesting fact\nGive me a quick healthy snack idea\nTeach me a useful English word\nA two minute stretch routine";

/* ---- files ---- */
static int short_load(const char *path, Short *m) { return blob_load(path, m, sizeof *m) && m->magic == MAGIC_Q && m->crc == crc32_update(0, (const u8 *)m + 8, sizeof *m - 8u) && m->len < sizeof m->text && !m->text[m->len]; }
static int long_load(const char *path, Long *m) {
    return blob_load(path, m, sizeof *m) && m->magic == MAGIC_A && m->crc == crc32_update(0, (const u8 *)m + 8, sizeof *m - 8u)
        && m->qlen < 1000u && m->alen < 3060u && !m->text[m->qlen] && !m->text[m->qlen + 1u + m->alen];
}
static void hist_path(char *o, u32 id) { o = put(o, DIR "/h"); o = putn(o, id % HIST, 2); put(o, ".bin"); }
/* the id and the start of the question in a slot; 0: empty */
static u32 hist_peek(Ask *a, u32 slot, char *title, u32 max) {
    char path[28]; u32 h[8], i = 0; i32 fd, k; hist_path(path, slot); fd = f_open(path, "r"); if (fd < 0) return 0;
    k = f_read(fd, h, sizeof h); if (k != (i32)sizeof h || h[0] != MAGIC_A || h[2] % HIST != slot) { f_close(fd); return 0; }
    k = f_read(fd, title, max - 1u); f_close(fd); if (k <= 0) return 0;
    title[k] = 0; while (title[i]) i++;
    if (i == max - 1u) { title[i - 1] = title[i - 2] = title[i - 3] = '.'; }
    (void)a; return h[2];
}

/* ---- building a page: always from the timer, never inside an event of something it removes ---- */
static void on_act(lv_event_t *e) { Act *t = (Act *)lv_event_get_user_data(e); if (lv_event_get_code(e) == EV_CLICKED && !t->a->act) t->a->act = t->act; }
static Act *act(Ask *a, u32 what) { Act *t = &a->acts[a->n_act < 47u ? a->n_act++ : 47u]; t->a = a; t->act = what; return t; }
static void button(Ask *a, i32 x, i32 y, i32 w, const char *t, u16 color, u32 what) {
    lv_obj_t *b = mk_box(a->box, x, y, w, 52, 26, color); mk_text(b, 0, 12, w, FT_SMALL, C_WHITE, ALIGN_CENTER, t); lv_obj_add_event_cb(b, on_act, 0, act(a, what));
}
static void end_room(Ask *a, i32 y) { lv_obj_t *c = mk_box(a->box, 0, y, 10, 44, 0, C_BLACK); lv_obj_clear_flag(c, FL_CLICKABLE); }
static void own_save(Ask *a) { Letters *o = &a->w.own; o->magic = MAGIC_L; o->crc = crc32_update(0, (const u8 *)o + 8, sizeof *o - 8u); blob_save(DIR "/l.bin", o, sizeof *o); }
static void own_load(Ask *a) { Letters *o = &a->w.own; if (!blob_load(DIR "/l.bin", o, sizeof *o) || o->magic != MAGIC_L || o->crc != crc32_update(0, (const u8 *)o + 8, sizeof *o - 8u)) fill8(o, 0, sizeof *o); }
static void page(Ask *a, u32 mode) {
    if (a->teach) { a->teach = 0; if (a->taught) own_save(a); }      /* however the lesson was left: what was drawn is kept */
    a->mode = mode; a->n_act = 0; a->title = 0; lv_label_set_text(a->l_head, mode == SETUP ? "Settings " ASK_VERSION : "Ask AI"); lv_obj_clean(a->box); lv_obj_scroll_to_y(a->box, 0, 0);
    if (mode == KEYS) lv_obj_clear_flag(a->pad, FL_HIDDEN); else lv_obj_add_flag(a->pad, FL_HIDDEN);
}
static i32 row(Ask *a, i32 y, const char *t, u16 ink, u32 what) {     /* two lines at most */
    lv_obj_t *b = mk_box(a->box, 4, y, 248, 64, 18, C_CARD), *l = mk_text(b, 14, 8, 222, ROBOTO_MEDIUM(10), ink, ALIGN_LEFT, t); i32 h;
    lv_obj_update_layout(l); h = lv_obj_get_height(l); if (h < 24) h = 24;
    if (h > 52) h = 52;
    lv_obj_set_size(b, 248, h + 22); lv_obj_set_pos(l, 14, 11); lv_obj_add_event_cb(b, on_act, 0, act(a, what)); return y + h + 28;
}
/* an answer that came after its question was left: into the history */
static void collect(Ask *a) {
    char path[28], t[8]; u32 id; if (!long_load(DIR "/a.bin", &a->a) || a->a.status) return;
    id = hist_peek(a, a->a.id % HIST, t, sizeof t); if (id >= a->a.id) return;
    hist_path(path, a->a.id); blob_save(path, &a->a, sizeof a->a);
}
static void settings_load(Ask *a) {
    Saved f; u32 i; if (!blob_load(DIR "/s.bin", &f, sizeof f) || f.magic != MAGIC_S || f.crc != crc32_update(0, (const u8 *)&f + 8, sizeof f - 8u)) return;
    for (i = 0; i < S_ALL; i++) { u32 v = f.set >> (4u * i) & 15u; a->set[i] = v < S_COUNT[i] ? (u8)v : 0; }
    a->wr = f.set >> 28 & 1u;
}
static void settings_save(Ask *a) {
    Saved f; u32 i; fill8(&f, 0, sizeof f); f.magic = MAGIC_S; for (i = 0; i < S_ALL; i++) f.set |= (u32)a->set[i] << (4u * i);
    f.set |= a->wr << 28;
    f.crc = crc32_update(0, (const u8 *)&f + 8, sizeof f - 8u); blob_save(DIR "/s.bin", &f, sizeof f);
}
static const char *set_text(u32 i, u32 v) {
    static const char names[] = "Key size: medium\0Key size: large\0Key size: small\0" "Auto-correct: on\0Auto-correct: off\0";
    const char *p = names; u32 n = v, k; for (k = 0; k < i; k++) n += S_COUNT[k];
    while (n--) { while (*p) p++; p++; }
    return p;
}
static void setup(Ask *a, const char *note) {
    i32 y = 0; u32 i, n = 0; char t[48]; Swipe *w = &a->sw; page(a, SETUP); for (i = 0; i < OWN; i++) n += w->mem.w[i].n != 0;
    { char *q = put(t, "Dictionary: full"); if (w->took) { q = putn(put(q, ", "), w->took, 1); put(q, " ms"); } }      /* the slowest search so far */
    mk_text(a->box, 18, y, 220, ROBOTO_MEDIUM(10), note ? C_A : C_MUTED, ALIGN_LEFT, note ? note : w->ok ? t : "Dictionary: small until the phone sends it"); y = note || w->ok ? 30 : 54;
    for (i = 0; i < S_ALL; i++) y = row(a, y, set_text(i, a->set[i]), C_WHITE, DO_SET + i);
    y = row(a, y, a->w.own.have ? "Teach my letters again" : "Teach my letters", C_WHITE, DO_TEACH);
    put(putn(put(t, a->sure == DO_FORGET ? "Tap again to forget " : "Forget learned words: "), n, 1), ""); y = row(a, y, t, a->sure == DO_FORGET ? C_WARN : C_WHITE, DO_FORGET);
    y = row(a, y, a->sure == DO_RESET ? "Tap again to reset" : "Reset everything here", a->sure == DO_RESET ? C_WARN : C_WHITE, DO_RESET);
    button(a, 8, y + 8, 240, "Done", C_BTN, DO_HOME); end_room(a, y + 64); if (a->sure) lv_obj_scroll_to_y(a->box, y - 290, 0);
}
static void home(Ask *a) {
    i32 y = 64; u32 i, j, n = 0, k, last = 0, any = 0; char t[41]; const char *p;
    collect(a); page(a, HOME); button(a, 8, 0, 240, "Ask", C_BTN, DO_ASK);
    if (!short_load(DIR "/r.bin", &a->q) || !a->q.len) put(a->ready, DEFAULTS); else mcopy(a->ready, a->q.text, a->q.len + 1u);
    for (p = a->ready; *p && n < READY;) {
        for (i = 0; p[i] && p[i] != '\n'; i++) if (i < 40u) t[i] = p[i];
        t[i < 40u ? i : 40u] = 0; if (i > 40u) t[37] = t[38] = t[39] = '.';
        if (i) y = row(a, y, t, C_WHITE, DO_READY + n);
        n++; p += i; if (*p) p++;
    }
    for (k = 0; k < HIST; k++) a->hist[k] = hist_peek(a, k, t, sizeof t);
    for (j = 0; j < HIST; j++) {                                      /* newest first */
        u32 best = NONE; for (k = 0; k < HIST; k++) if (a->hist[k] && (!any || a->hist[k] < last) && (best == NONE || a->hist[k] > a->hist[best])) best = k;
        if (best == NONE) break;
        if (!any) { mk_text(a->box, 18, y + 8, 220, ROBOTO_MEDIUM(10), C_MUTED, ALIGN_LEFT, "Earlier"); y += 40; }
        any = 1; last = a->hist[best]; if (hist_peek(a, best, t, sizeof t)) y = row(a, y, t, C_MUTED, DO_HIST + best);
    }
    if (any) { button(a, 8, y + 10, 240, a->clear ? "Tap again" : "Clear history", a->clear ? C_WARN : C_CARD, DO_CLEAR); y += 72; }
    button(a, 8, y + 10, 240, "Keyboard settings", C_CARD, DO_SETUP); y += 72;
    if (a->clear) lv_obj_scroll_to_y(a->box, y - 72, 0);
    end_room(a, y);
}
/* the record in a->a, on screen */
static void show(Ask *a) {
    const char *p = a->a.text + a->a.qlen + 1u; i32 y = 0; u32 n = 0; lv_obj_t *l;
    u32 i; page(a, ANSWER);
    l = mk_text(a->box, 14, y, 228, ROBOTO_MEDIUM(10), C_MUTED, ALIGN_LEFT, a->a.text); lv_obj_update_layout(l); y += lv_obj_get_height(l) + 12;
    while (*p && n < PARTS) {
        u32 i = 0, cut = 0; while (p[i] && i < PART) { if (p[i] == '\n' && i > PART / 2u) { cut = i; break; } if (p[i] == ' ' || p[i] == '\n') cut = i; i++; }
        if (!p[i] || !cut) cut = i;
        for (i = 0; i < cut; i++) a->t[i] = p[i];
        a->t[cut] = 0; l = mk_text(a->box, 14, y, 228, FT_SMALL, a->a.status ? C_WARN : C_WHITE, ALIGN_LEFT, a->t); lv_obj_update_layout(l); y += lv_obj_get_height(l);
        p += cut; if (*p == '\n') { p++; if (*p == '\n') { p++; y += 14; } } else while (*p == ' ') p++;
        n++;
    }
    y += 18; i = a->a.status ? 284u : 224u; if (y < (i32)i) y = (i32)i;
    if (a->a.status) button(a, 8, y, 240, "Try again", C_BTN, DO_AGAIN);
    else { button(a, 8, y, 240, "Follow up", C_BTN, DO_FOLLOW); y += 60; button(a, 8, y, 117, "Shorter", C_CARD, DO_SHORTER); button(a, 131, y, 117, "More", C_CARD, DO_MORE); }
    if (y > 290) end_room(a, y + 56);
}
static void problem(Ask *a, const char *why) {                        /* shown like an answer, but not kept */
    u32 n = 0; char *o = a->a.text; const char *s = a->buf; while (s[n]) n++;
    o = put(o, s); put(o + 1, why); a->a.qlen = n; a->a.status = 1; a->a.id = a->id; show(a);
}
static const char *link_why(int e) {
    return e == LINK_NO_PHONE ? "The band is not connected to the phone." : e == LINK_NO_NOTICE ? "The Ask AI notification is missing. Open Ask AI on the phone and tap Show again." : "Not enough memory. Try again.";
}
/* sends a->buf, after the answer a->prev when it continues a conversation */
static void ask(Ask *a) {
    u32 i; i32 fd; int r = 0; char sig[20]; a->keep = 0;
    a->id = short_load(DIR "/q.bin", &a->q) ? a->q.id + 1u : 1u; if (!a->id) a->id = 1;
    for (i = 0; i < HIST; i++) if (a->hist[i] != 0 && a->hist[i] >= a->id) a->id = a->hist[i] + 1u;      /* q.bin was lost: never an id that is in use */
    fill8(&a->q, 0, sizeof a->q); a->q.pad = GOT_ASK | DICT_ASK | (a->sw.ok ? a->sw.ed ? a->sw.ed & 255u : 1u : 0u); a->q.magic = MAGIC_Q; a->q.id = a->id; a->q.prev = a->prev; for (i = 0; a->buf[i]; i++) a->q.text[i] = a->buf[i];
    a->q.len = i; a->q.crc = crc32_update(0, (const u8 *)&a->q + 8, sizeof a->q - 8u);
    fd = f_open(DIR "/q.bin", "w"); if (fd >= 0) { r = f_write(fd, &a->q, sizeof a->q) == (i32)sizeof a->q; f_close(fd); }
    if (!r) { problem(a, "The band could not save the question. Its storage may be full."); return; }
    put(putn(put(sig, "ASK "), a->id, 1), ""); r = link_send(sig); if (r) { problem(a, link_why(r)); return; }
    page(a, WAIT); mk_text(a->box, 14, 0, 228, ROBOTO_MEDIUM(10), C_MUTED, ALIGN_LEFT, a->buf);
    a->title = mk_text(a->box, 8, 284, 240, FT_SMALL, C_A, ALIGN_CENTER, "Sending..."); a->t0 = a->t_poll = lv_tick_get(); a->again = a->got = 0; a->second = NONE; motor_once(1, 1);
}
static void learn_rest(Ask *a);
static void set_buf(Ask *a, const char *s) { u32 i = 0; learn_rest(a); a->w_from = NONE; while (s[i] && i < Q_MAX) { a->buf[i] = s[i]; i++; } a->buf[i] = 0; a->len = i; }

/* ---- the keyboard: one surface that fills the screen's width; the key under the finger is marked and typed when the finger lifts, a longer line is a word ---- */
static void field_show(Ask *a) {
    if (a->teach) { char t[40]; char *q = put(t, "Draw your\nletter  "); *q++ = (char)('a' + a->teach - 1u); *q = 0; lv_label_set_text(a->txt, t); lv_obj_set_size(a->view, 182, 58); lv_obj_set_pos(a->txt, 0, 0); return; }
    if (!a->len) a->urdu = 0;                                         /* a new text */
    char t[12], p; i32 h; u32 n = a->len; p = a->touch && !a->sw.on && a->down != NONE ? a->key[a->down].c : 0;
    if (p >= ' ') a->buf[n++] = p;                                    /* the letter under the finger, not typed yet */
    a->buf[n] = '_'; a->buf[n + 1] = 0; lv_label_set_text(a->txt, a->buf); n = a->len; a->buf[n] = 0;
    h = ((i32)a->top - STRIP - 10) / 28 * 28; lv_obj_set_size(a->view, 182, h); lv_obj_update_layout(a->txt); { i32 th = lv_obj_get_height(a->txt); lv_obj_set_pos(a->txt, 0, th > h ? h - th : 0); }
    if (a->l_send) { if (n > Q_MAX - 50u) put(putn(t, Q_MAX - n, 1), ""); else put(t, "Send"); lv_label_set_text(a->l_send, t); if (a->down == NONE || a->key[a->down].c != K_SEND) set_bg_color(a->key_o[a->n_key - 1u], n ? C_BTN : C_SIDE); }
}
static lv_obj_t *key_add(Ask *a, i32 x, i32 y, i32 w, const char *label, char c) {
    Key *k; lv_obj_t *o; const void *f = label[0] && label[1] ? ROBOTO_MEDIUM(10) : FT_SMALL; if (a->n_key >= KEYS_MAX) return 0;
    k = &a->key[a->n_key]; k->x = x; k->y = y; k->w = w; k->c = c; o = a->key_o[a->n_key++] = mk_box(a->field, x, y, w, (i32)a->key_h, 7, c >= ' ' ? C_KEY : C_SIDE); lv_obj_clear_flag(o, FL_CLICKABLE);
    return mk_text(o, 0, ((i32)a->key_h - (label[0] && label[1] ? 23 : 28)) / 2, w, f, C_WHITE, ALIGN_CENTER, label);
}
/* the letters share the width from x0 to x1, two pixels between them */
static void key_row(Ask *a, const char *s, i32 y, i32 x0, i32 x1) {
    i32 n = 0, i, l, r; char t[2]; while (s[n]) n++;
    t[1] = 0; for (i = 0; i < n; i++) { l = x0 + (x1 - x0) * i / n; r = x0 + (x1 - x0) * (i + 1) / n; t[0] = s[i]; key_add(a, l + 1, y, r - l - 2, t, s[i]); }
}
/* the line of suggestions. kind: 0 nothing, C_LINE_ other words for the line, C_TAP words for what was tapped (the first one blue: a space puts it in), C_NEXT what may come next */
enum { C_NONE = 0, C_SWIPE, C_TAP, C_NEXT };
static void strip(Ask *a, u32 kind, int first) {
    u32 i, k, n = a->n_chip = kind ? a->n_chip : 0; i32 w[3], x = 2, all = 0, more = 0; a->c_kind = kind;
    for (i = 0; i < n; i++) { for (k = 0; a->c_text[i][k]; k++) {} w[i] = (i32)k * 11 + 14; if (w[i] > 252) w[i] = 252; if (all + w[i] > 252) { n = a->n_chip = i; break; } all += w[i]; }      /* as many as fit, the rest of the width shared */
    if (n) more = (252 - all) / (i32)n;
    for (i = 0; i < n; i++) { w[i] += more; lv_obj_set_pos(a->chip[i], x, 0); lv_obj_set_size(a->chip[i], w[i], STRIP - 2); lv_obj_set_width(a->l_chip[i], w[i]); x += w[i]; if (i < 2u) lv_obj_set_pos(a->bar[i], x, 8); }
    for (i = 0; i < 3u; i++) { lv_label_set_text(a->l_chip[i], i < n ? a->c_text[i] : ""); set_text_color(a->l_chip[i], first && !i ? C_A : kind == C_NEXT ? C_MUTED : C_WHITE); if (i < n) lv_obj_clear_flag(a->chip[i], FL_HIDDEN); else lv_obj_add_flag(a->chip[i], FL_HIDDEN); }
    for (i = 0; i < 2u; i++) if (i + 1u < n) lv_obj_clear_flag(a->bar[i], FL_HIDDEN); else lv_obj_add_flag(a->bar[i], FL_HIDDEN);
}
static void cased(char *o, const char *w, u32 how) { u32 i; how &= 3u; if (how == 3u) how = 0; for (i = 0; w[i]; i++) o[i] = (how & 2u || (how & 1u && !i)) && w[i] >= 'a' && w[i] <= 'z' ? (char)(w[i] - 32) : w[i]; o[i] = 0; }
/* the tail of the line under the finger */
static void dots(Ask *a, int hide) {
    u32 i; Swipe *w = &a->sw; for (i = 0; i < DOTS; i++) if (hide || i >= w->n) lv_obj_add_flag(a->dot[i], FL_HIDDEN);
        else { i32 d = 5 - (i32)i / 4; lv_obj_set_pos(a->dot[i], w->px[w->n - 1u - i] - d, w->py[w->n - 1u - i] + (i32)a->top - d); lv_obj_clear_flag(a->dot[i], FL_HIDDEN); }
}
static void ink_clear(Ask *a) { u32 i; for (i = 0; i < INK && i < a->n_ink; i++) lv_obj_add_flag(a->ink[i], FL_HIDDEN); a->n_ink = 0; }
static void ink_dot(Ask *a, i32 x, i32 y) { lv_obj_t *o = a->ink[a->n_ink++ % INK]; lv_obj_set_pos(o, x - 4, y - 4); lv_obj_clear_flag(o, FL_HIDDEN); a->at_ink[0] = x; a->at_ink[1] = y; }
/* to here, without holes when the finger is fast */
static void ink_to(Ask *a, i32 x, i32 y) { i32 dx = x - a->at_ink[0], dy = y - a->at_ink[1], d = apart(dx, dy), n = d / 9, i, x0 = a->at_ink[0], y0 = a->at_ink[1]; for (i = 1; i <= n; i++) ink_dot(a, x0 + dx * i / n, y0 + dy * i / n); }
/* from the timer only: it removes the keys of the other layer */
static void keys_build(Ask *a) {
    static const u8 ROW[3] = { 62, 66, 55 }; i32 p = ROW[a->set[S_SIZE]], w = 50, h, i; Swipe *s = &a->sw; a->key_h = (u32)p - 2u; a->top = (u32)(KEYS_END - 4 * p);
    lv_obj_clean(a->field); a->n_key = 0; a->l_send = 0; a->down = NONE; a->touch = a->sw.on = 0; dots(a, 1); lv_obj_set_pos(a->field, 0, (i32)a->top); lv_obj_set_size(a->field, SCREEN_W, SCREEN_H - (i32)a->top);
    a->w.ns = 0; a->inking = 0; ink_clear(a);
    key_row(a, a->layer ? "1234567890" : "qwertyuiop", 0, 0, 256); key_row(a, a->layer ? "@#%&-+()/*" : "asdfghjkl", p, 0, 256); key_row(a, a->layer ? ",\"':;!=" : "zxcvbnm", 2 * p, 0, 208);
    key_add(a, 209, 2 * p, 46, "<", K_DEL); key_add(a, 1, 3 * p, 42, a->layer ? "abc" : "123", K_LAYER); key_add(a, 45, 3 * p, 26, ",", ','); key_add(a, 73, 3 * p, 74, " ", ' '); key_add(a, 149, 3 * p, 26, ".", '.'); key_add(a, 177, 3 * p, 26, "?", '?'); a->l_send = key_add(a, 205, 3 * p, 50, "Send", K_SEND);
    if (!a->layer) { for (i = 0; i < (i32)a->n_key; i++) { Key *k = &a->key[i]; if (k->c >= 'a' && k->c <= 'z') { s->x[k->c - 'a'] = k->x + k->w / 2; s->y[k->c - 'a'] = k->y + (i32)a->key_h / 2; } } sw_keys(s, p); }
    if (a->wr || a->teach) {
        lv_obj_t *o; lv_obj_clean(a->field); a->n_key = 0;
        o = mk_box(a->field, 1, 0, 254, 3 * p - 2, 12, C_SIDE); lv_obj_clear_flag(o, FL_CLICKABLE); mk_text(o, 0, 3 * p - 30, 254, ROBOTO_MEDIUM(10), C_MUTED, ALIGN_CENTER, a->teach ? "The way you write it" : a->layer ? "Write a number. Tap: space" : "Write a letter. Tap: space");
        if (a->teach) key_add(a, 1, 3 * p, 254, "Back one letter", K_DEL);
        else { key_add(a, 1, 3 * p, 42, a->layer ? "abc" : "123", K_LAYER); key_add(a, 45, 3 * p, 26, ",", ','); key_add(a, 73, 3 * p, 26, ".", '.'); key_add(a, 101, 3 * p, 26, "?", '?'); key_add(a, 129, 3 * p, 74, "<", K_DEL); a->l_send = key_add(a, 205, 3 * p, 50, "Send", K_SEND); }
    }
    h = ((i32)a->top - STRIP - 12) / 2; if (h > 48) h = 48;
    lv_obj_set_size(a->b_x, w, h); lv_obj_set_pos(a->b_x, 250 - w, 6); lv_obj_set_pos(a->l_x, 0, (h - 22) / 2); lv_obj_set_size(a->b_wr, w, h); lv_obj_set_pos(a->b_wr, 250 - w, 10 + h); lv_obj_set_pos(a->l_wr, 0, (h - 22) / 2); lv_label_set_text(a->l_wr, a->teach ? "Skip" : a->wr ? "Keys" : "Write");
    lv_obj_set_pos(a->strip, 0, (i32)a->top - STRIP); strip(a, 0, 0); a->think = 1;
    field_show(a);
}
static void keys_open(Ask *a) {
    learn_rest(a); page(a, KEYS); a->w_from = NONE; a->undo[0] = 0; a->layer = 0; keys_build(a); a->t_poll = lv_tick_get();
    if (!a->sw.ok && !a->asked && !dict_open(&a->sw)) a->asked = link_send("ASK DICT") == LINK_SENT;      /* the phone sends it; until then the few words */
}
static u32 key_at(Ask *a, i32 x, i32 y) {
    u32 i, best = NONE; i32 d, dx, dy, m = 0; y -= (i32)a->top;
    for (i = 0; i < a->n_key; i++) {
        Key *k = &a->key[i]; dx = x < k->x ? k->x - x : x >= k->x + k->w ? x - k->x - k->w + 1 : 0; dy = y < k->y ? k->y - y : y >= k->y + (i32)a->key_h ? y - k->y - (i32)a->key_h + 1 : 0;
        d = dx * dx + dy * dy; if (d > 400) continue;
        if (best == NONE || d < m) { best = i; m = d; }
    }
    return best;
}
static void key_mark(Ask *a, u32 k) {
    Key *q; if (k == a->down) return;
    if (a->down != NONE) { q = &a->key[a->down]; set_bg_color(a->key_o[a->down], q->c >= ' ' ? C_KEY : q->c == K_SEND && a->len ? C_BTN : C_SIDE); }
    a->down = k; if (k != NONE) set_bg_color(a->key_o[k], a->key[k].c == K_SEND ? C_WIN : C_BTN);
    if (a->touch && !a->sw.on) field_show(a);
}
static void buzz(void) { motor_once(1, 1); }
static int letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '\''; }
/* the word that ends at `end`, in small letters; returns where it begins */
static u32 word_at(Ask *a, u32 end, char *w) {
    u32 b = end, i; while (b && letter(a->buf[b - 1])) b--;
    for (i = 0; b + i < end && i < WL - 2u; i++) { char c = a->buf[b + i]; w[i] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
    w[i] = 0; if (end - b > 20u) w[0] = 0;
    return b;
}
/* what stands before `at`: the last word, or "^" at the beginning of a sentence */
static void context(Ask *a, u32 at) {
    char w[WL]; while (at && a->buf[at - 1] == ' ') at--;
    if (!at || !letter(a->buf[at - 1])) put(w, "^"); else word_at(a, at, w);
    if (hash16(w) != a->sw.prev) next_find(&a->sw, w);
}
/* the same letters without the apostrophe: wont, won't */
static int bare(const char *w, const char *t) { for (; *w; w++) if (*w != '\'' && *w != *t++) return 0; return !*t; }
/* fills the suggestions, a little after a key so that typing stays quick */
static void think(Ask *a, u32 what) {
    Swipe *s = &a->sw; u32 i, b, n = 0; char lit[WL]; int fix = 0; (void)what; if (a->w_from != NONE || a->layer) return;
    b = word_at(a, a->len, s->tw); context(a, b); for (s->tn = 0; s->tw[s->tn]; s->tn++) {}
    s->wm = 0;
    if (a->len && a->len == b && a->buf[a->len - 1] != ' ') { strip(a, 0, 0); return; }
    if (!s->tn && b < a->len) { strip(a, 0, 0); return; }
    if (!s->tn) { for (i = 0; i < s->n_next; i++) cased(a->c_text[n++], s->next[i], s->h_next[i]); a->n_chip = n; strip(a, n ? C_NEXT : C_NONE, 0); return; }
    if (s->tw[0] == '\'') { strip(a, 0, 0); return; }
    { u32 j = 0; for (i = 0; s->tw[i]; i++) if (s->tw[i] != '\'') { i32 c = s->tw[i] - 'a', x = a->tap[b + i][0], y = a->tap[b + i][1]; if (x < 0 && i == j) s->wm |= 1u << i; s->tx[j] = x > 0 ? x * 16 : s->x[c]; s->ty[j] = x > 0 ? y * 16 * SW_ROW / (i32)(a->key_h + 2u) : s->y[c]; s->tw[j++] = s->tw[i]; } s->tw[j] = 0; s->tn = j; }
    put(lit, s->tw); sw_taps(s);
    if (a->len - b >= 2u && !a->set[S_FIX]) {                         /* a word that exists stays, unless it is very rare; names get their capital */
        char keep[WL]; i32 c = s->c_fix; u32 h = s->h_fix; put(keep, s->c_more > c ? s->fix : ""); if (sw_known(s, lit)) { if (s->known > 3u && !(bare(keep, lit) && s->k_fix > s->known + 7u)) keep[0] = 0; else c += 60; if (!keep[0] && s->h_known && s->h_known != 3u) { put(keep, lit); h = s->h_known; c = 0; } if (keep[0] && c >= (32 - (i32)s->known) * T_COMMON) keep[0] = 0; } else { Own *o = own_find(s, lit); if (c > 560 || (o && o->n > 1u)) keep[0] = 0; }
        if (keep[0] && !same(keep, lit) && !bare(keep, lit) && (a->urdu || s->k_fix < (s->wm ? 7u : h == 1u || h == 2u ? 17u : 11u))) keep[0] = 0;      /* Roman Urdu has too many spellings to correct; a rare word or a name is only offered */
        if (keep[0]) { cased(a->c_text[n++], keep, h); fix = 1; }
    } else if (lit[0] == 'i' && !lit[1]) { put(a->c_text[n++], "I"); fix = 1; }
    for (i = 0; i < s->found && n < 3u; i++) { char t[WL]; u32 k; if (same(s->best[i], lit)) continue; cased(t, s->best[i], s->how[i]); for (k = 0; k < n && !same(a->c_text[k], t); k++) {} if (k == n) put(a->c_text[n++], t); }
    a->n_chip = n; strip(a, n ? C_TAP : C_NONE, fix); a->fix = (u32)fix;
}
static void touched(Ask *a) { a->think = 1; a->fix = 0; }
static void del(Ask *a) { a->w_from = NONE; a->undo[0] = 0; if (a->len) a->buf[--a->len] = 0; touched(a); field_show(a); }
typedef char check_pieces[WN <= 10u ? 1 : -1];
static u8 *piece(Ask *a, u32 k, u32 *n, char *path) { u32 at = k * WB, all = sizeof(Mem) - 8u; *n = all - at < WB ? all - at : WB; put(path, DIR "/w0.bin"); path[sizeof DIR + 1u] = (char)('0' + k); return (u8 *)&a->sw.mem + 8 + at; }
static void mem_load(Ask *a) {
    u32 k, n, h[2], got; i32 fd, r; char path[32]; for (k = 0; k < WN; k++) {
        u8 *p = piece(a, k, &n, path); got = 0; h[0] = 0; fd = f_open(path, "r");
        if (fd >= 0) { if (f_read(fd, h, 8) == 8 && h[0] == MAGIC_W) while (got < n && (r = f_read(fd, p + got, n - got)) > 0) got += (u32)r; f_close(fd); }
        if (got != n || crc32_update(0, p, n) != h[1]) fill8(p, 0, n);
        a->w_sum[k] = crc32_update(0, p, n);
    }
}
/* writes the next piece that changed; 0: there is none */
static int mem_step(Ask *a) {
    u32 k, n, i, h[2]; i32 fd; char path[32]; for (k = 0; k < WN; k++) {
        u8 *p = piece(a, k, &n, path); h[0] = MAGIC_W; h[1] = crc32_update(0, p, n); if (h[1] == a->w_sum[k]) continue;
        a->w_sum[k] = h[1]; for (i = 0; i < n && !p[i]; i++) {}
        if (i == n) h[0] = 0;                                         /* empty: the header is enough */
        fd = f_open(path, "w"); if (fd >= 0) { if (f_write(fd, h, 8) == 8 && h[0]) (void)f_write(fd, p, n); f_close(fd); }
        return 1;
    }
    a->w_go = 0; return 0;
}
static void mem_save(Ask *a) { a->w_go = 1; a->t_mem = lv_tick_get(); }      /* on_tick writes the pieces, one at a time */
static void forget(Ask *a) { fill8(&a->sw.mem, 0, sizeof a->sw.mem); a->sw.prev = NO_PREV; a->l_go = 0; while (mem_step(a)) {} }
/* the words of a question that is sent, and which follows which: they come first from now on */
static void words_learn(Ask *a) { a->l_go = 1; a->l_at = a->l_any = 0; a->l_prev = hash16("^"); }      /* on_tick learns one word at a time, so that the question leaves at once */
static void learn_step(Ask *a) {
    u32 i = a->l_at, e; char w[WL], c; Own *o;
    while ((c = a->buf[i]) != 0 && !letter(c)) { i++; if (c == '.' || c == '?' || c == '!') a->l_prev = hash16("^"); else if (c != ' ' && c != ',') a->l_prev = NO_PREV; }
    if (!c) { a->l_go = 0; if (a->l_any) { a->sw.prev = NO_PREV; mem_save(a); } return; }
    for (e = i; letter(a->buf[e]); e++) {}
    word_at(a, e, w); a->l_at = e; o = w[0] ? learn(&a->sw, w, 1) : 0; if (o) { a->l_any = 1; if (a->l_prev != NO_PREV) learn_pair(&a->sw, a->l_prev, o); }
    a->l_prev = hash16(w);
}
/* before the text changes */
static void learn_rest(Ask *a) { while (a->l_go) learn_step(a); }
static void send(Ask *a) {
    u32 n; if (a->mode != KEYS || a->act) return;
    n = a->len; while (n && a->buf[n - 1] == ' ') n--;
    a->len = n; a->buf[n] = 0; if (n) { if (a->w_from != NONE && !a->undo[0]) sw_aim(&a->sw, a->sw.best[0]); words_learn(a); a->act = DO_AGAIN; } else buzz();
}
/* puts a word and a space at `from`; 0: there is no room */
static int word_put(Ask *a, u32 from, const char *w) {
    u32 n = from, i = 0, k = 0; while (w[k]) k++;
    if (from + k + 2u > Q_MAX) { buzz(); return 0; }
    if (n && a->buf[n - 1] != ' ') { if (a->buf[n - 1] != '(' && a->buf[n - 1] != '"') a->buf[n++] = ' '; }
    while (w[i]) { a->tap[n][0] = 0; a->buf[n++] = w[i++]; }
    a->buf[n++] = ' '; a->buf[n] = 0; a->len = n; a->t_type = lv_tick_get(); return 1;
}
static void key_type(Ask *a, char x) {
    u32 from = a->w_from, b; char t[WL]; int end = x == ' ' || x == '.' || x == ',' || x == '?' || x == '!'; a->t_type = lv_tick_get();
    if (x == K_LAYER) { a->layer = !a->layer; a->go = 1; return; }
    if (from != NONE) {                                               /* straight after a word that was put in */
        if (x == K_DEL) {                                             /* takes it back; a correction becomes what was typed, and is not made again */
            a->w_from = NONE; a->len = from; a->buf[from] = 0; if (a->undo[0]) { put(a->buf + from, a->undo); for (b = 0; a->undo[b]; b++) a->tap[from + b][0] = 0; a->len += b; word_at(a, a->len, t); (void)learn(&a->sw, t, 2); a->undo[0] = 0; }
            touched(a); field_show(a); return;
        }
        if (!a->undo[0]) sw_aim(&a->sw, a->sw.best[0]);
        if (end && x != ' ' && a->len && a->buf[a->len - 1] == ' ') a->buf[--a->len] = 0;
    }
    a->w_from = NONE; a->undo[0] = 0;
    if (x == K_DEL) { del(a); return; }
    if (end || x == K_SEND) {
        if (a->think) { a->think = 0; think(a, 1); }                  /* typed quicker than it was looked up */
        if (a->sw.tn && a->sw.known && a->sw.h_known == 3u && a->c_kind != C_SWIPE) a->urdu = 1;
        if (a->fix && a->c_kind == C_TAP) {                           /* the blue word */
            b = word_at(a, a->len, t); mcopy(t, a->buf + b, a->len - b); t[a->len - b] = 0;
            if (word_put(a, b, a->c_text[0])) { if (x != ' ') a->buf[--a->len] = 0; else { put(a->undo, t); a->w_from = b; strip(a, 0, 0); a->fix = 0; field_show(a); return; } }
        }
    }
    if (x == K_SEND) { send(a); return; }
    if (a->len >= Q_MAX || (x == ' ' && (!a->len || a->buf[a->len - 1] == ' '))) { buzz(); field_show(a); return; }
    a->tap[a->len][0] = a->hit[0]; a->tap[a->len][1] = a->hit[1]; a->buf[a->len++] = x; a->buf[a->len] = 0; touched(a); field_show(a);
}
static void swiped(Ask *a) {
    Swipe *s = &a->sw; u32 i, n; if (a->w_from != NONE && !a->undo[0]) sw_aim(s, s->best[0]);
    a->w_from = NONE; a->undo[0] = 0; a->fix = 0; context(a, a->len); i = s->len < 100 && a->last != NONE ? (u32)a->key[a->last].c : 0; n = sw_guess(s, (i32)a->key_h + 2);
    if (!n || (s->len < 40 && s->cost[0] > 200 && i)) { if (i) { a->hit[0] = 0; key_type(a, (char)i); } else { buzz(); touched(a); field_show(a); } return; }
    for (i = 0; i < n; i++) { char t[WL]; cased(t, s->best[i], s->how[i]); put(s->best[i], t); if (i) put(a->c_text[i - 1u], t); }
    i = a->len; if (word_put(a, i, s->best[0])) { a->w_from = i; if (s->how[0] == 3u) a->urdu = 1; }
    a->n_chip = n - 1u; strip(a, C_SWIPE, 0); a->think = 0; field_show(a);
}
static void on_chip(lv_event_t *e) {
    Ask *a = (Ask *)lv_event_get_user_data(e); u32 i, b; lv_obj_t *o = lv_event_get_target(e); char t[WL];
    if (lv_event_get_code(e) != EV_CLICKED || a->mode != KEYS) return;
    a->t_touch = lv_tick_get(); for (i = 0; i < a->n_chip && o != a->chip[i]; i++) {}
    if (i >= a->n_chip) return;
    if (a->c_kind == C_SWIPE) { if (a->w_from == NONE) return; mcopy(t, a->sw.best[0], WL); if (!word_put(a, a->w_from, a->c_text[i])) return; put(a->sw.best[0], a->c_text[i]); put(a->c_text[i], t); lv_label_set_text(a->l_chip[i], t); field_show(a); return; }
    b = a->c_kind == C_TAP ? word_at(a, a->len, t) : a->len; if (word_put(a, b, a->c_text[i])) { a->w_from = NONE; a->undo[0] = 0; touched(a); field_show(a); }
}
/* ---- the Write page: every stroke is read at once, and the last letters are put right when another stroke belongs to them ---- */
static void write_show(Ask *a) {                                      /* the letters of the strokes into the text */
    Write *w = &a->w; u32 i = w->ns, n = 0, b, at, k; u8 end[WN_S]; char t[WL];
    while (i) { end[n++] = (u8)(i - 1u); i -= w->take[i - 1u] + 1u; }
    a->len = w->from; a->buf[a->len] = 0;
    for (; n; n--) {
        i = end[n - 1u]; k = w->take[i]; a->hit[0] = a->layer ? 0 : -1; b = word_at(a, a->len, t); at = a->len - b; if (at < WL && !a->layer) mcopy(a->sw.wc[at], w->w[i][k], 26);
        at = a->len; if (a->w_from != NONE) { a->buf[at] = 0; key_type(a, w->l[i][k]); } else { a->tap[at][0] = (i16)a->hit[0]; a->buf[a->len++] = w->l[i][k]; a->buf[a->len] = 0; }
    }
    w->end = a->len; a->t_type = lv_tick_get(); a->undo[0] = 0; touched(a); field_show(a);
}
static void stroke_in(Write *w, const Swipe *s) { Stroke *q = &w->s[w->ns]; u32 i, k = s->n > WR ? WR : s->n; for (i = 0; i < k; i++) { u32 j = k > 1u ? i * (s->n - 1u) / (k - 1u) : 0; q->x[i] = (short)s->px[j]; q->y[i] = (short)s->py[j]; } q->n = k; }
static void write_up(Ask *a) {
    Write *w = &a->w; Swipe *s = &a->sw; u32 now = lv_tick_get(), gap = a->t_touch - w->t_up, i, k; i32 x = s->px[0], y = s->py[0], b[4];
    if (s->len > 30 && now > a->t_touch) { u32 v = (u32)s->len * 1000u / (now - a->t_touch); if (v > 3000u) v = 3000u; w->speed = w->speed ? (w->speed * 3u + v) / 4u : v; }
    if (w->ns && (gap > W_GAP_MS || a->len != w->end)) w->ns = 0;
    if (a->teach) {
        if (s->len < 12 || w->ns >= WS) return;                       /* the dot of an i */
        stroke_in(w, s); w->ns++; w->t_up = now; return;
    }
    if (s->len < 12 || (s->len < 26 && (!w->ns || gap > 700u))) {                                              /* a tap: the dot of an i or j just drawn, or a space */
        if (w->ns && !a->layer) { k = w->ns - 1u; i = w->take[k]; wr_box(&w->s[k], b); if (gap < 900u && !i && y < b[1] + (b[3] - b[1]) / 5 && x > b[0] - 24 && x < b[2] + 24 && (w->w[k][0][8] < 90u || w->w[k][0][9] < 90u)) {
            u8 *c = w->w[k][0]; u32 j = c[9] < c[8]; w->l[k][0] = (char)('i' + j); for (i = 0; i < 26u; i++) c[i] = i == 8u + j ? 0 : i == 9u - j ? 60 : 200; for (i = 1; i < WS; i++) w->c[k][i] = 0xffffff; w->c[k][0] = 0; w->cut[k + 1u] = 1; w->t_up = now; write_show(a); return; } }
        w->ns = 0; ink_clear(a); a->hit[0] = 0; key_type(a, ' '); return;
    }
    if (a->len + 6u > Q_MAX) { buzz(); return; }
    if (!w->ns) { w->from = a->len; fill8(w->cut, 0, sizeof w->cut); }
    if (w->ns == WN_S) wr_drop(w);
    stroke_in(w, s);
    wr_add(w, gap, (int)a->layer); w->t_up = now; write_show(a);
}
/* ---- the lesson: every letter once, the way the user draws it ---- */
static void teach_go(Ask *a, u32 n) {                                 /* to letter n of 1..26; past the last one it ends */
    a->w.ns = 0; ink_clear(a); if (n > 26u) { a->act = DO_TEACH; return; }
    a->teach = n ? n : 1u; field_show(a);
}
static void teach_tick(Ask *a, u32 now) {
    if (!a->w.ns || a->touch || now - a->w.t_up < 900u) return;       /* another stroke may follow */
    wr_own(&a->w, a->w.ns, a->teach - 1u); a->taught = 1; motor_once(1, 1); teach_go(a, a->teach + 1u);
}
static void teach(Ask *a) {
    if (a->teach) { page(a, SETUP); setup(a, a->w.own.have ? "Your letters are learned." : 0); return; }
    page(a, KEYS); a->teach = 1; a->taught = a->layer = 0; a->down = NONE; keys_build(a); a->think = 0;
}
static void on_write(lv_event_t *e) { Ask *a = (Ask *)lv_event_get_user_data(e); if (lv_event_get_code(e) == EV_CLICKED && a->mode == KEYS) a->go = a->teach ? 7 : 6; }
/* a line may begin a little beside the letters, even on < */
static int near_letter(Ask *a, i32 x, i32 y) { u32 i; for (i = 0; i < a->n_key; i++) { Key *k = &a->key[i]; if (k->c >= 'a' && x > k->x - 18 && x < k->x + k->w + 18 && y > k->y - 22 && y < k->y + (i32)a->key_h + 22) return 1; } return 0; }
static void on_keys(lv_event_t *e) {
    Ask *a = (Ask *)lv_event_get_user_data(e); u32 c = lv_event_get_code(e), k; char x;
    if (a->mode != KEYS) return;
    if (c == EV_PRESS_LOST) { a->inking = 0; a->touch = a->sw.on = 0; dots(a, 1); a->t_touch = lv_tick_get(); a->down != NONE ? key_mark(a, NONE) : (void)0; field_show(a); return; }
    if (c == EV_PRESSED || c == EV_PRESSING) {
        lv_indev_get_point(lv_indev_get_act(), a->pt);
        if (a->inking || ((a->wr || a->teach) && !a->touch && a->pt[1] - (i32)a->top < 3 * ((i32)a->key_h + 2) - 2)) {
            i32 y = a->pt[1] - (i32)a->top;
            if (!a->inking) { a->inking = a->touch = 1; a->t_touch = lv_tick_get(); if (a->t_touch - a->w.t_up > 350u) ink_clear(a); key_mark(a, NONE); sw_start(&a->sw, a->pt[0], y); ink_dot(a, a->pt[0], a->pt[1]); }
            else if (sw_add(&a->sw, a->pt[0], y)) ink_to(a, a->pt[0], a->pt[1]);
            return;
        }
        k = key_at(a, a->pt[0], a->pt[1]); if (k != a->down || !a->touch) a->del_t = lv_tick_get();
        if (!a->touch) { key_mark(a, NONE); a->touch = 1; sw_start(&a->sw, a->pt[0], a->pt[1] - (i32)a->top); a->sw_ok = !a->layer && near_letter(a, a->pt[0], a->pt[1] - (i32)a->top); }
        else if (a->sw_ok) {
            int on = sw_add(&a->sw, a->pt[0], a->pt[1] - (i32)a->top); if (!a->sw.on && a->sw.len > 19) { a->sw.on = 1; strip(a, 0, 0); field_show(a); }
            if (a->sw.on) { if (on) dots(a, 0); if (k != NONE && a->key[k].c < 'a') k = NONE; a->del_t = lv_tick_get(); }
        }
        a->t_touch = lv_tick_get(); key_mark(a, k); return;
    }
    if (c != EV_RELEASED || !a->touch) return;
    if (a->inking) { a->inking = a->touch = 0; write_up(a); a->t_touch = lv_tick_get(); return; }
    a->w.ns = 0;
    if (a->sw.on) { a->touch = a->sw.on = 0; a->t_touch = lv_tick_get(); a->last = a->down; dots(a, 1); key_mark(a, NONE); swiped(a); return; }
    x = a->down != NONE ? a->key[a->down].c : 0; a->touch = 0; a->t_touch = lv_tick_get(); a->hit[0] = a->pt[0] > 0 ? a->pt[0] : 1; a->hit[1] = a->pt[1] - (i32)a->top; key_mark(a, NONE); if (a->teach) { if (x == K_DEL) teach_go(a, a->teach - 1u); return; } if (x) key_type(a, x); else field_show(a);
}
static void on_leave(lv_event_t *e) { Ask *a = (Ask *)lv_event_get_user_data(e); if (lv_event_get_code(e) == EV_CLICKED && a->mode == KEYS) { if (a->teach) a->act = DO_TEACH; else if (a->len) { set_buf(a, ""); a->think = 1; field_show(a); } else { a->keep = 0; a->go = 2; } } }

/* ---- what happens ---- */
static void answer_here(Ask *a) {
    char path[28]; motor_once(1, 1);
    if (!a->a.status) { hist_path(path, a->id); blob_save(path, &a->a, sizeof a->a); a->hist[a->id % HIST] = a->id; }
    show(a);
}
static void act_do(Ask *a, u32 w) {
    const char *p; char t[204]; u32 i, n; i32 fd;
    if (w != DO_CLEAR) a->clear = 0;
    if (w != DO_FORGET && w != DO_RESET) a->sure = 0;
    if (w == DO_ASK) { if (!a->keep) { a->prev = 0; set_buf(a, ""); } keys_open(a); }
    else if (w == DO_FOLLOW) { a->keep = 0; a->prev = a->a.id; set_buf(a, ""); keys_open(a); }
    else if (w == DO_SHORTER || w == DO_MORE) { a->prev = a->a.id; set_buf(a, w == DO_MORE ? "Tell me more" : "Make it shorter"); ask(a); }
    else if (w == DO_AGAIN) ask(a);
    else if (w == DO_HOME) home(a);
    else if (w == DO_SETUP) setup(a, 0);
    else if (w == DO_FORGET) { if (a->sure != DO_FORGET) { a->sure = DO_FORGET; setup(a, 0); } else { a->sure = 0; forget(a); setup(a, "The words are forgotten."); } }
    else if (w == DO_TEACH) teach(a);
    else if (w == DO_RESET) {
        if (a->sure != DO_RESET) { a->sure = DO_RESET; setup(a, 0); }
        else { a->sure = a->wr = 0; fill8(a->set, 0, sizeof a->set); settings_save(a); fill8(&a->w.own, 0, sizeof a->w.own); own_save(a); forget(a); setup(a, "Everything is reset."); }
    }
    else if (w >= DO_SET && w < DO_SET + S_ALL) { n = w - DO_SET; a->set[n] = (u8)((a->set[n] + 1u) % S_COUNT[n]); settings_save(a); setup(a, 0); }
    else if (w == DO_CLEAR) {
        if (!a->clear) a->clear = 1;
        else { a->clear = 0; for (i = 0; i < HIST; i++) if (a->hist[i]) { hist_path(t, i); fd = f_open(t, "w"); if (fd >= 0) f_close(fd); } fd = f_open(DIR "/a.bin", "w"); if (fd >= 0) f_close(fd); }
        home(a);
    } else if (w >= DO_HIST) { hist_path(t, w - DO_HIST); if (long_load(t, &a->a)) { a->a.status = 0; show(a); } else home(a); }
    else if (w >= DO_READY) {
        for (p = a->ready, n = w - DO_READY; n && *p; p++) if (*p == '\n') n--;
        for (i = 0; p[i] && p[i] != '\n' && i < 200u; i++) t[i] = p[i];
        t[i] = 0; a->prev = 0; set_buf(a, t); ask(a);
    }
}
static void on_tick(lv_timer_t *tm) {
    Ask *a = (Ask *)timer_user_data(tm); u32 now = lv_tick_get(), ms, s, w; char t[32];
    if (a->act) { w = a->act; a->act = 0; act_do(a, w); return; }
    if (a->go) { w = a->go; a->go = 0;
        if (w == 2) home(a);
        else if (a->mode == KEYS && w == 1) keys_build(a);
        else if (a->mode == KEYS && w == 6) { a->wr = !a->wr; a->layer = 0; keys_build(a); settings_save(a); }
        else if (a->mode == KEYS && a->teach && w == 7) teach_go(a, a->teach + 1u);
        return;
    }
    if (a->l_go) { learn_step(a); return; }
    if (a->w_go && !a->touch && now - a->t_mem > 700u) { (void)mem_step(a); a->t_mem = lv_tick_get(); return; }
    if (a->teach) { teach_tick(a, now); return; }
    if (a->mode == KEYS) {                                            /* holding < empties quickly */
        if (a->think && !a->touch && now - a->t_touch > (a->wr ? 400u : THINK_MS)) { w = a->think; a->think = 0; think(a, w); }
        if (!a->sw.ok && now - a->t_poll > 3000u) { a->t_poll = now; if (dict_open(&a->sw)) { a->think = 1; a->sw.prev = NO_PREV; } }      /* the phone may be sending it */
        if (a->touch && a->down != NONE && a->key[a->down].c == K_DEL && now - a->del_t > 500u) del(a);
        return;
    }
    if (a->mode != WAIT || now - a->t_poll < 400u) return;
    a->t_poll = now; ms = now - a->t0; s = ms / 1000u;
    if (long_load(DIR "/a.bin", &a->a) && a->a.id == a->id) { answer_here(a); return; }
    if (ms >= GIVE_UP_MS) { motor_once(1, 1); problem(a, a->got ? "The phone got your question, but no answer came back. Look at Ask AI on the phone." : "The phone did not take your question. Keep it near and open Ask AI on it, then try again."); return; }
    if (a->again < 2u && ms >= AGAIN_MS * (a->again + 1u)) { a->again++; (void)link_send("ASK"); }
    if (!a->got) { u32 g[3]; if (blob_load(DIR "/g.bin", g, sizeof g) && g[0] == MAGIC_G && g[1] == a->id && g[2] == ~a->id) { a->got = 1; a->second = NONE; } }
    if (s != a->second) { a->second = s; put(putn(put(t, a->got ? "Delivered\nWaiting for answer " : a->again ? "Not delivered yet\nTrying again " : "Sending... "), s, 1), " s"); lv_label_set_text(a->title, t); keep_screen_on(); }
}
static void *create(lv_obj_t *root) {
    Ask *a = (Ask *)app_malloc(sizeof(Ask)); lv_obj_t *c; u32 i; if (!a) return 0;
    fill8(a, 0, sizeof(Ask)); a->down = NONE; (void)mkdir_p(DIR); settings_load(a); a->w_from = NONE;
    mem_load(a); a->sw.prev = NO_PREV;
    (void)dict_open(&a->sw);
    a->l_head = mk_text(root, 0, 10, SCREEN_W, FT_SMALL, C_MUTED, ALIGN_CENTER, "");
    a->box = lv_obj_create(root); lv_obj_set_pos(a->box, 0, 46); lv_obj_set_size(a->box, SCREEN_W, SCREEN_H - 46);
    set_bg_opa(a->box, 0); set_border_width(a->box, 0); set_radius(a->box, 0); set_pad_all(a->box, 0); lv_obj_set_scrollbar_mode(a->box, 0);
    a->pad = mk_box(root, 0, 0, SCREEN_W, SCREEN_H, 0, C_BLACK); lv_obj_clear_flag(a->pad, FL_CLICKABLE);
    a->view = c = mk_box(a->pad, 14, 8, 180, 58, 0, C_BLACK); lv_obj_clear_flag(c, FL_CLICKABLE); a->txt = mk_text(c, 0, 0, 180, FT_SMALL, C_WHITE, ALIGN_LEFT, "_");
    a->b_x = c = mk_box(a->pad, 200, 6, 50, 40, 16, C_SIDE); a->l_x = mk_text(c, 0, 9, 50, ROBOTO_MEDIUM(10), C_WHITE, ALIGN_CENTER, "X"); lv_obj_add_event_cb(c, on_leave, 0, a);
    a->b_wr = c = mk_box(a->pad, 200, 50, 50, 40, 16, C_SIDE); a->l_wr = mk_text(c, 0, 9, 50, ROBOTO_MEDIUM(10), C_WHITE, ALIGN_CENTER, "Write"); lv_obj_add_event_cb(c, on_write, 0, a);
    a->strip = mk_box(a->pad, 0, 100, SCREEN_W, STRIP, 0, C_BLACK); lv_obj_clear_flag(a->strip, FL_CLICKABLE);
    for (i = 0; i < 3u; i++) { a->chip[i] = c = mk_box(a->strip, 4 + 83 * (i32)i, 0, 82, STRIP - 2, 10, C_BLACK); a->l_chip[i] = mk_text(c, 0, 6, 82, ROBOTO_MEDIUM(10), C_WHITE, ALIGN_CENTER, ""); lv_obj_add_event_cb(c, on_chip, 0, a); }
    for (i = 0; i < 2u; i++) { a->bar[i] = mk_box(a->strip, 86 + 83 * (i32)i, 8, 1, STRIP - 18, 0, C_LINE); lv_obj_clear_flag(a->bar[i], FL_CLICKABLE); }
    a->field = mk_box(a->pad, 0, 142, SCREEN_W, 260, 0, C_BLACK); lv_obj_clear_flag(a->field, FL_GESTURE_BUBBLE); lv_obj_add_event_cb(a->field, on_keys, 0, a);      /* sliding over the keys is not "back" */
    for (i = 0; i < DOTS; i++) { i32 d = 10 - (i32)i / 2; a->dot[i] = c = mk_box(a->pad, 0, 0, d, d, d / 2, C_A); lv_obj_clear_flag(c, FL_CLICKABLE); }
    for (i = 0; i < INK; i++) { a->ink[i] = c = mk_box(a->pad, 0, 0, 8, 8, 4, C_A); lv_obj_add_flag(c, FL_HIDDEN); lv_obj_clear_flag(c, FL_CLICKABLE); }
    own_load(a); strip(a, 0, 0); dots(a, 1); home(a); a->timer = lv_timer_create(on_tick, 30, a); return a;
}
static int back(void *state) {
    Ask *a = (Ask *)state; if (!a || a->mode == HOME) return 0;
    if (a->mode == KEYS && !a->teach) { a->keep = a->len != 0; }          /* a half-typed question waits behind Ask */
    a->clear = 0; a->act = 0; a->go = 2; return 1;
}
static void destroy(void *state) {
    Ask *a = (Ask *)state; u32 t; if (!a) return;
    if (a->timer) lv_timer_del(a->timer);
    if (a->teach && a->taught) own_save(a);
    learn_rest(a); if (a->w_go) { for (t = 0; t < 4u && mem_step(a); t++) {} }       /* left at once: the first pieces still */
    app_free(a);
}
APP_EXPORT(ask, "Ask AI", 0, create, back, destroy)
