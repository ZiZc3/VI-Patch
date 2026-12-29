/* picture.c - our own picture for the station on the wheel (256 x 256 RGBA): cover.png or cover.jpg
 * beside the music, else VI-Patch's own icon.
 * Method: VI-Patch (ri_icon, ip_tick), addresses found for 01.003.001. The game makes the image and its texture itself; we
 * only fill the pixels in between. A small piece in front of the wheel's picture code (src/game/hook.S) hands our texture
 * over for our station's key and no other. Nothing of ours goes into the game's own picture slots, so the game never frees
 * it. Any step not as expected: the station gets no picture (an empty box) and everything else stays. */
#include <stdio.h>
#include <string.h>
#include "gm.h"
#include "picture.h"
#include "radio_cave.h"
#include "picture_cave.h"
#define SIDE       256
#define VT_IMAGE   0xa238e40u          /* the raw image */
#define VT_TEX     0xa341d40u          /* the UI texture */
#define VT_GRC     0xa2f4d40u          /* the game's texture */
__asm__(".section .rodata\n.balign 16\n.globl icon128\nicon128:\n.incbin \"../../icon/custom-icon-flat.rgba\"\n.previous\n");
extern const uint8_t icon128[128 * 128 * 4];
uint8_t pic_pixels[SIDE * SIDE * 4];
static void pixels_load(void) {
    if (wheel_picture(pic_pixels, SIDE)) { gm_log("picture: your own cover"); return; }
    for (int y = 0; y < SIDE; y++) for (int x = 0; x < SIDE; x++) memcpy(pic_pixels + (y * SIDE + x) * 4, icon128 + (y / 2 * 128 + x / 2) * 4, 4);
}
const uint8_t NAMES_HOOKJ[8] = NAMES_HOOKJ_BYTES;       /* NAMES_SITE -> hook */
static const uint8_t PICK_ORIG[8] = { 0x48, 0x8b, 0x31, 0x48, 0x85, 0xf6, 0x74, 0x28 };
static const uint8_t PICK_J[8] = PICK_J_BYTES;     /* PICK_SITE -> pick */
struct pd { uint32_t req, done; uint64_t img, tm, unused, tex; };
static struct { int step, wait, tick; uint64_t base, radio, img, tex, grc, row; uint32_t hash, used; } P;

int jump_put(uint64_t base, uint32_t rva, const uint8_t *from, const uint8_t *to, size_t n) {
    uint8_t cur[8], want[8];                   /* always one whole aligned 8-byte word */
    if ((rva & 7) || gm_rd(base + rva, cur, 8)) return -1;
    if (!memcmp(cur, to, n)) return 0;
    if (memcmp(cur, from, n)) return -1;
    memcpy(want, cur, 8); memcpy(want, to, n);
    return gm_wr(base + rva, want, 8);
}
static int q(uint64_t va, uint64_t *v) { return gm_rd(va, v, 8); }
static void unhook(void) { jump_put(P.base, NAMES_SITE, NAMES_HOOKJ, NAMES_CAPJ, 8); }
/* the station's row in the wheel's table ([radio + 8], 0x18 bytes: hash, name key, picture key) */
static int row_find(uint64_t *key) {
    uint64_t tab = 0; uint16_t cnt = 0; int at = -1, shared = 0; uint64_t k[64];
    if (q(P.radio + 8, &tab) || !tab || gm_rd(P.radio + 0x10, &cnt, 2) || !cnt || cnt > 64) return -1;
    for (int i = 0; i < cnt; i++) {
        uint32_t h = 0;
        if (gm_rd(tab + i * 0x18ull, &h, 4) || q(tab + i * 0x18ull + 8, &k[i])) return -1;
        if (h == P.hash) at = i;
    }
    if (at < 0) return -1;
    for (int i = 0; i < cnt; i++) shared |= i != at && k[i] == k[at];
    P.row = tab + at * 0x18ull; *key = k[at];
    gm_log("picture row %d of %u: key %#lx%s", at, cnt, (long)k[at], shared ? ", shared with another station" : "");
    return shared && k[at] ? -1 : 0;
}
/* no picture instead of the old station's */
static void give_up(const char *why) {
    uint64_t none = 0, key = 0;
    unhook(); gm_wr(P.base + PD + 0x48, &none, 8);
    if (P.row && !q(P.row + 8, &key) && key) gm_wr(P.row + 8, &none, 8);
    gm_log("own picture off: %s. The station shows an empty box", why);
    P.step = -1;
}
/* our image still holds our texture, and that is a 256 x 256 one */
static uint64_t tex_check(void) {
    uint64_t link = 0, vt = 0, p = 0, g = 0, gvt = 0; uint16_t wh[2] = { 0 };
    if (!P.tex || q(P.img + 0x10, &link) || link != P.tex || q(P.tex, &vt) || vt != P.base + VT_TEX || q(P.tex + 0x60, &p) || !p ||
        q(p, &g) || !g || q(g, &gvt) || gvt != P.base + VT_GRC || gm_rd(g + 0x38, wh, 4) || wh[0] != SIDE || wh[1] != SIDE) {
        gm_log("texture check: link %d, class %#lx, game texture %#lx class %#lx, %u x %u", link == P.tex, (long)(vt ? vt - P.base : 0), (long)g,
               (long)(gvt ? gvt - P.base : 0), wh[0], wh[1]);
        return 0;
    }
    return g;
}
void picture_reset(void) { memset(&P, 0, sizeof P); }
static void pixels(const struct pd *d) {
    struct { uint32_t w, h; uint64_t pitch, size, data; } s = { 0 }; uint64_t at = 0, vt = 0, link = 0; uint32_t three = 3;
    P.img = d->img;
    if (!P.img || q(P.img, &vt) || vt != P.base + VT_IMAGE || q(P.img + 0x10, &link) || link || q(P.img + 0x38, &at) || !at || gm_rd(at, &s, sizeof s)) {
        give_up("the game gave no image"); return; }
    if (s.w != SIDE || s.h != SIDE || s.pitch != SIDE * 4 || s.size < sizeof pic_pixels || !s.data) {
        gm_log("image %u x %u, row %lu, size %lu", s.w, s.h, (long)s.pitch, (long)s.size); give_up("the image is not 256 x 256 RGBA"); return; }
    for (int r = 0; r < SIDE; r += 4)           /* four rows at a time, so the music's writes get in between */
        if (gm_wr(s.data + r * s.pitch, pic_pixels + r * SIDE * 4, SIDE * 16)) { give_up("the picture could not be written"); return; }
    if (jump_put(P.base, PICK_SITE, PICK_ORIG, PICK_J, 8) || gm_wr(P.base + PD, &three, 4)) { give_up("the wheel's picture code could not be changed"); return; }
    gm_log("picture filled in, its texture is made when the wheel opens");
    P.step = 2;
}
void picture_start(uint64_t base, uint64_t radio, uint32_t hash) {
    static const uint8_t zero[0x28]; uint64_t key = 0, none = 0; uint8_t site[8], code[sizeof PIC_CODE]; struct pd d; uint32_t one = 1; int hooked;
    memset(&P, 0, sizeof P); P.base = base; P.radio = radio; P.hash = hash;
    pixels_load();
    if (row_find(&key)) { give_up("the station's row is not as expected"); return; }
    if (gm_rd(base + PICK_SITE, site, 8) || (memcmp(site, PICK_ORIG, 8) && memcmp(site, PICK_J, 8))) { give_up("the wheel's picture code is not the game's own"); return; }
    hooked = !memcmp(site, PICK_J, 8);
    if (gm_rd(base + PD, &d, sizeof d) || gm_rd(base + PIC_CODE_AT, code, sizeof code)) { give_up("our words cannot be read"); return; }
    if (!key && (q(base + PD + 0x40, &key) || !key)) { give_up("the station has no picture key"); return; }     /* cleared by an earlier start */
    int same = !memcmp(code, PIC_CODE, sizeof code);
    if (!same && (hooked || gm_wr(base + PIC_CODE_AT, PIC_CODE, sizeof PIC_CODE))) { give_up("other picture code is in use: start the game again"); return; }
    if (gm_wr(base + PD + 0x40, &key, 8) || gm_wr(P.row + 8, &none, 8)) { give_up("our words cannot be written"); return; }   /* no picture until ours is ready */
    if (d.done == 3 && d.img && d.tex) { P.img = d.img; P.tex = d.tex; P.step = 3; return; }      /* made by an earlier start in this game */
    if (d.done == 1 && d.req == 3 && hooked) { P.img = d.img; P.step = 2; return; }
    if (d.done == 1 && d.img) { gm_log("the image of an earlier start is used"); pixels(&d); return; }
    if (d.req == 1 && !d.done && same) {         /* an earlier start was still waiting for the first text lookup: go on waiting */
        if (jump_put(base, NAMES_SITE, NAMES_CAPJ, NAMES_HOOKJ, 8)) { give_up("the picture code could not be started"); return; }
        P.step = 1; return; }
    if (d.req) { give_up("an earlier start stopped half way in this game"); return; }
    if (gm_wr(base + PD, zero, sizeof zero) || gm_wr(base + PD, &one, 4) || jump_put(base, NAMES_SITE, NAMES_CAPJ, NAMES_HOOKJ, 8)) {
        give_up("the picture code could not be started"); return; }
    P.step = 1;
}
static void publish(void) {
    uint64_t pinned = 0, key = 0; uint16_t rc = 0, up;
    if (!(P.grc = tex_check())) { give_up("the texture is not as expected"); return; }
    if (q(P.base + PD + 0x68, &pinned) || q(P.base + PD + 0x40, &key) || !key || gm_rd(P.grc + 0x46, &rc, 2)) { give_up("our words cannot be read"); return; }
    if (pinned != P.grc) {                       /* one more user, before any game code can see it: the game never frees it */
        up = rc + 1;
        if (!rc || gm_wr(P.grc + 0x46, &up, 2) || gm_wr(P.base + PD + 0x68, &P.grc, 8)) { give_up("the texture could not be kept"); return; }
    }
    if (gm_wr(P.base + PD + 0x48, &P.grc, 8) || jump_put(P.base, PICK_SITE, PICK_ORIG, PICK_J, 8) || gm_wr(P.row + 8, &key, 8)) { give_up("the picture could not be handed over"); return; }
    gm_log("own picture ready (users %u)", rc);
    P.step = 4; P.tick = 0;
}
void picture_tick(void) {
    struct pd d;
    if (P.step <= 0) return;
    if (P.step == 3) { publish(); return; }
    if (P.step == 4) {
        uint32_t c[4] = { 0 };                   /* asked for, ours given, refused, all pictures */
        if (++P.tick % 50 || gm_rd(P.base + PD + 0x50, c, sizeof c)) return;
        if (c[1] && !P.used) gm_log("the wheel took our picture (asked %u, given %u, refused %u, all pictures %u)", c[0], c[1], c[2], c[3]);
        P.used = c[1];
        if (tex_check() != P.grc) give_up("the game dropped our texture");
        return;
    }
    if (gm_rd(P.base + PD, &d, sizeof d)) return;
    if (P.step == 1 && d.done == 1) { unhook(); pixels(&d); }
    else if (P.step == 2 && d.done == 3) { P.tex = d.tex; P.step = 3; }
    else if (P.step == 1 && ++P.wait == 600) gm_log("still waiting for the game to look up a text, then the picture is made");
}
