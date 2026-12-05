#define _GNU_SOURCE
#define main vi_radio_program_main
#include "vi_radio.c"
#undef main
#include <assert.h>
#include <errno.h>
#include <limits.h>

int vr_is_audio(const char *p) {
    const char *e = strrchr(p, '.');
    return e && (!strcasecmp(e, ".mp3") || !strcasecmp(e, ".flac") || !strcasecmp(e, ".wav") || !strcasecmp(e, ".ogg"));
}

static void put32le(FILE *f, uint32_t v) {
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    assert(fwrite(b, 1, 4, f) == 4);
}
static void make_mp3(const char *path, const char *genre) {
    FILE *f = fopen(path, "wb"); assert(f);
    uint8_t frame[256], h[10] = {'I','D','3',3,0,0,0,0,0,0};
    size_t n = strlen(genre), fl = n + 1;
    memcpy(frame, "TCON", 4);
    frame[4] = 0; frame[5] = 0; frame[6] = 0; frame[7] = (uint8_t)fl;
    frame[8] = frame[9] = 0; frame[10] = 0;
    memcpy(frame + 11, genre, n);
    size_t sz = 11 + n;
    h[6] = (uint8_t)(sz >> 21); h[7] = (uint8_t)(sz >> 14) & 127; h[8] = (uint8_t)(sz >> 7) & 127; h[9] = (uint8_t)sz & 127;
    assert(fwrite(h, 1, 10, f) == 10 && fwrite(frame, 1, sz, f) == sz);
    fclose(f);
}
static void make_id3v1(const char *path, unsigned genre) {
    uint8_t tag[128] = {'T','A','G'};
    tag[127] = (uint8_t)genre;
    FILE *f = fopen(path, "wb"); assert(f);
    assert(fwrite(tag, 1, sizeof tag, f) == sizeof tag);
    fclose(f);
}
static void make_flac(const char *path) {
    const char *a = "GENRE=Rock;Jazz", *b = "GENRE=Electronic", *vendor = "test";
    uint32_t al = (uint32_t)strlen(a), bl = (uint32_t)strlen(b), vl = (uint32_t)strlen(vendor);
    uint32_t len = 4 + vl + 4 + 4 + al + 4 + bl;
    FILE *f = fopen(path, "wb"); assert(f);
    assert(fwrite("fLaC", 1, 4, f) == 4);
    uint8_t hdr[4] = {0x84, (uint8_t)(len >> 16), (uint8_t)(len >> 8), (uint8_t)len};
    assert(fwrite(hdr, 1, 4, f) == 4);
    put32le(f, vl); assert(fwrite(vendor, 1, vl, f) == vl);
    put32le(f, 2); put32le(f, al); assert(fwrite(a, 1, al, f) == al);
    put32le(f, bl); assert(fwrite(b, 1, bl, f) == bl);
    fclose(f);
}
static void make_wav(const char *path) {
    const char value[] = "Blues";
    uint32_t list_len = 4 + 8 + sizeof value;
    FILE *f = fopen(path, "wb"); assert(f);
    assert(fwrite("RIFF", 1, 4, f) == 4); put32le(f, 4 + 8 + list_len);
    assert(fwrite("WAVE", 1, 4, f) == 4 && fwrite("LIST", 1, 4, f) == 4); put32le(f, list_len);
    assert(fwrite("INFOIGNR", 1, 8, f) == 8); put32le(f, sizeof value);
    assert(fwrite(value, 1, sizeof value, f) == sizeof value);
    fclose(f);
}
static void make_ogg(const char *path) {
    const char *v = "test", *a = "GENRE=Pop", *b = "GENRE=Soul";
    uint32_t vl = (uint32_t)strlen(v), al = (uint32_t)strlen(a), bl = (uint32_t)strlen(b);
    uint32_t packet_len = 7 + 4 + vl + 4 + 4 + al + 4 + bl;
    FILE *f = fopen(path, "wb"); assert(f);
    uint8_t h[27] = {'O','g','g','S',0,0};
    h[26] = 2;
    assert(fwrite(h, 1, sizeof h, f) == sizeof h);
    uint8_t l[2] = {1, (uint8_t)packet_len};
    assert(fwrite(l, 1, 2, f) == 2 && fputc(0, f) != EOF);
    assert(fputc(3, f) != EOF && fwrite("vorbis", 1, 6, f) == 6);
    put32le(f, vl); assert(fwrite(v, 1, vl, f) == vl);
    put32le(f, 2); put32le(f, al); assert(fwrite(a, 1, al, f) == al);
    put32le(f, bl); assert(fwrite(b, 1, bl, f) == bl);
    fclose(f);
}
static void expect_genres(const char *path, const char *a, const char *b) {
    char found[MAX_GENRES_PER_TRACK][64] = {{0}};
    int n = genre_read_file(path, found);
    assert(n == (b ? 2 : 1));
    assert(!strcmp(found[0], a));
    if (b) assert(!strcmp(found[1], b));
}
int main(void) {
    char tmp[] = "/tmp/vipatch-genre-XXXXXX";
    char *root = mkdtemp(tmp); assert(root);
    char p[PATH_MAX], artist[PATH_MAX], nested[PATH_MAX], album2[PATH_MAX];
    snprintf(artist, sizeof artist, "%s/artist", root); assert(!mkdir(artist, 0700));
    snprintf(nested, sizeof nested, "%s/artist/album", root);
    assert(!mkdir(nested, 0700));
    snprintf(album2, sizeof album2, "%s/artist/album2", root); assert(!mkdir(album2, 0700));
    snprintf(p, sizeof p, "%s/a.mp3", nested); make_mp3(p, "(17)/(13)");
    expect_genres(p, "Rock", "Pop");
    snprintf(p, sizeof p, "%s/b.flac", nested); make_flac(p);
    char flac_genres[MAX_GENRES_PER_TRACK][64] = {{0}};
    int nflac = genre_read_file(p, flac_genres);
    assert(nflac == 3 && !strcmp(flac_genres[0], "Rock") && !strcmp(flac_genres[1], "Jazz") && !strcmp(flac_genres[2], "Electronic"));
    snprintf(p, sizeof p, "%s/c.wav", nested); make_wav(p);
    expect_genres(p, "Blues", NULL);
    snprintf(p, sizeof p, "%s/d.ogg", nested); make_ogg(p);
    expect_genres(p, "Pop", "Soul");
    snprintf(p, sizeof p, "%s/e.mp3", nested); FILE *empty = fopen(p, "wb"); assert(empty); fclose(empty);
    char missing[MAX_GENRES_PER_TRACK][64] = {{0}};
    assert(genre_read_file(p, missing) == 0);
    snprintf(p, sizeof p, "%s/f.mp3", nested); make_id3v1(p, 1);
    expect_genres(p, "Classic Rock", NULL);
    snprintf(p, sizeof p, "%s/a.mp3", album2); make_mp3(p, "Rock");

    scan_genres(root, 0);
    scan_genres(root, 0);
    assert(g_nt == 7 && g_nf == 8);
    sort_genre_stations();
    sort_genre_tracks();
    assert(!strcmp(g_f[0].name, "Blues"));
    assert(!strcmp(g_f[g_nf - 1].name, "Uncategorized"));
    assert(g_tgenre_n[0] > 0);

    memset(g_f, 0, sizeof g_f);
    g_nf = 0;
    for (int i = 0; i < MAX_GENRE_STATIONS; i++) {
        char name[64]; snprintf(name, sizeof name, "Genre %02d", i);
        assert(genre_folder_of(name) >= 0);
    }
    assert(genre_folder_of("Overflow") < 0 && g_nf == MAX_GENRE_STATIONS);
    for (int i = 0; i < g_nt; i++) free(g_tracks[i]);
    snprintf(p, sizeof p, "%s/a.mp3", nested); unlink(p);
    snprintf(p, sizeof p, "%s/b.flac", nested); unlink(p);
    snprintf(p, sizeof p, "%s/c.wav", nested); unlink(p);
    snprintf(p, sizeof p, "%s/d.ogg", nested); unlink(p);
    snprintf(p, sizeof p, "%s/e.mp3", nested); unlink(p);
    snprintf(p, sizeof p, "%s/f.mp3", nested); unlink(p);
    snprintf(p, sizeof p, "%s/a.mp3", album2); unlink(p);
    assert(!rmdir(nested) && !rmdir(album2) && !rmdir(artist) && !rmdir(root));
    return 0;
}
