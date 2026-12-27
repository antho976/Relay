#include "ask/look.h"
bool look_jpeg(Mem *m, const uint8_t *p, size_t n, Picture *out, const char **why) { (void)m; (void)p; (void)n; (void)out; *why = "a JPEG, which is not read in C yet"; return false; }
