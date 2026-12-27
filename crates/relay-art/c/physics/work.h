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
/// A list of its own, to be added to: others may hold the one there is.
#define OWNED(m, L) do { __typeof__(L) own_ = {0}; for (size_t i_ = 0; i_ < (L).n; i_++) PUSH(m, own_, (L).p[i_]); (L) = own_; } while (0)
PhMade phys_made(Mem *m, const RMade *of);
/// Faces of a built asset put on a figure, `hangs` one a point. What it is painted with comes with it, under a name of its own where the
/// figure has another of that name. The figure's lists are its own to add to.
void phys_put_on(Mem *m, Figure *f, Mesh mesh, const PhAsset *a, Hangs hangs, const PhShop *shop);
/// A chain or a rope between two places of a sim: its links as bodies from `a` to `b`, `long_` in all.
typedef struct { PhBodies bodies; double step; PhDress look; } PhSlung;
bool phys_between(Mem *m, const RLinks *of, const PhAsset *link, D3 a, D3 b, double long_, PhSlung *out, const char **why);
/// The upper end of a link, where its bone is.
static inline DPose phys_top(const DPose *at, double step) { return (DPose){dpose_point(at, DUP(step / 2.)), at->q}; }
Hang phys_shifted(Hang h, size_t by);                                    // the same on bones so many further on
void phys_wrong(PhWrong *w, RSpan at, const char *why, const char *fix);
