#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64; typedef unsigned long uptr;
#define NCAT 7
#define NSCAN 5
#define MAXI 32
typedef struct {
  u32 magic; u32 version; u32 cat[NCAT];
  u32 n[NCAT]; u32 nout; u32 items[NSCAN][MAXI]; u32 orig[NCAT]; u32 touched[NCAT]; u32 seen[NCAT]; u32 pend[NCAT];
  u32 scanned, phase, h, ticks, fail, tt, status, lastn;
  u64 tok; uptr slot; u64 lastped;
  u32 fb, busy, settle, frames, verify, age, wait;
  u8  z[16];
  u64 oh[2]; u32 oseen; u32 pad_; u32 dkey, dcount, dmodel, dpick; u64 keys[NSCAN][MAXI]; u64 mh[9][2]; u32 lk, lwait;
} BS_t;
int main(){ printf("dkey %zx mh %zx lk %zx\n",offsetof(BS_t,dkey),offsetof(BS_t,mh),offsetof(BS_t,lk)); printf("n %zx scanned %zx phase %zx fail %zx status %zx size %zx\n",offsetof(BS_t,n),offsetof(BS_t,scanned),offsetof(BS_t,phase),offsetof(BS_t,fail),offsetof(BS_t,status),sizeof(BS_t)); }
