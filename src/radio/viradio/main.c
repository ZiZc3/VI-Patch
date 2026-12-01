/* viradio: makes VI-Patch's Custom station in GTA VI behave like a real radio station.
 *
 * VI-Patch (ZiZc3/VI-Patch) adds the Custom station to the radio wheel and starts its own player (vi-radio.elf),
 * which plays your music through a speaker service it puts into SceShellUI. viradio takes the player's place: it
 * stops that player, holds its lock port (127.0.0.1:9118, so VI-Patch does not start another one) and its control
 * port (9112: VI-Patch's L3 + D-pad Right / Left still skip songs), and drives the same speaker service:
 *   - one live broadcast: it starts at a random song and point, and keeps running while nobody listens;
 *   - in the car with Custom on: full sound;
 *   - out of the car: the car radio keeps playing, muffled and fading with distance;
 *   - pause menu: the sound stops where it is and continues afterwards.
 * Log: /data/viradio/viradio.log. Music: /data/vi-patch/radio and USB:/radio (VI-Patch's folders). */
#include <arpa/inet.h>
#include <math.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "audio.h"
#include "label.h"
#include "log.h"
#include "mem.h"
#include "state.h"

#define DIR_ "/data/viradio"
#define STATION "The Vault" /* the name in the radio wheel (VI-Patch calls it Custom) */
#define VERSION "0.1"

static FILE *g_log;

/* a PS5 notification (the same call VI-Patch uses) */
typedef struct
{
    char pad[45];
    char msg[3075];
} Notify;
int sceKernelSendNotificationRequest(int, Notify *, size_t, int);
static void notify(const char *m)
{
    Notify n;
    memset(&n, 0, sizeof(n));
    snprintf(n.msg, sizeof(n.msg), "%s", m);
    sceKernelSendNotificationRequest(0, &n, sizeof(n), 0);
}

double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

void lg(const char *fmt, ...)
{
    if (!g_log)
        return;
    va_list a;
    va_start(a, fmt);
    fprintf(g_log, "[%.3f] ", now_s());
    vfprintf(g_log, fmt, a);
    fputc('\n', g_log);
    fflush(g_log);
    va_end(a);
}

static int udp_bind(int port)
{
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof(a)))
    {
        if (s >= 0)
            close(s);
        return -1;
    }
    return s;
}

static void udp_send(int port, const char *m)
{
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    if (s >= 0)
    {
        sendto(s, m, strlen(m), 0, (struct sockaddr *)&a, sizeof(a));
        close(s);
    }
}

/* VI-Patch's player holds 9118 while it runs; "stop" on 9112 ends it. */
static int take_over(void)
{
    int lock = udp_bind(9118);
    for (int i = 0; lock < 0 && i < 100; i++)
    {
        if (i % 10 == 0)
        {
            udp_send(9112, "stop");
            lg("VI-Patch's player holds 9118: stop sent");
        }
        usleep(100000);
        lock = udp_bind(9118);
    }
    return lock;
}

static int g_lock = -1, g_ctl = -1, g_svclog = -1;

static int ports_take(void)
{
    g_lock = take_over();
    if (g_lock < 0)
        return -1;
    g_ctl = udp_bind(9112), g_svclog = udp_bind(9119);
    lg("lock 9118 ok, control 9112 %s, service log 9119 %s", g_ctl >= 0 ? "ok" : "busy", g_svclog >= 0 ? "ok" : "busy");
    return 0;
}

static void ports_release(void)
{
    int *s[] = {&g_lock, &g_ctl, &g_svclog};
    for (int i = 0; i < 3; i++)
        if (*s[i] >= 0)
            close(*s[i]), *s[i] = -1;
}

/* One request to Payload Manager on this console: a POST with its request marker and an optional body. 0 when it
   answers 200. */
static int pldmgr_post(const char *path, const void *body, size_t len)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(8084), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    struct timeval tv = {10, 0};
    char b[512];
    if (s < 0)
        return -1;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    int n = snprintf(b, sizeof(b),
                     "POST %s HTTP/1.1\r\nHost: 127.0.0.1:8084\r\nX-PLDMGR-Request: 1\r\n"
                     "Content-Type: application/octet-stream\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
                     path, len);
    ssize_t got = -1;
    int sent = !connect(s, (struct sockaddr *)&a, sizeof(a)) && send(s, b, (size_t)n, 0) == n;
    for (size_t off = 0; sent && off < len;)
    {
        ssize_t k = send(s, (const char *)body + off, len - off, 0);
        sent = k > 0;
        off += sent ? (size_t)k : 0;
    }
    if (sent)
        got = recv(s, b, sizeof(b) - 1, 0);
    close(s);
    if (got <= 0)
    {
        lg("Payload Manager (127.0.0.1:8084) did not answer %s", path);
        return -1;
    }
    b[got] = 0;
    b[strcspn(b, "\r\n")] = 0;
    lg("Payload Manager %s: %s", path, b);
    return strstr(b, " 200") ? 0 : -1;
}

/* Starts VI-Patch's player (vi-radio.elf, the file g_player): straight to the ELF loader on 127.0.0.1:9021 when it
   listens (it often does not after rest mode), else through Payload Manager, which starts payloads only from its own
   storage (/data/pldmgr) or USB: its slot local/vi-radio, uploaded there first when it is missing. 0 when one took it. */
static char g_player[256] = "/data/vi-patch/vi-radio.elf";
static int start_player(void)
{
    FILE *f = fopen(g_player, "rb");
    long len = -1;
    if (f && !fseek(f, 0, SEEK_END))
        len = ftell(f);
    char *elf = len > 0 ? malloc((size_t)len) : NULL;
    if (!elf || fseek(f, 0, SEEK_SET) || fread(elf, 1, (size_t)len, f) != (size_t)len)
    {
        lg("no VI-Patch player at %s (player= in radio.txt)", g_player);
        if (f)
            fclose(f);
        free(elf);
        return -1;
    }
    fclose(f);
    int rc = -1, s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(9021), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    if (s >= 0 && !connect(s, (struct sockaddr *)&a, sizeof(a)))
    {
        long off = 0;
        for (ssize_t k; off < len && (k = send(s, elf + off, (size_t)(len - off), 0)) > 0;)
            off += k;
        rc = off == len ? 0 : -1;
        lg("VI-Patch's player %s the ELF loader (%ld of %ld bytes)", rc ? "not fully sent to" : "sent to", off, len);
    }
    if (s >= 0)
        close(s);
    if (rc && pldmgr_post("/loadpayload:local/vi-radio", NULL, 0))
        rc = pldmgr_post("/manage:upload?filename=vi-radio.elf&mode=replace", elf, (size_t)len)
                 ? -1
                 : pldmgr_post("/loadpayload:local/vi-radio", NULL, 0);
    else
        rc = 0;
    free(elf);
    return rc;
}

/* Rest mode ends the speaker service VI-Patch's player put into SceShellUI, and VI-Patch starts no new player while
   viradio holds its lock port. When the service does not answer: hand the ports back, start VI-Patch's player (it
   injects the service when none answers; player= in radio.txt, default /data/vi-patch/vi-radio.elf), and take over
   again as at start. 0 when the service answers again. */
static int config_volume(void);
static int restore_service(void)
{
    lg("speaker service not answering (rest mode?): bringing it back");
    config_volume(); /* player= may have changed */
    audio_reopen();
    ports_release(); /* rest mode can leave these dead too */
    int ok = audio_service_alive();
    if (ok)
        lg("only viradio's socket had died");
    else if (!start_player())
        for (int i = 0; i < 40 && !(ok = audio_service_alive()); i++)
            usleep(250000); /* the player injects the service and waits for its PONG */
    if (ports_take())
    {
        lg("port 9118 stays busy after the restart");
        return -1;
    }
    if (!ok)
        return -1;
    audio_reconnect(config_volume());
    lg("speaker service back");
    return 0;
}

/* radio.txt (VI-Patch's file): volume=0..100, and ours: loudness=<LUFS every song is levelled to>, wheel_refresh=0
   (no live label in the open wheel: label_refresh hops to the neighbouring station for about 0.25 s to do it),
   player=<VI-Patch's vi-radio.elf, started to bring the speaker service back after rest mode> */
static int g_wheel_refresh = 1;
static int config_volume(void)
{
    int v = 70;
    char l[128];
    FILE *f = fopen("/data/vi-patch/radio/radio.txt", "r");
    while (f && fgets(l, sizeof(l), f))
        if (!strncmp(l, "volume=", 7))
            v = atoi(l + 7);
        else if (!strncmp(l, "loudness=", 9))
            audio_target(atof(l + 9));
        else if (!strncmp(l, "wheel_refresh=", 14))
            g_wheel_refresh = atoi(l + 14) != 0;
        else if (!strncmp(l, "player=/data/", 13))
        {
            snprintf(g_player, sizeof(g_player), "%s", l + 7);
            g_player[strcspn(g_player, "\r\n")] = 0;
        }
    if (f)
        fclose(f);
    return v < 0 ? 0 : v > 100 ? 100 : v;
}

/* commands on 9112: next | prev | vol N | status (reply) | quit. VI-Patch's pause / resume / stop / mode are
   ignored: viradio follows the game itself. */
/* One L3 + D-pad press can arrive twice: viradio reads the combo itself (VI-Patch only sends next / prev while the
   player sits in a vehicle, so on foot nothing came) and VI-Patch still sends it in a car. Same direction within
   0.4 s = the same press. */
static double g_skip_t;
static int g_label_now; /* a skip changed the song: show it in the wheel label at once */
static int g_skip_dir;
static void skip(int dir, const char *from)
{
    double t = now_s();
    if (dir == g_skip_dir && t - g_skip_t < 0.4)
        return;
    g_skip_t = t, g_skip_dir = dir;
    audio_skip(dir);
    g_label_now = 1;
    lg("%s: %s song", from, dir > 0 ? "next" : "previous");
}

static int control(int s)
{
    char c[128];
    struct sockaddr_in from;
    socklen_t fl = sizeof(from);
    ssize_t n;
    while ((n = recvfrom(s, c, sizeof(c) - 1, MSG_DONTWAIT, (struct sockaddr *)&from, &fl)) > 0)
    {
        c[n] = 0;
        while (n && (c[n - 1] == '\n' || c[n - 1] == '\r'))
            c[--n] = 0;
        if (!strncmp(c, "next", 4))
            skip(1, "ctl");
        else if (!strncmp(c, "prev", 4))
            skip(-1, "ctl");
        else if (!strncmp(c, "vol", 3))
            audio_volume(atoi(c + 3)), lg("ctl %s", c);
        else if (!strncmp(c, "status", 6))
        {
            char a[400];
            int m = snprintf(a, sizeof(a), "viradio %s %d/%d %s", VERSION, audio_index() + 1, audio_count(), audio_title());
            sendto(s, a, (size_t)m, 0, (struct sockaddr *)&from, fl);
        }
        else if (!strncmp(c, "quit", 4))
            return 1;
        else
            lg("ctl ignored: %s", c);
    }
    return 0;
}

static void service_log(int s)
{
    char b[600];
    ssize_t n;
    while (s >= 0 && (n = recv(s, b, sizeof(b) - 1, MSG_DONTWAIT)) > 0)
    {
        b[n] = 0;
        if (b[n - 1] == '\n')
            b[n - 1] = 0;
        lg("%s", b);
    }
}

/* ---- the radio's behaviour */
static float dist(const float a[3], const float b[3])
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

typedef struct
{
    Gta g;
    int attached;
    double next_attach;
    double custom_since;   /* Custom on in the player's car since (0 = not) */
    uint64_t car;          /* the car whose radio plays Custom (kept after the player gets out) */
    uint32_t car_eid;
    double changing_since;  /* getting in or out of that car since (0 = not) */
    int inside;             /* at the last look the player sat in that car with Custom on */
    int on_foot;            /* listening on foot (headphones) was logged */
    uint32_t pad;           /* buttons held at the last look */
    double rate_t;          /* game clock speed, measured every 0.25 s */
    uint32_t rate_ms;
    float rate;
    int mode;
    float gain, lpf;        /* last audible settings */
    float last_d;
    double next_label;
    int label_on;           /* the radio was on when the label was last written */
    int on_seen;            /* the radio's on state, and since when it holds */
    double on_seen_t;
} Radio;

static void decide(Radio *r, const State *s)
{
    double t = now_s();
    int tuned = s->ok && s->custom && s->on; /* the player's radio plays Custom: in a car, or on foot */
    if (tuned && !r->custom_since)
        r->custom_since = t;
    if (!tuned)
        r->custom_since = 0;
    /* getting in or out of the car that plays Custom: leaving, the game drops the station a moment before the
       vehicle; getting in, it sets the station a moment before the radio comes on. The radio switched off in the
       car looks like getting in (station Custom, radio off), but the player was already inside: stop at once */
    int switched_off = r->inside && s->ok && s->veh == r->car && s->custom && !s->on;
    int changing = r->car && s->ok && s->veh == r->car && !tuned && (!s->cur || s->custom) && !switched_off;
    r->inside = tuned && s->veh && s->veh == r->car;
    if (!changing)
        r->changing_since = 0;
    else if (!r->changing_since)
        r->changing_since = t;
    int mode = AUDIO_AWAY;
    float gain = 0, lpf = 20000;
    if (!tuned)
        r->on_foot = 0;
    if (tuned && ((s->veh && r->car == s->veh) || t - r->custom_since >= 0.3))
    {
        /* short wait when tuning in from the wheel, which retunes while it hovers (scrolling past Custom stays
           silent); none when getting back into the car that still plays it */
        if (s->veh && r->car != s->veh)
            lg("in car %#lx with Custom on", (unsigned long)s->veh);
        if (!s->veh && !r->on_foot)
            lg("Custom on foot");
        r->on_foot = !s->veh;
        if (s->veh)
            r->car = s->veh, r->car_eid = s->veh_eid;
        mode = AUDIO_LISTEN, gain = 1;
    }
    else if (changing && t - r->changing_since < 2)
    {
        /* keep sounding as before until the game settles */
        mode = r->mode == AUDIO_HOLD ? AUDIO_LISTEN : r->mode, gain = r->gain, lpf = r->lpf;
    }
    else if (r->car && s->ok && !s->veh && !tuned)
    {
        /* on foot next to the car that played Custom: it keeps playing from there */
        float cp[3];
        if (!s->ped_ok || entity_pos(&r->g, r->car, r->car_eid, cp))
        {
            lg("car gone: radio out of earshot");
            r->car = 0;
        }
        else
        {
            float d = dist(s->ped, cp), near = d < 1.5f ? 0 : d - 1.5f;
            float fade = d < 35 ? 1 : d > 60 ? 0 : (60 - d) / 25;
            gain = 0.7f / (1 + near / 8) * fade;
            lpf = 2800 - (d > 40 ? 40 : d) * 40;
            if (fabsf(d - r->last_d) > 3)
                lg("outside, %.0f m from the car: gain %.2f, low-pass %.0f Hz", d, gain, lpf), r->last_d = d;
            if (fade > 0)
                mode = AUDIO_LISTEN;
        }
    }
    else if (r->car && s->veh && s->veh != r->car)
    {
        lg("in another vehicle: the old car's radio is out of earshot");
        r->car = 0;
    }
    else if (r->car && s->veh == r->car && !tuned)
    {
        lg("radio off or another station in the car");
        r->car = 0;
    }
    if (s->paused == 1 && (r->mode == AUDIO_LISTEN || r->mode == AUDIO_HOLD))
        mode = AUDIO_HOLD;
    r->mode = mode;
    if (mode == AUDIO_LISTEN)
        r->gain = gain, r->lpf = lpf;
    audio_set(mode, gain, lpf);
}

int main(void)
{
    syscall(SYS_thr_set_name, -1, "viradio.elf");
    mkdir(DIR_, 0777);
    {   /* keep earlier runs (tests span restarts); start over past 1 MB */
        struct stat st;
        g_log = fopen(DIR_ "/viradio.log", !stat(DIR_ "/viradio.log", &st) && st.st_size > (1 << 20) ? "w" : "a");
    }
    lg("viradio %s", VERSION);
    if (ports_take())
    {
        lg("port 9118 stays busy: another player runs, giving up");
        notify("viradio: another radio player is running");
        return 1;
    }
    /* VI-Patch's player puts the speaker service into SceShellUI; without one (viradio started first, or after rest
       mode) viradio starts that player itself, every 30 s until it answers */
    for (int i = 0; !audio_service_alive(); i++)
    {
        if (i == 5 || (i > 5 && i % 30 == 5))
            restore_service();
        else
            sleep(1);
    }
    int n = audio_init(config_volume());
    lg("%d songs, volume %d", n, config_volume());
    if (!n)
    {
        notify("viradio: no music in /data/vi-patch/radio or USB:/radio");
        return 1;
    }
    Radio r = {.mode = AUDIO_AWAY};
    double next_state = 0, next_check = 0;
    for (;;)
    {
        double t = now_s();
        if (g_ctl >= 0 && control(g_ctl))
            break;
        service_log(g_svclog);
        if (t >= next_check)
        {
            /* listening pings the service all the time; otherwise ask every 2 s. A failed restore is tried again
               every minute, with one notification per outage */
            static int told;
            next_check = t + 2;
            if (audio_service_silent() > 2)
                audio_service_alive();
            if (audio_service_silent() <= 6)
                told = 0;
            else if (restore_service())
            {
                if (!told)
                    notify("viradio: the speaker service did not come back (viradio.log)");
                told = 1;
                next_check = t + 60;
            }
        }
        if (t >= next_state)
        {
            next_state = t + 0.05;
            State s = {0};
            if (r.attached && !gta_alive(&r.g))
            {
                lg("GTA VI closed");
                r.attached = 0;
                r.car = 0;
            }
            if (!r.attached && t >= r.next_attach)
            {
                r.next_attach = t + 2;
                if (!gta_attach(&r.g))
                {
                    r.attached = !strcmp(r.g.version, GTA_VERSION);
                    lg("GTA VI %s %s pid %d base %#lx: %s", r.g.title, r.g.version, (int)r.g.pid,
                       (unsigned long)r.g.base, r.attached ? "following it" : "unknown version, idle");
                    if (!r.attached)
                        r.next_attach = t + 60;
                }
            }
            if (r.attached)
            {
                state_read(&r.g, &s);
                static int no_emitter;
                if (s.no_emitter != no_emitter && s.custom)
                    lg(s.no_emitter ? "radio on byte set on Custom, but no playing emitter (the wheel shows off): "
                                      "treated as off"
                                    : "playing emitter back: radio on");
                no_emitter = s.no_emitter && s.custom;
                label_refresh_step(&r.g, s.cur, t);
                if (label_refresh_hides(s.cur))
                    s.custom = 1; /* our own hop to the neighbour: keep playing Custom */
            }
            decide(&r, &s);
            /* the player's radio plays Custom; the radio wheel is open (it slows the game to 1/10; slow-motion
               abilities set the same bit) */
            int tuned = 0, wheel = 0;
            if (r.attached)
            {
                /* L3 + D-pad Right / Left: next / previous song, while the player's radio plays Custom; with the
                   radio wheel open on Custom also R2 / L2 (the wheel's L1 / R1 change station) */
                tuned = s.ok && s.custom && s.on && s.paused != 1;
                uint32_t h = s.pad, was = r.pad;
                if (t - r.rate_t >= 0.25)
                {
                    r.rate = r.rate_t ? (float)((s.clock - r.rate_ms) / 1000.0 / (t - r.rate_t)) : 1;
                    r.rate_t = t, r.rate_ms = s.clock;
                }
                wheel = s.wheel && r.rate > 0.04f && r.rate < 0.2f;
                if (tuned && (h & 0x2200) == 0x2200 && (was & 0x2200) != 0x2200)
                    skip(1, "pad");
                if (tuned && (h & 0x8200) == 0x8200 && (was & 0x8200) != 0x8200)
                    skip(-1, "pad");
                if (tuned && wheel && (h & 0x2) && !(was & 0x2))
                    skip(1, "wheel R2");
                if (tuned && wheel && (h & 0x1) && !(was & 0x1))
                    skip(-1, "wheel L2");
                r.pad = h;
            }
            /* like the game's own stations, the label shows the song only while the radio is on (any station). The on
               state flickers while a car is entered or left and during a refresh's hop: follow it once it has held
               0.5 s, and never mid-refresh */
            if (s.on != r.on_seen)
                r.on_seen = s.on, r.on_seen_t = t;
            int label_on = t - r.on_seen_t >= 0.5 && !label_refresh_busy() ? r.on_seen : r.label_on;
            if (r.attached && (t >= r.next_label || g_label_now || label_on != r.label_on))
            {
                g_label_now = 0;
                static const char hint[] = "~n~~INPUT_SCRIPT_LT~ ~INPUT_SCRIPT_RT~ Skip song";
                char title[200], text[400];
                r.next_label = t + 1;
                if (audio_onair(title, sizeof(title), NULL, 0) >= 0)
                {
                    /* the label holds 0x13F bytes: shorten the title, never the hint */
                    int room = 0x13F - (int)(sizeof(STATION "~n~") - 1) - (int)(sizeof(hint) - 1);
                    if ((int)strlen(title) > room)
                    {
                        int n = room;
                        while (n > 0 && ((unsigned char)title[n] & 0xC0) == 0x80)
                            n--;
                        title[n] = 0;
                    }
                    if (label_on)
                        snprintf(text, sizeof(text), STATION "~n~%s%s", title, hint);
                    else
                        snprintf(text, sizeof(text), STATION);
                    r.label_on = label_on;
                    /* new text while the wheel shows Custom: the open wheel keeps the label it built, rebuild it */
                    if (label_set(&r.g, text) && tuned && wheel && g_wheel_refresh)
                        label_refresh(&r.g, t);
                }
                label_icon(&r.g);
            }
        }
        audio_pump();
        usleep(4000);
    }
    audio_set(AUDIO_AWAY, 0, 20000);
    audio_pump();
    if (r.attached)
        label_restore(&r.g);
    lg("quit");
    ports_release();
    return 0;
}
