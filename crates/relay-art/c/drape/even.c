// The crest of a fold that is sharper than the points it lies on runs along them in teeth, a point this side of it and the next one on the other. What is finer than the
// points can carry is taken out of it there, and no more; where nothing is so sharp not a bit changes.
#include "drape/in.h"

#define TOOTH 0.02                     // what a point stands off the even run of those round it, in lengths of its sides: from there on it is drawn in,
#define TEETH 0.06                     // and from there on wholly
#define SHARP 0.15                     // where one stands off so far, it and those RINGS_EVEN rings round it are looked at, and no others
#define RINGS_EVEN 1
#define TURNS_EVEN 10
#define DRAWN_IN 0.4                   // the most that is steady where each point has six round it
typedef struct { D3s at; Ids first, beside; D3s off, next; Reals far; } Evens;

/// How far each place of `of` is from the mean of those round it.
static void off_mean(const Evens *e, D3s of, D3s to) {
    for (size_t i = 0; i < of.n; i++) {
        const uint32_t a = AT(e->first, i), b = AT(e->first, i + 1);
        D3 s = d3(0., 0., 0.);
        for (uint32_t k = a; k < b; k++) s = dadd(s, AT(of, AT(e->beside, k)));
        AT(to, i) = a == b ? s : dsub(dmul(s, 1. / (double)(b - a)), AT(of, i));
    }
}
static double tooth_of(const Evens *e, size_t i) { return dlen(AT(e->next, i)) / most(AT(e->far, i), 1e-9); }
D3s drape_evened(Mem *mem, D3s at, D3s laid, Tris tris, Flags held) {
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    const size_t n = at.n;
    D3s out = COPY_OF(mem, at);
    Evens e = {.at = out};
    const SideList s = cloth_sides_of(m, tris);
    Flags rim = {0};
    ZEROED(m, rim, n);
    ZEROED(m, e.first, n + 1);
    for (size_t k = 0; k < s.ends.n; k++) for (int c = 0; c < 2; c++) { AT(e.first, AT(s.ends, k).v[c] + 1)++; if (AT(s.from, k + 1) - AT(s.from, k) != 2) AT(rim, AT(s.ends, k).v[c]) = 1; }
    for (size_t i = 0; i < n; i++) AT(e.first, i + 1) += AT(e.first, i);
    Ids put = COPY_OF(m, e.first);
    SIZED(m, e.beside, s.ends.n * 2);
    for (size_t k = 0; k < s.ends.n; k++) for (int c = 0; c < 2; c++) AT(e.beside, AT(put, AT(s.ends, k).v[c])++) = AT(s.ends, k).v[1 - c];
    SIZED(m, e.off, n);
    SIZED(m, e.next, n);
    SIZED(m, e.far, n);
    // What was laid so sharp, a made form's corner, is no tooth.
    Reals was = {0}, by = {0};
    SIZED(m, was, n);
    SIZED(m, by, n);
    Flags near = {0};
    ZEROED(m, near, n);
    for (int turn = -1; turn < TURNS_EVEN; turn++) {
        const D3s p = turn < 0 ? laid : out;
        for (size_t i = 0; i < n; i++) {
            double l = 0.;
            for (uint32_t k = AT(e.first, i); k < AT(e.first, i + 1); k++) l += dlen(dsub(AT(p, AT(e.beside, k)), AT(p, i)));
            AT(e.far, i) = l / most((double)(AT(e.first, i + 1) - AT(e.first, i)), 1.);
        }
        off_mean(&e, p, e.off);
        off_mean(&e, e.off, e.next);
        if (turn < 0) { for (size_t i = 0; i < n; i++) AT(was, i) = tooth_of(&e, i); continue; }
        for (size_t i = 0; !turn && i < n; i++) AT(near, i) = tooth_of(&e, i) - AT(was, i) > SHARP;
        for (int ring = 0; !turn && ring < RINGS_EVEN; ring++) {
            const Flags had = COPY_OF(m, near);
            for (size_t k = 0; k < s.ends.n; k++) for (int c = 0; c < 2; c++) if (AT(had, AT(s.ends, k).v[c])) AT(near, AT(s.ends, k).v[1 - c]) = 1;
        }
        for (size_t i = 0; i < n; i++) AT(by, i) = !AT(near, i) || AT(rim, i) || (i < held.n && AT(held, i)) ? 0. : DRAWN_IN * within((tooth_of(&e, i) - AT(was, i) - TOOTH) / (TEETH - TOOTH), 0., 1.);
        for (size_t i = 0; i < n; i++) if (AT(by, i) > 0.) AT(out, i) = dsub(AT(out, i), dmul(AT(e.next, i), AT(by, i)));
    }
    mem_close(&own);
    return out;
}
