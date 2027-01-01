// How far each point lies from a joint along the skin, and where the skin goes there.
//
// Two bodies run into each other where the lesser of the two distances, less h^3 k / 6, is nothing, h = 1 - |a - b| / k (Quilez, the cubic one: the light
// runs over it with no edge). k is so much smaller as the two look the same way there: where one goes on in the other there is nothing to round.
#include "onebody/in.h"

// ---- along the skin
typedef struct { float far; uint32_t v; } Due;
LIST(Due, Dues);
static void due_in(Mem *m, Dues *d, Due x) {
    PUSH(m, *d, x);
    for (size_t i = d->n - 1; i;) { const size_t up = (i - 1) / 2; if (d->p[up].far <= d->p[i].far) break; const Due t = d->p[up]; d->p[up] = d->p[i]; d->p[i] = t; i = up; }
}
static Due due_out(Dues *d) {
    const Due x = d->p[0];
    d->p[0] = d->p[--d->n];
    for (size_t i = 0;;) { size_t c = i * 2 + 1; if (c >= d->n) break; if (c + 1 < d->n && d->p[c + 1].far < d->p[c].far) c++; if (d->p[i].far <= d->p[c].far) break; const Due t = d->p[c]; d->p[c] = d->p[i]; d->p[i] = t; i = c; }
    return x;
}
/// How far c is, reached over the edge a b whose ends are `da` and `db` far; `at`: how far from a to b the way crosses it. As on the flat: the place all begins at is laid out beside the triangle.
static float over_edge(V3 a, V3 b, V3 c, float da, float db, float *at) {
    const float l = len(sub(b, a)), ca = len(sub(c, a)), cb = len(sub(c, b));
    float best = da + ca;
    *at = 0.f;
    if (db + cb < best) { best = db + cb; *at = 1.f; }
    if (!(l > 0.f)) return best;
    const float sx = (da * da - db * db + l * l) / (2.f * l), sy2 = da * da - sx * sx;
    const V3 x = mul(sub(b, a), 1.f / l);
    const float cx = dot(sub(c, a), x), cy = sqrtf(mostf(ca * ca - cx * cx, 0.f));
    if (!(sy2 >= 0.f) || !(cy > 0.f)) return best;
    const float sy = sqrtf(sy2), t = sx + (cx - sx) * (sy / mostf(sy + cy, 1e-20f));
    if (!(t > 0.f && t < l)) return best;
    const float d = sqrtf((cx - sx) * (cx - sx) + (cy + sy) * (cy + sy));
    if (d < best) { best = d; *at = t / l; }
    return best;
}
typedef struct { const V3s *p; const Tris *t; const OneRound *r; const OneSeeds *from; const Floats *far; OneReaches *each; Mem *mems; } Reaching;
static void reach_some(void *of, size_t from_, size_t to) {
    Reaching *w = of;
    Mem own;
    mem_open(&own);
    Floats far = {0}, k = {0}, fold = {0};
    Flags done = {0};
    Ids met = {0};
    Dues due = {0};
    SIZED(&own, far, w->p->n); FILL(far, FLT_MAX);
    SIZED(&own, k, w->p->n); SIZED(&own, fold, w->p->n); SIZED(&own, done, w->p->n); FILL(done, 0);
    for (size_t j = from_; j < to; j++) {
        const float most_ = AT(*w->far, j);
        for (size_t i = 0; i < w->from->n; i++) {
            const OneSeed *s = &w->from->p[i];
            if (s->joint != j) continue;
            if (AT(far, s->point) == FLT_MAX) PUSH(&own, met, s->point);
            far.p[s->point] = 0.f; AT(k, s->point) = s->k; AT(fold, s->point) = s->fold;
            due_in(&own, &due, (Due){0.f, s->point});
        }
        while (due.n) {
            const Due x = due_out(&due);
            if (AT(done, x.v) || x.far > most_) continue;
            done.p[x.v] = 1;
            PUSH(&w->mems[j], w->each[j], (OneReach){x.v, (uint32_t)j, x.far, k.p[x.v], fold.p[x.v]});
            for (uint32_t i = AT(w->r->start, x.v); i < AT(w->r->start, x.v + 1); i++) {
                const uint32_t c = AT(w->r->corner, i);
                const Tri t = AT(*w->t, c / 3);
                const uint32_t a = t.v[(c + 1) % 3], b = t.v[(c + 2) % 3];
                for (int s = 0; s < 2; s++) {
                    const uint32_t q = s ? b : a, o = s ? a : b;       // q is reached, over the edge from x to o where o is known
                    if (AT(done, q)) continue;
                    float at = 0.f;
                    const float d = done.p[o] ? over_edge(AT(*w->p, x.v), AT(*w->p, o), AT(*w->p, q), x.far, far.p[o], &at) : x.far + len(sub(AT(*w->p, q), AT(*w->p, x.v)));
                    if (!(d < AT(far, q)) || d > most_) continue;
                    if (far.p[q] == FLT_MAX) PUSH(&own, met, q);
                    far.p[q] = d;
                    k.p[q] = k.p[x.v] + (k.p[o] - k.p[x.v]) * at;
                    fold.p[q] = fold.p[x.v] + (fold.p[o] - fold.p[x.v]) * at;
                    if (!(at > 0.f)) { k.p[q] = k.p[x.v]; fold.p[q] = fold.p[x.v]; }
                    due_in(&own, &due, (Due){d, q});
                }
            }
        }
        for (size_t i = 0; i < met.n; i++) { far.p[met.p[i]] = FLT_MAX; done.p[met.p[i]] = 0; }
        met.n = 0;
    }
    mem_close(&own);
}
void onebody_reach(Mem *mem, const V3s *p, const Tris *t, const OneRound *r, const OneSeeds *from, const Floats *far, OneReaches *out) {
    const size_t n = far->n;
    size_t cap = 0, cap2 = 0;
    if (!n) return;
    OneReaches *each = mem_grow(mem, NULL, &cap, n, sizeof *each);
    Mem *mems = mem_grow(mem, NULL, &cap2, n, sizeof *mems);
    for (size_t j = 0; j < n; j++) mem_open(&mems[j]);
    share(n, 1, 4, reach_some, &(Reaching){p, t, r, from, far, each, mems});
    for (size_t j = 0; j < n; j++) { for (size_t i = 0; i < each[j].n; i++) PUSH(mem, *out, each[j].p[i]); mem_close(&mems[j]); }
}

// ---- where the skin goes
enum { SIDE = 12 };                         // joints that are near one point, at most: a palm has five
typedef struct { uint32_t of[2]; float k, fold, far, fade; } Beside;
LIST(Beside, Besides);
typedef struct { const OneEven *e; Ids own; Besides all; Ids start; V3s to; } Melting;
static float eased_(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
typedef struct { uint32_t part; float d; V3 way; } Off;
static Off off_of(const OneFrom *f, uint32_t part, V3 p, float far, float soft) {
    Near n;
    if (!bvh_nearest(&f->trees[part], p, far, &n)) return (Off){part, far, v3(0.f, 0.f, 0.f)};
    const size_t t = AT(f->first, part) + n.tri;
    const Tri3 x = one_tri(f, t);
    const V3 s = onebody_shares(n.at, &x);
    const V3 smooth = unit(add(add(mul(AT(f->ways, t * 3), s.c[0]), mul(AT(f->ways, t * 3 + 1), s.c[1])), mul(AT(f->ways, t * 3 + 2), s.c[2])));
    V3 out = sub(p, n.at);
    float d = n.d;
    if (dot(out, smooth) < 0.f && d < soft) { d = -d; out = mul(out, -1.f); }       // a hair within
    const float by = withinf(fabsf(d) / soft, 0.f, 1.f);
    return (Off){part, d, unit(add(mul(unit(out), by), mul(smooth, 1.f - by)))};
}
/// How far off the melted skin is at p, and which way it looks. own: the part p lies on, which may be neither of a joint's two.
static float melted_at(const OneFrom *f, uint32_t own, const Beside *l, size_t n, V3 p, V3 *way) {
    Off off[SIDE * 2 + 1];
    size_t parts = 0;
    float k = 0.f;
    for (size_t i = 0; i < n; i++) k = mostf(k, l[i].k);
    off[parts++] = off_of(f, own, p, 3.f * k, .15f * k);
    for (size_t i = 0; i < n; i++) for (int s = 0; s < 2; s++) {
        size_t j = 0;
        while (j < parts && off[j].part != l[i].of[s]) j++;
        if (j == parts) off[parts++] = off_of(f, l[i].of[s], p, 3.f * k, .15f * k);
    }
    size_t near = 0;
    for (size_t j = 1; j < parts; j++) if (off[j].d < off[near].d) near = j;
    const float least_ = off[near].d;
    V3 g = off[near].way, gs[SIDE];
    float deep[SIDE], all = 0.f;
    for (size_t i = 0; i < n; i++) {
        size_t a = 0, b = 0;
        while (off[a].part != l[i].of[0]) a++;
        while (off[b].part != l[i].of[1]) b++;
        const float c = dot(off[a].way, off[b].way), sine = c <= 0.f ? 1.f : sqrtf(mostf(1.f - c * c, 0.f)), r = mostf(l[i].k * sine, 1e-9f);
        const float h = mostf(1.f - fabsf(off[a].d - off[b].d) / r, 0.f), low = leastf(off[a].d, off[b].d), v = low - l[i].fade * h * h * h * r / 6.f, more = .5f * h * h * l[i].fade;
        const size_t x = off[a].d <= off[b].d ? a : b, y = x == a ? b : a;
        gs[i] = add(mul(off[x].way, 1.f - more), mul(off[y].way, more));
        deep[i] = mostf(least_ - v, 0.f);
        all += deep[i] * deep[i] * deep[i];
    }
    if (!(all > 0.f)) { *way = g; return least_; }
    const float d = cbrtf(all);
    V3 to = v3(0.f, 0.f, 0.f);
    float sum = 0.f;
    for (size_t i = 0; i < n; i++) { const float w = deep[i] * deep[i] / (d * d); to = add(to, mul(gs[i], w)); sum += w; }
    // Where only one is near that is its own way; where several are, between them.
    *way = sum > 1.f ? mul(to, 1.f / sum) : add(to, mul(g, 1.f - sum));
    return least_ - d;
}
static void settle_some(void *of, size_t from, size_t to) {
    Melting *w = of;
    for (size_t i = from; i < to; i++) {
        V3 p = AT(w->e->p, i);
        AT(w->to, i) = p;
        const size_t a = AT(w->start, i), n = AT(w->start, i + 1) - a;
        if (!n || w->e->held.p[i]) continue;
        const Beside *l = &AT(w->all, a);
        float k = 0.f;
        for (size_t j = 0; j < n; j++) k = mostf(k, l[j].k);
        if (!(k > 0.f)) continue;
        for (int s = 0; s < 14; s++) {
            V3 way;
            const float d = melted_at(w->e->from, AT(w->own, i), l, n, p, &way), g = mostf(dot(way, way), .06f);
            const float by = withinf(-d / sqrtf(g), -.3f * k, .3f * k);
            p = add(p, mul(unit(way), by));
            if (fabsf(by) < 1e-4f * k) break;
        }
        w->to.p[i] = p;
    }
}
static void ways_of(Mem *mem, const OneEven *e, V3s *way) {
    SIZED(mem, *way, e->p.n); FILL(*way, v3(0.f, 0.f, 0.f));
    for (size_t f = 0; f < e->t.n; f++) { const Tri t = e->t.p[f]; const V3 a = AT(e->p, t.v[0]), x = cross(sub(AT(e->p, t.v[1]), a), sub(AT(e->p, t.v[2]), a)); for (int k = 0; k < 3; k++) AT(*way, t.v[k]) = add(AT(*way, t.v[k]), x); }
    for (size_t i = 0; i < way->n; i++) way->p[i] = unit(way->p[i]);
}
/// Points where the skin was filled are drawn along it to the middle of those round them: what was two slopes is an arc now, and has too many or too few.
static void spread(Mem *mem, OneEven *e, const OneRound *r, const Floats *much) {
    V3s way = {0}, to = {0};
    ways_of(mem, e, &way);
    SIZED(mem, to, e->p.n);
    for (size_t i = 0; i < e->p.n; i++) {
        const V3 p = e->p.p[i];
        to.p[i] = p;
        if (e->held.p[i] || !(AT(*much, i) > 0.f)) continue;
        V3 sum = v3(0.f, 0.f, 0.f);
        float n = 0.f;
        for (uint32_t j = AT(r->start, i); j < AT(r->start, i + 1); j++) {
            const uint32_t c = AT(r->corner, j), f = c / 3, a = AT(e->t, f).v[(c + 1) % 3], b = e->t.p[f].v[(c + 2) % 3];
            const V3 pa = AT(e->p, a), pb = AT(e->p, b);
            const float by = len(cross(sub(pa, p), sub(pb, p)));
            sum = add(sum, mul(add(add(pa, pb), p), by / 3.f)); n += by;
        }
        if (!(n > 0.f)) continue;
        const V3 d = sub(mul(sum, 1.f / n), p);
        to.p[i] = add(p, mul(sub(d, mul(way.p[i], dot(d, way.p[i]))), .6f * leastf(much->p[i], 1.f)));
    }
    copy(e->p.p, to.p, e->p.n * sizeof *e->p.p);
}
/// A crease pressed in along the line of a joint. The line runs smooth first, and what is pressed goes the way the skin looks over some triangles, not over one.
static void creased(Mem *mem, OneEven *e, const OneRound *r, const Floats *far, const Floats *fold) {
    V3s way = {0}, to = {0};
    SIZED(mem, to, e->p.n);
    for (int times = 0; times < 8; times++) {
        copy(to.p, e->p.p, e->p.n * sizeof *to.p);
        for (size_t i = 0; i < e->p.n; i++) {
            if (e->held.p[i] || AT(*fold, i) == 0.f || AT(*far, i) > 0.f) continue;
            V3 sum = v3(0.f, 0.f, 0.f);
            int n = 0;
            for (uint32_t j = AT(r->start, i); j < AT(r->start, i + 1); j++) { const uint32_t c = AT(r->corner, j), a = AT(e->t, c / 3).v[(c + 1) % 3]; if (!(AT(*far, a) > 0.f)) { sum = add(sum, AT(e->p, a)); n++; } }
            if (n == 2) to.p[i] = lerp(e->p.p[i], mul(sum, .5f), .5f);
        }
        copy(e->p.p, to.p, e->p.n * sizeof *to.p);
    }
    ways_of(mem, e, &way);
    for (int times = 0; times < 6; times++) {
        copy(to.p, way.p, e->p.n * sizeof *to.p);
        for (size_t i = 0; i < e->p.n; i++) for (uint32_t j = AT(r->start, i); j < AT(r->start, i + 1); j++) { const uint32_t c = AT(r->corner, j); to.p[i] = add(to.p[i], AT(way, AT(e->t, c / 3).v[(c + 1) % 3])); }
        for (size_t i = 0; i < e->p.n; i++) way.p[i] = unit(to.p[i]);
    }
    for (size_t i = 0; i < e->p.n; i++) if (!e->held.p[i]) e->p.p[i] = sub(e->p.p[i], mul(way.p[i], fold->p[i]));
}
void onebody_melted(OneEven *e, const OneJoints *joints, const OneReaches *near, bool last) {
    Mem mem_, *mem = &mem_;
    mem_open(mem);
    Melting w = {.e = e};
    SIZED(mem, w.own, e->p.n); FILL(w.own, 0);
    for (size_t f = 0; f < e->t.n; f++) for (int k = 0; k < 3; k++) AT(w.own, e->t.p[f].v[k]) = AT(e->from->label_part, e->label.p[f]);
    // Of each point the joints that are near.
    Ids next = {0};
    SIZED(mem, w.start, e->p.n + 1); FILL(w.start, 0);
    for (size_t i = 0; i < near->n; i++) AT(w.start, near->p[i].point + 1)++;
    for (size_t i = 0; i < e->p.n; i++) w.start.p[i + 1] += w.start.p[i];
    SIZED(mem, w.all, near->n); SIZED(mem, next, e->p.n); FILL(next, 0);
    Floats fold = {0}, much = {0}, own_far = {0};
    SIZED(mem, own_far, e->p.n); FILL(own_far, FLT_MAX);
    SIZED(mem, fold, e->p.n); FILL(fold, 0.f);
    SIZED(mem, much, e->p.n); FILL(much, 0.f);
    for (size_t i = 0; i < near->n; i++) {
        const OneReach *x = &near->p[i];
        const OneJoint *j = &AT(*joints, x->joint);
        AT(w.all, AT(w.start, x->point) + next.p[x->point]++) = (Beside){{j->of[0], j->of[1]}, x->k, x->fold, x->far, 1.f - eased_((x->far - 1.25f * x->k) / mostf(.75f * x->k, 1e-9f))};
        own_far.p[x->point] = leastf(own_far.p[x->point], x->far);
        if (x->fold > 0.f) {
            // A crease has its bottom on the line, and what it presses out stands on both sides of it.
            const float s = x->far / (.9f * x->fold), t = s - 2.1f;
            fold.p[x->point] = mostf(fold.p[x->point], x->fold * expf(-s * s)) - .22f * x->fold * expf(-t * t);
        }
    }
    // More than fit are the farthest: they are left out.
    for (size_t i = 0; i < e->p.n; i++) {
        Beside *l = w.all.p + w.start.p[i];
        const size_t n = w.start.p[i + 1] - w.start.p[i];
        for (size_t a = 1; a < n; a++) for (size_t b = a; b && AT(w.all, w.start.p[i] + b).far < l[b - 1].far; b--) { const Beside t = l[b]; l[b] = l[b - 1]; l[b - 1] = t; }
        for (size_t a = SIDE; a < n; a++) l[a].k = -1.f;
    }
    Besides kept = {0};
    Ids at = {0};
    PUSH(mem, at, 0);
    for (size_t i = 0; i < e->p.n; i++) { for (size_t a = w.start.p[i]; a < w.start.p[i + 1]; a++) if (w.all.p[a].k > 0.f && w.all.p[a].fade > 0.f) PUSH(mem, kept, w.all.p[a]); PUSH(mem, at, (uint32_t)kept.n); }
    w.all = kept; w.start = at;
    SIZED(mem, w.to, e->p.n);
    const OneRound r = onebody_round(mem, e->p.n, &e->t);
    for (int times = 0; times < 4; times++) {
        share(e->p.n, 128, e->threads, settle_some, &w);
        if (!times) for (size_t i = 0; i < e->p.n; i++) for (size_t a = at.p[i]; a < at.p[i + 1]; a++) {
            // Where nothing was filled the maker's own form lies, and it is not drawn smooth.
            const float k = AT(kept, a).k, by = len(sub(AT(w.to, i), AT(e->p, i)));
            much.p[i] = mostf(much.p[i], kept.p[a].far < 1.3f * k && (kept.p[a].far < .25f * k || by > .01f * k) ? 1.f : 0.f);
        }
        copy(e->p.p, w.to.p, e->p.n * sizeof *e->p.p);
        if (times < 3) spread(mem, e, &r, &much);
    }
    bool any = false;
    for (size_t i = 0; last && i < e->p.n && !any; i++) any = fold.p[i] != 0.f;
    if (any) creased(mem, e, &r, &own_far, &fold);
    mem_close(mem);
}
