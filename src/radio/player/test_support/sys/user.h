#include <sys/types.h>
struct kinfo_proc { int ki_structsize; pid_t ki_pid; char ki_comm[32]; };
