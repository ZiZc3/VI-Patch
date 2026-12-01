#include "mem.h"

#include <ps5/kernel.h>

#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/user.h>

typedef struct
{
    uint32_t app_id;
    uint64_t unknown1;
    char title_id[10];
    uint32_t apptype;
    char unknown2[0x36];
} AppInfo;
extern int sceKernelGetAppInfo(pid_t, AppInfo *);
extern int sceShellCoreUtilGetAppLaunchedParamString(uint32_t, const char *, char *, size_t);

/* SDK-private dynlib module record (same layout as ps-patch-system's dynlib.h). */
typedef struct
{
    uintptr_t next, path, unknown0[2];
    unsigned refcount;
    uintptr_t handle;
    uintptr_t mapbase, mapsize, textsize, database, datasize, unknown1, unknown1size;
    uintptr_t entry, unknown2, vaddrbase;
} Module;

/* The first module in the process's dynlib list without a handle is the eboot (gta6weather's game.c). */
static int main_module(pid_t pid, Module *out)
{
    uintptr_t proc = kernel_get_proc(pid), node = 0;
    if (!proc || kernel_copyout(proc + 0x3e8, &node, sizeof(node)))
        return -1;
    for (unsigned i = 0; i < 512 && node; i++)
    {
        if (kernel_copyout(node, &node, sizeof(node)) || !node || kernel_copyout(node, out, sizeof(*out)))
            return -1;
        if (!out->handle)
            return 0;
    }
    return -1;
}

static int is_gta(const char *id)
{
    return !strncmp(id, "PPSA38500", 9) || !strncmp(id, "PPSA01547", 9) || !strncmp(id, "PPSA29660", 9);
}

static int paging(Gta *g)
{
    uintptr_t proc = kernel_get_proc(g->pid);
    uint64_t vm = 0, p[2];
    if (!proc || kernel_copyout(proc + KERNEL_OFFSET_PROC_P_VMSPACE, &vm, sizeof(vm)) || !vm ||
        kernel_copyout(vm + KERNEL_OFFSET_VMSPACE_VM_PMAP + 0x20, p, sizeof(p)) || !p[1] || p[0] <= p[1])
        return -1;
    g->dmap = p[0] - p[1];
    g->cr3 = p[1];
    return 0;
}

int gta_attach(Gta *g)
{
    int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t n = 0;
    if (sysctl(mib, 4, NULL, &n, NULL, 0) || !n)
        return -1;
    n += n / 4;
    unsigned char *data = malloc(n);
    if (!data || sysctl(mib, 4, data, &n, NULL, 0))
    {
        free(data);
        return -1;
    }
    int r = -1;
    for (size_t at = 0; at + sizeof(struct kinfo_proc) <= n;)
    {
        struct kinfo_proc *k = (void *)(data + at);
        if (k->ki_structsize < (int)sizeof(*k) || at + (size_t)k->ki_structsize > n)
            break;
        AppInfo app = {0};
        Module m;
        if (!strcmp(k->ki_comm, "eboot.bin") && !sceKernelGetAppInfo(k->ki_pid, &app) && is_gta(app.title_id) &&
            !main_module(k->ki_pid, &m) && m.mapbase)
        {
            memset(g, 0, sizeof(*g));
            g->pid = k->ki_pid;
            g->base = m.mapbase;
            g->size = m.mapsize;
            memcpy(g->title, app.title_id, 9);
            if (sceShellCoreUtilGetAppLaunchedParamString(app.app_id, "CONTENT_VERSION", g->version, sizeof(g->version)))
                strcpy(g->version, "?");
            r = paging(g);
            break;
        }
        at += (size_t)k->ki_structsize;
    }
    free(data);
    return r;
}

int gta_alive(const Gta *g)
{
    AppInfo app = {0};
    return g->pid > 0 && !sceKernelGetAppInfo(g->pid, &app) && is_gta(app.title_id);
}

static int walk(const Gta *g, uint64_t va, void *buf, size_t len, int write)
{
    unsigned char *p = buf;
    while (len)
    {
        uint64_t table = g->cr3, phys = 0, limit = 0;
        for (int shift = 39; shift >= 12; shift -= 9)
        {
            uint64_t e = 0;
            table &= 0x000ffffffffff000ULL;
            if (kernel_copyout(g->dmap + table + ((va >> shift) & 511) * 8, &e, sizeof(e)) || !(e & 1))
                return -1;
            if ((e & 0x80) || shift == 12)
            {
                uint64_t mask = (1ULL << shift) - 1;
                phys = (e & (((1ULL << 52) - 1) & ~mask)) | (va & mask);
                limit = (phys | mask) + 1;
                break;
            }
            table = e;
        }
        size_t n = limit - phys < len ? (size_t)(limit - phys) : len;
        if (!n || (write ? kernel_copyin(p, g->dmap + phys, n) : kernel_copyout(g->dmap + phys, p, n)))
            return -1;
        va += n;
        p += n;
        len -= n;
    }
    return 0;
}

int gta_read(const Gta *g, uint64_t va, void *out, size_t len)
{
    return walk(g, va, out, len, 0);
}

int gta_write(const Gta *g, uint64_t va, const void *data, size_t len)
{
    return walk(g, va, (void *)data, len, 1);
}

uint64_t gta_q(const Gta *g, uint64_t va)
{
    uint64_t v = 0;
    return gta_read(g, va, &v, 8) ? 0 : v;
}

uint32_t gta_d(const Gta *g, uint64_t va)
{
    uint32_t v = 0;
    return gta_read(g, va, &v, 4) ? 0 : v;
}
