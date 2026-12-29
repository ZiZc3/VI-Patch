#include <stdint.h>
#include <sys/types.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>
#include "gm.h"

#ifndef P_WEXIT
#define P_WEXIT 0x2000
#endif
#ifndef SZOMB
#define SZOMB 5
#endif
#define RVA_REG_STUB 0x8ec78d0u          /* 01.003.001: jmp [register slot] (tells the version) */

typedef struct { char pad[45]; char msg[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);

unsigned gm_reads, gm_read_fails, gm_wr_sys, gm_wr_raw, gm_wr_fails;
static struct gm_game G = { -1, 0, 0 };
static long long g_start = -1;
static intptr_t g_proc;
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static FILE *g_logf;

void gm_log(const char *fmt, ...) {
    static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    char b[600]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    pthread_mutex_lock(&m);
    if (!g_logf) g_logf = fopen("/data/gta-radio/payload.log", "w");
    if (g_logf) { fprintf(g_logf, "%s\n", b); fflush(g_logf); }
    pthread_mutex_unlock(&m);
    klog_printf("[gta-radio] %s\n", b);
}
void gm_notify(const char *fmt, ...) {
    notify_t n; memset(&n, 0, sizeof n);
    int k = snprintf(n.msg, sizeof n.msg, "GTA Radio: ");
    va_list ap; va_start(ap, fmt); vsnprintf(n.msg + k, 1000, fmt, ap); va_end(ap);
    gm_log("NOTE %s", n.msg);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}

/* microseconds since the epoch at which a process started; -1 when it is gone or on its way out */
static long long proc_start(pid_t pid) {
    union { struct kinfo_proc k; unsigned char room[8192]; } u;
    size_t got = sizeof u;
    if (pid < 1) return -1;
    int name[] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, (int)pid };
    memset(&u, 0, sizeof u);
    if (sysctl(name, sizeof name / sizeof *name, &u, &got, NULL, 0) != 0 || got < sizeof u.k) return -1;
    if (u.k.ki_pid != pid) return -1;
    if (u.k.ki_flag & P_WEXIT || u.k.ki_stat == SZOMB) return -1;
    return u.k.ki_start.tv_usec + 1000000ll * u.k.ki_start.tv_sec;
}
/* walks the kernel's process list to pid's entry (0 = not in it). The SDK keeps the entry it found first and never looks again */
static intptr_t listed_proc(pid_t pid) {
    intptr_t node = KERNEL_ADDRESS_ALLPROC;     /* the list head: its first word points to the first entry, as every entry's does to the next */
    for (int steps = 4096; steps > 0; steps--) {
        intptr_t next = 0; int32_t id = -1;
        if (kernel_copyout(node, &next, sizeof next) || !next) break;
        if (kernel_copyout(next + KERNEL_OFFSET_PROC_P_PID, &id, sizeof id)) break;
        if (id == pid) return next;
        node = next;
    }
    return 0;
}
static int is_gta(pid_t pid) {
    uint8_t info[0x100]; memset(info, 0, sizeof info);
    if (sceKernelGetAppInfo(pid, info)) return 0;
    for (size_t i = 0; i + 9 <= sizeof info; i++)
        if (!memcmp(info + i, "PPSA01547", 9) || !memcmp(info + i, "PPSA38500", 9)) return 1;
    return 0;
}
static pid_t find_pid(void) {
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t sz = 0; pid_t found = -1;
    if (sysctl(mib, 4, NULL, &sz, NULL, 0)) return -1;
    sz += sz / 4;
    uint8_t *buf = malloc(sz);
    if (!buf || sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
    for (uint8_t *p = buf; p + sizeof(struct kinfo_proc) <= buf + sz;) {
        const struct kinfo_proc *k = (const struct kinfo_proc *)p;
        if (k->ki_structsize <= 0) break;
        p += k->ki_structsize;
        if (k->ki_pid > 0 && !strncmp(k->ki_comm, "eboot.bin", 9) && is_gta(k->ki_pid)) { found = k->ki_pid; break; }
    }
    free(buf);
    return found;
}

/* ---- access, called with g_mx held ---- */
static int alive_now(void) { return G.pid > 0 && proc_start(G.pid) == g_start; }
static int piece_rd(uint64_t va, uint8_t *d, size_t k) {
    static const uint8_t mark[2] = { 0xa5, 0x5a };
    for (int t = 0; t < 2; t++) {               /* a copy that came short leaves the last byte as it was */
        d[k - 1] = mark[t];
        if (mdbg_copyout(G.pid, (intptr_t)va, d, k)) return -1;
        if (d[k - 1] != mark[t]) return 0;
    }
    return -1;
}
static int rd(uint64_t va, void *buf, size_t n) {
    uint8_t *d = buf;
    gm_reads++;
    if (G.pid <= 0 || va < 0x4000) { gm_read_fails++; return -1; }
    while (n) {
        size_t k = 0x1000 - (va & 0xfff); if (k > n) k = n;
        if (piece_rd(va, d, k)) { gm_read_fails++; return -1; }
        va += k; d += k; n -= k;
    }
    return 0;
}
/* what was written is there: read back into a buffer that differs in its first and last byte beforehand */
static int same(uint64_t va, const uint8_t *want, size_t len) {
    static uint8_t got[0x1000];                 /* g_mx is held */
    got[0] = want[0] ^ 0xff; got[len - 1] = want[len - 1] ^ 0xff;
    return rd(va, got, len) == 0 && memcmp(got, want, len) == 0;
}
static int wr(uint64_t va, const void *buf, size_t n) {
    const uint8_t *s = buf;
    if (G.pid <= 0 || va < 0x4000) return -1;
    while (n) {
        size_t k = 0x1000 - (va & 0xfff); if (k > n) k = n;
        if (!alive_now()) { gm_wr_fails++; return -1; }
        int said = mdbg_copyin(G.pid, s, (intptr_t)va, k), ok = !said && same(va, s, k);
        if (ok) gm_wr_sys++;
        else if (said && alive_now() && kernel_get_proc(G.pid) == g_proc) {   /* asked right before the walk */
            ok = !kernel_proc_copyin(G.pid, s, (intptr_t)va, k) && same(va, s, k);
            if (ok) gm_wr_raw++;
        }
        if (!ok) { gm_wr_fails++; return -1; }
        va += k; s += k; n -= k;
    }
    return 0;
}

int gm_rd(uint64_t va, void *b, size_t n) { pthread_mutex_lock(&g_mx); int r = rd(va, b, n); pthread_mutex_unlock(&g_mx); return r; }
int gm_wr(uint64_t va, const void *b, size_t n) { pthread_mutex_lock(&g_mx); int r = wr(va, b, n); pthread_mutex_unlock(&g_mx); return r; }
int gm_alive(void) { pthread_mutex_lock(&g_mx); int r = alive_now(); pthread_mutex_unlock(&g_mx); return r; }
int gm_get(struct gm_game *g) { pthread_mutex_lock(&g_mx); *g = G; pthread_mutex_unlock(&g_mx); return g->pid > 0; }
void gm_drop(void) { pthread_mutex_lock(&g_mx); G.pid = -1; G.base = 0; g_start = -1; g_proc = 0; pthread_mutex_unlock(&g_mx); }

int gm_find(void) {
    static pid_t refused; static long long refused_start;
    pid_t pid = find_pid();
    if (pid <= 0) return 0;
    long long st = proc_start(pid);
    if (st < 0 || (pid == refused && st == refused_start)) return 0;
    intptr_t listed = listed_proc(pid);
    if (!listed) return 0;                      /* not listed this time: ask again */
    if (kernel_get_proc(pid) != listed) {
        gm_log("pid %d: the SDK's proc is not the system's: left alone", (int)pid);
        refused = pid; refused_start = st; return 0;
    }
    intptr_t b = kernel_dynlib_mapbase_addr(pid, 0);
    if (b <= 0) return 0;
    pthread_mutex_lock(&g_mx);
    G.pid = pid; G.base = (uint64_t)b; G.gen++; g_start = st; g_proc = listed;
    uint8_t stub[2] = { 0 };
    int r = rd(G.base + RVA_REG_STUB, stub, 2);
    int ok = !r && stub[0] == 0xff && stub[1] == 0x25;
    if (!ok) { G.pid = -1; }
    pthread_mutex_unlock(&g_mx);
    static int said;
    if (!ok) { if (!(said++ % 60)) gm_log("game pid %d at %#lx: code %s, waiting", (int)pid, (long)b, r ? "not readable" : "not loaded yet or not 01.003.001"); return 0; }
    said = 0;
    gm_log("game pid %d, base %#lx, 01.003.001", (int)pid, (long)b);
    return 1;
}
