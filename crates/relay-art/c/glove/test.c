// Gloves by themselves, with no Rust round them, under the tools check.sh has: every kind on a person, what comes of each asked as a figure
// that wears them asks it; and what nobody should say of one: measures far past what a foot or a hand is, words that are none, bodies cut short.
//
// run: kinds 6
// run: odd 6
// threads: kinds 6
#include "groom/person.h"
#include "glove/glove.h"

static size_t made, refused;
static void asked(Mem *m, const Fitted *x, const Figure *f) {
    TOLD(x->mesh.at); TOLD(x->mesh.corners);
    if (x->mesh.at.n < 3 || x->hang.n < 3) bad("one of nothing");
    for (size_t i = 0; i < x->mesh.at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(AT(x->mesh.at, i).c[k])) bad("a point that is nowhere");
    for (size_t i = 0; i < x->hang.n; i++) for (size_t k = 0; k < AT(x->hang, i).n; k++) { const Share s = AT(AT(x->hang, i), k); told(&s.bone, sizeof s.bone); told(&s.by, sizeof s.by); if (s.bone >= f->joints.n) bad("a bone that is not there"); }
    const Bvh cloth = bvh_new(m, mesh_tri3s(m, f->mesh.at, f->mesh.corners), 1);
    for (size_t i = 0; i < f->mesh.at.n; i += 13) {
        V3 p = AT(f->mesh.at, i);
        if (i % 2) p = add(p, mul(chances(), 0.04f));
        const uint8_t is = (uint8_t)(x->on.hides(x->on.of, p) + 2 * x->on.under(x->on.of, p, &cloth));
        told(&is, 1);
        const V3 q[3] = {x->on.pressed ? x->on.pressed(x->on.of, p) : p, x->on.tucked(x->on.of, p, i % 3 == 0), x->on.cleared(x->on.of, p)};
        told(q, sizeof q);
        Shares on = {0};
        float much = 0.f;
        if (x->on.holds && x->on.holds(x->on.of, m, p, &on, &much)) { told(&much, sizeof much); for (size_t k = 0; k < on.n; k++) told(&AT(on, k).by, sizeof(float)); }
    }
    made++;
}
static void one(const Figure *f, const RGlovesRecipe *r, unsigned threads, bool may_fail) {
    Mem own;
    mem_open(&own);
    const char *why = NULL;
    Fitteds all = {0};
    if (!glove_make(&own, r, f, rig_stands(&own, f), f, (FittedSlot){NULL, slot_of}, threads, &all, &why))
    { refused++; if (!may_fail) bad(why); told(why, strlen(why)); }
    else for (size_t i = 0; i < all.n; i++) asked(&own, &AT(all, i), f);
    mem_close(&own);
}

// glove/in.h, whose words do not go with human/make.h's.
typedef struct { V3s at; Tris tris; FittedOfs of; Floats up; } Sheet;
typedef struct { const void *of; float (*at)(const void *of, V3 p); } Cut;
LIST(Ids, Rings);
Rings glove_keep(Mem *m, Sheet *s, Cut g);
/// Where two pieces of leather hang together in one point the edge of each is a ring of its own, whole and closed.
static float all_of(const void *of, V3 p) { (void)of; (void)p; return 1.f; }
static void pinched(void) {
    enum { N = 4 };
    Mem mem, *m = &mem;
    mem_open(m);
    Sheet s = {0};
    // Two squares of N by N, the last corner of the one the first of the other.
    for (uint32_t q = 0; q < 2; q++) for (uint32_t y = 0; y <= N; y++) for (uint32_t x = 0; x <= N; x++) if (!q || x || y) { PUSH(m, s.at, v3((float)(x + q * N), (float)(y + q * N), 0.f)); PUSH(m, s.up, 0.f); }
    for (uint32_t q = 0; q < 2; q++) for (uint32_t y = 0; y < N; y++) for (uint32_t x = 0; x < N; x++) {
        const uint32_t a = y * (N + 1) + x + q * ((N + 1) * (N + 1) - 1), b = a + 1, c = a + N + 1, d = c + 1;
        PUSH(m, s.tris, ((Tri){{a, b, d}})); PUSH(m, s.tris, ((Tri){{a, d, c}}));
        PUSH(m, s.of, FIT_UPPER); PUSH(m, s.of, FIT_UPPER);
    }
    const Rings rings = glove_keep(m, &s, (Cut){NULL, all_of});
    size_t n = 0;
    for (size_t i = 0; i < rings.n; i++) {
        const Ids r = AT(rings, i);
        n += r.n;
        for (size_t k = 0; k < r.n; k++) if (len(sub(AT(s.at, AT(r, k)), AT(s.at, AT(r, (k + 1) % r.n)))) > 1.01f) bad("a ring that is not closed");
    }
    if (rings.n != 2 || n != 2 * 4 * N) bad("an edge that touches itself is not all in rings");
    mem_close(m);
}

static RGlovesRecipe usual(const char *kind) { return (RGlovesRecipe){.kind = text_of(kind), .mat = text_of("Leather"), .stitch = true, .hide = true, .fine = 0.4}; }
static double past(double x) { return die(4) ? (double)chance() * x : die(2) ? x * 40. : 0.; }
#define MAYBE(field, value) do { if (!die(3)) { r.field.is = true; r.field.v = value; } } while (0)
int main(int n, char **a) {
    if (n < 2) return 1;
    const unsigned threads = n > 2 ? (unsigned)atoi(a[2]) : 1;
    pinched();
    Mem mem, *m = &mem;
    mem_open(m);
    const HeadLore *l = skull_lore(m, threads);
    const char *why = NULL;
    const bool odd = !strcmp(a[1], "odd");
    HumanRecipe h = of_kind(odd ? "dwarf" : "human", 5000);
    Figure *f = person(m, l, &h, threads, &why);
    if (!f) bad(why);
    if (!odd) for (int i = 0; i < GLOVE_KINDS; i++) { const RGlovesRecipe r = usual(glove_KINDS[i].name); one(f, &r, threads, false); }
    else {
        for (int i = 0; i < 14; i++) {
            RGlovesRecipe r = usual(glove_KINDS[die(GLOVE_KINDS)].name);
            MAYBE(cuff, past(0.2)); MAYBE(flare, past(0.05)); MAYBE(thick, past(0.004)); MAYBE(fingers, (double)chance()); MAYBE(straps, die(4)); MAYBE(pads, die(2)); MAYBE(tuck, die(2));
            r.stitch = die(2); r.fine = (double)chance() * 2.;
            one(f, &r, threads, true);
        }
        RGlovesRecipe r = usual("no such kind");
        one(f, &r, threads, true);
        r = usual(glove_KINDS[0].name);
        // Half of its skin, none of it, and none of its bones.
        Figure g = *f;
        g.mesh.corners.n = g.mesh.corners.n / 6 * 3;
        g.mesh.from.n = g.mesh.corners.n / 3 + 1;
        one(&g, &r, threads, true);
        g.mesh.corners.n = 0;
        g.mesh.from.n = 1;
        one(&g, &r, threads, true);
        g = *f;
        g.joints.n = 3;
        g.mesh.corners.n = 0;
        g.mesh.from.n = 1;
        one(&g, &r, threads, true);
        if (refused < 3) bad("what cannot be was made");
    }
    printf("%zu made, %zu refused, %016llx\n", made, refused, (unsigned long long)sum);
    mem_close(m);
    return 0;
}
