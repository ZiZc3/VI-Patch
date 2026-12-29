/* Runs the real station.c, player.c and the in-game audio code against the real game image, loaded at a random address. */
#define _GNU_SOURCE
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "gm.h"
#include "station.h"
#include "radio_cave.h"
#include "picture.h"
#include "label_cave.h"
#define SPAN 0xf000000ul
static uint8_t *img; static size_t wbytes; static unsigned writes, bad; static int attached = 1;
static struct { uint64_t a; size_t n; } al[4096]; static int nal;      /* memory the fake game owns */
static int inside(uint64_t va, size_t n) { if (va >= (uint64_t)img && va + n <= (uint64_t)img + SPAN) return 1; for (int i = 0; i < nal; i++) if (va >= al[i].a && va + n <= al[i].a + al[i].n) return 1; return 0; }
static void *own(size_t n) { static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; void *p = calloc(1, n); pthread_mutex_lock(&m); al[nal].a = (uint64_t)p; al[nal].n = n; __sync_fetch_and_add(&nal, 1); pthread_mutex_unlock(&m); return p; }
static void *game_malloc(uint64_t n) { return own(n); }
void gm_log(const char *f, ...) { va_list a; va_start(a, f); printf("  log: "); vprintf(f, a); puts(""); va_end(a); }
void gm_notify(const char *f, ...) { va_list a; va_start(a, f); printf("  NOTE: "); vprintf(f, a); puts(""); va_end(a); }
int gm_alive(void) { return attached; }
int gm_get(struct gm_game *g) { g->pid = attached ? 77 : -1; g->base = (uint64_t)img; g->gen = 1; return attached; }
int gm_rd(uint64_t va, void *b, size_t n) { if (!inside(va, n)) { bad++; return -1; } memcpy(b, (void *)va, n); return 0; }
static struct { uint32_t rva, n; } wl[4000]; static int nwl;
int gm_wr(uint64_t va, const void *b, size_t n) { if (!inside(va, n)) { bad++; printf("BAD WRITE %#lx\n", va); return -1; }
  if (va - (uint64_t)img < SPAN && nwl < 4000) { wl[nwl].rva = va - (uint64_t)img; wl[nwl++].n = n; } memcpy((void *)va, b, n); writes++; wbytes += n; return 0; }
int kernel_dynlib_handle(pid_t p, const char *s, uint32_t *h) { (void)p; (void)s; *h = 1; return 0; }
intptr_t kernel_dynlib_dlsym(pid_t p, uint32_t h, const char *s) { (void)p; (void)h; return !strcmp(s, "pthread_create") ? (intptr_t)pthread_create : (intptr_t)game_malloc; }
int player_main(void); static void *pt(void *a) { player_main(); return a; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
#define W(rva, T) (*(T *)(img + (rva)))
static uint8_t genf_calls;
static uint8_t *rows;
static uint64_t *own_obj(char *s) { al[nal].a = (uint64_t)s; al[nal++].n = 64; uint64_t *o = own(16); o[0] = (uint64_t)img + 0xa313e10; o[1] = (uint64_t)s; return o; }
/* ---- the picture: the game's own factory, texture and wheel code run; stand-ins for its heap, its render thread, its slot lookup ---- */
extern const uint8_t pic_pixels[];
static void put(uint32_t rva, void *f) { uint8_t c[12] = { 0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0 }; memcpy(c + 2, &f, 8); memcpy(img + rva, c, 12); }
static uint8_t *grc_ours, *grc_game, *raw_image, *tman; static int tex_calls, factory_fail, make_fail; static void *drawn; static uint64_t slotrow[4];
static __thread int is_game_thread; static int tex_on_game_thread;
static void *f_heap(void *h, uint64_t n) { return factory_fail && n == 0x68 ? 0 : own(n + 64); }
static void *f_heap2(void *h, void *p, uint64_t n) { return own(n + 64); }
static void *f_make(void *tm, uint8_t *tex, uint32_t use) {            /* the render thread makes the texture from the image's pixels */
  uint8_t *im = *(uint8_t **)(tex + 0x30), *plane = *(uint8_t **)(im + 0x38); usleep(50000); tex_calls++; raw_image = im; if (is_game_thread) tex_on_game_thread = 1; if (make_fail) return 0;
  grc_ours = own(0x80); *(uint64_t *)grc_ours = (uint64_t)img + 0xa2f4d40; *(uint16_t *)(grc_ours + 0x38) = *(uint32_t *)plane; *(uint16_t *)(grc_ours + 0x3a) = *(uint32_t *)(plane + 4); *(uint16_t *)(grc_ours + 0x46) = 1;
  *(uint8_t **)(grc_ours + 0x18) = *(uint8_t **)(plane + 0x18); **(uint8_t ***)(tex + 0x60) = grc_ours; *(uint32_t *)(tex + 0x40) = 2; return tex; }
static void *f_slot(uint64_t key) { static uint8_t o[4][16]; int i = key == 0x2222 ? 1 : key == 0x1111 ? 2 : -1; if (i < 0) return 0; *(uint16_t *)(o[i] + 6) = i; return o[i]; }
static void *f_imagemaker(void *tm, void *tex) { drawn = tex; return 0; }
static void *f_zero(void) { return 0; }
static void *f_any(void) { static uint8_t x[0x400]; return x; }
static uint8_t *slots;
static void *wheel_draw(uint64_t key) {                                  /* the wheel's own picture function for one key */
  static uint64_t ctx[4]; ctx[2] = (uint64_t)tman; drawn = 0; typedef double v2 __attribute__((vector_size(16)));
  ((void *(*)(void *, uint64_t, void *, int, double, v2))(img + 0x37153d0))(ctx, key, ctx, 1, 1.0, (v2){ 1, 1 }); return drawn; }
static volatile int ui_stop; static void *(*ui_lookup)(void *, uint32_t, int, void *);
static void *ui_thread(void *a) { uint64_t h[4]; is_game_thread = 1; while (!ui_stop) { ui_lookup(h, 0x12345678u, 0, 0); usleep(3000); } return a; }
static void picture_world(void) {
  static uint64_t canary = 0x1122334455667788; W(0xa346098, uint64_t *) = &canary;
  static const uint32_t vt[27] = { 0x8e50780, 0x8e50870, 0x4eb310, 0x4eb9b0, 0xd58e0, 0x11ab490, 0x8e7e6a0, 0x11a3df0, 0x8e7e6b0, 0x8e50c00, 0x38af80, 0x106c0, 0x2f4fe60, 0x11ab280, 0x228b070, 0x2dc1e80, 0x8e4fd00, 0x1abc660, 0x8e50890, 0x8e50bf0, 0x5181e80, 0x5181eb0, 0x8e51250, 0x1abc6d0, 0x8e4fda0, 0x5181f70, 0x106c0 };
  for (int i = 0; i < 27; i++) W(0xa238e40 + i * 8, uint64_t) = (uint64_t)img + vt[i];
  put(0x4f4500, f_heap); put(0x4f5840, f_heap2); put(0x14437e0, f_make); put(0x4eadc0, f_zero); put(0x1c2ce70, f_any); put(0xc17c50, f_slot); put(0x8c5b7f0, f_imagemaker);
  uint8_t *hal = own(0xa000); tman = own(0x200); W(0xaee73d0, uint8_t *) = hal; *(uint8_t **)(hal + 0x9e80) = tman; *(uint64_t *)tman = (uint64_t)img + 0xa341a98; *(uint64_t *)(tman + 0x48) = 0;
  uint8_t *fmt = own(0x20); *(uint32_t *)(fmt + 8) = 1; uint8_t **tab = own(16); tab[0] = fmt; *(uint8_t ***)(tman + 0x98) = tab; *(uint64_t *)(tman + 0xa0) = 1; *(uint8_t **)(tman + 0x78) = own(0x100);
  slots = own(0x40); W(0xe68b960, uint8_t *) = slots; grc_game = own(0x80); uint8_t *g2 = own(0x80);
  *(uint8_t **)(slots + 0x10) = grc_game; slots[0x1c] = slots[0x1e] = 1; *(uint8_t **)(slots + 0x20) = g2; slots[0x2c] = slots[0x2e] = 1; }
/* ---- the label: the game's own per-frame call, "text id set" handler, text lookup and upper-casing run; stand-ins for locks, heap, layout ---- */
static int updates, dirty, notified; static float upd_dt; static int upd_a, upd_b; static uint8_t *upd_root;
static void f_update(uint8_t *root, int a, int b, float dt) { updates++; upd_root = root; upd_a = a; upd_b = b; upd_dt = dt; }
static void *last_dirty;
static void f_dirty(void *el, uint32_t fl) { if (fl == 0x600) { dirty++; last_dirty = el; } }
static void f_notify(void *el, uint32_t id) { (void)el; (void)id; notified++; }
static void *f_new(uint64_t n) { return own(n); }
static int f_strlen(const char *c) { return strlen(c); }
static uint8_t *element(uint32_t vt, uint32_t key) { uint8_t *e = own(0x1e8); *(uint64_t *)e = (uint64_t)img + vt; *(uint32_t *)(e + 0x198) = key; *(uint32_t *)(e + 0x1a4) = 0xffffffff; e[0x1d2] = 1; return e; }
struct jobs { uint8_t *root; int n; };
static void *job_thread(void *p) { struct jobs *j = p; for (int i = 0; i < j->n; i++) { struct { uint8_t *root; float dt; uint32_t flags; } a = { j->root, 0.033f, 3 }; ((int (*)(void *))(img + 0x8c177d0))(&a); } return 0; }
static void *f_alloc(uint64_t n, int a) { (void)a; return own(n); }
static void *f_copy(void *d, const void *s, uint64_t n) { return memcpy(d, s, n); }
static int label_test(struct gm_game *g, uint64_t *ob, uint8_t *lookup_tail) {
  static const uint32_t TV[8] = { 0x8b39b20, 0x8b39b30, 0x8b39b60, 0x106c0, 0x106c0, 0x106c0, 0x106c0, 0x8b31be0 }; int bad0 = bad, ok = 1;
#define CK(x, what) do { int v_ = (x); printf("LABEL %s: %s\n", what, v_ ? "PASS" : "FAIL"); ok &= v_; } while (0)
  for (int i = 0; i < 8; i++) W(0xa313e10 + i * 8, uint64_t) = (uint64_t)img + TV[i];
  W(0xa3288d0 + 0x178, uint64_t) = (uint64_t)img + 0x51667a0;
  put(0x1040, f_zero); put(0xff0, f_zero); put(0x1b03830, f_update); put(0x1b02210, f_dirty); put(0x23a2060, f_notify); put(0x15666c0, f_new); put(0x34d720, f_zero); put(0x8ec6560, f_strlen); put(0x918ed0, f_alloc); put(0x8ec7830, f_copy);
  W(0xe687a90, uint32_t) = 0; (void)lookup_tail;
  uint8_t (*setlit)(void *, const char *) = (void *)(img + 0x23a1f50); uint8_t (*layout)(void *) = (void *)(img + 0x23a2260);
#define GAME(e, s) do { char *t_ = own(200); strcpy(t_, s); setlit(e, t_); layout(e); } while (0)      /* the game sets a text */
#define SHOWN(e) (*(char **)((e) + 0x1b0) ? *(char **)((e) + 0x1b0) : "(none)")
#define IS(e, s) !strcasecmp(SHOWN(e), s)
  /* three roots; the middle one has 300 places: 150 a removed label, 200 the wheel's label, 202 the line under it, 206 the clock, 214 the button, 290 an "OFF" of the weapons, 5 a box that is no text */
  enum { N = 300 }; uint8_t *root[3], *vt = own(0x40), **l = own(N * 8), *f = own(N); for (int i = 0; i < 8; i++) ((void **)vt)[i] = f_zero;
  uint8_t *boxvt = own(0x200), *box = own(0x400); *(uint8_t **)box = boxvt;
  for (int i = 0; i < 3; i++) { root[i] = own(0x1400); *(uint8_t **)root[i] = vt; }
  for (int i = 0; i < N; i++) l[i] = i % 7 == 3 ? 0 : element(0xa3288d0, 0); l[5] = box; for (int i = 150; i <= 290; i++) if (!l[i]) l[i] = element(0xa3288d0, 0);
  *(uint8_t ***)(root[1] + 0x1308) = l; *(uint8_t **)(root[1] + 0x1318) = f; *(uint32_t *)(root[1] + 0x1304) = *(uint32_t *)(root[1] + 0x1314) = N; f[150] = 4;
  uint8_t *gone = l[150], *mine = l[200], *under = l[202], *clock_ = l[206], *weapon = l[290], *button = l[214];
  struct { uint64_t cur; uint32_t set, off, labels, stall; } *lb = (void *)(img + LB_AT); float dt = 0.033f;
#define JOB(r) do { struct { uint8_t *root; float dt; uint32_t flags; } j_ = { r, dt, 3 }; ((int (*)(void *))(img + 0x8c177d0))(&j_); } while (0)   /* the game's own job, as seen on the console */
#define FRAME() do { for (int i_ = 0; i_ < 3; i_++) JOB(root[i_]); } while (0)
#define SONG(s) do { strcpy((char *)img + 0xe6e3e80, s); for (int i_ = 0; i_ < 3; i_++) station_tick(g, 1); } while (0)
  SONG("My Station~n~First Song~n~Someone");
  GAME(gone, "My Station~n~Old"); GAME(mine, "Worldwide FM"); GAME(under, "Off"); GAME(clock_, "00:00"); GAME(weapon, "OFF"); GAME(button, "Turn On");
  for (int i = 0; i < 20; i++) FRAME();
  CK(updates == 60 && upd_dt == dt && upd_a == 3 && upd_b == 0 && upd_root == root[2], "the game's own update still gets its arguments");
  CK(!lb->set && IS(under, "OFF") && IS(mine, "Worldwide FM"), "another station with the radio off: left alone");
  GAME(mine, "My Station~n~First Song~n~Someone"); FRAME(); FRAME();
  CK(lb->labels == 1 && IS(mine, "MY STATION") && IS(under, "OFF"), "our station with the radio off: name and OFF, no song");
  uint32_t d0 = dirty, s0 = lb->set; for (int i = 0; i < 50; i++) FRAME(); CK(dirty == (int)d0 && lb->set == s0, "nothing is written while nothing changes (off)");
  SONG("My Station~n~Zero~n~Someone"); FRAME(); CK(IS(mine, "MY STATION"), "a new song while off: still no song");
  GAME(button, "Turn Off"); GAME(under, ""); FRAME(); CK(IS(mine, "My Station~n~Zero~n~Someone"), "radio turned on: song and artist in the same frame");
  d0 = dirty; s0 = lb->set; for (int i = 0; i < 50; i++) FRAME(); CK(dirty == (int)d0 && lb->set == s0, "nothing is written while nothing changes (on)");
  SONG("My Station~n~Second Song~n~Someone"); FRAME(); CK(IS(mine, "My Station~n~Second Song~n~Someone") && lb->set == s0 + 1, "after a skip the label on screen shows the new song in the next frame"); CK(dirty == (int)d0 + 1 && last_dirty == (void *)mine, "and it is marked to be drawn again");
  { char *own_ = *(char **)(mine + 0x190), *b_ = (char *)img + 0xe6e3c00; CK(own_ < b_ || own_ >= b_ + 0x180, "the label has a copy of its own"); }
  CK((char *)ob[1] >= (char *)img + 0xe6e3c00 && (char *)ob[1] < (char *)img + 0xe6e3d80 && !strcmp((char *)ob[1], "My Station~n~Second Song~n~Someone"), "the game's text object holds the new song too");
  GAME(button, "Turn On"); GAME(under, "Off"); FRAME(); CK(IS(mine, "MY STATION") && IS(under, "OFF"), "radio turned off: the song is gone in the same frame");
  GAME(mine, "WKTT"); FRAME(); CK(IS(mine, "WKTT") && IS(under, "OFF"), "on to another station: untouched");
  GAME(button, "Turn Off"); GAME(mine, "My Station~n~First Song~n~Someone"); FRAME(); CK(IS(mine, "My Station~n~Second Song~n~Someone"), "back with an old song name: right in the same frame");
  GAME(mine, "Thrillbilly Mud Club Radio"); FRAME(); CK(IS(mine, "My Station~n~Second Song~n~Someone"), "the game's own name, copied before we were ready: ours in the same frame");
  GAME(button, "Turn On"); GAME(mine, "Thrillbilly Mud Club Radio"); FRAME(); CK(IS(mine, "MY STATION"), "and with the radio off: our name alone"); GAME(button, "Turn Off");
  GAME(mine, "Thrash Radio"); FRAME(); CK(IS(mine, "Thrash Radio"), "another station that starts alike is left alone");
  GAME(mine, "My Station 2~n~x"); FRAME(); CK(IS(mine, "My Station 2~n~x"), "a station with a longer name is not ours");
  CK(IS(weapon, "OFF") && IS(clock_, "00:00") && IS(gone, "My Station~n~Old"), "OFF elsewhere, the clock and a removed label are left alone");
  GAME(mine, "My Station~n~Second Song~n~Someone"); FRAME(); l[200] = 0; SONG("My Station~n~Third"); for (int i = 0; i < 10; i++) FRAME(); CK(!IS(mine, "My Station~n~Third"), "a label taken from the list is not touched any more");
  l[201] = mine; for (int i = 0; i < 10; i++) FRAME(); CK(IS(mine, "My Station~n~Third"), "and is found again at another place");
  { pthread_t th[3]; struct jobs j[3]; for (int i = 0; i < 3; i++) { j[i] = (struct jobs){ root[i], 30000 }; pthread_create(&th[i], 0, job_thread, &j[i]); }
    for (int i = 0; i < 40; i++) { char t[64]; sprintf(t, "My Station~n~Race %d~n~Someone", i); SONG(t); usleep(2000); }
    for (int i = 0; i < 3; i++) pthread_join(th[i], 0); FRAME(); CK(IS(mine, "My Station~n~Race 39~n~Someone") && !((uint32_t *)lb)[9], "three roots on three threads while the song changes: right at the end, lock free"); }
  { uint8_t site[8]; img[LABEL_AT + sizeof LABEL_CODE - 1] ^= 0xff; g->gen++; for (int i = 0; i < 70; i++) station_tick(g, 1);       /* started again, another version in the game */
    memcpy(site, img + TICK_SITE, 8); SONG("My Station~n~After The Swap~n~Someone"); FRAME(); FRAME();
    CK(!memcmp(img + LABEL_AT, LABEL_CODE, sizeof LABEL_CODE) && !memcmp(site, TICK_HOOK, 8) && IS(mine, "My Station~n~After The Swap~n~Someone"), "another version of the code in the game is replaced and works"); }
  *(uint32_t *)(root[1] + 0x1304) = 0; for (int i = 0; i < 700; i++) JOB(root[0]); CK(1, "an emptied root");
  { int hit = 0; for (int i = 0; i < 0x1814; i++) hit += img[0x8eca000 + i] != 0xab; CK(!hit, "ViceFX's code is untouched"); }
  CK(bad == bad0, "no bad accesses"); printf("LABEL ALL: %s\n", ok ? "PASS" : "FAIL"); return !ok; }
static int picture_test(struct gm_game *g, void *lookup, int m) {
  if (m == 5) {                                                         /* v0.4 stopped half way in this game: image made and filled, key cleared */
    uint32_t wh[2] = { 256, 256 }; uint8_t *im = ((void *(*)(int, int, uint32_t *, int, long, long))(img + 0x8e418b0))(1, 1, wh, 0, 0, 0); ++*(uint32_t *)(im + 8);
    W(PD, uint32_t) = 2; W(PD + 4, uint32_t) = 1; W(PD + 8, uint8_t *) = im; W(PD + 0x40, uint64_t) = 0x2222; *(uint64_t *)(rows + 0x20) = 0; memset(img + 0x8ec9e00, 0xaa, 300); memcpy(img + NAMES_SITE, NAMES_CAPJ, 8); memcpy(img + 0x37154b0, "\x48\x8b\x31\x48\x85\xf6\x74\x28", 8);
    picture_reset(); picture_start(g->base, W(RADIO_OBJ, uint64_t), 0xFD094486u); }
  if (m == 6) {                                                         /* the wheel is opened late (70 s), and the payload is started again while it waits */
    for (int i = 0; i < 700; i++) picture_tick(); picture_reset(); picture_start(g->base, W(RADIO_OBJ, uint64_t), 0xFD094486u); for (int i = 0; i < 700; i++) picture_tick(); }
  pthread_t t; ui_lookup = lookup; pthread_create(&t, 0, ui_thread, 0); int early = wheel_draw(0x2222) == grc_game;
  for (int i = 0; i < 90; i++) { station_tick(g, 1); usleep(10000); }
  wheel_draw(0x1111); for (int i = 0; i < 5; i++) station_tick(g, 1);        /* the wheel opens once, then again */
  ui_stop = 1; pthread_join(t, 0); void *mine = wheel_draw(0x2222), *other = wheel_draw(0x1111); int ok;
  uint64_t key = *(uint64_t *)(rows + 0x20), fin; memcpy(&fin, img + NAMES_SITE, 8);
  printf("PICTURE case %d: before: %s | our station: %s | other station: %s | row key %#lx | names jump back: %s | textures made %d, on the text thread: %s\n", m, early ? "the game's" : "WRONG",
    mine == grc_ours && mine ? "OURS" : mine == grc_game ? "the game's" : "none", other == *(void **)(slots + 0x20) ? "the game's" : "WRONG", (long)key, !memcmp(&fin, NAMES_CAPJ, 8) ? "yes" : "NO", tex_calls, tex_on_game_thread ? "YES" : "no");
  ok = early && other == *(void **)(slots + 0x20) && !memcmp(&fin, NAMES_CAPJ, 8) && !tex_on_game_thread;
  if (m == 0 || m == 5 || m == 6) {
    int px = grc_ours && !memcmp(*(uint8_t **)(grc_ours + 0x18), pic_pixels, 256 * 256 * 4); printf("  pixels as in the logo file: %s, users %u, image users %u\n", px ? "yes" : "NO", *(uint16_t *)(grc_ours + 0x46), *(uint32_t *)(raw_image + 8));
    ok = ok && mine == grc_ours && px && *(uint16_t *)(grc_ours + 0x46) == 2;
    void *none; uint8_t *keep = *(uint8_t **)(slots + 0x10); *(uint8_t **)(slots + 0x10) = 0; none = wheel_draw(0x2222); *(uint8_t **)(slots + 0x10) = keep; ok = ok && !none;       /* slot without a texture */
    picture_reset(); picture_start(g->base, W(RADIO_OBJ, uint64_t), 0xFD094486u); for (int i = 0; i < 5; i++) picture_tick();                       /* payload started again */
    int again = wheel_draw(0x2222) == grc_ours && *(uint16_t *)(grc_ours + 0x46) == 2 && tex_calls == 1; printf("  started again in the same game: %s\n", again ? "same picture, nothing made twice" : "WRONG");
    void *link = *(void **)(raw_image + 0x10); *(void **)(raw_image + 0x10) = 0; int back = wheel_draw(0x2222) == grc_game; printf("  texture dropped by the game: %s\n", back ? "the game's picture is used" : "WRONG");
    for (int i = 0; i < 60; i++) picture_tick(); *(void **)(raw_image + 0x10) = link; ok = ok && again && back && *(uint64_t *)(rows + 0x20) == 0;
  } else ok = ok && mine != grc_ours && key == 0;
  printf("PICTURE case %d: %s, bad accesses %u\n", m, ok && !bad ? "PASS" : "FAIL", bad); return !ok; }
int main(int c, char **v) {
  setvbuf(stdout, 0, _IOLBF, 0); int secs = atoi(v[1]), mode = c > 3 ? atoi(v[3]) : 0; srand(time(0));
  img = mmap((void *)(0x100000000ul + ((uint64_t)rand() << 14)), SPAN, 7, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  FILE *f = fopen("image.bin", "rb"); size_t n = fread(img, 1, SPAN, f); fclose(f);
  printf("game image %zu MB at %p\n", n >> 20, (void *)img);
  memset(img + 0x8eca000, 0xab, 0x1814);                               /* ViceFX is in the game before us: its code, read from the console */
  uint8_t stub[] = { 0xb0, 1, 0xc3 }; memcpy(img + RI_GENF, stub, 3); W(RI_VT, uint64_t) = (uint64_t)img + RI_GENF;   /* game's own decoder: "played" */
  /* 5 stations, the hidden one is number 4, wheel shows 3 */
  uint8_t *obj = own(0x1100); W(RADIO_OBJ, uint8_t *) = obj; *(uint32_t *)(obj + 0x840) = 5; *(uint32_t *)(obj + 0x964) = 3;
  uint8_t *st[5], *as[5];
  for (int i = 0; i < 5; i++) { st[i] = own(0x700); as[i] = own(0x100); ((uint8_t **)(obj + 0x40))[i] = st[i]; *(uint8_t **)(st[i] + 0x368) = as[i]; *(uint32_t *)(as[i] + 8) = 0x1000 + i; *(uint32_t *)(as[i] + 0xC) = 10 * i; *(uint16_t *)(st[i] + 8) = 0x200 + i; }
  *(uint32_t *)(as[4] + 8) = 0xFD094486u; *(uint32_t *)(as[4] + 1) = 0x30 | 0x100; *(uint32_t *)(as[4] + 0x2C) = 0x0020283C;
  rows = own(0x30); *(uint8_t **)(obj + 8) = rows; *(uint16_t *)(obj + 0x10) = 2; *(uint32_t *)rows = 0x1000; *(uint64_t *)(rows + 8) = 0x1111; *(uint32_t *)(rows + 0x18) = 0xFD094486u; *(uint64_t *)(rows + 0x20) = 0x2222;
  W(0xdbf8000, uint64_t) = (uint64_t)obj; *(uint8_t **)(obj + 0xF68) = st[4]; obj[0x1008] = 1;
  uint8_t *audg = own(0x2000), *outg = own(0x100); float *mix = own(0x400 * 8); W(0xe6d7f80, uint8_t *) = audg; W(0xdc5f198, uint8_t *) = outg; *(float **)(outg + 0x28) = mix;
  picture_world(); int pm = c > 4 ? atoi(v[4]) : 0;
  if (pm == 1) factory_fail = 1;                                        /* the game gives no image */
  if (pm == 2) make_fail = 1;                                           /* the texture is not made */
  if (pm == 3) W(0x37154b0, uint8_t) = 0xcc;                            /* the wheel code is another one: must not be run */
  if (pm == 4) *(uint64_t *)(rows + 8) = 0x2222;                        /* key shared with another station */
  if (mode == 1) W(RI_CAVE + 100, uint8_t) = 0xcc;                    /* another mod sits in our code place */
  if (mode == 2) W(RI_VT, uint64_t) = (uint64_t)img + 0x1234;         /* another mod took the wave player */
  if (mode == 3) W(0xe6e3e10, uint32_t) = 7;                          /* our data place is in use */
  pthread_t th; pthread_create(&th, 0, pt, 0); sleep(1);
  struct gm_game g; gm_get(&g);
  for (int i = 0; i < 70; i++) { station_tick(&g, c > 2 && atoi(v[2])); usleep(2000); }
  if (mode) { int touched = 0; for (int i = 0; i < nwl; i++) if (wl[i].rva != 0xe6e3e80) touched++; printf("REFUSE mode %d: slot %s, writes into the game image: %d -> %s\n", mode, W(RI_VT, uint64_t) == (uint64_t)img + RI_CAVE ? "HOOKED" : "untouched", touched, touched ? "FAIL" : "PASS"); return touched != 0; }
  printf("slot %s, flags %#x, order %u\n", W(RI_VT, uint64_t) == (uint64_t)img + RI_CAVE ? "ours" : "NOT ours", *(uint32_t *)(as[4] + 1), *(uint32_t *)(as[4] + 0xC));
  { /* the name lookup through our jump; behind it a stand-in for the game's table that knows our station */
    static char own[64] = "Thrillbilly Mud Club Radio"; uint64_t *ob = own_obj(own); uint8_t *p = img + NAMES_SITE + 8; int k = 0;
    p[k++] = 0x48; p[k++] = 0xb8; memcpy(p + k, &ob, 8); k += 8; memcpy(p + k, "\x41\x5e\x41\x5f\x5d\xc3", 6);
    void *(*lookup)(void *, uint32_t, int, void *) = (void *)(img + NAMES_SITE); uint64_t h[4] = { 0 };
    for (int i = 0; i < 3; i++) station_tick(&g, 1);
    printf("LOOKUP before the wheel asks: caught %#lx\n", W(CAP_RES, long)); void *r = lookup(h, 0x12345678u, 0, 0); printf("another key: caught %#lx (0 = left alone), answered %s\n", W(CAP_RES, long), r == ob ? "by the game" : "WRONG");
    r = lookup(h, 0xFD094486u, 0, 0); printf("LABEL first look, before the payload has seen it: \"%s\": %s\n", (char *)ob[1], strcmp((char *)ob[1], own) && strstr((char *)ob[1], "~n~") ? "PASS" : "FAIL"); usleep(300000); for (int i = 0; i < 3; i++) station_tick(&g, 1);
    printf("our key: %s, text now \"%s\", the game's own string still \"%s\"\n", r == ob ? "the game's object" : "WRONG", (char *)ob[1], own);
    uint64_t (*track)(void *) = (void *)(img + TRACK_SITE); printf("TRACK for our station: %#lx\n", (long)track(st[4]));
if (pm == 3) { for (int i = 0; i < 60; i++) station_tick(&g, 1); printf("PICTURE case 3: %s\n", W(0x37154b0, uint8_t) == 0xcc && !W(0x8ec9e00, uint64_t) && !*(uint64_t *)(rows + 0x20) ? "PASS (nothing written)" : "FAIL"); _exit(0); }
    int bad_pic = picture_test(&g, (void *)lookup, pm); if (pm) _exit(bad_pic); label_test(&g, ob, p);
  }
  uint8_t wp[0x100] = { 0 }; *(uint16_t *)(wp + 0x34) = 0x204; *(uint16_t *)(wp + 0x78) = 2; *(uint16_t *)(wp + 8) = 1; *(uint16_t *)(wp + 10) = 2;
  uint8_t other[0x100]; memcpy(other, wp, sizeof wp); *(uint16_t *)(other + 0x34) = 0x201; *(uint16_t *)(other + 8) = 5; *(uint16_t *)(other + 10) = 6;
#ifdef AWAY
  { /* the radio is heard for 2 s, then not for 50 s of game time (songs of 40 s): the name in the game follows, and coming back plays that song */
    unsigned char (*ge)(void *) = (void *)W(RI_VT, uint64_t); char n0[192], n1[192], n2[192]; uint32_t ms = 1000; long k = 0;
    for (; k < 2 * 188; k++) { *(uint32_t *)(audg + 0x1548) = k + 1; W(0xacef23c, uint32_t) = ms += 5; ge(wp); usleep(5000); }
    strcpy(n0, (char *)img + 0xe6e3e80); for (int i = 0; i < 100; i++) { W(0xacef23c, uint32_t) = ms += 500; usleep(50000); } strcpy(n1, (char *)img + 0xe6e3e80);
    for (long e = k + 3 * 188; k < e; k++) { *(uint32_t *)(audg + 0x1548) = k + 1; W(0xacef23c, uint32_t) = ms += 5; ge(wp); usleep(5000); } strcpy(n2, (char *)img + 0xe6e3e80);
    int ok = n0[0] && strcmp(n0, n1) && !strcmp(n1, n2) && !bad; printf("AWAY \"%s\" -> \"%s\" -> back \"%s\": %s\n", n0, n1, n2, ok ? "PASS" : "FAIL"); _exit(!ok); }
#endif
  FILE *o = fopen("out.f32", "wb"); double t0 = now(); unsigned w0 = writes; size_t b0 = wbytes; int foreign = 0;
  unsigned char (*gen)(void *) = (void *)W(RI_VT, uint64_t);
  for (long k = 0; k < secs * 48000l / 256; k++) {
    *(uint32_t *)(audg + 0x1548) = k + 1; W(0xacef23c, uint32_t) = 1000 + k * 256 / 48; memset(mix, 0, 0x400 * 8);
    gen(wp); gen(other); genf_calls++;
    for (int i = 0; i < 512; i++) foreign |= mix[5 * 256 + i] != 0;
    fwrite(mix + 256, 4, 512, o);
    if (!(k % 18)) station_tick(&g, c > 2 && atoi(v[2]));
    double due = t0 + (k + 1) * 256 / 48000.0 - now(); if (due > 0) usleep(due * 1e6);
  }
  fclose(o); uint32_t *s = (uint32_t *)(img + RI_ST + 0x30);
  printf("calls %u hits %u underruns %u | %.1f writes/s, %.0f KB/s | other stations touched: %s | bad accesses %u\n", s[0], s[1], s[2], (writes - w0) / (double)secs, (wbytes - b0) / 1024.0 / secs, foreign ? "YES" : "no", bad);
  printf("song text in game: %s\n", (char *)img + 0xe6e3e80); _exit(0);
}
