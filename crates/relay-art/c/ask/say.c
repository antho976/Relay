// Words for people, as printf has them, in the memory of a call.
#include "ask/look.h"
#include <stdarg.h>
#include <stdio.h>

const char *ask_say(Mem *m, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    size_t cap = 0;
    char *o = mem_grow(m, NULL, &cap, (n < 0 ? 0 : (size_t)n) + 1, 1);
    if (n >= 0) vsnprintf(o, (size_t)n + 1, how, b);
    va_end(b);
    return o;
}
