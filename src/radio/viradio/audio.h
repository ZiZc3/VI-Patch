/* The station: playlist, broadcast clock, decoding, DSP, and the speaker service in SceShellUI
 * (VI-Patch's vi_radio_svc, UDP 127.0.0.1:9110, 48 kHz s16 stereo). */
#pragma once

#include <stddef.h>

enum
{
    AUDIO_AWAY,    /* nobody listens: silent, the broadcast keeps running */
    AUDIO_LISTEN,  /* audible with the given gain and low-pass */
    AUDIO_HOLD,    /* game paused: output and broadcast stop where they are */
};

/* Scans the music folders and shuffles the schedule. Returns the track count. */
int audio_init(int volume);

/* Targets; the audio follows them smoothly (gain 0..1, lpf in Hz, >= 20000 = off). */
void audio_set(int mode, float gain, float lpf_hz);

/* Call often (every few ms): decodes and keeps about 0.3 s queued in the service while listening. */
void audio_pump(void);

void audio_skip(int dir);     /* +1 next song, -1 previous */
void audio_volume(int v);     /* 0..100, the service's output volume */
void audio_target(double lufs); /* loudness every song is levelled to, before audio_init (default -16) */
const char *audio_title(void);

/* Title of the song on air now (heard or not) and of the next one; returns its index, -1 = none. */
int audio_onair(char *title, size_t n, char *next, size_t nn);
int audio_index(void);
int audio_count(void);

/* 1 when the speaker service answers PING. */
int audio_service_alive(void);

/* Seconds since the service last answered a PING (0 before the first answer). */
double audio_service_silent(void);

/* A new socket to the service (rest mode can leave the old one dead). */
void audio_reopen(void);

/* Sets up the service's output: volume, BEGIN, and pause or resume as the station plays now (after a new service
   instance took over, e.g. after rest mode). */
void audio_reconnect(int volume);
