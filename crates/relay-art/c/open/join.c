// One skin again: a changed part drawn back to where it was cut, or a part sewn into skin anywhere.
#include "open/in.h"
#include "graft/work.h"

// ---- put to a figure
void open_added(Mem *m, Figure *f, const OpenSkin *s) {
    const uint32_t first = (uint32_t)f->mesh.at.n; Mesh all = mesh_copy(m, &f->mesh); Morphs morphs = {0};
    mesh_add(m, &all, &s->mesh);
    f->mesh = all;
    f->skin = COPY_OF(m, f->skin);
    for (size_t v = 0; v < s->skin.n; v++) PUSH(m, f->skin, s->skin.p[v]);
    for (size_t i = 0; i < f->morphs.n; i++) PUSH(m, morphs, ((Morph){f->morphs.p[i].name, COPY_OF(m, f->morphs.p[i].moves)}));
    for (size_t i = 0; i < s->morphs.n; i++) {
        size_t k = 0;
        while (k < morphs.n && strcmp(morphs.p[k].name, s->morphs.p[i].name)) k++;
        if (k == morphs.n) PUSH(m, morphs, ((Morph){s->morphs.p[i].name, {0}}));
        for (size_t j = 0; j < s->morphs.p[i].moves.n; j++) { const Move x = s->morphs.p[i].moves.p[j]; PUSH(m, AT(morphs, k).moves, ((Move){x.v + first, x.by})); }
    }
    f->morphs = morphs;
}
// ---- sewn
/// `own`, `on`: the side that asks, and the faces of both; none: how far they stand from one another is all that counts.
typedef struct { const Bvh *tree; const Winding *in; Box3 box; float gap, far; const Bvh *own; const Tri3s *on, *is; } Other;
/// How deep a place lies in what is not its own, metres and `gap` more; far off it is only known to be. Where the two run along one another, no more
/// but less: of two skins a finger apart one stays, or there would be a wide hole.
static float deep(const Other *o, V3 p) {
    Near n; float out = 0.f;
    for (int k = 0; k < 3; k++) out = mostf(out, mostf(o->box.lo.c[k] - p.c[k], p.c[k] - o->box.hi.c[k]));
    if (out > o->far) return -o->far;
    const bool in = winding_inside(o->in, p);
    if (!bvh_nearest(o->tree, p, FLT_MAX, &n)) return -o->far;
    const float d = len(sub(n.at, p)); float gap = o->gap; Near mine;
    if (o->own && d < 2.f * gap && bvh_nearest(o->own, p, FLT_MAX, &mine)) {
        const Tri3 *a = &AT(*o->on, n.tri), *b = &AT(*o->is, mine.tri);
        const float same = withinf((dot(unit(cross(sub(a->p[1], a->p[0]), sub(a->p[2], a->p[0]))), unit(cross(sub(b->p[1], b->p[0]), sub(b->p[2], b->p[0])))) - 0.55f) / 0.35f, 0.f, 1.f);
        gap *= 1.f - 2.f * same * same * (3.f - 2.f * same);
    }
    return in ? d + gap : gap - d;
}
typedef struct { const Mesh *g; const Flags *in; const Other *o[2]; Floats by; const Ids *side; } Deeps;
static void deep_some(void *of, size_t from, size_t to) { Deeps *w = of; for (size_t v = from; v < to; v++) { const uint32_t s = AT(*w->side, v); if (s < 2) AT(w->by, v) = deep(w->o[s], AT(w->g->at, v)); } }
static float ask(void *of, const Point *p) { return deep(of, p->at); }
static V3 place_of(const Soup *s, uint32_t v) { return AT(s->p, v).at; }
/// Two rings that run beside one another joined by triangles, going on along the one or the other by the shorter way across.
static void band(Mem *m, const Soup *s, Ids a, Ids b, Tris *out) {
    size_t i0 = 0, k0 = 0; float far = FLT_MAX;
    for (size_t i = 0; i < a.n; i++) for (size_t k = 0; k < b.n; k++) { const float d = len(sub(place_of(s, a.p[i]), place_of(s, b.p[k]))); if (d < far) { far = d; i0 = i; k0 = k; } }
    for (size_t i = 0, k = 0; i < a.n || k < b.n;) {
        const uint32_t p = AT(a, (i0 + i) % a.n), q = AT(b, (k0 + k) % b.n), p2 = AT(a, (i0 + i + 1) % a.n), q2 = AT(b, (k0 + k + 1) % b.n);
        const float da = len(sub(place_of(s, p2), place_of(s, q))), db = len(sub(place_of(s, q2), place_of(s, p)));
        // Neither may run away from the other.
        const float la = (float)i / (float)a.n, lb = (float)k / (float)b.n; const bool on_a = k >= b.n || (i < a.n && (la < lb - 0.2f || (lb >= la - 0.2f && da <= db)));
        if (on_a) { PUSH(m, *out, ((Tri){{p2, p, q}})); i++; } else { PUSH(m, *out, ((Tri){{p, q, q2}})); k++; }
    }
}
/// The skin's triangle at the edge from `a` to `b`, in either way.
static size_t beside(const Keyeds *edges, uint32_t a, uint32_t b) {
    const uint64_t key = (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a); size_t lo = 0, hi = edges->n;
    while (lo < hi) { const size_t mid = (lo + hi) / 2; if (edges->p[mid].key < key) lo = mid + 1; else hi = mid; }
    return lo < edges->n && edges->p[lo].key == key ? edges->p[lo].v : SIZE_MAX;
}
/// A new triangle with an edge on a skin that is there: of its stuff, and its picture goes on over the edge as if the two lay flat. False: it has none.
static bool going_on(const Soup *s, const Tri *t, const Keyeds *edges, Bit *out) {
    Bit o = {.c = {{.v = t->v[0]}, {.v = t->v[1]}, {.v = t->v[2]}}};
    for (int k = 0; k < 3; k++) {
        const uint32_t a = t->v[k], b = t->v[(k + 1) % 3], c = t->v[(k + 2) % 3]; const size_t is = beside(edges, a, b); int ka = -1, kb = -1;
        if (is == SIZE_MAX) continue;
        const Bit *x = &AT(s->t, is);
        for (int j = 0; j < 3; j++) { if (x->c[j].v == a) ka = j; if (x->c[j].v == b) kb = j; }
        if (ka < 0 || kb < 0) continue;
        const Corner *p = &x->c[ka], *q = &x->c[kb], *r = &x->c[3 - ka - kb]; const V3 A = place_of(s, a), B = place_of(s, b), C = place_of(s, c), R = place_of(s, r->v), e = sub(B, A); const float ee = dot(e, e);
        if (!(ee > 0.f)) continue;
        const float along = dot(sub(C, A), e) / ee, up = len(sub(sub(C, A), mul(e, along))), along_r = dot(sub(R, A), e) / ee, up_r = len(sub(sub(R, A), mul(e, along_r)));
        // Across the edge: the third corner's way, turned about. Not far: beyond its own piece the picture has something else.
        const float over = up_r > 1e-9f ? leastf(up / up_r, 1.5f) : 0.f, on = withinf(along, -0.5f, 1.5f); Corner n = {.v = c, .color = p->color};
        for (int j = 0; j < 2; j++) { const float u = q->uv.c[j] - p->uv.c[j]; n.uv.c[j] = p->uv.c[j] + u * on - (r->uv.c[j] - p->uv.c[j] - u * along_r) * over; }
        o.c[k] = (Corner){a, p->uv, p->color}; o.c[(k + 1) % 3] = (Corner){b, q->uv, q->color}; o.c[(k + 2) % 3] = n;
        o.mat = x->mat; o.part = x->part;
        *out = o;
        return true;
    }
    *out = o;
    return false;
}
typedef struct { const V3s *line; float reach, edge; } Beside;
static float finest(void *of, V3 p) { const Beside *r = of; V3 at; const float d = open_ring_far(r->line, p, &at); return d < r->reach ? r->edge : FLT_MAX; }
static bool nearby(void *of, V3 p) { const Beside *r = of; V3 at; return open_ring_far(r->line, p, &at) < r->reach; }
/// The crease between two skins made round: points near the line go to between those beside them, the nearer the more; those at an open edge stay.
static void faired(Mem *own, Soup *s, const V3s *line, float reach) {
    Floats much = {0}; Keyeds edges = {0}, spare = {0}; V3s to = {0}; Ids many = {0};
    SIZED(own, much, s->p.n); SIZED(own, to, s->p.n); SIZED(own, many, s->p.n);
    for (size_t v = 0; v < s->p.n; v++) { V3 at; const float x = open_ring_far(line, s->p.p[v].at, &at) / reach; much.p[v] = x < 1.f ? 1.f - x * x * (3.f - 2.f * x) : 0.f; }
    for (size_t t = 0; t < s->t.n; t++) for (int k = 0; k < 3; k++) { const uint32_t a = s->t.p[t].c[k].v, b = s->t.p[t].c[(k + 1) % 3].v; PUSH(own, edges, ((Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), 0})); }
    sort_keyed(own, &edges, &spare, s->threads);
    size_t n = 0;
    for (size_t i = 0, to_; i < edges.n; i = to_) {
        for (to_ = i; to_ < edges.n && edges.p[to_].key == edges.p[i].key;) to_++;
        const uint32_t a = (uint32_t)(edges.p[i].key >> 32), b = (uint32_t)edges.p[i].key;
        if (to_ - i != 2) { AT(much, a) = 0.f; AT(much, b) = 0.f; }
        edges.p[n++] = edges.p[i];
    }
    edges.n = n;
    for (int round = 0; round < 24; round++) {
        FILL(to, v3(0.f, 0.f, 0.f)); FILL(many, 0);
        for (size_t i = 0; i < edges.n; i++) { const uint32_t a = (uint32_t)(edges.p[i].key >> 32), b = (uint32_t)edges.p[i].key; AT(to, a) = add(AT(to, a), AT(s->p, b).at); AT(to, b) = add(AT(to, b), AT(s->p, a).at); many.p[a]++; many.p[b]++; }
        for (size_t v = 0; v < s->p.n; v++) if (much.p[v] > 0.f && many.p[v]) s->p.p[v].at = lerp(s->p.p[v].at, mul(to.p[v], 1.f / (float)many.p[v]), 0.5f * much.p[v]);
    }
    for (size_t v = 0; v < s->p.n; v++) if (much.p[v] > 0.f) AT(s->touched, v) = 1;
}
static float edge_mean(const Soup *s) { double sum = 0.; size_t n = 0; for (size_t t = 0; t < s->t.n; t++) for (int k = 0; k < 3; k++) { sum += (double)len(sub(place_of(s, s->t.p[t].c[k].v), place_of(s, s->t.p[t].c[(k + 1) % 3].v))); n++; } return n ? (float)(sum / (double)n) : 0.f; }
/// Every layer by face again as the face had it that each now is of, and none that was not there.
static void as_was(Mem *m, Mesh *now, const Mesh *was, const char *by) {
    const Ids of = *open_ids(now, by, BY_FACE); Layers l = {0};
    for (size_t i = 0; i < now->layers.n; i++) { const Layer *x = &now->layers.p[i], *y = mesh_layer(was, x->name); if (y && x->by != BY_FACE) PUSH(m, l, *x); }
    for (size_t i = 0; i < was->layers.n; i++) if (was->layers.p[i].by == BY_FACE) PUSH(m, l, ((Layer){was->layers.p[i].name, BY_FACE, data_pick(m, &was->layers.p[i].data, of)}));
    now->layers = l;
}
/// Faces put to a skin, each with the picture of what is beside it.
static void laid_on(Mem *own, Soup *s, const Tris *bands, const Keyeds *edges, unsigned threads) {
    Keyeds spare = {0};
    // First those with an edge on skin that is there, then those beside them, for a wide place has faces that touch no skin.
    Flags laid = {0}; Keyeds beside_ = *edges;
    SIZED(own, laid, bands->n);
    FILL(laid, 0);
    for (size_t left = bands->n, was_ = left + 1; left;) {
        const bool last = left == was_; Keyeds now = {0};
        was_ = left;
        for (size_t i = 0; i < bands->n; i++) {
            Bit b;
            if (laid.p[i] || (!going_on(s, &bands->p[i], &beside_, &b) && !last)) continue;
            laid.p[i] = 1; left--;
            for (int k = 0; k < 3; k++) AT(s->touched, bands->p[i].v[k]) = 1;
            if (b.c[0].v == b.c[1].v || b.c[1].v == b.c[2].v || b.c[2].v == b.c[0].v) continue;
            for (int k = 0; k < 3; k++) { const uint32_t x = b.c[k].v, y = b.c[(k + 1) % 3].v; PUSH(own, now, ((Keyed){(uint64_t)(x < y ? x : y) << 32 | (x < y ? y : x), (uint32_t)s->t.n})); }
            PUSH(own, s->t, b);
        }
        sort_keyed(own, &now, &spare, threads);
        beside_ = now;
    }
}
static Keyeds keyed_of(Mem *own, const Soup *s, unsigned threads) {
    Keyeds edges = {0}, spare = {0};
    for (size_t t = 0; t < s->t.n; t++) for (int k = 0; k < 3; k++) { const uint32_t a = s->t.p[t].c[k].v, b = s->t.p[t].c[(k + 1) % 3].v; PUSH(own, edges, ((Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)t})); }
    sort_keyed(own, &edges, &spare, threads);
    return edges;
}
/// A hole closed: `is` goes round it with the skin on its left, its points `to` further on in the soup.
static void filled(Mem *own, const Soup *s, const Ids *is, uint32_t to, Tris *bands, V3s *line) {
    V3s about = {0}; Tris cut = {0};
    for (size_t i = is->n; i--;) PUSH(own, about, place_of(s, is->p[i] + to));
    if (open_filled(own, &about, &cut)) for (size_t i = 0; i < cut.n; i++) { uint32_t v[3]; for (int k = 0; k < 3; k++) v[k] = AT(*is, is->n - 1 - cut.p[i].v[k]) + to; PUSH(own, *bands, ((Tri){{v[0], v[1], v[2]}})); }
    else for (size_t i = 1; i + 1 < is->n; i++) PUSH(own, *bands, ((Tri){{is->p[i + 1] + to, is->p[i] + to, is->p[0] + to}}));
    // It is made as fine and as fair as the seam is.
    for (size_t i = 0; i < about.n; i++) PUSH(own, *line, about.p[i]);
}
static IdsList open_ends(Mem *own, const Soup *s, const V3s *line, float far);
/// The open edges of both as they were, each as a face with no width: the rims of eyes, a mouth, a neck. They stay open.
static void rims_of(Mem *own, const Soup *s, Tri3s *out) {
    const Keyeds all = keyed_of(own, s, s->threads);
    for (size_t i = 0, to; i < all.n; i = to) {
        for (to = i; to < all.n && all.p[to].key == all.p[i].key;) to++;
        const V3 a = place_of(s, (uint32_t)(all.p[i].key >> 32)), b = place_of(s, (uint32_t)all.p[i].key);
        if (to - i == 1) PUSH(own, *out, ((Tri3){{a, b, b}}));
    }
}
/// Where the two cross at a hair's breadth a face or two may be gone still, and where two rings touch there may be a gap between them.
static void crumbs_filled(Mem *own, Soup *s, V3s *line, const Bvh *rims, float reach, unsigned threads) {
    const IdsList ends = open_ends(own, s, line, 3.f * reach); const Keyeds now = keyed_of(own, s, threads); Tris more = {0};
    for (size_t r = 0; r < ends.n; r++) {
        const Ids *is = &ends.p[r]; float round_ = 0.f; size_t had = 0;
        for (size_t i = 0; i < is->n; i++) {
            const V3 a = place_of(s, is->p[i]), b = place_of(s, is->p[(i + 1) % is->n]); Near h;
            round_ += len(sub(a, b));
            had += rims->tris.n && bvh_nearest(rims, mul(add(a, b), 0.5f), 3e-4f, &h);
        }
        if ((is->n <= 16 && round_ < 2.f * reach) || (had * 2 < is->n && round_ < 10.f * reach)) filled(own, s, is, 0, &more, line);
    }
    laid_on(own, s, &more, &now, threads);
}
/// Both sides in one, the rings that lie nearest joined, the crease made round, and all back in the figure.
static OpenWhy together(Mem *m, Mem *own, Figure *f, Figure *rest, const Mesh *was, Soup sew[2], const IdsList rings[2], float reach, float gap, const Bvh *rims, unsigned threads) {
    const bool fill = rims != NULL;
    Soup *s = &sew[0]; Tris bands = {0}; V3s line = {0}; Flags used = {0}; const uint32_t first = (uint32_t)s->p.n;
    s->m = own;
    for (size_t v = 0; v < sew[1].p.n; v++) { PUSH(own, s->p, sew[1].p.p[v]); PUSH(own, s->touched, sew[1].touched.p[v]); }
    for (size_t t = 0; t < sew[1].t.n; t++) { Bit b = sew[1].t.p[t]; for (int k = 0; k < 3; k++) b.c[k].v += first; PUSH(own, s->t, b); }
    const Keyeds edges = keyed_of(own, s, threads);
    Flags met = {0};
    SIZED(own, used, rings[0].n); SIZED(own, met, rings[1].n);
    FILL(used, 0); FILL(met, 0);
    for (size_t r = 0; r < rings[1].n; r++) {
        Ids b = {0}; V3s pb = {0}; float far = FLT_MAX; size_t best = SIZE_MAX; const Ids *is = &rings[1].p[r];
        // The longest is the way round; what is far shorter is a place where the one comes out through the other.
        const bool small = r && is->n * 4 < rings[1].p[0].n;
        for (size_t i = is->n; i--;) { PUSH(own, b, is->p[i] + first); PUSH(own, pb, place_of(s, is->p[i] + first)); }
        for (size_t q = 0; q < rings[0].n; q++) {
            V3s pa = {0}; float apart = 0.f; V3 at;
            if (used.p[q]) continue;
            for (size_t i = 0; i < rings[0].p[q].n; i++) PUSH(own, pa, place_of(s, rings[0].p[q].p[i]));
            for (size_t i = 0; i < pb.n; i++) apart += open_ring_far(&pa, pb.p[i], &at) / (float)pb.n;
            for (size_t i = 0; i < pa.n; i++) apart += open_ring_far(&pb, pa.p[i], &at) / (float)pa.n;
            if (apart < far) { far = apart; best = q; }
        }
        if (best == SIZE_MAX || far > (small || !fill ? 3.f : 8.f) * reach) continue;
        used.p[best] = met.p[r] = 1;
        band(own, s, rings[0].p[best], b, &bands);
        for (size_t i = 0; i < pb.n; i++) PUSH(own, line, pb.p[i]);
        for (size_t i = 0; i < rings[0].p[best].n; i++) PUSH(own, line, place_of(s, rings[0].p[best].p[i]));
    }
    // A crumb of either that hangs on nothing and only looks through the other goes.
    Ids hangs_ = {0}; Flags crumb = {0};
    SIZED(own, hangs_, s->p.n); SIZED(own, crumb, s->p.n);
    FILL(crumb, 0);
    for (size_t v = 0; v < hangs_.n; v++) hangs_.p[v] = (uint32_t)v;
    #define ROOT(v) ({ uint32_t r_ = (v); while (AT(hangs_, r_) != r_) { hangs_.p[r_] = AT(hangs_, hangs_.p[r_]); r_ = hangs_.p[r_]; } r_; })
    for (size_t t = 0; t < s->t.n; t++) for (int k = 1; k < 3; k++) { const uint32_t a = ROOT(s->t.p[t].c[0].v), b = ROOT(s->t.p[t].c[k].v); hangs_.p[a > b ? a : b] = a < b ? a : b; }
    for (int side = 0; side < 2 && fill && bands.n; side++) {
        const uint32_t to = side ? first : 0;
        for (size_t r = 0; r < rings[side].n; r++) {
            bool lone = !(side ? AT(met, r) : AT(used, r)); const uint32_t is = ROOT(rings[side].p[r].p[0] + to);
            for (size_t q = 0; lone && q < rings[side].n; q++) lone = !(side ? met.p[q] : used.p[q]) || ROOT(rings[side].p[q].p[0] + to) != is;
            size_t many = 0;
            for (size_t t = 0; lone && t < s->t.n; t++) many += ROOT(s->t.p[t].c[0].v) == is;
            if (lone && many * 20 < s->t.n) AT(crumb, is) = 1;
        }
    }
    // One without the other is a hole and is closed.
    for (int side = 0; side < 2 && fill && bands.n; side++) for (size_t r = 0; r < rings[side].n; r++) {
        const Ids *is = &rings[side].p[r]; const uint32_t to = side ? first : 0;
        if ((side ? AT(met, r) : AT(used, r)) || crumb.p[ROOT(is->p[0] + to)]) continue;
        filled(own, s, is, to, &bands, &line);
    }
    if (!bands.n) return "its end does not meet the skin all round";
    laid_on(own, s, &bands, &edges, threads);
    size_t whole_ = 0;
    for (size_t t = 0; t < s->t.n; t++) { const Bit b = s->t.p[t]; if (b.c[0].v >= hangs_.n || !crumb.p[ROOT(b.c[0].v)]) s->t.p[whole_++] = b; }
    s->t.n = whole_;
    #undef ROOT
    if (fill) crumbs_filled(own, s, &line, rims, reach, threads);
    Beside finer = {&line, 1.5f * reach, mostf(1.1f * edge_mean(s), 0.35f * gap)}, flip = {&line, 2.f * reach, 0.f};
    soup_finer(s, (SizeAsk){&finer, finest});
    soup_flip(s, (NearAt){&flip, nearby});
    faired(own, s, &line, 2.2f * reach);
    if (fill) crumbs_filled(own, s, &line, rims, reach, threads);
    soup_onto(s, rest, false);
    as_was(own, &rest->mesh, was, "part");
    *f = *rest;
    f->mesh = mesh_copy(m, &rest->mesh);
    f->skin = COPY_OF(m, rest->skin);
    f->morphs = (Morphs){0};
    for (size_t i = 0; i < rest->morphs.n; i++) PUSH(m, f->morphs, ((Morph){rest->morphs.p[i].name, COPY_OF(m, rest->morphs.p[i].moves)}));
    return NULL;
}
/// A head and the body it was grown apart from end in one line, each with points of its own: they are one here, so that a cut goes over it and what is moved stays together.
static void welded(Mem *own, Soup *s) {
    // To within a twentieth of a millimetre: by two grids, half a step apart, so that no two that near fall to either side of a line in both.
    Ids one = {0};
    for (size_t v = 0; v < s->p.n; v++) PUSH(own, one, (uint32_t)v);
    for (int grid = 0; grid < 2; grid++) {
        V3s places = {0};
        for (size_t v = 0; v < s->p.n; v++) { V3 p = place_of(s, (uint32_t)v); for (int k = 0; k < 3; k++) p.c[k] = floorf(p.c[k] * 1e4f + 0.25f + 0.5f * (float)grid); PUSH(own, places, p); }
        const Ids same = open_same(own, places);
        for (size_t v = 0; v < same.n; v++) { uint32_t a = (uint32_t)v, b = same.p[v]; while (AT(one, a) != a) a = one.p[a]; while (AT(one, b) != b) b = one.p[b]; one.p[a > b ? a : b] = a < b ? a : b; }
    }
    for (size_t t = 0; t < s->t.n; t++) {
        uint32_t v[3];
        for (int k = 0; k < 3; k++) { v[k] = s->t.p[t].c[k].v; while (AT(one, v[k]) != v[k]) v[k] = one.p[v[k]]; }
        if (v[0] != v[1] && v[1] != v[2] && v[2] != v[0]) for (int k = 0; k < 3; k++) s->t.p[t].c[k].v = v[k];
    }
}
/// Each side of a figure where `near` says, out of it: its faces known by their number in the "part" layer. What is left stays in `rest`.
static void apart(Mem *own, const Figure *f, const Flags near[2], unsigned threads, Figure *rest, Soup sew[2]) {
    Data d = {.kind = OF_U32}; Flags left = {0};
    *rest = *f;
    rest->mesh.layers = COPY_OF(own, f->mesh.layers);
    d.u32 = (Ids){0};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) PUSH(own, d.u32, (uint32_t)t);
    open_layer(own, &rest->mesh, "part", BY_FACE, d);
    sew[0] = soup_of(own, rest, near[0], threads);
    const Ids *now = open_ids(&rest->mesh, "part", BY_FACE);
    for (size_t t = 0; now && t < now->n; t++) PUSH(own, left, AT(near[1], now->p[t]));
    sew[1] = soup_of(own, rest, left, threads);
    for (int s = 0; s < 2; s++) welded(own, &sew[s]);
}
OpenWhy open_sewn(Mem *m, Figure *f, const char *layer, float reach, unsigned threads) {
    Mem own; const Ids in = *open_ids(&f->mesh, layer, BY_FACE); const Mesh was = f->mesh; const size_t tris = faces_of(&was); Ids side = {0}; Flags near[2] = {{0}}; Tri3s of[2] = {{0}}; Bvh tree[2]; Winding wind[2]; Other other[2]; OpenWhy why = NULL;
    mem_open(&own);
    SIZED(&own, side, was.at.n);
    FILL(side, 2);
    for (size_t t = 0; t < tris; t++) { const int s = AT(in, t) != 0; PUSH(&own, of[s], open_tri(&was, t)); for (size_t k = 0; k < 3; k++) AT(side, AT(was.corners, t * 3 + k)) = (uint32_t)s; }
    if (!of[0].n || !of[1].n) { mem_close(&own); return "there is nothing for it to be sewn to"; }
    // What lies in the other goes: `other[s]` is what side `s` is asked against.
    for (int s = 0; s < 2; s++) { tree[s] = bvh_new(&own, of[s], threads); wind[s] = winding_new(&own, COPY_OF(&own, of[s]), threads); }
    const float gap = 0.45f * reach;
    for (int s = 0; s < 2; s++) other[s] = (Other){&tree[!s], &wind[!s], bvh_box(&tree[!s]), gap, 6.f * reach, s ? NULL : &tree[s], &of[!s], &of[s]};
    Deeps w = {.g = &was, .o = {&other[0], &other[1]}, .side = &side};
    SIZED(&own, w.by, was.at.n);
    FILL(w.by, -FLT_MAX);
    share(was.at.n, 1024, threads, deep_some, &w);
    for (int s = 0; s < 2; s++) { SIZED(&own, near[s], tris); FILL(near[s], 0); }
    bool touches = false;
    for (size_t t = 0; t < tris; t++) { const int s = in.p[t] != 0; for (size_t k = 0; k < 3; k++) { const float d = AT(w.by, was.corners.p[t * 3 + k]); near[s].p[t] |= d > gap - 4.f * reach; touches |= d > gap; } }
    if (!touches) { mem_close(&own); return "its end stands off the skin"; }
    Soup sew[2]; IdsList rings[2]; Figure rest;
    apart(&own, f, near, threads, &rest, sew);
    Tri3s open_ = {0};
    for (int s = 0; s < 2; s++) rims_of(&own, &sew[s], &open_);
    const Bvh rims = bvh_new(&own, open_, threads);
    for (int s = 0; s < 2; s++) rings[s] = soup_carve(&sew[s], (InsideAsk){&other[s], ask});
    if (!rings[0].n || !rings[1].n) why = !rings[1].n ? "all of it or none of it lies in the skin" : "its end does not go through the skin";
    if (!why) why = together(m, &own, f, &rest, &was, sew, rings, reach, 0.45f * reach, &rims, threads);
    mem_close(&own);
    return why;
}
/// The open edges of a soup that lie within `far` of a line, as rings: the skin on their left.
static IdsList open_ends(Mem *own, const Soup *s, const V3s *line, float far) {
    Keyeds all = {0}, spare = {0}; Edges next = {0}; IdsList out = {0}; Flags gone = {0};
    for (size_t t = 0; t < s->t.n; t++) for (int k = 0; k < 3; k++) { const uint32_t a = s->t.p[t].c[k].v, b = s->t.p[t].c[(k + 1) % 3].v; PUSH(own, all, ((Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), a > b})); }
    sort_keyed(own, &all, &spare, s->threads);
    for (size_t i = 0, to; i < all.n; i = to) {
        int ways = 0;                                         // three faces at one edge are two and an open one
        for (to = i; to < all.n && all.p[to].key == all.p[i].key; to++) ways += all.p[to].v ? 1 : -1;
        const uint32_t lo = (uint32_t)(all.p[i].key >> 32), hi = (uint32_t)all.p[i].key; V3 at;
        if (abs(ways) == 1 && open_ring_far(line, place_of(s, lo), &at) < far && open_ring_far(line, place_of(s, hi), &at) < far) PUSH(own, next, ways > 0 ? ((Edge){{hi, lo}}) : ((Edge){{lo, hi}}));
    }
    SIZED(own, gone, next.n);
    FILL(gone, 0);
    for (size_t first = 0; first < next.n; first++) {
        Ids r = {0}; const uint32_t from = next.p[first].v[0]; uint32_t at = from; bool closed = false;
        if (gone.p[first]) continue;
        PUSH(own, r, from);
        for (bool more = true; more && !closed;) {
            more = false;
            for (size_t i = 0; i < next.n && !more; i++) if (!gone.p[i] && next.p[i].v[0] == at) { gone.p[i] = 1; at = next.p[i].v[1]; more = true; }
            closed = at == from;
            if (more && !closed) PUSH(own, r, at);
        }
        if (!closed || r.n < 3) continue;
        PUSH(own, out, r);
        for (size_t i = out.n - 1; i && out.p[i - 1].n < r.n; i--) { out.p[i] = out.p[i - 1]; out.p[i - 1] = r; }
    }
    return out;
}
OpenWhy open_bridged(Mem *m, Figure *f, const char *layer, const V3s *lines, size_t many, unsigned threads) {
    for (size_t i = 0; i < many; i++) {
        Mem own; const Ids in = *open_ids(&f->mesh, layer, BY_FACE); const Mesh was = f->mesh; const float wide_ = open_ring_wide(&lines[i]), far = 0.35f * wide_; Flags near[2] = {{0}}, side = {0}; Soup sew[2]; IdsList rings[2]; Figure rest; OpenWhy why = NULL;
        mem_open(&own);
        for (int s = 0; s < 2; s++) { SIZED(&own, near[s], faces_of(&was)); FILL(near[s], 0); }
        SIZED(&own, side, was.at.n);
        for (size_t v = 0; v < was.at.n; v++) { V3 at; side.p[v] = open_ring_far(&lines[i], was.at.p[v], &at) < 2.f * far; }
        for (size_t t = 0; t < faces_of(&was); t++) for (size_t k = 0; k < 3; k++) near[AT(in, t) != 0].p[t] |= AT(side, was.corners.p[t * 3 + k]);
        apart(&own, f, near, threads, &rest, sew);
        for (int s = 0; s < 2; s++) rings[s] = open_ends(&own, &sew[s], &lines[i], far);
        // Ends that lie in the same places are joined as they are.
        bool same = rings[0].n > 0 && rings[1].n > 0;
        for (size_t k = 0; same && k < rings[1].p[0].n; k++) {
            const V3 p = place_of(&sew[1], rings[1].p[0].p[k]); bool there = false;
            for (size_t j = 0; j < rings[0].p[0].n && !there; j++) { const V3 q = place_of(&sew[0], rings[0].p[0].p[j]); there = p.c[0] == q.c[0] && p.c[1] == q.c[1] && p.c[2] == q.c[2]; }
            same = there;
        }
        if (rings[0].n && rings[1].n && !same) why = together(m, &own, f, &rest, &was, sew, rings, 0.25f * wide_, 0.12f * wide_, NULL, threads);
        mem_close(&own);
        if (why) return why;
    }
    return NULL;
}
