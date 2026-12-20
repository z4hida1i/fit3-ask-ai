/* Sends a short text to the phone as a reply to our phone app's notification. SPDX-License-Identifier: Apache-2.0
 * The route, the firmware calls and the record layout (R390XXU0AZA3) are those of Fit3-Workbench's watch/notice.h and transport.h. */
#define LINK_PACKAGE "fit3.ask"
#define REC_SIZE 0x600u            /* what released apps allocate for one notice record */
#define REC_GROUP 0x118u
#define REC_SEQ 0x124u
#define REC_PKG 0x524u
#define REC_PKG_MAX 0x44u          /* to the end of the 0x568-byte record */
#define fw_linked()                F(0x2c0e6ef4, u32, (void))()
#define fw_notice(rec, k, i, n)    F(0x2c0ed1f8, void, (void *, u32, u32, u32, void *))(rec, 1, k, i, n)
#define fw_group(rec, o, n)        F(0x2c0eb840, u32, (void *, u32, u32, u32, u32, void *))(rec, 1, 0, 0, o, n)
#define fw_reply(seq, text, n)     F(0x2c112f58, u32, (u32, const char *, u32))(seq, text, n)
enum { LINK_SENT = 0, LINK_NO_PHONE, LINK_NO_NOTICE, LINK_NO_MEMORY };

static u32 rec_u32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
static int rec_ours(const u8 *rec) {
    static const char pkg[] = LINK_PACKAGE; u32 i;
    for (i = 0; i < sizeof pkg && i < REC_PKG_MAX; i++) if (rec[REC_PKG + i] != (u8)pkg[i]) return 0;       /* the closing zero too */
    return 1;
}
/* to the newest notification of our phone app that the band holds */
static int link_send(const char *text) {
    u8 *rec; u32 o, i, n, groups, count, key, seq = 0, found = 0, len = 0;
    if (!fw_linked()) return LINK_NO_PHONE;
    rec = (u8 *)app_malloc(REC_SIZE); if (!rec) return LINK_NO_MEMORY;
    fill8(rec, 0, REC_SIZE); n = 0; fw_group(rec, 0, &n); groups = n & 255u; if (groups > 64u) groups = 64u;     /* the firmware writes one byte */
    for (o = 0; o < groups; o++) {
        if (o) { fill8(rec, 0, REC_SIZE); n = 0; fw_group(rec, o, &n); }
        key = rec_u32(rec + REC_GROUP); count = 1;
        for (i = 0; i < count; i++) {
            fill8(rec, 0, REC_SIZE); n = 0; fw_notice(rec, key, i, &n); if (!i) { count = n & 255u; if (count > 16u) count = 16u; if (!count) break; }
            if (rec_ours(rec) && (!found || (i32)(rec_u32(rec + REC_SEQ) - seq) > 0)) { seq = rec_u32(rec + REC_SEQ); found = 1; }
        }
    }
    app_free(rec); if (!found) return LINK_NO_NOTICE;
    while (text[len]) len++;
    fw_reply(seq, text, len); return LINK_SENT;
}
