/* Finding GTA VI and reading its memory through the kernel's direct map (never mdbg: an mdbg read of an
 * unmapped address can hang for good, and heap pointers here can go stale at any time). */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define GTA_VERSION "01.002.001"

typedef struct
{
    pid_t pid;
    uint64_t base, size;  /* eboot mapping */
    char title[10];
    char version[32];
    uint64_t dmap, cr3;   /* page walk */
} Gta;

/* 0 when GTA VI runs; fills everything above. */
int gta_attach(Gta *g);

/* 1 while the attached process is still GTA VI. */
int gta_alive(const Gta *g);

/* Page walk + direct map copy. -1 when any page is not mapped. */
int gta_read(const Gta *g, uint64_t va, void *out, size_t len);

/* Same walk, writing (also into execute-only pages). -1 when any page is not mapped. */
int gta_write(const Gta *g, uint64_t va, const void *data, size_t len);

uint64_t gta_q(const Gta *g, uint64_t va);  /* 0 on failure */
uint32_t gta_d(const Gta *g, uint64_t va);  /* 0 on failure */
