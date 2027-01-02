// How a layer cracks, by itself for the checkers (check.sh), against what is known of real ones.
//   test known         a flat piece of 1 mm paint: cracks end on older ones, near a right angle, which a net of cells never does; plates of very different sizes; twice as thick, twice as far apart
//   test ways          under a pull across the grain they run along it; a narrow strip cracks across; the first begins at the weak place; where there is no layer there is no crack; over a fold none goes
//   test many          six pieces of their own on one thread and on three
//   test odd <n>       n spoilt layers on spoilt skins: what comes is numbers, and plates that are there
//   test long <n>      a flat piece with n places: for a clock
// run: known
// run: ways
// run: odd 60
// threads: many
#include <stdio.h>
#include <stdlib.h>
#include "craze/craze.h"

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint64_t dice = 1;
static double roll(void) { dice = dice * 6364136223846793005u + 1442695040888963407u; return (double)(dice >> 11) / 9007199254740992.; }
typedef struct { V3s at; Tris f; CrazeSites on; } Layer;
/// A flat piece wide by high with its left lower corner at `from`, n by k squares, and three places for each `deep` squared, as relay_art.py strews them.
static void piece(Mem *m, Layer *l, V3 from, double wide, double high, double deep, uint32_t n, uint32_t k) {
    const uint32_t first = (uint32_t)l->at.n, tri = (uint32_t)l->f.n;
    for (uint32_t j = 0; j <= k; j++) for (uint32_t i = 0; i <= n; i++) PUSH(m, l->at, add(from, v3((float)(wide * i / n), (float)(high * j / k), 0.f)));
    for (uint32_t j = 0; j < k; j++) for (uint32_t i = 0; i < n; i++) { const uint32_t a = first + j * (n + 1) + i, d = a + n + 1; PUSH(m, l->f, ((Tri){{a, a + 1, d + 1}})); PUSH(m, l->f, ((Tri){{a, d + 1, d}})); }
    for (size_t s = (size_t)(wide * high / (deep * deep) * 3.); s--;) {
        const double x = roll() * n, y = roll() * k;
        const uint32_t i = (uint32_t)x, j = (uint32_t)y;
        PUSH(m, l->on.at, add(from, v3((float)(wide * x / n), (float)(high * y / k), 0.f)));
        PUSH(m, l->on.tri, tri + (j * n + i) * 2 + (y - j > x - i));
        PUSH(m, l->on.pull, 1.f); PUSH(m, l->on.bear, (float)(.8 + .45 * roll())); PUSH(m, l->on.deep, (float)deep);
    }
}
static const Craze USUAL = {.across = 1., .far = 2., .rough = .3, .sharp = .7, .seed = 1};
static int by_size(const void *a, const void *b) { const double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static double long_of(const Crazed *c) { double all = 0.; for (size_t i = 0; i < c->bits.n; i++) all += (double)len(sub(AT(c->bits, i).b, AT(c->bits, i).a)); return all; }
/// Whatever comes: numbers, older ones older, plates that are there, and each of them is somewhere.
static void sound(Mem *m, const Layer *l, const Crazed *c) {
    if (c->plate.n != l->on.at.n) SAY("%zu places have a plate, of %zu\n", c->plate.n, l->on.at.n);
    Ids seen = {0}; SIZED(m, seen, (size_t)c->plates + 1);
    for (size_t i = 0; i < c->plate.n; i++) { const uint32_t p = AT(c->plate, i); if (p != UINT32_MAX && p >= c->plates) SAY("plate %u of %u\n", p, c->plates); if (p != UINT32_MAX) AT(seen, p) = 1; }
    for (size_t i = 0; i < c->bits.n; i++) for (int k = 0; k < 2; k++) if (AT(c->bits, i).side[k] < c->plates) AT(seen, AT(c->bits, i).side[k]) = 1;
    for (uint32_t p = 0; p < c->plates; p++) if (!AT(seen, p)) SAY("plate %u is nowhere\n", p);
    for (size_t i = 0; i < c->bits.n; i++) {
        const CrazeBit *b = &AT(c->bits, i);
        for (int k = 0; k < 3; k++) if (!isfinite(b->a.c[k]) || !isfinite(b->b.c[k]) || !isfinite(b->n.c[k])) SAY("a bit that is no number\n");
        if (!isfinite(b->born) || !isfinite(b->open) || b->crack >= c->cracks) SAY("bit %zu: born %g open %g crack %u\n", i, (double)b->born, (double)b->open, b->crack);
        for (int k = 0; k < 2; k++) if (b->side[k] >= c->plates) SAY("beside bit %zu is plate %u of %u\n", i, b->side[k], c->plates);
    }
    for (size_t i = 0; i < c->meets.n; i++) if (AT(c->meets, i).old > AT(c->meets, i).born) SAY("one ended on a younger one\n");
    for (size_t i = 0; i < c->meets.n; i++) { const CrazeMeet *e = &AT(c->meets, i); if (e->bit >= c->bits.n || e->on >= c->bits.n || AT(c->bits, e->bit).born != e->born || AT(c->bits, e->on).born != e->old) SAY("meeting %zu is of bits %u and %u\n", i, e->bit, e->on); }
}
static void known(Mem *m) {
    double apart[3];
    for (int t = 0; t < 3; t++) {
        const double deep = .00125 * (1 << t);
        Layer l = {0};
        piece(m, &l, v3(0.f, 0.f, 0.f), .1, .1, deep, 20, 20);
        const Crazed c = craze_all(m, &l.at, &l.f, &l.on, &USUAL, 1);
        sound(m, &l, &c);
        apart[t] = 2. * .01 / long_of(&c);                         // of plates as wide as high
        // At each end on an older one, how the last bit stands to the bit it ends on. In a net three run together at 120 degrees.
        Reals off = {0};
        for (size_t i = 0; i < c.meets.n; i++) {
            const CrazeMeet *e = &AT(c.meets, i);
            const CrazeBit *new_ = &AT(c.bits, e->bit), *old = &AT(c.bits, e->on);
            const V3 w = sub(old->b, old->a);
            if (len(sub(new_->b, e->at)) > 0.f || len(sub(old->b, e->at)) > 0.f || !(len(w) > 0.f)) SAY("they do not meet there\n");
            PUSH(m, off, 90. - acos(least(1., fabs((double)dot(unit(sub(new_->b, new_->a)), unit(sub(old->b, old->a)))))) * 57.29577951308232);
        }
        qsort(off.p, off.n, sizeof *off.p, by_size);
        Reals big = {0}; SIZED(m, big, c.plates);
        double mean = 0., wide = 0.;
        for (size_t i = 0; i < c.plate.n; i++) if (AT(c.plate, i) != UINT32_MAX) AT(big, AT(c.plate, i)) += 1.;
        for (size_t i = 0; i < big.n; i++) mean += AT(big, i) / (double)big.n;
        for (size_t i = 0; i < big.n; i++) wide += (AT(big, i) - mean) * (AT(big, i) - mean) / (double)big.n;
        printf("%.2f mm thick: %u cracks, %u plates, %zu meetings, off a right angle: half under %.0f degrees, nine in ten under %.0f; %.1f mm apart; sizes vary by %.2f\n",
            deep / 2.5 * 1e3, c.cracks, c.plates, c.meets.n, AT(off, off.n / 2), AT(off, off.n * 9 / 10), apart[t] * 1e3, sqrt(wide) / mean);
        // A plate more for each crack that met something at both its ends; where the bits of a side change from one plate to another something ended there.
        if ((double)c.plates < .8 * c.cracks || (double)c.plates > 1.3 * c.cracks) SAY("%u plates of %u cracks\n", c.plates, c.cracks);
        for (size_t i = 1; i < c.bits.n; i++) {
            const CrazeBit *a = &AT(c.bits, i - 1), *b = &AT(c.bits, i);
            if (a->crack != b->crack || len(sub(a->b, b->a)) > 0.f || (a->side[0] == b->side[0] && a->side[1] == b->side[1])) continue;
            bool ends = false;
            for (size_t k = 0; k < c.meets.n && !ends; k++) ends = AT(c.meets, k).on == i - 1;
            if (!ends) SAY("beside bits %zu and %zu lie two plates, and nothing ends there\n", i - 1, i);
        }
        if (AT(off, off.n / 2) > 20.) SAY("they do not end at right angles\n");
        if (sqrt(wide) / mean < .35 || sqrt(wide) / mean > 1.2) SAY("plates all alike, or a few with everything\n");      // a net of cells has .6 too: it is the corners that tell the two apart
        if (apart[t] < 3. * deep / 2.5 || apart[t] > 10. * deep / 2.5) SAY("not 3 to 10 thicknesses apart\n");
    }
    for (int t = 1; t < 3; t++) if (fabs(apart[t] / apart[t - 1] - 2.) > .35) SAY("twice as thick, and %.2f times as far apart\n", apart[t] / apart[t - 1]);
}
/// How much of the length of the cracks runs along x.
static double along_x(const Crazed *c) { double x = 0.; for (size_t i = 0; i < c->bits.n; i++) x += fabs((double)(AT(c->bits, i).b.c[0] - AT(c->bits, i).a.c[0])); return x / long_of(c); }
static void ways(Mem *m) {
    Craze how = USUAL;
    Layer l = {0};
    piece(m, &l, v3(0.f, 0.f, 0.f), .1, .1, .0025, 20, 20);
    for (size_t i = 0; i < l.on.at.n; i++) PUSH(m, l.on.grain, v3(1.f, 0.f, 0.f));
    how.across = 2.5; how.far = 1.5;
    Crazed c = craze_all(m, &l.at, &l.f, &l.on, &how, 1);
    sound(m, &l, &c);
    printf("drawn across the grain: %.2f along it\n", along_x(&c));
    if (along_x(&c) < .8) SAY("they do not run with the grain\n");
    l = (Layer){0};
    piece(m, &l, v3(0.f, 0.f, 0.f), .2, .004, .0025, 80, 2);
    c = craze_all(m, &l.at, &l.f, &l.on, &USUAL, 1);
    sound(m, &l, &c);
    printf("a strip: %u cracks, %.2f along it\n", c.cracks, along_x(&c));
    if (c.cracks < 8 || along_x(&c) > .5) SAY("a strip does not crack across\n");
    l = (Layer){0};
    piece(m, &l, v3(0.f, 0.f, 0.f), .1, .1, .0025, 20, 20);
    const V3 weak = v3(.07f, .03f, 0.f);
    for (size_t i = 0; i < l.on.at.n; i++) { if (len(sub(AT(l.on.at, i), weak)) < .003f) AT(l.on.bear, i) = .4f; if (AT(l.on.at, i).c[0] < .03f) AT(l.on.pull, i) = 0.f; }
    c = craze_all(m, &l.at, &l.f, &l.on, &USUAL, 1);
    sound(m, &l, &c);
    float soon = INFINITY, near_ = INFINITY;
    for (size_t i = 0; i < c.bits.n; i++) {
        const CrazeBit *b = &AT(c.bits, i);
        if (b->born < soon) { soon = b->born; near_ = INFINITY; }
        if (b->born == soon) near_ = leastf(near_, len(sub(b->a, weak)));
        if (b->b.c[0] < .027f) SAY("a crack where there is no layer\n");
    }
    printf("the first crack comes at %.2f, %.1f mm from the weak place\n", (double)soon, (double)near_ * 1e3);
    if (near_ > .004f) SAY("the first is not where it is weak\n");
    // A sheet folded square along y = .05: the layer ends at the fold.
    l = (Layer){0};
    piece(m, &l, v3(0.f, 0.f, 0.f), .1, .1, .0025, 20, 20);
    for (size_t i = 0; i < l.at.n; i++) { V3 *v = &AT(l.at, i); if (v->c[1] > .05f) *v = v3(v->c[0], .05f, v->c[1] - .05f); }
    for (size_t i = 0; i < l.on.at.n; i++) { V3 *v = &AT(l.on.at, i); if (v->c[1] > .05f) *v = v3(v->c[0], .05f, v->c[1] - .05f); }
    c = craze_all(m, &l.at, &l.f, &l.on, &USUAL, 1);
    sound(m, &l, &c);
    Ids sides = {0}; SIZED(m, sides, c.cracks);
    for (size_t i = 0; i < c.bits.n; i++) { const CrazeBit *b = &AT(c.bits, i); const float up = (b->a.c[2] + b->b.c[2]) * .5f, out = .05f - (b->a.c[1] + b->b.c[1]) * .5f; if (up > 1e-5f || out > 1e-5f) AT(sides, b->crack) |= up > out ? 2u : 1u; }
    for (size_t i = 0; i < sides.n; i++) if (AT(sides, i) == 3) SAY("crack %zu goes over the fold\n", i);
    printf("none goes over a fold, of %u\n", c.cracks);
}
static Layer six(Mem *m) { Layer l = {0}; for (int i = 0; i < 6; i++) piece(m, &l, v3(0.f, 0.f, (float)i), .02 + .01 * i, .04, .0025, 8, 8); return l; }
static void many(Mem *m) {
    const Layer l = six(m);
    const Crazed a = craze_all(m, &l.at, &l.f, &l.on, &USUAL, 1), b = craze_all(m, &l.at, &l.f, &l.on, &USUAL, 3);
    sound(m, &l, &a);
    if (a.bits.n != b.bits.n || a.meets.n != b.meets.n || a.plates != b.plates || a.cracks != b.cracks || memcmp(a.bits.p, b.bits.p, a.bits.n * sizeof *a.bits.p) || memcmp(a.meets.p, b.meets.p, a.meets.n * sizeof *a.meets.p) || memcmp(a.plate.p, b.plate.p, a.plate.n * sizeof *a.plate.p)) SAY("three threads say something else\n");
    printf("six pieces, %u cracks: the same on three threads\n", a.cracks);
}
static void odd(Mem *m, int n) {
    size_t cracks = 0;
    for (int i = 0; i < n; i++) {
        const size_t mark = (size_t)i;
        dice = 77u + mark;
        Layer l = {0};
        piece(m, &l, v3(0.f, 0.f, 0.f), .03, .03, .0025, 5, 5);
        // Each roll in a line of its own: in what order those of one line are thrown is the compiler's to say.
        double a, b, d;
#define ROLLS (a = roll(), b = roll(), d = roll())
        for (int k = (int)(roll() * 6.); k--;) { ROLLS; AT(l.at, (size_t)(a * (double)l.at.n)).c[(int)(b * 3.)] = (float)((d - .5) * .05); }           // places not on their triangles any more
        for (int k = (int)(roll() * 6.); k--;) { ROLLS; AT(l.f, (size_t)(a * (double)l.f.n)).v[(int)(b * 3.)] = (uint32_t)(d * (double)l.at.n); }      // holes, three at an edge, no area
        for (int k = (int)(roll() * 30.); k--;) { ROLLS; AT(l.on.tri, (size_t)(a * (double)l.on.at.n)) = (uint32_t)(b * (double)l.f.n); }
        for (int k = (int)(roll() * 30.); k--;) { ROLLS; AT(l.on.deep, (size_t)(a * (double)l.on.at.n)) = (float)(.0008 + b * .006); }
        for (int k = (int)(roll() * 30.); k--;) { ROLLS; AT(l.on.pull, (size_t)(a * (double)l.on.at.n)) = (float)(b * 1000.); }
        if (i % 3 == 0) for (size_t k = 0; k < l.on.at.n; k++) { ROLLS; PUSH(m, l.on.grain, v3((float)(a - .5), (float)(b - .5), i % 2 ? 0.f : (float)(1e5 * d))); }
        ROLLS;
        const double sharp = roll() * 2. - 1.;
#undef ROLLS
        const Craze how = {.across = .05 + a * (i % 4 ? 2. : 20.), .far = .1 + b * 6., .rough = d * 4., .sharp = sharp, .seed = mark};
        const Crazed c = craze_all(m, &l.at, &l.f, &l.on, &how, 1);
        sound(m, &l, &c);
        for (size_t k = 0; k < c.bits.n; k++) if (len(AT(c.bits, k).b) > .2f) SAY("%d: a crack runs off into the air, %g m from a skin of 3 cm\n", i, (double)len(AT(c.bits, k).b));
        cracks += c.cracks;
    }
    printf("%d spoilt ones, %zu cracks, all of them numbers\n", n, cracks);
}
int main(int argc, char **argv) {
    Mem m;
    mem_open(&m);
    if (argc > 1 && !strcmp(argv[1], "known")) known(&m);
    else if (argc > 1 && !strcmp(argv[1], "ways")) ways(&m);
    else if (argc > 1 && !strcmp(argv[1], "many")) many(&m);
    else if (argc > 2 && !strcmp(argv[1], "odd")) odd(&m, atoi(argv[2]));
    else if (argc > 2 && !strcmp(argv[1], "long")) { Layer l = {0}; const double wide = sqrt(atof(argv[2]) / 3.) * .0025; piece(&m, &l, v3(0.f, 0.f, 0.f), wide, wide, .0025, 20, 20); const Crazed c = craze_all(&m, &l.at, &l.f, &l.on, &USUAL, 4); printf("%zu places, %u cracks\n", l.on.at.n, c.cracks); }
    else SAY("test known | ways | many | odd <n> | long <n>\n");
    mem_close(&m);
    return 0;
}
