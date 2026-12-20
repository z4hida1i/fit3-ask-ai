/* Shows the text the firmware keeps about its last crash. Only reads; saves nothing. SPDX-License-Identifier: Apache-2.0
 * The place of the text: docs/re_boot.md of Prime-Tec/fit3-modcore (Apache-2.0), seen there on a real watch. A restart keeps it, an empty battery does not. */
#include "ui.h"
#ifndef LOG_AT
#define LOG_AT ((const volatile u8 *)0x200c019c)
#endif
#define LOG_MAX 0x1fe0u
#define COLS 22u
#define LINES 13u
typedef struct { lv_obj_t *txt, *head; u32 at, next, page; u32 from[64]; char b[(COLS + 1u) * LINES + 4u]; } Crash;

static int plain(u8 c) { return c >= 32 && c < 127; }
/* one page from `at`; returns where the next one begins. Other signs than text are left out, as are empty lines */
static u32 fill(Crash *a, u32 at) {
    u32 n = 0, col = 0, line = 0;
    for (; at < LOG_MAX; at++) {
        u8 c = LOG_AT[at];
        if (c == '\n') { if (!col) continue; if (line + 1u == LINES) { at++; break; } a->b[n++] = '\n'; line++; col = 0; continue; }
        if (!plain(c)) continue;
        if (col == COLS) { if (line + 1u == LINES) break; a->b[n++] = '\n'; line++; col = 0; }
        a->b[n++] = (char)c; col++;
    }
    a->b[n] = 0; return at;
}
static void show(Crash *a) {
    char t[24]; a->next = fill(a, a->from[a->page]); putn(put(t, "Crash report "), a->page + 1u, 1);
    lv_label_set_text(a->head, t); lv_label_set_text(a->txt, a->b[0] ? a->b : a->page ? "The end." : "No crash report is kept.");
}
static void on_next(lv_event_t *e) { Crash *a = (Crash *)lv_event_get_user_data(e); if (lv_event_get_code(e) != EV_CLICKED || a->next >= LOG_MAX || a->page >= 63u || !a->b[0]) return; a->from[++a->page] = a->next; show(a); }
static void on_prev(lv_event_t *e) { Crash *a = (Crash *)lv_event_get_user_data(e); if (lv_event_get_code(e) != EV_CLICKED || !a->page) return; a->page--; show(a); }
static void *create(lv_obj_t *root) {
    Crash *a = (Crash *)app_malloc(sizeof(Crash)); if (!a) return 0;
    fill8(a, 0, sizeof *a); a->head = mk_text(root, 0, 8, SCREEN_W, ROBOTO_MEDIUM(10), C_MUTED, ALIGN_CENTER, ""); a->txt = mk_text(root, 4, 34, SCREEN_W - 4, ROBOTO_MEDIUM(10), C_WHITE, ALIGN_LEFT, "");
    mk_pill(root, 8, 344, 116, "Back", 0, on_prev, a); mk_pill(root, 132, 344, 116, "Next", 0, on_next, a); show(a); return a;
}
static int back(void *s) { return 0; }
static void destroy(void *s) { if (s) app_free(s); }
APP_EXPORT(crash, "Crash report", 0, create, back, destroy)
