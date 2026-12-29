// Other forms of a thing: with few flat faces, and as a hand would knead it.
#include "look/in.h"
#include "solid/net.h"
#include "tex/noise.h"

static uint32_t root(Ids of, uint32_t i) { while (AT(of, i) != i) { AT(of, i) = AT(of, AT(of, i)); i = AT(of, i); } return i; }
size_t guise_form_pieces(Mem *m, const Mesh *of, Ids *out) {
    Mem own;
    mem_open(&own);
    Ids up = {0}, number = {0};
    SIZED(&own, up, of->at.n);
    SIZED(&own, number, of->at.n);
    for (uint32_t i = 0; i < up.n; i++) { up.p[i] = i; number.p[i] = UINT32_MAX; }
    for (size_t f = 0; f < faces_of(of); f++) for (size_t k = 1; k < 3; k++) { const uint32_t a = root(up, AT(of->corners, f * 3)), b = root(up, AT(of->corners, f * 3 + k)); AT(up, b) = a; }
    *out = (Ids){0};
    uint32_t n = 0;
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t r = root(up, AT(of->corners, f * 3));
        if (AT(number, r) == UINT32_MAX) AT(number, r) = n++;
        PUSH(m, *out, AT(number, r));
    }
    mem_close(&own);
    return n;
}
static Mesh with_mat(Mem *m, const Skin *s, Flags keep) {
    Mesh all = s->g->mesh, o;
    all.layers = (Layers){0};
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    SIZED(m, d.u32, keep.n);
    for (uint32_t f = 0; f < d.u32.n; f++) d.u32.p[f] = guise_tone_slot(s, f);
    if (!mesh_set(m, &all, "mat", BY_FACE, &d)) give_up("a material for each face that is not");
    if (s->g->hangs.n && s->part) {
        // What was put on by itself, a shirt and the skin beside it, is told apart by this to the end.
        Data x = {.kind = OF_U32};
        x.u32 = (Ids){0};
        for (size_t f = 0; f < keep.n; f++) PUSH(m, x.u32, AT(*s->part, f) + 1);
        if (!mesh_set(m, &all, "kin", BY_FACE, &x)) give_up("a mark for each face that is not");
    }
    if (s->g->fine.n) {
        Data x = {.kind = OF_U32};
        x.u32 = (Ids){0};
        for (size_t f = 0; f < keep.n; f++) { float by = 0.f; for (size_t k = 0; k < 3; k++) by += guise_tone_fine(s->g, AT(all.corners, f * 3 + k)); PUSH(m, x.u32, by > 1.5f); }
        if (!mesh_set(m, &all, "fine", BY_FACE, &x)) give_up("a mark for each face that is not");
    }
    o = mesh_keep(m, &all, keep);
    return o;
}
static float size_of(const Mesh *m) { Box3 b; return mesh_box(m, &b) ? len(sub(b.hi, b.lo)) : 0.f; }
Mesh guise_form_solid(Mem *m, const Skin *s, SlotIs is, float swell) {
    Flags keep = {0};
    SIZED(m, keep, faces_of(&s->g->mesh));
    for (uint32_t f = 0; f < keep.n; f++) keep.p[f] = AT(s->slots, guise_tone_slot(s, f)).is == is;
    Mesh one = with_mat(m, s, keep);
    if (!faces_of(&one)) return one;
    one = mesh_weld(m, &one, mostf(size_of(&one) * 1e-6f, 1e-6f), 1);
    const Layer *fine = mesh_layer(&one, "fine");
    if (fine) {
        // A head and hands apart from the rest, cut where they meet it: what is made of each keeps to that cut.
        Flags near_ = {0}, rest = {0};
        size_t some = 0;
        for (size_t f = 0; f < fine->data.u32.n; f++) { const uint32_t x = fine->data.u32.p[f]; PUSH(m, near_, x > 0); PUSH(m, rest, x == 0); some += x > 0; }
        if (some && some < near_.n) { const Mesh a = mesh_keep(m, &one, near_); one = mesh_keep(m, &one, rest); mesh_add(m, &one, &a); }
    }
    if (swell > 0.f) { V3s n = guise_form_ways(m, &one); for (size_t i = 0; i < one.at.n; i++) one.at.p[i] = add(one.at.p[i], mul(AT(n, i), swell)); }
    return one;
}

/// Its faces that are of one piece, by a list of each piece's.
typedef struct { Box3 box; float area; size_t first, faces; uint32_t mat, fine; } Piece;
LIST(Piece, Pieces);
typedef struct { Pieces of; Ids face; } Parted;
static uint32_t mat_at(const Mesh *of, size_t f) { const Layer *l = mesh_layer(of, "mat"); return l && l->data.kind == OF_U32 ? AT(l->data.u32, f) : 0; }
static Parted told(Mem *m, const Mesh *of) {
    Parted o = {0};
    Ids piece, at = {0};
    const size_t n = guise_form_pieces(m, of, &piece);
    const Layer *fine = mesh_layer(of, "fine");
    SIZED(m, o.of, n);
    FILL(o.of, ((Piece){.box = {{{HUGE_VALF, HUGE_VALF, HUGE_VALF}}, {{-HUGE_VALF, -HUGE_VALF, -HUGE_VALF}}}}));
    for (uint32_t f = 0; f < faces_of(of); f++) {
        Piece *p = &AT(o.of, AT(piece, f));
        const Tri3 t = guise_tone_tri(of, f);
        for (int k = 0; k < 3; k++) { p->box.lo = lower(p->box.lo, t.p[k]); p->box.hi = upper(p->box.hi, t.p[k]); }
        p->area += len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))) * .5f;
        p->faces++;
        p->mat = mat_at(of, f);
        p->fine = fine ? AT(fine->data.u32, f) : 0;
    }
    SIZED(m, at, n);
    size_t sum = 0;
    for (size_t i = 0; i < n; i++) { at.p[i] = (uint32_t)sum; o.of.p[i].first = sum; sum += o.of.p[i].faces; }
    SIZED(m, o.face, sum);
    for (uint32_t f = 0; f < faces_of(of); f++) AT(o.face, at.p[piece.p[f]]++) = f;
    return o;
}
static float long_of(const Piece *p) { const V3 d = sub(p->box.hi, p->box.lo); return mostf(d.c[0], mostf(d.c[1], d.c[2])); }
/// How large it is to the eye: a twig is long, and nothing from ten steps off.
static float seen_of(const Piece *p) { return leastf(long_of(p), 1.6f * sqrtf(p->area)); }
static Mesh one_of(Mem *m, const Mesh *of, const Parted *all, size_t i) {
    const Piece *p = &AT(all->of, i);
    V3s at = {0};
    Tris t = {0};
    Ids had = {0}, now = {0};
    for (size_t k = 0; k < p->faces; k++) {
        const uint32_t f = AT(all->face, p->first + k);
        Tri tri;
        for (size_t c = 0; c < 3; c++) {
            const uint32_t v = AT(of->corners, (size_t)f * 3 + c);
            // A piece's points lie near one another in the list: looked for from the end.
            size_t j = had.n;
            while (j > 0 && had.p[j - 1] != v && had.n - j < 4096) j--;
            if (j > 0 && had.p[j - 1] == v) tri.v[c] = now.p[j - 1];
            else { tri.v[c] = (uint32_t)at.n; PUSH(m, had, v); PUSH(m, now, tri.v[c]); PUSH(m, at, AT(of->at, v)); }
        }
        PUSH(m, t, tri);
    }
    Mesh o = mesh_of_tris(m, at, t);
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    for (size_t k = 0; k < p->faces; k++) PUSH(m, d.u32, mat_at(of, AT(all->face, p->first + k)));
    if (!mesh_set(m, &o, "mat", BY_FACE, &d)) give_up("a material for each face that is not");
    const Layer *kin = mesh_layer(of, "kin");
    if (kin) {
        Data x = {.kind = OF_U32};
        x.u32 = (Ids){0};
        for (size_t k = 0; k < p->faces; k++) PUSH(m, x.u32, AT(kin->data.u32, AT(all->face, p->first + k)));
        if (!mesh_set(m, &o, "kin", BY_FACE, &x)) give_up("a mark for each face that is not");
    }
    return o;
}
/// The least box round a piece, along the way most of its faces look or it is longest: its middle, its ways, how far it goes along each.
typedef struct { V3 at, way[3]; float half[3]; } Crate;
static float crated(const Mesh *of, V3 a, V3 b, Crate *o) {
    const V3 w[3] = {a, b, cross(a, b)};
    float all = 1.f;
    o->at = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 3; k++) {
        float lo = HUGE_VALF, hi = -HUGE_VALF;
        for (size_t i = 0; i < of->at.n; i++) { const float x = dot(of->at.p[i], w[k]); lo = leastf(lo, x); hi = mostf(hi, x); }
        o->way[k] = w[k];
        o->half[k] = (hi - lo) * .5f;
        o->at = add(o->at, mul(w[k], (lo + hi) * .5f));
        all *= mostf(hi - lo, 1e-4f);
    }
    return all;
}
static Crate crate_of(const Mesh *of) {
    // The faces' ways, the largest first, and the way it is longest.
    V3 way[8]; float much[8]; size_t n = 0;
    for (size_t f = 0; f < faces_of(of); f++) {
        const V3 w = face_way(of, f);
        const float a = len(w);
        if (a < 1e-12f) continue;
        const V3 u = mul(w, 1.f / a);
        size_t k = 0;
        while (k < n && fabsf(dot(way[k], u)) < .985f) k++;
        if (k < n) much[k] += a; else if (n < 8) { way[n] = u; much[n] = a; n++; }
    }
    V3 far = v3(0.f, 0.f, 1.f);
    float most_ = 0.f;
    for (size_t i = 0; i < of->at.n; i++) { const V3 d = sub(of->at.p[i], of->at.p[0]); if (len(d) > most_) { most_ = len(d); far = unit(d); } }
    if (n < 8) { way[n] = far; much[n] = 0.f; n++; }
    Crate best = {0}, one;
    float least_ = HUGE_VALF;
    for (size_t i = 0; i < n; i++) for (size_t j = 0; j < n; j++) {
        if (i == j) continue;
        const V3 b = sub(way[j], mul(way[i], dot(way[i], way[j])));
        if (len(b) < .2f) continue;
        const float all = crated(of, way[i], unit(b), &one);
        if (all < least_) { least_ = all; best = one; }
    }
    if (least_ == HUGE_VALF) (void)crated(of, v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), &best);
    return best;
}
static Mesh boxed(Mem *m, const Crate *c, uint32_t mat) {
    static const uint32_t F[12][3] = {{0, 2, 1}, {1, 2, 3}, {4, 5, 6}, {5, 7, 6}, {0, 1, 4}, {1, 5, 4}, {2, 6, 3}, {3, 6, 7}, {0, 4, 2}, {2, 4, 6}, {1, 3, 5}, {3, 7, 5}};
    V3s at = {0};
    Tris t = {0};
    for (int i = 0; i < 8; i++) { V3 p = c->at; for (int k = 0; k < 3; k++) p = add(p, mul(c->way[k], (i >> k & 1 ? 1.f : -1.f) * mostf(c->half[k], 1e-4f))); PUSH(m, at, p); }
    for (int i = 0; i < 12; i++) PUSH(m, t, ((Tri){{SPOT(F, i)[0], SPOT(F, i)[1], SPOT(F, i)[2]}}));
    Mesh o = mesh_of_tris(m, at, t);
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    for (int i = 0; i < 12; i++) PUSH(m, d.u32, mat);
    if (!mesh_set(m, &o, "mat", BY_FACE, &d)) give_up("a material for each face that is not");
    return o;
}
/// All faces of `io` marked as of one thing, by a number: its colour is one, a little other than its neighbour's.
static void numbered(Mem *m, Mesh *io, uint32_t number) {
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    for (size_t f = 0; f < faces_of(io); f++) PUSH(m, d.u32, number);
    if (!mesh_set(m, io, "bit", BY_FACE, &d)) give_up("a number for each face that is not");
}

/// Whether a piece is ground: wide, with no back, and seen from above.
static bool ground_of(const Mesh *a) {
    V3 way = v3(0.f, 0.f, 0.f);
    float area = 0.f;
    for (size_t f = 0; f < faces_of(a); f++) { const V3 w = face_way(a, f); way = add(way, w); area += len(w); }
    return area > 60.f && way.c[2] > .5f * area;
}
/// Ground with fewer faces. Things stand on it: where it is level it stays within `most_` metres of where it was, on a slope within six times that.
static void ground_fewer(Mem *m, const Mesh *a, float most_, unsigned threads, Mesh *out) {
    float off = 4.f * most_;
    for (int turn = 0; turn < 9; turn++, off *= .5f) {
        Mesh b;
        if (!guise_form_near(m, a, off, &b)) continue;
        Mem own;
        mem_open(&own);
        Tri3s t = {0};
        for (uint32_t f = 0; f < faces_of(&b); f++) PUSH(&own, t, guise_tone_tri(&b, f));
        const Bvh tree = bvh_new(&own, t, threads);
        size_t bad = 0;
        const size_t step = faces_of(a) / 6000 + 1;
        for (uint32_t f = 0; f < faces_of(a); f += (uint32_t)step) {
            const Tri3 x = guise_tone_tri(a, f);
            const V3 p = mul(add(x.p[0], add(x.p[1], x.p[2])), 1.f / 3.f), w = face_way(a, f);
            Near near;
            bad += !bvh_nearest(&tree, p, (w.c[2] > .985f * len(w) ? 1.f : 6.f) * most_, &near);
        }
        mem_close(&own);
        if (!bad) { *out = b; return; }
    }
    *out = *a;
}

typedef struct { Mem *m; const Mesh *of; const Parted *all; const Flags *tile; float off, crumb; Mesh *out; bool grow; } Fewer;
static bool shut(Mem *m, const Mesh *of) {
    const EdgeMap e = edges_of(m, of, 1);
    uint32_t two[2];
    for (size_t i = 0; i < e.ends.n; i++) if (!edge_twins(&e, i, two)) return false;
    return true;
}
static void fewer_some(void *of, size_t from, size_t to) {
    const Fewer *q = of;
    for (size_t i = from; i < to; i++) {
        const Piece *p = &AT(q->all->of, i);
        q->out[i] = (Mesh){0};
        if (!p->faces || AT(*q->tile, i) || seen_of(p) < q->crumb) continue;
        Mem own;
        mem_open(&own);
        const Mesh a = one_of(&own, q->of, q->all, i);
        Mesh b;
        // One that is small or thin beside how far off its points may be would come to nothing, or gape where it meets the next.
        double room = 0.;
        for (size_t f = 0; f < faces_of(&a); f++) { const Tri3 t = guise_tone_tri(&a, (uint32_t)f); room += (double)dot(t.p[0], cross(t.p[1], t.p[2])) / 6.; }
        if (p->area > 60.f && ground_of(&a)) { ground_fewer(&own, &a, mostf(.0008f * long_of(p), .02f), 1, &b); MEM_KEEP(q->m, &own, MEM_ROOT(b)); q->out[i] = b; continue; }
        // A strip that lies on something and has no back is as thin as can be.
        const float thick = shut(&own, &a) ? 2.f * (float)fabs(room) / mostf(p->area, 1e-12f) : 0.f;
        if (faces_of(&a) <= 12 || !guise_form_near(&own, &a, (p->fine ? .30f : 1.f) * leastf(q->off, mostf(leastf(seen_of(p) * .05f, .28f * thick), q->off * (thick > 0.f ? .12f : .45f))), &b)) b = a;
        if (q->grow && thick < 1.6f * q->off && thick < .15f * p->area / mostf(long_of(p), 1e-9f)) {
            // A hoop, a strap, a nail's head stands out by less than its neighbours may have moved: it is drawn thicker, or it would sink in.
            const V3s way = guise_form_ways(&own, &b);
            for (size_t k = 0; k < b.at.n; k++) b.at.p[k] = add(b.at.p[k], mul(AT(way, k), q->off * .55f - .3f * thick));
        }
        MEM_KEEP(q->m, &own, MEM_ROOT(b));
        q->out[i] = b;
    }
}
/// Whether something of the thing itself lies close behind a crate: then a wall stays when it goes.
/// `ends`: at both its ends, however much farther; one that reaches past its wall, at a door, is the wall's edge.
static bool backed(const Skin *s, const Crate *c, float deep, bool ends) {
    int k = 0;
    for (int i = 1; i < 3; i++) if (c->half[i] < c->half[k]) k = i;
    for (int side = -1; side <= 1; side += 2) {
        int through = 0;
        for (int i = 0; i < 3; i++) {
            const V3 d = mul(c->way[k], (float)side), from = add(add(c->at, mul(d, c->half[k] * 1.2f)), mul(c->way[(k + 1) % 3], c->half[(k + 1) % 3] * (ends ? .97f : .6f) * (float)(i - 1)));
            Hit h;
            // Something flat and large: another brick is none.
            if (bvh_ray(&s->tree, from, d, ends ? 3.f * deep : deep, &h)) { const Tri3 t = AT(s->tris, h.tri); through += len(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0]))) > 12.f * c->half[(k + 1) % 3] * c->half[(k + 2) % 3]; }
        }
        if (through >= (ends ? 3 : 2)) return true;
    }
    return false;
}
/// Which faces of a figure's clothes nobody sees: they have their own outside close behind them, and are shut in before. Made with few faces they
/// would come to lie outside of it here and there, and a sleeve look torn. Those near a hem, a cuff, an open front are seen and are none.
typedef struct { V3 a, b; } Bone;
LIST(Bone, Bones);
typedef struct { const Skin *s; const Mesh *of; const Bones *bones; Flags *keep; } Unlining;
static Bones bones_of(Mem *m, const Guised *g) {
    Bones o = {0};
    Flags used = {0};
    SIZED(m, used, g->joints.n);
    FILL(used, 0);
    for (size_t i = 0; i < g->hangs.n; i++) { const uint32_t b = g->hangs.p[i].c[0].bone; if (b < used.n) used.p[b] = 1; }
    for (size_t i = 0; i < used.n && i < g->parents.n; i++) { const uint32_t up = g->parents.p[i]; if (up < used.n && used.p[i] && used.p[up]) PUSH(m, o, ((Bone){g->joints.p[up], g->joints.p[i]})); }
    return o;
}
/// From the nearest of its bones to a place.
static V3 off_bone(const Bones *of, V3 p) {
    V3 best = v3(0.f, 0.f, 0.f);
    float least_ = HUGE_VALF;
    for (size_t i = 0; i < of->n; i++) {
        const Bone *b = &of->p[i];
        const V3 way = sub(b->b, b->a), d = sub(p, add(b->a, mul(way, withinf(dot(sub(p, b->a), way) / mostf(dot(way, way), 1e-12f), 0.f, 1.f))));
        if (len(d) < least_) { least_ = len(d); best = d; }
    }
    return unit(best);
}
static void unlined_some(void *of, size_t from, size_t to) {
    const Unlining *q = of;
    for (size_t f = from; f < to; f++) {
        const Tri3 t = guise_tone_tri(q->of, (uint32_t)f);
        const V3 p = mul(add(t.p[0], add(t.p[1], t.p[2])), 1.f / 3.f), w = unit(face_way(q->of, f));
        AT(*q->keep, f) = 1;
        Hit h;
        if (len(w) < .5f || !bvh_ray(&q->s->tree, add(p, mul(w, -4e-4f)), mul(w, -1.f), .02f, &h)) continue;
        const Tri3 b = AT(q->s->tris, h.tri);
        if (dot(cross(sub(b.p[1], b.p[0]), sub(b.p[2], b.p[0])), w) > 0.f) continue;
        const V3 u = unit(cross(w, fabsf(w.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(w, u);
        int in = 0, near = 0;
        for (int k = 0; k < 48; k++) {
            const float up = 1.f - ((float)k + .5f) / 48.f * .85f, out = sqrtf(1.f - up * up), turn = 2.3999632f * (float)k;
            if (!bvh_ray(&q->s->tree, add(p, mul(w, 1e-3f)), add(mul(w, up), add(mul(u, out * cosf(turn)), mul(v, out * sinf(turn)))), 2.f, &h)) continue;
            in++;
            near += h.t * up < .012f;
        }
        // What has something lying right on it, and does not look towards the bone in it, is an outside under a pocket, a strip of buttons, the next
        // lock of hair: without it one would see in beside that.
        AT(*q->keep, f) = in < 46 || (near > 6 && dot(off_bone(q->bones, p), w) > -.3f);
    }
}
static Mesh unlined(Mem *m, const Skin *s, const Mesh *of, unsigned threads) {
    Flags keep = {0};
    SIZED(m, keep, faces_of(of));
    const Bones bones = bones_of(m, s->g);
    Unlining q = {s, of, &bones, &keep};
    share(keep.n, 256, threads, unlined_some, &q);
    return mesh_keep(m, of, keep);
}
typedef struct { const Skin *s; const Bones *bones; const Flags *wide; Floats *deep; } Covering;
static void covered_some(void *of, size_t from, size_t to) {
    const Covering *q = of;
    for (size_t k = from; k < to; k++) {
        const uint32_t f = AT(q->s->face, k);
        const Tri3 t = AT(q->s->tris, k);
        const V3 p = mul(add(t.p[0], add(t.p[1], t.p[2])), 1.f / 3.f), w = unit(cross(sub(t.p[1], t.p[0]), sub(t.p[2], t.p[0])));
        AT(*q->deep, k) = 0.f;
        Hit h;
        // Something else that is worn lies over it. Locks of hair lie as they lie.
        if (len(w) < .5f || !AT(*q->wide, AT(*q->s->part, f)) || dot(off_bone(q->bones, p), w) < .1f || !bvh_ray(&q->s->tree, add(p, mul(w, 5e-4f)), w, .04f, &h) || AT(*q->s->part, AT(q->s->face, h.tri)) == AT(*q->s->part, f) || !AT(*q->wide, AT(*q->s->part, AT(q->s->face, h.tri)))) continue;
        const V3 u = unit(cross(w, fabsf(w.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(w, u);
        int in = 0;
        for (int i = 0; i < 24; i++) {
            const float up = 1.f - ((float)i + .5f) / 24.f * .85f, out = sqrtf(1.f - up * up), turn = 2.3999632f * (float)i;
            in += bvh_ray(&q->s->tree, add(p, mul(w, 5e-4f)), add(mul(w, up), add(mul(u, out * cosf(turn)), mul(v, out * sinf(turn)))), 2.f, &h);
        }
        AT(*q->deep, k) = .012f * withinf(((float)in / 24.f - .70f) / .25f, 0.f, 1.f);
    }
}
void guise_form_covered(Mem *m, const Skin *s, const Mesh *io, unsigned threads, Floats *out) {
    *out = (Floats){0};
    SIZED(m, *out, io->at.n);
    FILL(*out, 0.f);
    const Layer *kin = mesh_layer(io, "kin");
    if (!s->part || !kin || !s->g->hangs.n || !s->tris.n) return;
    Mem own;
    mem_open(&own);
    const Bones bones = bones_of(&own, s->g);
    Floats deep = {0};
    SIZED(&own, deep, s->tris.n);
    uint32_t last = 0;
    for (size_t k = 0; k < deep.n; k++) { const uint32_t p = AT(*s->part, AT(s->face, k)); last = p > last ? p : last; }
    Floats area = {0};
    Flags wide = {0};
    SIZED(&own, area, (size_t)last + 1);
    SIZED(&own, wide, area.n);
    FILL(area, 0.f);
    float all = 0.f;
    for (size_t k = 0; k < deep.n; k++) { const Tri3 *t = &s->tris.p[k]; const float a = len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); AT(area, AT(*s->part, AT(s->face, k))) += a; all += a; }
    for (size_t p = 0; p < wide.n; p++) wide.p[p] = area.p[p] > .03f * all;
    Covering q = {s, &bones, &wide, &deep};
    share(deep.n, 256, threads, covered_some, &q);
    Ids of = {0}, many = {0};
    SIZED(&own, of, io->at.n);
    FILL(of, 0);
    uint32_t most_ = 0;
    for (size_t f = 0; f < faces_of(io); f++) { const uint32_t k = AT(kin->data.u32, f); most_ = k > most_ ? k : most_; for (size_t c = 0; c < 3; c++) AT(of, AT(io->corners, f * 3 + c)) = k; }
    SIZED(&own, many, (size_t)most_ + 1);
    FILL(many, 0);
    for (size_t k = 0; k < deep.n; k++) { const uint32_t p = AT(*s->part, AT(s->face, k)) + 1; if (p <= most_ && deep.p[k] > 0.f) many.p[p]++; }
    // Each part by itself: a place of it may have come to lie nearer to what is over it.
    for (uint32_t p = 1; p <= most_; p++) {
        if (many.p[p] < 20) continue;
        Mem one;
        mem_open(&one);
        Tri3s t = {0}; Ids from = {0};
        for (uint32_t k = 0; k < deep.n; k++) if (AT(*s->part, AT(s->face, k)) + 1 == p) { PUSH(&one, t, s->tris.p[k]); PUSH(&one, from, k); }
        const Bvh tree = bvh_new(&one, t, threads);
        for (size_t i = 0; i < of.n; i++) { Near near; if (of.p[i] == p && bvh_nearest(&tree, io->at.p[i], 1e3f, &near)) out->p[i] = deep.p[from.p[near.tri]]; }
        mem_close(&one);
    }
    mem_close(&own);
}
const char *guise_form_low(Mem *m, Skin *s, float most_, float crumb, float swell, unsigned threads, Mesh *out) {
    Mesh one = guise_form_solid(m, s, SLOT_SOLID, swell);
    if (s->g->hangs.n && faces_of(&one)) one = unlined(m, s, &one, threads);
    *out = one;
    if (!faces_of(&one)) return NULL;
    const Parted all = told(m, &one);
    const size_t n = all.of.n;
    const float large = size_of(&one);
    // Bricks, tiles, shingles, boards by the hundred: each the box it nearly is.
    Ids many = {0};
    Flags tile = {0};
    SIZED(m, many, s->slots.n + 1);
    FILL(many, 0);
    SIZED(m, tile, n);
    float widest = 0.f;
    for (size_t i = 0; i < n; i++) widest = mostf(widest, long_of(&all.of.p[i]));
    for (size_t i = 0; i < n; i++) if (long_of(&all.of.p[i]) < .16f * large) AT(many, all.of.p[i].mat)++;
    size_t tiles = 0;
    // Not what a box is a poor likeness of, such as a branch with its twigs: its skin is small beside the box's.
    for (size_t i = 0; i < n; i++) {
        const Piece *a = &all.of.p[i];
        if (s->g->hangs.n || long_of(a) >= .16f * large || AT(many, a->mat) <= 90) continue;
        Mem own;
        mem_open(&own);
        const Mesh is = one_of(&own, &one, &all, i);
        const Crate c = crate_of(&is);
        tile.p[i] = a->area > .42f * 8.f * (c.half[0] * c.half[1] + c.half[1] * c.half[2] + c.half[2] * c.half[0]);
        mem_close(&own);
    }
    for (size_t i = 0; i < n; i++) { tile.p[i] = tile.p[i] && !s->g->hangs.n && long_of(&all.of.p[i]) < .16f * large && AT(many, all.of.p[i].mat) > 90; tiles += tile.p[i]; }
    LIST(Mesh, Meshes);
    Meshes made = {0};
    SIZED(m, made, n);
    // No farther from what it was than is seen at a glance; coarser until it is as few as asked.
    float off = large * .0045f;
    size_t sum = 0;
    for (int turn = 0; turn < 7; turn++) {
        Fewer q = {m, &one, &all, &tile, off, leastf(crumb, .3f * widest), made.p, !s->g->hangs.n};
        share(n, 1, threads, fewer_some, &q);
        sum = 0;
        for (size_t i = 0; i < n; i++) sum += faces_of(&made.p[i]);
        if ((float)sum <= most_ || off > .011f * large) break;
        off *= 1.45f;
    }
    Mesh o = {0};
    PUSH(m, o.from, 0);
    uint32_t bit = 1;
    for (size_t i = 0; i < n; i++) if (faces_of(&made.p[i])) { numbered(m, &made.p[i], 0); mesh_add(m, &o, &made.p[i]); }
    if (tiles) {
        // Where there is a wall behind them a few of them say what it is built of, and the wall has their colour: how many, by how much there is left.
        const float room = mostf(most_ * 1.5f - (float)sum, most_ * .5f) / 12.f, keep = withinf(room / (float)tiles, .10f, 1.f);
        for (size_t i = 0; i < n; i++) {
            if (!tile.p[i]) continue;
            Mem own;
            mem_open(&own);
            const Mesh a = one_of(&own, &one, &all, i);
            Crate c = crate_of(&a);
            const float deep = .03f + 1.5f * leastf(c.half[0], leastf(c.half[1], c.half[2]));
            bool stays = true;
            if (keep < 1.f && backed(s, &c, deep, false) && backed(s, &c, deep, true)) { s->over = mostf(s->over, withinf(4.f * deep, .02f, .3f)); stays = chance01((uint32_t)i * 2654435761u + 5u) < keep; }
            Mesh b = {0};
            if (stays) { b = boxed(&own, &c, all.of.p[i].mat); numbered(&own, &b, bit++); }
            if (stays) mesh_add(m, &o, &b);
            mem_close(&own);
        }
    }
    *out = o;
    return NULL;
}

// ---- kneaded
typedef struct { const Skin *s; const Cells *c; Floats *d; float cell; V3 lo; } Depths;
static void depth_rows(void *of, size_t from, size_t to) {
    const Depths *q = of;
    for (size_t z = from; z < to; z++) for (size_t y = 0; y < q->c->n[1]; y++) for (size_t x = 0; x < q->c->n[0]; x++) {
        const size_t at = guise_cells_at(q->c, x, y, z);
        const V3 p = add(q->lo, v3(((float)x + .5f) * q->cell, ((float)y + .5f) * q->cell, ((float)z + .5f) * q->cell));
        Near near;
        const float d = bvh_nearest(&q->s->tree, p, 3.f * q->cell, &near) ? near.d : 3.f * q->cell;
        // What is thinner than a finger is pinched as thick as one.
        AT(*q->d, at) = leastf(AT(q->c->in, at) ? -d : d, d - 1.1f * q->cell);
    }
}
/// What no hand could reach into: a barrel, a crate of boards. A kneaded one is solid.
static Flags filled(Mem *m, const Skin *s, const Cells *c, unsigned threads) {
    Floats d = {0};
    Flags out = {0}, reached = {0};
    Ids todo = {0};
    SIZED(m, d, c->in.n);
    SIZED(m, out, c->in.n);
    SIZED(m, reached, c->in.n);
    FILL(out, 0);
    FILL(reached, 0);
    Cells none = *c;
    Flags empty = {0};
    SIZED(m, empty, c->in.n);
    FILL(empty, 0);
    none.in = empty;
    Depths q = {s, &none, &d, c->cell, c->lo};
    share(c->n[2], 1, threads, depth_rows, &q);
    // `d` has the skin a cell thick already: a gap of two cells more is none.
    const float gap = 1.3f * c->cell;
    PUSH(m, todo, 0);
    reached.p[0] = 1;
    while (todo.n) {
        const uint32_t at = todo.p[--todo.n];
        const size_t p[3] = {at % c->n[0], at / c->n[0] % c->n[1], at / c->n[0] / c->n[1]};
        for (int a = 0; a < 3; a++) for (int side = -1; side <= 1; side += 2) {
            size_t n[3] = {p[0], p[1], p[2]};
            if ((side < 0 && !n[a]) || (side > 0 && n[a] + 1 >= c->n[a])) continue;
            n[a] = side < 0 ? n[a] - 1 : n[a] + 1;
            const size_t to = guise_cells_at(c, n[0], n[1], n[2]);
            if (reached.p[to] || AT(c->in, to) || d.p[to] < gap) continue;
            reached.p[to] = 1;
            PUSH(m, todo, (uint32_t)to);
        }
    }
    // Shut in: not come to, and not merely close to a skin that was.
    for (size_t at = 0; at < out.n; at++) {
        if (reached.p[at]) continue;
        const int64_t p[3] = {(int64_t)(at % c->n[0]), (int64_t)(at / c->n[0] % c->n[1]), (int64_t)(at / c->n[0] / c->n[1])};
        bool near = false;
        for (int64_t z = -4; z <= 4 && !near; z++) for (int64_t y = -4; y <= 4 && !near; y++) for (int64_t x = -4; x <= 4 && !near; x++) {
            const int64_t i = p[0] + x, j = p[1] + y, k = p[2] + z;
            if (x * x + y * y + z * z > 14) continue;
            near = i < 0 || j < 0 || k < 0 || (size_t)i >= c->n[0] || (size_t)j >= c->n[1] || (size_t)k >= c->n[2] || AT(reached, guise_cells_at(c, (size_t)i, (size_t)j, (size_t)k));
        }
        out.p[at] = !near;
    }
    return out;
}
static void soften(Floats d, const size_t n[3], int times, Mem *m) {
    // The mean of each three along each way, over and over: near enough to a bell.
    Floats row = {0};
    for (int t = 0; t < times; t++) for (int a = 0; a < 3; a++) {
        const size_t step = a == 0 ? 1 : a == 1 ? n[0] : n[0] * n[1], many = n[a], u = a == 0 ? n[1] : n[0], v = a == 2 ? n[1] : n[2];
        const size_t su = a == 0 ? n[0] : 1, sv = a == 2 ? n[0] : n[0] * n[1];
        SIZED(m, row, many);
        for (size_t j = 0; j < v; j++) for (size_t i = 0; i < u; i++) {
            float *p = SPAN(d, i * su + j * sv, (many - 1) * step + 1);
            for (size_t k = 0; k < many; k++) row.p[k] = p[k * step];
            for (size_t k = 1; k + 1 < many; k++) p[k * step] = .25f * row.p[k - 1] + .5f * row.p[k] + .25f * row.p[k + 1];
        }
    }
}
/// Each point to the middle of those round it, over and over; a rim stays where it is, and so does what is level: something stands there.
static void eased(Mem *m, Mesh *io, int times, unsigned threads) {
    const EdgeMap e = edges_of(m, io, threads);
    Flags rim = {0};
    Floats many = {0};
    V3s sum = {0};
    SIZED(m, rim, io->at.n); SIZED(m, many, io->at.n); SIZED(m, sum, io->at.n);
    FILL(rim, 0);
    uint32_t two[2];
    for (size_t i = 0; i < e.ends.n; i++) if (!edge_twins(&e, i, two)) AT(rim, e.ends.p[i].v[0]) = AT(rim, e.ends.p[i].v[1]) = 1;
    Flags level = {0};
    SIZED(m, level, io->at.n);
    FILL(level, 1);
    for (size_t f = 0; f < faces_of(io); f++) { const V3 w = face_way(io, f); if (w.c[2] < .985f * len(w)) for (size_t k = 0; k < 3; k++) AT(level, AT(io->corners, f * 3 + k)) = 0; }
    for (size_t i = 0; i < io->at.n; i++) AT(rim, i) |= level.p[i];
    for (int t = 0; t < times; t++) {
        FILL(many, 0.f);
        FILL(sum, v3(0.f, 0.f, 0.f));
        for (size_t i = 0; i < e.ends.n; i++) for (int k = 0; k < 2; k++) {
            const uint32_t a = e.ends.p[i].v[k], b = e.ends.p[i].v[1 - k];
            AT(sum, a) = add(AT(sum, a), AT(io->at, b));
            AT(many, a) += 1.f;
        }
        for (size_t i = 0; i < io->at.n; i++) if (!rim.p[i] && many.p[i] > 0.f) io->at.p[i] = add(mul(io->at.p[i], .4f), mul(sum.p[i], .6f / many.p[i]));
    }
}
/// Ground, a sail: a wide sheet with no back fills no cells. It is thumbed as it lies: its own points, thinned, and moved by what a hand would.
/// `rest`: `s` without it.
static bool sheeted(Mem *m, const Skin *s, float cell, float soft, uint32_t seed, unsigned threads, Skin *rest, Mesh *out) {
    Mem own;
    mem_open(&own);
    const Mesh of = guise_form_solid(&own, s, SLOT_SOLID, 0.f);
    const Parted all = told(&own, &of);
    Mesh o = {0};
    Tri3s left = {0};
    bool any = false;
    for (size_t i = 0; i < all.of.n; i++) {
        const Piece *p = &all.of.p[i];
        V3 way = v3(0.f, 0.f, 0.f);
        for (size_t k = 0; k < p->faces; k++) way = add(way, face_way(&of, AT(all.face, p->first + k)));
        if (p->area < 900.f * cell * cell || len(way) < .5f * p->area) { for (size_t k = 0; k < p->faces; k++) PUSH(m, left, guise_tone_tri(&of, AT(all.face, p->first + k))); continue; }
        Mesh a = one_of(&own, &of, &all, i), b;
        eased(&own, &a, 6, threads);
        if (ground_of(&a)) ground_fewer(&own, &a, mostf(.0004f * long_of(p), .02f), threads, &b);
        else if (!guise_form_near(&own, &a, cell * .35f, &b)) b = a;
        const V3s to = guise_form_ways(&own, &b);
        const float thumb = leastf(soft * .30f, .015f);         // what stands on it is to stand on it still
        for (size_t k = 0; k < b.at.n; k++) b.at.p[k] = add(b.at.p[k], mul(AT(to, k), thumb * (noise_smooth(mul(b.at.p[k], .35f / (soft + 2.f * cell)), seed, (Wrap){{0, 0, 0}}) - .5f)));
        b.layers = (Layers){0};
        if (any) mesh_add(&own, &o, &b); else o = b;
        any = true;
    }
    if (any) {
        *rest = *s;
        rest->tris = left;
        if (left.n) rest->tree = bvh_new(m, left, threads);
        // Which face each is of the thing is asked of `s`, not here.
        rest->face = (Ids){0};
        for (size_t i = 0; i < left.n; i++) PUSH(m, rest->face, 0);
        *out = o;
        MEM_KEEP(m, &own, MEM_ROOT(*out));
    }
    mem_close(&own);
    return any;
}
const char *guise_form_clay(Mem *m, const Skin *s, float cell, float soft, size_t tris, float swell, uint32_t seed, unsigned threads, Mesh *out) {
    *out = (Mesh){0};
    if (!s->tris.n) return NULL;
    Skin rest;
    Mesh sheets;
    const bool wide = sheeted(m, s, cell, soft, seed, threads, &rest, &sheets);
    if (wide) {
        s = &rest;
        if (faces_of(&sheets) > 6 * tris) { Mesh low; if (guise_form_fewer(m, &sheets, 6 * tris, &low)) sheets = low; sheets.layers = (Layers){0}; }
        if (!s->tris.n) { *out = sheets; return NULL; }
    }
    Cells c = guise_cells_of(m, s, cell, 4, .6f, threads);
    const Flags whole_ = filled(m, s, &c, threads);
    Floats d = {0};
    SIZED(m, d, c.in.n);
    Depths q = {s, &c, &d, cell, c.lo};
    share(c.n[2], 1, threads, depth_rows, &q);
    for (size_t i = 0; i < d.n; i++) if (AT(whole_, i)) d.p[i] = -3.f * cell;
    soften(d, c.n, (int)withinf(soft / cell * 2.f, 1.f, 24.f), m);
    // Thumbs were on it: shallow, a few of them across a hand's width; and it stands a little fuller than what it is made after.
    for (size_t z = 0; z < c.n[2]; z++) for (size_t y = 0; y < c.n[1]; y++) for (size_t x = 0; x < c.n[0]; x++) {
        const size_t at = guise_cells_at(&c, x, y, z);
        const V3 p = add(c.lo, v3((float)x * cell, (float)y * cell, (float)z * cell));
        const float big = noise_smooth(mul(p, .35f / (soft + 2.f * cell)), seed, (Wrap){{0, 0, 0}});
        AT(d, at) -= swell + soft * .30f * (big - .5f);
    }
    const Grid g0 = grid_filled(c.n, add(c.lo, v3(cell * .5f, cell * .5f, cell * .5f)), cell, d);
    Grid g = g0;
    Net net = grid_net(m, &g, true, threads);
    net_drop_crumbs(m, &net, 24);
    if (!net.tris.n && wide) { *out = sheets; return NULL; }
    if (!net.tris.n) return "nothing of it is as large as a lump of clay: say a smaller cell= for look()";
    net_eased(m, &net, 2, threads);
    Mesh all = net_mesh(m, &net);
    all.layers = (Layers){0};
    if (faces_of(&all) > tris) { Mesh low = net_thin(m, &all, tris, false, threads); if (faces_of(&low)) all = low; }
    all.layers = (Layers){0};
    if (wide) mesh_add(m, &all, &sheets);
    *out = all;
    return NULL;
}
