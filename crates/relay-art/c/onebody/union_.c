// The parts as they came, and joined: exactly, each triangle knowing which it was. An end that is open and lies within another part is closed first.
#include <stdarg.h>
#include <stdio.h>
#include "mesh/winding.h"
#include "onebody/in.h"
#include "solid/body.h"
#include "solid/layers.h"

Why onebody_why(Mem *mem, const char *how, ...) {
    va_list a, b;
    size_t cap = 0;
    va_start(a, how);
    va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    if (n < 0) give_up("words that cannot be written");
    char *o = mem_grow(mem, NULL, &cap, (size_t)n + 1, 1);
    vsnprintf(o, (size_t)n + 1, how, b);
    va_end(b);
    return o;
}
V3 onebody_shares(V3 p, const Tri3 *t) {
    const V3 a = sub(t->p[1], t->p[0]), b = sub(t->p[2], t->p[0]), c = sub(p, t->p[0]);
    const float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), ca = dot(c, a), cb = dot(c, b), all = aa * bb - ab * ab;
    if (!(all > 0.f)) return v3(1.f, 0.f, 0.f);
    const float u = withinf((bb * ca - ab * cb) / all, 0.f, 1.f), v = withinf((aa * cb - ab * ca) / all, 0.f, 1.f - u);
    return v3(1.f - u - v, u, v);
}
OneRound onebody_round(Mem *mem, size_t points, const Tris *tri) {
    OneRound r = {0};
    const size_t n = tri->n * 3;
    Ids next = {0};
    Keyeds e = {0}, spare = {0};
    SIZED(mem, r.start, points + 1); SIZED(mem, r.corner, n); SIZED(mem, r.twin, n); SIZED(mem, next, points); SIZED(mem, e, n);
    FILL(r.start, 0); FILL(next, 0); FILL(r.twin, NONE);
    for (size_t c = 0; c < n; c++) AT(r.start, (size_t)tri->p[c / 3].v[c % 3] + 1)++;
    for (size_t i = 0; i < points; i++) r.start.p[i + 1] += r.start.p[i];
    for (size_t c = 0; c < n; c++) {
        const uint32_t a = tri->p[c / 3].v[c % 3], b = tri->p[c / 3].v[(c + 1) % 3];
        AT(r.corner, r.start.p[a] + next.p[a]++) = (uint32_t)c;
        e.p[c] = (Keyed){a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a, (uint32_t)c};
    }
    sort_keyed(mem, &e, &spare, 1);
    for (size_t i = 0, j; i < n; i = j) {
        for (j = i + 1; j < n && e.p[j].key == e.p[i].key; j++) ;
        const uint32_t c = e.p[i].v, d = j - i == 2 ? e.p[i + 1].v : c;
        // One there and one back; anything else is no edge between two.
        if (j - i == 2 && tri->p[c / 3].v[c % 3] != tri->p[d / 3].v[d % 3]) { AT(r.twin, c) = d; AT(r.twin, d) = c; }
    }
    LET_GO(mem, e); LET_GO(mem, spare); LET_GO(mem, next);
    return r;
}

static bool one_uv(V2 a, V2 b) { return fabsf(a.c[0] - b.c[0]) < 1e-5f && fabsf(a.c[1] - b.c[1]) < 1e-5f; }
/// Points on one another are one here: what a part's file has apart at the border of its picture lies together. Told by their places to a millionth of a metre.
static Ids points_one(Mem *mem, const Mesh *m) {
    Keyeds k = {0}, spare = {0};
    Ids one = {0};
    SIZED(mem, k, m->at.n); SIZED(mem, one, m->at.n);
    for (size_t i = 0; i < k.n; i++) {
        uint64_t h = 1469598103934665603u;
        for (int c = 0; c < 3; c++) { h ^= (uint64_t)whole(rint((double)m->at.p[i].c[c] * 1e6)); h *= 1099511628211u; h ^= h >> 29; }
        k.p[i] = (Keyed){h, (uint32_t)i};
    }
    sort_keyed(mem, &k, &spare, 1);
    for (size_t i = 0, j; i < k.n; i = j) {
        const uint32_t first = k.p[i].v;
        for (j = i; j < k.n && k.p[j].key == k.p[i].key; j++) one.p[k.p[j].v] = len(sub(AT(m->at, k.p[j].v), AT(m->at, first))) < 4e-6f ? first : k.p[j].v;
    }
    return one;
}
/// Stretches: triangles that lie together in the picture too. One that goes round and meets itself is cut in halves until it does not.
static void labels(Mem *mem, OneFrom *o, const Ids *one) {
    const size_t n = o->tri.n;
    Tris t = {0};
    SIZED(mem, t, n);
    for (size_t f = 0; f < n; f++) for (int k = 0; k < 3; k++) t.p[f].v[k] = AT(*one, o->tri.p[f].v[k]);
    const OneRound r = onebody_round(mem, o->at.n, &t);
    Ids half = {0}, stack = {0};
    SIZED(mem, half, n); FILL(half, 0);
    SIZED(mem, o->label, n);
    const OneAsk *ask = o->ask;
    for (int times = 0; ; times++) {
        FILL(o->label, NONE);
        o->label_part.n = o->label_mat.n = 0;
        bool meets = false;
        for (size_t s = 0; s < n; s++) {
            if (o->label.p[s] != NONE) continue;
            const uint32_t part = AT(o->part, s), is = (uint32_t)o->label_part.n;
            const Layer *mat = mesh_layer(AT(ask->of, part).mesh, "mat");
#define MAT(f) (mat ? AT(mat->data.u32, (f) - AT(o->first, part)) : 0u)
            PUSH(mem, o->label_part, part); PUSH(mem, o->label_mat, MAT(s));
            o->label.p[s] = is;
            stack.n = 0;
            PUSH(mem, stack, (uint32_t)s);
            while (stack.n) {
                const uint32_t f = stack.p[--stack.n];
                for (uint32_t k = 0; k < 3; k++) {
                    const uint32_t c = f * 3 + k, w = AT(r.twin, c);
                    if (w == NONE) continue;
                    const uint32_t g = w / 3;
                    if (o->label.p[g] != NONE || AT(half, g) != AT(half, f) || MAT(g) != MAT(f)) continue;
                    if (o->uv && !(one_uv(AT(o->uvs, c), AT(o->uvs, g * 3 + (w % 3 + 1) % 3)) && one_uv(AT(o->uvs, f * 3 + (k + 1) % 3), AT(o->uvs, w)))) continue;
                    o->label.p[g] = is;
                    PUSH(mem, stack, g);
                }
            }
#undef MAT
        }
        if (!o->uv || times == 6) break;
        // Where an edge has one stretch on both sides and two places in the picture: that stretch is halved along its longer side.
        const size_t many = o->label_part.n;
        Flags cut = {0};
        V2s lo = {0}, hi = {0};
        SIZED(mem, cut, many); FILL(cut, 0);
        SIZED(mem, lo, many); SIZED(mem, hi, many);
        FILL(lo, ((V2){{FLT_MAX, FLT_MAX}})); FILL(hi, ((V2){{-FLT_MAX, -FLT_MAX}}));
        for (size_t c = 0; c < n * 3; c++) {
            const uint32_t l = o->label.p[c / 3], w = r.twin.p[c];
            for (int k = 0; k < 2; k++) { lo.p[l].c[k] = leastf(lo.p[l].c[k], o->uvs.p[c].c[k]); hi.p[l].c[k] = mostf(hi.p[l].c[k], o->uvs.p[c].c[k]); }
            if (w != NONE && o->label.p[w / 3] == l && !(one_uv(o->uvs.p[c], AT(o->uvs, w - w % 3 + (w % 3 + 1) % 3)) && one_uv(AT(o->uvs, c - c % 3 + (c % 3 + 1) % 3), AT(o->uvs, w)))) { cut.p[l] = 1; meets = true; }
        }
        if (!meets) break;
        for (size_t f = 0; f < n; f++) {
            const uint32_t l = o->label.p[f];
            if (!cut.p[l]) continue;
            const int k = times & 1 ? 1 : 0;
            const float mid = (o->uvs.p[f * 3].c[k] + o->uvs.p[f * 3 + 1].c[k] + o->uvs.p[f * 3 + 2].c[k]) / 3.f;
            half.p[f] = half.p[f] * 2 + (mid > (lo.p[l].c[k] + hi.p[l].c[k]) * .5f ? 1u : 0u) + 1u;
        }
    }
    // How the skin looks at each corner.
    V3s way = {0};
    SIZED(mem, way, o->at.n); FILL(way, v3(0.f, 0.f, 0.f));
    for (size_t f = 0; f < n; f++) { const Tri3 x = one_tri(o, f); const V3 w = cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0])); for (int k = 0; k < 3; k++) way.p[t.p[f].v[k]] = add(way.p[t.p[f].v[k]], w); }
    SIZED(mem, o->ways, n * 3);
    for (size_t f = 0; f < n; f++) {
        const Tri3 x = one_tri(o, f);
        const V3 own = unit(cross(sub(x.p[1], x.p[0]), sub(x.p[2], x.p[0])));
        for (size_t k = 0; k < 3; k++) { const V3 w = unit(way.p[t.p[f].v[k]]); o->ways.p[f * 3 + k] = dot(w, own) > .5f ? w : own; }
    }
}
Why onebody_from(Mem *mem, const OneAsk *ask, unsigned threads, OneFrom *o) {
    *o = (OneFrom){.ask = ask, .uv = true};
    Ids one = {0};
    for (size_t i = 0; i < ask->of.n; i++) {
        const Mesh *m = ask->of.p[i].mesh;
        const uint32_t base = (uint32_t)o->at.n;
        const Ids own = points_one(mem, m);
        PUSH(mem, o->first, (uint32_t)o->tri.n); PUSH(mem, o->first_point, base);
        for (size_t v = 0; v < m->at.n; v++) { PUSH(mem, o->at, m->at.p[v]); PUSH(mem, one, AT(own, v) + base); }
        for (size_t f = 0; f < faces_of(m); f++) { Tri t; for (size_t k = 0; k < 3; k++) t.v[k] = AT(m->corners, f * 3 + k) + base; PUSH(mem, o->tri, t); PUSH(mem, o->part, (uint32_t)i); }
        if (!mesh_layer(m, "uv")) o->uv = false;
    }
    PUSH(mem, o->first, (uint32_t)o->tri.n); PUSH(mem, o->first_point, (uint32_t)o->at.n);
    if (o->tri.n >= 1u << 24) return "one skin takes 16 million triangles at most, all parts together";
    if (o->uv) for (size_t i = 0; i < ask->of.n; i++) { const V2s *l = &mesh_layer(ask->of.p[i].mesh, "uv")->data.v2; for (size_t c = 0; c < l->n; c++) PUSH(mem, o->uvs, l->p[c]); }
    labels(mem, o, &one);
    size_t cap = 0, cap2 = 0;
    o->trees = mem_grow(mem, NULL, &cap, ask->of.n, sizeof *o->trees);
    for (size_t i = 0; i < ask->of.n; i++) { Tri3s l = {0}; for (size_t f = o->first.p[i]; f < o->first.p[i + 1]; f++) PUSH(mem, l, one_tri(o, f)); o->trees[i] = bvh_on(mem, l, threads); }
    // Of each stretch its triangles, and a tree.
    const size_t many = o->label_part.n;
    Keyeds k = {0}, spare = {0};
    SIZED(mem, k, o->tri.n);
    for (size_t f = 0; f < k.n; f++) k.p[f] = (Keyed){o->label.p[f], (uint32_t)f};
    sort_keyed(mem, &k, &spare, 1);
    SIZED(mem, o->label_first, many + 1); FILL(o->label_first, 0);
    for (size_t f = 0; f < k.n; f++) { PUSH(mem, o->label_tris, k.p[f].v); AT(o->label_first, k.p[f].key + 1)++; }
    for (size_t i = 0; i < many; i++) o->label_first.p[i + 1] += o->label_first.p[i];
    o->label_trees = mem_grow(mem, NULL, &cap2, many, sizeof *o->label_trees);         // made when first asked for
    return NULL;
}

// ---- joined
/// Rings of edges with a triangle on one side only are closed, where all of the ring lies within another part. The triangles added are none of the maker's.
static Why closed(Mem *mem, const OneFrom *from, size_t i, const Winding *wind, Mesh *m, unsigned threads) {
    const EdgeMap e = edges_of(mem, m, threads);
    Ids next = {0};
    SIZED(mem, next, m->at.n); FILL(next, NONE);
    size_t open = 0;
    for (size_t k = 0; k < e.ends.n; k++) {
        if (edge_kind(&e, m, k) != EDGE_OPEN) continue;
        const uint32_t c = AT(e.corners, AT(e.start, k)), a = AT(m->corners, c), b = AT(m->corners, c % 3 == 2 ? c - 2 : c + 1);
        AT(next, b) = a;        // the lid runs the other way
        open++;
    }
    if (!open) return NULL;
    V3s at = {0};
    Tris t = {0};
    Floats id = {0};
    const Floats *had = f32s(m, "wear");
    if (!had) return onebody_why(mem, "%s has no triangles", from->ask->of.p[i].name);
    for (size_t v = 0; v < m->at.n; v++) PUSH(mem, at, m->at.p[v]);
    for (size_t f = 0; f < faces_of(m); f++) { PUSH(mem, t, ((Tri){{m->corners.p[f * 3], m->corners.p[f * 3 + 1], m->corners.p[f * 3 + 2]}})); PUSH(mem, id, AT(*had, f)); }
    for (size_t v = 0; v < next.n; v++) {
        if (next.p[v] == NONE) continue;
        Ids ring = {0};
        uint32_t x = (uint32_t)v;
        while (x != NONE && ring.n <= open) { PUSH(mem, ring, x); const uint32_t y = AT(next, x); next.p[x] = NONE; x = y; if (x == (uint32_t)v) break; }
        V3 mid = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < ring.n; k++) mid = add(mid, mul(AT(m->at, ring.p[k]), 1.f / (float)ring.n));
        bool within_ = ring.n >= 3 && x == (uint32_t)v;
        for (size_t k = 0; k < ring.n && within_; k++) {
            bool any = false;
            for (size_t j = 0; j < from->ask->of.n && !any; j++) any = j != i && winding_inside(&wind[j], AT(m->at, ring.p[k]));
            within_ = any;
        }
        if (!within_) return onebody_why(mem, "%s is open at [%.3f, %.3f, %.3f], a ring of %zu edges, and no other part covers that: give it an end there, or push it into what it joins", from->ask->of.p[i].name, (double)mid.c[0], (double)mid.c[1], (double)mid.c[2], ring.n);
        const uint32_t middle = (uint32_t)at.n;
        PUSH(mem, at, mid);
        for (size_t k = 0; k < ring.n; k++) { PUSH(mem, t, ((Tri){{ring.p[k], ring.p[(k + 1) % ring.n], middle}})); PUSH(mem, id, (float)(1u << 24)); }
    }
    *m = mesh_of_tris(mem, at, t);
    set_f32(mem, m, "wear", BY_FACE, id);
    return NULL;
}

// An end that reaches through the other's flesh and comes out again in a hollow of it, as a neck's in the throat of a head: nobody means that, and rounded as the joint outside is it
// takes the mouth and the eyes along. It is left out, and the wall it went through is put back. One that comes out into the open (a shoulder's ball, a pin) is the maker's form and stays.
enum { END_RAYS = 24, END_PLACES = 48 };
static const double END_LEAST = .25;                // so much of its part's largest stretch an end may have; more is a limb that goes through
static const float END_HID = .6f;                   // so much of what one sees from it is the other
typedef struct { uint32_t part, other, any; double area; bool many, end; } Stretch;         // other: the one part round it
LIST(Stretch, Stretches);
static uint32_t top_of(Ids *up, uint32_t x) { while (AT(*up, x) != x) { up->p[x] = AT(*up, up->p[x]); x = up->p[x]; } return x; }
/// Triangles side by side of one part: which stretch each is of.
static Ids stretches(Mem *mem, const V3s *at, const Tris *tri, const Ids *part, const OneRound *r, Stretches *out) {
    Ids up = {0}, name = {0}, of = {0};
    SIZED(mem, up, tri->n); SIZED(mem, name, tri->n); SIZED(mem, of, tri->n);
    FILL(name, NONE);
    for (uint32_t t = 0; t < tri->n; t++) up.p[t] = t;
    for (uint32_t c = 0; c < tri->n * 3; c++) { const uint32_t w = AT(r->twin, c); if (w != NONE && AT(*part, c / 3) == AT(*part, w / 3)) { const uint32_t a = top_of(&up, c / 3), b = top_of(&up, w / 3); AT(up, a) = b; } }
    for (uint32_t t = 0; t < tri->n; t++) {
        uint32_t *n = &AT(name, top_of(&up, t));
        if (*n == NONE) { *n = (uint32_t)out->n; PUSH(mem, *out, ((Stretch){AT(*part, t), NONE, t, 0., false, false})); }
        of.p[t] = *n;
        const Tri x = tri->p[t];
        Stretch *s = &AT(*out, *n);
        s->area += .5 * (double)len(cross(sub(AT(*at, x.v[1]), AT(*at, x.v[0])), sub(AT(*at, x.v[2]), AT(*at, x.v[0]))));
        for (uint32_t k = 0; k < 3; k++) {
            const uint32_t w = AT(r->twin, t * 3 + k), q = w == NONE ? NONE : AT(*part, w / 3);
            if (q == s->part) continue;
            s->many |= w == NONE || (s->other != NONE && s->other != q);
            s->other = q;
        }
    }
    return of;
}
/// Whether what one sees from a stretch is nearly all the part it came through.
static bool hollowed(const OneFrom *f, const V3s *at, const Tris *tri, const Ids *of, uint32_t which, uint32_t other) {
    size_t n = 0, step, seen = 0, hid = 0, i = 0;
    for (size_t t = 0; t < tri->n; t++) n += AT(*of, t) == which;
    step = n / END_PLACES + 1;
    for (size_t t = 0; t < tri->n; t++) {
        if (of->p[t] != which || i++ % step) continue;
        const Tri x = tri->p[t];
        const V3 a = AT(*at, x.v[0]), b = AT(*at, x.v[1]), c = AT(*at, x.v[2]), out = unit(cross(sub(b, a), sub(c, a))), p = mul(add(add(a, b), c), 1.f / 3.f);
        for (int k = 0; k < END_RAYS; k++) {
            const float z = 1.f - 2.f * ((float)k + .5f) / (float)END_RAYS, w = 2.3999632f * (float)k, r = sqrtf(1.f - z * z);
            const V3 d = v3(r * cosf(w), r * sinf(w), z);
            if (dot(d, out) < .1f) continue;
            seen++;
            hid += bvh_meets(&f->trees[other], p, d, FLT_MAX);
        }
    }
    return seen && (float)hid > END_HID * (float)seen;
}
/// The point of `of` at p, to a hair, or NONE.
static uint32_t same_point(const V3s *at, const Ids *of, V3 p, float hair) {
    uint32_t best = NONE;
    for (size_t i = 0; i < of->n; i++) { const float d = len(sub(AT(*at, of->p[i]), p)); if (d <= hair) { hair = d; best = of->p[i]; } }
    return best;
}
/// Puts back the wall of `b` that ends of `a` went through: those go. False: it could not be told where, and all is as it was.
static bool put_back(Mem *mem, const OneFrom *from, const Winding *wind, const Mesh *both, uint32_t a, uint32_t b, const Stretches *all, const Ids *of, const OneRound *r, OneWhole *o) {
    Mem own_, *own = &own_;
    mem_open(own);
    const Floats *id = f32s(both, "wear");
    Ids ring = {0}, part = {0}, now = {0}, src = {0};
    Tris wall = {0}, t = {0};
    Flags is = {0};
    SIZED(own, is, o->at.n); FILL(is, 0);
    for (uint32_t c = 0; c < o->tri.n * 3; c++) {
        const Stretch *s = &AT(*all, AT(*of, c / 3));
        if (!s->end || s->part != a || s->other != b || AT(*of, AT(r->twin, c) / 3) == of->p[c / 3]) continue;
        for (uint32_t k = 0; k < 2; k++) { const uint32_t v = o->tri.p[c / 3].v[(c + k) % 3]; if (!AT(is, v)) { is.p[v] = 1; PUSH(own, ring, v); } }
    }
    bool good = id && ring.n && ring.n < 20000;
    Stretches walls = {0};
    Ids which = {0};
    Flags bad = {0};
    float size = 0.f;
    for (size_t i = 0; i < ring.n; i++) size = mostf(size, len(AT(o->at, ring.p[i])));
    if (good) {
        for (size_t f = 0; f < faces_of(both); f++) {
            const uint32_t was = (uint32_t)AT(*id, f);
            PUSH(own, wall, ((Tri){{both->corners.p[f * 3], both->corners.p[f * 3 + 1], both->corners.p[f * 3 + 2]}}));
            PUSH(own, part, was < from->part.n ? from->part.p[was] : NONE - 1);
        }
        const OneRound round_ = onebody_round(own, both->at.n, &wall);
        which = stretches(own, &both->at, &wall, &part, &round_, &walls);
        SIZED(own, bad, walls.n); FILL(bad, 0);
        SIZED(own, now, both->at.n); FILL(now, NONE);
        // A wall whose whole rim is that of the ends is what they broke through.
        for (uint32_t c = 0; c < wall.n * 3; c++) {
            const uint32_t w = which.p[c / 3], q = AT(round_.twin, c);
            if (AT(part, c / 3) != b) { AT(bad, w) = 1; continue; }
            if (q != NONE && which.p[q / 3] == w) continue;
            for (uint32_t k = 0; k < 2 && !bad.p[w]; k++) {
                const uint32_t v = wall.p[c / 3].v[(c + k) % 3];
                if (AT(now, v) == NONE) now.p[v] = same_point(&o->at, &ring, AT(both->at, v), 4e-6f * mostf(size, 1e-6f));
                if (now.p[v] == NONE) bad.p[w] = 1;
            }
        }
        for (size_t f = 0; f < wall.n; f++) {
            if (bad.p[which.p[f]]) continue;
            const V3 p = mul(add(add(AT(both->at, wall.p[f].v[0]), AT(both->at, wall.p[f].v[1])), AT(both->at, wall.p[f].v[2])), 1.f / 3.f);
            for (size_t j = 0; j < from->ask->of.n; j++) if (j != a && j != b && winding_inside(&wind[j], p)) bad.p[which.p[f]] = 1;
        }
        for (size_t i = 0; i < o->tri.n; i++) { const Stretch *s = &all->p[of->p[i]]; if (s->end && s->part == a && s->other == b) continue; PUSH(own, t, o->tri.p[i]); PUSH(own, src, o->from.p[i]); }
        const size_t kept = t.n, points = o->at.n;
        V3s more = {0};
        for (size_t f = 0; f < wall.n; f++) {
            if (bad.p[which.p[f]]) continue;
            Tri x;
            for (int k = 0; k < 3; k++) {
                const uint32_t v = wall.p[f].v[k];
                if (AT(now, v) == NONE) { now.p[v] = (uint32_t)(points + more.n); PUSH(own, more, both->at.p[v]); }
                x.v[k] = now.p[v];
            }
            if (x.v[0] == x.v[1] || x.v[1] == x.v[2] || x.v[2] == x.v[0]) continue;
            PUSH(own, t, x); PUSH(own, src, (uint32_t)AT(*id, f));
        }
        const OneRound shut = onebody_round(own, points + more.n, &t);
        good = t.n > kept;
        for (size_t c = 0; c < shut.twin.n && good; c++) good = shut.twin.p[c] != NONE;
        if (good) {
            for (size_t i = 0; i < more.n; i++) PUSH(mem, o->at, more.p[i]);
            o->tri.n = o->from.n = 0;
            for (size_t i = 0; i < t.n; i++) { PUSH(mem, o->tri, t.p[i]); PUSH(mem, o->from, src.p[i]); }
        }
    }
    mem_close(own);
    return good;
}
static void ends_out(Mem *mem, const OneFrom *from, const Winding *wind, Shop *shop, const Bodies *bodies, OneWhole *o) {
    const size_t n = from->ask->of.n;
    size_t told = 0;
    // Each time round one pair is seen to, and all is told anew: where a wall is back, what was apart behind it may be one again.
    for (bool again = true; again && told < 2 * n;) {
        Mem own_, *own = &own_;
        mem_open(own);
        Ids part = {0};
        Stretches all = {0};
        Reals most_ = {0};
        again = false;
        for (size_t t = 0; t < o->from.n; t++) PUSH(own, part, AT(from->part, o->from.p[t]));
        const OneRound r = onebody_round(own, o->at.n, &o->tri);
        const Ids of = stretches(own, &o->at, &o->tri, &part, &r, &all);
        SIZED(own, most_, n); FILL(most_, 0.);
        for (size_t i = 0; i < all.n; i++) AT(most_, all.p[i].part) = most(AT(most_, all.p[i].part), all.p[i].area);
        uint32_t a = NONE, b = NONE;
        for (uint32_t i = 0; i < all.n; i++) {
            Stretch *s = &all.p[i];
            if (s->other == NONE || s->many || !(s->area < END_LEAST * most_.p[s->part]) || (a != NONE && (s->part != a || s->other != b))) continue;
            bool had = false;
            for (size_t k = 0; k < o->ends.n && !had; k++) had = o->ends.p[k].of[0] == s->part && o->ends.p[k].of[1] == s->other;
            if (had || !hollowed(from, &o->at, &o->tri, &of, i, s->other)) continue;
            a = s->part; b = s->other; s->end = true;
        }
        if (a != NONE) {
            // Told at what stands farthest out.
            OneEnd x = {.of = {a, b}};
            for (size_t t = 0; t < o->tri.n; t++) for (int k = 0; AT(all, of.p[t]).end && k < 3; k++) {
                const V3 p = AT(o->at, o->tri.p[t].v[k]);
                Near near;
                if (bvh_nearest(&from->trees[b], p, FLT_MAX, &near) && near.d > x.far) { x.far = near.d; x.at = p; }
            }
            Mesh both = {0};
            x.left_out = !shop_mesh(shop, own, shop_mix(shop, AT(*bodies, a), AT(*bodies, b), BODY_KEEP), &both) && put_back(mem, from, wind, &both, a, b, &all, &of, &r, o);
            PUSH(mem, o->ends, x);
            told++;
            again = true;
        }
        mem_close(own);
    }
}
Why onebody_joined(Mem *mem, const OneFrom *from, unsigned threads, OneWhole *out) {
    const size_t n = from->ask->of.n;
    size_t cap = 0, cap2 = 0;
    Winding *wind = mem_grow(mem, NULL, &cap, n, sizeof *wind);
    Mesh *parts = mem_grow(mem, NULL, &cap2, n, sizeof *parts);
    for (size_t i = 0; i < n; i++) {
        Mesh m = mesh_bare(mem, from->ask->of.p[i].mesh, NULL);
        Floats id = {0};
        for (size_t f = 0; f < faces_of(&m); f++) PUSH(mem, id, (float)(f + from->first.p[i]));
        (void)mesh_give(mem, &m, "wear", BY_FACE, &(Data){.kind = OF_F32, .f32 = id});
        parts[i] = mesh_weld(mem, &m, 1e-6f, threads);
        wind[i] = winding_new(mem, from->trees[i].tris, threads);
    }
    Shop *shop = shop_open(mem, threads);
    Bodies all = {0};
    Why why = NULL;
    for (size_t i = 0; i < n && !why; i++) {
        Body b;
        if (!(why = closed(mem, from, i, wind, &parts[i], threads)) && !(why = shop_body(shop, &parts[i], false, from->ask->of.p[i].name, &b))) PUSH(mem, all, b);
    }
    Mesh m = {0};
    if (!why) why = shop_mesh(shop, mem, shop_mix_all(shop, all.p, all.n, BODY_JOIN), &m);
    const Floats *id = why ? NULL : f32s(&m, "wear");
    if (!id) { shop_close(shop); return why ? why : "nothing is left of the parts"; }
    out->at = m.at;
    out->tri = (Tris){0};
    out->from = (Ids){0};
    out->ends = (OneEnds){0};
    for (size_t f = 0; f < faces_of(&m); f++) {
        const Tri t = {{m.corners.p[f * 3], m.corners.p[f * 3 + 1], m.corners.p[f * 3 + 2]}};
        uint32_t was = (uint32_t)AT(*id, f);
        if (was >= from->tri.n) {
            // A lid that another part does not quite hide: it goes with what lies nearest.
            Near best = {.d = FLT_MAX}, x;
            const V3 mid = mul(add(add(AT(m.at, t.v[0]), AT(m.at, t.v[1])), AT(m.at, t.v[2])), 1.f / 3.f);
            for (size_t i = 0; i < n; i++) if (bvh_nearest(&from->trees[i], mid, best.d, &x) && x.d < best.d) { best = x; was = from->first.p[i] + x.tri; }
        }
        PUSH(mem, out->tri, t); PUSH(mem, out->from, was);
    }
    ends_out(mem, from, wind, shop, &all, out);
    shop_close(shop);
    return out->tri.n ? NULL : "nothing is left of the parts";
}
