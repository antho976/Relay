// What is told, and from when on.
//
// The bounds stand between the makers' models that judges held for painted or strewn (two boats, five sets of drums, torches, packs, soldiers) and sound ones by other people:
// the Khronos samples and 230 props of Poly Haven, many of them scans of worn things.
//
// Drawn on. Real things have colour without relief too, and it is told apart by what it lies on. Print, labels and painted ornament are strong (.08 of black to white and more
// round each mark; cracks, grain and chips .06 to .075), stand on a ground without any noise, or are most of the surface; a glaze, a varnish and a lens are smooth.
//
// Strewn. How evenly marks lie parts nothing by itself: grain, bark, tarmac and stones are strewn as evenly as dice throw them. Wear is what stands out clearly, light on dark and
// not both, is longer than it is wide, lies every way (grain lies one way) and is of many sizes (grains are of one).
//
// Not told, for it could not be told truly: one roughness for two stuffs (two paints, a print, a stained cloth shine alike in sound models as often), and one light line along
// every edge (sound barrels, benches, blades and cans have it on three quarters of their edges and more).
#include "caught/in.h"

const char *const caught_words[CAUGHT_KINDS] = {"drawn on", "strewn"};
static const double SPREAD = .25, ALONE = .12, PRINT = .08, GROUND = .6, COVERED = .28, SMOOTH = .5, EVEN = 1.9;
enum { STROKES = 250, MOST = 8 };
const char *caught_name(const CaughtStuff *s, uint32_t tri) { const BodyOf *b = s->b; return tri < b->part.n && b->part.p[tri] < b->parts.n && b->parts.p[b->part.p[tri]].name ? b->parts.p[b->part.p[tri]].name : ""; }
static const char *stuff_of(const CaughtStuff *s) { return s->mat < s->b->mats.n && s->b->mats.p[s->mat] && *s->b->mats.p[s->mat] ? s->b->mats.p[s->mat] : "its surface"; }
/// Whether its unanswered marks can be cracks, grain, chips: no print, no glaze, no bare metal, whose polish is all colour.
static bool built(const CaughtDrawn *d) { return d->bare >= ALONE && d->strong < PRINT && d->flat < GROUND && d->marks < COVERED && d->rough > SMOOTH && d->metal < SMOOTH; }
/// Whether they are strokes of wear.
static bool strokes(const CaughtStrewn *q) {
    return q->n >= STROKES && q->cells >= 15 && q->long_ >= .003 && q->long_ < .03 && q->slim >= 2.2 && q->ways >= .4 && q->sizes >= .65 && q->clear >= .17 && q->clear >= 2.4 * q->noise && q->dark < .6 && q->share >= .02 && q->share < .2 && q->area >= .03;
}
/// What was found on one stuff.
typedef struct { uint32_t mat; double area; float is[CAUGHT_KINDS]; size_t more[CAUGHT_KINDS]; Fault worst[CAUGHT_KINDS]; } Found;
LIST(Found, Founds);
LIST(Mem, Mems);
typedef struct { const BodyOf *b; const V2s *uv; const Ids *slots; unsigned threads; Founds all; Mems each; } Job_;
static void one(Mem *m, Mem *own, const Job_ *o, Found *f) {
    CaughtStuff s;
    CaughtDrawn d;
    Flags marked = {0};
    uint32_t tri;
    if (!caught_stuff(own, o->b, o->uv, o->slots, f->mat, o->threads, &s)) return;
    caught_drawn(own, &s, &marked, &d);
    if (built(&d)) {
        f->is[CAUGHT_DRAWN] = (float)d.spread;
        if (d.spread >= SPREAD) {
            const size_t x = d.x + CAUGHT_TILE / 2, y = d.y + CAUGHT_TILE / 2;
            const V3 at = caught_at(&s, x < s.w ? x : s.w - 1, y < s.h ? y : s.h - 1, &tri);
            f->more[CAUGHT_DRAWN] = 1;
            f->worst[CAUGHT_DRAWN] = (Fault){.check = caught_words[CAUGHT_DRAWN], .worth = leastf(1.5f * (float)(d.spread / SPREAD), 3.f), .part = ask_say(m, "%s", caught_name(&s, tri)), .fix = "", .at = {true, at}, .near = s.pixel * 200.f,
                .text = ask_say(m, "cracks, grain or chips of %s are only in its colour over %.0f%% of its picture (here %.0f%% of them): under them the relief leans %.0f degrees, the roughness stays %.2f and the mesh has no edge; put the same height into the normal picture, and a roughness of their own", stuff_of(&s), 100. * d.spread, 100. * d.worst, d.lean, d.rough)};
        }
    }
    const CaughtStrewns all = caught_strewn(own, &s, &marked);
    for (size_t j = 0; j < all.n; j++) {
        const CaughtStrewn *q = &all.p[j];
        if (!strokes(q)) continue;
        f->is[CAUGHT_STREWN] = mostf(f->is[CAUGHT_STREWN], (float)(1. / most(q->even, .1)));
        const float worth = 1.f + leastf(10.f * (float)q->area, 1.5f);
        if (!(q->even <= EVEN)) continue;
        f->more[CAUGHT_STREWN]++;
        if (!(worth > f->worst[CAUGHT_STREWN].worth)) continue;
        const V3 at = caught_at(&s, q->x, q->y, &tri);
        f->worst[CAUGHT_STREWN] = (Fault){.check = caught_words[CAUGHT_STREWN], .worth = worth, .part = ask_say(m, "%s", caught_name(&s, tri)), .fix = "", .at = {true, at}, .near = s.pixel * 200.f,
            .text = ask_say(m, "%zu light strokes, most near %.0f mm long, lie all over this piece of %s nearly as evenly as dice throw them (%.1f; dice 1): like confetti; keep wear to edges and to where hands, ropes, water or feet rub, and leave the rest whole", q->n, 1e3 * q->long_, stuff_of(&s), q->even)};
    }
}
static void stuffs(void *of, size_t from, size_t to) {
    Job_ *o = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        one(&AT(o->each, i), &own, o, &AT(o->all, i));
        mem_close(&own);
    }
}
static int by_area(const void *a, const void *b) { const Found *x = a, *y = b; return x->area < y->area || x->area > y->area ? (x->area < y->area) - (x->area > y->area) : (x->mat > y->mat) - (x->mat < y->mat); }
Faults caught_faults(Mem *m, const BodyOf *b, unsigned threads, CaughtNumber numbers[CAUGHT_KINDS]) {
    Faults out = {0};
    const Mesh *me = b->mesh;
    const Layer *l = mesh_layer(me, "uv"), *k = mesh_layer(me, "mat");
    numbers[CAUGHT_DRAWN] = (CaughtNumber){0.f, (float)SPREAD, "of a stuff's picture under marks that only the colour has"};
    numbers[CAUGHT_STREWN] = (CaughtNumber){0.f, (float)(1. / EVEN), "as evenly strewn as by dice (1), the light strokes of a piece"};
    if (!l || l->data.kind != OF_V2 || l->by != BY_CORNER || l->data.v2.n != me->corners.n || !me->corners.n) return out;
    const Ids *slots = k && k->data.kind == OF_U32 && k->by == BY_FACE && k->data.u32.n == me->corners.n / 3 ? &k->data.u32 : NULL;
    Mem own;
    mem_open(&own);
    Job_ o = {.b = b, .uv = &l->data.v2, .slots = slots};
    // The largest few: what little is seen of the others is no reason to keep a maker waiting.
    double whole_ = 0.;
    SIZED(&own, o.all, b->looks.n);
    for (uint32_t i = 0; i < b->looks.n; i++) o.all.p[i] = (Found){.mat = i};
    for (size_t t = 0; t < me->corners.n / 3; t++) {
        const uint32_t i = slots ? AT(*slots, t) : 0;
        const V3 p = AT(me->at, AT(me->corners, t * 3));
        const double area = (double)len(cross(sub(AT(me->at, AT(me->corners, t * 3 + 1)), p), sub(AT(me->at, AT(me->corners, t * 3 + 2)), p)));
        if (i < o.all.n && isfinite(area)) { o.all.p[i].area += area; whole_ += area; }
    }
    if (o.all.n > 1) qsort(o.all.p, o.all.n, sizeof *o.all.p, by_area);
    while (o.all.n && (o.all.n > MOST || !(o.all.p[o.all.n - 1].area > .01 * whole_))) o.all.n--;
    // Side by side, and what threads are left over inside of each. Each has room of its own for its words.
    SIZED(&own, o.each, o.all.n);
    for (size_t i = 0; i < o.all.n; i++) mem_open(&o.each.p[i]);
    o.threads = o.all.n && threads > o.all.n ? threads / (unsigned)o.all.n : 1;
    share(o.all.n, 1, threads, stuffs, &o);
    for (int i = 0; i < CAUGHT_KINDS; i++) {
        Fault worst = {0};
        size_t more = 0;
        for (size_t j = 0; j < o.all.n; j++) {
            const Found *f = &o.all.p[j];
            numbers[i].is = mostf(numbers[i].is, f->is[i]);
            more += f->more[i];
            if (f->more[i] && f->worst[i].worth > worst.worth) worst = f->worst[i];
        }
        if (!more) continue;
        worst.part = ask_say(m, "%s", worst.part);
        worst.text = more > 1 ? ask_say(m, "%s (and so on %zu more)", worst.text, more - 1) : ask_say(m, "%s", worst.text);
        PUSH(m, out, worst);
    }
    for (size_t i = 0; i < o.all.n; i++) mem_close(&o.each.p[i]);
    mem_close(&own);
    if (out.n == 2 && out.p[1].worth > out.p[0].worth) { const Fault x = out.p[0]; out.p[0] = out.p[1]; out.p[1] = x; }
    return out;
}
