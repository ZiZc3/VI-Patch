/* VI-Patch Body Shape rows: in-game engine (own block, payload-only).
 * Applies the four breast wardrobe categories (LeonidaMenu body shape method) from the four VI-PATCH rows.
 * PPSA38500 01.002.001. All addresses are runtime addresses (eboot vaddr + 0x400000). Runs on the script thread:
 * hooked into the GET_ENTITY_COORDS native handler (its script-lock call), once per frame, like the Mandy patch.
 * Row value 0 = not touched (game default); n = the n-th item (sorted) of the category. */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef unsigned long long u64; typedef unsigned long uptr;

#define LOCAL_PED   0x0e0dbcb0UL
#define W_REGISTRY  0x0e95fb08UL
#define W_RECORDS   0x0e95fb18UL
#define W_BCOUNT    0x0e95fb20UL
#define W_BUCKETS   0x0e95fb28UL
#define F_LOOKUP    0x0082deb0UL
#define F_ENTITY_FROM_HANDLE 0x00accc70UL
#define F_VALID     0x060383b0UL
#define F_START     0x01d07e80UL
#define F_RELEASE   0x02eee7d0UL
#define APP_SLOTS   0x0b506570UL
#define PED_POOL    0x0e0ece80UL
#define FRAME_IDX   0x0eab6fe8UL
#define N_PLAYER_PED_ID 0x707c1d0UL
#define N_ALLOC     0x6faefa0UL
#define N_FILL      0x6fb2990UL
#define N_REMOVE    0x6fb1940UL
#define N_SET       0x6faf1d0UL
#define N_READY     0x6fadd30UL
#define N_APPLYTOK  0x6facbf0UL
#define N_FREEH     0x6faeea0UL
#define BASEVAR     0x44e21c90ULL

/* rows (VI-PATCH tab, bss words) */
#define ROWS   ((volatile u32*)0x0ebc7d5cUL)       /* RVA 0xE7C7D5C .. +0x1C: 0-4 breast, 5 hair style, 6 ready outfit */
#define NCAT 7            /* categories 0-4 = breast rows (scanned from the wardrobe), 5 = Hair Styles 0x864B03AE, 6 = Hair Colour 0x83BC550A (both from Mandy's outfits, learned) */
#define NSCAN 5
#define MAXI 32
#define RV(c) ROWS[(c)<5?(c):5]      /* hair style and colour both follow the Mandy Hair Style row */
/* Cosmetic Volume, Spacing, Height, Volume */
#define CAT_(c) (BS->cat[c])

typedef struct {
  u32 magic; u32 version; u32 cat[NCAT];
  u32 n[NCAT];                 /* items per category (0 = none / not scanned) */
  u32 nout;                    /* ready outfits of Mandy (the payload reads n[] + nout in one go) */
  u32 items[NSCAN][MAXI];
  u32 orig[NCAT];              /* item the ped had before we touched the category */
  u32 touched[NCAT];           /* 1 = we changed this category */
  u32 seen[NCAT];              /* row values at the last pass */
  u32 pend[NCAT];
  u32 scanned, phase, h, ticks, fail, tt, status, lastn;
  u64 tok; uptr slot; u64 lastped;
  u32 fb, busy, settle, frames, verify, age, wait;
  u8  z[16];
  u64 oh[2]; u32 oseen; u32 pad_; u32 dkey, dcount, dmodel, dpick;           /* ready outfit: request handle {id, generation}, last row value handled */
  u64 keys[NSCAN][MAXI];       /* scan scratch */
  u64 mh[9][2];                /* hair of Mandy's ready outfit k: {style item | variant<<32, colour item | variant<<32}, learned after the outfit was applied */
  u32 lk, lwait;               /* outfit number to learn the hair of, frames to wait */
  u64 dh[9][2]; u32 ndh, pad3_;   /* the distinct hairs among the learned ones (Mandy has 3 styles): Hair Style row n = dh[n-1] */
  u64 keep[2]; u32 keeph, pad2_;   /* hair style / colour the ped had before an outfit was applied (item | variant<<32); keeph bit0 = style, bit1 = colour: put back after the outfit (1.9.9n) */
} BS_t;
#define BS ((volatile BS_t*)0x0ec06000UL)

typedef struct { const u64* args; void* result; int argc; u32 dcount; u8 data[0x30]; } Ctx;
typedef struct { u64 s[4]; } NR;
typedef struct { u8 b[64]; } Args64;

__attribute__((noinline)) static void zero(void* p, u32 n){ volatile u8* d=p; for(u32 i=0;i<n;i++) d[i]=0; }
static NR nat(uptr h, const u64* a, int n){
    u64 e[4]={0,0,0,0}; NR r; Ctx c; zero(&r,sizeof r); zero(&c,sizeof c);
    c.args = a ? a : e; c.result=&r; c.argc=n;
    ((void(*)(Ctx*))h)(&c); return r;
}
static u64 nat0(uptr h){ return nat(h,0,0).s[0]; }
static u64 nat1(uptr h,u64 a){ u64 v[1]={a}; return nat(h,v,1).s[0]; }
static u64 nat2(uptr h,u64 a,u64 b){ u64 v[2]={a,b}; return nat(h,v,2).s[0]; }
static u64 nat3(uptr h,u64 a,u64 b,u64 c){ u64 v[3]={a,b,c}; return nat(h,v,3).s[0]; }
static u64 nat5(uptr h,u64 a,u64 b,u64 c,u64 d,u64 e){ u64 v[5]={a,b,c,d,e}; return nat(h,v,5).s[0]; }
static uptr ent_ptr(const u64* id){ if(!(id[0]|id[1])) return 0; return ((uptr(*)(const u64*))F_ENTITY_FROM_HANDLE)(id); }

/* identity of a ped: pointer + pool generation (a new ped at the same address after a load / respawn is detected) */
static u64 pedkey(uptr ped){
    uptr pool=*(uptr*)PED_POOL; if(!pool) return (u64)ped;
    u32 isz=*(u32*)(pool+8); if(!isz) return (u64)ped;
    uptr idx=((ped-*(uptr*)pool)/isz)&0x1ffff;
    uptr refs=*(uptr*)(pool+0x20); if(!refs) return (u64)ped;
    u32 h=(((u32*)refs)[idx]&0xfffe0000u)|(u32)idx;
    return (u64)ped^((u64)h<<32);
}

static uptr def_of(u32 item){ return ((uptr(*)(uptr,u32))F_LOOKUP)(W_REGISTRY,item); }
static u32 cat_of(u32 item){ uptr d=def_of(item); return d ? *(u32*)(d+0x18) : 0; }

#define OUTFIT_TABLE 0x0b50c730UL
#define MANDY_KEY    0xd7c0cdffu
#define MANDY_ASSET  0x95460bfdb3907738ULL
__attribute__((noinline)) static uptr outfit_list(u32* cnt){
    *cnt=0;
    uptr table=*(uptr*)OUTFIT_TABLE; if(!table) return 0;
    u32 count=*(u32*)table; uptr entries=*(uptr*)(table+8); if(!count||!entries) return 0;
    u32 hash=MANDY_KEY, slot=hash; BS->dkey=hash;
    for(u32 left=count;left;--left,++slot){
        uptr e=entries+(uptr)(slot&(count-1))*24; u32 key=*(u32*)e; if(!key) break;
        if(key==hash){ uptr it=*(uptr*)(e+16); if(!it) break; u32 n=*(u32*)(e+12); if(n>64) n=64; *cnt=n; BS->dcount=n; return it; }
    }
    BS->dcount=0; return 0;
}

/* wardrobe pool scan (LeonidaMenu bs_scan, only our four categories: they need no Build filter) */
__attribute__((noinline)) static void scan(void){
    volatile u64 (*key)[MAXI]=BS->keys; u32 n[NSCAN]; for(int c=0;c<NSCAN;c++) n[c]=0;
    uptr records=*(uptr*)W_RECORDS; u32 bc=*(u32*)W_BCOUNT; uptr buckets=*(uptr*)W_BUCKETS;
    if(!records||!buckets||!bc||bc>0x10000) { BS->status=2; return; }
    for(u32 b=0;b<bc;b++){
        uptr bk=buckets+(uptr)b*0xd0;
        for(int s=0;s<16;s++){
            if((signed char)*(u8*)(bk+s)<0) continue;
            uptr e=bk+0x10+s*12; u64 k=*(u64*)e;
            uptr rec=records+(uptr)*(u32*)(e+4)*0x58; u32 cat=*(u32*)(rec+0x18);
            int c; for(c=0;c<NSCAN&&CAT_(c)!=cat;c++){}
            if(c==NSCAN||n[c]>=MAXI) continue;
            key[c][n[c]++]=k;
        }
    }
    u32 tot=0;
    for(int c=0;c<NSCAN;c++){
        for(u32 i=1;i<n[c];i++){ u64 it=key[c][i]; u32 j=i; while(j&&key[c][j-1]>it){ key[c][j]=key[c][j-1]; j--; } key[c][j]=it; }
        for(u32 i=0;i<n[c];i++) BS->items[c][i]=(u32)key[c][i];
        BS->n[c]=n[c]; tot+=n[c];
    }
    if(tot){ BS->scanned=1; BS->status=1; } else BS->status=2;
}

static void finish_handle(u32 h){ nat1(N_FREEH,h); }

#define OROW 6                 /* ROWS[6] = Mandy Outfit (n-th ready outfit of the current ped) */
#define F_APP_CREATE 0x02ec0430UL
typedef struct { u64 id; u32 gen; u32 pad; } OH;

/* distinct learned hairs, in outfit order: several outfits share one style, the Hair Style row only lists each once */
__attribute__((noinline)) static void build_dh(void){
    u32 n=0;
    for(u32 k=0;k<9;k++){
        u64 st=BS->mh[k][0], cl=BS->mh[k][1]; if(!st&&!cl) continue;
        u32 dup=0; for(u32 j=0;j<n;j++) if(BS->dh[j][0]==st&&BS->dh[j][1]==cl){ dup=1; break; }
        if(!dup){ BS->dh[n][0]=st; BS->dh[n][1]=cl; n++; }
    }
    for(u32 j=n;j<9;j++){ BS->dh[j][0]=0; BS->dh[j][1]=0; }
    BS->ndh=n;
}

/* the ped's hair style / colour right now: an outfit must not change them (they are put back once it has landed) */
__attribute__((noinline)) static void snap_hair(void){
    if(BS->keeph) return;      /* a restore is still pending: the ped's hair is the outfit's now, keep the older snapshot */
    NR pl=nat(N_PLAYER_PED_ID,0,0); if(!ent_ptr(pl.s)) return;
    u32 h=(u32)nat0(N_ALLOC); if((u16)h==0xFFFF) return;
    uptr slot=APP_SLOTS+((uptr)(h&0xffffu)<<7);
    if(!(nat3(N_FILL,pl.s[0],pl.s[1],h)&1)){ finish_handle(h); return; }
    u32 count=*(u32*)(slot+0x4c); u32* items=*(u32**)(slot+0x50);
    if(items&&count>=1&&count<=255){
        for(u32 i=0;i<count;i++){ u32 it=items[i*2]; u32 cat=cat_of(it); u64 pr=(u64)it|((u64)items[i*2+1]<<32);
            if(cat==CAT_(5)){ BS->keep[0]=pr; BS->keeph|=1; } else if(cat==CAT_(6)){ BS->keep[1]=pr; BS->keeph|=2; } }
    }
    finish_handle(h);
}

/* Outfit row changed: create the ready-outfit appearance request (LeonidaMenu outfit_tick) and start it */
__attribute__((noinline)) static void outfit_start(void){
    u32 v=ROWS[OROW]; u32 cnt; uptr it=outfit_list(&cnt); BS->nout=cnt;
    if(!v){ BS->oseen=0; return; }                    /* 0 = nothing to do (the previous outfit stays until the ped is rebuilt) */
    if(!it){ BS->wait=300; return; }                 /* no list yet: look again later (oseen unchanged) */
    if(v>cnt){ BS->oseen=v; BS->status=7; return; }
    u32 request=*(u32*)(it+(uptr)(v-1)*32);
    NR pl=nat(N_PLAYER_PED_ID,0,0); uptr obj=ent_ptr(pl.s); if(!obj){ BS->wait=120; return; }
    snap_hair();
    OH h=((OH(*)(u64,u32))F_APP_CREATE)(MANDY_ASSET,request);      /* Mandy's appearance asset + her outfit hash (the ped's own asset is Lucia's) */
    if(!(u32)h.id){ BS->fail++; BS->wait=600; BS->oseen=v; BS->status=8; return; }
    BS->oh[0]=h.id; BS->oh[1]=h.gen; BS->oseen=v;
    zero((void*)BS->z,16);
    ((void(*)(volatile u64*,int,void*,u64,u64,u64,u64,u64,u64,u64,u64,u64,u64,u64))F_START)(BS->oh,0,(void*)BS->z,0,0,0,0,0,0,0,0,0,0,0);
    BS->ticks=0; BS->phase=2;
}

__attribute__((noinline)) static void outfit_poll(void){
    u32 ok=0; u64 id=BS->oh[0], gen=(u32)BS->oh[1];
    if(!(nat2(N_READY,id,gen)&1)){ if(++BS->ticks<301) return; }
    else {
        NR pl=nat(N_PLAYER_PED_ID,0,0);
        if(pl.s[0]|pl.s[1]) ok=(u32)(nat5(N_APPLYTOK,pl.s[0],pl.s[1],id,gen,0)&1);
    }
    ((void(*)(volatile u64*))F_RELEASE)(BS->oh);
    BS->phase=0;
    if(ok){ u32 br=0; for(int c=0;c<5;c++) if(RV(c)) br=1; for(int c=0;c<NCAT;c++) BS->touched[c]=0; BS->verify=1; BS->wait=br?150:64; BS->lk=BS->oseen; BS->lwait=60; BS->fail=0; BS->status=5; }   /* the outfit rebuilt the look: breast / hair rows are put on top again */
    else { BS->fail++; BS->wait=600; BS->status=6; BS->keeph=0; }
}

/* the outfit was applied a second ago: read the ped's look and keep its hair style / colour items as 'the hair of outfit k' */
__attribute__((noinline)) static void learn(void){
    u32 k=BS->lk; BS->lk=0;
    if(k<1||k>9) return;
    NR pl=nat(N_PLAYER_PED_ID,0,0); if(!ent_ptr(pl.s)) return;
    u32 h=(u32)nat0(N_ALLOC); if((u16)h==0xFFFF) return;
    uptr slot=APP_SLOTS+((uptr)(h&0xffffu)<<7);
    if(!(nat3(N_FILL,pl.s[0],pl.s[1],h)&1)){ finish_handle(h); return; }
    u32 count=*(u32*)(slot+0x4c); u32* items=*(u32**)(slot+0x50);
    if(items&&count>=1&&count<=255){
        u64 st=0, cl=0;
        for(u32 i=0;i<count;i++){ u32 it=items[i*2]; u32 cat=cat_of(it); u64 pr=(u64)it|((u64)items[i*2+1]<<32); if(cat==CAT_(5)) st=pr; else if(cat==CAT_(6)) cl=pr; }
        BS->mh[k-1][0]=st; BS->mh[k-1][1]=cl; BS->status=10;
    }
    finish_handle(h);
}

/* one pass: read the ped's look, change the categories whose row differs, start streaming the request */
__attribute__((noinline)) static void pass(void){
    if(!BS->scanned){ scan(); return; }
    u32 want[NCAT], anyw=0;
    for(int c=0;c<NCAT;c++){ u32 v=RV(c); u32 lim=(c>=NSCAN&&BS->ndh)?BS->ndh:BS->n[c]; if(v>lim) v=lim; want[c]=v; if(v||BS->touched[c]) anyw=1; }
    if(BS->keeph) anyw=1;
    for(int c=0;c<NCAT;c++) BS->seen[c]=RV(c);
    BS->verify=0; BS->age=0;
    if(!anyw) return;
    NR pl=nat(N_PLAYER_PED_ID,0,0); if(!ent_ptr(pl.s)) { BS->verify=1; return; }
    u32 h=(u32)nat0(N_ALLOC); if((u16)h==0xFFFF){ BS->fail++; BS->wait=600; return; }
    uptr slot=APP_SLOTS+((uptr)(h&0xffffu)<<7);
    if(!(nat3(N_FILL,pl.s[0],pl.s[1],h)&1)){ finish_handle(h); BS->fail++; BS->wait=600; return; }
    u32 count=*(u32*)(slot+0x4c); u32* items=*(u32**)(slot+0x50);
    if(!items||count<1||count>255){ finish_handle(h); BS->fail++; BS->wait=600; return; }
    u32 rm[NCAT][16], nrm[NCAT], hv[NCAT], tgt[NCAT], pend[NCAT], tvar[NCAT]; u32 changes=0;
    for(int c=0;c<NCAT;c++){ nrm[c]=0; hv[c]=0; tgt[c]=0; pend[c]=BS->touched[c]; }
    u32 cats[16]; u32 cur[NCAT]; for(int c=0;c<NCAT;c++) cur[c]=0;
    (void)cats;
    for(u32 i=0;i<count;i++){
        u32 it=items[i*2]; u32 cat=cat_of(it); if(!cat) continue;
        for(int c=0;c<NCAT;c++) if(cat==CAT_(c)){ if(nrm[c]<16) rm[c][nrm[c]++]=it; cur[c]=it; }
    }
    for(int c=0;c<NCAT;c++){
        u32 t=0; tvar[c]=(u32)BASEVAR;
        if(want[c]){
            if(c<NSCAN) t=BS->items[c][want[c]-1];
            else { u64 pr=BS->dh[want[c]-1][c-NSCAN]; t=(u32)pr; tvar[c]=(u32)(pr>>32); if(!t){ BS->status=9; continue; } }   /* hair of that outfit not learned (or it has none of this kind) */
        } else if(c>=NSCAN && (BS->keeph&(1u<<(c-NSCAN)))){ u64 pr=BS->keep[c-NSCAN]; t=(u32)pr; tvar[c]=(u32)(pr>>32); }   /* hair row 0: the hair the ped had before the outfit */
        else if(BS->touched[c]) t=BS->orig[c]; else continue;
        if(!BS->touched[c]) BS->orig[c]=cur[c];     /* first time: remember what the ped had (0 = nothing) */
        tgt[c]=t;
        u32 have=0, others=0; for(u32 k=0;k<nrm[c];k++){ if(rm[c][k]==t) have=1; else others++; }
        if(have && !others) { pend[c]=want[c]?1:0; continue; }    /* already right */
        for(u32 k=0;k<nrm[c];k++) if(rm[c][k]!=t){ nat2(N_REMOVE,h,rm[c][k]); changes++; }
        if(!have && t){ nat2(N_SET,h,(u64)t|((u64)tvar[c]<<32)); changes++; }
        hv[c]=1; pend[c]=want[c]?1:0;
    }
    if(!changes){ finish_handle(h); for(int c=0;c<NCAT;c++) BS->touched[c]=pend[c]; BS->keeph=0; return; }
    if(!(((int(*)(void*))F_VALID)((void*)slot)&1)){ finish_handle(h); BS->fail++; BS->wait=600; return; }
    Args64 a; zero(&a,sizeof a); zero((void*)BS->z,16);
    ((void(*)(void*,int,void*,Args64))F_START)((void*)slot,6,(void*)BS->z,a);
    BS->tok=*(u64*)slot; BS->tt=*(u32*)(slot+8); BS->slot=slot; BS->h=h; BS->ticks=0; BS->phase=1;
    for(int c=0;c<NCAT;c++) BS->pend[c]=pend[c];
}

__attribute__((noinline)) static void stream_poll(void){
    u32 ok=0;
    if(!(nat2(N_READY,BS->tok,BS->tt)&1)){ if(++BS->ticks<301) return; }
    else {
        NR pl=nat(N_PLAYER_PED_ID,0,0);
        if(pl.s[0]|pl.s[1]) ok=(u32)(nat5(N_APPLYTOK,pl.s[0],pl.s[1],BS->tok,BS->tt,0)&1);
    }
    ((void(*)(void*))F_RELEASE)((void*)BS->slot);
    finish_handle(BS->h);
    BS->phase=0;
    if(ok){ for(int c=0;c<NCAT;c++) BS->touched[c]=BS->pend[c]; BS->fail=0; BS->status=3; BS->age=0; BS->keeph=0; }
    else { BS->fail++; BS->wait=600; BS->status=4; }
}

/* runs UNDER the script lock: decide whether to act (cheap) */
__attribute__((used)) u32 bs_check(void){
    if(BS->magic!=0x42535631u){ BS->cat[0]=0x1f4b44fbu; BS->cat[1]=0xe6ddd8d7u; BS->cat[2]=0xe740422fu; BS->cat[3]=0xe52a2d00u; BS->cat[4]=0x7bea1930u; BS->cat[5]=0x864b03aeu; BS->cat[6]=0x83bc550au; BS->version=1; BS->magic=0x42535631u; }
    u8 fb=*(volatile u8*)FRAME_IDX&1;
    if(fb==BS->fb) return 0;
    BS->fb=fb;
    if(BS->busy) return 0;
    if(BS->phase){ BS->busy=1; return 1; }
    BS->frames++;
    if(BS->lk){ if(BS->lwait) BS->lwait--; else { BS->busy=1; return 1; } }      /* learn the hair of the outfit just applied (before the hair row is put on top) */
    if(BS->wait){ BS->wait--; return 0; }
    uptr ped=*(uptr*)LOCAL_PED;
    if(!ped){ BS->lastped=0; BS->settle=0; return 0; }
    uptr vt=*(uptr*)ped; if(!vt) return 0;
    if(!(((u8(*)(uptr,u32))(*(uptr*)(vt+0x10)))(ped,0x94821659u)&1)) return 0;   /* must be a ped */
    u64 key=pedkey(ped);
    if(key!=BS->lastped){ BS->lastped=key; BS->settle=0; BS->verify=1; BS->keeph=0; for(int c=0;c<NCAT;c++) BS->touched[c]=0; }   /* (the Outfit row is not applied again on a new ped: the game's own clothes change makes one) */   /* new ped: look is rebuilt, nothing of ours is on it */
    if(BS->settle<90){ BS->settle++; return 0; }
    { u32 oc; outfit_list(&oc); BS->nout=oc; build_dh(); BS->n[5]=BS->ndh?BS->ndh:oc; BS->n[6]=oc; }
    if(ROWS[OROW]!=BS->oseen){ BS->busy=1; return 1; }
    if(!BS->scanned){ if((BS->frames&63)==0){ BS->busy=1; return 1; } return 0; }
    if(BS->fail>=6) { for(int c=0;c<NCAT;c++) if(RV(c)!=BS->seen[c]){ BS->fail=0; break; } if(BS->fail>=6){ BS->keeph=0; return 0; } }
    u32 any=BS->keeph?1:0;
    for(int c=0;c<NCAT;c++){ if(RV(c)||BS->touched[c]) any=1; if(RV(c)!=BS->seen[c]) BS->verify=1; }
    if(!any) return 0;
    if(!BS->verify){ if(++BS->age<1200) return 0; BS->verify=1; }   /* now and then look again: another look rebuild may have put the body shape back */
    BS->busy=1; return 1;
}
__attribute__((used)) void bs_act(void){ if(BS->phase==1) stream_poll(); else if(BS->phase==2) outfit_poll(); else if(BS->lk && !BS->lwait) learn(); else if(ROWS[OROW]!=BS->oseen) outfit_start(); else pass(); BS->busy=0; }

/* entry: replaces the `call 0x401050` (script lock) in the GET_ENTITY_COORDS handler (same pattern as the Mandy patch) */
__asm__(".section .text.entry,\"ax\"\n.globl entry\nentry:\n"
 "push %rbx\npush %rdi\npush %rsi\npush %rdx\npush %rcx\npush %r8\npush %r9\npush %r10\npush %r11\npush %rax\n"
 "sub $8,%rsp\n"
 "movabs $0x401050,%r11\ncall *%r11\n"
 "call bs_check\n"
 "mov %eax,%ebx\n"
 "mov 0x48(%rsp),%rdi\n"
 "movabs $0x401000,%r11\ncall *%r11\n"
 "test %ebx,%ebx\njz 1f\n"
 "call bs_act\n"
 "1:\n"
 "add $8,%rsp\n"
 "pop %rax\npop %r11\npop %r10\npop %r9\npop %r8\npop %rcx\npop %rdx\npop %rsi\npop %rdi\npop %rbx\n"
 "movabs $0x401050,%r11\njmp *%r11\n.text\n");
