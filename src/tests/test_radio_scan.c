/* Host test for the Custom radio music gate (#204): the payload must start the player when radio/ has songs in the
 * root or in first-level album folders, and must not walk deeper, follow symlinks or count non-audio files.
 * Build: cc -std=c11 -Wall -Wextra -Werror -O2 -Isrc src/tests/test_radio_scan.c -o test_radio_scan */
#if defined(__linux__)
#define _XOPEN_SOURCE 700
#endif
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "radio_scan.h"

static char base[1024];
static int fails;

static void mkpath(const char *rel) {
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", base, rel);
    for (char *s = p + strlen(base) + 1; *s; s++) {
        if (*s != '/') continue;
        *s = 0;
        mkdir(p, 0777);
        *s = '/';
    }
    mkdir(p, 0777);
}
static void put(const char *rel, const char *data) {
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", base, rel);
    FILE *f = fopen(p, "wb");
    if (!f) { perror(p); exit(2); }
    fputs(data, f);
    fclose(f);
}
static void check(const char *name, const char *rel, int want) {
    char p[1024];
    snprintf(p, sizeof p, "%s/%s", base, rel);
    int got = dir_has_music(p);
    printf("%s %-24s want=%d got=%d\n", got == want ? "PASS" : "FAIL", name, want, got);
    if (got != want) fails++;
}
static int rm_one(const char *p, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st; (void)flag; (void)ftw;
    return remove(p);
}

int main(void) {
    snprintf(base, sizeof base, "/tmp/vi-patch-scan-%d", (int)getpid());
    if (mkdir(base, 0777)) { perror(base); return 2; }

    mkpath("root-only/radio");
    put("root-only/radio/root song.mp3", "");
    check("root only", "root-only/radio", 1);

    mkpath("albums-only/radio/Album A");
    put("albums-only/radio/Album A/01 song.mp3", "");
    put("albums-only/radio/Album A/cover.png", "");
    check("albums only", "albums-only/radio", 1);

    mkpath("mixed/radio/Album B");
    put("mixed/radio/root song.mp3", "");
    put("mixed/radio/Album B/02 song.flac", "");
    check("root + album", "mixed/radio", 1);

    mkpath("no-audio/radio/Album C");
    put("no-audio/radio/Album C/cover.jpg", "");
    put("no-audio/radio/Album C/station.txt", "Radio C\n");
    check("album without audio", "no-audio/radio", 0);

    mkpath("deep/radio/Album D/CD1");
    put("deep/radio/Album D/CD1/03 song.ogg", "");
    check("deep nesting ignored", "deep/radio", 0);

    mkpath("symlink/radio");
    mkpath("real/Album E");
    put("real/Album E/04 song.wav", "");
    {
        char target[1024], link[1024];
        snprintf(target, sizeof target, "%s/real/Album E", base);
        snprintf(link, sizeof link, "%s/symlink/radio/Linked Album", base);
        if (symlink(target, link)) { perror("symlink"); return 2; }
    }
    check("symlink not followed", "symlink/radio", 0);

    mkpath("empty/radio");
    check("empty radio", "empty/radio", 0);

    mkpath("upper/radio/Album U");
    put("upper/radio/Album U/SONG.MP3", "");
    check("uppercase extension", "upper/radio", 1);

    mkpath("clutter/radio/Album F");
    for (int i = 0; i < 40; i++) {
        char rel[64];
        snprintf(rel, sizeof rel, "clutter/radio/note%02d.txt", i);
        put(rel, "");
    }
    put("clutter/radio/Album F/05 song.mp3", "");
    check("clutter + album", "clutter/radio", 1);

    char longname[80];
    memset(longname, 'A', 64);
    longname[64] = 0;
    char longrel[128];
    snprintf(longrel, sizeof longrel, "longname/radio/%s", longname);
    mkpath(longrel);
    snprintf(longrel, sizeof longrel, "longname/radio/%s/song.mp3", longname);
    put(longrel, "");
    check("64-char folder skipped", "longname/radio", 0);

    nftw(base, rm_one, 16, FTW_DEPTH | FTW_PHYS);
    printf("%s\n", fails ? "radio scan cases FAILED" : "all radio scan cases pass");
    return fails ? 1 : 0;
}
