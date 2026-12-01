#include "audio.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <math.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <sys/stat.h>

#include "log.h"

/* ---- decoders: dr_mp3 / dr_flac / dr_wav (mackron/dr_libs, public domain or MIT-0), stb_vorbis (public domain) */
#define DR_MP3_IMPLEMENTATION
#include "../third_party/dr_mp3.h"
#define DR_FLAC_IMPLEMENTATION
#include "../third_party/dr_flac.h"
#define DR_WAV_IMPLEMENTATION
#include "../third_party/dr_wav.h"
#include "../third_party/stb_vorbis.c"

typedef struct
{
    int kind; /* 1 mp3, 2 flac, 3 wav, 4 ogg */
    unsigned rate, ch;
    drmp3 mp3;
    drflac *flac;
    drwav wav;
    stb_vorbis *ogg;
} Dec;

static int ext_is(const char *p, const char *e)
{
    size_t n = strlen(p), m = strlen(e);
    return n > m && !strcasecmp(p + n - m, e);
}

static int is_audio(const char *p)
{
    return ext_is(p, ".mp3") || ext_is(p, ".flac") || ext_is(p, ".wav") || ext_is(p, ".ogg");
}

static Dec *dec_open(const char *path)
{
    Dec *d = calloc(1, sizeof(*d));
    if (!d)
        return NULL;
    if (ext_is(path, ".mp3") && drmp3_init_file(&d->mp3, path, NULL))
        d->kind = 1, d->rate = d->mp3.sampleRate, d->ch = d->mp3.channels;
    else if (ext_is(path, ".flac") && (d->flac = drflac_open_file(path, NULL)))
        d->kind = 2, d->rate = d->flac->sampleRate, d->ch = d->flac->channels;
    else if (ext_is(path, ".wav") && drwav_init_file(&d->wav, path, NULL))
        d->kind = 3, d->rate = d->wav.sampleRate, d->ch = d->wav.channels;
    else if (ext_is(path, ".ogg"))
    {
        int err = 0;
        if ((d->ogg = stb_vorbis_open_filename(path, &err, NULL)))
        {
            stb_vorbis_info i = stb_vorbis_get_info(d->ogg);
            d->kind = 4, d->rate = i.sample_rate, d->ch = (unsigned)i.channels;
        }
    }
    if (!d->kind || !d->rate || !d->ch || d->ch > 8)
    {
        free(d);
        return NULL;
    }
    return d;
}

/* float, full scale 1.0: loud masters peak above full scale, and the gain comes before any clipping */
static long dec_read(Dec *d, float *buf, long frames)
{
    switch (d->kind)
    {
    case 1: return (long)drmp3_read_pcm_frames_f32(&d->mp3, (drmp3_uint64)frames, buf);
    case 2: return (long)drflac_read_pcm_frames_f32(d->flac, (drflac_uint64)frames, buf);
    case 3: return (long)drwav_read_pcm_frames_f32(&d->wav, (drwav_uint64)frames, buf);
    case 4: return (long)stb_vorbis_get_samples_float_interleaved(d->ogg, (int)d->ch, buf, (int)(frames * d->ch));
    }
    return 0;
}

static uint64_t dec_length(Dec *d)
{
    switch (d->kind)
    {
    case 1: return drmp3_get_pcm_frame_count(&d->mp3);
    case 2: return d->flac->totalPCMFrameCount;
    case 3: return d->wav.totalPCMFrameCount;
    case 4: return stb_vorbis_stream_length_in_samples(d->ogg);
    }
    return 0;
}

static int dec_seek(Dec *d, uint64_t frame)
{
    switch (d->kind)
    {
    case 1: return drmp3_seek_to_pcm_frame(&d->mp3, frame) ? 0 : -1;
    case 2: return drflac_seek_to_pcm_frame(d->flac, frame) ? 0 : -1;
    case 3: return drwav_seek_to_pcm_frame(&d->wav, frame) ? 0 : -1;
    case 4: return stb_vorbis_seek(d->ogg, (unsigned)frame) ? 0 : -1;
    }
    return -1;
}

static void dec_close(Dec *d)
{
    if (!d)
        return;
    switch (d->kind)
    {
    case 1: drmp3_uninit(&d->mp3); break;
    case 2: drflac_close(d->flac); break;
    case 3: drwav_uninit(&d->wav); break;
    case 4: stb_vorbis_close(d->ogg); break;
    }
    free(d);
}

/* ---- the speaker service (VI-Patch's vi_radio_svc in SceShellUI) */
#define PKT 512                  /* stereo frames per packet */
#define HIGH (48000 * 3 / 10)    /* keep about 0.3 s queued: gain changes reach the ear within that */

struct hdr
{
    char magic[4];
    uint8_t type, flags;
    uint16_t reserved;
    uint32_t seq;
};
enum { P_BEGIN = 1, P_PCM, P_END, P_PING, P_VOLUME, P_PAUSE, P_RESUME, P_FLUSH };

static int g_sock = -1;
static struct sockaddr_in g_svc;
static uint32_t g_seq;

static void open_socket(void)
{
    if (g_sock >= 0)
        return;
    g_sock = socket(AF_INET, SOCK_DGRAM, 0);
    struct timeval tv = {0, 100 * 1000};
    setsockopt(g_sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    memset(&g_svc, 0, sizeof(g_svc));
    g_svc.sin_family = AF_INET;
    g_svc.sin_port = htons(9110);
    g_svc.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
}

static void pkt(uint8_t type, const void *data, int bytes)
{
    open_socket();
    static uint8_t b[sizeof(struct hdr) + PKT * 4];
    struct hdr h = {{'V', 'R', 'A', 'D'}, type, 0, 0, g_seq++};
    memcpy(b, &h, sizeof(h));
    if (bytes)
        memcpy(b + sizeof(h), data, (size_t)bytes);
    sendto(g_sock, b, sizeof(h) + (size_t)bytes, 0, (struct sockaddr *)&g_svc, sizeof(g_svc));
}

static double g_pong_t; /* when the service last answered */

/* frames queued in the service, -1 = no answer */
static long ping(void)
{
    char r[80];
    pkt(P_PING, NULL, 0);
    for (int i = 0; i < 4; i++)
    {
        ssize_t n = recv(g_sock, r, sizeof(r) - 1, 0);
        if (n <= 0)
            return -1;
        r[n] = 0;
        if (n > 5 && !memcmp(r, "PONG ", 5))
        {
            g_pong_t = now_s();
            return strtol(r + 5, NULL, 10);
        }
    }
    return -1;
}

int audio_service_alive(void)
{
    return ping() >= 0;
}

double audio_service_silent(void)
{
    return g_pong_t ? now_s() - g_pong_t : 0;
}

void audio_reopen(void)
{
    if (g_sock >= 0)
        close(g_sock);
    g_sock = -1;
    open_socket();
}

void audio_volume(int v)
{
    uint32_t u = v < 0 ? 0 : v > 100 ? 100 : (uint32_t)v;
    pkt(P_VOLUME, &u, 4);
}

/* ---- playlist */
#define MAXT 4096
typedef struct
{
    char *path;
    double dur; /* seconds, 0 = not known yet, < 0 = unreadable */
    double lufs; /* integrated loudness, 0 = not measured yet, < -99 = could not */
    long size;
} Track;

static Track g_t[MAXT];
static int g_n;

static void scan(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return;
    struct dirent *e;
    while ((e = readdir(d)) && g_n < MAXT)
    {
        if (e->d_name[0] == '.' || !is_audio(e->d_name))
            continue;
        char p[600];
        snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
        g_t[g_n++].path = strdup(p);
    }
    closedir(d);
}

static int by_path(const void *a, const void *b)
{
    return strcmp(((const Track *)a)->path, ((const Track *)b)->path);
}

static double track_dur(int i)
{
    if (g_t[i].dur == 0)
    {
        Dec *d = dec_open(g_t[i].path);
        uint64_t n = d ? dec_length(d) : 0;
        g_t[i].dur = d && n && n != (uint64_t)-1 ? (double)n / d->rate : -1;
        dec_close(d);
    }
    return g_t[i].dur;
}

/* ---- now playing + resampler state */
static int g_cur = -1;     /* track index */
static Dec *g_dec;
static double g_pos;       /* seconds into the current track (source side) */
static float g_in[4096 * 8];
static long g_in_n, g_in_i;
static float g_a[2], g_b[2]; /* resampler: frames around the read point */
static double g_frac, g_step;
static char g_title[256];
static float track_level(int i);
static float g_level, g_level0; /* the current song's level gain (now, and at the end of the last packet) */

static void set_title(void)
{
    const char *p = g_cur >= 0 ? g_t[g_cur].path : "";
    const char *b = strrchr(p, '/');
    snprintf(g_title, sizeof(g_title), "%s", b ? b + 1 : p);
    char *dot = strrchr(g_title, '.');
    if (dot)
        *dot = 0;
}

const char *audio_title(void) { return g_title; }
int audio_index(void) { return g_cur; }
int audio_count(void) { return g_n; }

static void close_track(void)
{
    dec_close(g_dec);
    g_dec = NULL;
    g_in_n = g_in_i = 0;
}

/* opens g_cur at g_pos seconds; skips unreadable tracks */
static void open_track(void)
{
    for (int tries = 0; tries < g_n; tries++)
    {
        close_track();
        g_dec = dec_open(g_t[g_cur].path);
        if (g_dec)
        {
            double t0 = now_s();
            if (g_pos > 0.5 && dec_seek(g_dec, (uint64_t)(g_pos * g_dec->rate)))
                g_pos = 0, dec_seek(g_dec, 0);
            set_title();
            g_level = g_level0 = track_level(g_cur); /* a new song starts at its own level */
            g_step = g_dec->rate / 48000.0;
            g_frac = 1.0; /* fetch two frames before the first output */
            lg("track %d/%d \"%s\" at %.1f s (%u Hz, %u ch, %.1f s long, open %.0f ms)", g_cur + 1, g_n, g_title, g_pos,
               g_dec->rate, g_dec->ch, track_dur(g_cur), (now_s() - t0) * 1000);
            return;
        }
        lg("cannot open %s: skipped", g_t[g_cur].path);
        g_t[g_cur].dur = -1;
        g_cur = (g_cur + 1) % g_n;
        g_pos = 0;
    }
}

/* one source frame as stereo float; at the end of a track the next one starts */
static void next_frame(float out[2])
{
    for (int guard = 0; g_in_i >= g_in_n && guard < 4; guard++)
    {
        if (!g_dec)
            open_track();
        long want = (long)(sizeof(g_in) / sizeof(g_in[0]) / (g_dec ? g_dec->ch : 2));
        if (want > 4096)
            want = 4096;
        g_in_n = g_dec ? dec_read(g_dec, g_in, want) : 0;
        g_in_i = 0;
        if (g_in_n <= 0)
        {
            g_in_n = 0;
            g_cur = (g_cur + 1) % g_n;
            g_pos = 0;
            open_track();
        }
    }
    if (g_in_i >= g_in_n)
    {
        out[0] = out[1] = 0;
        return;
    }
    const float *f = g_in + g_in_i * g_dec->ch;
    out[0] = f[0] * 32768.0f;
    out[1] = (g_dec->ch > 1 ? f[1] : f[0]) * 32768.0f;
    g_in_i++;
    g_pos += 1.0 / g_dec->rate;
}

/* moves the broadcast forward by sec seconds without decoding */
static void advance(double sec)
{
    if (g_cur < 0 || sec <= 0)
        return;
    double total = 0;
    int known = 1;
    for (int i = 0; i < g_n && known; i++)
        if (g_t[i].dur > 0)
            total += g_t[i].dur;
        else if (g_t[i].dur == 0)
            known = 0;
    if (known && total > 1 && sec > total)
        sec = fmod(sec, total);
    for (int guard = 0; sec > 0 && guard < 100000; guard++)
    {
        double d = track_dur(g_cur);
        if (d <= 0)
            d = 0; /* unreadable: skip */
        double rem = d - g_pos;
        if (sec < rem)
        {
            g_pos += sec;
            break;
        }
        sec -= rem > 0 ? rem : 0;
        g_cur = (g_cur + 1) % g_n;
        g_pos = 0;
    }
    close_track();
}

/* ---- DSP state */
static float g_gain, g_gain_t;          /* actual, target */
static float g_fc = 20000, g_fc_t = 20000;
static float g_z[2][2];                 /* biquad state per channel */
static int g_mode = AUDIO_AWAY, g_mode_out = -1;
static double g_away_since;
static int g_started;                   /* the broadcast has a position */

void audio_set(int mode, float gain, float lpf_hz)
{
    g_mode = mode;
    g_gain_t = gain < 0 ? 0 : gain > 1 ? 1 : gain;
    g_fc_t = lpf_hz < 200 ? 200 : lpf_hz > 20000 ? 20000 : lpf_hz;
}

/* RBJ low-pass, Q 0.707, transposed direct form II */
static void lowpass(float *x, int n, float fc)
{
    if (fc >= 19000)
    {
        g_z[0][0] = g_z[0][1] = g_z[1][0] = g_z[1][1] = 0;
        return;
    }
    float w = 2.0f * (float)M_PI * fc / 48000.0f, c = cosf(w), al = sinf(w) / (2.0f * 0.7071f);
    float a0 = 1 + al, b0 = (1 - c) / 2 / a0, b1 = (1 - c) / a0, b2 = b0, a1 = -2 * c / a0, a2 = (1 - al) / a0;
    for (int ch = 0; ch < 2; ch++)
    {
        float z1 = g_z[ch][0], z2 = g_z[ch][1];
        for (int i = 0; i < n; i++)
        {
            float in = x[2 * i + ch], out = b0 * in + z1;
            z1 = b1 * in - a1 * out + z2;
            z2 = b2 * in - a2 * out;
            x[2 * i + ch] = out;
        }
        g_z[ch][0] = z1, g_z[ch][1] = z2;
    }
}

static void send_packet(void)
{
    static float f[PKT * 2];
    static int16_t s[PKT * 2];
    for (int k = 0; k < PKT; k++)
    {
        while (g_frac >= 1.0)
        {
            g_a[0] = g_b[0], g_a[1] = g_b[1];
            next_frame(g_b);
            g_frac -= 1.0;
        }
        float t = (float)g_frac;
        f[2 * k] = g_a[0] + (g_b[0] - g_a[0]) * t;
        f[2 * k + 1] = g_a[1] + (g_b[1] - g_a[1]) * t;
        g_frac += g_step;
    }
    /* filter cut-off and gain glide towards their targets (about 0.15 s and 0.12 s) */
    g_fc += (g_fc_t - g_fc) * 0.07f;
    if (fabsf(g_fc_t - g_fc) < 5)
        g_fc = g_fc_t;
    lowpass(f, PKT, g_fc);
    /* the song's level gain glides too (a measurement can land mid-song) */
    g_level += (track_level(g_cur) - g_level) * 0.02f;
    float g0 = g_gain * g_level0, g1g = g_gain + (g_gain_t - g_gain) * 0.085f;
    if (fabsf(g_gain_t - g1g) < 0.0005f)
        g1g = g_gain_t;
    float g1 = g1g * g_level;
    g_level0 = g_level;
    for (int k = 0; k < PKT; k++)
    {
        float g = g0 + (g1 - g0) * k / PKT;
        for (int c = 0; c < 2; c++)
        {
            float v = f[2 * k + c] * g;
            s[2 * k + c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
    }
    g_gain = g1g;
    pkt(P_PCM, s, PKT * 4);
}

/* ---- loudness levelling (ITU-R BS.1770 / EBU R128 integrated loudness, measured once per song and cached) */
#define LOUD_CACHE "/data/viradio/loudness.txt"
static double g_target = -16;      /* LUFS every song is brought to */
static float g_level = 1, g_level0 = 1;

static float track_level(int i)
{
    double l = i >= 0 && i < g_n ? g_t[i].lufs : 0;
    if (l > -99 && l < 0)
    {
        double db = g_target - l;
        return (float)pow(10, (db < -24 ? -24 : db > 6 ? 6 : db) / 20);
    }
    /* not measured yet: the typical modern master (about -8 LUFS) */
    return (float)pow(10, (g_target + 8) / 20);
}

/* K-weighting (two biquads, BS.1770 at any sample rate, as libebur128), 100 ms sums, 400 ms blocks, gates -70 / -10.
 * Runs in the main loop a chunk at a time (meter_step): a second thread hung the payload's main loop (2026-12-01). */
typedef struct
{
    int track;          /* -1 = idle */
    Dec *d;
    double pb[3], pa[3], ha[3], z[2][4], acc, *sub, t0;
    unsigned ch, hop, in_hop;
    size_t nsub, cap;
    long total;
} Meter;
static Meter g_m = {.track = -1};
static int g_measured;

static double gated_loudness(const double *sub, size_t nsub)
{
    double sum = 0, gated = 0;
    size_t nb = 0, ng = 0;
    for (size_t i = 3; i < nsub; i++)
    {
        double p = (sub[i] + sub[i - 1] + sub[i - 2] + sub[i - 3]) / 4;
        if (-0.691 + 10 * log10(p + 1e-20) > -70)
            sum += p, nb++;
    }
    if (!nb)
        return -100;
    double rel = -0.691 + 10 * log10(sum / nb) - 10;
    for (size_t i = 3; i < nsub; i++)
    {
        double p = (sub[i] + sub[i - 1] + sub[i - 2] + sub[i - 3]) / 4, l = -0.691 + 10 * log10(p + 1e-20);
        if (l > -70 && l > rel)
            gated += p, ng++;
    }
    return ng ? -0.691 + 10 * log10(gated / ng) : -100;
}

static int meter_open(int i)
{
    Meter *m = &g_m;
    memset(m, 0, sizeof(*m));
    m->track = i;
    m->t0 = now_s();
    if (!(m->d = dec_open(g_t[i].path)))
        return -1;
    double fs = m->d->rate, K, Vh, Vb, a0;
    K = tan(M_PI * 1681.974450955533 / fs), Vh = pow(10, 3.999843853973347 / 20), Vb = pow(Vh, 0.4996667741545416);
    a0 = 1 + K / 0.7071752369554196 + K * K;
    m->pb[0] = (Vh + Vb * K / 0.7071752369554196 + K * K) / a0, m->pb[1] = 2 * (K * K - Vh) / a0;
    m->pb[2] = (Vh - Vb * K / 0.7071752369554196 + K * K) / a0;
    m->pa[1] = 2 * (K * K - 1) / a0, m->pa[2] = (1 - K / 0.7071752369554196 + K * K) / a0;
    K = tan(M_PI * 38.13547087602444 / fs), a0 = 1 + K / 0.5003270373238773 + K * K;
    m->ha[1] = 2 * (K * K - 1) / a0, m->ha[2] = (1 - K / 0.5003270373238773 + K * K) / a0;
    m->ch = m->d->ch > 2 ? 2 : m->d->ch;
    m->hop = (unsigned)(fs / 10);
    return 0;
}

static void meter_finish(void)
{
    Meter *m = &g_m;
    int i = m->track;
    double dur = m->d ? (double)m->total / m->d->rate : 0, l = m->d ? gated_loudness(m->sub, m->nsub) : -100;
    dec_close(m->d);
    free(m->sub);
    g_t[i].lufs = l;
    if (dur > 0)
        g_t[i].dur = dur;
    FILE *f = fopen(LOUD_CACHE, "a");
    if (f)
    {
        fprintf(f, "%.2f %.3f %ld %s\n", l, dur, g_t[i].size, g_t[i].path);
        fclose(f);
    }
    if (++g_measured <= 3 || g_measured % 20 == 0)
        lg("loudness: %.1f LUFS (%.1f s) %s", l, now_s() - m->t0, g_t[i].path);
    memset(m, 0, sizeof(*m));
    m->track = -1;
}

/* one chunk of the next song without a loudness value, starting with the one on air */
static void meter_step(void)
{
    static float buf[2048 * 8];
    Meter *m = &g_m;
    if (m->track < 0)
    {
        for (int k = 0; k < g_n && m->track < 0; k++)
        {
            int i = ((g_cur < 0 ? 0 : g_cur) + k) % g_n;
            if (g_t[i].lufs == 0 && meter_open(i))
                meter_finish(); /* unreadable: stored as -100 */
            else if (g_t[i].lufs == 0)
                break;
        }
        if (m->track < 0)
            return;
    }
    long n = dec_read(m->d, buf, 2048);
    if (n <= 0)
    {
        meter_finish();
        return;
    }
    m->total += n;
    for (long i = 0; i < n; i++)
    {
        for (unsigned c = 0; c < m->ch; c++)
        {
            double x = buf[i * m->d->ch + c], *z = m->z[c];
            double y1 = m->pb[0] * x + z[0];
            z[0] = m->pb[1] * x - m->pa[1] * y1 + z[1];
            z[1] = m->pb[2] * x - m->pa[2] * y1;
            double y2 = y1 + z[2];
            z[2] = -2 * y1 - m->ha[1] * y2 + z[3];
            z[3] = y1 - m->ha[2] * y2;
            m->acc += y2 * y2;
        }
        if (++m->in_hop == m->hop)
        {
            if (m->nsub == m->cap)
            {
                size_t cap = m->cap ? m->cap * 2 : 4096;
                double *p = realloc(m->sub, cap * sizeof(*p));
                if (!p)
                {
                    meter_finish();
                    return;
                }
                m->sub = p, m->cap = cap;
            }
            m->sub[m->nsub++] = m->acc / m->hop * (m->ch == 1 ? 2 : 1); /* mono counts on both sides */
            m->acc = 0, m->in_hop = 0;
        }
    }
}

static long file_size(const char *p)
{
    struct stat st;
    return stat(p, &st) ? -1 : (long)st.st_size;
}

static void load_cache(void)
{
    FILE *f = fopen(LOUD_CACHE, "r");
    char line[700];
    int hit = 0;
    while (f && fgets(line, sizeof(line), f))
    {
        double l, dur;
        long size;
        int off = 0;
        if (sscanf(line, "%lf %lf %ld %n", &l, &dur, &size, &off) < 3 || !off)
            continue;
        line[strcspn(line, "\r\n")] = 0;
        for (int i = 0; i < g_n; i++)
            if (!strcmp(g_t[i].path, line + off) && g_t[i].size == size)
                g_t[i].lufs = l, g_t[i].dur = dur, hit++;
    }
    if (f)
        fclose(f);
    lg("loudness: %d of %d songs known from %s", hit, g_n, LOUD_CACHE);
}

void audio_target(double lufs)
{
    g_target = lufs < -40 ? -40 : lufs > -5 ? -5 : lufs;
}

static void start_broadcast(void)
{
    g_cur = rand() % g_n;
    double d = track_dur(g_cur);
    g_pos = d > 30 ? (rand() % 1000) / 1000.0 * (d - 20) : 0;
    g_started = 1;
    lg("broadcast starts at track %d, %.0f s in", g_cur + 1, g_pos);
}

/* back after a short time away (the wheel passing over other stations): decode and drop the missed audio from the
   open song instead of reopening and seeking it. -1 = not possible (no song open, too far, or past its end). */
static int skip_ahead(double sec)
{
    double d = g_cur >= 0 ? track_dur(g_cur) : 0;
    if (!g_dec || sec > 20 || d <= 0 || g_pos + sec > d - 1)
        return -1;
    long left = (long)(sec * g_dec->rate), buffered = g_in_n - g_in_i;
    if (left <= buffered)
        g_in_i += left;
    else
    {
        left -= buffered;
        g_in_n = g_in_i = 0;
        while (left > 0)
        {
            long n = dec_read(g_dec, g_in, left > 4096 ? 4096 : left);
            if (n <= 0)
                return -1;
            left -= n;
        }
    }
    g_pos += sec;
    return 0;
}

void audio_pump(void)
{
    if (!g_n)
        return;
    if (g_mode != g_mode_out)
    {
        int was = g_mode_out;
        g_mode_out = g_mode;
        if (g_mode == AUDIO_LISTEN)
        {
            if (!g_started)
                start_broadcast();
            else if (was == AUDIO_AWAY || was == -1)
            {
                double behind = now_s() - g_away_since;
                lg("listening again after %.1f s away", behind);
                if (skip_ahead(behind))
                    advance(behind); /* far, or past this song: reopen at the broadcast position */
                g_gain = 0;          /* fade in */
            }
            if (!g_dec)
            {
                open_track();
                g_gain = 0; /* new position: fade in */
                g_z[0][0] = g_z[0][1] = g_z[1][0] = g_z[1][1] = 0;
            }
            pkt(P_RESUME, NULL, 0);
        }
        else
        {
            pkt(P_PAUSE, NULL, 0);
            if (g_mode == AUDIO_AWAY)
            {
                pkt(P_FLUSH, NULL, 0);
                g_away_since = now_s(); /* the song stays open: a quick return just skips ahead (skip_ahead) */
            }
        }
        lg("mode %s", g_mode == AUDIO_LISTEN ? "listen" : g_mode == AUDIO_HOLD ? "hold" : "away");
    }
    meter_step();
    if (g_mode != AUDIO_LISTEN)
        return;
    for (int i = 0; i < 16; i++)
    {
        long q = ping();
        if (q < 0 || q >= HIGH)
            break;
        send_packet();
    }
}

static void name_of(int i, char *out, size_t n)
{
    const char *p = g_t[i].path, *b = strrchr(p, '/');
    snprintf(out, n, "%s", b ? b + 1 : p);
    char *dot = strrchr(out, '.');
    if (dot)
        *dot = 0;
}

/* the song on air now: the one playing, or where the broadcast has got to while nobody listens */
int audio_onair(char *title, size_t n, char *next, size_t nn)
{
    if (!g_n || g_cur < 0)
        return -1;
    int i = g_cur;
    if (g_mode_out == AUDIO_AWAY || g_mode_out == -1)
    {
        double sec = now_s() - g_away_since, pos = g_pos;
        for (int guard = 0; sec > 0 && guard < 2 * g_n; guard++)
        {
            double d = track_dur(i), rem = (d > 0 ? d : 0) - pos;
            if (sec < rem)
                break;
            sec -= rem > 0 ? rem : 0;
            i = (i + 1) % g_n;
            pos = 0;
        }
    }
    name_of(i, title, n);
    if (next)
        name_of((i + 1) % g_n, next, nn);
    return i;
}

void audio_skip(int dir)
{
    if (!g_n || g_cur < 0)
        return;
    g_cur = (g_cur + (dir < 0 ? g_n - 1 : 1)) % g_n;
    g_pos = 0;
    close_track();
    pkt(P_FLUSH, NULL, 0);
    if (g_mode == AUDIO_LISTEN)
        open_track();
}

int audio_init(int volume)
{
    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    scan("/data/vi-patch/radio");
    for (int u = 0; u < 8; u++)
    {
        char p[32];
        snprintf(p, sizeof(p), "/mnt/usb%d/radio", u);
        scan(p);
    }
    qsort(g_t, (size_t)g_n, sizeof(g_t[0]), by_path);
    for (int i = g_n - 1; i > 0; i--)
    {
        int j = rand() % (i + 1);
        Track x = g_t[i];
        g_t[i] = g_t[j];
        g_t[j] = x;
    }
    for (int i = 0; i < g_n; i++)
        g_t[i].size = file_size(g_t[i].path);
    load_cache();
    audio_reconnect(volume);
    if (g_n)
    {
        start_broadcast(); /* on air from now on, heard or not */
    }
    g_away_since = now_s();
    return g_n;
}

void audio_reconnect(int volume)
{
    audio_volume(volume);
    pkt(P_BEGIN, NULL, 0);
    pkt(g_mode_out == AUDIO_LISTEN ? P_RESUME : P_PAUSE, NULL, 0);
}
