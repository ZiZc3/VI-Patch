#include <stddef.h>
#define CTL_KERN 1
#define KERN_PROC 2
#define KERN_PROC_PROC 3
int sysctl(const int *, unsigned int, void *, size_t *, const void *, size_t);
