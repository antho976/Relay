// A clip against the ground: feet that slide while they stand, what sinks into the floor, a body that hangs in the air or whose weight stands on nothing.
// The ground is where the feet say it is. One that walks on its spot is moved by the game: how fast is read off the feet that stand, and what slides is what
// does not go by as the others do.
#include <float.h>
#include <stdlib.h>
#include "played/played.h"

static int by_least(const void *a, const void *b) { const int32_t p = rank(*(const float *)a), q = rank(*(const float *)b); return (p > q) - (p < q); }
/// The number so far along (0 to 1) of all in their order. The list is put in order.
static float along(Floats v, float at) { if (!v.n) return 0.f; qsort(v.p, v.n, sizeof *v.p, by_least); return AT(v, (size_t)(at * (float)(v.n - 1))); }
static float flat(V3 v) { return hypotf(v.c[0], v.c[1]); }
static float lowest(V3s row, size_t from, size_t many) { float z = FLT_MAX; const V3 *p = SPAN(row, from, many); for (size_t i = 0; i < many; i++) z = leastf(z, p[i].c[2]); return z; }
/// How the ground goes by at a place.
static V3 passing(const Play *p, V3 at) { return v3(p->way.c[0] - p->round * at.c[1], p->way.c[1] + p->round * at.c[0], 0.f); }

typedef struct { bool on; V3 at, v; } Rests;           // what of a foot is on the floor between two frames, and how fast it goes over it
LIST(Rests, RestsRow);
LIST(RestsRow, RestsRows);

static RestsRows resting(const Play *p, bool known) {
    Mem *m = p->m;
    const float high = p->b->high;
    RestsRows o = {0};
    for (size_t k = 0; k < p->feet.n; k++) {
        const V3s *all = &p->feet.p[k];
        const size_t many = AT(p->b->soles, k).n;
        RestsRow row = {0};
        for (size_t i = 0; i + 1 < p->n; i++) {
            Rests r = {0};
            const V3 *a = SPAN(*all, i * many, many), *z = SPAN(*all, (i + 1) * many, many);
            const float la = lowest(*all, i * many, many), lz = lowest(*all, (i + 1) * many, many);
            r.on = la < p->floor_ + 0.013f * high && lz < p->floor_ + 0.013f * high && fabsf(lz - la) * p->fps < 0.2f * high;
            if (r.on) {
                // Of what touches, that which goes over the ground least: a foot that rolls or turns stands on that.
                float best = FLT_MAX;
                size_t n = 0;
                V3 sum = v3(0.f, 0.f, 0.f), at = sum;
                for (size_t q = 0; q < many; q++) {
                    if (a[q].c[2] > la + 0.006f * high || z[q].c[2] > lz + 0.006f * high) continue;
                    const V3 v = mul(sub(z[q], a[q]), p->fps), mid = lerp(a[q], z[q], 0.5f);
                    if (known) { const float off = flat(sub(v, passing(p, mid))); if (off < best) { best = off; r.v = v; r.at = mid; } }
                    sum = add(sum, v);
                    at = add(at, mid);
                    n++;
                }
                if (!n) r.on = false;
                else if (!known) { r.v = mul(sum, 1.f / (float)n); r.at = mul(at, 1.f / (float)n); }
            }
            PUSH(m, row, r);
        }
        PUSH(m, o, row);
    }
    return o;
}

/// How the ground goes by: what most of the feet on it do. False: it stands still.
static void goes_by(Play *p) {
    Mem *m = p->m;
    const float high = p->b->high;
    const RestsRows feet = resting(p, false);
    Floats x = {0}, y = {0}, off = {0};
    for (size_t k = 0; k < feet.n; k++) for (size_t i = 0; i < feet.p[k].n; i++) { const Rests *r = &feet.p[k].p[i]; if (r->on) { PUSH(m, x, r->v.c[0]); PUSH(m, y, r->v.c[1]); } }
    if (x.n < 4 || x.n * 4 < p->n) return;
    const V3 way = v3(along(x, 0.5f), along(y, 0.5f), 0.f);
    const float fast = flat(way), long_ = (float)(p->n - 1) / p->fps;
    // The body itself hardly goes anywhere while the ground goes by.
    V3 gone = v3(0.f, 0.f, 0.f);
    const size_t hips = AT(p->b->feet, 0);
    size_t top = hips;
    while (AT(p->b->f->joints, top).parent != NO_BONE && !(AT(p->b->weight, top) > 0. && rig_under(p->b->f, AT(p->b->feet, p->b->feet.n - 1), top))) top = AT(p->b->f->joints, top).parent;
    gone = sub(AT(p->g.p[p->n - 1], top).t, AT(p->g.p[0], top).t);
    const bool stays = flat(gone) < 0.4f * fast * long_;
    for (size_t k = 0; k < feet.n; k++) for (size_t i = 0; i < feet.p[k].n; i++) { const Rests *r = &feet.p[k].p[i]; if (r->on) PUSH(m, off, flat(sub(r->v, way))); }
    const float loose = along(off, 0.5f);
    if (fast > 0.10f * high && stays && loose < 0.5f * fast) { p->way = way; p->walks = true; }
    // Round a curve or on the spot: a foot far out goes faster. Taken when it says far better what the feet do.
    double a = 0., b = 0., mx = 0., my = 0., mu = 0., mv = 0., many = 0.;
    for (int pass = 0; pass < 2; pass++) for (size_t k = 0; k < feet.n; k++) for (size_t i = 0; i < feet.p[k].n; i++) {
        const Rests *r = &feet.p[k].p[i];
        if (!r->on) continue;
        if (!pass) { mx += (double)r->at.c[0]; my += (double)r->at.c[1]; mu += (double)r->v.c[0]; mv += (double)r->v.c[1]; many += 1.; }
        else { const double dx = (double)r->at.c[0] - mx / many, dy = (double)r->at.c[1] - my / many; a += dx * ((double)r->v.c[1] - mv / many) - dy * ((double)r->v.c[0] - mu / many); b += dx * dx + dy * dy; }
    }
    const float turns = b > 1e-9 ? (float)(a / b) : 0.f;
    if (!(fabsf(turns) > 0.12f)) return;
    Play q = *p;
    q.round = turns;
    q.way = v3((float)(mu / many + (double)turns * my / many), (float)(mv / many - (double)turns * mx / many), 0.f);
    off.n = 0;
    for (size_t k = 0; k < feet.n; k++) for (size_t i = 0; i < feet.p[k].n; i++) { const Rests *r = &feet.p[k].p[i]; if (r->on) PUSH(m, off, flat(sub(r->v, passing(&q, r->at)))); }
    const float left = along(off, 0.5f), was = p->walks ? loose : fast;
    if (left * 2.5f < was && was > 0.05f * high) { p->way = q.way; p->round = q.round; p->walks = true; }
}

/// Where the floor is. Nought, when what is lowest in the clip comes to rest there; else where that does.
static void floor_of(Play *p, Floats low) {
    Mem *m = p->m;
    Floats all = {0};
    for (size_t i = 0; i < low.n; i++) PUSH(m, all, low.p[i]);
    const float high = p->b->high, rests = along(all, 0.25f), own = fabsf(p->b->low) < 0.03f * high ? leastf(p->b->low, 0.f) : p->b->low;
    p->floor_ = fabsf(rests - own) < 0.03f * high ? own : rests;
}

static void slides(Play *p) {
    const float high = p->b->high;
    const RestsRows feet = resting(p, true);
    const float fast = flat(p->way);
    PlayedFault worst = {.far = 0.f, .other = NO_BONE};
    size_t many = 0;
    float most_ = 0.f, which = 0.f;
    for (size_t k = 0; k < feet.n; k++) {
        const RestsRow *row = &feet.p[k];
        for (size_t i = 0; i < row->n;) {
            if (!row->p[i].on) { i++; continue; }
            size_t from = i;
            while (i < row->n && row->p[i].on) i++;
            size_t to = i;
            // As it comes down and goes up again it still moves; at an end of the clip it was down before.
            const size_t soft = (size_t)ceilf(p->fps / 30.f * 2.f);
            if (from) from += soft;
            if (to < row->n) to = to > soft ? to - soft : 0;
            if (to < from + 3) continue;
            // What goes ahead over a ground that goes back is on its way to the next step, however low.
            V3 sum = v3(0.f, 0.f, 0.f);
            V3s way = {0};
            PUSH(p->m, way, sum);
            size_t swings = 0;
            float quick = 0.f;
            for (size_t j = from; j < to; j++) {
                const Rests *r = &row->p[j];
                const V3 d = sub(r->v, passing(p, r->at));
                const V3 g = passing(p, r->at);
                swings += p->walks && dot(r->v, g) < 0.15f * dot(g, g);
                quick = mostf(quick, flat(d));
                sum = add(sum, mul(d, 1.f / p->fps));
                PUSH(p->m, way, sum);
            }
            if (swings * 3 > to - from) continue;
            // The longest way between two moments of it.
            float far = 0.f;
            size_t a = 0, b = 0;
            const size_t step = way.n / 200 + 1;
            for (size_t j = 0; j < way.n; j += step) for (size_t q = j + 1; q < way.n; q += step) { const float l = flat(sub(way.p[q], way.p[j])); if (l > far) { far = l; a = j; b = q; } }
            // A shoe scraping by on its way is quick and short.
            const float t = (float)(b - a) / p->fps;
            if (far / mostf(t, 1e-3f) > 0.45f * high && t < 0.3f) continue;
            many += far > 0.03f * high;
            if (far > most_) {
                most_ = far;
                which = far / mostf(t, 1e-3f);
                worst = (PlayedFault){.from = played_s(p, from + a), .to = played_s(p, from + b), .at = played_s(p, from + (a + b) / 2), .far = far / (0.03f * high), .bone = AT(p->b->feet, k), .other = NO_BONE};
            }
        }
    }
    if (!(worst.far > 1.f)) return;
    const char *by = fast > 0.f ? rig_words(p->m, " (the ground goes by at %.2f m/s)", (double)(fast * p->b->unit)) : "";
    played_tell(p, &worst, "slide", worst.far > 2.5f, p->walks ? "give that foot the ground's own speed while it is down, or keep it where it lands and move the root" : "keep that foot where it lands, or let the root go with it",
        "%s slides %s while it stands, %.2f to %.2f s, %.2f m/s%s%s", played_name(p, worst.bone), played_far(p, most_), (double)worst.from, (double)worst.to, (double)(which * p->b->unit), by, many > 1 ? rig_words(p->m, "; %zu such stands", many) : "");
}

/// What of the body is under the floor, how deep and when.
static void sinks(Play *p) {
    const PlayedBody *b = p->b;
    const float high = b->high;
    float deep = 0.f, long_ = 0.f;
    size_t at = 0, bone = NO_BONE, first = SIZE_MAX, last = 0;
    for (size_t i = 0; i < p->n; i++) {
        float z = FLT_MAX;
        size_t who = NO_BONE;
        for (size_t q = 0; q < b->some.n; q++) { const float h = AT(p->some, i * b->some.n + q).c[2]; if (h < z) { z = h; who = AT(b->own, b->some.p[q]); } }
        for (size_t k = 0; k < p->feet.n; k++) { const float h = lowest(p->feet.p[k], i * b->soles.p[k].n, b->soles.p[k].n); if (h < z) { z = h; who = b->feet.p[k]; } }
        const float d = p->floor_ - z;
        if (d > 0.018f * high) { long_ += 1.f / p->fps; if (first == SIZE_MAX) first = i; last = i; }
        if (d > deep) { deep = d; at = i; bone = who; }
    }
    if (!(deep > 0.018f * high) || bone == NO_BONE || (long_ < 0.06f && deep < 0.04f * high)) return;
    const PlayedFault l = {.from = played_s(p, first), .to = played_s(p, last), .at = played_s(p, at), .far = deep / (0.018f * high), .bone = bone, .other = NO_BONE};
    played_tell(p, &l, "ground", l.far > 2.5f, "lift it, or the whole body, at that time", "%s goes %s under the floor at %.2f s, under it %.2f to %.2f s", played_name(p, bone), played_far(p, deep), (double)l.at, (double)l.from, (double)l.to);
}

// ---- the weight
LIST(V2, Around);
static float side(V2 a, V2 b, V2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static int by_x(const void *a, const void *b) {
    const V2 *p = a, *q = b;
    const int32_t x = rank(p->c[0]), y = rank(q->c[0]);
    if (x != y) return x < y ? -1 : 1;
    const int32_t u = rank(p->c[1]), v = rank(q->c[1]);
    return (u > v) - (u < v);
}
/// How far a place lies outside what a body stands on, and the nearest place of that.
static float outside(Mem *m, V2s on, V2 p, V2 *near) {
    if (!on.n) return 0.f;
    qsort(on.p, on.n, sizeof *on.p, by_x);
    Around o = {0};
    for (int half = 0; half < 2; half++) {
        const size_t base = o.n;
        for (size_t k = 0; k < on.n; k++) {
            const V2 x = AT(on, half ? on.n - 1 - k : k);
            while (o.n >= base + 2 && side(o.p[o.n - 2], o.p[o.n - 1], x) <= 0.f) o.n--;
            PUSH(m, o, x);
        }
        if (o.n > 1) o.n--;
    }
    bool in = o.n > 2;
    float best = FLT_MAX;
    for (size_t i = 0; i < o.n; i++) {
        const V2 a = o.p[i], b = o.p[(i + 1) % o.n];
        if (side(a, b, p) < 0.f) in = false;
        const float dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], l = dx * dx + dy * dy, t = l > 1e-20f ? withinf(((p.c[0] - a.c[0]) * dx + (p.c[1] - a.c[1]) * dy) / l, 0.f, 1.f) : 0.f;
        const float d = hypotf(p.c[0] - a.c[0] - t * dx, p.c[1] - a.c[1] - t * dy);
        if (d < best) { best = d; *near = (V2){{a.c[0] + t * dx, a.c[1] + t * dy}}; }
    }
    return in ? 0.f : best;
}
static void weight(Play *p) {
    const PlayedBody *b = p->b;
    Mem *m = p->m;
    const float high = b->high, g = 9.81f / b->unit;
    if (!b->feet.n || p->airy || p->propped || p->n < 6) return;
    const bool steps = p->walks;
    V3s mid = {0};
    for (size_t i = 0; i < p->n; i++) {
        V3 c = v3(0.f, 0.f, 0.f);
        for (size_t j = 0; j < b->weight.n; j++) if (b->weight.p[j] > 0.) c = add(c, mul(trs_point(&AT(p->g.p[i], j), b->middle.p[j]), (float)b->weight.p[j]));
        PUSH(m, mid, c);
    }
    // Its middle at rest, for how high it stands on its legs: one that sits has something under it that is in no file.
    V3 rest = v3(0.f, 0.f, 0.f);
    for (size_t j = 0; j < b->weight.n; j++) if (b->weight.p[j] > 0.) rest = add(rest, mul(trs_point(&AT(b->rest, j), b->middle.p[j]), (float)b->weight.p[j]));
    const float stands = rest.c[2] - b->low;
    const size_t w = (size_t)ceilf(p->fps * 0.1f);
    float worst = 0.f;
    size_t at = 0, from = 0, run = 0, best_from = 0, best_to = 0;
    V2 lean = {0};
    size_t air = 0, air_from = 0, air_to = 0;
    bool ground = false;
    float now = 0.f;
    size_t now_at = 0;
    V2 now_lean = {0};
    for (size_t i = 0; i <= p->n; i++) {
        bool bad = false, up = false;
        if (i < p->n) {
            V2s on = {0};
            for (size_t q = 0; q < b->some.n; q++) { const V3 x = AT(p->some, i * b->some.n + q); if (x.c[2] < p->floor_ + 0.02f * high) PUSH(m, on, (V2){{x.c[0], x.c[1]}}); }
            for (size_t k = 0; k < p->feet.n; k++) for (size_t q = 0; q < b->soles.p[k].n; q++) { const V3 x = AT(p->feet.p[k], i * b->soles.p[k].n + q); if (x.c[2] < p->floor_ + 0.02f * high) PUSH(m, on, (V2){{x.c[0], x.c[1]}}); }
            const V3 c = mid.p[i];
            const float over = c.c[2] - p->floor_;
            up = !on.n && over > 0.6f * stands;
            if (on.n && over > 0.72f * stands) {
                // Where the weight presses: under its middle, less as much as that is being thrown.
                V3 a = v3(0.f, 0.f, 0.f);
                if (i >= w && i + w < p->n) a = mul(add(sub(mid.p[i + w], mid.p[i]), sub(mid.p[i - w], mid.p[i])), p->fps * p->fps / (float)(w * w));
                const V2 on_ = {{c.c[0] - over / g * a.c[0], c.c[1] - over / g * a.c[1]}};
                V2 near = {0};
                const float d = outside(m, on, on_, &near), still = outside(m, on, (V2){{c.c[0], c.c[1]}}, &near);
                // Who walks falls from one foot onto the other, and means to.
                const V3 goes = i >= w && i + w < p->n ? mul(sub(mid.p[i + w], mid.p[i - w]), p->fps / (float)(2 * w)) : v3(0.f, 0.f, 0.f);
                bad = !steps && flat(goes) < 0.15f * high && leastf(d, still) > 0.055f * high;
                if (bad && leastf(d, still) > now) { now = leastf(d, still); now_at = i; now_lean = (V2){{c.c[0] - near.c[0], c.c[1] - near.c[1]}}; }
            }
        }
        if (bad) { if (!run) from = i; run++; }
        else {
            if (run > best_to - best_from && (float)run / p->fps > 0.4f) { best_from = from; best_to = i; worst = now; at = now_at; lean = now_lean; }
            run = 0;
            now = 0.f;
        }
        if (up) { if (!air) air_from = i; air++; }
        else {
            // Nothing under it, from the ground and to the ground again, and it does not fall.
            if (air && ground && i < p->n && (float)air / p->fps > 0.3f) {
                const float t = (float)(air + 1) / p->fps, z0 = mid.p[air_from - 1].c[2], z1 = mid.p[i].c[2], zm = mid.p[(air_from + i) / 2].c[2];
                const float falls = 8.f * (zm - 0.5f * (z0 + z1)) / (t * t);
                if (falls < 0.2f * g && t > (float)(air_to - air_from) / p->fps) {
                    const PlayedFault l = {.from = played_s(p, air_from), .to = played_s(p, i), .at = played_s(p, (air_from + i) / 2), .far = t / 0.3f, .bone = NO_BONE, .other = NO_BONE};
                    played_tell(p, &l, "ground", t > 0.6f, "bring a foot down, or let it rise and fall as a thrown thing does", "nothing touches the floor %.2f to %.2f s, and it hangs there: no rise and fall", (double)l.from, (double)l.to);
                    air_to = i;
                }
            }
            if (i < p->n) ground = true;
            air = 0;
        }
    }
    if (best_to > best_from) {
        const V2 f = {{0.f, -1.f}};
        const float l = hypotf(lean.c[0], lean.c[1]), ahead = (lean.c[0] * f.c[0] + lean.c[1] * f.c[1]) / mostf(l, 1e-9f);
        const char *way = ahead > 0.7f ? "in front of" : ahead < -0.7f ? "behind" : "beside";
        const PlayedFault x = {.from = played_s(p, best_from), .to = played_s(p, best_to), .at = played_s(p, at), .far = worst / (0.055f * high), .bone = NO_BONE, .other = NO_BONE};
        played_tell(p, &x, "balance", x.far > 2.5f, "move the hips over the feet, or a foot under the weight", "its weight is %s %s what it stands on, %.2f to %.2f s: it would fall", played_far(p, worst), way, (double)x.from, (double)x.to);
    }
}

void played_ground(Play *p) {
    const PlayedBody *b = p->b;
    if (!b->some.n || !p->n) return;
    Floats low = {0};
    for (size_t i = 0; i < p->n; i++) {
        float z = b->some.n ? lowest(p->some, i * b->some.n, b->some.n) : FLT_MAX;
        for (size_t k = 0; k < p->feet.n; k++) z = leastf(z, lowest(p->feet.p[k], i * b->soles.p[k].n, b->soles.p[k].n));
        PUSH(p->m, low, z);
    }
    floor_of(p, low);
    if (!b->feet.n) return;
    if (!p->airy) goes_by(p);
    if (!p->airy) slides(p);
    if (!p->airy) sinks(p);
    weight(p);
}
