#pragma once

/* One line to /data/viradio/viradio.log with a monotonic time stamp. */
void lg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
double now_s(void);
