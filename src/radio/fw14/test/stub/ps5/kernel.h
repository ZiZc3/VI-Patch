#include <stdint.h>
#include <sys/types.h>
int kernel_dynlib_handle(pid_t, const char *, uint32_t *); intptr_t kernel_dynlib_dlsym(pid_t, uint32_t, const char *);
