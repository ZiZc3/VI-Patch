#include <stddef.h>
#include <stdint.h>
int onion_proc_copyout(int pid, uint64_t address, void *buffer, size_t size);
int onion_proc_copyin(int pid, uint64_t address, const void *buffer, size_t size);
