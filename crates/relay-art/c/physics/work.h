// What the files of c/physics have between them.
#pragma once
#include "physics/physics.h"
#include "base/sort.h"

#define FRESH(m, T) ({ size_t cap_ = 0; (T *)mem_grow(m, NULL, &cap_, 1, sizeof(T)); })
const char *solid_real(Mem *m, double x);                                // a number as `{}` writes it (c/solid)
static inline const char *plain_text(Mem *m, Text t) { return rig_words(m, "%.*s", (int)t.n, t.p ? t.p : ""); }
static inline double smooth(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }
static inline bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
/// What was written, as a thing to be read again.
static inline Json written(Mem *m, const JsonOut *o) {
    Json j; JsonWrong w;
    if (!json_read(m, o->to.p, o->to.n, &j, &w)) give_up("physics: JSON of its own that cannot be read");
    return j;
}
static inline void put_real(JsonOut *o, const char *key, double x) { json_key(o, key); json_real(o, x); }
static inline void put_text(JsonOut *o, const char *key, const char *s) { json_key(o, key); json_say(o, s); }
static inline void put_whole(JsonOut *o, const char *key, uint64_t x) { json_key(o, key); json_whole(o, x); }
static inline void put_bool(JsonOut *o, const char *key, bool is) { json_key(o, key); json_word(o, is ? "true" : "false"); }
static inline void put_d3(JsonOut *o, const char *key, D3 v) { json_key(o, key); json_open(o, '['); for (int k = 0; k < 3; k++) json_real(o, v.c[k]); json_close(o, ']'); }
/// The strongest of all blows, the first of as strong ones. NULL for none.
const Struck *phys_hardest(const Strucks *all);
/// A thing's triangles as they stand; `at` may be NULL.
PhTris phys_soup(Mem *m, const Mesh *mesh, const DPose *at);
