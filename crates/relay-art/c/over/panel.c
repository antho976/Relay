// Panels laid on a body and cords along a line: src/rig/panel.rs in C (its `laid` is dress/crease.c's). How far each point of the body is
// from the outline, inside or out, is a number, and the body's own surface is cut along the lines where that number is what an edge needs.
#include "over/in.h"
#include "dress/wear.h"

#define LAYERS 0.022f                                        // clothes over each other nearer than this are met one after the other on the way out
#define THICK 0.055f                                         // the first thing worn is looked for so far out

/// The outermost of what is worn over a place of the body, on the way out: how far; 0 for nothing.
static float over_of(const Bvh *tree, V3 p, V3 d) {
    float from = -0.004f, far = 0.f;
    for (bool has = false;;) {
        Hit h;
        if (!bvh_ray(tree, add(p, mul(d, from)), d, has ? LAYERS - (from - far) : THICK, &h)) return far;
        Tri3 t = AT(tree->tris, h.tri);
        from += h.t + 2e-5f;
        if (dot(side_out(&t), d) > 0.f) { far = from; has = true; }
    }
}

// ---- every place of the body by the segments near it
typedef struct { LaidSegs segs; Bvh tree; } Lines;
/// The nearest of them: how far along the surface, on which side (1 the left of its way, seen from outside, -1 the right; between them past
/// an end), the way from it, and which line.
typedef struct { bool is; float far, side; V3 way; size_t line; } Found;
LIST(Found, Founds);
static Found lines_near(const Lines *l, V3 p, V3 n, float most_) {
    Found best = {0};
    Near hit;
    if (!bvh_nearest(&l->tree, p, most_, &hit)) return best;
    size_t count = l->segs.n, mid = hit.tri;
    // Of those that share its nearest point, the one it is most straight across from says which side it is on.
    for (size_t i = 0; i < 7 + count; i++) {
        // All of them only when the nearest look the other way: a thin thing's far side.
        if (i == 7 && best.is) break;
        const LaidSeg *s = &AT(l->segs, i < 7 ? (mid + i + 3 * count - 3) % count : i - 7);
        if (dot(s->n, n) < -0.2f) continue;
        V3 e = sub(s->b, s->a);
        float t = withinf(dot(sub(p, s->a), e) / dot(e, e), 0.f, 1.f);
        V3 away = sub(p, add(s->a, mul(e, t))), flat = sub(away, mul(n, dot(away, n)));
        float far = len(flat), side = dot(cross(s->n, unit(e)), sub(p, s->a));
        if (!best.is || far < best.far - 1e-5f || (far < best.far + 1e-5f && fabsf(side) > fabsf(best.side))) best = (Found){true, far, side, unit(flat), s->line};
    }
    if (!best.is || !(best.far <= most_)) return (Found){0};
    best.side = withinf(best.side / mostf(best.far, 1e-7f), -1.f, 1.f);
    return best;
}

// ---- the sheet: flat on the body, and the way out there
typedef struct { V3s base, up; Tris tris; } Flatly;
/// Every triangle cut in four, the base rounded as it is (Loop's rule; hems stay where they are): crease.rs `finer`, of what a panel has.
typedef struct { uint32_t a, b, over[2], n; } Halfway;
LIST(Halfway, Halfways);
static Flatly cut_in_four(Mem *m, const Flatly *l) {
    size_t n = l->base.n;
    Book mid = book_of(m, l->tris.n * 2);
    Halfways ends = {0};
    Flatly o = {0};
    SIZED(m, o.tris, l->tris.n * 4);
    for (size_t t = 0; t < l->tris.n; t++) {
        const uint32_t *v = l->tris.p[t].v;
        uint32_t c[3];
        for (int k = 0; k < 3; k++) {
            uint32_t a = v[k], b = v[(k + 1) % 3], *is = book_at(&mid, side_key(a, b));
            if (*is == UINT32_MAX) { *is = (uint32_t)ends.n; PUSH(m, ends, (Halfway){low_of(a, b), high_of(a, b), {0, 0}, 0}); }
            Halfway *e = &AT(ends, *is);
            if (e->n < 2) e->over[e->n] = v[(k + 2) % 3];
            e->n++;
            c[k] = (uint32_t)n + *is;
        }
        Tri *to = o.tris.p + t * 4;
        to[0] = (Tri){{v[0], c[0], c[2]}}; to[1] = (Tri){{c[0], v[1], c[1]}}; to[2] = (Tri){{c[2], c[1], v[2]}}; to[3] = (Tri){{c[0], c[1], c[2]}};
    }
    Flags hem = {0};
    ZEROES(m, hem, n);
    for (size_t i = 0; i < ends.n; i++) if (ends.p[i].n != 2) AT(hem, ends.p[i].a) = AT(hem, ends.p[i].b) = 1;
    IdsList near = dress_round(m, l->tris, n);
    SIZED(m, o.base, n + ends.n);
    SIZED(m, o.up, n + ends.n);
    for (size_t i = 0; i < n; i++) {
        const Ids *r = &AT(near, i);
        V3 s = l->base.p[i];
        if (!hem.p[i] && r->n >= 3) {
            float b = r->n == 3 ? 3.f / 16.f : 3.f / (8.f * (float)r->n);
            s = mul(s, 1.f - b * (float)r->n);
            for (size_t k = 0; k < r->n; k++) s = add(s, mul(AT(l->base, r->p[k]), b));
        }
        o.base.p[i] = s;
        o.up.p[i] = unit(AT(l->up, i));
    }
    for (size_t i = 0; i < ends.n; i++) {
        const Halfway *e = &ends.p[i];
        V3 a = AT(l->base, e->a), b = AT(l->base, e->b);
        o.base.p[n + i] = e->n == 2 ? add(mul(add(a, b), 0.375f), mul(add(AT(l->base, e->over[0]), AT(l->base, e->over[1])), 0.125f)) : lerp(a, b, 0.5f);
        o.up.p[n + i] = unit(lerp(AT(l->up, e->a), AT(l->up, e->b), 0.5f));
    }
    return o;
}
static float long_of(const Flatly *l) {
    float s = -0.f;
    for (size_t t = 0; t < l->tris.n; t++) s += len(sub(AT(l->base, l->tris.p[t].v[1]), AT(l->base, l->tris.p[t].v[0])));
    return s / (float)l->tris.n;
}

/// Where a point goes when its number is to grow by so much; false: it stays.
typedef struct { const Lines *lines; bool cord, middle; Floats inner; float inset; } Aside;
static bool aside_of(const Aside *w, const Flatly *l, size_t i, float by, V3 *out) {
    Found f = lines_near(w->lines, AT(l->base, i), AT(l->up, i), 1.f);
    if (!f.is) return false;
    if (w->middle) *out = mul(f.way, f.side * by < 0.f ? -fabsf(by) : fabsf(by));
    // Further in is away from the outline for a panel's inside and toward the line for a cord's.
    else *out = mul(f.way, w->cord || AT(w->inner, i) + w->inset <= 0.f ? -by : by);
    return true;
}
/// Cuts the triangles along the line where `s` is `c`. A point a hair off it goes onto it instead, or there would be slivers. `most_`: only
/// edges both of whose ends are nearer than that; INFINITY for all.
static void split(Mem *m, Flatly *l, Floats *s, Flags *done, float c, float step, float most_, const Aside *aside) {
    for (size_t i = 0; i < s->n; i++) {
        V3 by;
        if (AT(*done, i) || fabsf(s->p[i] - c) > step * 0.16f || !aside_of(aside, l, i, c - s->p[i], &by)) continue;
        l->base.p[i] = add(l->base.p[i], by);
        s->p[i] = c;
        done->p[i] = 1;
    }
    Book made = book_of(m, 256);
    Tris tris = {0};
    for (size_t n = 0; n < l->tris.n; n++) {
        Tri t = l->tris.p[n];
        bool up[3], low[3], any_up = false, any_low = false, far = false;
        for (int k = 0; k < 3; k++) {
            float x = AT(*s, t.v[k]);
            any_up |= up[k] = x > c + 1e-7f; any_low |= low[k] = x < c - 1e-7f; far |= fabsf(x) > most_;
        }
        if (!(any_up && any_low) || far) { PUSH(m, tris, t); continue; }
        uint32_t poly[2][6];
        size_t many[2] = {0};
        for (int k = 0; k < 3; k++) {
            int j = (k + 1) % 3;
            if (!low[k]) SPOT(poly[0], many[0]++) = t.v[k];
            if (!up[k]) SPOT(poly[1], many[1]++) = t.v[k];
            if ((up[k] && low[j]) || (low[k] && up[j])) {
                uint32_t a = low_of(t.v[k], t.v[j]), b = high_of(t.v[k], t.v[j]), *is = book_at(&made, side_key(a, b));
                if (*is == UINT32_MAX) {
                    float x = (c - AT(*s, a)) / (AT(*s, b) - AT(*s, a));
                    *is = (uint32_t)l->base.n;
                    PUSH(m, l->base, lerp(AT(l->base, a), AT(l->base, b), x));
                    PUSH(m, l->up, unit(lerp(AT(l->up, a), AT(l->up, b), x)));
                    PUSH(m, *s, c);
                    PUSH(m, *done, 1);
                }
                SPOT(poly[0], many[0]++) = *is;
                SPOT(poly[1], many[1]++) = *is;
            }
        }
        for (int o = 0; o < 2; o++) for (size_t k = 2; k < many[o]; k++) PUSH(m, tris, (Tri){{poly[o][0], poly[o][k - 1], poly[o][k]}});
    }
    l->tris = tris;
}

/// How high its edge is `s` metres in from its outline.
static float profile(const RPanelRecipe *p, float s) {
    float thick = (float)p->thick, rim = (float)p->rim;
    if (rim > 0.f && s <= rim) {
        float x = withinf(s / rim * 2.f - 1.f, -1.f, 1.f);
        // A cord half sunk: round over the top, its inner foot on the panel.
        float bead = rim * 0.5f * sqrtf(1.f - x * x);
        return x < 0.f ? thick * 0.35f + bead : thick * (0.35f + 0.65f * x) + bead;
    }
    float round_ = mostf(thick * 1.1f, 1e-4f), x = withinf((s - rim) / round_, 0.f, 1.f);
    return rim > 0.f ? thick : thick * (0.3f + 0.7f * sqrtf(1.f - (1.f - x) * (1.f - x)));
}

static uint32_t top_of(Ids r, uint32_t i) { while (AT(r, i) != i) { r.p[i] = AT(r, r.p[i]); i = r.p[i]; } return i; }
typedef struct { uint32_t root; float area; } Region;
LIST(Region, Regions);

typedef struct { const Lines *lines; const Bvh *tree; const Flatly *l; Founds found; Floats skin; } Finding;
static void found_some(void *of, size_t from, size_t to) { Finding *w = of; for (size_t i = from; i < to; i++) AT(w->found, i) = lines_near(w->lines, AT(w->l->base, i), AT(w->l->up, i), 10.f); }
static void skin_some(void *of, size_t from, size_t to) { Finding *w = of; for (size_t i = from; i < to; i++) AT(w->skin, i) = over_of(w->tree, AT(w->l->base, i), AT(w->l->up, i)); }

static float mean_of(const Ids *r, Floats v) { float s = -0.f; for (size_t k = 0; k < r->n; k++) s += AT(v, r->p[k]); return s / (float)(r->n ? r->n : 1); }

/// The numbers of an outline: how far inside of it each point is. Two neighbours with the outline between them are on two sides of it; the
/// rest are together.
static const char *insides(Mem *m, const RPanelRecipe *p, const Flatly *l, const IdsList *round_, Founds found, float step, Floats *s) {
    size_t n = l->base.n, count = p->outline.n;
    Ids root = {0};
    SIZED(m, root, n);
    for (size_t i = 0; i < n; i++) root.p[i] = (uint32_t)i;
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < round_->p[i].n; k++) {
        uint32_t j = round_->p[i].p[k];
        if (j <= i) continue;
        const Found *a = &found.p[i], *b = &AT(found, j);
        if (a->is && b->is && (a->side < 0.f) != (b->side < 0.f) && a->line == b->line && a->far + b->far < 2.6f * mostf(step, len(sub(l->base.p[i], AT(l->base, j))))) continue;
        uint32_t x = top_of(root, (uint32_t)i), y = top_of(root, j);
        root.p[high_of(x, y)] = low_of(x, y);
    }
    Ids of = {0};
    SIZED(m, of, n);
    for (size_t i = 0; i < n; i++) of.p[i] = top_of(root, (uint32_t)i);
    Floats area = {0};
    Flags has = {0}, on = {0};
    ZEROES(m, area, n);
    ZEROES(m, has, n);
    ZEROES(m, on, n * count);
    for (size_t t = 0; t < l->tris.n; t++) {
        Tri3 c = tri_at(l->base, l->tris.p[t]);
        uint32_t r = of.p[l->tris.p[t].v[0]];
        AT(has, r) = 1;
        AT(area, r) += len(side_out(&c));
    }
    for (size_t i = 0; i < n; i++) if (found.p[i].is && found.p[i].far < step * 1.5f && AT(has, of.p[i])) AT(on, of.p[i] * count + found.p[i].line) = 1;
    // Inside is what lies along every one of its lines, and the smaller where two do.
    Regions may = {0};
    for (size_t r = 0; r < n; r++) {
        bool all = has.p[r];
        for (size_t k = 0; k < count; k++) all = all && on.p[r * count + k];
        if (all && area.p[r] > step * step * 4.f) PUSH(m, may, (Region){(uint32_t)r, area.p[r]});
    }
    if (may.n < 2 && count == 1) return "its outline does not close on the body: draw it round one place, on one side of a limb, or give two rings for a band all the way round";
    if (!may.n) return "its outlines do not go round one piece of the body between them";
    Region own = may.p[0];
    for (size_t i = 1; i < may.n; i++) if (rank(may.p[i].area) < rank(own.area)) own = may.p[i];
    SIZED(m, *s, n);
    for (size_t i = 0; i < n; i++) s->p[i] = (!found.p[i].is ? -1.f : of.p[i] == own.root ? found.p[i].far : -found.p[i].far) - (float)p->inset;
    return NULL;
}

bool over_panel(Mem *m, const RPanelRecipe *p, const Mesh *skin, const Mesh *const *worn, size_t many, uint32_t mat, uint32_t trim, unsigned threads, Mesh *out, const char **why) {
    Tris body = dress_tris(m, skin);
    // The outline is on the skin: on the creases of a suit it would wander with them.
    Bvh bare = tree_of(m, skin->at, body, threads);
    LaidSegs segs = {0};
    for (size_t k = 0; k < p->outline.n; k++) if ((*why = crease_laid(m, p->outline.p[k], &bare, k, !p->along.is, &segs))) return false;
    Tri3s all = SAME_OF(m, bare.tris);
    for (size_t w = 0; w < many; w++) { Tris t = dress_tris(m, worn[w]); for (size_t i = 0; i < t.n; i++) PUSH(m, all, tri_at(worn[w]->at, t.p[i])); }
    Bvh tree = bvh_new(m, all, threads);
    if (!segs.n) { *why = "its outline finds nothing to lie on"; return false; }
    // Ways out that look all round are of a line round a limb, with no inside.
    V3 way = v3(0.f, 0.f, 0.f), lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    float goes = 0.f, far = 0.f;
    for (size_t i = 0; i < segs.n; i++) { const LaidSeg *g = &segs.p[i]; float k = len(sub(g->b, g->a)); way = add(way, mul(g->n, k)); goes += k; lo = lower(lo, g->a); hi = upper(hi, g->a); }
    if (!p->along.is && p->outline.n == 1 && len(way) < goes * 0.35f) {
        *why = "its outline goes all the way round a limb: give two rings, f.ring(\"lowerarm_l:.6\") + f.ring(\"lowerarm_l:.9\"), for the band between them";
        return false;
    }
    V3 mid = lerp(lo, hi, 0.5f);
    for (size_t i = 0; i < segs.n; i++) far = mostf(far, len(sub(segs.p[i].a, mid)));
    far = far * (p->along.is ? 1.f : 1.12f) + 0.05f;
    Tri3s sides = {0};
    SIZED(m, sides, segs.n);
    for (size_t i = 0; i < segs.n; i++) sides.p[i] = (Tri3){{segs.p[i].a, segs.p[i].b, segs.p[i].b}};
    Lines lines = {segs, bvh_new(m, sides, threads)};
    // ---- the skin round it, fine enough for its edge
    V3s normal = rig_smooth_normals(m, skin);
    Ids to = {0};
    SIZED(m, to, skin->at.n);
    FILL(to, NO_POINT);
    Flatly l = {0};
    for (size_t t = 0; t < body.n; t++) {
        Tri v = body.p[t];
        bool off = false;
        for (int k = 0; k < 3; k++) off |= len(sub(AT(skin->at, v.v[k]), mid)) > far;
        if (off) continue;
        for (int k = 0; k < 3; k++) {
            uint32_t *is = &AT(to, v.v[k]);
            if (*is == NO_POINT) { *is = (uint32_t)l.base.n; PUSH(m, l.base, skin->at.p[v.v[k]]); PUSH(m, l.up, AT(normal, v.v[k])); }
            v.v[k] = *is;
        }
        PUSH(m, l.tris, v);
    }
    if (!l.tris.n) { *why = "there is no skin inside its outline"; return false; }
    float fine = mostf((float)p->fine, 0.002f), stiff = (float)within(p->stiff, 0., 1.);
    for (int r = 0; r < 3; r++) {
        if (long_of(&l) <= fine * 1.3f) break;
        l = cut_in_four(m, &l);
        if (!p->along.is) continue;
        // Only what is near enough to be of it is worth cutting further.
        float wide_ = (float)p->along.v + long_of(&l) * 2.5f;
        Flags hot = {0};
        SIZED(m, hot, l.base.n);
        for (size_t i = 0; i < hot.n; i++) hot.p[i] = lines_near(&lines, l.base.p[i], l.up.p[i], wide_).is;
        size_t n = 0;
        for (size_t t = 0; t < l.tris.n; t++) { Tri v = l.tris.p[t]; if (AT(hot, v.v[0]) || AT(hot, v.v[1]) || AT(hot, v.v[2])) l.tris.p[n++] = v; }
        l.tris.n = n;
    }
    // The ways out evened: an edge stands off them.
    float step = long_of(&l);
    IdsList round_ = dress_round(m, l.tris, l.base.n);
    V3s next = {0};
    SIZED(m, next, l.up.n);
    for (size_t r = 4 + place(24. * within(p->stiff, 0., 1.)); r--;) {
        for (size_t i = 0; i < next.n; i++) { V3 s = l.up.p[i]; for (size_t k = 0; k < round_.p[i].n; k++) s = add(s, AT(l.up, round_.p[i].p[k])); next.p[i] = unit(s); }
        V3s x = l.up; l.up = next; next = x;
    }
    // ---- how far in each point is
    Finding w = {.lines = &lines, .tree = &tree, .l = &l};
    SIZED(m, w.found, l.base.n);
    share(l.base.n, 256, threads, found_some, &w);
    Floats s = {0};
    float rim = (float)p->rim, inset = (float)p->inset, wide_ = p->along.is ? (float)p->along.v / 2.f : 0.f;
    if (p->along.is) { SIZED(m, s, l.base.n); for (size_t i = 0; i < s.n; i++) s.p[i] = w.found.p[i].is ? wide_ - w.found.p[i].far : -1.f; }
    else if ((*why = insides(m, p, &l, &round_, w.found, step, &s))) return false;
    bool any = false;
    for (size_t i = 0; i < s.n; i++) any |= s.p[i] > rim * 0.5f;
    if (!any) { *why = rig_words(m, "nothing is left of it: its rim is %s m wide and it is %s m in from its outline", solid_real(m, p->rim), solid_real(m, p->inset)); return false; }
    // ---- cut along the lines its edge needs
    float cuts[7] = {0.f};
    size_t cut = 1;
    if (rim > 0.f) { static const float AT_RIM[6] = {0.12f, 0.32f, 0.5f, 0.68f, 0.88f, 1.f}; for (int k = 0; k < 6; k++) cuts[cut++] = AT_RIM[k] * rim; }
    else { float r = (float)p->thick * 1.1f; cuts[cut++] = 0.12f * r; cuts[cut++] = 0.42f * r; cuts[cut++] = r; }
    Aside aside = {.lines = &lines, .cord = p->along.is, .inset = inset};
    Flags done = {0};
    if (p->along.is) {
        // Its middle first, or a cord thinner than a triangle would fall between two points.
        float near = step * 2.2f;
        Floats t = {0};
        SIZED(m, t, s.n);
        for (size_t i = 0; i < t.n; i++) { Found f = lines_near(&lines, l.base.p[i], l.up.p[i], 1.f); t.p[i] = !f.is ? near * 2.f : f.far < near && fabsf(f.side) > 0.5f ? f.far * signf(f.side) : near * 2.f; }
        // Only between two that are on two sides of it.
        ZEROES(m, done, t.n);
        aside.middle = true;
        split(m, &l, &t, &done, 0.f, step, near, &aside);
        aside.middle = false;
        // The line that cuts them goes on past its ends; the cord does not.
        SIZED(m, s, l.base.n);
        for (size_t i = 0; i < s.n; i++) { Found f = lines_near(&lines, l.base.p[i], l.up.p[i], 1.f); s.p[i] = !f.is ? -1.f : t.p[i] == 0.f && f.far < wide_ * 0.4f ? wide_ : wide_ - f.far; }
    }
    ZEROES(m, done, s.n);
    if (p->along.is) for (size_t i = 0; i < s.n; i++) done.p[i] = s.p[i] >= wide_ - 1e-6f;
    for (size_t c = 0; c < cut; c++) {
        if (p->along.is && !(cuts[c] < wide_ - 2e-4f)) continue;
        aside.inner = SAME_OF(m, s);
        split(m, &l, &s, &done, cuts[c], step, INFINITY, &aside);
        if (cuts[c] != 0.f) continue;
        size_t n = 0;
        for (size_t t = 0; t < l.tris.n; t++) { Tri v = l.tris.p[t]; if (AT(s, v.v[0]) > -1e-6f && AT(s, v.v[1]) > -1e-6f && AT(s, v.v[2]) > -1e-6f) l.tris.p[n++] = v; }
        l.tris.n = n;
    }
    // Only what is still used.
    SIZED(m, to, l.base.n);
    FILL(to, NO_POINT);
    Flatly kept = {0};
    Floats in = {0};
    for (size_t t = 0; t < l.tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &l.tris.p[t].v[k], *is = &AT(to, *v);
        if (*is == NO_POINT) { *is = (uint32_t)kept.base.n; PUSH(m, kept.base, l.base.p[*v]); PUSH(m, kept.up, l.up.p[*v]); PUSH(m, in, AT(s, *v)); }
        *v = *is;
    }
    kept.tris = l.tris;
    size_t n = kept.base.n;
    // ---- how high what is under it stands, spanned as something stiff spans it
    w.l = &kept;
    SIZED(m, w.skin, n);
    share(n, 256, threads, skin_some, &w);
    round_ = dress_round(m, kept.tris, n);
    // First the body's own hollows: a navel, a collar bone. Away from its edge the points spread evenly too, or those that were down in one
    // would stay crowded there.
    V3s flat = SAME_OF(m, kept.base), then = {0};
    SIZED(m, then, n);
    for (size_t r = 4 + place((double)(90.f * stiff)); r--;) {
        for (size_t i = 0; i < n; i++) {
            const Ids *by = &round_.p[i];
            V3 sum = v3(0.f, 0.f, 0.f), up = kept.up.p[i];
            for (size_t k = 0; k < by->n; k++) sum = add(sum, AT(flat, by->p[k]));
            V3 d = sub(mul(sum, 1.f / (float)(by->n ? by->n : 1)), flat.p[i]), off = mul(up, dot(d, up));
            float loose = p->along.is ? 0.f : withinf((in.p[i] - rim) / 0.012f, 0.f, 1.f) * stiff;
            then.p[i] = add(flat.p[i], mul(add(off, mul(sub(d, off), loose)), 0.5f));
        }
        V3s x = flat; flat = then; then = x;
    }
    Floats high = {0}, more = {0};
    SIZED(m, high, n);
    SIZED(m, more, n);
    for (size_t i = 0; i < n; i++) high.p[i] = w.skin.p[i] = w.skin.p[i] + dot(sub(kept.base.p[i], flat.p[i]), kept.up.p[i]);
    size_t held = place((double)(6.f + 60.f * stiff));
    for (size_t r = 0; r < held + 5; r++) {
        for (size_t i = 0; i < n; i++) { float x = 0.5f * high.p[i] + 0.5f * mean_of(&round_.p[i], high); more.p[i] = r < held ? mostf(x, w.skin.p[i]) : x; }
        Floats x = high; high = more; more = x;
    }
    V3s pos = {0};
    SIZED(m, pos, n);
    for (size_t i = 0; i < n; i++) pos.p[i] = add(flat.p[i], mul(kept.up.p[i], mostf(high.p[i], w.skin.p[i] - 0.0015f) + (float)p->out + profile(p, in.p[i])));
    // ---- its foot, down into what it lies on
    Tris tris = kept.tris;
    size_t top = tris.n;
    Edges edges = dress_hems(m, tris);
    SIZED(m, to, n);
    FILL(to, NO_POINT);
    for (size_t e = 0; e < edges.n; e++) {
        uint32_t c[2];
        for (int k = 0; k < 2; k++) {
            uint32_t v = edges.p[e].v[k], *is = &AT(to, v);
            if (*is == NO_POINT) { *is = (uint32_t)pos.n; PUSH(m, pos, add(flat.p[v], mul(kept.up.p[v], w.skin.p[v] - 0.0025f))); }
            c[k] = *is;
        }
        uint32_t a = edges.p[e].v[0], b = edges.p[e].v[1];
        PUSH(m, tris, (Tri){{b, a, c[0]}});
        PUSH(m, tris, (Tri){{b, c[0], c[1]}});
    }
    Data mats = {.kind = OF_U32}, none = {.kind = OF_F32};
    mats.u32 = (Ids){0};
    none.f32 = (Floats){0};
    SIZED(m, mats.u32, tris.n);
    ZEROES(m, none.f32, tris.n);
    for (size_t t = 0; t < tris.n; t++) {
        bool edge = rim > 0.f;
        for (int k = 0; edge && t < top && k < 3; k++) edge = AT(in, tris.p[t].v[k]) <= rim + 1e-6f;
        mats.u32.p[t] = edge ? trim : mat;
    }
    *out = mesh_of_tris(m, pos, tris);
    mesh_set(m, out, "mat", BY_FACE, &mats);
    mesh_set(m, out, "wear", BY_FACE, &none);
    mesh_set(m, out, "rand", BY_FACE, &none);
    return true;
}
