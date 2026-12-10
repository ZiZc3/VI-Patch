#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <stdint.h>
#include "breast.c"      /* the real engine, same absolute addresses */

static void mapat(uptr a, uptr n){ void* p=mmap((void*)(a&~0xfffUL),(n+0xfff+(a&0xfff))&~0xfffUL,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED,-1,0); if(p==MAP_FAILED){ perror("mmap"); printf("at %lx\n",a); exit(1);} }
static void stub(uptr at, void* fn){ u8* p=(u8*)at; p[0]=0x48;p[1]=0xb8; *(u64*)(p+2)=(u64)fn; p[10]=0xff;p[11]=0xe0; }   /* movabs rax,fn; jmp rax */

/* ---- mock game ---- */
#define NITEMS 130
static u32 item_hash[NITEMS], item_cat[NITEMS];
static u32 lookup_cat(u32 item){ for(int i=0;i<NITEMS;i++) if(item_hash[i]==item) return item_cat[i]; return 0; }
static u8 defbuf[0x40];
static uptr mock_lookup(uptr reg,u32 item){ (void)reg; u32 c=lookup_cat(item); if(!c && item!=0) { /* unknown item: still a definition w/ cat 0 */ } *(u32*)(defbuf+0x18)=c; return c||item? (uptr)defbuf:0; }
static u32 look[64][2]; static int nlook;      /* the ped's current look: {item, variant} */
static u32 applied[64][2]; static int napplied; static int applies;
static int ready_after=3, ready_cnt;
static int oapplies, ocreates; static u32 last_req; static u32 cloth_g[3];
static u32 cur_h=0x10003;
static void fill_slot(void){ u8* sl=(u8*)APP_SLOTS+(uptr)(cur_h&0xffff)*0x80; *(u32*)(sl+0x4c)=nlook; *(u64*)(sl+0x50)=(u64)(uptr)look; }
static void set_ret(Ctx* c,u64 v){ ((u64*)c->result)[0]=v; }
static void n_player(Ctx* c){ ((u64*)c->result)[0]=1; ((u64*)c->result)[1]=2; }
static void n_alloc(Ctx* c){ set_ret(c,cur_h); }
static void n_fill(Ctx* c){ (void)c; fill_slot(); set_ret(c,1); }
static void n_remove(Ctx* c){ u32 it=(u32)c->args[1]; int j=0; for(int i=0;i<nlook;i++) if(look[i][0]!=it){ look[j][0]=look[i][0]; look[j][1]=look[i][1]; j++; } nlook=j; fill_slot(); set_ret(c,1); }
static void n_set(Ctx* c){ u64 v=c->args[1]; look[nlook][0]=(u32)v; look[nlook][1]=(u32)(v>>32); nlook++; fill_slot(); set_ret(c,1); }
static void n_ready(Ctx* c){ set_ret(c, ++ready_cnt>=ready_after); }
static void n_apply(Ctx* c){ if(c->args[2]==0xABCD0001ULL){ oapplies++; nlook=0; for(int i=0;i<3;i++){ look[nlook][0]=cloth_g[i]; look[nlook][1]=0x44e21c90; nlook++; } u32 ok=(last_req-0x9000u)/7+1; look[nlook][0]=0x6100+ok; look[nlook][1]=0x1234; nlook++; look[nlook][0]=0x6200+ok; look[nlook][1]=0x44e21c90; nlook++; set_ret(c,1); return; } memcpy(applied,look,sizeof look); napplied=nlook; applies++; set_ret(c,1); }
static void n_freeh(Ctx* c){ set_ret(c,1); }
static int mock_valid(void* s){ (void)s; return 1; }
typedef struct { u64 id; u32 gen; u32 pad; } OHm;
static u64 last_app; static OHm mock_create(u64 app,u32 req){ last_app=app; last_req=req; ocreates++; OHm h={0xABCD0001ULL,5,0}; return h; }
static void mock_start(void* slot,int t,void* z,Args64 a){ (void)z;(void)a; ready_cnt=0; if(t==6){ *(u64*)slot=0x1122334455667788ULL; *(u32*)((u8*)slot+8)=0x77; } }

static void mock_release(void* s){ (void)s; }
static u8 entobj[0x40], defp[0x80], luciadef[0x80];
static u64 mock_efh(const u64* id){ *(u64*)(entobj+0x20)=(u64)defp; *(u64*)(defp+0x60)=0xA99ULL; return (id[0]|id[1]) ? (u64)entobj : 0; }
static u64 mock_isped(u64 ped,u32 h){ (void)ped; return h==0x94821659u; }
static u8 pedobj[0x100]; static u64 vtab[8];
int main(void){
    /* memory pages the engine touches */
    uptr pages[][2]={ {0x401000,0x100},{0x0e0dbcb0,8},{0x0e0ece80,0x40},{0x0eab6fe8,8},{0x0e95fb08,0x40},{0x0b506570,0x80*16},{0x0ebc7d5c,0x20},{0x0ec06000,0x2000},{0x2ec0000,0x10},{0xb50c730,0x10},{0x707c000,0x400},{0x6fa0000,0x20000},{0x82d000,0x1000},{0xacc000,0x1000},{0x6038000,0x1000},{0x1d07000,0x1000},{0x2eee000,0x1000},{0x2d00000,0x10} };
    for(unsigned i=0;i<sizeof pages/sizeof pages[0];i++) mapat(pages[i][0],pages[i][1]);
    /* lock functions: ret */
    *(u8*)0x401050=0xc3; *(u8*)0x401000=0xc3;
    stub(0x707c1d0,n_player); stub(0x6faefa0,n_alloc); stub(0x6fb2990,n_fill); stub(0x6fb1940,n_remove); stub(0x6faf1d0,n_set);
    stub(0x6fadd30,n_ready); stub(0x6facbf0,n_apply); stub(0x6faeea0,n_freeh);
    stub(0x2ec0430,mock_create); stub(0x82deb0,mock_lookup); stub(0xaccc70,mock_efh); stub(0x60383b0,mock_valid); stub(0x1d07e80,mock_start); stub(0x2eee7d0,mock_release);
    /* ped */
    vtab[2]=(u64)mock_isped; *(u64*)pedobj=(u64)vtab; *(u64*)0x0e0dbcb0=(u64)pedobj;
    static u64 poolobj[8]; static u32 refsarr[64];
    *(u64*)0x0e0ece80=(u64)poolobj; poolobj[0]=(u64)pedobj; *(u32*)((u8*)poolobj+8)=0x100; poolobj[4]=(u64)refsarr;
    /* wardrobe pool: NITEMS items over the 4 categories + 2 other categories, spread over buckets, shuffled keys */
    u32 cats[8]={0x1f4b44fb,0xe6ddd8d7,0xe740422f,0xe52a2d00,0x7bea1930,0x11111111,0x22222222,0x864b03ae};
    int per[8]={9,7,11,5,8,20,19,20};
    int k=0; for(int c=0;c<8;c++) for(int i=0;i<per[c];i++){ item_cat[k]=cats[c]; item_hash[k]=0x5000000u+c*0x1000+ (u32)((i*2654435761u)%0x800); k++; }
    int nb=10; u8* buckets=calloc(nb,0xd0); u8* records=calloc(NITEMS,0x58);
    int bi=0,slot=0; for(int i=0;i<NITEMS;i++){ int idx=(i*37)%NITEMS; /* scatter */
        *(u32*)(records+(uptr)idx*0x58+0x18)=item_cat[i];
        if(item_cat[i]==0x864b03ae){ static u8 pF[0x18],pM[0x18]; static u32 tF[1]={0x6d155a1b},tM[1]={0x1c2b2213}; *(u32*)pF=0x3a57a0fc; *(u32*)(pF+0xc)=1; *(u64*)(pF+0x10)=(u64)tF; *(u32*)pM=0x3a57a0fc; *(u32*)(pM+0xc)=1; *(u64*)(pM+0x10)=(u64)tM;
            *(u64*)(records+(uptr)idx*0x58+0x30)=(u64)((i&1)?pM:pF); *(u16*)(records+(uptr)idx*0x58+0x38)=1; }
        u8* bk=buckets+(uptr)bi*0xd0; bk[slot]=0; u8* e=bk+0x10+slot*12; *(u32*)e=item_hash[i]; *(u32*)(e+4)=(u32)idx;
        if(++slot==16){ slot=0; bi++; } }
    for(int b=0;b<nb;b++) for(int s2=0;s2<16;s2++){ u8* bk=buckets+(uptr)b*0xd0; if(!(b*16+s2<NITEMS)) bk[s2]=0x80; }
    *(u64*)W_RECORDS=(u64)records; *(u32*)W_BCOUNT=nb; *(u64*)W_BUCKETS=(u64)buckets;
    /* idx scatter: need the (idx) mapping unique: i*37 mod 90 is unique since gcd(37,90)=1 */
    /* start look: clothes + one item of each body category (the 'orig') */
    nlook=0; u32 cloth[3]={0x7000001,0x7000002,0x7000003}; for(int i=0;i<3;i++){ look[nlook][0]=cloth[i]; look[nlook][1]=0x44e21c90; nlook++; item_hash[k]=cloth[i]; item_cat[k]=0x33333333; k++; }
    for(int o=1;o<=9;o++){ item_hash[k]=0x6100+o; item_cat[k]=0x864b03ae; k++; item_hash[k]=0x6200+o; item_cat[k]=0x83bc550a; k++; }
    /* NITEMS covers k above up to 93 entries in lookup table only; fix array size */
    for(int i=0;i<3;i++) cloth_g[i]=cloth[i];
    { static u8 tbl[0x20], ent[16*24]; static u8 items[9*32]; *(u32*)defp=0; *(u32*)(defp+0x68)=0xA5A5A5A5u; *(u32*)(luciadef+0x68)=0x11112222u;
      *(u64*)(pedobj+0x20)=(u64)luciadef;      /* LOCAL_PED still says Lucia (key not in the table), the PLAYER_PED_ID entity is Mandy */
      for(int i=0;i<9;i++) *(u32*)(items+i*32)=0x9000u+i*7;
      *(u32*)tbl=16; *(u64*)(tbl+8)=(u64)ent; *(u64*)0xb50c730=(u64)tbl;
      u32 h=0xD7C0CDFFu; u8* e=ent+(h&15)*24; *(u32*)e=h; *(u32*)(e+12)=9; *(u64*)(e+16)=(u64)items; }
    volatile u32* rows=ROWS; int fails=0;
    #define CHECK(c,msg) do{ if(!(c)){ printf("FAIL: %s\n",msg); fails++; } else printf("ok:   %s\n",msg);}while(0)
    u32 o0=0x5000000u+0*0x1000+((4u*2654435761u)%0x800); look[nlook][0]=o0; look[nlook][1]=0x44e21c90; nlook++;     /* an orig item of cat 0 (a real one) */
    u8 frame=0; int fr=0;
    #define FRAMES(n) for(int _i=0;_i<(n);_i++){ frame^=1; *(volatile u8*)FRAME_IDX=frame; fr++; u32 g=bs_check(); if(g) bs_act(); }
    FRAMES(200);
    CHECK(BS->scanned==1,"scan done with rows 0");
    CHECK(BS->n[0]==9&&BS->n[1]==7&&BS->n[2]==11&&BS->n[3]==5&&BS->n[4]==8,"counts per category 9/7/11/5/8 (5 = Breast Lift)");
    CHECK(BS->n[5]==9&&BS->n[6]==9,"hair rows range = the 9 outfits");
    CHECK(BS->nout==9,"9 ready outfits found for the current ped");
    for(int c=0;c<5;c++){ int ok=1; for(u32 i=1;i<BS->n[c];i++){ /* sorted by key: key=(idx<<32)|hash */ } (void)ok; }
    CHECK(applies==0 && nlook==4,"rows 0: nothing touched");
    rows[0]=3; rows[2]=5; FRAMES(30);
    CHECK(applies==1,"rows change -> one apply");
    int has0=0,has2=0,old=0; u32 want0=BS->items[0][2], want2=BS->items[2][4];
    for(int i=0;i<napplied;i++){ if(applied[i][0]==want0&&applied[i][1]==0x44e21c90) has0=1; if(applied[i][0]==want2) has2=1; if(applied[i][0]==o0) old=1; }
    CHECK(has0&&has2,"applied look has row-3 item of cat0 and row-5 item of cat2 with the base variant");
    CHECK(!old,"old cat0 item removed");
    int cl=0; for(int i=0;i<napplied;i++) for(int j=0;j<3;j++) if(applied[i][0]==cloth[j]) cl++;
    CHECK(cl==3,"clothes untouched");
    FRAMES(100); CHECK(applies==1,"stable: no more applies without a change");
    rows[0]=0; FRAMES(30);
    int back=0; for(int i=0;i<napplied;i++) if(applied[i][0]==o0) back=1;
    CHECK(applies==2&&back,"row back to 0 restores the original item");
    rows[1]=99; FRAMES(30);
    int has1=0; for(int i=0;i<napplied;i++) if(applied[i][0]==BS->items[1][6]) has1=1;
    CHECK(has1,"value above the count is clamped to the last item");
    rows[4]=6; FRAMES(30);
    { int hasl=0; u32 wl=BS->items[4][5]; for(int i=0;i<napplied;i++) if(applied[i][0]==wl&&applied[i][1]==0x44e21c90) hasl=1; CHECK(hasl,"Breast Lift row 6 -> item 6 of its category applied"); }
    rows[4]=0; FRAMES(30);
    { int a1=applies; rows[5]=3; FRAMES(40); CHECK(applies==a1&&BS->status==9,"hair row 3 before outfit 3 was ever applied: nothing to put on (not learned)"); rows[5]=0; FRAMES(10); }
    look[nlook][0]=0x6109; look[nlook][1]=0x5555; nlook++; look[nlook][0]=0x6209; look[nlook][1]=0x44e21c90; nlook++;   /* the hair the ped has before any outfit */
    { int a0=applies; rows[6]=4; FRAMES(30); CHECK(oapplies==1&&ocreates==1,"outfit row 4 -> one outfit request created and applied");
      CHECK(last_req==0x9000u+3*7,"4th ready outfit hash requested (items of 32 B)"); CHECK(last_app==0x95460bfdb3907738ULL,"request made with Mandy's asset, not the ped's");
      FRAMES(200); CHECK(BS->mh[3][0]==(0x6104ULL|(0x1234ULL<<32)) && BS->mh[3][1]==(0x6204ULL|(0x44e21c90ULL<<32)),"hair of outfit 4 learned from the look (style with its variant, colour)"); (void)a0;
      { int keep=0,out=0; for(int i=0;i<napplied;i++){ if(applied[i][0]==0x6109&&applied[i][1]==0x5555) keep|=1; if(applied[i][0]==0x6209) keep|=2; if(applied[i][0]==0x6104||applied[i][0]==0x6204) out=1; } CHECK(keep==3&&!out,"outfit 4 does not change the hair: the hair from before is put back after it landed"); }
      rows[6]=2; FRAMES(200); CHECK(BS->mh[1][0]==(0x6102ULL|(0x1234ULL<<32)),"hair of outfit 2 learned too");
      CHECK(BS->n[5]==2,"hair row range = the 2 distinct learned hairs"); { BS->mh[6][0]=BS->mh[3][0]; BS->mh[6][1]=BS->mh[3][1]; FRAMES(5); CHECK(BS->n[5]==2,"an outfit with the same hair as another is listed once"); BS->mh[6][0]=0; BS->mh[6][1]=0; } rows[5]=2; FRAMES(120); int hs=0,hc=0; for(int i=0;i<napplied;i++){ if(applied[i][0]==0x6104&&applied[i][1]==0x1234) hs=1; if(applied[i][0]==0x6204) hc=1; if(applied[i][0]==0x6102) hs|=2; }
      CHECK(hs==1&&hc,"hair row 4 -> hair style (own variant) and colour of outfit 4 on top of outfit 2's look"); rows[5]=0; FRAMES(120);
      { int back=0; for(int i=0;i<napplied;i++) if(applied[i][0]==0x6109) back=1; CHECK(back,"hair row 0 -> the hair the ped had before the outfits"); } }
    { int o=oapplies; rows[6]=12; FRAMES(40); CHECK(oapplies==o&&BS->status==7,"outfit number above the count: nothing applied"); rows[6]=0; rows[5]=0; FRAMES(60); }
    /* new ped: look rebuilt without our items */
    int before=applies; nlook=0; for(int i=0;i<3;i++){ look[nlook][0]=cloth[i]; look[nlook][1]=0x44e21c90; nlook++; }
    refsarr[0]=0x40000;   /* pool generation changes */
    FRAMES(200);
    printf("dbg applies=%d before=%d nlook=%d napplied=%d ",applies,before,nlook,napplied);
    printf("dbg settle=%u verify=%u wait=%u fail=%u phase=%u scanned=%u touched=%u,%u,%u,%u lastped=%llx frames=%u\n",BS->settle,BS->verify,BS->wait,BS->fail,BS->phase,BS->scanned,BS->touched[0],BS->touched[1],BS->touched[2],BS->touched[3],(unsigned long long)BS->lastped,BS->frames);
    CHECK(applies>before,"new ped -> engine puts the body shape on again");
    /* streaming never ready */
    ready_after=100000; rows[2]=2; int b2=applies; FRAMES(400);
    CHECK(applies==b2,"never-ready request: no apply, request released after the timeout");
    CHECK(BS->phase==0,"engine back to idle after timeout");
    ready_after=3; FRAMES(1500);
    printf("final status %u fail %u applies %d frames %d\n",BS->status,BS->fail,applies,fr);
    return fails?1:0;
}
