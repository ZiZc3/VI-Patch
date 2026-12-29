/* station.c - puts one hidden station of GTA VI 01.003.001 on the radio wheel and lets the game's own wave player play
 * our samples for it. Method, addresses and the in-game code: VI-Patch (ZiZc3 and contributors; wheel label from
 * lowbit's viradio), its 01.003.001 port in vi-lite (MochiKernel). Rewritten for firmware 14.x: the game may be loaded
 * anywhere, all access goes through gm.c, and nothing is written over memory that is not empty or already ours. */
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include "gm.h"
#include "radio_cave.h"
#include "station.h"
#include "picture.h"
#include "picture_cave.h"
#include "label_cave.h"

#define RS_HASH   0xFD094486u
#define FX_REF    0x0020283Cu
#define SONG_STG  0xe6e3e80u
#define PED_PTR   0xdbf8000u
#define PAD_HELD  (0xdf7fcb0u + 0x30)
#define MAGIC     0x44415249u
#define BSS_LO    PD                     /* PD .. end of RI_BM: everything of ours in the game's data page */
#define BSS_N     (RI_BM + 0x80 - PD)
/* ours in the code padding: label, audio, name and picture code. The game's own code ends at 0x8ec92cc; ViceFX uses 0x8eca000..0x8ecb814 */
#define PAD_LO    LABEL_AT
#define PAD_N     (0x8eca000u - PAD_LO)

static struct {
    int state, stable, cap, tick, lock, labels;
    unsigned gen, runs;
    uint64_t base, obj, last_obj, station, asset, text_obj;
    char label[LBL_N];
    uint32_t pad_last;
    uint16_t target;
} R;
static pid_t g_pid;

static int zeros(const uint8_t *p, size_t n) { while (n--) if (*p++) return 0; return 1; }

static int station_find(uint64_t *obj, uint64_t *st, uint64_t *as) {
    uint32_t count = 0; static uint64_t list[256];
    *obj = 0;
    if (gm_rd(R.base + RADIO_OBJ, obj, 8) || !*obj || gm_rd(*obj + 0x840, &count, 4) || !count || count > 256 ||
        gm_rd(*obj + 0x40, list, 8ull * count)) return -1;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t a = 0; uint32_t h = 0;
        if (list[i] && !gm_rd(list[i] + 0x368, &a, 8) && a && !gm_rd(a + 8, &h, 4) && h == RS_HASH) { *st = list[i]; *as = a; return (int)count; }
    }
    return -1;
}
static int station_unlock(void) {
    uint32_t count = 0, wheel = 0, maxo = 0, fl = 0, ord = 0, fx = 0; static uint64_t list[256]; uint8_t one = 1;
    if (gm_rd(R.obj + 0x840, &count, 4) || gm_rd(R.obj + 0x964, &wheel, 4) || !count || count > 256 || !wheel || wheel > 64 ||
        wheel > count || gm_rd(R.obj + 0x40, list, 8ull * count)) { gm_log("station list not as expected (%u, wheel %u)", count, wheel); return -1; }
    for (uint32_t i = 0; i < wheel; i++) {
        uint64_t a = 0; uint32_t o = 0;
        if (list[i] && list[i] != R.station && !gm_rd(list[i] + 0x368, &a, 8) && a && !gm_rd(a + 0xC, &o, 4) && o > maxo && o < 1000000) maxo = o;
    }
    if (gm_rd(R.asset + 1, &fl, 4) || gm_rd(R.asset + 0xC, &ord, 4) || gm_rd(R.asset + 0x2C, &fx, 4)) return -1;
    uint32_t nfl = fl & ~0x30u, nord = ord > maxo ? ord : maxo + 1000, nofx = 0xFFFFFFFFu;
    int r = 0;
    if (nfl != fl) r |= gm_wr(R.asset + 1, &nfl, 4);
    if (nord != ord) r |= gm_wr(R.asset + 0xC, &nord, 4);
    if (fx == FX_REF) r |= gm_wr(R.asset + 0x2C, &nofx, 4);
    /* "list changed": the game clears it again at once, so its read-back may differ: not counted */
    gm_wr(R.obj + 0x978, &one, 1);
    gm_log("station on the wheel (%u stations, wheel %u, flags %08x -> %08x, order %u -> %u, rc %d)", count, wheel, fl, nfl, ord, nord, r);
    return r;
}

/* every byte we would use is empty or already ours, and every site holds the game's bytes. Reads only */
static int room_check(void) {
    static uint8_t pad[PAD_N], bss[BSS_N]; uint8_t site[8]; uint64_t slot = 0; uint32_t ver = 0;
    if (gm_rd(R.base + PAD_LO, pad, sizeof pad) || gm_rd(R.base + BSS_LO, bss, sizeof bss)) { gm_log("check: our places cannot be read"); return -1; }
    memcpy(&ver, bss + (RI_ST - BSS_LO) + 0x2C, 4);
    if (!zeros(bss, sizeof bss) && ver != MAGIC) { gm_log("check: the data place is in use by something else"); return -1; }
    if (!zeros(pad, sizeof pad) && memcmp(pad + (RI_CAVE - PAD_LO), RI_CODE, sizeof RI_CODE)) { gm_log("check: the code place is in use by another mod"); return -1; }
    if (gm_rd(R.base + RI_VT, &slot, 8) || (slot != R.base + RI_GENF && slot != R.base + RI_CAVE)) {
        gm_log("check: the wave player slot holds %#lx, expected %#lx: another mod or another version", (long)slot, (long)(R.base + RI_GENF)); return -1; }
    if (gm_rd(R.base + NAMES_SITE, site, 8) || (memcmp(site, NAMES_ORIG, 8) && memcmp(site, NAMES_CAPJ, 8) && memcmp(site, NAMES_HOOKJ, 8))) { gm_log("check: name lookup is not the game's own: no song names"); R.labels = 0; }
    if (gm_rd(R.base + TRACK_SITE, site, 8) || (memcmp(site, TRACK_ORIG, 7) && memcmp(site, TRACK_BLANKJ, 7))) { gm_log("check: track lookup is not the game's own: no song names"); R.labels = 0; }
    return 0;
}
/* our code is written once: a second start in the same game finds it there and leaves it, as the game may be running it */
static int code_put(uint32_t rva, const uint8_t *code, size_t n) {
    uint8_t cur[1024];
    if (n > sizeof cur) return -1;
    return !gm_rd(R.base + rva, cur, n) && !memcmp(cur, code, n) ? 0 : gm_wr(R.base + rva, code, n);
}
/* the state first, then the code, and last the one pointer that leads to it */
static int audio_install(void) {
    static const char *const libs[] = { "libSceLibcInternal.sprx", "libc.prx", "libSceLibcInternal.prx" };
    uint32_t h = 0, ver = 0, magic = MAGIC, target = 0xFFFFFFFFu; uint16_t id = 0xFFFF; uint64_t mal = 0, cave = R.base + RI_CAVE;
    float gain = 1.0f / 32768.0f; static const uint8_t zero[0x80];
    for (int i = 0; i < 3 && !mal && gm_alive(); i++)
        if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) {
            intptr_t m = kernel_dynlib_dlsym(g_pid, h, "malloc");
            if (m > 0) mal = (uint64_t)m;
        }
    if (gm_rd(R.station + 8, &id, 2)) return -1;
    if (id != 0xFFFF) { target = id; R.target = id; gm_log("station sound id %#x", id); }
    if (!mal) { gm_log("malloc not found in the game"); return -1; }
    gm_rd(R.base + RI_ST + 0x2C, &ver, 4);
    if (ver != magic && (gm_wr(R.base + RI_ST, zero, 0x80) || gm_wr(R.base + RI_BM, zero, 0x80) || gm_wr(R.base + RI_ST + 0x20, &gain, 4))) return -1;
    if (gm_wr(R.base + RI_ST, &mal, 8) || gm_wr(R.base + RI_ST + 0x18, &target, 4)) return -1;
    if (code_put(RI_CAVE, RI_CODE, sizeof RI_CODE)) { gm_log("the audio code could not be written"); return -1; }
    if (gm_wr(R.base + RI_ST + 0x2C, &magic, 4)) return -1;
    return gm_wr(R.base + RI_VT, &cave, 8);
}

/* ---- the station's name and the song on the wheel (only with labels=1) ----
 * The wheel takes the game's own text objects only ({vtable, char *}). In-game code (src/game/label.S, label.c) puts our text into
 * the station's object while the game looks it up, so the first look is right already, and keeps the labels on screen equal to it.
 * Here: two buffers in turn, then the pointer. */
/* The label code runs every frame. Another version of it in this game: take the UI's call away first, let running jobs end, then write.
 * The part in front of the text lookup (up to LABEL_TICK) has no such pause, so it must be the same. */
static int label_code_put(void) {
    static uint8_t cur[sizeof LABEL_CODE]; uint32_t busy = 1;
    if (gm_rd(R.base + LABEL_AT, cur, sizeof cur)) return -1;
    if (!memcmp(cur, LABEL_CODE, sizeof cur)) return 0;
    if (zeros(cur, sizeof cur)) return gm_wr(R.base + LABEL_AT, LABEL_CODE, sizeof LABEL_CODE);
    if (memcmp(cur, LABEL_CODE, LABEL_TICK) || jump_put(R.base, TICK_SITE, TICK_HOOK, TICK_ORIG, 8)) return -1;
    for (int i = 0; i < 20 && busy; i++) { usleep(100000); if (gm_rd(R.base + LB_AT + 36, &busy, 4)) return -1; }
    if (busy) return -1;
    gm_log("label code of an earlier start replaced");
    return gm_wr(R.base + LABEL_AT + LABEL_TICK, LABEL_CODE + LABEL_TICK, sizeof LABEL_CODE - LABEL_TICK);
}
static void labels_install(void) {
    static const uint8_t zero[8]; uint8_t old[5], tick[8];
    if (gm_rd(R.base + CAPC, old, sizeof old) || (!zeros(old, sizeof old) && memcmp(old, CAP_JMP, sizeof old))) {
        gm_log("song names: an older version of this payload is in the game. Start the game again for them"); return; }
    if (gm_rd(R.base + TICK_SITE, tick, 8) || (memcmp(tick, TICK_ORIG, 8) && memcmp(tick, TICK_HOOK, 8))) {
        gm_log("song names not installed: the UI code is not the game's own"); return; }
    jump_put(R.base, NAMES_SITE, NAMES_HOOKJ, NAMES_CAPJ, 8);      /* an earlier start may have left the picture's step in front */
    if (gm_wr(R.base + CAP_RES, zero, 8) || gm_wr(R.base + BLANK_ST, &R.station, 8) || label_code_put() ||
        code_put(CAPC, CAP_JMP, sizeof CAP_JMP) || code_put(BLANKC, BLANK_CODE, sizeof BLANK_CODE) ||
        jump_put(R.base, NAMES_SITE, NAMES_ORIG, NAMES_CAPJ, 8) || jump_put(R.base, TRACK_SITE, TRACK_ORIG, TRACK_BLANKJ, 7) ||
        jump_put(R.base, TICK_SITE, TICK_ORIG, TICK_HOOK, 8)) {
        gm_log("song names not installed: the station keeps its own name"); return; }
    R.cap = 1;
    gm_log("song names installed");
}
static void label_tick(void) {
    struct { uint64_t cur; uint32_t set, off, labels, stall; uint64_t scan; uint32_t pos, busy; } lb; uint64_t a = R.base + LBL_A, b = R.base + LBL_B, buf, obj = 0; char song[LBL_N] = { 0 };
    if (!R.cap || gm_rd(R.base + LB_AT, &lb, sizeof lb)) return;
    if (!R.text_obj && !gm_rd(R.base + CAP_RES, &obj, 8) && obj) { R.text_obj = obj; gm_log("the wheel asked for the station's name"); }
    if (R.cap < 100 && R.label[0] && ++R.cap == 100 && !lb.scan && !lb.pos && !lb.stall && !lb.labels) gm_log("the label code is not being run by the game: labels will be late");
    if (lb.set + lb.off + lb.labels != R.runs) { R.runs = lb.set + lb.off + lb.labels; gm_log("labels on screen: %u found, %u times brought up to date, radio off %u times", lb.labels, lb.set, lb.off); }
    if (gm_rd(R.base + SONG_STG, song, sizeof song - 1) || !song[0] || !strcmp(song, R.label)) return;
    size_t n = strlen(song) + 1; buf = lb.cur == a ? b : a;
    if (gm_wr(buf, song, n) || gm_wr(R.base + LB_AT, &buf, 8)) { gm_log("the name could not be written"); return; }
    if (lb.cur) gm_wr(lb.cur, song, n);         /* a view that still holds the other buffer shows the new song too */
    strcpy(R.label, song);
    gm_log("name now: %s", song);
}
static void player_cmd(const char *c) {
    int s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a; memset(&a, 0, sizeof a);
    if (s < 0) return;
    a.sin_family = AF_INET; a.sin_port = htons(9112); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(s, c, strlen(c), 0, (struct sockaddr *)&a, sizeof a);
    close(s);
}
/* while our station plays: the wheel open (D-pad Left held) + R2 / L2, or L3 + D-pad Right / Left */
void station_buttons(void) {
    uint32_t h = 0; uint8_t on = 0; uint64_t cur = 0;
    if (R.state != 1 || gm_rd(R.base + PAD_HELD, &h, 4)) return;
    uint32_t was = R.pad_last; R.pad_last = h;
    if (R.lock) R.lock--;
    if (R.lock || h == was || gm_rd(R.obj + 0xF68, &cur, 8) || cur != R.station || gm_rd(R.obj + 0x1008, &on, 1) || on != 1) return;
    int l3 = h & 0x200, wheel = !l3 && (h & 0x8000);
    int next = l3 ? (h & 0x2000) && (was & 0x2200) != 0x2200 : wheel && (h & 2) && !(was & 2);
    int prev = l3 ? (h & 0x8000) && (was & 0x8200) != 0x8200 : wheel && (h & 1) && !(was & 1);
    if (next || prev) { player_cmd(next ? "next" : "prev"); R.lock = 8; gm_log("%s song", next ? "next" : "previous"); }
}

/* every 100 ms with the game attached */
void station_tick(const struct gm_game *g, int labels) {
    uint64_t obj = 0, st = 0, as = 0, ped = 0;
    if (R.gen != g->gen) { memset(&R, 0, sizeof R); picture_reset(); R.gen = g->gen; R.base = g->base; R.target = 0xFFFF; R.labels = labels; g_pid = g->pid; }
    R.tick++;
    if (R.state < 0) return;
    if (R.state == 0) {                         /* a loaded save, and the radio list the same for 5 s */
        if (R.tick % 10) return;
        int n = station_find(&obj, &st, &as);
        gm_rd(R.base + PED_PTR, &ped, 8);
        R.stable = n > 0 && ped && obj == R.last_obj ? R.stable + 1 : 0;
        R.last_obj = obj;
        if (R.stable < 5) return;
        R.obj = obj; R.station = st; R.asset = as;
        if (room_check() || audio_install() || station_unlock()) { R.state = -1; gm_notify("could not be set up in this game (payload.log says why). Nothing else was changed."); return; }
        if (R.labels) { labels_install(); if (R.cap) picture_start(R.base, R.obj, RS_HASH); }
        R.state = 1;
        player_cmd("resume");
        gm_notify("ready. It is the last station on the wheel.");
        return;
    }
    label_tick();
    picture_tick();
    if (R.tick % 5) return;
    uint32_t fl = 0, ver = 0; uint16_t id = 0xFFFF;
    if (station_find(&obj, &st, &as) > 0 && (obj != R.obj || st != R.station || (!gm_rd(as + 1, &fl, 4) && (fl & 0x30)))) {
        R.obj = obj; R.station = st; R.asset = as;
        gm_log("the game rebuilt its radio list: the station again");
        station_unlock();
        if (R.cap) gm_wr(R.base + BLANK_ST, &R.station, 8);
    }
    if (!gm_rd(R.base + RI_ST + 0x2C, &ver, 4) && ver != MAGIC) {
        gm_log("the game cleared our data: the radio stops for this game"); R.state = -1; return; }
    if (!gm_rd(R.station + 8, &id, 2) && id != 0xFFFF && id != R.target) {
        uint32_t v = id;
        if (!gm_wr(R.base + RI_ST + 0x18, &v, 4)) { R.target = id; gm_log("station sound id %#x", id); }
    }
}
