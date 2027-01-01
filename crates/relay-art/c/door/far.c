// Sparser versions for far away. What thins a mesh knows only triangles: of a body in fur it takes the skin, for a strip of two triangles cannot get simpler,
// and eats holes in it. So a mesh is first told apart: what is a body (skin, eyes, a pot), the strips and cards on it, and the ground of a coat, a sheet under
// its strips that has a scrap of picture for each triangle. Each gets its share by how many triangles it has and how much there is of it; a body is thinned and
// looked at whether it is still closed, of strips whole ones go and the others are wider, and a ground is laid on its picture anew. Bones or none, it is the same.
#include "door/door.h"
#include "mesh/bvh.h"
#include "solid/in.h"
#include <float.h>
#include <stdlib.h>

enum { STRIP_TRIS = 200, STRIPS = 24, STAY = 8 };       // a strip has no more triangles, there are no fewer of them, and so many always stay
#define WIDER 4.f                                       /* times as wide as it was a strip may get, */
#define LARGER 1.8f                                     /* and as large a leaf that is about as wide as long */
#define NONE UINT32_MAX
static const char PART[] = "far part", GROUND_WAY[] = "far way";

typedef enum { A_BODY, A_STRIP, A_GROUND } Is;
typedef struct { size_t tris, open; double area; V3 lo, hi; uint32_t mat; bool mixed, scraps; Is is; } Piece;
LIST(Piece, Pieces);
typedef struct { Is is; uint32_t mat; size_t tris, aim; double area; } Group;
LIST(Group, Groups);
/// What a mesh is made of. part: of each triangle its piece; first, faces: the triangles of each piece.
typedef struct { const Mesh *of; Ids part, first, faces; Pieces all; Groups groups; float large; unsigned threads; } Parts;
/// A sparser version, and of each of its points the triangle of the near one it is on and how much of each corner.
typedef struct { Mesh mesh; Ids face; V3s share; } Sparse;

static Tri3 tri_of(const Mesh *t, size_t f) { return (Tri3){{AT(t->at, AT(t->corners, f * 3)), AT(t->at, AT(t->corners, f * 3 + 1)), AT(t->at, AT(t->corners, f * 3 + 2))}}; }
static double area_of(const Mesh *t, size_t f) { return (double)len(face_way(t, f)) * .5; }
static float long_of(const Piece *p) { return len(sub(p->hi, p->lo)); }
static const Ids *stuff(const Mesh *t, const char *name) { const Layer *l = mesh_layer(t, name); return l && l->by == BY_FACE && l->data.kind == OF_U32 && l->data.u32.n == faces_of(t) ? &l->data.u32 : NULL; }
static const V2s *flat(const Mesh *t) { const Layer *l = mesh_layer(t, "uv"); return l && l->by == BY_CORNER && l->data.kind == OF_V2 && l->data.v2.n == t->corners.n ? &l->data.v2 : NULL; }
static uint32_t place_of(Words *w, V3 p) { p = add(p, v3(0.f, 0.f, 0.f)); return words_place(w, (uint32_t[3]){bits(p.c[0]), bits(p.c[1]), bits(p.c[2])}); }

/// The number of each point's place: points on one another have one.
static Ids places_of(Mem *m, const Mesh *t, size_t *n) {
    Mem own;
    mem_open(&own);
    Words w;
    Ids o = {0};
    words_open(&w, &own, 3, t->at.n);
    SIZED(m, o, t->at.n);
    *n = 0;
    for (size_t i = 0; i < t->at.n; i++) { o.p[i] = place_of(&w, t->at.p[i]); if (o.p[i] >= *n) *n = (size_t)o.p[i] + 1; }
    mem_close(&own);
    return o;
}
/// The edges with a triangle on one side only, counted at one corner of that triangle each: `of` gets how many each triangle has.
static Ids open_of(Mem *m, const Mesh *t, unsigned threads) {
    Mem own;
    mem_open(&own);
    size_t n;
    const Ids at = places_of(&own, t, &n);
    Tris tris = {0};
    Ids o = {0};
    V3s spots = {0};
    SIZED(&own, spots, n);
    SIZED(&own, tris, faces_of(t));
    SIZED(m, o, faces_of(t));
    FILL(o, 0);
    for (size_t i = 0; i < at.n; i++) AT(spots, at.p[i]) = t->at.p[i];
    for (size_t f = 0; f < tris.n; f++) for (size_t k = 0; k < 3; k++) tris.p[f].v[k] = AT(at, AT(t->corners, f * 3 + k));
    const Mesh one = mesh_of_tris(&own, spots, tris);
    const EdgeMap e = edges_of(&own, &one, threads);
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, &one, i) == EDGE_OPEN) AT(o, AT(e.corner_face, AT(e.corners, AT(e.start, i))))++;
    mem_close(&own);
    return o;
}
/// Whether most triangles of a piece have a place of their own in its picture: then no two of them can become one.
static bool scraps(const Parts *p, size_t piece) {
    const V2s *uv = flat(p->of);
    if (!uv) return false;
    Mem own;
    mem_open(&own);
    Words w;
    const size_t from = AT(p->first, piece), to = AT(p->first, piece + 1);
    words_open(&w, &own, 5, (to - from) * 3);
    size_t n = 0;
    for (size_t i = from; i < to; i++) for (size_t k = 0; k < 3; k++) {
        const size_t c = (size_t)AT(p->faces, i) * 3 + k;
        const V3 q = add(AT(p->of->at, AT(p->of->corners, c)), v3(0.f, 0.f, 0.f));
        const V2 u = AT(*uv, c);
        const uint32_t is = words_place(&w, (uint32_t[5]){bits(q.c[0]), bits(q.c[1]), bits(q.c[2]), bits(u.c[0]), bits(u.c[1])});
        if (is >= n) n = (size_t)is + 1;
    }
    mem_close(&own);
    return n * 2 > (to - from) * 5;
}
static Parts parts_of(Mem *m, const Mesh *t, unsigned threads) {
    Parts p = {.of = t, .threads = threads};
    const size_t faces = faces_of(t);
    const Ids head = door_loose(m, t), open = open_of(m, t, threads), *mat = stuff(t, "mat");
    Ids name = {0}, next = {0};
    SIZED(m, name, faces);
    FILL(name, NONE);
    SIZED(m, p.part, faces);
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t f = 0; f < faces; f++) {
        uint32_t *is = &AT(name, AT(head, f));
        const uint32_t of = mat ? mat->p[f] : 0;
        if (*is == NONE) { *is = (uint32_t)p.all.n; PUSH(m, p.all, ((Piece){.lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), .hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX), .mat = of})); }
        p.part.p[f] = *is;
        Piece *q = &AT(p.all, *is);
        const Tri3 v = tri_of(t, f);
        q->tris++;
        q->open += AT(open, f);
        q->area += area_of(t, f);
        q->mixed |= q->mat != of;
        for (int k = 0; k < 3; k++) { q->lo = lower(q->lo, v.p[k]); q->hi = upper(q->hi, v.p[k]); lo = lower(lo, v.p[k]); hi = upper(hi, v.p[k]); }
    }
    p.large = mostf(len(sub(hi, lo)), 1e-6f);
    SIZED(m, p.first, p.all.n + 1);
    FILL(p.first, 0);
    for (size_t f = 0; f < faces; f++) AT(p.first, p.part.p[f] + 1)++;
    for (size_t i = 0; i < p.all.n; i++) AT(p.first, i + 1) += p.first.p[i];
    SIZED(m, next, p.first.n);
    copy(next.p, p.first.p, p.first.n * sizeof *next.p);
    SIZED(m, p.faces, faces);
    for (size_t f = 0; f < faces; f++) AT(p.faces, AT(next, p.part.p[f])++) = (uint32_t)f;
    // Strips are open, small and many of one stuff; a ground lies under strips of its own stuff.
    size_t stuffs = 1;
    for (size_t i = 0; i < p.all.n; i++) if (p.all.p[i].mat >= stuffs) stuffs = (size_t)p.all.p[i].mat + 1;
    Ids many = {0};
    SIZED(m, many, stuffs);
    FILL(many, 0);
    #define STRIPLIKE(q) (!(q)->mixed && (q)->open && (q)->tris <= STRIP_TRIS && long_of(q) < p.large * .34f)
    // It may be closed, when hair grows all round. Where one side of an edge was cut finer than the other, a ground falls into bits: they go with the large one, though they are no larger than strips.
    Flags ground = {0};
    SIZED(m, ground, stuffs);
    FILL(ground, 0);
    for (size_t i = 0; i < p.all.n; i++) { Piece *q = &p.all.p[i]; q->scraps = !q->mixed && scraps(&p, i); if (q->scraps && q->tris > STRIP_TRIS) ground.p[q->mat] = 1; }
    // A bit lies in the sheet it fell from; a hair of one triangle is a scrap too, and stands out of it.
    Tri3s lie = {0};
    for (size_t f = 0; f < faces; f++) { const Piece *q = &AT(p.all, p.part.p[f]); if (q->scraps && q->tris > STRIP_TRIS) PUSH(m, lie, tri_of(t, f)); }
    if (lie.n) {
        const Bvh sheet = bvh_new(m, lie, threads);
        for (size_t f = 0; f < faces; f++) {
            Piece *q = &AT(p.all, p.part.p[f]);
            if (!q->scraps || q->tris > STRIP_TRIS) continue;
            const Tri3 v = tri_of(t, f);
            Near x;
            for (int k = 0; k < 3; k++) q->scraps = q->scraps && bvh_nearest(&sheet, v.p[k], long_of(q) * .05f, &x);
        }
    }
    for (size_t i = 0; i < p.all.n; i++) { Piece *q = &p.all.p[i]; q->scraps = q->scraps && ground.p[q->mat]; many.p[q->mat] += !q->scraps && STRIPLIKE(q); }
    PUSH(m, p.groups, ((Group){.is = A_BODY}));
    for (uint32_t s = 0; s < stuffs; s++) if (many.p[s] >= STRIPS) { PUSH(m, p.groups, ((Group){.is = A_GROUND, .mat = s})); PUSH(m, p.groups, ((Group){.is = A_STRIP, .mat = s})); }
    for (size_t i = 0; i < p.all.n; i++) {
        Piece *q = &p.all.p[i];
        q->is = many.p[q->mat] < STRIPS ? A_BODY : q->scraps ? A_GROUND : STRIPLIKE(q) ? A_STRIP : A_BODY;
        for (size_t g = 0; g < p.groups.n; g++) {
            Group *o = &p.groups.p[g];
            if (o->is == q->is && (o->is == A_BODY || o->mat == q->mat)) { o->tris += q->tris; o->area += q->area; }
        }
    }
    #undef STRIPLIKE
    return p;
}
/// `tris` among the groups from `g` on: by how many each has and how much of all there is to see is its. None gets more than it has.
static void shared(Groups *all, size_t g, double tris) {
    uint64_t full = 0;                  // of the first 64; a mesh with fur of more stuffs than that has the rest by the same rule, uncapped until the end
    for (bool again = true; again;) {
        double sum = 0.;
        again = false;
        for (size_t i = g; i < all->n; i++) if (i >= 64 || !(full >> i & 1)) sum += sqrt((double)all->p[i].tris * all->p[i].area);
        for (size_t i = g; i < all->n && sum > 0.; i++) {
            Group *o = &all->p[i];
            if (i < 64 && full >> i & 1) continue;
            o->aim = place(sqrt((double)o->tris * o->area) * tris / sum);
            if (o->aim < o->tris) continue;
            o->aim = o->tris;
            if (i >= 64) continue;
            full |= (uint64_t)1 << i;
            tris = most(tris - (double)o->tris, 0.);
            again = true;
            break;
        }
    }
}
static Mesh group_of(Mem *m, const Parts *p, const Group *g) {
    Mem own;
    mem_open(&own);
    Flags keep = {0};
    SIZED(&own, keep, faces_of(p->of));
    for (size_t f = 0; f < keep.n; f++) { const Piece *q = &AT(p->all, p->part.p[f]); keep.p[f] = q->is == g->is && (g->is == A_BODY || q->mat == g->mat); }
    const Mesh o = mesh_keep(m, p->of, keep);
    mem_close(&own);
    return o;
}
static Mesh some_of(Mem *m, const Mesh *t, Flags which) { return mesh_keep(m, t, which); }

// ---- where a point came from
typedef struct { const Parts *p; Mem *m; Words at; Ids corner; Is is; uint32_t mat; Bvh tree; Ids which; bool has; } Origin;
/// Of what of the near one, by the place its points have.
static void origin_open(Origin *o, Mem *m, const Parts *p, Is is, uint32_t mat) {
    *o = (Origin){.p = p, .m = m, .is = is, .mat = mat};
    words_open(&o->at, m, 3, p->of->at.n);
    for (size_t f = 0; f < faces_of(p->of); f++) {
        const Piece *q = &AT(p->all, p->part.p[f]);
        if (q->is != is || (is != A_BODY && q->mat != mat)) continue;
        PUSH(m, o->which, (uint32_t)f);
        for (size_t k = 0; k < 3; k++) { const size_t c = f * 3 + k; if (place_of(&o->at, AT(p->of->at, AT(p->of->corners, c))) == o->corner.n) PUSH(m, o->corner, (uint32_t)c); }
    }
}
static uint32_t origin_near(Origin *o, V3 at, V3 *on) {
    if (!o->has) {
        Tri3s l = {0};
        for (size_t i = 0; i < o->which.n; i++) PUSH(o->m, l, tri_of(o->p->of, o->which.p[i]));
        o->tree = bvh_new(o->m, l, o->p->threads);
        o->has = true;
    }
    Near n;
    if (!bvh_nearest(&o->tree, at, FLT_MAX, &n)) return NONE;
    *on = n.at;
    return AT(o->which, n.tri);
}
static void origin_of(Origin *o, Mem *m, const Mesh *t, Ids *face, V3s *share_) {
    for (size_t i = 0; i < t->at.n; i++) {
        const size_t had = o->corner.n;
        const uint32_t is = place_of(&o->at, t->at.p[i]);
        uint32_t c = is < had ? AT(o->corner, is) : NONE;
        V3 s = v3(1.f, 0.f, 0.f);
        uint32_t f;
        if (c != NONE) { f = c / 3; s = v3(c % 3 == 0 ? 1.f : 0.f, c % 3 == 1 ? 1.f : 0.f, c % 3 == 2 ? 1.f : 0.f); }
        else {
            V3 on = t->at.p[i];
            f = origin_near(o, t->at.p[i], &on);
            if (f == NONE) f = 0; else { const Tri3 x = tri_of(o->p->of, f); s = door_shares(&x, on); }
            // The same place asked again is to say the same.
            while (o->corner.n <= is) PUSH(o->m, o->corner, NONE);
        }
        PUSH(m, *face, f);
        PUSH(m, *share_, s);
    }
}

// ---- a body
/// Of the near one's closed pieces how many edges of `t` lie open, piece by piece.
static Ids opened(Mem *m, const Parts *p, const Mesh *t, Ids face, size_t *all) {
    Mem own;
    mem_open(&own);
    const Ids open = open_of(&own, t, p->threads);
    Ids o = {0};
    SIZED(m, o, p->all.n);
    FILL(o, 0);
    *all = 0;
    for (size_t f = 0; f < open.n; f++) {
        const uint32_t is = AT(p->part, AT(face, AT(t->corners, f * 3)));
        if (!open.p[f] || AT(p->all, is).open) continue;
        AT(o, is) += open.p[f];
        *all += open.p[f];
    }
    mem_close(&own);
    return o;
}
static Why body_thinned(Mem *m, const Parts *p, const Mesh *body, size_t aim, Origin *from, Mesh *out) {
    const Ids *mat = stuff(body, "mat");
    if (aim < 4) aim = 4;
    if (aim >= faces_of(body)) { *out = *body; return NULL; }
    bool fair;
    Why why = solid_sparser(m, body, aim, solid_thin_far, NULL, mat ? *mat : (Ids){0}, &fair, out);
    if (why) return why;
    // Asked for fewer again where it stayed far above; what is no better is not taken.
    for (size_t turn = 0, ask = aim; turn < 3 && faces_of(out) > aim + aim / 8; turn++) {
        ask = ask * aim / faces_of(out);
        Mesh less;
        if (ask < 4 || solid_sparser(m, body, ask, solid_thin_far, NULL, mat ? *mat : (Ids){0}, &fair, &less) || !faces_of(&less) || faces_of(&less) >= faces_of(out)) break;
        *out = less;
    }
    // What was closed stays closed: a piece that is not gets more triangles, and at last all it had.
    Ids face = {0};
    V3s share_ = {0};
    origin_of(from, m, out, &face, &share_);
    size_t all;
    const Ids open = opened(m, p, out, face, &all);
    if (!all) return NULL;
    Flags stay = {0};
    SIZED(m, stay, faces_of(out));
    for (size_t f = 0; f < stay.n; f++) stay.p[f] = !AT(open, AT(p->part, AT(face, AT(out->corners, f * 3))));
    Mesh made = some_of(m, out, stay);
    for (size_t i = 0; i < p->all.n; i++) {
        if (!open.p[i]) continue;
        Flags keep = {0};
        SIZED(m, keep, faces_of(p->of));
        FILL(keep, 0);
        for (size_t k = AT(p->first, i); k < AT(p->first, i + 1); k++) AT(keep, AT(p->faces, k)) = 1;
        const Mesh whole_ = some_of(m, p->of, keep);
        LET_GO(m, keep);
        size_t had = 0;
        for (size_t f = 0; f < stay.n; f++) had += AT(p->part, AT(face, AT(out->corners, f * 3))) == i;
        Mesh one = whole_;
        for (size_t n = had > 8 ? had : 8; n < faces_of(&whole_); n += n / 2) {
            Mesh x;
            if (solid_fewer_far(m, &whole_, n, &x) || !faces_of(&x)) continue;
            const Ids e = open_of(m, &x, p->threads);
            size_t some = 0;
            for (size_t f = 0; f < e.n; f++) some += e.p[f];
            if (some) continue;
            one = x;
            break;
        }
        if (faces_of(&made)) mesh_add(m, &made, &one); else made = mesh_copy(m, &one);
    }
    *out = made;
    return NULL;
}

// ---- strips
typedef struct { uint64_t at; uint32_t is; } Spot;
LIST(Spot, Spots);
static int spot_first(const void *a, const void *b) { const Spot *x = a, *y = b; return x->at != y->at ? (x->at > y->at) - (x->at < y->at) : (x->is > y->is) - (x->is < y->is); }
/// The triangles of each piece of `t`, whose layer PART names them; first: one more than there are pieces.
static void listed(Mem *m, const Mesh *t, size_t pieces, Ids *first, Ids *faces) {
    const Ids *part = stuff(t, PART);
    Ids next = {0};
    SIZED(m, *first, pieces + 1);
    FILL(*first, 0);
    SIZED(m, *faces, part ? part->n : 0);
    for (size_t f = 0; f < faces->n; f++) AT(*first, part->p[f] + 1)++;
    for (size_t i = 0; i < pieces; i++) AT(*first, i + 1) += first->p[i];
    SIZED(m, next, pieces + 1);
    copy(next.p, first->p, (pieces + 1) * sizeof *next.p);
    for (size_t f = 0; f < faces->n; f++) AT(*faces, AT(next, part->p[f])++) = (uint32_t)f;
}
/// Whether a strip with fewer triangles is still the strip: all of what it was is near it, and little of it is gone.
static bool still_it(const Parts *p, size_t piece, const Mesh *t, const Ids *first, const Ids *faces) {
    const Piece *was = &AT(p->all, piece);
    const float near = long_of(was) * .08f;
    double area = 0.;
    for (size_t k = AT(*first, piece); k < AT(*first, piece + 1); k++) area += area_of(t, AT(*faces, k));
    if (!(area > was->area * .8)) return false;
    for (size_t i = AT(p->first, piece); i < AT(p->first, piece + 1); i++) {
        const Tri3 v = tri_of(p->of, AT(p->faces, i));
        for (int c = 0; c < 3; c++) {
            bool on = false;
            for (size_t k = AT(*first, piece); k < AT(*first, piece + 1) && !on; k++) { const Tri3 x = tri_of(t, AT(*faces, k)); on = len(sub(nearest_on(v.p[c], &x), v.p[c])) <= near; }
            if (!on) return false;
        }
    }
    return true;
}
/// Of `n` triangles of a strip, which hang together in its picture: a strip may be laid out in several bits, one after another.
static void bits_of(const Mesh *t, const V2s *uv, const uint32_t *f, size_t n, uint8_t *of) {
    for (size_t i = 0; i < n; i++) of[i] = (uint8_t)i;
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < n; i++) for (size_t j = 0; j < i; j++) for (size_t a = 0; a < 3 && of[i] != of[j]; a++) for (size_t b = 0; b < 3; b++) {
            const size_t x = (size_t)f[i] * 3 + a, y = (size_t)f[j] * 3 + b;
            if (AT(t->corners, x) != AT(t->corners, y) || memcmp(&AT(*uv, x), &AT(*uv, y), sizeof(V2))) continue;
            of[i] = of[j] = of[i] < of[j] ? of[i] : of[j];
            again = true;
            break;
        }
    }
}
/// Each strip wider across, or a leaf that is hardly longer than wide larger, by where its corners are in its picture: so a bent one stays as bent as it was.
static void widened(Mesh *t, size_t pieces, float by) {
    if (!(by > 1.f)) return;
    const V2s *uv = flat(t);
    Mem own;
    mem_open(&own);
    Ids first = {0}, faces = {0};
    listed(&own, t, pieces, &first, &faces);
    V3s move = {0};
    Floats many = {0};
    SIZED(&own, move, t->at.n);
    SIZED(&own, many, t->at.n);
    FILL(move, v3(0.f, 0.f, 0.f));
    FILL(many, 0.f);
    const float all = leastf(sqrtf(by), LARGER);
    for (size_t i = 0; i < pieces; i++) {
        const size_t from = first.p[i], n = AT(first, i + 1) - from;
        if (!n || n > STRIP_TRIS) continue;
        const uint32_t *f = SPAN(faces, from, n);
        V3 mid = v3(0.f, 0.f, 0.f), ends[2] = {mid, mid}, along[STRIP_TRIS][2];
        double area = 0., turned_[2] = {0., 0.}, wide_ = 0.;
        for (size_t x = 0; x < n; x++) { const Tri3 v = tri_of(t, f[x]); const double a = area_of(t, f[x]); area += a; mid = add(mid, mul(add(add(v.p[0], v.p[1]), v.p[2]), (float)a / 3.f)); }
        mid = mul(mid, 1.f / mostf((float)area, 1e-30f));
        // Its longest way: from the corner farthest from its middle to the one farthest from that.
        for (int k = 0; k < 2; k++) {
            float far = -1.f;
            const V3 o = k ? ends[0] : mid;
            for (size_t x = 0; x < n * 3; x++) { const V3 p = AT(t->at, AT(t->corners, (size_t)f[x / 3] * 3 + x % 3)), d = sub(p, o); if (dot(d, d) > far) { far = dot(d, d); ends[k] = p; } }
        }
        const V3 way = unit(sub(ends[1], ends[0]));
        // How long a step along either side of its picture is, on it.
        bool laid = uv != NULL;
        for (size_t x = 0; x < n && laid; x++) {
            const Tri3 v = tri_of(t, f[x]);
            const V2 a = AT(*uv, (size_t)f[x] * 3), b = AT(*uv, (size_t)f[x] * 3 + 1), c = AT(*uv, (size_t)f[x] * 3 + 2);
            const float x1 = b.c[0] - a.c[0], y1 = b.c[1] - a.c[1], x2 = c.c[0] - a.c[0], y2 = c.c[1] - a.c[1], det = x1 * y2 - x2 * y1;
            const V3 e1 = sub(v.p[1], v.p[0]), e2 = sub(v.p[2], v.p[0]);
            laid = fabsf(det) > 1e-12f;
            if (!laid) break;
            along[x][0] = mul(sub(mul(e1, y2), mul(e2, y1)), 1.f / det);
            along[x][1] = mul(sub(mul(e2, x1), mul(e1, x2)), 1.f / det);
            for (int s = 0; s < 2; s++) turned_[s] += area_of(t, f[x]) * fabs((double)dot(unit(along[x][s]), way));
        }
        const int s = turned_[0] < turned_[1] ? 0 : 1;
        uint8_t bit[STRIP_TRIS];
        float lo[STRIP_TRIS], hi[STRIP_TRIS];
        if (laid) {
            bits_of(t, uv, f, n, bit);
            for (size_t x = 0; x < n; x++) { lo[x] = FLT_MAX; hi[x] = -FLT_MAX; }
            for (size_t x = 0; x < n * 3; x++) { const float u = AT(*uv, (size_t)f[x / 3] * 3 + x % 3).c[s]; float *l = &lo[bit[x / 3]], *h = &hi[bit[x / 3]]; *l = leastf(*l, u); *h = mostf(*h, u); }
            for (size_t x = 0; x < n; x++) wide_ += area_of(t, f[x]) * (double)(len(along[x][s]) * (hi[bit[x]] - lo[bit[x]])) / most(area, 1e-30);
        }
        // Laid askew or drawn out in its picture, it says nothing of how wide it is.
        const double long_ = (double)len(sub(ends[1], ends[0]));
        const bool slim = laid && wide_ * long_ < area * 3. && long_ > wide_ * 1.6;
        // No wider than long: at the edge of a coat that is a comb.
        const float across = slim ? leastf(leastf(by, WIDER), (float)(long_ / most(wide_, 1e-30))) : 1.f;
        for (size_t x = 0; x < n; x++) for (size_t k = 0; k < 3; k++) {
            const size_t c = (size_t)f[x] * 3 + k;
            const uint32_t q = AT(t->corners, c);
            const V3 d = slim ? mul(along[x][s], (AT(*uv, c).c[s] - (lo[bit[x]] + hi[bit[x]]) * .5f) * (across - 1.f)) : mul(sub(AT(t->at, q), mid), all - 1.f);
            AT(move, q) = add(AT(move, q), d);
            AT(many, q) += 1.f;
        }
    }
    for (size_t i = 0; i < t->at.n; i++) if (many.p[i] > 0.f) t->at.p[i] = add(t->at.p[i], mul(move.p[i], 1.f / many.p[i]));
    mem_close(&own);
}
static uint64_t apart3(uint32_t x) { uint64_t o = 0; for (int k = 0; k < 10; k++) o |= (uint64_t)(x >> k & 1) << (k * 3); return o; }
/// Those of `p`'s strips that stay, `keep` of them, evenly from all over.
static Flags chosen(Mem *m, const Parts *p, const Group *g, size_t keep) {
    Mem own;
    mem_open(&own);
    Spots all = {0};
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX);
    for (size_t i = 0; i < p->all.n; i++) lo = lower(lo, p->all.p[i].lo);
    for (size_t i = 0; i < p->all.n; i++) {
        const Piece *q = &p->all.p[i];
        if (q->is != A_STRIP || q->mat != g->mat) continue;
        const V3 at = mul(sub(mul(add(q->lo, q->hi), .5f), lo), 1023.f / p->large);
        uint64_t is = 0;
        for (int k = 0; k < 3; k++) is |= apart3((uint32_t)place((double)withinf(at.c[k], 0.f, 1023.f))) << k;
        PUSH(&own, all, ((Spot){is, (uint32_t)i}));
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, spot_first);
    Flags o = {0};
    SIZED(m, o, p->all.n);
    FILL(o, 0);
    if (keep > all.n) keep = all.n;
    for (size_t i = 0; i < keep; i++) AT(o, AT(all, (i * 2 + 1) * all.n / (keep * 2)).is) = 1;
    mem_close(&own);
    return o;
}
static Why strips_thinned(Mem *m, const Parts *p, const Group *g, Sparse *out) {
    // Two strips may share a point, and each is widened by itself: every one has its own.
    Mesh all = {0};
    {
        Words w;
        V3s at = {0};
        Tris tris = {0};
        Ids faces = {0}, corners = {0}, part = {0};
        words_open(&w, m, 2, g->tris * 2);
        for (size_t f = 0; f < faces_of(p->of); f++) {
            const Piece *q = &AT(p->all, p->part.p[f]);
            if (q->is != A_STRIP || q->mat != g->mat) continue;
            Tri v;
            for (size_t k = 0; k < 3; k++) {
                const uint32_t i = AT(p->of->corners, f * 3 + k);
                v.v[k] = words_place(&w, (uint32_t[2]){p->part.p[f], i});
                if (v.v[k] == at.n) PUSH(m, at, AT(p->of->at, i));
                PUSH(m, corners, (uint32_t)(f * 3 + k));
            }
            PUSH(m, tris, v);
            PUSH(m, faces, (uint32_t)f);
            PUSH(m, part, p->part.p[f]);
        }
        all = mesh_of_tris(m, at, tris);
        for (size_t l = 0; l < p->of->layers.n; l++) {
            const Layer *y = &p->of->layers.p[l];
            if (y->by == BY_POINT) continue;
            const Data d = data_pick(m, &y->data, y->by == BY_FACE ? faces : corners);
            (void)mesh_give(m, &all, y->name, y->by, &d);
        }
        (void)mesh_give(m, &all, PART, BY_FACE, &(Data){.kind = OF_U32, .u32 = part});
    }
    size_t many = 0;
    for (size_t i = 0; i < p->all.n; i++) many += p->all.p[i].is == A_STRIP && p->all.p[i].mat == g->mat;
    Mesh now = all;
    // Simpler first, where they have more than two triangles; one that is torn by it, or bent straight, is taken as it was.
    if (g->aim < g->tris && g->tris > many * 2) {
        Mesh less;
        const size_t aim = g->aim > many * 2 ? g->aim : many * 2;
        if (!solid_fewer_far(m, &all, aim, &less) && faces_of(&less) && stuff(&less, PART)) {
            Ids first = {0}, faces = {0};
            listed(m, &less, p->all.n, &first, &faces);
            Flags good = {0}, old = {0}, fresh = {0};
            SIZED(m, good, p->all.n);
            for (size_t i = 0; i < p->all.n; i++) good.p[i] = p->all.p[i].is == A_STRIP && p->all.p[i].mat == g->mat && AT(first, i + 1) > first.p[i] && still_it(p, i, &less, &first, &faces);
            SIZED(m, old, faces_of(&all));
            SIZED(m, fresh, faces_of(&less));
            for (size_t f = 0; f < old.n; f++) old.p[f] = !AT(good, stuff(&all, PART)->p[f]);
            for (size_t f = 0; f < fresh.n; f++) fresh.p[f] = AT(good, stuff(&less, PART)->p[f]);
            const Mesh a = some_of(m, &all, old), b = some_of(m, &less, fresh);
            if (faces_of(&a) + faces_of(&b) < faces_of(&all)) {
                now = faces_of(&a) ? a : b;
                if (faces_of(&a) && faces_of(&b)) mesh_add(m, &now, &b);
            }
        }
    }
    float wide_ = 1.f;
    if (faces_of(&now) > g->aim + g->aim / 50) {
        size_t keep = place((double)many * (double)g->aim / (double)faces_of(&now));
        if (keep < STAY) keep = STAY;
        const Flags stay = chosen(m, p, g, keep);
        Flags on = {0};
        double had = 0., has = 0.;
        SIZED(m, on, faces_of(&now));
        for (size_t f = 0; f < on.n; f++) { on.p[f] = AT(stay, stuff(&now, PART)->p[f]); const double a = area_of(&now, f); had += a; if (on.p[f]) has += a; }
        now = some_of(m, &now, on);
        wide_ = has > 0. ? (float)(had / has) : 1.f;
    }
    // Where each point is on the strip it is of, before it goes out from it.
    const Ids *part = stuff(&now, PART);
    Ids of = {0};
    SIZED(m, of, now.at.n);
    FILL(of, NONE);
    for (size_t f = 0; part && f < part->n; f++) for (size_t k = 0; k < 3; k++) AT(of, AT(now.corners, f * 3 + k)) = part->p[f];
    for (size_t i = 0; i < now.at.n; i++) {
        float best = FLT_MAX;
        uint32_t face = 0;
        V3 s = v3(1.f, 0.f, 0.f);
        for (size_t k = of.p[i] == NONE ? 0 : AT(p->first, of.p[i]), to = of.p[i] == NONE ? 0 : AT(p->first, of.p[i] + 1); k < to; k++) {
            const uint32_t f = AT(p->faces, k);
            const Tri3 x = tri_of(p->of, f);
            const V3 q = nearest_on(now.at.p[i], &x);
            const float d = len(sub(q, now.at.p[i]));
            if (d < best) { best = d; face = f; s = door_shares(&x, q); }
        }
        PUSH(m, out->face, face);
        PUSH(m, out->share, s);
    }
    widened(&now, p->all.n, wide_);
    out->mesh = now;
    return NULL;
}

// ---- the ground of a coat
/// As far over the thinned skin as it lay over the skin. `on`: the thinned body, of which only what it lay on counts: an eye looks out of it.
static void lifted(Mem *m, const Parts *p, const Sparse *on, Mesh *ground) {
    enum { ASKED = 1000 };
    Tri3s l = {0};
    Ids which = {0}, hits = {0};
    for (size_t f = 0; f < faces_of(p->of); f++) if (AT(p->all, p->part.p[f]).is == A_BODY) { PUSH(m, l, tri_of(p->of, f)); PUSH(m, which, p->part.p[f]); }
    if (!l.n || !ground->at.n) return;
    const Bvh was = bvh_on(m, l, p->threads);
    double high = 0., n = 0., asked = 0.;
    SIZED(m, hits, p->all.n);
    FILL(hits, 0);
    for (size_t i = 0; i < ground->at.n; i += ground->at.n / ASKED + 1) {
        Near x;
        asked += 1.;
        if (bvh_nearest(&was, ground->at.p[i], p->large * .01f, &x)) { high += (double)x.d; n += 1.; AT(hits, AT(which, x.tri))++; }
    }
    // It hangs free of any body, and goes nowhere.
    if (n < asked * .8) return;
    Flags under = {0};
    SIZED(m, under, faces_of(&on->mesh));
    for (size_t f = 0; f < under.n; f++) under.p[f] = (double)AT(hits, AT(p->part, AT(on->face, AT(on->mesh.corners, f * 3)))) > n * .05;
    const Mesh skin = some_of(m, &on->mesh, under), *body = &skin;
    if (!faces_of(body)) return;
    const Bvh is = bvh_new(m, mesh_tri3s(m, body->at, body->corners), p->threads);
    const V3s up = door_above(m, ground, &is, p->threads);
    const float want = (float)(high / n);
    for (size_t i = 0; i < ground->at.n; i++) { Near x; if (bvh_nearest(&is, ground->at.p[i], want, &x)) ground->at.p[i] = add(ground->at.p[i], mul(AT(up, i), want - x.d)); }
    // And where a corner of the body comes through the middle of a triangle of it.
    for (int turn = 0; turn < 2; turn++) {
        Mem own;
        mem_open(&own);
        const Bvh over = bvh_new(&own, mesh_tri3s(&own, ground->at, ground->corners), p->threads);
        Floats by = {0};
        SIZED(&own, by, ground->at.n);
        FILL(by, 0.f);
        for (size_t i = 0; i < body->at.n; i++) {
            Near x;
            if (!bvh_nearest(&over, body->at.p[i], want * 6.f, &x)) continue;
            const float out_ = dot(sub(body->at.p[i], x.at), unit(face_way(ground, x.tri))) + want * .5f;
            for (size_t k = 0; k < 3 && out_ > 0.f; k++) { float *b = &AT(by, AT(ground->corners, (size_t)x.tri * 3 + k)); *b = mostf(*b, out_); }
        }
        for (size_t i = 0; i < by.n; i++) ground->at.p[i] = add(ground->at.p[i], mul(AT(up, i), by.p[i]));
        mem_close(&own);
    }
}
typedef struct { float x; uint32_t is; } Along;
LIST(Along, Alongs);
static int along_first(const void *a, const void *b) { const Along *x = a, *y = b; return x->x < y->x ? -1 : x->x > y->x ? 1 : (x->is > y->is) - (x->is < y->is); }
/// Edges that one side has whole and the other in halves are cut on both: what thins it would draw them apart. A half lies near the middle, for each point was
/// put out from the skin by itself.
static Tris matched(Mem *m, V3s at, Tris tris, unsigned threads) {
    for (int turn = 0; turn < 4; turn++) {
        const Mesh t = mesh_of_tris(m, at, tris);
        const EdgeMap e = edges_of(m, &t, threads);
        Alongs rim = {0};
        Ids half = {0};
        SIZED(m, half, e.ends.n);
        FILL(half, NONE);
        for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, &t, i) == EDGE_OPEN) for (int k = 0; k < 2; k++) { const uint32_t v = AT(e.ends, i).v[k]; PUSH(m, rim, ((Along){AT(at, v).c[0], v})); }
        if (!rim.n) return tris;
        qsort(rim.p, rim.n, sizeof *rim.p, along_first);
        size_t some = 0;
        for (size_t i = 0; i < e.ends.n; i++) {
            if (edge_kind(&e, &t, i) != EDGE_OPEN) continue;
            const uint32_t *v = AT(e.ends, i).v;
            const V3 mid = lerp(AT(at, v[0]), AT(at, v[1]), .5f);
            float near = len(sub(AT(at, v[0]), AT(at, v[1]))) * .15f;
            const float reach = near;
            size_t from = 0, to = rim.n;
            while (from < to) { const size_t x = (from + to) / 2; if (rim.p[x].x < mid.c[0] - reach) from = x + 1; else to = x; }
            for (size_t x = from; x < rim.n && rim.p[x].x <= mid.c[0] + reach; x++) {
                const float d = len(sub(AT(at, rim.p[x].is), mid));
                if (rim.p[x].is != v[0] && rim.p[x].is != v[1] && d < near) { near = d; some += half.p[i] == NONE; half.p[i] = rim.p[x].is; }
            }
        }
        if (!some) return tris;
        Tris out = {0};
        for (size_t f = 0; f < tris.n; f++) {
            const uint32_t *v = tris.p[f].v;
            uint32_t h[3];
            int n = 0, k = 0;
            for (int j = 0; j < 3; j++) { h[j] = AT(half, AT(e.corner_edge, f * 3 + (size_t)j)); if (h[j] == v[(j + 2) % 3]) h[j] = NONE; n += h[j] != NONE; }
            if (!n) { PUSH(m, out, tris.p[f]); continue; }
            if (n == 3) { for (int j = 0; j < 3; j++) PUSH(m, out, ((Tri){{v[j], h[j], h[(j + 2) % 3]}})); PUSH(m, out, ((Tri){{h[0], h[1], h[2]}})); continue; }
            // Turned so that its first edge is cut and, of two, the second as well.
            while (h[k] == NONE || (n == 2 && h[(k + 1) % 3] == NONE)) k++;
            const uint32_t a = v[k], b = v[(k + 1) % 3], c = v[(k + 2) % 3], x = h[k], y = h[(k + 1) % 3];
            if (n == 1) { PUSH(m, out, ((Tri){{a, x, c}})); PUSH(m, out, ((Tri){{x, b, c}})); }
            else { PUSH(m, out, ((Tri){{x, b, y}})); PUSH(m, out, ((Tri){{a, x, y}})); PUSH(m, out, ((Tri){{a, y, c}})); }
        }
        tris = out;
    }
    return tris;
}
/// Which corners of a sheet lie inside it and not where it ends.
static Flags inner(Mem *m, const Mesh *t, unsigned threads) {
    Flags o = {0};
    const EdgeMap e = edges_of(m, t, threads);
    SIZED(m, o, t->at.n);
    FILL(o, 1);
    for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, t, i) == EDGE_OPEN) for (int k = 0; k < 2; k++) AT(o, AT(e.ends, i).v[k]) = 0;
    return o;
}
typedef struct { V2 lo, hi; } Lap;
LIST(Lap, Laps);
static Lap both(Lap a, Lap b) { for (int k = 0; k < 2; k++) { a.lo.c[k] = leastf(a.lo.c[k], b.lo.c[k]); a.hi.c[k] = mostf(a.hi.c[k], b.hi.c[k]); } return a; }
static bool meet(const Lap *a, const Lap *b) { return a->lo.c[0] <= b->hi.c[0] && b->lo.c[0] <= a->hi.c[0] && a->lo.c[1] <= b->hi.c[1] && b->lo.c[1] <= a->hi.c[1]; }
/// The wool under a coat (groom/wool.h): each of its triangles lies somewhere on a picture that many share, and towards its end on one with nothing at its top. face: those on shut pictures,
/// with a tree of them, and those on ones that run out, with the way out of each; on: the picture each lies on, as far as they reach on it.
typedef struct { Bvh tree; Ids face[2], on; V3s out; Laps all; } Wool;
static bool wool_of(Wool *o, Mem *m, const Mesh *was, const Ids *at, const V3s *spots, unsigned threads) {
    const V2s *uv = flat(was);
    Tris tris = {0};
    Tri3s lie = {0};
    for (size_t f = 0; f < faces_of(was); f++) PUSH(m, tris, ((Tri){{AT(*at, AT(was->corners, f * 3)), AT(*at, AT(was->corners, f * 3 + 1)), AT(*at, AT(was->corners, f * 3 + 2))}}));
    const Mesh one = mesh_of_tris(m, *spots, tris);
    if (!uv || faces_of(&one) != faces_of(was)) return false;
    double lain = 0., room = 0.;
    for (size_t f = 0; f < tris.n; f++) {
        Lap b = {{{FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX}}};
        for (size_t k = 0; k < 3; k++) { const V2 u = AT(*uv, f * 3 + k); b = both(b, (Lap){u, u}); }
        lain += (double)(b.hi.c[0] - b.lo.c[0]) * (double)(b.hi.c[1] - b.lo.c[1]);
        for (size_t i = 0; i < o->all.n; i++) if (meet(&o->all.p[i], &b)) { b = both(b, o->all.p[i]); o->all.p[i] = o->all.p[--o->all.n]; i = SIZE_MAX; }
        PUSH(m, o->all, b);
    }
    // A picture of a skin has a place for each triangle; here many lie over one another.
    for (size_t i = 0; i < o->all.n; i++) { const Lap *b = &o->all.p[i]; room += (double)(b->hi.c[0] - b->lo.c[0]) * (double)(b->hi.c[1] - b->lo.c[1]); }
    if (lain < 2. * room) return false;
    // Those that run out are known by the corners at the sheet's end: they lie at the very top.
    const Flags in = inner(m, &one, threads);
    Ids ends = {0}, top = {0};
    SIZED(m, ends, o->all.n);
    SIZED(m, top, o->all.n);
    FILL(ends, 0);
    FILL(top, 0);
    for (size_t f = 0; f < tris.n; f++) {
        const V2 u = AT(*uv, f * 3);
        const Lap b = {u, u};
        size_t i = 0;
        while (i + 1 < o->all.n && !meet(&o->all.p[i], &b)) i++;
        PUSH(m, o->on, (uint32_t)i);
        for (size_t k = 0; k < 3; k++) if (!AT(in, tris.p[f].v[k])) { const Lap *l = &AT(o->all, i); AT(ends, i)++; AT(top, i) += l->hi.c[1] - AT(*uv, f * 3 + k).c[1] < .03f * (l->hi.c[1] - l->lo.c[1]); }
    }
    size_t all = 0, high = 0;
    for (size_t i = 0; i < ends.n; i++) { all += ends.p[i]; high += top.p[i]; }
    if (high * 10 < all * 9) return false;
    for (size_t f = 0; f < tris.n; f++) { const int end = AT(ends, AT(o->on, f)) > 0; PUSH(m, o->face[end], (uint32_t)f);
        const Tri3 t = tri_of(was, f);
        if (!end) { PUSH(m, lie, t); continue; }
        const V3 up = face_way(was, f);
        V3 out_ = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < 3; k++) out_ = add(out_, mul(cross(up, sub(t.p[(k + 2) % 3], t.p[(k + 1) % 3])), AT(*uv, f * 3 + k).c[1]));
        PUSH(m, o->out, unit(out_));
    }
    if (!lie.n) return false;
    o->tree = bvh_new(m, lie, threads);
    return true;
}
/// How its corners lie on the picture of the triangle it is next to: `by`, from the middle, as the near one lies there. `in`: which of them are inside. False: all at its end.
static bool wool_laid(const Wool *o, const Mesh *was, const Tri3 *v, V3 up, const bool in[3], V2 out[3]) {
    const bool end = !in[0] || !in[1] || !in[2];
    if ((!in[0] && !in[1] && !in[2]) || (end && !o->face[1].n)) return false;
    const V3 mid = mul(add(add(v->p[0], v->p[1]), v->p[2]), 1.f / 3.f);
    const V2s *uv = flat(was);
    uint32_t s = NONE;
    if (!end) { Near n; if (bvh_nearest(&o->tree, add(mid, mul(up, .1f * len(sub(v->p[1], v->p[0])))), FLT_MAX, &n)) s = AT(o->face[0], n.tri); }
    else {
        // The next that ends to the same side: on another its hair would lie across the coat.
        V3 out_ = v3(0.f, 0.f, 0.f);
        for (int k = 0; k < 3; k++) if (!in[k]) out_ = add(out_, cross(up, sub(v->p[(k + 2) % 3], v->p[(k + 1) % 3])));
        out_ = unit(out_);
        float best = FLT_MAX;
        for (size_t i = 0; i < o->face[1].n; i++) {
            const uint32_t f = o->face[1].p[i];
            const Tri3 t = tri_of(was, f);
            const V3 off = sub(mul(add(add(t.p[0], t.p[1]), t.p[2]), 1.f / 3.f), mid), side = sub(v->p[1], v->p[0]);
            const float d = (dot(off, off) + dot(side, side)) * (1.02f - dot(out_, AT(o->out, i)));
            if (d < best) { best = d; s = f; }
        }
    }
    if (s == NONE) return false;
    const Tri3 t = tri_of(was, s);
    const V2 *u = SPAN(*uv, (size_t)s * 3, 3);
    const Lap *b = &AT(o->all, AT(o->on, s));
    const V3 x = sub(t.p[1], t.p[0]), y = sub(t.p[2], t.p[0]);
    const float xx = dot(x, x), xy = dot(x, y), yy = dot(y, y), det = xx * yy - xy * xy;
    float by[3][2], less = 1.f;
    for (int k = 0; k < 3; k++) {
        const V3 d = sub(v->p[k], mid);
        const float dx = dot(d, x), dy = dot(d, y), p = det > 0.f ? (yy * dx - xy * dy) / det : 0.f, q = det > 0.f ? (xx * dy - xy * dx) / det : 0.f;
        for (int j = 0; j < 2; j++) by[k][j] = p * (u[1].c[j] - u[0].c[j]) + q * (u[2].c[j] - u[0].c[j]);
    }
    float lo[2], hi[2];
    for (int j = 0; j < (end ? 1 : 2); j++) {
        lo[j] = leastf(leastf(by[0][j], by[1][j]), by[2][j]); hi[j] = mostf(mostf(by[0][j], by[1][j]), by[2][j]);
        less = leastf(less, (b->hi.c[j] - b->lo.c[j]) / mostf(hi[j] - lo[j], 1e-9f));
    }
    for (int j = 0; j < (end ? 1 : 2); j++) {
        const float at = withinf((u[0].c[j] + u[1].c[j] + u[2].c[j]) / 3.f, b->lo.c[j] - lo[j] * less, mostf(b->hi.c[j] - hi[j] * less, b->lo.c[j] - lo[j] * less));
        for (int k = 0; k < 3; k++) out[k].c[j] = at + by[k][j] * less;
    }
    if (end) for (int k = 0; k < 3; k++) out[k].c[1] = in[k] ? b->lo.c[1] : b->hi.c[1];
    return true;
}
/// Thinned as the sheet it is, whatever its picture; then each triangle is laid on the scrap of the near one's that it lies on, the same way round and as large as goes there.
/// `body`: the thinned one it is to lie on, as far out as it did, or the skin comes through it.
static Why ground_thinned(Mem *m, const Parts *p, const Group *g, const Sparse *body, Sparse *out) {
    const Mesh was = group_of(m, p, g);
    Origin from;
    origin_open(&from, m, p, A_GROUND, g->mat);
    const V2s *uv = flat(p->of);
    const Layer *n = mesh_layer(p->of, "normal");
    out->mesh = was;
    if (uv && n) {
        size_t many;
        const Ids at = places_of(m, &was, &many);
        V3s spots = {0}, ways = {0};
        Tris tris = {0};
        SIZED(m, spots, many);
        SIZED(m, ways, many);
        FILL(ways, v3(0.f, 0.f, 0.f));
        const V3s *w = &mesh_layer(&was, "normal")->data.v3;
        for (size_t i = 0; i < at.n; i++) AT(spots, at.p[i]) = was.at.p[i];
        for (size_t f = 0; f < faces_of(&was); f++) {
            Tri v;
            for (size_t k = 0; k < 3; k++) { v.v[k] = AT(at, AT(was.corners, f * 3 + k)); AT(ways, v.v[k]) = add(AT(ways, v.v[k]), AT(*w, f * 3 + k)); }
            if (v.v[0] != v.v[1] && v.v[1] != v.v[2] && v.v[2] != v.v[0]) PUSH(m, tris, v);
        }
        Mesh bare = mesh_of_tris(m, spots, matched(m, spots, tris, p->threads)), less;
        for (size_t i = 0; i < ways.n; i++) ways.p[i] = unit(ways.p[i]);
        (void)mesh_give(m, &bare, GROUND_WAY, BY_POINT, &(Data){.kind = OF_V3, .v3 = ways});
        less = bare;
        const Layer *y;
        if ((g->aim >= faces_of(&was) || !solid_fewer_sewn(m, &bare, g->aim > 4 ? g->aim : 4, &less)) && faces_of(&less) && (y = mesh_layer(&less, GROUND_WAY)) && y->by == BY_POINT) {
            V3s l = {0};
            V2s laid = {0};
            Ids mat = {0};
            // What folded onto itself at a rim lies there twice.
            Words seen;
            Flags once = {0};
            words_open(&seen, m, 3, faces_of(&less));
            SIZED(m, once, faces_of(&less));
            for (size_t f = 0; f < once.n; f++) {
                uint32_t v[3] = {AT(less.corners, f * 3), AT(less.corners, f * 3 + 1), AT(less.corners, f * 3 + 2)};
                for (int k = 0; k < 3; k++) if (v[k % 2] > v[k % 2 + 1]) { const uint32_t x = v[k % 2]; v[k % 2] = v[k % 2 + 1]; v[k % 2 + 1] = x; }
                const size_t had = seen.n;
                once.p[f] = words_place(&seen, v) == had && area_of(&less, f) > 0.;
            }
            less = some_of(m, &less, once);
            y = mesh_layer(&less, GROUND_WAY);
            Wool wool = {0};
            const bool woolly = wool_of(&wool, m, &was, &at, &spots, p->threads);
            if (woolly) {
                // What has no corner inside would end shut; that goes, and the rest is as it was.
                const Flags in = inner(m, &less, p->threads);
                Flags stays = {0};
                for (size_t f = 0; f < faces_of(&less); f++) PUSH(m, stays, AT(in, AT(less.corners, f * 3)) || AT(in, AT(less.corners, f * 3 + 1)) || AT(in, AT(less.corners, f * 3 + 2)));
                less = some_of(m, &less, stays);
                y = mesh_layer(&less, GROUND_WAY);
            }
            const Flags in = woolly ? inner(m, &less, p->threads) : (Flags){0};
            for (size_t f = 0; y && f < faces_of(&less); f++) {
                const Tri3 v = tri_of(&less, f);
                const V3 up = unit(face_way(&less, f)), mid = mul(add(add(v.p[0], v.p[1]), v.p[2]), 1.f / 3.f);
                V2 lies[3];
                if (woolly && wool_laid(&wool, &was, &v, up, (bool[3]){AT(in, AT(less.corners, f * 3)), AT(in, AT(less.corners, f * 3 + 1)), AT(in, AT(less.corners, f * 3 + 2))}, lies)) {
                    for (int k = 0; k < 3; k++) { PUSH(m, laid, lies[k]); PUSH(m, l, AT(y->data.v3, AT(less.corners, f * 3 + (size_t)k))); }
                    PUSH(m, mat, g->mat);
                    continue;
                }
                // A little out of it: an ear is thin, and its other side near.
                V3 on = mid;
                const uint32_t s = origin_near(&from, add(mid, mul(up, .1f * len(sub(v.p[1], v.p[0])))), &on);
                const Tri3 t = tri_of(p->of, s);
                const V3 a = sub(t.p[1], t.p[0]), b = sub(t.p[2], t.p[0]);
                const float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), det = aa * bb - ab * ab;
                const V2 u[3] = {AT(*uv, (size_t)s * 3), AT(*uv, (size_t)s * 3 + 1), AT(*uv, (size_t)s * 3 + 2)};
                float c[2], room[2], reach = 1.f, by[3][2];
                for (int k = 0; k < 2; k++) { c[k] = (u[0].c[k] + u[1].c[k] + u[2].c[k]) / 3.f; room[k] = leastf(mostf(mostf(u[0].c[k], u[1].c[k]), u[2].c[k]) - c[k], c[k] - leastf(leastf(u[0].c[k], u[1].c[k]), u[2].c[k])); }
                for (int k = 0; k < 3; k++) {
                    const V3 d = sub(v.p[k], mid);
                    const float da = dot(d, a), db = dot(d, b), x = det > 0.f ? (bb * da - ab * db) / det : 0.f, z = det > 0.f ? (aa * db - ab * da) / det : 0.f;
                    for (int j = 0; j < 2; j++) { by[k][j] = x * (u[1].c[j] - u[0].c[j]) + z * (u[2].c[j] - u[0].c[j]); if (fabsf(by[k][j]) * reach > room[j]) reach = room[j] / fabsf(by[k][j]); }
                }
                for (int k = 0; k < 3; k++) { PUSH(m, laid, ((V2){{c[0] + by[k][0] * reach, c[1] + by[k][1] * reach}})); PUSH(m, l, AT(y->data.v3, AT(less.corners, f * 3 + (size_t)k))); }
                PUSH(m, mat, g->mat);
            }
            less.layers = (Layers){0};
            (void)mesh_give(m, &less, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = l});
            (void)mesh_give(m, &less, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = laid});
            if (stuff(p->of, "mat")) (void)mesh_give(m, &less, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = mat});
            if (faces_of(&less) <= faces_of(&bare)) out->mesh = less;
        }
    }
    origin_of(&from, m, &out->mesh, &out->face, &out->share);
    if (faces_of(&body->mesh)) lifted(m, p, body, &out->mesh);
    return NULL;
}

/// One sparser version of `tris` triangles, or as near to that as it can get with nothing torn.
static Why sparser(Mem *m, const Parts *near, size_t tris, Sparse *out) {
    Parts p = *near;
    Groups groups = {0};
    for (size_t i = 0; i < near->groups.n; i++) PUSH(m, groups, near->groups.p[i]);
    p.groups = groups;
    shared(&p.groups, 0, (double)tris);
    size_t left = tris;
    for (size_t i = 0; i < p.groups.n; i++) {
        Group *g = &p.groups.p[i];
        if (!g->tris) continue;
        // What the one before could not give up the next ones do, down to half of theirs.
        if (i) {
            const size_t aim = g->aim;
            shared(&p.groups, i, (double)left);
            if (g->aim < aim / 2) g->aim = aim / 2;
        }
        Sparse one = {0};
        Why why = NULL;
        if (g->is == A_BODY) {
            Origin from;
            origin_open(&from, m, &p, A_BODY, 0);
            const Mesh body = p.groups.n == 1 ? *p.of : group_of(m, &p, g);
            why = body_thinned(m, &p, &body, g->aim, &from, &one.mesh);
            if (!why) origin_of(&from, m, &one.mesh, &one.face, &one.share);
        } else why = g->is == A_STRIP ? strips_thinned(m, &p, g, &one) : ground_thinned(m, &p, g, out, &one);
        if (why) return why;
        const size_t has = faces_of(&one.mesh);
        left = left > has ? left - has : 0;
        for (size_t k = 0; k < one.face.n; k++) { PUSH(m, out->face, one.face.p[k]); PUSH(m, out->share, one.share.p[k]); }
        if (faces_of(&out->mesh)) mesh_add(m, &out->mesh, &one.mesh); else out->mesh = mesh_copy(m, &one.mesh);
    }
    return faces_of(&out->mesh) ? NULL : "nothing is left of it";
}

const char *door_far(Door *d) {
    Mem *m = d->m;
    Mesh of = d->in.p[0].mesh;
    const Tree *l = jot_get(d->req, "tris");
    const size_t faces = faces_of(&of);
    if (l->kind != JSON_LIST || !l->n || l->n > 8) return "far() takes how many triangles each sparser version has, or its share of them: [.5, .2, .05], eight at most";
    if (!mesh_layer(&of, "normal")) (void)mesh_give(m, &of, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = door_ways_of(m, &of, door_real(d, "sharp", 50.), d->threads)});
    const Parts parts = parts_of(m, &of, d->threads);
    Mesh all = {0};
    Ids each = {0}, face = {0};
    V3s share_ = {0};
    for (size_t i = 0; i < l->n; i++) {
        double x = 0.;
        if (!jot_f64(l->p[i].is, &x) || !(x > 0.)) return jot_fmt(m, "far(): the %zu. is a share of the triangles, or how many: .5 or 2000", i + 1);
        const size_t n = x < 1. ? place((double)faces * x) : place(x);
        Mem own;
        mem_open(&own);
        Sparse one = {0};
        const Why why = sparser(&own, &parts, n < faces ? n > 4 ? n : 4 : faces, &one);
        if (why) { const char *said = jot_fmt(m, "%s", why); mem_close(&own); return said; }
        // Which came of which is told by how many each has: v and f of all are one list.
        const size_t has = faces_of(&one.mesh);
        PUSH(m, each, (uint32_t)one.mesh.at.n); PUSH(m, each, (uint32_t)has);
        for (size_t k = 0; k < one.face.n; k++) { PUSH(m, face, one.face.p[k]); PUSH(m, share_, one.share.p[k]); }
        for (size_t k = 0; k < one.mesh.layers.n; k++) if (!strcmp(one.mesh.layers.p[k].name, PART)) { one.mesh.layers.p[k] = one.mesh.layers.p[one.mesh.layers.n - 1]; one.mesh.layers.n--; k--; }
        mesh_add(m, &all, &one.mesh);
        mem_close(&own);
        if (n < faces && has > n + n * 3 / 20 + 100) door_note(d, "wrong", jot_fmt(m, "far: %zu triangles were asked for and %zu are left: with fewer it would have holes, or the seams of its picture and its stuffs would go", n, has));
    }
    door_give_mesh(d, &all);
    door_give(d, "each", each.p, l->n, 1, 2, 'u', 4);
    door_give(d, "pfrom", face.p, face.n, 1, 1, 'u', 4);
    door_give(d, "pshare", share_.p, share_.n, 1, 3, 'f', 4);
    return NULL;
}
