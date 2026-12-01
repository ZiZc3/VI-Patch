/* The Custom station's label in the radio wheel.
 *
 * VI-Patch gives Custom the wheel entry of an unused station and captures that entry's game text object (its pointer
 * at RVA 0xE7C7180, written by VI-Patch's capture cave; vtable VA 0xA7B7D20, string pointer at +8), then writes
 * "Custom" over the start of the string. viradio points the object's string at its own text instead, in free bss
 * (two buffers, used in turn so the game never reads a half-written string), and writes the station name with the
 * song on the next line ("~n~" is the game's line break, ~INPUT_...~ a button glyph). The original pointer is kept
 * next to the first buffer and goes back on exit. The buffers sit in the two gaps of the free bss page that no
 * VI-Patch group uses, in 1.8 and in 1.9: RVA 0xE7C6F54-0xE7C7180 (after the Custom radio guards, before the name
 * capture) and 0xE7C7350-0xE7C7500 (before the VI-PATCH tab's rows, which 1.9 extended up to 0xE7C7BE8).
 *
 * Icon: Custom's UI table entry ([radio object + 8], 0x18-byte entries {station hash, text key, icon key, icon key 2})
 * has no icon keys, so the wheel shows an empty box. label_icon() gives it the icon of the station 0x914C61B6, which
 * has an entry but is not on the wheel. */
#include "label.h"

#include <string.h>

#include "log.h"

#define RVA_CAPTURE 0xE7C7180u
#define VA_TEXT_VTABLE 0xA7B7D20u /* with the eboot at 0x400000 */
#define BUF 0x140u
static const uint32_t RVA_BUF[2] = {0xE7C6F80u, 0xE7C7380u};
#define RVA_ORIG 0xE7C70C0u /* the game's string pointer, kept for any later viradio to put back */

static int ours(const Gta *g, uint64_t str)
{
    for (int i = 0; i < 2; i++)
        if (str >= g->base + RVA_BUF[i] && str < g->base + RVA_BUF[i] + BUF)
            return 1;
    return 0;
}

/* VI-Patch's one-shot capture (vipatch.c rc_cap_install / rc_cap_poll): once Custom is on the wheel it points the text
 * lookup (RVA 0x1F6B340) at its capture cave, which on the wheel's first look at Custom stores the text object at
 * RVA_CAPTURE and a hit count at +8. VI-Patch's poll (every 250 ms) then puts its own jump back on the site and writes
 * "Custom" over the start of the object's string. Left alone, that first wheel view shows plain "Custom". The object
 * has been at the same address on every launch, so viradio finishes the capture itself before anyone opens the wheel:
 * it checks the object (class, and the end of the unused station's name, which VI-Patch's 7-byte "Custom" leaves
 * intact) and fills in the slot; VI-Patch's poll does the rest, and label_set takes over once the site is back. */
#define RVA_SITE 0x1F6B340u
static const uint8_t SITE_CAPTURE[8] = {0xe9, 0xbb, 0x02, 0x00, 0x07, 0x90, 0x90, 0x90};
#define VA_LABEL_OBJ 0x80616726D10ull
static const char LABEL_TAIL[] = "illy Mud Club Radio"; /* from byte 7 of the original name */

static pid_t g_pid;
static uint64_t g_obj, g_orig;
static char g_last[BUF];
static int g_early;           /* 1 filled in, -1 the object did not match (logged once) */
static double g_armed_since;  /* the capture slot was filled while the site still held the capture jump */

static void reset(const Gta *g)
{
    g_pid = g->pid;
    g_obj = g_orig = 0;
    g_last[0] = 0;
    g_early = 0;
    g_armed_since = 0;
}

static int capture_armed(const Gta *g)
{
    uint8_t s[8];
    return !gta_read(g, g->base + RVA_SITE, s, sizeof(s)) && !memcmp(s, SITE_CAPTURE, sizeof(s));
}

static void capture_early(const Gta *g)
{
    if (g_early || !capture_armed(g) || gta_d(g, g->base + RVA_CAPTURE + 8))
        return;
    uint64_t str = gta_q(g, VA_LABEL_OBJ + 8);
    char tail[sizeof(LABEL_TAIL)];
    if (gta_q(g, VA_LABEL_OBJ) != VA_TEXT_VTABLE || !str || gta_read(g, str + 7, tail, sizeof(tail)) ||
        memcmp(tail, LABEL_TAIL, sizeof(tail)))
    {
        lg("label: Custom's text object is not at %#lx this time: VI-Patch's capture waits for the wheel",
           (unsigned long)VA_LABEL_OBJ);
        g_early = -1;
        return;
    }
    uint64_t obj = VA_LABEL_OBJ;
    uint32_t one = 1;
    if (gta_write(g, g->base + RVA_CAPTURE, &obj, 8) || gta_write(g, g->base + RVA_CAPTURE + 8, &one, 4))
        return;
    g_early = 1;
    lg("label: VI-Patch's name capture filled in at launch (object %#lx), before the first wheel view",
       (unsigned long)obj);
}

/* cut at a UTF-8 character boundary */
static void copy_utf8(char *dst, const char *src, size_t cap)
{
    size_t n = strlen(src);
    if (n >= cap)
    {
        n = cap - 1;
        while (n && ((unsigned char)src[n] & 0xC0) == 0x80)
            n--;
    }
    memcpy(dst, src, n);
    dst[n] = 0;
}

int label_set(const Gta *g, const char *text)
{
    if (g->pid != g_pid)
        reset(g);
    if (g->base != 0x400000)
        return 0;
    capture_early(g);
    uint64_t obj = gta_q(g, g->base + RVA_CAPTURE);
    if (!obj || gta_q(g, obj) != VA_TEXT_VTABLE)
        return 0; /* VI-Patch has not captured it yet */
    /* VI-Patch's poll is about to write "Custom" into the object's string: let it, then take over (give up waiting
       after 3 s, in case VI-Patch no longer runs) */
    if (capture_armed(g))
    {
        if (!g_armed_since)
            g_armed_since = now_s();
        if (now_s() - g_armed_since < 3)
            return 0;
    }
    uint64_t str = gta_q(g, obj + 8), b0 = g->base + RVA_BUF[0], b1 = g->base + RVA_BUF[1];
    int mine = ours(g, str);
    if (obj != g_obj)
    {
        g_obj = obj;
        g_orig = 0;
        g_last[0] = 0;
    }
    if (!mine)
    {
        if (!str)
            return 0;
        g_orig = str;
        g_last[0] = 0;
        gta_write(g, g->base + RVA_ORIG, &g_orig, 8);
        lg("label: Custom's wheel text object %#lx (string %#lx)", (unsigned long)obj, (unsigned long)str);
    }
    else if (!g_orig)
        g_orig = gta_q(g, g->base + RVA_ORIG); /* set by an earlier viradio */
    char t[BUF], now[BUF];
    copy_utf8(t, text, sizeof(t));
    /* VI-Patch checks its capture about 250 ms after the wheel's first view and writes "Custom" over whatever string
       the object holds by then, which can already be ours: put our text back when it was overwritten */
    size_t n = strlen(g_last) + 1;
    if (mine && g_last[0] && (gta_read(g, str, now, n) || memcmp(now, g_last, n)))
    {
        lg("label: our text was overwritten, writing it again");
        g_last[0] = 0;
    }
    if (!strcmp(t, g_last))
        return 0;
    uint64_t buf = str == b0 ? b1 : b0; /* the one the game is not reading */
    if (gta_write(g, buf, t, strlen(t) + 1) || gta_write(g, obj + 8, &buf, 8))
    {
        lg("label: write failed");
        return 0;
    }
    strcpy(g_last, t);
    lg("label: %s", t);
    return 1;
}

void label_restore(const Gta *g)
{
    if (g->pid != g_pid || !g_obj || !g_orig)
        return;
    uint64_t str = gta_q(g, g_obj + 8);
    if (ours(g, str))
        gta_write(g, g_obj + 8, &g_orig, 8);
    lg("label: original text back");
}

/* Live refresh of the open wheel (found 2026-12-01). The wheel builds a station's label only when its selection
 * changes: it then queues an event for the label script's listener in the queued-script-event manager [RVA 0xE7688E0]
 * (+0x30 u32 bucket count (low 28 bits), +0x38 table of 0x210-byte buckets: 16 control bytes, then 16 entries
 * {u64 key, u32 capacity, u32 count, u32 head, u32 pad, u64 ring of 24-byte events}), and the dispatcher (0x524FD30)
 * pops it and runs the script, which selects that station (retunes the radio) and builds its label. An event:
 * {u32 0x984750E7, u32 index in the radio object's station list, u64 list (RADIO_LIST; the podcasts have their own),
 * u32 0, u32 7}. The script ignores a selection of the index it already has (whatever the last u32 says), so a refresh
 * selects the neighbour and then Custom again. The second event goes out only once the radio is on the neighbour:
 * two events back to back left the wheel's radio one selection behind the highlight until the game restarted. The
 * neighbour shows and plays for about 0.25 s; viradio keeps playing Custom meanwhile (label_refresh_hides). Started
 * only with the wheel open on Custom: closed, a selection would retune the radio. */
#define RVA_EVENTS 0xE7688E0u
#define RVA_RADIO_OBJ 0xDCEC6C0u
#define RVA_CLONE 0xE7C6000u
#define LISTENER 0x2C790E9Cull
#define EV_SELECT 0x984750E7u
#define RADIO_LIST 0x0D2342B225F3C684ull

typedef struct
{
    uint64_t key;
    uint32_t cap, count, head, pad;
    uint64_t ring;
} Queue;

typedef struct
{
    uint32_t id, index;
    uint64_t list;
    uint32_t zero, arg;
} Event;

static struct
{
    int stage;         /* 0 idle, 1 the neighbour is selected, 2 Custom is selected again */
    double t;          /* when the stage began */
    uint32_t other;     /* the neighbour's index */
    uint64_t neighbour; /* the neighbour's station object */
    Event ev;          /* the event for Custom */
    uint32_t head0, cap; /* the queue's head when the neighbour's event went in, and its size */
} g_ref;

static uint64_t find_queue(const Gta *g, Queue *q)
{
    uint64_t mgr = gta_q(g, g->base + RVA_EVENTS), tab = mgr ? gta_q(g, mgr + 0x38) : 0;
    uint32_t n = mgr ? gta_d(g, mgr + 0x30) & 0xFFFFFFF : 0;
    uint8_t bucket[0x210];
    for (uint32_t b = 0; tab && b < n && b < 64; b++)
    {
        if (gta_read(g, tab + b * 0x210ull, bucket, sizeof(bucket)))
            return 0;
        for (int s = 0; s < 16; s++)
        {
            memcpy(q, bucket + 0x10 + s * 0x20, sizeof(*q));
            if (bucket[s] < 0x80 && q->key == LISTENER)
                return tab + b * 0x210ull + 0x10 + s * 0x20ull;
        }
    }
    return 0;
}

/* one event into the label listener's queue, which must be empty (the wheel's own events rebuild the label anyway) */
static int queue_event(const Gta *g, const Event *ev)
{
    Queue q;
    uint64_t entry = find_queue(g, &q);
    uint32_t one = 1;
    if (!entry || !q.cap || q.cap > 64 || !q.ring || q.count)
        return -1;
    if (gta_write(g, q.ring + (uint64_t)(q.head % q.cap) * sizeof(Event), ev, sizeof(Event)))
        return -1;
    return gta_write(g, entry + 12, &one, 4); /* count, last: the event is in place before the dispatcher sees it */
}

int label_refresh(const Gta *g, double now)
{
    Queue q;
    Event ring[64];
    uint64_t stations[64];
    if (g_ref.stage || !find_queue(g, &q) || q.count || !q.cap || q.cap > 64 || !q.ring ||
        gta_read(g, q.ring, ring, q.cap * sizeof(Event)))
        return -1;
    uint64_t radio = gta_q(g, g->base + RVA_RADIO_OBJ);
    uint32_t wheel = radio ? gta_d(g, radio + 0x964) : 0;
    if (wheel < 2 || wheel > 64 || gta_read(g, radio + 0x40, stations, wheel * 8ull))
        return -1;
    uint32_t idx = 0;
    while (idx < wheel && stations[idx] != g->base + RVA_CLONE)
        idx++;
    if (idx == wheel)
        return -1; /* Custom is not on the wheel */
    /* the list value must be one the wheel itself queued: RADIO_LIST (seen on 2026-12-01) when the queue has it, else
       the value of an event for Custom's index (a podcast event can carry the same index, hence second choice).
       Never a guess: a podcast list value makes the wheel jump to a podcast */
    uint64_t list = 0;
    for (uint32_t i = 0; i < q.cap; i++)
        if (ring[i].id == EV_SELECT && ring[i].list == RADIO_LIST)
            list = RADIO_LIST;
    for (uint32_t i = 0; i < q.cap && !list; i++)
        if (ring[i].id == EV_SELECT && ring[i].index == idx)
            list = ring[i].list;
    if (!list)
    {
        lg("label: refresh skipped, no radio list event in the wheel's queue yet");
        return -1;
    }
    if (list != RADIO_LIST)
        lg("label: the radio list value is %016lx this time", (unsigned long)list);
    uint32_t other = idx + 1 < wheel ? idx + 1 : idx - 1;
    Event first = {EV_SELECT, other, list, 0, 7};
    if (queue_event(g, &first))
        return -1;
    g_ref.stage = 1, g_ref.t = now, g_ref.other = other, g_ref.neighbour = stations[other];
    g_ref.head0 = q.head, g_ref.cap = q.cap;
    g_ref.ev = (Event){EV_SELECT, idx, list, 0, 7};
    return 0;
}

void label_refresh_step(const Gta *g, uint64_t station, double now)
{
    if (g_ref.stage == 1)
    {
        /* back to Custom once the radio is on the neighbour (or after 1 s). The wheel queues an event for every move
           of its highlight, and the script ignores a selection of the station it already has: a move onto the
           neighbour during the hop is dropped, and selecting Custom after it left the radio on Custom with the
           highlight on the neighbour, one step behind until the game restarted (2026-12-02). So Custom goes back in
           only when the queue holds nothing but our own event, consumed; any event of the wheel's own means the
           player moved, and their choice stands */
        Queue q;
        int ours_pending = 0, clean = 0;
        if (find_queue(g, &q) && q.cap == g_ref.cap)
        {
            ours_pending = q.count == 1 && q.head == g_ref.head0;
            clean = !q.count && q.head == (g_ref.head0 + 1) % g_ref.cap;
        }
        if ((station != g_ref.neighbour && station != g->base + RVA_CLONE) || (!ours_pending && !clean))
        {
            lg("label: refresh dropped, the player moved the wheel");
            g_ref.stage = 0;
        }
        else if (clean && (station == g_ref.neighbour || now - g_ref.t > 1) && !queue_event(g, &g_ref.ev))
            g_ref.stage = 2, g_ref.t = now;
        else if (now - g_ref.t > 2)
        {
            lg("label: refresh dropped, the wheel's queue stayed busy");
            g_ref.stage = 0;
        }
    }
    else if (g_ref.stage == 2 && (station == g->base + RVA_CLONE || now - g_ref.t > 1))
    {
        lg("label: wheel label rebuilt (via station %u, back on Custom %u after %.2f s)", g_ref.other, g_ref.ev.index,
           now - g_ref.t);
        g_ref.stage = 0;
    }
}

int label_refresh_hides(uint64_t station)
{
    return g_ref.stage && station == g_ref.neighbour;
}

int label_refresh_busy(void)
{
    return g_ref.stage != 0;
}

#define RVA_RADIO 0xDCEC6C0u
#define CUSTOM_HASH 0xF60CF1EAu
#define DONOR_HASH 0x914C61B6u

void label_icon(const Gta *g)
{
    uint64_t obj = gta_q(g, g->base + RVA_RADIO), tab = obj ? gta_q(g, obj + 8) : 0;
    uint16_t n = 0;
    uint32_t e[24][6], wheel = obj ? gta_d(g, obj + 0x964) : 0;
    if (!tab || gta_read(g, obj + 0x10, &n, 2) || !n || n > 24 || gta_read(g, tab, e, n * 0x18u))
        return;
    int c = -1, d = -1;
    for (int i = 0; i < n; i++)
        c = e[i][0] == CUSTOM_HASH ? i : c, d = e[i][0] == DONOR_HASH ? i : d;
    if (c < 0 || d < 0 || e[c][2] || e[c][3])
        return; /* no entries, or Custom has an icon already */
    for (uint32_t i = 0; i < wheel && i < 64; i++)
    { /* the donor must not be on the wheel itself */
        uint64_t st = gta_q(g, obj + 0x40 + 8ull * i), as = st ? gta_q(g, st + 0x368) : 0;
        if (as && gta_d(g, as + 8) == DONOR_HASH)
            return;
    }
    if (!gta_write(g, tab + (uint64_t)c * 0x18 + 8, &e[d][2], 8))
        lg("icon: Custom gets the icon of station %08x (%08x %08x)", DONOR_HASH, e[d][2], e[d][3]);
}

