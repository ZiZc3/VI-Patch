#ifndef PICTURE_H
#define PICTURE_H
#include <stdint.h>
#include <sys/types.h>
#define PD 0xe6e3b00u                 /* the picture's words in the game's data page, 0x100 bytes; layout: src/game */
void picture_start(uint64_t base, uint64_t radio, uint32_t hash);
void picture_reset(void);             /* a new game */
void picture_tick(void);              /* every 100 ms */
int jump_put(uint64_t base, uint32_t rva, const uint8_t *from, const uint8_t *to, size_t n);
int wheel_picture(unsigned char *out, int side);      /* player.c: 1 = the user has a picture of their own */
extern const uint8_t NAMES_HOOKJ[8];
#endif
