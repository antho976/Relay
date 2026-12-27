// What the files of forge/ have among themselves: `Loft`, the skins everything here is put together of, and short words for lists.
// The `Mem` of a call is called `m` wherever these words are used: LINE, KEPT, BAR and the like ask it for room.
//
// A closure of the Rust that is handed over (how wide a band is along its way, where a point goes) is an expression here: the caller
// works it out for every point and hands over the list.
#pragma once
#include <math.h>
#include "mesh/mesh.h"
#include "recipe/recipe.h"
#include "tex/noise.h"

// A compiler that knows an angle works its sine out itself, to a last bit that is not always the library's: so here it never knows.
// Where the Rust's compiler did that (its loops of a few fixed steps), `told_sin` and `told_cos` say what it wrote.
#define HIDES(T, name, hidden) static inline T hidden(T x) { __asm__("" : "+x"(x)); return name(x); }
#define HIDES2(T, name, hidden) static inline T hidden(T x, T y) { __asm__("" : "+x"(x), "+x"(y)); return name(x, y); }
HIDES(float, sinf, hid_sinf) HIDES(float, cosf, hid_cosf) HIDES(float, tanf, hid_tanf) HIDES(float, asinf, hid_asinf) HIDES(float, acosf, hid_acosf) HIDES(float, atanf, hid_atanf) HIDES(float, expf, hid_expf) HIDES(float, logf, hid_logf)
HIDES(double, sin, hid_sin) HIDES(double, cos, hid_cos) HIDES(double, tan, hid_tan) HIDES(double, acos, hid_acos) HIDES(double, asin, hid_asin) HIDES(double, exp, hid_exp)
HIDES2(float, powf, hid_powf) HIDES2(float, atan2f, hid_atan2f) HIDES2(float, hypotf, hid_hypotf) HIDES2(double, pow, hid_pow) HIDES2(double, atan2, hid_atan2) HIDES2(double, hypot, hid_hypot)
#undef HIDES
#undef HIDES2
#define sinf hid_sinf
#define cosf hid_cosf
#define tanf hid_tanf
#define asinf hid_asinf
#define acosf hid_acosf
#define atanf hid_atanf
#define expf hid_expf
#define logf hid_logf
#define powf hid_powf
#define atan2f hid_atan2f
#define hypotf hid_hypotf
#define sin hid_sin
#define cos hid_cos
#define tan hid_tan
#define asin hid_asin
#define acos hid_acos
#define exp hid_exp
#define pow hid_pow
#define atan2 hid_atan2
#define hypot hid_hypot
static inline float told_sin(float x) { return (float)sin((double)x); }
static inline float told_cos(float x) { return (float)cos((double)x); }

typedef const char *Why;                                    // what is wrong in words; NULL: nothing is
LIST(V3s, Rows);
LIST(V2s, Faces2);

#define FPI 3.14159265358979323846f
#define FTAU 6.28318530717958647693f
#define DPI 3.14159265358979323846
#define DTAU 6.28318530717958647693

// ---- lists
/// A list written out, for the block it stands in; `KEPT` one that stays as long as `m`.
#define THE(List, ...) ((List){(__typeof__(*(List){0}.p)[]){__VA_ARGS__}, sizeof((__typeof__(*(List){0}.p)[]){__VA_ARGS__}) / sizeof(*(List){0}.p), sizeof((__typeof__(*(List){0}.p)[]){__VA_ARGS__}) / sizeof(*(List){0}.p)})
#define KEPT(List, ...) ({ List kept_ = {0}, said_ = THE(List, __VA_ARGS__); SIZED(m, kept_, said_.n); copy(kept_.p, said_.p, said_.n * sizeof *said_.p); kept_; })
#define V3S(...) KEPT(V3s, __VA_ARGS__)
#define V2S(...) KEPT(V2s, __VA_ARGS__)
/// A list of `many`, the `i`th of them as the expression says; it may work on a list of its own meanwhile.
#define MANY_OF(List, many, i, ...) ({ List of_ = {0}; size_t much_ = (many); SIZED(m, of_, much_); for (size_t i = 0; i < much_; i++) { __auto_type one_ = (__VA_ARGS__); of_.p[i] = one_; } of_; })
#define LINE(many, i, ...) MANY_OF(V3s, many, i, __VA_ARGS__)
#define LINE2(many, i, ...) MANY_OF(V2s, many, i, __VA_ARGS__)
#define ROWS(many, i, ...) MANY_OF(Rows, many, i, __VA_ARGS__)
#define FLOATS(many, i, ...) MANY_OF(Floats, many, i, __VA_ARGS__)
/// The same from what each of a list, by the name `x`, comes to.
#define EACH_OF(List, x, list, ...) ({ List of_ = {0}; __auto_type from_ = (list); SIZED(m, of_, from_.n); for (size_t i_ = 0; i_ < from_.n; i_++) { __auto_type x = from_.p[i_]; __auto_type one_ = (__VA_ARGS__); of_.p[i_] = one_; } of_; })
#define MOVED(x, list, ...) EACH_OF(V3s, x, list, __VA_ARGS__)
#define APPEND(list, more) do { __auto_type a_ = (more); for (size_t i_ = 0; i_ < a_.n; i_++) PUSH(m, list, a_.p[i_]); } while (0)
#define AGAIN(list) ({ __auto_type was_ = (list); __auto_type new_ = was_; new_.p = NULL; new_.n = new_.cap = 0; SIZED(m, new_, was_.n); copy(new_.p, was_.p, was_.n * sizeof *was_.p); new_; })
#define ROUND_AGAIN(list) do { __auto_type r_ = &(list); for (size_t i_ = 0; i_ < r_->n / 2; i_++) { __auto_type t_ = r_->p[i_]; r_->p[i_] = r_->p[r_->n - 1 - i_]; r_->p[r_->n - 1 - i_] = t_; } } while (0)
#define PART(list, from, to) ({ __auto_type l_ = (list); size_t f_ = (from), t_ = (to); if (f_ > t_ || t_ > l_.n) out_of_list(__FILE__, __LINE__, t_, l_.n); l_.p = f_ ? l_.p + f_ : l_.p; l_.n = l_.cap = t_ - f_; l_; })
#define LAST(list) AT(list, (list).n - 1)
/// Each of some things written out, or of a list, by the name `x`; `x_i` is which.
#define FOR(T, x, ...) for (size_t x##_i = 0; x##_i < sizeof((T[]){__VA_ARGS__}) / sizeof(T); x##_i++) for (T x = ((T[]){__VA_ARGS__})[x##_i], *x##_o = &x; x##_o; x##_o = NULL)
#define EACH(T, x, list) for (__typeof__(list) x##_l = (list), *x##_1 = &x##_l; x##_1; x##_1 = NULL) for (size_t x##_i = 0; x##_i < x##_l.n; x##_i++) for (T x = x##_l.p[x##_i], *x##_o = &x; x##_o; x##_o = NULL)
#define SIDES(s) FOR(float, s, -1.f, 1.f)
#define COUNT(array) (sizeof(array) / sizeof *(array))
/// The one of these the text is, from 0 on; -1 for none.
#define WHICH(text, ...) ({ static const char *const w_[] = {__VA_ARGS__}; int at_ = -1; Text t_ = (text); for (size_t i_ = 0; i_ < COUNT(w_); i_++) if (at_ < 0 && recipe_is(t_, w_[i_])) at_ = (int)i_; at_; })
#define W(word) ((Text){word, sizeof(word) - 1})
#define IS(text, word) recipe_is(text, word)

// ---- numbers
#define X(v) ((v).c[0])
#define Y(v) ((v).c[1])
#define Z(v) ((v).c[2])
static inline V2 v2(float x, float y) { return (V2){{x, y}}; }
static inline V3 neg(V3 a) { return mul(a, -1.f); }
static inline V3 mad(V3 a, V3 b, float k) { return add(a, mul(b, k)); }
static inline float sq(float x) { return x * x; }
static inline float cube(float x) { return x * (x * x); }
/// A whole power, multiplied in the order the Rust's `powi` does.
static inline float powi(float a, int n) { float r = 1.f; for (unsigned k = n < 0 ? 0u - (unsigned)n : (unsigned)n;; a *= a) { if (k & 1) r *= a; if (!(k >>= 1)) break; } return n < 0 ? 1.f / r : r; }
static inline double dpowi(double a, int n) { double r = 1.; for (unsigned k = n < 0 ? 0u - (unsigned)n : (unsigned)n;; a *= a) { if (k & 1) r *= a; if (!(k >>= 1)) break; } return n < 0 ? 1. / r : r; }
static inline float signum(float x) { return x != x ? x : copysignf(1.f, x); }
static inline double dsignum(double x) { return x != x ? x : copysign(1., x); }
static inline float rad(float deg) { return deg * (FPI / 180.f); }
static inline float deg(float r) { return r * 57.2957795130823208767981548141051703f; }
static inline double drad(double d) { return d * (DPI / 180.); }
static inline double ddeg(double r) { return r * (180. / DPI); }
/// The Rust's `as i32`: cut off, a NaN 0, too large the largest there is.
static inline int32_t int_of(double x) { return x >= 2147483647. ? INT32_MAX : x > -2147483649. ? (int32_t)x : x < 0. ? INT32_MIN : 0; }
static inline int32_t intf(float x) { return int_of((double)x); }
static inline size_t spot(float x) { return place((double)x); }
static inline float euclid(float a, float b) { float r = fmodf(a, b); return r < 0.f ? r + fabsf(b) : r; }
static inline double deuclid(double a, double b) { double r = fmod(a, b); return r < 0. ? r + fabs(b) : r; }
static inline size_t few(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline size_t least_of(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t most_of(size_t a, size_t b) { return a > b ? a : b; }
static inline uint32_t hash(int32_t x, int32_t y, int32_t z, uint32_t seed) { return noise_hash(x, y, z, seed); }
/// 0 to 1, from a hash.
static inline float share_of(uint32_t h) { return noise_unit(h); }
static inline float lucky(int32_t x, int32_t y, int32_t z, uint32_t seed) { return noise_unit(noise_hash(x, y, z, seed)); }
static inline float smooth(V3 p, uint32_t seed) { return noise_smooth(p, seed, (Wrap){{0, 0, 0}}); }

// ---- loft.c: skins drawn over rings of points, each corner laid out flat as it is made
#define LOFT_USED "mark:use"          // how much each point is held, dragged or rubbed
#define LOFT_HELD "mark:held"         // 1 where the first hand goes, a half on the rest of a handle
/// How it turns from face to face: by its angle, as everything is; at each an edge, as ground steel; at none.
typedef enum { PLAIN, HARD, SMOOTH } LoftEdge;
typedef struct { uint32_t from; float how; } LoftUse;
LIST(LoftUse, LoftUses);
/// Triangles of one stuff. `rub`: how worn what is made next is; `woven`: its bands have a round selvedge along each side.
typedef struct {
    Mem *m;
    V3s pts;
    Tris tris;
    V3s say;
    Floats soft, wear;
    float strip, panel, rub;
    bool woven, has_held;
    LoftUses used;
    Edges torn;
    V3 held[2];
} Loft;
LIST(Loft, Lofts);
static inline Loft loft_new(Mem *m) { return (Loft){.m = m}; }
static inline bool loft_none(const Loft *k) { return !k->tris.n; }
float loft_next(Loft *k, bool fits);
void loft_rings(Loft *k, Rows rings, bool shut, bool fits, LoftEdge edge);
void loft_cap(Loft *k, V3s ring, V3 out, LoftEdge edge);
void loft_flat(Loft *k, V3s pts, V2s on, Tris tris, V3 up, bool fits);
void loft_laid(Loft *k, V3s pts, V2s on, Tris tris, LoftEdge edge);
void loft_turned(Loft *k, V3 at, V3 up, V3 side, V2s prof, size_t n, float flat, LoftEdge edge);
void loft_bar(Loft *k, V3s line, Floats r, size_t n);                       // `r`: at each point; as BAR
void loft_hoop(Loft *k, V3s line, V3 up, V2s shape, LoftEdge edge);
void loft_band(Loft *k, V3s line, V3s up, Floats wide, float thick, bool ends);     // `wide`: at each point; as BAND
void loft_touched(Loft *k, float how);
void loft_broken(Loft *k, size_t from);
void loft_whole(Loft *k);
void loft_hold(Loft *k, V3 from, V3 to);
/// All of another's, its points at `at`: as many as it has, then the two ends of what is held. As ADD.
void loft_add(Loft *k, const Loft *o, V3s at);
V3s loft_places(const Loft *o);                                             // what `at` is made from
Loft loft_flipped(const Loft *k);                                           // its faces turned over, its points not yet
Loft loft_copy(const Loft *k);
Mesh loft_mesh(const Loft *k, unsigned threads);
Floats loft_far(Mem *m, V3s line);                                          // how far along each point is, 0 to 1
V3s loft_curve(Mem *m, V3s p, size_t per);
V3s loft_fair(Mem *m, V3s p, size_t per);
V3s loft_even(Mem *m, V3s p, size_t n);

/// A bar whose radius, a band whose width is what the expression says at `t` of its way, 0 to 1.
#define ALONG(line, t, ...) ({ Floats far_ = loft_far(m, line); for (size_t i_ = 0; i_ < far_.n; i_++) { float t = far_.p[i_]; (void)t; float at_ = (__VA_ARGS__); far_.p[i_] = at_; } far_; })
#define BAR(k, line, n, t, ...) do { V3s bar_ = (line); loft_bar(k, bar_, ALONG(bar_, t, __VA_ARGS__), n); } while (0)
#define BAND(k, line, up, thick, ends, t, ...) do { V3s bar_ = (line); loft_band(k, bar_, up, ALONG(bar_, t, __VA_ARGS__), thick, ends); } while (0)
/// All of `other`, each point `p` of it where the expression says.
#define ADD(k, other, p, ...) do { const Loft *of_ = (other); V3s at_ = loft_places(of_); for (size_t i_ = 0; i_ < at_.n; i_++) { V3 p = at_.p[i_]; V3 to_ = (__VA_ARGS__); at_.p[i_] = to_; } loft_add(k, of_, at_); } while (0)
/// Its mirror image, each point put where the expression says.
#define FLIPPED(other, p, ...) ({ Loft flip_ = loft_flipped(other); for (size_t i_ = 0; i_ < flip_.pts.n; i_++) { V3 p = flip_.pts.p[i_]; V3 to_ = (__VA_ARGS__); flip_.pts.p[i_] = to_; } flip_; })

// ---- fit.c: what lies on a wall, its back at y = 0, its face to -Y
/// Which way a flat thing is put: its x, its y, its way out, and where its middle is.
typedef struct { V3 at, x, y; } Lie;
#define WALL ((Lie){{{0.f, 0.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{0.f, 0.f, 1.f}}})
static inline V3 lie_out(const Lie *w) { return cross(w->x, w->y); }
static inline V3 lie_put(const Lie *w, V2 p, float h) { return add(w->at, add(add(mul(w->x, p.c[0]), mul(w->y, p.c[1])), mul(lie_out(w), h))); }
/// How high a plate stands at a place of it; `f` NULL: nowhere.
typedef struct { float (*f)(const void *of, V2 p); const void *of; } High;
#define LEVEL ((High){0})
float fit_area(V2s l);
V2s fit_within(Mem *m, V2s l, float by);
void fit_plate(Loft *k, const Lie *w, V2s outline, Faces2 holes, float thick, float ease, High high);
V2s fit_round(Mem *m, V2 at, float r, size_t n);
size_t fit_steps(float r);
V2s fit_slab(Mem *m, float w, float h, float r);
V2s fit_both(Mem *m, V2s right);
void fit_head(Loft *k, V3 at, V3 up, V3 x, float r, Text kind);
void fit_staple(Loft *k, V3 at, V3 x, V3 out, float wide, float high, float r);
void fit_parts(const RFitting *f, Loft o[2]);                               // iron, and brass

// ---- join.c: straps, buckles, rings, rivets, stitches
typedef struct { V3 p, n; } Out;                                            // a place and the way out there
LIST(Out, Outs);
V2s join_wire(Mem *m, float r, size_t n);
void join_ring(Loft *k, V3 at, V3 up, float r, float thick);
void join_rivet(Loft *k, V3 at, V3 up, float r, bool washer);
void join_stitches(Loft *t, V3s line, V3s up, float every, float r);
void join_buckle(Loft *k, V3 at, V3 along, V3 up, float wide);
typedef struct {
    V3s line, up;                                                           // along the outer side of what it lies on, and the way out there
    float wide, thick;
    bool has_buckle, rivets, sewn;
    float buckle;                                                           // where along it a buckle is, 0 to 1
    Outs on[2];                                                             // where the same piece goes on past its two ends: the middle of its thickness
} Strap;
void join_strap(const Strap *s, Loft *hide, Loft *metal, Loft *thread);
void join_belt(Loft *hide, float x, float high, float deep, float wide, float thick);
#define NO_AXIS v3(0.f, 0.f, 0.f)
#define AXIS_X v3(1.f, 0.f, 0.f)
#define AXIS_Y v3(0.f, 1.f, 0.f)
#define AXIS_Z v3(0.f, 0.f, 1.f)
#define TO_US v3(0.f, -1.f, 0.f)                                            // the way a wall's face looks
static inline float eased(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
void loft_sort(Floats f);                                                   // as the Rust's `total_cmp`
V2s loft_flat_of(Mem *m, V3s l);                                            // a line's x, never left of the middle, and its y
Rows loft_dedup(Rows r);                                                    // without those that are as the one before

// ---- blade.c: swords and scabbards. A sword's origin is where its blade leaves the guard, its point up +Z
bool blade_sword(Text name, RSword *out);                                   // false: there is no such kind
float blade_bow(const RSword *s, float z);
V3 blade_oval(const RSword *s, float z);                                    // its section's halves across and through, evened to an oval, and where its middle is
void blade_parts(const RSword *s, Loft o[5]);                               // blade, guard and pommel, grip, wire, trim
void blade_scabbard(const RScabbard *s, Loft o[9]);                         // leather, metal, strap, thread, then the sword's five; how many are used is 4 or 9
/// How many of `n` come before the first of which the expression is not true, by the halving the Rust's `partition_point` does.
#define PARTED(n, i, ...) ({ size_t size_ = (n), base_ = 0; bool in_ = false; \
    while (size_ > 1) { size_t half_ = size_ / 2, i = base_ + half_; if (__VA_ARGS__) base_ = i; size_ -= half_; } \
    if (size_) { size_t i = base_; in_ = (__VA_ARGS__); } base_ + (in_ ? 1 : 0); })

// ---- what writing takes, handed in from above (forge.h)
typedef struct ForgeNeeds ForgeNeeds;

// ---- gauge.c, lamp.c
extern const char *const LAMP_MATS[2];
size_t gauge_mats(const RGauge *g, const char *const **out);
void gauge_parts(const RGauge *g, const ForgeNeeds *by, Loft o[5]);
float gauge_rivet(float wide, float tall);
size_t gauge_many(const RScale *s);
void lamp_parts(const RChimney *c, Loft o[2]);
void lamp_lips(const RChimney *c, double out[2]);

// ---- wood.c: each board is a part of its own, then the iron and the brass
size_t wood_boards(Mem *m, const RWood *w, bool has[2]);
Loft wood_part(Mem *m, const RWood *w, size_t i);

// ---- lash.c, works.c, carry.c: straps, works of small parts, what hangs from a belt
V3s lash_ways(Mem *m, const RLash *s, V3s p);
void lash_parts(const RLash *s, Loft o[3]);                                 // hide, metal, thread
size_t works_mats(const RWorks *w, const char *const **out);
void works_parts(const RWorks *w, const ForgeNeeds *by, Loft o[3]);
size_t carry_mats(const RCarry *c, const char *const **out);
void carry_parts(const RCarry *c, Loft o[5]);

// ---- what c/solid has for words (solid/in.h, which cannot stand beside recipe.h): written as printf does; a number as the Rust's `{}`
const char *solid_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
const char *solid_real(Mem *mem, double x);
const char *solid_real32(Mem *mem, float x);

/// Sorts a list so that what is alike stays in its order: the expression says that `b` comes before `a`.
#define SORTED(list, a, b, ...) do { __auto_type s_ = &(list); __auto_type o_ = AGAIN(*s_); \
    for (size_t w_ = 1; w_ < s_->n; w_ *= 2) { \
        for (size_t f_ = 0; f_ < s_->n; f_ += 2 * w_) { \
            size_t x_ = f_, m_ = least_of(f_ + w_, s_->n), y_ = m_, e_ = least_of(m_ + w_, s_->n), t_ = f_; \
            while (x_ < m_ && y_ < e_) { const __typeof__(*s_->p) *a = &s_->p[x_], *b = &s_->p[y_]; if (__VA_ARGS__) o_.p[t_++] = s_->p[y_++]; else o_.p[t_++] = s_->p[x_++]; } \
            while (x_ < m_) o_.p[t_++] = s_->p[x_++]; \
            while (y_ < e_) o_.p[t_++] = s_->p[y_++]; } \
        __typeof__(*s_) z_ = *s_; *s_ = o_; o_ = z_; } } while (0)

// ---- tie.c, fasten.c
Why tie_make(Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh *out);
D3s tie_hung(Mem *m, D3s pts, double sag);
Why fasten_make(Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, unsigned threads, Mesh *out);

// ---- horned.c, charm.c, carve.c: metal that sweeps out of what it is on, what hangs from it, carving in wood
extern const char *const HORN_MATS[2];
RHornBlade horn_new(Text kind, double length);
void horn_onto(const RHornBlade *b, Loft *to);
void horn_gem(Text kind, float r, V3 at, Loft *metal, Loft *stone, float fine);
void horn_cluster(const RHornCluster *c, Loft o[2]);
void horn_wing(const RHornWing *w, Loft *out);
size_t charm_mats(const RCharm *c, const char *const **out);
void charm_parts(const RCharm *c, Loft o[2]);
double carve_usual(Text kind, double size);
void carve_skin(const RCarving *c, unsigned threads, Loft *out);

// ---- arm.c: weapons with a haft, a string or a strap (arm.h)
#include "forge/forge.h"
Why arm_mats(Mem *m, const RArm *a, ForgeMats *out);                        // why: something it is told by is not there
Why arm_mesh(Mem *m, const RArm *a, uint8_t part, unsigned threads, Mesh *out);
