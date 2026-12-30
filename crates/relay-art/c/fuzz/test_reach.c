// For reach.sh alone: a process at work is ended by whoever started it, and would never say which lines it was in. It does so as it answers.
#include "service/guard.h"
int __llvm_profile_write_file(void);
bool __real_guard_send(int to, const GuardHead *h, const Text t[GUARD_TEXTS], int file);
bool __wrap_guard_send(int to, const GuardHead *h, const Text t[GUARD_TEXTS], int file);
bool __wrap_guard_send(int to, const GuardHead *h, const Text t[GUARD_TEXTS], int file) {
    if (h->kind == GUARD_ANSWER) __llvm_profile_write_file();
    return __real_guard_send(to, h, t, file);
}
