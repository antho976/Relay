// The ground under what is laid on it: a bed cut into what is too high and heaped on what is too low, its slopes no steeper than earth lies,
// a ditch where there is one, level ground beside a street to build on; and under a bridge nothing at all.
#include "road/road.h"

#define ROAD_SUNK 0.26f                     // how far under a road the ground lies, so that none of it looks through
/// The lower and the upper of two, and round where they cross, over `k` metres.
static float softly_low(float a, float b, float k) { const float h = k > 1e-4f ? mostf(k - fabsf(a - b), 0.f) / k : 0.f; return leastf(a, b) - h * h * k * 0.25f; }
static float softly_high(float a, float b, float k) { return -softly_low(-a, -b, k); }

/// What is asked of each place of the map: to lie no lower and no higher; at a height of its own; no higher than what is dug. `sum` and `all`: how high
/// the edges about it lie, each counting for more the nearer it is, for between two streets the ground goes from the one to the other; `off`, `flat`,
/// `ditch` and `deep`: of the nearest, how far it is, how far the ground is level beside it, how far out the slope begins, and how deep its ditch is here.
typedef struct { Floats low, high, own, dig, sum, all, off, flat, ditch, deep; const Ground *g; float half; uint32_t seed; } Bed;
static V2 place_of(const Bed *b, size_t i) { return uv2((float)(i % b->g->n) * b->g->step - b->half, (float)(i / b->g->n) * b->g->step - b->half); }
static float uneven(const Bed *b, V2 p) { return 1.f + 0.3f * noise2(p.c[0] * 0.09f, p.c[1] * 0.09f, 0.5f, b->seed) + 0.14f * noise2(p.c[0] * 0.4f, p.c[1] * 0.4f, 0.1f, b->seed); }
/// How far down the ground has gone `in` metres inside an edge. Under a pavement it stays up for a cell of the map first, or beside it, between
/// a place that is in and one that is out, one would see under it.
static float sunk_in(const Ground *g, float kerb, float in) { const float from = kerb > 0.05f ? leastf(g->step * 1.2f, 1.2f) : 0.f; return grid_smoothstep(from, from + mostf(0.7f, g->step * (kerb > 0.05f ? 1.5f : 1.1f)), in); }
/// Outside an edge, `off` metres from it, that lies at `z`.
static void beside_(Bed *b, size_t i, float off, float z, float flat, float ditch, float deep) {
    const float w = 1.f / raisedf(off + 0.3f, 4);
    AT(b->sum, i) += z * w; AT(b->all, i) += w;
    if (off < AT(b->off, i)) { AT(b->off, i) = off; AT(b->flat, i) = flat; AT(b->ditch, i) = ditch; AT(b->deep, i) = deep; }
}
static void way_bed(Mem *m, Bed *b, Ground *g, const RoadWay *w) {
    const RoadKind *k = &SPOT(road_kinds, w->is); const bool paved = road_paved(w->is); const float kerb = road_kerb(w), e = lane_edge(w), all = lane_long(w), sunk = w->is == ROAD_RAIL ? 0.62f : paved ? ROAD_SUNK : ROAD_SUNK * 0.7f, drop = w->is == ROAD_RAIL ? 0.52f : 0.f, trench = (float)k->ditch, broad = trench > 0.f ? mostf(trench * 4.6f, g->step * 2.6f) : 0.f, reach = e + w->plots + mostf(16.f, g->step * 3.f); const Course c = lane_course(w);
    const BrookNears near = brook_beside(m, g, &c, reach);
    for (size_t j = 0; j < near.n; j++) {
        const size_t i = near.p[j].i; const float d = near.p[j].d, s = near.p[j].at; const V2 p = place_of(b, i), o = lane_place(w, s), on = lane_on(w, s);
        const float side = on.c[0] * (p.c[1] - o.c[1]) - on.c[1] * (p.c[0] - o.c[0]) < 0.f ? -1.f : 1.f, z = lane_high(w, s) + lane_bank(w, s) * withinf(d, 0.f, e) * side, wet = AT(g->wet, i);
        float in = 1e9f;
        for (size_t a = 0; a < w->over.n; a++) in = leastf(in, w->over.p[a].from < s && s < w->over.p[a].to ? -leastf(s - w->over.p[a].from, w->over.p[a].to - s) : 1e9f);
        if (w->is == ROAD_BANK) {
            // Level ground behind it, and before it a drop to the water that comes up again farther out.
            if ((s <= 0.f || s >= all) && d > w->half) continue;
            if (side > 0.f) { if (d < 5.f) { AT(b->low, i) = mostf(AT(b->low, i), z - 0.12f - 0.04f * d); } AT(b->high, i) = leastf(AT(b->high, i), z - 0.02f + mostf(d - 4.f, 0.f) * 0.5f); }
            else AT(b->dig, i) = leastf(AT(b->dig, i), z - w->high + mostf(d - 2.5f, 0.f) * 0.55f);
            continue;
        }
        if (in < 0.f) {
            // Under its bridge: the ground stays away from the deck, and the end of the bank it comes on runs out as earth does.
            if (d < e + 0.4f) AT(b->dig, i) = leastf(AT(b->dig, i), z - 0.95f);
            // Beside it the ground comes up no steeper than earth lies, or its parapet would stand in the hill.
            else AT(b->dig, i) = leastf(AT(b->dig, i), z - 0.08f - 0.87f * grid_smoothstep(0.f, 3.f, -in) + (d - e - 0.4f) * 0.7f * uneven(b, p));
            if (wet < 0.3f && d < e + 6.f) AT(b->low, i) = mostf(AT(b->low, i), z - 0.35f + in * 1.15f - mostf(d - e, 0.f) * 0.75f);
            continue;
        }
        // Past its end it is over; where others meet it there, their knot says how the ground lies.
        const V2 end = lane_place(w, s <= 0.f ? 0.f : all), go = lane_on(w, s <= 0.f ? 0.f : all); const float past = s <= 0.f || s >= all ? fabsf(go.c[0] * (p.c[0] - end.c[0]) + go.c[1] * (p.c[1] - end.c[1])) : 0.f;
        if (past > 0.02f && w->knot[s >= all] >= 0) { beside_(b, i, mostf(d - e, 0.05f), z - drop + kerb, w->plots, 0.f, 0.f); continue; }
        // Where it just ends one walks on from it as from its middle, and from its pavements as from those.
        if (past > 0.02f) { beside_(b, i, mostf(past, d - e), z - drop + (squaref(d) - squaref(past) < squaref(w->half) ? -0.04f : kerb), w->plots, 0.f, 0.f); continue; }
        if (d < e) {
            const float in_ = sunk_in(g, kerb, e - d), under = z - drop - (sunk - drop) * in_ + kerb * (1.f - in_) - (kerb > 0.05f ? 0.045f : 0.015f);
            AT(b->own, i) = leastf(AT(b->own, i), under);
            g->way.p[i] = mostf(g->way.p[i], 1.f);
            continue;
        }
        // A ditch runs out before the ways part, for there the ground belongs to all of them.
        const float free_ = leastf(w->knot[0] >= 0 ? s - w->cut[0] - 0.5f : 9.f, w->knot[1] >= 0 ? all - w->cut[1] - 0.5f - s : 9.f), ease = grid_smoothstep(0.f, 6.f, free_);
        const float x = trench > 0.f ? (d - e - 0.35f) / broad : 0.f, y = x <= 0.f || x >= 1.f ? 0.f : x < 0.42f ? grid_smoothstep(0.f, 0.42f, x) : 1.f - grid_smoothstep(0.55f, 1.f, x);
        // Without a kerb the first cell beside it is a little lower, or on a coarse map the ground between that and one within comes through.
        const float shy = kerb > 0.05f ? 0.f : 0.09f * (1.f - grid_smoothstep(0.f, g->step * 1.5f, d - e));
        if (wet < 0.5f || d < e + 1.f) beside_(b, i, d - e, z - drop + kerb - shy, w->plots, broad > 0.f ? (broad + 0.35f) * ease : 0.f, wet < 0.2f ? trench * y * ease : 0.f);
        g->way.p[i] = mostf(g->way.p[i], (paved || w->is == ROAD_RAIL ? 0.f : 0.4f) * (1.f - grid_smoothstep(0.f, 0.5f + g->step * 0.6f, d - e)) * (1.f - wet));
    }
}
static float rim_from(V2s rim, V2 p) {
    float best = 3.40282347e38f;
    for (size_t i = 0, j = rim.n - 1; i < rim.n; j = i++) {
        const V2 a = rim.p[j], c = rim.p[i]; const float ex = c.c[0] - a.c[0], ey = c.c[1] - a.c[1], qx = p.c[0] - a.c[0], qy = p.c[1] - a.c[1], t = withinf((qx * ex + qy * ey) / mostf(ex * ex + ey * ey, 1e-12f), 0.f, 1.f);
        best = leastf(best, squaref(qx - ex * t) + squaref(qy - ey * t));
    }
    return sqrtf(best);
}
static void knot_bed(Mem *m, Bed *b, Ground *g, const RoadNet *net, size_t at) {
    const RoadKnot *k = &AT(net->knots, at); const V2s rim = lane_rim(m, net, at, true); const bool square_ = k->rim.n > 0; const float reach = square_ ? k->half + 16.f : 3.f; float lo[2] = {3.40282347e38f, 3.40282347e38f}, hi[2] = {-3.40282347e38f, -3.40282347e38f}; size_t from[2], to[2];
    if (rim.n < 3) return;
    // As high beside it as the pavements that go round it.
    float kerb = square_ ? 0.10f : 0.f; const float drop = k->is == ROAD_RAIL ? 0.5f : 0.f;
    for (size_t i = 0; i < k->arms.n && !square_; i++) kerb += road_kerb(&AT(net->ways, k->arms.p[i] / 2)) / (float)k->arms.n;
    for (size_t i = 0; i < rim.n; i++) for (int c = 0; c < 2; c++) { lo[c] = leastf(lo[c], rim.p[i].c[c]); hi[c] = mostf(hi[c], rim.p[i].c[c]); }
    for (int c = 0; c < 2; c++) { from[c] = place((double)mostf(floorf((lo[c] - reach + b->half) / g->step), 0.f)); to[c] = lower_n(place((double)mostf(ceilf((hi[c] + reach + b->half) / g->step), 0.f)), g->n - 1); }
    for (size_t y = from[1]; y <= to[1]; y++) for (size_t x = from[0]; x <= to[0]; x++) {
        const size_t i = y * g->n + x; const V2 p = place_of(b, i); const bool in = lane_holds(rim, p.c[0], p.c[1]); const float d = rim_from(rim, p);
        if (!in && d > reach) continue;
        const float off = in ? 0.f : d, l = mostf(hypotf(p.c[0] - k->at.c[0], p.c[1] - k->at.c[1]), 1e-3f), back = 1.f - off / l, z = k->at.c[2] + (k->lean.c[0] * (p.c[0] - k->at.c[0]) + k->lean.c[1] * (p.c[1] - k->at.c[1])) * back;
        if (in) { const float deep = sunk_in(g, kerb, d); AT(b->own, i) = leastf(AT(b->own, i), z - drop - ROAD_SUNK * deep + kerb * (1.f - deep) - (kerb > 0.05f ? 0.045f : 0.015f)); g->way.p[i] = 1.f; }
        else if (AT(g->wet, i) < 0.5f) { beside_(b, i, d, z + kerb, square_ ? k->half : 0.f, 0.f, 0.f); }
    }
}
void road_bed(Ground *g, const RoadNet *net, uint32_t seed) {
    Mem own; const size_t n = g->h.n;
    mem_open(&own);
    Bed b = {.g = g, .half = g->step * (float)(g->n - 1) / 2.f, .seed = seed ^ 0xBED};
    floats_to(&own, &b.low, n, -1e9f); floats_to(&own, &b.high, n, 1e9f); floats_to(&own, &b.own, n, 1e9f); floats_to(&own, &b.dig, n, 1e9f);
    floats_to(&own, &b.sum, n, 0.f); floats_to(&own, &b.all, n, 0.f); floats_to(&own, &b.off, n, 1e9f); floats_to(&own, &b.flat, n, 0.f); floats_to(&own, &b.ditch, n, 0.f); floats_to(&own, &b.deep, n, 0.f);
    for (size_t i = 0; i < net->ways.n; i++) if (net->ways.p[i].is != ROAD_WALL && net->ways.p[i].is != ROAD_FENCE) way_bed(&own, &b, g, &net->ways.p[i]);
    for (size_t i = 0; i < net->knots.n; i++) knot_bed(&own, &b, g, net, i);
    for (size_t i = 0; i < n; i++) {
        float z = g->h.p[i], lo = b.low.p[i], hi = b.high.p[i];
        if (b.own.p[i] < 1e8f) { g->h.p[i] = b.own.p[i]; g->wet.p[i] = 0.f; continue; }
        if (b.all.p[i] > 0.f) {
            const float off = b.off.p[i], x = leastf(off, b.flat.p[i]), over = off - x, by = uneven(&b, place_of(&b, i)), rise = 0.04f + x * 0.02f, fall = 0.03f + x * 0.006f, to = b.sum.p[i] / b.all.p[i], k = leastf(off * 0.45f, 1.6f);
            z = softly_high(z, to - fall - over * 0.62f * by, k);
            z = softly_low(z, to + rise + mostf(over - b.ditch.p[i], 0.f) * 0.85f * by, k);
            // A ditch belongs to what lies nearest, and there is none where the ground falls away from that by itself.
            if (b.deep.p[i] > 0.f) z -= withinf(z - to + b.deep.p[i] * 1.5f, 0.f, b.deep.p[i]);
        }
        if (lo > hi) lo = hi = (lo + hi) * 0.5f;
        // What a bank holds up or a bridge comes down on, but next to a road the ground is that road's.
        float held = z;
        if (lo > -1e8f) held = softly_high(held, lo, 0.5f);
        if (hi < 1e8f) held = softly_low(held, hi, 0.3f);
        z += (held - z) * grid_smoothstep(0.2f, 2.5f, b.off.p[i]);
        g->h.p[i] = leastf(z, b.dig.p[i]);
    }
    mem_close(&own);
}
