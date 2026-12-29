/* Runs in the game, inside its job that updates one UI root (0x8c177d0, one job per root and frame, the root locked by it; several roots
 * at the same time on different threads, so our own state has a lock), before the update. The wheel copies the station's name into its label once and
 * never looks again, so the live labels that show our station are kept equal to our current text here, with the game's own calls.
 * While the radio is off (the wheel's button, 14 places after the label, says "Turn On") the label is the station's name alone, as for
 * the game's own stations; the game's "OFF" line under it is left as it is.
 * Labels are found by going through a root's elements, 512 a time; a found one is remembered with its place in the root's list and
 * used only while that place still holds it. */
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
#define HID __attribute__((visibility("hidden")))
struct slot { u64 root, el; u32 at, off; u64 pad; };
struct lb { u64 cur; u32 set, off, labels, stall; u64 scan; u32 pos, busy; struct slot s[2]; };
extern struct lb LB HID;
extern u8 SETLIT(u64 el, const char *s) HID; extern u8 LAYOUT(u64 el) HID; extern void DIRTY(u64 el, u32 f) HID;
extern void CHANGED(u64 el, u32 prop) HID; extern void ONPROP(u64 el, const u32 *prop) HID;
#define P64(a) (*(volatile u64 *)(a))
#define P32(a) (*(volatile u32 *)(a))
#define P8(a) (*(volatile u8 *)(a))
static u64 text_at(u64 root, u32 k) {                           /* the live text element at place k, or 0 */
    if (k >= P32(root + 0x1304) || k >= P32(root + 0x1314) || P8(P64(root + 0x1318) + k) & 4) return 0;
    u64 el = P64(P64(root + 0x1308) + 8ull * k);
    return el && P64(P64(el) + 0x178) == (u64)ONPROP && P8(el + 0x1dc) <= 1 ? el : 0;
}
static int ours(const char *s) {                                /* the station's name, alone or with any song */
    const char *c = (const char *)LB.cur;
    if (!s) return 0;
    if (s[0] == 'T' && s[1] == 'h' && s[2] == 'r' && s[3] == 'i' && s[4] == 'l' && s[5] == 'l' && s[6] == 'b') return 1;   /* the game's own
                                                                   name for it (Thrillbilly...), copied before our code was in the game */
    while (*c && *c != '~') if (*s++ != *c++) return 0;
    return !*s || *s == '~';
}
static int same(const char *a, const char *b) { while (*a == *b) { if (!*a) return 1; a++; b++; } return 0; }
static int turn_on(u64 el) {                                    /* shows "TURN ON", in any case */
    u64 s = P64(el + 0x1b0);
    if (!s) return 0;
    for (u32 i = 0; i < 4; i++) if ((P8(s + i) | 0x20) != (u8)(0x6e727574u >> 8 * i)) return 0;       /* "turn" */
    return P8(s + 4) == ' ' && (P8(s + 5) | 0x20) == 'o' && (P8(s + 6) | 0x20) == 'n' && !P8(s + 7);
}
static void put(u64 el, const char *s) {
    if (!SETLIT(el, s)) return;
    LAYOUT(el);                                                 /* makes the text that is drawn (capitals); says 1 if it had to: draw again
                                                                   in both cases, as the game's own setter 0x50c67f0 does */
    DIRTY(el, 0x600); CHANGED(el, 0x6844ca32u);
}
static void label(struct slot *t, u64 el) {
    const char *now = (const char *)P64(el + 0x190), *c = (const char *)LB.cur; char name[64]; u32 n = 0, off = 0;
    if (!ours(now)) return;
    for (u32 k = t->at + 1; k < t->at + 25 && !off; k++) { u64 e = text_at(t->root, k); off = e && turn_on(e); }
    if (off) { for (; c[n] && c[n] != '~' && n < 63; n++) name[n] = c[n]; name[n] = 0; c = name; }
    if (off != t->off) { t->off = off; LB.off += off; }
    if (!same(now, c)) { put(el, c); LB.set++; }
}
static void work(u64 root) {
    for (int i = 0; i < 2; i++) {
        struct slot *t = &LB.s[i]; u64 el;
        if (t->root != root) continue;
        el = text_at(root, t->at);
        if (el && el == t->el) label(t, el); else t->root = 0;
    }
    if (LB.scan != root) {                                      /* one root after the other; a root that is gone is given up */
        if (LB.scan && ++LB.stall < 600) return;
        LB.scan = root; LB.pos = 0;
    }
    LB.stall = 0;
    for (int n = 0; n < 512; n++, LB.pos++) {
        if (LB.pos >= P32(root + 0x1304)) { LB.scan = 0; return; }
        u64 el = text_at(root, LB.pos);
        if (!el || !ours((const char *)P64(el + 0x190))) continue;
        struct slot *t = &LB.s[0];
        if (LB.s[0].root == root && LB.s[0].el == el) continue;
        if (LB.s[1].root == root && LB.s[1].el == el) continue;
        if (t->root) t = &LB.s[1];
        t->root = root; t->el = el; t->at = LB.pos; t->off = 0; LB.labels++;
        label(t, el);
    }
}
HID void refresh(u64 root) {
    if (!LB.cur) return;
    for (int n = 0; __atomic_exchange_n(&LB.busy, 1, __ATOMIC_ACQUIRE); n++) {
        if (n > 4000) return;                                   /* another root is at it: next frame */
        __builtin_ia32_pause();
    }
    work(root);
    __atomic_store_n(&LB.busy, 0, __ATOMIC_RELEASE);
}
