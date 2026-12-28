// answers/test_libm.c: what the system's own maths answers, a line for each function the program takes from it (art/outside.txt): its name and a hash of what
// it gives for some hundred million numbers. sin, exp and the like may differ in the last bit from one glibc to the next, and between two builds of
// one: then a recipe's files differ too, and no answer written down elsewhere (answers.py) says anything of the C. libm.sh asks.
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef float F1(float); typedef float F2(float, float); typedef double D1(double); typedef double D2(double, double);
typedef void SF(float, float *, float *); typedef void SD(double, double *, double *);

static uint64_t mix(uint64_t h, uint64_t x) { h = (h ^ x) * 0x9e3779b97f4a7c15u; return h ^ h >> 29; }
static uint64_t bits_f(float x) { uint32_t b; if (isnan(x)) return 1; memcpy(&b, &x, 4); return b; }
static uint64_t bits_d(double x) { uint64_t b; if (isnan(x)) return 1; memcpy(&b, &x, 8); return b; }
static uint64_t next(uint64_t *s) { uint64_t z = *s += 0x9e3779b97f4a7c15u; z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9u; z = (z ^ z >> 27) * 0x94d049bb133111ebu; return z ^ z >> 31; }
static float any_f(uint32_t b) { float x; memcpy(&x, &b, 4); return x; }
// Most of what a tool of shapes asks lies near one: three in four between -8 and 8, else any size up to four million.
static double some_d(uint64_t *s) { uint64_t r = next(s); double u = (double)(r >> 11) * 0x1p-53; return r & 3 ? u * 16 - 8 : ldexp(u - 0.5, (int)(r >> 2 & 63) - 40); }
static float some_f(uint64_t *s) { return (float)some_d(s); }

static void *of(const char *name) { void *f = dlsym(RTLD_DEFAULT, name); if (!f) printf("%s missing\n", name); return f; }

int main(void) {
    static const char *f1[] = {"acosf", "asinf", "atanf", "cosf", "coshf", "exp2f", "expf", "log2f", "logf", "sinf", "sinhf", "tanf", "tanhf"}, *f2[] = {"atan2f", "hypotf", "powf"};
    static const char *d1[] = {"acos", "asin", "atan", "cos", "cosh", "exp", "exp2", "log", "log10", "log1p", "log2", "sin", "sinh", "tan", "tanh"}, *d2[] = {"atan2", "hypot", "pow"};
    enum { MANY = 20000000 };
#define EACH(i, list) for (size_t i = 0; i < sizeof list / sizeof *list; i++)
    EACH(i, f1) { F1 *f; void *p = of(f1[i]); if (!p) continue; memcpy(&f, &p, sizeof f); uint64_t h = 1;
        for (uint64_t b = 0; b < 1ull << 32; b += 37) h = mix(h, bits_f(f(any_f((uint32_t)b))));      // every 37th float there is
        printf("%s %016llx\n", f1[i], (unsigned long long)h); fflush(stdout); }
    EACH(i, f2) { F2 *f; void *p = of(f2[i]); if (!p) continue; memcpy(&f, &p, sizeof f); uint64_t h = 1, s = 7;
        for (int k = 0; k < MANY; k++) { float x = some_f(&s), y = some_f(&s); if (i == 2) x = fabsf(x); h = mix(h, bits_f(f(x, y))); }
        printf("%s %016llx\n", f2[i], (unsigned long long)h); fflush(stdout); }
    EACH(i, d1) { D1 *f; void *p = of(d1[i]); if (!p) continue; memcpy(&f, &p, sizeof f); uint64_t h = 1, s = 7;
        for (int k = 0; k < MANY; k++) { double x = some_d(&s); if (i < 2) x /= 8; h = mix(h, bits_d(f(x))); }
        printf("%s %016llx\n", d1[i], (unsigned long long)h); fflush(stdout); }
    EACH(i, d2) { D2 *f; void *p = of(d2[i]); if (!p) continue; memcpy(&f, &p, sizeof f); uint64_t h = 1, s = 7;
        for (int k = 0; k < MANY; k++) { double x = some_d(&s), y = some_d(&s); if (i == 2) x = fabs(x); h = mix(h, bits_d(f(x, y))); }
        printf("%s %016llx\n", d2[i], (unsigned long long)h); fflush(stdout); }
    { SF *f; void *p = of("sincosf"); uint64_t h = 1; if (p) { memcpy(&f, &p, sizeof f);
        for (uint64_t b = 0; b < 1ull << 32; b += 37) { float a, c; f(any_f((uint32_t)b), &a, &c); h = mix(mix(h, bits_f(a)), bits_f(c)); }
        printf("sincosf %016llx\n", (unsigned long long)h); } }
    { SD *f; void *p = of("sincos"); uint64_t h = 1, s = 7; if (p) { memcpy(&f, &p, sizeof f);
        for (int k = 0; k < MANY; k++) { double a, c; f(some_d(&s), &a, &c); h = mix(mix(h, bits_d(a)), bits_d(c)); }
        printf("sincos %016llx\n", (unsigned long long)h); } }
}
