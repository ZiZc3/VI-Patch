/* gta-radio: your own music on GTA VI's radio wheel (01.003.001), nothing else. Firmware 14.x. */
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <signal.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include "gm.h"
#include "station.h"
#define VERSION "1.0"
int player_main(void);
static volatile int g_player_gone;
static void *player_thread(void *a) { (void)a; player_main(); g_player_gone = 1; return NULL; }
int main(void) {
    struct sockaddr_in sa; int lock = socket(AF_INET, SOCK_DGRAM, 0); pthread_t th; pthread_attr_t at;
    memset(&sa, 0, sizeof sa); sa.sin_family = AF_INET; sa.sin_port = htons(47993); sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    mkdir("/data/gta-radio", 0777); mkdir("/data/gta-radio/radio", 0777);
    if (lock < 0 || bind(lock, (struct sockaddr *)&sa, sizeof sa)) return 1;      /* already running */
    signal(SIGPIPE, SIG_IGN);
    syscall(SYS_thr_set_name, -1, "gta-radio.elf");
    gm_log("gta-radio " VERSION " firmware %08x", kernel_get_fw_version());
    pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1 << 20);
    if (pthread_create(&th, &at, player_thread, NULL)) { gm_notify("the player did not start"); return 1; }
    sleep(1);
    if (g_player_gone) { gm_notify("no music found in /data/gta-radio/radio"); return 1; }
    gm_notify("waiting for GTA VI.");
    for (;;) {
        struct gm_game g;
        if (!gm_find()) { usleep(1000000); continue; }
        int labels = access("/data/gta-radio/no-labels", F_OK) != 0;
        gm_get(&g);
        for (int t = 0; gm_alive() && !g_player_gone; t++) {
            station_buttons();
            if (t & 1) station_tick(&g, labels);
            usleep(50000);
        }
        gm_drop();
        gm_log("game over: reads %u (failed %u), writes %u + %u (failed %u)", gm_reads, gm_read_fails, gm_wr_sys, gm_wr_raw, gm_wr_fails);
        if (g_player_gone) return 0;
    }
}
