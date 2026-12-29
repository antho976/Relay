#include "forge/lists.h"
#include "forge/sheet.h"
#include "base/sort.h"
#include "paint/uv.h"
#include <float.h>

const char *solid_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
#define NOWHERE SIZE_MAX
LIST(Ids, SheetLoops);
/// How many of a rising list are not above `x`.
static size_t upto(Floats l, float x) { size_t a = 0, b = l.n; while (a < b) { size_t c = a + (b - a) / 2; if (l.p[c] <= x) a = c + 1; else b = c; } return a; }
/// Which gap of a rising list a number is in.
static size_t cell(Floats l, float x) { return few(upto(l, x), 1, l.n - 1) - 1; }
static V2 place_at(const Sheet *s, size_t k) { return v2(AT(s->across, k % s->across.n), AT(s->down, k / s->across.n)); }
static V3 surface(const Sheet *s, float x, float y) { return s->surface.at(s->surface.of, x, y).at; }

Floats smith_steps(Mem *m, float long_, float fine, Floats marks) {
    Floats at = {0}, kept = {0}, out = {0};
    for (size_t i = 0; i < marks.n; i++) if (marks.p[i] > long_ * 0.004f && marks.p[i] < long_ * 0.996f) PUSH(m, at, marks.p[i]);
    PUSH(m, at, 0.f);
    PUSH(m, at, long_);
    for (size_t i = 1; i < at.n; i++) for (size_t k = i; k > 0 && rank(at.p[k]) < rank(at.p[k - 1]); k--) { float t = at.p[k]; at.p[k] = at.p[k - 1]; at.p[k - 1] = t; }
    for (size_t i = 0; i < at.n; i++) if (!kept.n || !(fabsf(at.p[i] - LAST(kept)) < 0.0004f)) PUSH(m, kept, at.p[i]);
    for (size_t w = 1; w < kept.n; w++) {
        float a = kept.p[w - 1], b = kept.p[w];
        size_t n = spot(mostf(ceilf((b - a) / fine), 1.f));
        for (size_t i = 0; i < n; i++) PUSH(m, out, (a + (b - a) * (float)i / (float)n) / long_);
    }
    PUSH(m, out, 1.f);
    return out;
}
V2s smith_round(Mem *m, V2 at, float a, float b, size_t n) {
    return LINE2(n, i, ({ float x = ((float)i + 0.5f) / (float)n * FTAU; v2(X(at) + cosf(x) * a, Y(at) + sinf(x) * b); }));
}
V2s smith_slot(Mem *m, V2 from, V2 to, float a, float b, size_t n) {
    float dx = (X(to) - X(from)) / a, dy = (Y(to) - Y(from)) / b, way = atan2f(dy, dx);
    V2s out = {0};
    for (int k = 0; k < 2; k++) {
        V2 at = k ? from : to; float turn = k ? FPI : 0.f;
        for (size_t i = 0; i <= n; i++) { float x = way + turn + ((float)i / (float)n - 0.5f) * FPI; PUSH(m, out, v2(X(at) + cosf(x) * a, Y(at) + sinf(x) * b)); }
    }
    return out;
}

static bool inside(V2s l, V2 p) {
    bool in = false;
    for (size_t i = 0; i < l.n; i++) {
        V2 a = l.p[i], b = l.p[(i + 1) % l.n];
        if ((Y(a) > Y(p)) != (Y(b) > Y(p)) && X(p) < (X(b) - X(a)) * (Y(p) - Y(a)) / (Y(b) - Y(a)) + X(a)) in = !in;
    }
    return in;
}
static float side_of(V2 a, V2 b, V2 p) { return (X(b) - X(a)) * (Y(p) - Y(a)) - (Y(b) - Y(a)) * (X(p) - X(a)); }
/// Where two outlines cross, or one lies in the other.
static bool met(V2s a, V2s b, V2 *out) {
    for (size_t i = 0; i < a.n; i++) {
        V2 p = a.p[i], q = a.p[(i + 1) % a.n];
        bool yes = inside(b, p);
        for (size_t k = 0; k < b.n && !yes; k++) { V2 r = b.p[k], s = b.p[(k + 1) % b.n]; yes = side_of(p, q, r) * side_of(p, q, s) < 0.f && side_of(r, s, p) * side_of(r, s, q) < 0.f; }
        if (yes) { *out = p; return true; }
    }
    for (size_t k = 0; k < b.n; k++) if (inside(a, b.p[k])) { *out = b.p[k]; return true; }
    return false;
}

/// The flat outline of an edge from the outer side (0, 0) to the inner (0, -thick): out from the sheet, and up from it. `n` + 1 places.
enum { OUTLINE = 12 };
static void outline(float thick, float roll, size_t n, V2 out[OUTLINE]) {
    if (roll <= thick * 0.75f) {                                            // filed: a half round
        for (size_t i = 0; i <= n; i++) { float a = FPI * (0.5f - (float)i / (float)n); out[i] = v2(cosf(a) * thick * 0.38f, -thick / 2.f + sinf(a) * thick / 2.f); }
        return;
    }
    // Rolled out over a wire: its underside level with the sheet's.
    float up = roll - thick, far = sqrtf(mostf(roll * roll - up * up, 0.f)), from = atan2f(-up, -far);
    if (from < 0.f) from = from + FTAU;
    for (size_t i = 0; i < n; i++) { float a = from + (-(FPI / 2.f) - from) * (float)i / (float)(n - 1); out[i] = v2(far + cosf(a) * roll, up + sinf(a) * roll); }
    out[0] = v2(0.f, 0.f);
    out[n] = v2(0.f, -thick);
}
/// The same for a light sheet: as far out as the whole one, by one point between the two sides, or two for a bead that shows.
static void outline_plain(float thick, float roll, size_t n, V2 out[OUTLINE]) {
    if (roll <= thick * 0.75f) {
        if (n == 2) { outline(thick, roll, n, out); return; }
        out[0] = v2(0.f, 0.f); out[1] = v2(thick * 0.30f, -thick * 0.2f); out[2] = v2(thick * 0.30f, -thick * 0.8f); out[3] = v2(0.f, -thick);
        return;
    }
    float up = roll - thick, far = sqrtf(mostf(roll * roll - up * up, 0.f));
    out[0] = v2(0.f, 0.f);
    if (n == 2) { out[1] = v2(far + roll, up); out[2] = v2(0.f, -thick); return; }
    out[1] = v2(far + roll * 0.72f, up + roll * 0.72f); out[2] = v2(far + roll * 0.72f, up - roll * 0.72f); out[3] = v2(0.f, -thick);
}
#define BEAD 0.0022f                                                        // how large a bead of a light sheet has two edges to its outline, metres

// ---- holes
/// Triangles that fill in round holes: a place of the grid, or, from `w * h` on, one of `new`.
typedef struct { V2s new; Tris faces; } Patch;
LIST(Patch, Patches);
static D2 flat_of(V2 p, float wide, float long_) { return (D2){{(double)(X(p) * wide / 2.f), (double)(Y(p) * long_)}}; }
static bool bends(D2s at, size_t i) {
    D2 a = at.p[(i + at.n - 1) % at.n], b = at.p[i], c = at.p[(i + 1) % at.n];
    return fabs((b.c[0] - a.c[0]) * (c.c[1] - b.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - b.c[0])) > 1e-12;
}
typedef struct { D2s at; Ids of; double area; } Hem;                        // an outline of cells: its places flat, and which they are
LIST(Hem, Hems);

/// Which cells the holes take away, and the triangles that fill in round each hole.
static Why pierced(Mem *m, const Sheet *s, float wide, float long_, Flags *gone, Patches *out) {
    size_t w = s->across.n, h = s->down.n;
    SIZED(m, *gone, w * h);
    FILL(*gone, 0);
    if (!s->holes.n) return NULL;
    for (size_t n = 0; n < s->holes.n; n++) for (size_t k = 0; k < n; k++) {
        V2 p;
        if (met(s->holes.p[n], s->holes.p[k], &p)) return solid_why(m, "two of its holes= run into each other, by (%.2f, %.2f): further apart, or one larger hole for both", (double)X(p), (double)Y(p));
    }
    for (size_t n = 0; n < s->holes.n; n++) {
        V2s l = s->holes.p[n];
        for (size_t i = 0; i < l.n; i++) if (X(l.p[i]) <= s->across.p[0] || X(l.p[i]) >= LAST(s->across) || Y(l.p[i]) <= s->down.p[0] || Y(l.p[i]) >= LAST(s->down))
            return "a hole of it goes over its edge: holes are (across -1 to 1, down 0 to 1, half across, half down)";
        for (size_t i = 0; i < l.n; i++) {
            V2 a = l.p[i], b = l.p[(i + 1) % l.n];
            float many = withinf(ceilf(hypotf((X(b) - X(a)) * wide / 2.f, (Y(b) - Y(a)) * long_) / 0.0004f), 1.f, 2000.f);
            size_t until = spot(many);
            for (size_t k = 0; k < until; k++) {
                float px = X(a) + (X(b) - X(a)) * (float)k / many, py = Y(a) + (Y(b) - Y(a)) * (float)k / many;
                // A little round it too, so that no triangle is left without width.
                static const float ROUND[5][2] = {{0.f, 0.f}, {1.f, 0.f}, {-1.f, 0.f}, {0.f, 1.f}, {0.f, -1.f}};
                for (int d = 0; d < 5; d++) { float x = px + ROUND[d][0] * 0.0012f / wide * 2.f, y = py + ROUND[d][1] * 0.0012f / long_; AT(*gone, cell(s->down, y) * w + cell(s->across, x)) = 1; }
            }
        }
        for (size_t j = 0; j + 1 < h; j++) for (size_t i = 0; i + 1 < w; i++) if (inside(l, v2((s->across.p[i] + s->across.p[i + 1]) / 2.f, (s->down.p[j] + s->down.p[j + 1]) / 2.f))) gone->p[j * w + i] = 1;
    }
    // Two that touch at a corner only are made to touch along a side.
    for (Ids more = {0};;) {
        more.n = 0;
        for (size_t j = 0; j + 2 < h; j++) for (size_t i = 0; i + 2 < w; i++) {
            size_t k = j * w + i; bool a = gone->p[k], b = gone->p[k + 1], c = gone->p[k + w], d = gone->p[k + w + 1];
            if (a && d && !b && !c) PUSH(m, more, (uint32_t)(k + 1));
            if (b && c && !a && !d) PUSH(m, more, (uint32_t)k);
        }
        if (!more.n) break;
        for (size_t i = 0; i < more.n; i++) gone->p[more.p[i]] = 1;
    }
    // Each lot of cells that hang together, its outline and the holes in it.
    Flags seen = {0}, in = {0}; Ids todo = {0}, lot = {0}; Ids next = {0};
    SIZED(m, seen, w * h); FILL(seen, 0);
    SIZED(m, in, w * h); FILL(in, 0);
    SIZED(m, next, w * h); FILL(next, UINT32_MAX);
    for (size_t first = 0; first < w * h; first++) {
        if (!gone->p[first] || seen.p[first]) continue;
        lot.n = 0;
        PUSH(m, todo, (uint32_t)first);
        seen.p[first] = 1;
        while (todo.n) {
            size_t k = todo.p[--todo.n], i = k % w, j = k / w;
            PUSH(m, lot, (uint32_t)k);
            AT(in, k) = 1;
            const size_t to[4] = {i > 0 ? k - 1 : NOWHERE, i + 1 < w ? k + 1 : NOWHERE, j > 0 ? k - w : NOWHERE, j + 1 < h ? k + w : NOWHERE};
            for (int d = 0; d < 4; d++) if (to[d] != NOWHERE && gone->p[to[d]] && !seen.p[to[d]]) { seen.p[to[d]] = 1; PUSH(m, todo, (uint32_t)to[d]); }
        }
        // Its sides that no other cell of it has, each from a corner to the next; of two from one corner the later.
        size_t low = w * h, high = 0;
        for (size_t n = 0; n < lot.n; n++) {
            size_t k = lot.p[n], i = k % w, j = k / w;
            const struct { size_t a, b; bool own; } sides[4] = {{k, k + 1, !(j > 0 && in.p[k - w])}, {k + 1, k + w + 1, !(i + 1 < w && in.p[k + 1])}, {k + w + 1, k + w, !(j + 1 < h && in.p[k + w])}, {k + w, k, !(i > 0 && in.p[k - 1])}};
            for (int d = 0; d < 4; d++) if (sides[d].own) {
                uint32_t *to = &AT(next, sides[d].a);
                if (*to == UINT32_MAX || *to < sides[d].b) *to = (uint32_t)sides[d].b;
                low = least_of(low, sides[d].a);
                high = most_of(high, sides[d].a + 1);
            }
        }
        Hems hems = {0};
        for (size_t a = low; a < high; a++) {
            if (next.p[a] == UINT32_MAX) continue;
            Hem l = {0};
            for (size_t on = a; next.p[on] != UINT32_MAX;) { PUSH(m, l.of, (uint32_t)on); PUSH(m, l.at, flat_of(place_at(s, on), wide, long_)); size_t was = on; on = next.p[was]; next.p[was] = UINT32_MAX; }
            l.area = fabs(loop_area2(l.at));
            PUSH(m, hems, l);
        }
        // The largest first; those alike as they were.
        for (size_t i = 1; i < hems.n; i++) for (size_t k = i; k > 0 && hems.p[k].area > hems.p[k - 1].area; k--) { Hem t = hems.p[k]; hems.p[k] = hems.p[k - 1]; hems.p[k - 1] = t; }
        D2s pts = {0}; Ids names = {0}, starts = {0}, run = {0};
        for (size_t i = 0; i < hems.n; i++) {
            if (i) PUSH(m, starts, (uint32_t)pts.n);
            // Its straight runs are bent in by a hair: points in one line would be left out, or make triangles without width.
            const Hem *l = &hems.p[i]; D2s at = l->at; size_t many = at.n, from = 0;
            for (size_t k = 0; k < many; k++) if (bends(at, k)) { from = k; break; }
            run.n = 0;
            PUSH(m, run, (uint32_t)from);
            for (size_t k = 1; k <= many; k++) {
                size_t e = (from + k) % many;
                PUSH(m, run, (uint32_t)e);
                if (!bends(at, e)) continue;
                D2 a = at.p[run.p[0]], b = at.p[e]; double dx = b.c[0] - a.c[0], dy = b.c[1] - a.c[1], n = (double)(run.n - 1);
                for (size_t q = 0; q + 1 < run.n; q++) {
                    double t = (double)q / n, off = 4e-4 * t * (1. - t); D2 p = at.p[run.p[q]];
                    PUSH(m, pts, (D2){{p.c[0] - dy * off, p.c[1] + dx * off}});
                    PUSH(m, names, l->of.p[run.p[q]]);
                }
                run.n = 0;
                PUSH(m, run, (uint32_t)e);
            }
        }
        Patch patch = {0};
        for (size_t n = 0; n < s->holes.n; n++) {
            V2s l = s->holes.p[n];
            if (!in.p[cell(s->down, Y(AT(l, 0))) * w + cell(s->across, X(l.p[0]))]) continue;
            PUSH(m, starts, (uint32_t)pts.n);
            for (size_t i = 0; i < l.n; i++) { PUSH(m, pts, flat_of(l.p[i], wide, long_)); PUSH(m, names, (uint32_t)(w * h + patch.new.n)); PUSH(m, patch.new, l.p[i]); }
        }
        Tris cut = mesh_polygon(m, pts, starts);
        for (size_t f = 0; f < cut.n; f++) {
            Tri t = cut.p[f]; D2 a = AT(pts, t.v[0]), b = AT(pts, t.v[1]), c = AT(pts, t.v[2]);
            double area = (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (c.c[0] - a.c[0]) * (b.c[1] - a.c[1]);
            // As the grid's are: down first, then across.
            if (!(area < 0.)) t = (Tri){{t.v[0], t.v[2], t.v[1]}};
            if (area != 0.) PUSH(m, patch.faces, (Tri){{names.p[t.v[0]], names.p[t.v[1]], names.p[t.v[2]]}});
        }
        PUSH(m, *out, patch);
        for (size_t n = 0; n < lot.n; n++) in.p[lot.p[n]] = 0;
    }
    return NULL;
}

// ---- where each point is on its picture
static bool right_half(Tri t, V2s place) { return -0.f + X(place.p[t.v[0]]) + X(place.p[t.v[1]]) + X(place.p[t.v[2]]) > 0.f; }
/// How much longer one way than another a tenth of its faces are drawn at least.
static float pulled(Mem *m, V3s at, Tris own, V2s l) {
    Floats v = FLOATS(own.n, f, ({
        float k[3]; Tri t = own.p[f];
        for (int c = 0; c < 3; c++) { uint32_t a = t.v[c], b = t.v[(c + 1) % 3]; k[c] = hypotf(X(l.p[a]) - X(l.p[b]), Y(l.p[a]) - Y(l.p[b])) / mostf(len(sub(at.p[a], at.p[b])), 1e-9f); }
        mostf(mostf(k[0], k[1]), k[2]) / mostf(leastf(leastf(k[0], k[1]), k[2]), 1e-3f);
    }));
    // Its number in order, by the bits as they rank.
    struct { uint64_t *p; size_t n, cap; } key = {0};
    SIZED(m, key, v.n);
    for (size_t i = 0; i < v.n; i++) { uint32_t b; memcpy(&b, &v.p[i], 4); key.p[i] = (uint64_t)((uint32_t)rank(v.p[i]) ^ 0x80000000u) << 32 | b; }
    sort_numbers(key.p, key.n);
    uint32_t b = (uint32_t)AT(key, v.n * 9 / 10); float o; memcpy(&o, &b, 4);
    return o;
}
/// One lay, or two halves of what goes far round a ball.
static size_t lays(Mem *m, const Sheet *s, V3s at, V2s flat, size_t mid, Tris faces, V2s place, V2s out[2]) {
    size_t w = s->across.n, halves = s->two && s->on_ball ? 2 : 1;
    for (size_t c = 0; c < halves; c++) {
        V2s lay = flat;
        if (s->on_ball) {
            // Round a ball, about the middle of each half: nothing is far from it, so little is drawn out.
            V3 o = s->ball, sum = {0}; float far = 0.f, n = 0.f;
            for (size_t k = 0; k < w * s->down.n; k++) if (halves == 1 || (k % w <= mid) == (c == 0)) { V3 d = sub(at.p[k], o); sum = add(sum, unit(d)); far += len(d); n += 1.f; }
            V3 way = unit(sum); far = far / mostf(n, 1.f);
            V3 up = unit(sub(s->ball_pole, mul(way, dot(s->ball_pole, way)))), right = cross(up, way);
            lay = EACH_OF(V2s, p, at, ({
                V3 d = unit(sub(p, o)); float x = dot(d, right), y = dot(d, up), a = atan2f(hypotf(x, y), dot(d, way)), l = mostf(hypotf(x, y), 1e-6f);
                v2(x / l * a * far, y / l * a * far);
            }));
        }
        out[c] = lay;
        if (!s->shown) continue;
        // A wing that stands off the ball, a lame bent round a shoulder: told by angles and lengths alone such a place lies over the
        // rest, and an ornament's border would run along the fold.
        Tris own = {0};
        for (size_t f = 0; f < faces.n; f++) if ((halves == 2 && right_half(faces.p[f], place)) == (c == 1)) PUSH(m, own, faces.p[f]);
        // One that goes far out as it goes down, a collar over a chest, is much longer than its line.
        float far = 0.f, all = 0.f;
        for (size_t f = 0; f < own.n; f++) {
            Tri t = own.p[f]; V3 a = at.p[t.v[0]], b = at.p[t.v[1]], e = at.p[t.v[2]]; V2 p = lay.p[t.v[0]], q = lay.p[t.v[1]], r = lay.p[t.v[2]];
            float x = len(cross(sub(b, a), sub(e, a))) / 2.f, y = fabsf((X(q) - X(p)) * (Y(r) - Y(p)) - (Y(q) - Y(p)) * (X(r) - X(p))) / 2.f;
            far += fabsf(x - y);
            all += x;
        }
        if (far <= all * 0.2f && !uv_folds(m, own, lay)) continue;
        V2s even;
        if (!uv_flattened(m, at, own, lay, &even)) continue;
        // What goes nearly all the way round may lie flat only by being pulled out of all shape: then a fold in a corner is the lesser harm.
        if (pulled(m, at, own, even) < mostf(pulled(m, at, own, lay), 3.f)) out[c] = even;
    }
    return halves;
}

// ---- its edges
/// The open edges of some faces in order: each loop has the faces on its left, seen from their front.
static SheetLoops loops(Mem *m, Tris faces, size_t many) {
    // Where every point's edges go, by point.
    Ids from = {0}, to = {0}, open = {0}, start = {0}; Flags left = {0}; SheetLoops out = {0};
    SIZED(m, from, many + 1); FILL(from, 0);
    for (size_t f = 0; f < faces.n; f++) for (int k = 0; k < 3; k++) from.p[faces.p[f].v[k] + 1]++;
    for (size_t i = 0; i < many; i++) from.p[i + 1] += from.p[i];
    Ids put = AGAIN(from);
    SIZED(m, to, faces.n * 3);
    for (size_t f = 0; f < faces.n; f++) for (int k = 0; k < 3; k++) to.p[put.p[faces.p[f].v[k]]++] = faces.p[f].v[(k + 1) % 3];
    SIZED(m, left, many); FILL(left, 0);
    for (size_t a = 0; a < many; a++) {
        PUSH(m, start, (uint32_t)open.n);
        for (size_t i = from.p[a]; i < from.p[a + 1]; i++) {
            uint32_t b = to.p[i]; bool both = false;
            for (size_t k = from.p[b]; k < from.p[b + 1] && !both; k++) both = to.p[k] == a;
            if (both) continue;
            size_t k = open.n;
            while (k > start.p[a] && open.p[k - 1] > b) k--;
            if (k > start.p[a] && open.p[k - 1] == b) continue;             // the same edge twice is one
            PUSH(m, open, b);
            for (size_t q = open.n - 1; q > k; q--) open.p[q] = open.p[q - 1];
            open.p[k] = b;
            left.p[a] = 1;
        }
    }
    PUSH(m, start, (uint32_t)open.n);
    for (size_t a = 0; a < many; a++) {
        if (!left.p[a]) continue;
        Ids l = {0};
        for (size_t on = a; on != NOWHERE;) {
            left.p[on] = 0;
            PUSH(m, l, (uint32_t)on);
            size_t was = on;
            on = NOWHERE;
            for (size_t i = start.p[was]; i < start.p[was + 1] && on == NOWHERE; i++) if (left.p[open.p[i]]) on = open.p[i];
        }
        if (l.n > 2) PUSH(m, out, l);
    }
    return out;
}

typedef struct { const Sheet *s; SheetBench *b; V3s at, n, way; Ids l; Floats much; size_t sides; bool rolled; float whole, turns; void (*outline)(float, float, size_t, V2[OUTLINE]); V3s ways; } Rim;
/// The ring of points round the edge, so far between two places of it, but its two ends, which are the sheet's own; where they begin.
static size_t ring(Rim *e, size_t i, float x, float gone) {
    const Sheet *s = e->s; Mem *m = e->b->m; size_t j = (i + 1) % e->l.n, sides = e->sides;
    V3 p = lerp(e->at.p[e->l.p[i]], e->at.p[e->l.p[j]], x), up = unit(lerp(e->n.p[e->l.p[i]], e->n.p[e->l.p[j]], x)), along = unit(lerp(e->way.p[i], e->way.p[j], x));
    float r = e->much.p[i] + (e->much.p[j] - e->much.p[i]) * x;
    up = unit(sub(up, mul(along, dot(up, along))));
    V3 out = cross(along, up);
    V2 shape[OUTLINE];
    // The two kinds of outline run into each other.
    e->outline(s->thick, e->rolled && r <= s->thick * 0.75f ? 0.f : r, sides, shape);
    float mx = -0.f, my = -0.f;
    for (size_t k = 0; k <= sides; k++) { mx += X(shape[k]); my += Y(shape[k]); }
    mx = mx / (float)(sides + 1);
    my = my / (float)(sides + 1);
    if (s->plain) for (size_t k = 1; k < sides; k++) { float dx = X(shape[k]) - mx + (e->rolled ? 0.f : s->thick), dy = Y(shape[k]) - my; PUSH(m, e->ways, unit(add(mul(out, dx), mul(up, dy)))); }
    size_t first = e->b->pts.n;
    for (size_t k = 1; k < sides; k++) {
        float qx = X(shape[k]) - mx, qy = Y(shape[k]) - my, twist = 1.f;
        if (e->turns > 0.f) { float a = atan2f(qy, qx); twist = 1.f - s->roped * powf(0.5f - 0.5f * cosf(a * 2.f + gone / e->whole * FTAU * e->turns), 1.6f); }
        PUSH(m, e->b->pts, add(p, add(mul(out, mx + qx * twist), mul(up, my + qy * twist))));
    }
    return first;
}
/// The edge along one loop, from the outer side round to the inner.
static void edge(const Sheet *s, SheetBench *b, V3s at, V3s n, Ids l, Floats much, size_t under, float *strip) {
    Mem *m = b->m; size_t k = l.n;
    float most_ = 0.f;
    for (size_t i = 0; i < much.n; i++) most_ = mostf(most_, much.p[i]);
    bool rolled = most_ > s->thick * 0.75f;
    size_t sides = s->plain ? rolled && most_ > BEAD ? 3 : 2 : !rolled ? 4 : s->roped > 0.f ? 8 : most_ < 0.0012f ? 5 : most_ < 0.0021f ? 6 : most_ < 0.0032f ? 8 : 10;
    // A twist is only as good as there are rings to hold it.
    float step = s->roped > 0.f && rolled && !s->plain ? most_ * 0.8f : FLT_MAX;
    Rim e = {.s = s, .b = b, .at = at, .n = n, .l = l, .much = much, .sides = sides, .rolled = rolled, .outline = s->plain ? outline_plain : outline};
    e.way = LINE(k, i, unit(sub(at.p[l.p[(i + 1) % k]], at.p[l.p[(i + k - 1) % k]])));
    Floats far = FLOATS(k, i, len(sub(at.p[l.p[(i + 1) % k]], at.p[l.p[i]])));
    e.whole = -0.f;
    for (size_t i = 0; i < k; i++) e.whole += far.p[i];
    // Whole twists all the way round.
    e.turns = step < 1.f ? mostf(roundf(e.whole / (most_ * 3.4f)), 3.f) : 0.f;
    *strip += 1.f;
    V2 shape[OUTLINE]; float ups[OUTLINE] = {0.f};
    e.outline(s->thick, most_, sides, shape);
    for (size_t i = 0; i < sides; i++) ups[i + 1] = ups[i] + hypotf(X(shape[i + 1]) - X(shape[i]), Y(shape[i + 1]) - Y(shape[i]));
    size_t first = ring(&e, 0, 0.f, 0.f), had = first; float gone = 0.f, run = 0.f;
    uint32_t mats = rolled ? s->edge : s->mat;
    #define Q(x, side) v3(x, ups[side], *strip)
    #define TRI(a, b_, c_, qa, qb, qc) smith_tri(b, (Tri){{(uint32_t)(a), (uint32_t)(b_), (uint32_t)(c_)}}, (V3[3]){qa, qb, qc}, mats, 0)
    for (size_t i = 0; i < k; i++) {
        size_t j = (i + 1) % k, cuts = spot(mostf(ceilf(far.p[i] / step), 1.f));
        for (size_t c = 0; c < cuts; c++) {
            size_t next = c + 1 == cuts && j == 0 ? first : ring(&e, i, (float)(c + 1) / (float)cuts, gone + far.p[i] * (float)(c + 1) / (float)cuts);
            float x0 = run + far.p[i] * (float)c / (float)cuts, x1 = run + far.p[i] * (float)(c + 1) / (float)cuts;
            for (size_t q = 1; q + 1 < sides; q++) {
                TRI(had + q - 1, had + q, next + q, Q(x0, q), Q(x0, q + 1), Q(x1, q + 1));
                TRI(had + q - 1, next + q, next + q - 1, Q(x0, q), Q(x1, q + 1), Q(x1, q));
            }
            // To the sheet's own points: a fan from the one it is nearer to, and the side itself in the middle.
            size_t near = (float)c + 0.5f < (float)cuts / 2.f ? i : j;
            for (int flip = 0; flip < 2; flip++) {
                size_t own = flip ? under : 0, q = flip ? sides - 1 : 1, sv = own == 0 ? 0 : sides;
                size_t o = l.p[near] + own, a = had + q - 1, d = next + q - 1; float xo = near == i ? run : run + far.p[i];
                if (flip) TRI(o, d, a, Q(xo, sv), Q(x1, q), Q(x0, q)); else TRI(o, a, d, Q(xo, sv), Q(x0, q), Q(x1, q));
                if (c == cuts / 2) {
                    // Where one fan ends and the next begins.
                    size_t p = l.p[i] + own, r = l.p[j] + own;
                    if (flip) TRI(p, r, a, Q(run, sv), Q(run + far.p[i], sv), Q(x0, q)); else TRI(p, a, r, Q(run, sv), Q(x0, q), Q(run + far.p[i], sv));
                }
            }
            had = next;
        }
        gone += far.p[i];
        run += far.p[i];
        // A long one is laid out in several strips.
        if (run > 0.35f && i + 1 < k) { *strip += 1.f; run = 0.f; }
    }
    #undef TRI
    #undef Q
    if (b->told) APPEND(b->ways, e.ways);
}

typedef struct { const Sheet *s; V3s at; Floats t; } Grid;
static void grid_some(void *of, size_t from, size_t to) {
    Grid *g = of; const Sheet *s = g->s;
    for (size_t k = from; k < to; k++) { V2 q = place_at(s, k); SheetPlace p = s->surface.at(s->surface.of, X(q), Y(q)); AT(g->at, k) = p.at; AT(g->t, k) = p.t; }
}
typedef struct { float t, l; } Run;
LIST(Run, Runs);
/// How far down its middle a place of its line is.
typedef struct { Runs run; float per, long_, turn; } Fall;
static float fallen(const Fall *f, float t) {
    float x = t * f->turn; size_t h = f->run.n, k = PARTED(h, r, f->run.p[r].t <= x);
    if (k == 0) return (x - f->run.p[0].t) * f->per;
    if (k == h) return f->long_ + (x - f->run.p[h - 1].t) * f->per;
    Run a = f->run.p[k - 1], b = f->run.p[k];
    return a.l + (b.l - a.l) * (x - a.t) / mostf(b.t - a.t, 1e-9f);
}
static size_t middle(const Sheet *s) { size_t mid = 0; for (size_t i = 1; i < s->across.n; i++) if (rank(fabsf(s->across.p[i])) < rank(fabsf(s->across.p[mid]))) mid = i; return mid; }
static void stud(SheetBench *b, V3 at, V3 up, V3 side, float r, SheetHead head, uint32_t mat, float strip);

Why smith_work(Mem *m, const Sheet *s, float *strip, V3s *rim, unsigned threads, SheetMade *out) {
    size_t w = s->across.n, h = s->down.n;
    Grid g = {.s = s};
    SIZED(m, g.at, w * h);
    SIZED(m, g.t, w * h);
    share(w * h, 256, threads, grid_some, &g);
    V3s at = g.at; Floats t = g.t;
    for (size_t k = 0; k < at.n; k++) if (!(isfinite(X(at.p[k])) && isfinite(Y(at.p[k])) && isfinite(Z(at.p[k])))) return "its shape cannot be worked out: check along=, face= and reach=";
    #define OWN(k) ({ size_t k_ = (k); s->pole && k_ < w ? (size_t)0 : k_; })
    // ---- how far across and down each point is on the plate, as it would lie flat
    size_t mid = middle(s), low = (h - 1) * w + mid;
    float long_ = -0.f;
    for (size_t j = 1; j < h; j++) long_ += len(sub(at.p[j * w + mid], at.p[(j - 1) * w + mid]));
    // How far down its middle each place of its line is: a collar runs level over the shoulders before it goes on down the chest, and what is
    // drawn there would be pulled long by as much.
    Fall f = {.long_ = long_, .per = long_ / mostf(fabsf(AT(t, low) - AT(t, mid)), 1e-6f), .turn = t.p[low] >= t.p[mid] ? 1.f : -1.f};
    float gone_down = 0.f, first_t = t.p[mid];
    for (size_t j = 0; j < h; j++) { size_t k = j * w + mid; if (j > 0) gone_down += len(sub(at.p[k], at.p[k - w])); PUSH(m, f.run, (Run){t.p[low] >= t.p[mid] ? t.p[k] : -t.p[k], gone_down}); }
    V2s lay = LINE2(w * h, k, v2(0.f, 0.f));
    for (size_t j = 0; j < h; j++) for (int way = 0; way < 2; way++) {
        float x = 0.f, side = way ? -1.f : 1.f;
        for (size_t i = mid; i < w; i = way ? i - 1 : i + 1) {              // below 0 is past `w` too
            size_t k = j * w + i;
            if (i != mid) {
                size_t was = way ? k + 1 : k - 1; float l = len(sub(at.p[k], at.p[was])), d = fallen(&f, t.p[k]) - fallen(&f, t.p[was]);
                x += sqrtf(mostf(l * l - d * d, 0.f));                      // the part of the way that is not along the line
            }
            lay.p[k] = v2(x * (s->turn ? -side : side), -(first_t * f.per + f.turn * fallen(&f, t.p[k])));
        }
    }
    float wide = 1e-4f;
    for (size_t j = 0; j < h; j++) wide = mostf(wide, fabsf(X(lay.p[j * w + w - 1]) - X(lay.p[j * w])));
    // ---- the cells the holes take, and what is left round them
    Flags gone = {0}; Patches patches = {0};
    Why why = pierced(m, s, wide, long_, &gone, &patches);
    if (why) return why;
    V2s place = LINE2(w * h, k, place_at(s, k));
    Tris faces = {0};
    #define FACE(a, b, c) do { Tri t_ = {{(uint32_t)(a), (uint32_t)(b), (uint32_t)(c)}}; if (t_.v[0] != t_.v[1] && t_.v[1] != t_.v[2] && t_.v[0] != t_.v[2]) PUSH(m, faces, t_); } while (0)
    for (size_t j = 0; j + 1 < h; j++) for (size_t i = 0; i + 1 < w; i++) {
        if (gone.p[j * w + i]) continue;
        size_t a = OWN(j * w + i), b = OWN(j * w + i + 1), c = OWN((j + 1) * w + i), d = OWN((j + 1) * w + i + 1);
        // Cut across the way it bends least.
        if (len(sub(at.p[a], at.p[d])) <= len(sub(at.p[b], at.p[c]))) { FACE(a, c, d); FACE(a, d, b); } else { FACE(a, c, b); FACE(b, c, d); }
    }
    #undef FACE
    for (size_t n = 0; n < patches.n; n++) {
        // Its new points on the surface, laid between the grid's.
        const Patch *p = &patches.p[n]; size_t first = at.n;
        for (size_t q = 0; q < p->new.n; q++) {
            V2 to = p->new.p[q];
            PUSH(m, at, surface(s, X(to), Y(to)));
            size_t i = cell(s->across, X(to)), j = cell(s->down, Y(to)), k = j * w + i;
            float x = (X(to) - s->across.p[i]) / mostf(s->across.p[i + 1] - s->across.p[i], 1e-9f), y = (Y(to) - s->down.p[j]) / mostf(s->down.p[j + 1] - s->down.p[j], 1e-9f);
            V2 one;
            for (int c = 0; c < 2; c++) {
                float up = lay.p[k].c[c] + (lay.p[k + 1].c[c] - lay.p[k].c[c]) * x, down = lay.p[k + w].c[c] + (lay.p[k + w + 1].c[c] - lay.p[k + w].c[c]) * x;
                one.c[c] = up + (down - up) * y;
            }
            PUSH(m, lay, one);
            PUSH(m, place, to);
        }
        for (size_t q = 0; q < p->faces.n; q++) { Tri t_ = p->faces.p[q]; for (int c = 0; c < 3; c++) t_.v[c] = (uint32_t)(t_.v[c] < w * h ? OWN(t_.v[c]) : first + (t_.v[c] - w * h)); PUSH(m, faces, t_); }
    }
    #undef OWN
    if (s->turn) for (size_t q = 0; q < faces.n; q++) { Tri t_ = faces.p[q]; faces.p[q] = (Tri){{t_.v[0], t_.v[2], t_.v[1]}}; }
    V3s n = LINE(at.n, i, v3(0.f, 0.f, 0.f));
    for (size_t q = 0; q < faces.n; q++) { Tri t_ = faces.p[q]; V3 d = cross(sub(at.p[t_.v[1]], at.p[t_.v[0]]), sub(at.p[t_.v[2]], at.p[t_.v[0]])); for (int c = 0; c < 3; c++) n.p[t_.v[c]] = add(n.p[t_.v[c]], d); }
    for (size_t i = 0; i < n.n; i++) n.p[i] = unit(n.p[i]);
    // Never the other way than the whole make of it: its inner side would come to lie outside.
    for (size_t i = 0; i < n.n && i < s->ways.n; i++) { V3 way = s->ways.p[i]; if ((X(way) != 0.f || Y(way) != 0.f || Z(way) != 0.f) && dot(n.p[i], way) < 0.7f) n.p[i] = way; }
    // Faces round a hole are long and thin and lie across the curve: what they face is not what the metal does there, so it is asked.
    if (patches.n) {
        V3s asked = LINE(n.n, i, ({
            V2 q = place.p[i]; float x = 0.0012f / wide, y = 0.0006f / long_;
            V3 e = sub(surface(s, leastf(X(q) + x, 1.f), Y(q)), surface(s, mostf(X(q) - x, -1.f), Y(q))), d = sub(surface(s, X(q), leastf(Y(q) + y, 1.f)), surface(s, X(q), mostf(Y(q) - y, 0.f))), way = cross(d, e);
            len(way) > 1e-12f ? unit(way) : v3(0.f, 0.f, 0.f);
        }));
        float on = 0.f;
        for (size_t i = 0; i < n.n; i++) on += dot(n.p[i], asked.p[i]);
        for (size_t i = 0; i < n.n; i++) if (len(asked.p[i]) > 0.5f) n.p[i] = mul(asked.p[i], signum(on));
    }
    V2s laid[2]; size_t halves = lays(m, s, at, lay, mid, faces, place, laid), many = at.n;
    SheetBench b = {.m = m, .told = s->plain};
    APPEND(b.pts, at);
    for (size_t i = 0; i < many; i++) PUSH(m, b.pts, sub(at.p[i], mul(n.p[i], s->thick)));
    if (s->plain) { APPEND(b.ways, n); for (size_t i = 0; i < many; i++) PUSH(m, b.ways, mul(n.p[i], -1.f)); }
    // Below nothing, a plate's number: an ornament is drawn on it.
    for (size_t q = 0; q < faces.n; q++) {
        Tri t_ = faces.p[q]; size_t c = halves == 2 && right_half(t_, place); float z = -((s->number - 1.f) * (float)halves + (float)c + 1.f); V3 say[3];
        for (int k = 0; k < 3; k++) say[k] = v3(X(laid[c].p[t_.v[k]]), Y(laid[c].p[t_.v[k]]), z);
        smith_tri(&b, t_, say, s->mat, 0);
    }
    Tri3s outer = MANY_OF(Tri3s, faces.n, q, (Tri3){{at.p[faces.p[q].v[0]], at.p[faces.p[q].v[1]], at.p[faces.p[q].v[2]]}});
    *strip += 1.f;
    // The inner side and the edge are laid out by themselves, half as fine: hardly any of it is seen.
    for (size_t q = 0; q < faces.n; q++) {
        Tri t_ = {{faces.p[q].v[0], faces.p[q].v[2], faces.p[q].v[1]}}; size_t c = halves == 2 && right_half(faces.p[q], place); V3 say[3];
        for (int k = 0; k < 3; k++) { say[k] = v3(X(laid[c].p[t_.v[k]]) * 0.5f, Y(laid[c].p[t_.v[k]]) * 0.5f, *strip + (float)c); }
        for (int k = 0; k < 3; k++) t_.v[k] += (uint32_t)many;
        smith_tri(&b, t_, say, s->mat, 1);
    }
    *strip += (float)(halves - 1);
    // ---- its edges, in order round it
    SheetLoops all = loops(m, faces, many);
    for (size_t q = 0; q < all.n; q++) {
        Ids l = all.p[q]; bool cut = true;
        for (size_t i = 0; i < l.n; i++) cut &= l.p[i] >= w * h;
        // What lies under the lame above has no roll to come through it, and no edge to be seen.
        float lap = s->lap * 1.1f;
        #define HID(v) (s->lap > 0.f && Y(place.p[v]) < lap)
        #define BETWEEN(v) ((Y(place.p[v]) > 0.999f && !s->ends[1]) || (Y(place.p[v]) < 0.001f && !s->ends[0]))
        if (!cut) for (size_t i = 0; i < l.n; i++) { uint32_t v = l.p[i]; if (!HID(v) && (fabsf(X(place.p[v])) > 0.999f || !BETWEEN(v))) PUSH(m, *rim, sub(at.p[v], mul(n.p[v], s->thick * 0.5f))); }
        // How much of the full roll it has at each point, evened so that it runs out.
        Floats much = FLOATS(l.n, i, ({ uint32_t v = l.p[i]; cut || HID(v) ? 0.f : BETWEEN(v) || (fabsf(X(place.p[v])) > 0.999f && !(s->ends[0] && s->ends[1])) ? s->inner : s->roll; }));
        #undef HID
        #undef BETWEEN
        for (int again = 0; again < 2; again++) { Floats was = AGAIN(much); size_t k = much.n; for (size_t i = 0; i < k; i++) much.p[i] = mostf(leastf(much.p[i], (was.p[(i + 1) % k] + was.p[(i + k - 1) % k]) / 2.f), was.p[i] * 0.5f); }
        edge(s, &b, at, n, l, much, many, strip);
    }
    for (size_t i = 0; i < s->rivets.n; i++) {
        SheetRivet r = s->rivets.p[i]; float e = 0.002f;
        V3 q = surface(s, X(r.at), Y(r.at)), x = surface(s, X(r.at) + e, Y(r.at)), y = surface(s, X(r.at), Y(r.at) + e), up = unit(cross(sub(x, q), sub(y, q)));
        if (!s->turn) up = mul(up, -1.f);
        *strip += 1.f;
        if (s->plain) stud(&b, q, up, unit(sub(x, q)), r.r, r.head, s->trim, *strip); else smith_rivet(&b, q, up, unit(sub(x, q)), r.r, r.head, s->trim, *strip);
    }
    *out = (SheetMade){smith_mesh(&b, s->number), outer};
    return NULL;
}

// ---- triangles being put together
void smith_tri(SheetBench *b, Tri t, const V3 say[3], uint32_t mat, uint32_t inner) {
    if (t.v[0] == t.v[1] || t.v[1] == t.v[2] || t.v[0] == t.v[2]) return;
    PUSH(b->m, b->tris, t);
    for (int k = 0; k < 3; k++) PUSH(b->m, b->say, say[k]);
    PUSH(b->m, b->mats, mat);
    PUSH(b->m, b->inner, inner);
}
void smith_turned(SheetBench *b, V3 at, V3 up, V3 side, const V2 *prof, size_t many, size_t n, uint32_t mat, float strip, float petals) {
    Mem *m = b->m;
    side = unit(sub(side, mul(up, dot(side, up))));
    V3 fore = cross(up, side); size_t first = b->pts.n;
    Floats far = {0};
    PUSH(m, far, 0.f);
    for (size_t k = 1; k < many; k++) { float l = far.p[k - 1] + hypotf(X(prof[k]) - X(prof[k - 1]), Y(prof[k]) - Y(prof[k - 1])); PUSH(m, far, l); }
    float all = LAST(far);
    for (size_t k = 0; k < many; k++) for (size_t i = 0; i < n; i++) {
        float a = (float)i / (float)n * FTAU, r = X(prof[k]) * (petals > 0.f ? 1.f - 0.22f * (0.5f - 0.5f * cosf(a * petals)) : 1.f);
        PUSH(m, b->pts, add(at, add(mul(up, Y(prof[k])), add(mul(side, cosf(a) * r), mul(fore, sinf(a) * r)))));
    }
    #define Q(ring, i) ({ float r_ = all - far.p[ring], a_ = (float)(i) / (float)n * FTAU; v3(cosf(a_) * r_, sinf(a_) * r_, strip); })
    for (size_t k = 0; k + 1 < many; k++) for (size_t i = 0; i < n; i++) {
        size_t j = (i + 1) % n; uint32_t a = (uint32_t)(first + k * n + i), e = (uint32_t)(first + k * n + j), c = (uint32_t)(first + (k + 1) * n + i), d = (uint32_t)(first + (k + 1) * n + j);
        smith_tri(b, (Tri){{a, e, d}}, (V3[3]){Q(k, i), Q(k, i + 1), Q(k + 1, i + 1)}, mat, 0);
        smith_tri(b, (Tri){{a, d, c}}, (V3[3]){Q(k, i), Q(k + 1, i + 1), Q(k + 1, i)}, mat, 0);
    }
    size_t last = many - 1; uint32_t top = (uint32_t)(first + last * n);
    for (size_t i = 1; i + 1 < n; i++) smith_tri(b, (Tri){{top, top + (uint32_t)i, top + (uint32_t)i + 1}}, (V3[3]){Q(last, 0), Q(last, i), Q(last, i + 1)}, mat, 0);
    #undef Q
}
static const V2 DOME[] = {{{1.f, -0.25f}}, {{1.f, 0.12f}}, {{0.93f, 0.34f}}, {{0.74f, 0.56f}}, {{0.46f, 0.72f}}, {{0.16f, 0.79f}}}, FLAT[] = {{{1.f, -0.25f}}, {{1.f, 0.14f}}, {{0.88f, 0.26f}}, {{0.5f, 0.3f}}},
    PETALS[] = {{{1.9f, -0.2f}}, {{1.9f, 0.06f}}, {{1.72f, 0.17f}}, {{1.1f, 0.1f}}, {{0.8f, 0.1f}}}, ON_THEM[] = {{{0.9f, 0.f}}, {{0.9f, 0.2f}}, {{0.8f, 0.42f}}, {{0.56f, 0.62f}}, {{0.25f, 0.74f}}},
    STUDS[3][2] = {{{{1.04f, -0.25f}}, {{0.72f, 0.62f}}}, {{{1.9f, -0.2f}}, {{0.78f, 0.5f}}}, {{{1.04f, -0.25f}}, {{0.86f, 0.29f}}}};
#define TURNED(prof, n, petals) do { V2 of_[8]; size_t many_ = COUNT(prof); for (size_t i_ = 0; i_ < many_; i_++) of_[i_] = v2(X((prof)[i_]) * r, Y((prof)[i_]) * r); smith_turned(b, at, up, side, of_, many_, n, mat, strip, petals); } while (0)
void smith_rivet(SheetBench *b, V3 at, V3 up, V3 side, float r, SheetHead head, uint32_t mat, float strip) {
    size_t n = r > 0.004f ? 18 : 14;
    if (head == HEAD_DOME) TURNED(DOME, n, 0.f);
    else if (head == HEAD_FLAT) TURNED(FLAT, n, 0.f);
    else { TURNED(PETALS, 24, 6.f); TURNED(ON_THEM, n, 0.f); }
}
/// A rivet by a few triangles, its place faced as its head is.
static void stud(SheetBench *b, V3 at, V3 up, V3 side, float r, SheetHead head, uint32_t mat, float strip) {
    size_t first = b->pts.n;
    TURNED(STUDS[head], 7, 0.f);
    if (b->told) for (size_t i = 0; first + i < b->pts.n; i++) {
        V3 d = sub(b->pts.p[first + i], at), out = unit(sub(d, mul(up, dot(d, up))));
        PUSH(b->m, b->ways, unit(add(mul(out, i < 7 ? 1.f : 0.55f), mul(up, i < 7 ? 0.35f : 0.8f))));
    }
}
#undef TURNED
Mesh smith_mesh(SheetBench *b, float number) {
    Mem *m = b->m; size_t faces = b->tris.n, points = b->pts.n;
    Mesh o = mesh_of_tris(m, b->pts, b->tris);
    #define FLAT_ALL(n_, x) (&(Data){.kind = OF_F32, .f32 = FLOATS(n_, i_x, x)})
    mesh_set(m, &o, SHEET_HANG, BY_POINT, FLAT_ALL(points, number));
    mesh_set(m, &o, SHEET_BEATEN, BY_POINT, FLAT_ALL(points, 1.f));
    mesh_set(m, &o, SHEET_STRIP, BY_CORNER, &(Data){.kind = OF_V3, .v3 = b->say});
    mesh_set(m, &o, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = b->mats});
    mesh_set(m, &o, "worn", BY_FACE, &(Data){.kind = OF_U32, .u32 = b->inner});
    mesh_set(m, &o, "wear", BY_FACE, FLAT_ALL(faces, 0.f));
    mesh_set(m, &o, "rand", BY_FACE, FLAT_ALL(faces, 0.f));
    uint32_t leaf = (uint32_t)place((double)roundf(number));
    mesh_set(m, &o, "leaf", BY_FACE, &(Data){.kind = OF_U32, .u32 = MANY_OF(Ids, faces, i, leaf)});
    if (b->told && b->ways.n == points) {
        mesh_set(m, &o, "normal", BY_POINT, &(Data){.kind = OF_V3, .v3 = b->ways});
        mesh_set(m, &o, "soft", BY_FACE, FLAT_ALL(faces, 1.f));
    }
    #undef FLAT_ALL
    // The first row of a pole is one point: the rest of it is used by nothing.
    return mesh_compact(m, &o);
}
