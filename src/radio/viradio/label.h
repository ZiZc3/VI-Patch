/* The Custom station's text in the radio wheel (see label.c). */
#pragma once

#include "mem.h"

/* Shows text (UTF-8, "~n~" = new line) as Custom's wheel label; cheap when unchanged. 1 when it wrote new text. */
int label_set(const Gta *g, const char *text);

/* With the radio wheel open on Custom: starts making the wheel build Custom's label again, so new text shows at
   once (see label.c); label_refresh_step finishes it. 0 when started. */
int label_refresh(const Gta *g, double now);

/* Call every tick with the player's current station. */
void label_refresh_step(const Gta *g, uint64_t station, double now);

/* 1 while a refresh has the radio on this station for a moment: keep playing Custom. */
int label_refresh_hides(uint64_t station);

/* 1 while a refresh runs. */
int label_refresh_busy(void);

/* Points the label back at the game's own string (VI-Patch's "Custom"). */
void label_restore(const Gta *g);

/* Gives Custom's wheel entry the icon of an unused station (see label.c); does nothing once it has one. */
void label_icon(const Gta *g);

