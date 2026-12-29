/* gm.h - the game's process, and every read and write of its memory.
 * Reads: the system's debugger call only (a short or empty copy counts as a failure, never retried another way).
 * Writes: the debugger call, then the SDK's page walk, only while the system lists the game alive and the SDK's proc
 * is the one the system lists; every write is read back. The idea of these rules comes from FGNG (Swordpdf); no code of it is used. */
#ifndef GM_H
#define GM_H
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
struct gm_game { pid_t pid; uint64_t base; unsigned gen; };
void gm_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void gm_notify(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
int gm_find(void);                       /* 1 = GTA VI 01.003.001 runs and is attached */
int gm_get(struct gm_game *g);           /* 1 = attached */
void gm_drop(void);
int gm_alive(void);
int gm_rd(uint64_t va, void *buf, size_t n);           /* 0 = all of it read */
int gm_wr(uint64_t va, const void *buf, size_t n);     /* 0 = written and read back */
extern unsigned gm_reads, gm_read_fails, gm_wr_sys, gm_wr_raw, gm_wr_fails;
#endif
