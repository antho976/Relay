// Short words for lists and numbers, which every file of forge/ uses, those that know nothing of a recipe (gun.h) too.
// The `Mem` of a call is called `m` wherever these words are used: LINE, KEPT and the like ask it for room.
#pragma once
#include <math.h>
#include "mesh/mesh.h"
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
LIST(size_t, Whichs);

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
/// How many of `n` come before the first of which the expression is not true, by the halving the Rust's `partition_point` does.
#define PARTED(n, i, ...) ({ size_t size_ = (n), base_ = 0; bool in_ = false; \
    while (size_ > 1) { size_t half_ = size_ / 2, i = base_ + half_; if (__VA_ARGS__) base_ = i; size_ -= half_; } \
    if (size_) { size_t i = base_; in_ = (__VA_ARGS__); } base_ + (in_ ? 1 : 0); })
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

// ---- loft.c: a line drawn smoothly through places, `per` points from one to the next; the guns bend an arm with it too
V3s loft_curve(Mem *m, V3s p, size_t per);
