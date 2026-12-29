// What lives in the sea by itself, with no Rust round it, for the checkers:
//   test all <threads>   every kind as it is meant and coarse: its faces the right way out, what holds each point, its meshes, every clip and whether it comes round
//   test odd <n>         n of them with their sliders anywhere they may be, all shapes finite and held
//   test paint 1         every coat on a kind that wears it, and its scales, in one number
//   test shoal <n>       n shoals: as many triangles as asked for, each fish alike but for its place, all within its ball
// run: all 1
// run: odd 40
// run: paint 1
// run: shoal 6
// threads: all 4
#include <stdio.h>
#include <stdlib.h>
#include "fish/work.h"
#include "fish/scales.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static double some(uint32_t *s, double lo, double hi) { return lo + (hi - lo) * (double)(next(s) % 4096u) / 4095.; }
static uint64_t sum = 14695981039346656037u;
static size_t made, clips, faults;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(double x) { uint64_t b; memcpy(&b, &x, 8); put(&b, 8); }
#define WANT(is, ...) do { if (!(is)) { faults++; printf("WRONG: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint32_t root_of(Ids *up, uint32_t v) { while (AT(*up, v) != v) { AT(*up, v) = AT(*up, AT(*up, v)); v = AT(*up, v); } return v; }
/// Each thing in it that hangs together holds a room: what is wound the wrong way holds less than none.
static void wound(Mem *m, const char *kind, const FishPart *p, FishStuff s) {
    Ids up = {0}; Floats room = {0}; const size_t n = p->at.n; Ats size = {0};
    SIZED(m, up, n); SIZED(m, room, n); SIZED(m, size, n);
    for (size_t i = 0; i < n; i++) { up.p[i] = (uint32_t)i; room.p[i] = 0.f; size.p[i] = 0; }
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 2; k++) { const uint32_t a = root_of(&up, p->tris.p[t].v[0]), b = root_of(&up, p->tris.p[t].v[k + 1]); if (a != b) AT(up, a) = b; }
    for (size_t t = 0; t < p->tris.n; t++) {
        const uint32_t *v = p->tris.p[t].v, r = root_of(&up, v[0]); const V3 o = AT(p->at, r);
        AT(room, r) += dot(sub(AT(p->at, v[0]), o), cross(sub(AT(p->at, v[1]), o), sub(AT(p->at, v[2]), o))); AT(size, r)++;
    }
    // What lines a mouth is seen from its inside.
    const bool in = s == FISH_MOUTH && strcmp(kind, "jellyfish") != 0; size_t wrong = 0;
    for (size_t i = 0; i < n; i++) wrong += size.p[i] > 0 && (in ? room.p[i] > 0.f : room.p[i] < 0.f);
    WANT(!wrong, "%s: %zu things of its %s are wound the wrong way", kind, wrong, fish_stuff_name(fish_kind(recipe_words(kind)), s));
}
static void one(const FishKind *k, const RFish *r, bool moves, unsigned threads) {
    Mem mem, *m = &mem; mem_open(m); const FishBuilt *b = fish_built(m, r); size_t faces = 0; const float far = (float)r->long_ * 3.f;
    made++;
    for (size_t i = 0; i < b->bones.n; i++) {
        const MechBone *x = &b->bones.p[i]; bool before = !x->parent;
        for (size_t j = 0; j < i && !before; j++) before = !strcmp(b->bones.p[j].name, x->parent);
        WANT(before == (i > 0 || !x->parent), "%s: %s hangs on %s, which is not there before it", k->name, x->name, x->parent ? x->parent : "nothing");
        for (int c = 0; c < 3; c++) { WANT(fabsf(x->at.c[c]) < far, "%s: %s is nowhere", k->name, x->name); num((double)x->at.c[c]); }
    }
    for (int s = 0; s < FISH_STUFFS; s++) {
        const FishPart *p = &b->part[s]; const char *why = NULL; Mesh mesh; const RFishPiece piece = {.fish = *r, .piece = (uint32_t)s};
        WANT(fish_has(k, (FishStuff)s) == (p->tris.n > 0), "%s: %s is told wrongly", k->name, fish_stuff_name(k, (FishStuff)s));
        if (!p->tris.n) { WANT(!fish_make(m, &piece, b, threads, &mesh, &why) && why, "%s: a mesh of nothing", k->name); continue; }
        faces += p->tris.n;
        for (size_t v = 0; v < p->at.n; v++) {
            float all = 0.f;
            for (int c = 0; c < 4; c++) { const Share h = p->hang.p[v].c[c]; all += h.by; WANT(h.bone < b->bones.n && h.by >= 0.f, "%s: held by no bone", k->name); }
            WANT(fabsf(all - 1.f) < 1e-3f, "%s: a point held by %g", k->name, (double)all);
            for (int c = 0; c < 3; c++) if (!(fabsf(p->at.p[v].c[c]) < far)) { WANT(false, "%s: a point of its %s is nowhere", k->name, fish_stuff_name(k, (FishStuff)s)); break; }
        }
        wound(m, k->name, p, (FishStuff)s);
        WANT(fish_make(m, &piece, b, threads, &mesh, &why) && faces_of(&mesh) == p->tris.n, "%s: %s", k->name, why ? why : "another mesh");
        num((double)p->at.n); num((double)p->tris.n); for (size_t v = 0; v < p->at.n; v += 7) for (int c = 0; c < 3; c++) num((double)p->at.p[v].c[c]);
    }
    WANT(faces <= r->tris || r->tris < 5000, "%s: %zu triangles where %u were asked for", k->name, faces, r->tris);
    for (size_t i = 0; moves && i < fish_ACTED; i++) for (int go = 0; go < 2; go++) {
        const char *what = fish_does(k, i); const MechAsk ask = {.much = 1., .travel = go != 0};
        if (!what) continue;
        const MechMoved c = fish_moved(m, r, b, what, &ask, !strcmp(what, "turn") ? 90. : go ? 20. : 0., 30.); clips++;
        WANT(c.seconds > 0.1 && c.seconds <= 60., "%s %s: %g seconds", k->name, what, c.seconds);
        for (size_t t = 0; t < c.keys.n; t++) {
            const MechKeys *q = &c.keys.p[t].keys; const MechKey *a = &AT(*q, 0), *z = &AT(*q, q->n - 1); double worst = 0., step = 0.;
            for (size_t f = 0; f < q->n; f++) for (int e = 0; e < 3; e++) { WANT(isfinite(q->p[f].rot.c[e]) && isfinite(q->p[f].at.c[e]), "%s %s: a key that is no number", k->name, what); }
            // A turn is told in three, which may leap where the turn does not.
            for (size_t f = 1; f < q->n; f++) step = most(step, (double)quat_degrees(quat_norm(quat_mul(quat_euler(q->p[f].rot), quat_inv(quat_euler(q->p[f - 1].rot))))));
            for (int e = 0; e < 3; e++) worst = most(worst, most(fabs(a->rot.c[e] - z->rot.c[e]), fabs(a->at.c[e] - z->at.c[e])));
            if (c.looped && !go) WANT(worst < 1e-6, "%s %s: %s does not come round, by %g", k->name, what, c.keys.p[t].bone, worst);
            WANT(step < 60., "%s %s: %s leaps %g degrees in a frame", k->name, what, c.keys.p[t].bone, step);
            num(a->rot.c[0]); num(z->rot.c[2]); num(z->at.c[1]);
        }
    }
    mem_close(m);
}
static void all(unsigned threads) {
    for (size_t i = 0; i < fish_MANY; i++) {
        RFish r = fish_usual(&fish_KINDS[i]);
        WANT(fish_kind(r.kind) == &fish_KINDS[i] && fish_coated(r.coat), "%s: not known by its name or its coat", fish_KINDS[i].name);
        one(&fish_KINDS[i], &r, true, threads);
        r.tris = 4000;
        one(&fish_KINDS[i], &r, false, threads);
    }
}
static void odd(size_t n) {
    uint32_t s = 7;
    for (size_t i = 0; i < n; i++) {
        const FishKind *k = &fish_KINDS[i % fish_MANY]; RFish r = fish_usual(k); const bool end = i % 3 == 0;
#define ONE(lo, hi) ({ const double x_ = some(&s, lo, hi); end ? (next(&s) % 2 ? lo : hi) : x_; })
        r.long_ *= ONE(0.1, 10.); r.bulk = ONE(0.5, 1.8); r.head = ONE(0.6, 1.5); r.fins = ONE(0.3, 2.5); r.tail = ONE(0.4, 2.5); r.tris = 4000 + next(&s) % 40000;
        one(k, &r, i % 4 == 0, 1);
    }
}
static void paint(void) {
    for (size_t i = 0; i < fish_coats(); i++) for (size_t j = 0; j < fish_MANY; j++) {
        Mem mem, *m = &mem; mem_open(m); RFish r = fish_usual(&fish_KINDS[j]); r.coat = recipe_words(fish_coat(i));
        const RTexture t = fish_texture(m, &r, 0, (RSpan){0}); const RStuffs of = fish_stuffs(m, &r, (RSpan){0}); const Text all_ = recipe_debug(m, recipe_way_RTexture(), &t);
        for (int s = 0; s < FISH_STUFFS; s++) { bool is = false; for (size_t q = 0; q < t.mats.n; q++) is |= recipe_is(t.mats.p[q].a, fish_stuff_name(&fish_KINDS[j], (FishStuff)s)) && t.mats.p[q].b.layers.n; WANT(is == fish_has(&fish_KINDS[j], (FishStuff)s), "%s %s: its %s has no paint", fish_KINDS[j].name, fish_coat(i), fish_stuff_name(&fish_KINDS[j], (FishStuff)s)); }
        WANT(of.n, "%s: no stuff", fish_KINDS[j].name); put(all_.p, all_.n); made++;
        mem_close(m);
    }
    WANT(fish_coated(T("#8a6b4f")) && !fish_coated(T("#8a6b")) && !fish_coated(T("plaid")) && !fish_coated(T("")), "a coat that is none, or none that is");
    // Every place is on a scale, and one a pixel cannot show is even.
    double rise = 0.;
    for (int i = 0; i < 20000; i++) { const float a = (float)i * 0.0137f, b = (float)(i % 401) * 0.031f; const FishScale c = fish_scale(a, b, 0.f), d = fish_scale(a, b, 1.f); rise += (double)c.rise; WANT(c.rise >= 0.f && c.rise <= 1.f && c.each >= 0.f && c.each <= 1.f && c.edge >= 0.f && c.edge <= 1.f && fabsf(d.each - 0.5f) < 1e-6f, "a scale that is none at %g %g", (double)a, (double)b); }
    WANT(rise > 6000. && rise < 17000., "scales as high as %g", rise / 20000.);
}
static void shoals(size_t n) {
    static const char *const KINDS[] = {"sardine", "manta", "dolphin", "trout", "eel", "shark"};
    for (size_t i = 0; i < n; i++) {
        Mem mem, *m = &mem; mem_open(m); const FishKind *k = fish_kind(recipe_words(SPOT(KINDS, i % COUNT(KINDS)))); const uint32_t many = 1 + (uint32_t)i * 17 % 60, wants[4] = {600, 240, 90, 27}; size_t was = SIZE_MAX;
        RShoal w = {.many = many, .form = (RShoalForm)(i % 3), .radius = k->long_ * 3. + (double)many * 0.1 * k->long_, .speed = 0., .vary = (double)(i % 5) / 4., .seed = (uint32_t)i};
        for (int level = 0; level < 4; level++) {
            const RFishPiece p = {.fish = {.kind = recipe_words(k->name), .coat = T(""), .long_ = k->long_, .bulk = 1., .head = 1., .fins = 1., .tail = 1., .tris = SPOT(wants, level), .seed = (uint32_t)i}, .shoal = &w}; Mesh mesh = {0}; const char *why = NULL;
            if (!shoal_make(m, &p, 1, &mesh, &why)) { WANT(false, "a shoal of %s: %s", k->name, why); break; }
            made++;
            const size_t faces = faces_of(&mesh); const Layer *uv = mesh_layer(&mesh, "uv"); const RSwims s = shoal_swims(&p); float lay[4][2]; const Floats *on[4]; static const char *const NAMES[4] = {"mark:own_r", "mark:own_g", "mark:own_b", "mark:wind"};
            WANT(faces % many == 0 && faces <= was, "%s: %zu faces of %u fish, and %zu nearer", k->name, faces, many, was); was = faces;
            for (size_t c = 0; uv && c < uv->data.v2.n; c++) for (int d = 0; d < 2; d++) if (!(uv->data.v2.p[c].c[d] >= 0.f && uv->data.v2.p[c].c[d] <= 1.f)) { WANT(false, "%s: outside its picture", k->name); break; }
            for (int d = 0; d < 4; d++) {
                const Layer *l = mesh_layer(&mesh, NAMES[d]); on[d] = l && l->data.kind == OF_F32 ? &l->data.f32 : NULL; lay[d][0] = 1e9f; lay[d][1] = -1e9f;
                WANT(on[d] && on[d]->n == mesh.at.n, "%s: no %s", k->name, NAMES[d]);
                for (size_t v = 0; on[d] && v < on[d]->n; v++) { lay[d][0] = leastf(lay[d][0], on[d]->p[v]); lay[d][1] = mostf(lay[d][1], on[d]->p[v]); }
                WANT(lay[d][0] >= 0.f && lay[d][1] <= 1.f, "%s: %s is from %g to %g", k->name, NAMES[d], (double)lay[d][0], (double)lay[d][1]);
            }
            if (!uv || !on[0] || !on[1] || !on[2] || !on[3]) break;
            // Wherever it is by then, no point is farther from the middle than its place, its swing and its wandering take it.
            const double most_ = w.radius * 1.75 + k->long_ * 1.3 + s.wing + s.out.c[2] * 1.5 + s.drift * 1.5;
            for (size_t v = 0; v < mesh.at.n; v += 1 + mesh.at.n / 500) for (int t = 0; t < 4; t++) {
                const V3 at = shoal_point(&s, mesh.at.p[v], on[0]->p[v], on[1]->p[v], on[2]->p[v], on[3]->p[v], (double)t * 7.3);
                if (!((double)len(at) <= most_)) { WANT(false, "%s: a point is %g m off, of %g at most", k->name, (double)len(at), most_); break; }
                if (!level) for (int d = 0; d < 3; d++) num((double)roundf(at.c[d] * 1e3f));
            }
        }
        mem_close(m);
    }
}
int main(int n, char **a) {
    const size_t many = n > 2 ? strtoul(a[2], NULL, 10) : 1; const char *what = n > 1 ? a[1] : "all";
    if (!strcmp(what, "all")) all((unsigned)many); else if (!strcmp(what, "odd")) odd(many); else if (!strcmp(what, "paint")) paint(); else if (!strcmp(what, "shoal")) shoals(many); else return 2;
    printf("%zu made, %zu clips, %zu wrong, %016llx\n", made, clips, faults, (unsigned long long)sum);
    return faults != 0;
}
