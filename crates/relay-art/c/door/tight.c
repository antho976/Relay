// A strap or a cord drawn tight round a body: where it runs (drape/taut.c), how hard it presses there, and how far that presses each point of the cloth under it in. No strap is made: the maker
// lays an own one along the line, and forms the cloth and its folds from how it is pressed.
#include "door/door.h"
#include "drape/taut.h"
#include <float.h>
#include <stdlib.h>

typedef struct { const Mesh *of; const Bvh *tree; V3s at, out; float wide, gap, deep, spread; bool closed; V3 *into; float *under; } Press;
/// How high the cloth may still stand so far beside the strap: at its edge no higher than its underside, and from there up as a cloth does that is held down.
static float free_at(const Press *p, float beside) { const float x = beside / p->spread; return x >= 1.f ? FLT_MAX : p->deep * (x / (1.f - x)) * (x / (1.f - x)) - p->gap; }
static void press_some(void *of, size_t from, size_t to) {
    const Press *p = of;
    const size_t n = p->at.n, spans = p->closed ? n : n - 1;
    const float half = p->wide / 2.f, reach = half + p->spread, high = 2.f * reach;
    for (size_t i = from; i < to; i++) {
        const V3 v = p->of->at.p[i];
        float best = high * high, k = 0.f;
        size_t on = SIZE_MAX;
        for (size_t s = 0; s < spans; s++) {
            const V3 a = p->at.p[s], e = sub(p->at.p[(s + 1) % n], a), d = sub(v, a);
            const float u = withinf(dot(d, e) / mostf(dot(e, e), 1e-18f), 0.f, 1.f), far = dot(sub(d, mul(e, u)), sub(d, mul(e, u)));
            if (far < best) { best = far; k = u; on = s; }
        }
        if (on == SIZE_MAX) continue;
        const size_t next = (on + 1) % n;
        const V3 q = lerp(p->at.p[on], p->at.p[next], k), way = unit(sub(p->at.p[next], p->at.p[on]));
        V3 o = lerp(p->out.p[on], p->out.p[next], k);
        o = unit(sub(o, mul(way, dot(o, way))));
        const V3 side = cross(o, way), d = sub(v, q);
        const float across = dot(d, side), past = dot(d, way), h = dot(d, o), beside = hypotf(mostf(fabsf(across) - half, 0.f), past), may = free_at(p, beside);
        if (may > high) continue;
        // By how high the outermost of the cloth is there, so that a lining goes in with what lies over it.
        Hit x;
        // A ray right through a corner may slip between its triangles: the point itself is there.
        const float top = bvh_ray(p->tree, add(sub(v, mul(o, h)), mul(o, high)), mul(o, -1.f), high * 2.f, &x) ? mostf(high - x.t, h) : h;
        if (h > high || top - h > mostf(half, .01f)) continue;
        // What stands far over it is no fold but another limb.
        if (top > may) p->into[i] = mul(o, -leastf(top - may, p->deep + half));
        if (beside < p->wide * .02f && top > -p->gap - .001f) p->under[i] = 1.f;
    }
}
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

/// What a line that is drawn tight cannot be: bent where nothing is under it, within what it lies on, or beside a place it was to go by. That it goes straight over a hollow, or over a thing
/// that lies on such a place, is as it should be.
static void amiss(Door *d, const DrapeTaut *t, V3s places, bool closed, float wide) {
    Mem *m = d->m;
    const size_t n = t->at.n;
    const float high = mostf(wide / 2.f, .008f);
    #define AT_MM(p) (double)(p).c[0], (double)(p).c[1], (double)(p).c[2]
    static const char FIX[] = "Fix: triangles of on= that all look out (m.outward()), places on what it lies on, or a place more there";
    float turned = 0.f, off = 0.f, most_off = 0.f, deep = 0.f;
    size_t from = 0, worst = SIZE_MAX, in = SIZE_MAX, run = 0;
    for (size_t i = 0; i < n; i++) {
        const bool end = !closed && (!i || i + 1 == n);
        const size_t a = i ? i - 1 : n - 1, b = (i + 1) % n;
        if (!end && AT(t->over, i) > high && AT(t->over, a) > high && AT(t->over, b) > high && AT(t->off, i) > high) {
            if (off == 0.f) { from = i; turned = 0.f; }
            const V3 x = unit(sub(AT(t->at, i), AT(t->at, a))), y = unit(sub(AT(t->at, b), AT(t->at, i)));
            turned += acosf(withinf(dot(x, y), -1.f, 1.f));
            if (AT(t->off, i) > off) { off = AT(t->off, i); from = i; }
        } else off = 0.f;
        if (off > most_off && turned > .7f) { most_off = off; worst = from; }
        run = AT(t->in, i) > .003f ? run + 1 : 0;
        if (run >= 3 && AT(t->in, i) > deep) { deep = AT(t->in, i); in = i; }
    }
    if (worst != SIZE_MAX) door_note(d, "wrong", jot_fmt(m, "taut: it stands %.0f mm off all it was to lie on at [%.3f, %.3f, %.3f], and bends there round nothing. %s", (double)AT(t->off, worst) * 1e3, AT_MM(AT(t->at, worst)), FIX));
    if (in != SIZE_MAX) door_note(d, "wrong", jot_fmt(m, "taut: it lies %.0f mm within what it was to lie on at [%.3f, %.3f, %.3f]. %s", (double)deep * 1e3, AT_MM(AT(t->at, in)), FIX));
    float far = 0.f;
    size_t which = 0;
    for (size_t k = closed ? 0 : 1; k + (closed ? 0 : 1) < places.n; k++) {
        const V3 p = AT(places, k);
        float best = FLT_MAX, beside = 0.f;
        for (size_t i = 0; i < (closed ? n : n - 1); i++) {
            const V3 a = AT(t->at, i), e = sub(AT(t->at, (i + 1) % n), a);
            const float u = withinf(dot(sub(p, a), e) / mostf(dot(e, e), 1e-18f), 0.f, 1.f);
            const V3 by = sub(p, add(a, mul(e, u)));
            if (dot(by, by) < best) { best = dot(by, by); beside = fabsf(dot(by, unit(cross(AT(t->out, i), e)))); }
        }
        if (beside > far) { far = beside; which = k; }
    }
    // It takes the shortest way, and slides there from a place that only says which way round: as it should, unless that is another way than was meant.
    if (far > mostf(2.f * wide, .15f * t->long_)) door_note(d, "wrong", jot_fmt(m, "taut: it slid %.0f mm sideways from place %zu, [%.3f, %.3f, %.3f], to where the way is shorter. Fix: more places there, or two lines that end at it; triangles of on= that all look out (m.outward())", (double)far * 1e3, which, AT_MM(AT(places, which))));
    #undef AT_MM
}
const char *door_taut(Door *d) {
    Mem *m = d->m;
    const Tree *l = jot_get(d->req, "through");
    V3s places = {0};
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) {
        double x[3];
        const Tree *p = l->p[i].is;
        if (p->kind != JSON_LIST || p->n != 3 || !jot_f64(p->p[0].is, &x[0]) || !jot_f64(p->p[1].is, &x[1]) || !jot_f64(p->p[2].is, &x[2])) return jot_fmt(m, "place %zu of what the strap goes through is no [x, y, z]", i);
        PUSH(m, places, v3((float)x[0], (float)x[1], (float)x[2]));
    }
    const bool closed = jot_yes(jot_get(d->req, "closed"));
    const float wide = (float)door_real(d, "wide", .03), gap = (float)door_real(d, "gap", .0005), deep = (float)door_real(d, "deep", (double)wide * .1), spread = (float)door_real(d, "spread", (double)wide);
    if (!(wide > 1e-4f && wide < 1.f)) return "wide is how broad the strap is, or how thick the cord, in metres";
    if (!(deep >= 0.f && deep <= 2.f * wide)) return "deep is how far it presses in where it presses hardest, in metres, and no more than twice its width";
    if (!(spread > 1e-4f && spread < 1.f)) return "spread is how far beside it the cloth is drawn down, in metres";
    if (d->in.n > DRAPE_BODIES) return jot_fmt(m, "a strap lies on up to %d meshes", (int)DRAPE_BODIES);
    LIST(Mesh, Bodies);
    Bodies on = {0};
    for (size_t i = 0; i < d->in.n; i++) PUSH(m, on, d->in.p[i].mesh);
    DrapeTaut t;
    const char *why = drape_taut(m, on.p, on.n, places, NULL, closed, wide, gap, (float)door_real(d, "step", 0.), d->threads, &t);
    if (why) return why;
    amiss(d, &t, places, closed, wide);
    const size_t n = t.at.n;
    // What a pull of one newton presses with, along: how sharply the line turns inward, 1 / radius, evened over the strap's own width.
    Floats turns = {0}, press = {0}, all = {0};
    SIZED(m, turns, n); SIZED(m, press, n);
    for (size_t i = 0; i < n; i++) {
        turns.p[i] = 0.f;
        if (!closed && (!i || i + 1 == n)) continue;
        const V3 a = sub(t.at.p[i], t.at.p[i ? i - 1 : n - 1]), b = sub(t.at.p[(i + 1) % n], t.at.p[i]);
        const float each = (len(a) + len(b)) / 2.f;
        turns.p[i] = each > 1e-7f ? mostf(-dot(sub(unit(b), unit(a)), t.out.p[i]) / each, 0.f) : 0.f;
    }
    const float step = t.long_ / (float)(closed ? n : n - 1);
    const size_t round_ = place((double)mostf(wide / step, 1.f));
    for (size_t i = 0; i < n; i++) {
        float sum = 0.f, by = 0.f;
        for (size_t k = 0; k <= 2 * round_; k++) {
            const size_t at = i + n * round_ + k - round_;
            if (!closed && (i + k < round_ || i + k - round_ >= n)) continue;
            const float w = (float)(round_ + 1) - fabsf((float)k - (float)round_);
            sum += w * turns.p[at % n]; by += w;
        }
        press.p[i] = sum / by;
        PUSH(m, all, press.p[i]);
    }
    if (all.n) qsort(all.p, n, sizeof *all.p, by_size);
    const float hard = AT(all, (n - 1) * 9 / 10);
    for (size_t i = 0; i < n; i++) t.at.p[i] = sub(t.at.p[i], mul(t.out.p[i], hard > 1e-3f ? deep * leastf(press.p[i] / hard, 1.f) : 0.f));
    const Mesh *of = &on.p[0];
    V3s into = {0};
    Floats under = {0};
    SIZED(m, into, of->at.n); SIZED(m, under, of->at.n);
    for (size_t i = 0; i < of->at.n; i++) { into.p[i] = v3(0.f, 0.f, 0.f); under.p[i] = 0.f; }
    const Bvh tree = bvh_new(m, mesh_tri3s(m, of->at, of->corners), d->threads);
    share(of->at.n, 512, d->threads, press_some, &(Press){of, &tree, t.at, t.out, wide, gap, mostf(deep, wide * .02f), spread, closed, into.p, under.p});
    door_give(d, "p", t.at.p, n, 1, 3, 'f', 4);
    door_give(d, "n", t.out.p, n, 1, 3, 'f', 4);
    door_give(d, "off", t.off.p, n, 1, 1, 'f', 4);
    door_give(d, "along", t.along.p, n, 1, 1, 'f', 4);
    door_give(d, "press", press.p, n, 1, 1, 'f', 4);
    door_give(d, "into", into.p, into.n, 1, 3, 'f', 4);
    door_give(d, "under", under.p, under.n, 1, 1, 'f', 4);
    jot_set(m, d->say, "long", jot_real(m, (double)t.long_));
    return NULL;
}
