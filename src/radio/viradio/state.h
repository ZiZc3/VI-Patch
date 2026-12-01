/* What the radio needs to know about the running game (GTA VI PPSA38500 01.002.001). Read-only. */
#pragma once

#include <stdint.h>

#include "mem.h"

typedef struct
{
    int ok;            /* radio object found */
    uint64_t cur;      /* the player's radio station (car radio, or the radio on foot), 0 = none */
    int custom;        /* that station is VI-Patch's Custom station */
    int on;            /* that radio is on: its on byte is set and it has an emitter */
    int no_emitter;    /* the on byte is set but the radio has no playing emitter: the wheel shows it off */
    uint64_t veh;      /* player's vehicle object, 0 on foot */
    uint32_t veh_eid;  /* its entity id */
    int ped_ok;
    float ped[3];      /* player position */
    int paused;        /* pause menu open (-1 unknown) */
    uint32_t pad;      /* controller 0 buttons held (RAGE layout: L2 0x1, R2 0x2, L1 0x4, R1 0x8, L3 0x200,
                          Options 0x800, Right 0x2000, Left 0x8000) */
    int wheel;         /* a wheel (radio or weapon) is open: the game runs slowed down */
    uint32_t clock;    /* game time in ms: 1000 per second, 100 under a wheel, 0 in the pause menu */
} State;

void state_read(const Gta *g, State *s);

/* Position of an entity object (vehicle or ped) whose entity id is still eid. 0 = ok. */
int entity_pos(const Gta *g, uint64_t obj, uint32_t eid, float out[3]);
uint32_t entity_id(const Gta *g, uint64_t obj);
