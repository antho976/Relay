// Ropes for weak machines. A rope whose every strand is there has thousands of triangles to a metre, and none of them can go without the
// strand going too. A game for a phone draws a tube: here strands that run together become one, down the middle of them all.
#include <float.h>
#include <stdlib.h>
#include "small/model.h"
#include "solid/in.h"

enum { SIDES = 6, SLICES = 96, STRANDS = 12 };
/// A piece long and thin from one end to the other: how far along it each of its points lies, how thick it is and how long.
typedef struct { Ids at; Floats along; V3 ends[2]; float thick, length, room; size_t tris; uint32_t mat; bool taken; } Cord;
LIST(Cord, Cords);

static uint32_t root_of(Ids up, uint32_t i) { while (AT(up, i) != i) { AT(up, i) = AT(up, AT(up, i)); i = AT(up, i); } return i; }
static float apart(V3 a, V3 b) { const V3 d = sub(a, b); return sqrtf(dot(d, d)); }
/// How far each spot of a piece is from one of them, along its edges. `far`: the one that is farthest.
static float along_from(const SlimPoints *points, Ids corners, Ids spot, uint32_t from, Floats to, uint32_t *far) {
    for (size_t c = 0; c < corners.n; c++) AT(to, AT(spot, corners.p[c])) = FLT_MAX;
    AT(to, from) = 0.f;
    // Once to and once fro: a strand's triangles stand in line, and then twice is nearly all.
    bool more = true;
    for (int turn = 0; more && turn < 400; turn++) {
        more = false;
        for (size_t i = 0; i < corners.n; i += 3) {
            const uint32_t *c = SPAN(corners, turn % 2 ? corners.n - 3 - i : i, 3);
            for (int k = 0; k < 3; k++) {
                const uint32_t a = c[k], b = c[(k + 1) % 3];
                const float d = apart(AT(*points, a).at, AT(*points, b).at);
                float *x = &AT(to, AT(spot, a)), *y = &AT(to, AT(spot, b));
                if (*x < FLT_MAX && *x + d < *y) { *y = *x + d; more = true; }
                if (*y < FLT_MAX && *y + d < *x) { *x = *y + d; more = true; }
            }
        }
    }
    float most = 0.f;
    *far = from;
    for (size_t c = 0; c < corners.n; c++) { const float d = AT(to, AT(spot, corners.p[c])); if (d < FLT_MAX && d > most) { most = d; *far = AT(spot, corners.p[c]); } }
    return most;
}
static int by_float(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return (x > y) - (x < y); }

bool slim_corded(Mem *m, SlimPoints *points, Ids *corners) {
    if (!corners->n) return false;
    Mem own;
    mem_open(&own);
    V3 lo = AT(*points, corners->p[0]).at, hi = lo;
    // The spots, and the pieces they hang together in.
    Words seen;
    words_open(&seen, &own, 3, points->n);
    Ids spot = {0}, up = {0}, first = {0};
    for (size_t i = 0; i < points->n; i++) {
        uint32_t w[3];
        const V3 q = add(points->p[i].at, v3(0.f, 0.f, 0.f));
        lo = lower(lo, q); hi = upper(hi, q);
        memcpy(w, &q, sizeof w);
        const uint32_t k = words_place(&seen, w);
        if (k == up.n) { PUSH(&own, up, k); PUSH(&own, first, (uint32_t)i); }
        PUSH(&own, spot, k);
    }
    const V3 size = sub(hi, lo);
    const float large = mostf(mostf(size.c[0], size.c[1]), mostf(size.c[2], 1e-6f));
    for (size_t c = 0; c + 2 < corners->n; c += 3) {
        const uint32_t a = root_of(up, AT(spot, corners->p[c]));
        for (int k = 1; k < 3; k++) AT(up, root_of(up, AT(spot, corners->p[c + (size_t)k]))) = a;
    }
    // Each piece's corners behind one another.
    Ids many = {0}, sorted = {0}, begins = {0};
    SIZED(&own, many, up.n + 1); FILL(many, 0);
    for (size_t c = 0; c < corners->n; c++) AT(many, root_of(up, AT(spot, corners->p[c])) + 1)++;
    SIZED(&own, begins, up.n + 1); begins.p[0] = 0;
    for (size_t i = 0; i < up.n; i++) begins.p[i + 1] = begins.p[i] + many.p[i + 1];
    SIZED(&own, sorted, corners->n);
    Ids next = {0};
    SIZED(&own, next, up.n); copy(next.p, begins.p, up.n * sizeof *next.p);
    for (size_t c = 0; c < corners->n; c++) AT(sorted, AT(next, root_of(up, AT(spot, corners->p[c])))++) = corners->p[c];
    Cords cords = {0};
    Ids whose = {0};                                    // each piece's cord and one, 0 for none
    SIZED(&own, whose, up.n); FILL(whose, 0);
    Floats to = {0};
    SIZED(&own, to, up.n);
    for (size_t p = 0; p < up.n; p++) {
        const size_t n = begins.p[p + 1] - begins.p[p];
        if (n < 3 * 64) continue;
        Ids c = {.p = sorted.p + begins.p[p], .n = n, .cap = 0};
        double room = 0., skin = 0.;
        const V3 middle = points->p[c.p[0]].at;
        const uint32_t mat = points->p[c.p[0]].mat;
        bool one = true;
        for (size_t i = 0; i < n; i += 3) {
            const V3 x = sub(points->p[c.p[i]].at, middle), y = sub(points->p[c.p[i + 1]].at, middle), z = sub(points->p[c.p[i + 2]].at, middle), l = cross(sub(y, x), sub(z, x));
            room += (double)dot(x, cross(y, z)) / 6.; skin += (double)sqrtf(dot(l, l)) * .5;
            for (size_t k = 0; k < 3; k++) one = one && points->p[c.p[i + k]].mat == mat && !points->p[c.p[i + k]].moves;
        }
        const float thick = (float)(2. * room / fmax(skin, 1e-30));
        if (!one || thick <= 0.f || thick > large * .008f || (float)skin < 24.f * 6.2832f * thick * thick) continue;
        uint32_t end = 0, other = 0;
        (void)along_from(points, c, spot, AT(spot, c.p[0]), to, &end);
        const float length = along_from(points, c, spot, end, to, &other);
        if (length < 24.f * thick) continue;
        Cord o = {.thick = thick, .length = length, .room = (float)room, .tris = n / 3, .mat = mat, .ends = {AT(*points, first.p[end]).at, AT(*points, first.p[other]).at}};
        for (size_t i = 0; i < n; i++) { PUSH(&own, o.at, c.p[i]); PUSH(&own, o.along, AT(to, AT(spot, c.p[i])) / length); }
        PUSH(&own, cords, o);
        whose.p[p] = (uint32_t)cords.n;
    }
    // Those that begin and end beside one another are strands of one rope.
    Flags gone = {0};
    SIZED(&own, gone, cords.n); FILL(gone, 0);
    Ids fresh = {0};
    bool any = false;
    for (size_t i = 0; i < cords.n; i++) {
        if (cords.p[i].taken) continue;
        const Cord *a = &cords.p[i];
        size_t strand[STRANDS] = {i}, tris = a->tris;
        bool back[STRANDS] = {false};
        int n = 1;
        float room = a->room;
        for (size_t k = i + 1; k < cords.n && n < STRANDS; k++) {
            const Cord *b = &cords.p[k];
            if (b->taken || b->mat != a->mat || fabsf(b->length - a->length) > .1f * a->length || fabsf(b->thick - a->thick) > .25f * a->thick) continue;
            const float near = 7.f * a->thick;
            const bool so = apart(a->ends[0], b->ends[0]) < near && apart(a->ends[1], b->ends[1]) < near, or = apart(a->ends[0], b->ends[1]) < near && apart(a->ends[1], b->ends[0]) < near;
            if (!so && !or) continue;
            strand[n] = k; back[n++] = !so; tris += b->tris; room += b->room;
        }
        for (int s = 0; s < n; s++) cords.p[strand[s]].taken = true;
        // The middle of each slice is the middle of its strands' middles: they turn round it.
        const float wide = a->thick * (n > 1 ? 2.2f : 1.f);
        const int slices = (int)withinf(a->length / (3.f * wide), 4.f, (float)SLICES);
        if ((size_t)(slices * SIDES * 2) * 2 > tris) continue;
        V3 mid[SLICES + 1] = {0};
        bool whole = true;
        for (int s = 0; s < n && whole; s++) {
            const Cord *b = &cords.p[strand[s]];
            V3 sum[SLICES + 1] = {0};
            float all[SLICES + 1] = {0};
            for (size_t v = 0; v < b->at.n; v++) {
                const float f = (back[s] ? 1.f - b->along.p[v] : b->along.p[v]) * (float)slices;
                const int k = (int)withinf(roundf(f), 0.f, (float)slices);
                const float w = 1.001f - 2.f * fabsf(f - (float)k);
                sum[k] = add(sum[k], mul(AT(*points, b->at.p[v]).at, w)); all[k] += w;
            }
            // A straight one has points at its ends alone, and in between what lies between.
            for (int k = 0; k <= slices; k++) if (all[k] > 0.f) sum[k] = mul(sum[k], 1.f / all[k]);
            whole = all[0] > 0.f && all[slices] > 0.f;
            for (int k = 0; whole && k < slices;) {
                int q = k + 1;
                while (!(all[q] > 0.f)) q++;
                for (int x = k + 1; x < q; x++) { const float f = (float)(x - k) / (float)(q - k); sum[x] = add(mul(sum[k], 1.f - f), mul(sum[q], f)); }
                k = q;
            }
            for (int k = 0; k <= slices; k++) mid[k] = add(mid[k], mul(sum[k], 1.f / (float)n));
        }
        if (!whole) continue;
        // How far its points lie from that line: were it no cord but a ring or a net, far.
        Floats off = {0};
        uint32_t outer = a->at.p[0];
        float most = 0.f;
        for (int s = 0; s < n; s++) {
            const Cord *b = &cords.p[strand[s]];
            for (size_t v = 0; v < b->at.n; v++) {
                const float f = (back[s] ? 1.f - b->along.p[v] : b->along.p[v]) * (float)slices;
                const V3 q = AT(*points, b->at.p[v]).at;
                const int near = (int)withinf(roundf(f), 0.f, (float)slices);
                float best = FLT_MAX;
                for (int k = near > 0 ? near - 1 : 0; k < slices && k <= near; k++) {
                    const V3 e = sub(mid[k + 1], mid[k]);
                    best = leastf(best, apart(q, add(mid[k], mul(e, withinf(dot(sub(q, mid[k]), e) / mostf(dot(e, e), 1e-20f), 0.f, 1.f)))));
                }
                PUSH(&own, off, best);
                if (best > most && f > .1f * (float)slices && f < .9f * (float)slices) { most = best; outer = b->at.p[v]; }
            }
        }
        qsort(off.p, off.n, sizeof *off.p, by_float);
        const float round_ = off.p[off.n * 17 / 20];
        if (round_ > a->thick * (n > 1 ? 4.5f : 1.6f) || round_ < a->thick * .7f) continue;
        // And they fill that round: three strands fill .45 of it and a wire of eight sides .74, a board or two bars side by side less than .3.
        float length = 0.f;
        for (int k = 0; k < slices; k++) length += apart(mid[k], mid[k + 1]);
        if (room < (n > 1 ? .36f : .6f) * 3.1416f * round_ * round_ * length) continue;
        for (int s = 0; s < n; s++) AT(gone, strand[s]) = 1;
        any = true;
        // A tube of six sides, its cross carried along so that it does not turn.
        V3 across = v3(0.f, 0.f, 0.f);
        const size_t base = points->n;
        SlimPoint like = AT(*points, outer);
        like.tan = v3(0.f, 0.f, 0.f); like.hand = 1.f;
        for (int k = 0; k <= slices; k++) {
            const V3 ahead = unit(sub(mid[k < slices ? k + 1 : k], mid[k ? k - 1 : 0]));
            if (!k) across = fabsf(ahead.c[1]) < .8f ? v3(0.f, 1.f, 0.f) : v3(1.f, 0.f, 0.f);
            across = unit(sub(across, mul(ahead, dot(across, ahead))));
            const V3 up_ = cross(ahead, across);
            // What bends does so with the bones of the strand there.
            SlimPoint here = like;
            float best = FLT_MAX;
            for (size_t v = 0; v < a->at.n; v += 3) { const SlimPoint *q = &AT(*points, a->at.p[v]); const float d = apart(q->at, mid[k]); if (d < best) { best = d; memcpy(here.joint, q->joint, sizeof here.joint); memcpy(here.weight, q->weight, sizeof here.weight); } }
            for (int c = 0; c < SIDES; c++) {
                const float turn = 6.2831853f * (float)c / (float)SIDES;
                here.way = add(mul(across, cosf(turn)), mul(up_, sinf(turn)));
                here.at = add(mid[k], mul(here.way, round_ * 1.05f));
                PUSH(m, *points, here);
            }
        }
        for (int k = 0; k < slices; k++) for (int c = 0; c < SIDES; c++) {
            const uint32_t p = (uint32_t)(base + (size_t)(k * SIDES + c)), q = (uint32_t)(base + (size_t)(k * SIDES + (c + 1) % SIDES)), l[6] = {p, q, p + SIDES, q, q + SIDES, p + SIDES};
            for (int x = 0; x < 6; x++) PUSH(&own, fresh, l[x]);
        }
        for (int e = 0; e < 2; e++) for (int c = 1; c + 1 < SIDES; c++) {
            const uint32_t p = (uint32_t)(base + (size_t)(e ? slices * SIDES : 0)), l[3] = {p, p + (uint32_t)(e ? c : c + 1), p + (uint32_t)(e ? c + 1 : c)};
            for (int x = 0; x < 3; x++) PUSH(&own, fresh, l[x]);
        }
    }
    if (any) {
        size_t kept = 0;
        for (size_t c = 0; c + 2 < corners->n; c += 3) {
            const uint32_t q = whose.p[root_of(up, AT(spot, corners->p[c]))], v[3] = {corners->p[c], corners->p[c + 1], corners->p[c + 2]};
            if (q && AT(gone, q - 1)) continue;
            memcpy(corners->p + kept, v, sizeof v);
            kept += 3;
        }
        corners->n = kept;
        for (size_t i = 0; i < fresh.n; i++) PUSH(m, *corners, fresh.p[i]);
    }
    mem_close(&own);
    return any;
}
