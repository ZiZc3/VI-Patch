/* Offsets are RVAs into the 01.002.001 eboot (base 0x400000), all live-checked on 2026-12-01:
 *   radio object [0xDCEC6C0]: +0xF68 the player's current station, +0xF98 the player's vehicle (0 on foot),
 *   byte +0x1008 radio on (VI-Patch's D3 fields), +0xF90 the radio's playing emitter (0 while it is off). On foot the player can play the radio too (station set, on 1,
 *   vehicle 0). Getting out of a car: the station goes to 0 first, then the vehicle and the on byte.
 *   Custom station: VI-Patch's clone in the free bss page 0xE7C6000.
 *   Player ped [0xDCDBCB0]; any entity object: u32 entity id at +0x9C (bits 17-21: 3 ped, 2 vehicle; low 17 bits
 *   the index). Each kind has its own component tables: u32 slots per entity, u16 component index per
 *   (index, slot), {base, stride} per slot. Peds: 0xDCECE4C / [0xDCECE58] / [0xDCECE68], transform slot 0x32
 *   (the getters at 0x11560 / 0x145D0). Vehicles: 0xDCDBC74 / [0xDCDBC80] / [0xDCDBC90] (code at 0x152), transform
 *   slot 0. A transform has its matrix rows at +0x40 and the world position at +0x70 (both checked live: the
 *   player, and a car the player sat in).
 *   Game paused: byte 0xADB71AD != 0 (found by snapshots with the pause menu open; 78 code sites test it with
 *   cmp byte [rip], 0). Its neighbour 0xADB71AC holds timer bits: 0x04 while the radio / weapon wheel slows time.
 *   Game time: u32 ms at 0xAD9857C (1000 per second, 100 under the radio wheel, stopped in the pause menu).
 *   Controller 0 held buttons: u32 0xE063660 (VI-Patch's PAD0_HELD), RAGE's pad layout (live: R2 0x2, Options
 *   0x800; VI-Patch: L3 0x200, Right 0x2000, Left 0x8000). */
#include "state.h"

#include <string.h>

#define RVA_RADIO 0xDCEC6C0u
#define RVA_CLONE 0xE7C6000u
#define RVA_PED 0xDCDBCB0u
typedef struct
{
    uint32_t slots, words, table, xform;
} World;
static const World PEDS = {0xDCECE4Cu, 0xDCECE58u, 0xDCECE68u, 0x32u};
static const World VEHICLES = {0xDCDBC74u, 0xDCDBC80u, 0xDCDBC90u, 0x00u};
#define RVA_PAUSED 0xADB71ADu
#define RVA_PAD0_HELD 0xE063660u
#define RVA_GAME_MS 0xAD9857Cu

uint32_t entity_id(const Gta *g, uint64_t obj)
{
    return obj ? gta_d(g, obj + 0x9C) : 0;
}

int entity_pos(const Gta *g, uint64_t obj, uint32_t eid, float out[3])
{
    if (!obj || !eid || entity_id(g, obj) != eid)
        return -1;
    uint32_t kind = eid & 0x3E0000;
    const World *k = kind == 0x60000 ? &PEDS : kind == 0x40000 ? &VEHICLES : NULL;
    if (!k)
        return -1;
    uint32_t slots = gta_d(g, g->base + k->slots);
    uint64_t words = gta_q(g, g->base + k->words), table = gta_q(g, g->base + k->table);
    uint16_t w = 0xFFFF;
    uint64_t st[2];
    if (!slots || slots > 1024 || !words || !table ||
        gta_read(g, words + ((uint64_t)(eid & 0x1FFFF) * slots + k->xform) * 2, &w, 2) || w == 0xFFFF ||
        gta_read(g, table + k->xform * 0x10, st, sizeof(st)) || !st[0] || !st[1] || st[1] > 0x100000)
        return -1;
    float p[3];
    if (gta_read(g, st[0] + w * st[1] + 0x70, p, sizeof(p)))
        return -1;
    for (int i = 0; i < 3; i++)
        if (!(p[i] > -100000.0f && p[i] < 100000.0f))
            return -1;
    memcpy(out, p, sizeof(p));
    return 0;
}

void state_read(const Gta *g, State *s)
{
    memset(s, 0, sizeof(*s));
    s->paused = -1;
    uint64_t obj = gta_q(g, g->base + RVA_RADIO);
    uint8_t f[0xA8];
    if (!obj || gta_read(g, obj + 0xF68, f, sizeof(f)))
        return;
    uint64_t cur, veh;
    memcpy(&cur, f, 8);
    memcpy(&veh, f + 0x30, 8);
    s->ok = 1;
    s->cur = cur;
    s->custom = cur == g->base + RVA_CLONE;
    /* +0xF90 is the radio's playing emitter, 0 while the radio is off. Getting into a car with the headphones on, the
       game moves the headphones' emitter to +0xF88 and leaves +0xF90 empty: the on byte and the station still say
       Custom, but the wheel shows the radio off until it is switched on again (live, 2026-12-02). The wheel follows
       +0xF90, so viradio does too */
    uint64_t emitter;
    memcpy(&emitter, f + 0x28, 8);
    s->on = f[0xA0] == 1 && emitter;
    s->no_emitter = f[0xA0] == 1 && !emitter;
    s->veh = veh;
    s->veh_eid = entity_id(g, veh);
    uint64_t ped = gta_q(g, g->base + RVA_PED);
    s->ped_ok = !entity_pos(g, ped, entity_id(g, ped), s->ped);
    uint8_t p[2] = {0};
    s->paused = gta_read(g, g->base + RVA_PAUSED - 1, p, 2) ? -1 : p[1] != 0;
    s->wheel = (p[0] & 0x04) != 0;
    s->pad = gta_d(g, g->base + RVA_PAD0_HELD);
    s->clock = gta_d(g, g->base + RVA_GAME_MS);
}
