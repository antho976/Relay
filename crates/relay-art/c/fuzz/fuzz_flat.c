// Outlines joined, grown, made simpler and cut: loops of any numbers. Of four bytes each a number: small whole ones, which meet each other often, or any.
#include "fuzz/fuzz.h"
#include "flat/flat.h"
typedef struct { const uint8_t *p; size_t n; bool even; } From;
static double number(From *in) {
    uint8_t b[8] = {0};
    size_t want = in->even ? 1 : 8, k = in->n < want ? in->n : want;
    copy(b, in->p, k);
    in->p += k; in->n -= k;
    if (in->even) return (double)(int8_t)b[0] / 8.;
    double x;
    memcpy(&x, b, 8);
    return x;
}
static Flats loops(Mem *m, From *in) {
    Flats l = {0};
    for (int i = 0; i < 6 && in->n; i++) {
        D2s one = {0};
        size_t k = in->p[0] % 24;
        in->p++; in->n--;
        for (; k && in->n; k--) { double x = number(in), y = number(in); PUSH(m, one, (D2){{x, y}}); }
        PUSH(m, l, one);
    }
    return l;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 3) return 0;
    Mem m;
    mem_open(&m);
    From in = {p + 1, n - 1, p[0] & 1};
    double by = number(&in);
    Flats a = loops(&m, &in), b = loops(&m, &in);
    Flatwork f = flat_work(1);
    a = f.clean(f.of, &m, a);
    b = f.clean(f.of, &m, b);
    (void)f.grown(f.of, &m, a, by, p[0] & 2, p[0] & 4 ? 2. : by);
    (void)f.plain(f.of, &m, a, by);
    (void)f.apart(f.of, &m, f.less(f.of, &m, a, b));
    mem_close(&m);
    return 0;
}
