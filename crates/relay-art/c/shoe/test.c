// Shoes and boots by themselves, with no Rust round them, under the tools check.sh has: every kind on a person, what comes of each asked as a figure
// that wears them asks it; and what nobody should say of one: measures far past what a foot or a hand is, words that are none, bodies cut short.
//
// run: kinds 6
// run: odd 6
// threads: kinds 6
#include "groom/person.h"
#include "shoe/shoe.h"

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
/// How they stand a figure up.
static void arches(Mem *m, const ShoesMade *o, const Figure *f) {
    (void)m;
    told(&o->lift, sizeof o->lift);
    for (size_t i = 0; i < o->arches.n; i++) for (size_t v = 0; v < f->mesh.at.n; v += 17) {
        const struct Arch *a = &o->arches.p[i];
        const V3 p = AT(f->mesh.at, v), q[3] = {shoe_ARCH.moves(a, p, 1.f), shoe_ARCH.along(a, p, v3(0.f, 0.f, 1.f), 0.5f), shoe_ARCH.turned(a, p, v3(0.f, 1.f, 0.f), 1.f)};
        const float near = shoe_ARCH.own(a, p) ? shoe_ARCH.near(a, p) : 0.f;
        told(q, sizeof q);
        told(&near, sizeof near);
    }
}
/// A trouser leg that stands out 25 cm, as baggy canvas does over a boot, goes into the boot all round; a hand that hangs there does not.
static void baggy(Mem *m, const Fitted *x, const Figure *f) {
    const Pose g = rig_stands(m, f);
    const V3 knee = AT(g, rig_joint(f, "calf_l")).t, foot = AT(g, rig_joint(f, "foot_l")).t;
    const V3 mid = lerp(foot, knee, 0.72f);
    for (int i = 0; i < 12; i++) {
        const float a = (float)i * 0.5235988f;
        const V3 p = add(mid, v3(0.25f * cosf(a), 0.25f * sinf(a), 0.f)), in = x->on.tucked(x->on.of, p, true), hand = x->on.tucked(x->on.of, p, false);
        if (hypotf(in.c[0] - mid.c[0], in.c[1] - mid.c[1]) > 0.12f) bad("a baggy trouser leg stays outside of the boot it goes into");
        if (len(sub(hand, p)) > 0.f) bad("what hangs beside a boot goes into it");
    }
}
static void one(const Figure *f, const RShoesRecipe *r, unsigned threads, bool may_fail) {
    Mem own;
    mem_open(&own);
    const char *why = NULL;
    ShoesMade o = {0};
    const Figure *const skins[1] = {f};
    const bool good = shoe_make(&own, r, f, rig_stands(&own, f), (ShoeSkins){skins, 1}, (FittedSlot){NULL, slot_of}, threads, &o, &why);
    const Fitteds all = o.of;
    float high = 0.f;
    if (shoe_close(r, &high)) told(&high, sizeof high);
    if (good) arches(&own, &o, f);
    if (!good)
    { refused++; if (!may_fail) bad(why); told(why, strlen(why)); }
    else for (size_t i = 0; i < all.n; i++) { asked(&own, &AT(all, i), f); if (!may_fail && !i && recipe_is(r->kind, "riding")) baggy(&own, &AT(all, i), f); }
    mem_close(&own);
}

static RShoesRecipe usual(const char *kind) { return (RShoesRecipe){.kind = text_of(kind), .mat = text_of("Leather"), .stitch = true, .hide = true, .fine = 0.4}; }
static double past(double x) { return die(4) ? (double)chance() * x : die(2) ? x * 40. : 0.; }
#define MAYBE(field, value) do { if (!die(3)) { r.field.is = true; r.field.v = value; } } while (0)
int main(int n, char **a) {
    if (n < 2) return 1;
    const unsigned threads = n > 2 ? (unsigned)atoi(a[2]) : 1;
    Mem mem, *m = &mem;
    mem_open(m);
    const HeadLore *l = skull_lore(m, threads);
    const char *why = NULL;
    const bool odd = !strcmp(a[1], "odd");
    HumanRecipe h = of_kind(odd ? "dwarf" : "human", 5000);
    Figure *f = person(m, l, &h, threads, &why);
    if (!f) bad(why);
    if (!odd) for (int i = 0; i < SHOE_KINDS; i++) { const RShoesRecipe r = usual(shoe_KINDS[i].name); one(f, &r, threads, false); }
    else {
        for (int i = 0; i < 14; i++) {
            RShoesRecipe r = usual(shoe_KINDS[die(SHOE_KINDS)].name);
            MAYBE(high, past(1.)); MAYBE(heel, past(0.1)); MAYBE(sole, past(0.03)); MAYBE(platform, past(0.03)); MAYBE(ahead, past(0.03)); MAYBE(loose, past(0.02)); MAYBE(slouch, past(1.)); MAYBE(cuff, past(0.1));
            MAYBE(shape, text_of(shoe_SHAPES[die(SHOE_SHAPES)])); MAYBE(toe, die(5) ? text_of(shoe_TOES[die(SHOE_TOES)]) : text_of("no such toe")); MAYBE(laces, die(2)); MAYBE(straps, die(4)); MAYBE(cap, die(2)); MAYBE(lugs, die(2));
            r.fine = (double)chance() * 2.;
            one(f, &r, threads, true);
        }
        RShoesRecipe r = usual("no such kind");
        one(f, &r, threads, true);
        r = usual(shoe_KINDS[0].name);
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
