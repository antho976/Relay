// What this part does to meshes, edges and shares; the last of src/rig/dress.rs in C, and what of make.rs and wear.rs it leans on.
#include "dress/in.h"
#include "rig/motion.h"

Tris dress_tris(Mem *m, const Mesh *mesh) {
    Tris o = {0};
    SIZED(m, o, mesh_tris(mesh));
    o.n = 0;
    for (size_t f = 0; f < faces_of(mesh); f++) {
        uint32_t a = AT(mesh->from, f), b = AT(mesh->from, f + 1);
        for (uint32_t k = a + 2; k < b; k++) PUSH(m, o, (Tri){{AT(mesh->corners, a), AT(mesh->corners, k - 1), AT(mesh->corners, k)}});
    }
    return o;
}
Ids dress_layer(const Mesh *mesh, const char *name) {
    const Layer *l = mesh_layer(mesh, name);
    return l && l->data.kind == OF_U32 ? l->data.u32 : (Ids){0};
}
float dress_size(Mem *m, const Figure *f) {
    float k = motion_size(f, rig_stands(m, f));
    return k > 1.35f ? k : leastf(k, 1.f);
}
Figure dress_part(Mem *m, const Figure *f, Flags keep) {
    Figure o = *f;
    const Mesh *old = &f->mesh;
    o.mesh = mesh_keep(m, old, keep);
    o.skin = (Hangs){0};
    SIZED(m, o.skin, o.mesh.at.n);
    FILL(o.skin, rig_whole(0));
    size_t at = 0;
    for (size_t t = 0; t < keep.n; t++) {
        if (!keep.p[t]) continue;
        for (uint32_t c = AT(old->from, t); c < AT(old->from, t + 1); c++, at++) AT(o.skin, AT(o.mesh.corners, at)) = AT(f->skin, AT(old->corners, c));
    }
    o.morphs = (Morphs){0};
    o.loose = 0;
    return o;
}
Hangs dress_hangs(Mem *m, const SharesList *w) {
    Hangs o = {0};
    SIZED(m, o, w->n);
    for (size_t i = 0; i < w->n; i++) o.p[i] = rig_hang(SAME_OF(m, w->p[i]));
    return o;
}

// ---- edges
LIST(uint64_t, Longs);
Edges dress_hems(Mem *m, Tris tris) {
    Keyeds k = {0}, spare = {0};
    SIZED(m, k, tris.n * 3);
    for (size_t t = 0; t < tris.n; t++) for (size_t s = 0; s < 3; s++) k.p[t * 3 + s] = (Keyed){side_key(tris.p[t].v[s], tris.p[t].v[(s + 1) % 3]), (uint32_t)(t * 3 + s)};
    sort_keyed(m, &k, &spare, 1);
    Longs way = {0};
    for (size_t i = 0; i < k.n; i++) {
        if ((i && k.p[i - 1].key == k.p[i].key) || (i + 1 < k.n && k.p[i + 1].key == k.p[i].key)) continue;
        Tri t = AT(tris, k.p[i].v / 3);
        PUSH(m, way, way_key(t.v[k.p[i].v % 3], t.v[(k.p[i].v + 1) % 3]));
    }
    if (way.n) sort_numbers(way.p, way.n);
    Edges o = {0};
    SIZED(m, o, way.n);
    for (size_t i = 0; i < way.n; i++) o.p[i] = (Edge){{(uint32_t)(way.p[i] >> 32), (uint32_t)way.p[i]}};
    return o;
}
Ids dress_rim(Mem *m, Tris tris) {
    Edges e = dress_hems(m, tris);
    Ids o = {0};
    SIZED(m, o, e.n * 2);
    for (size_t i = 0; i < e.n; i++) { o.p[i * 2] = e.p[i].v[0]; o.p[i * 2 + 1] = e.p[i].v[1]; }
    id_set(&o);
    return o;
}
IdsList dress_round(Mem *m, Tris tris, size_t n) {
    IdsList near = {0};
    Ids many = {0};
    ZEROES(m, near, n);
    ZEROES(m, many, n);
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) AT(many, tris.p[t].v[k]) += 2;
    for (size_t v = 0; v < n; v++) if (many.p[v]) { SIZED(m, near.p[v], many.p[v]); near.p[v].n = 0; }
    for (size_t t = 0; t < tris.n; t++) for (int k = 0; k < 3; k++) { Ids *l = &AT(near, tris.p[t].v[k]); PUSH(m, *l, tris.p[t].v[(k + 1) % 3]); PUSH(m, *l, tris.p[t].v[(k + 2) % 3]); }
    for (size_t v = 0; v < n; v++) id_set(&near.p[v]);
    return near;
}

// ---- shares
static int heavier(const void *a, const void *b) {
    const Share *x = a, *y = b;
    int32_t p = rank(x->by), q = rank(y->by);
    return p != q ? (p < q) - (p > q) : (x->bone > y->bone) - (x->bone < y->bone);
}
Shares dress_most(Shares w, size_t n) {
    if (w.n > 1) qsort(w.p, w.n, sizeof *w.p, heavier);
    if (w.n > n) w.n = n;
    float s = mostf(shares_sum(&w), 1e-9f);
    for (size_t i = 0; i < w.n; i++) w.p[i].by /= s;
    return w;
}
/// The four shares that weigh most, each less the fifth: then one that comes in as another goes out does so from nothing. The bigger shares
/// are made a little bigger first: where five weigh nearly alike, what is left of them after that is all noise.
Shares dress_four(Shares w) {
    for (size_t i = 0; i < w.n; i++) w.p[i].by = powf(w.p[i].by, 1.2f);
    if (w.n > 1) qsort(w.p, w.n, sizeof *w.p, heavier);
    if (w.n > 4) {
        // Five alike would leave nothing.
        float less = leastf(w.p[4].by, w.p[0].by * 0.98f);
        for (size_t i = 0; i < w.n; i++) w.p[i].by = mostf(w.p[i].by - less, 0.f);
    }
    return dress_most(w, 4);
}
Ats dress_back(Mem *m, const Figure *f) {
    Words names = moved_plains(m, f);
    Ats o = {0};
    size_t j = moved_find(names, "pelvis");
    if (j != NO_BONE) PUSH(m, o, j);
    for (int i = 1; i < 10; i++) if ((j = moved_find(names, rig_words(m, "spine_%02d", i))) != NO_BONE) PUSH(m, o, j);
    return o;
}
/// Shares of at most `n` bones. Bones of the back that lie next to each other move nearly alike, so the least of them goes to those beside it
/// before a limb's share is left out: an armpit hangs on three of the back, the collar bone and the arm, and without the arm it tears.
typedef struct { size_t place, i; } OnBack;
LIST(OnBack, OnBacks);
Shares dress_few(Mem *m, Shares w, size_t n, Ats back) {
    OnBacks on = {0};
    while (w.n > n) {
        on.n = 0;
        for (size_t p = 0; p < back.n; p++) for (size_t i = 0; i < w.n; i++) if (w.p[i].bone == back.p[p]) PUSH(m, on, (OnBack){p, i});
        if (on.n < 2) break;
        size_t k = 0;
        for (size_t a = 1; a < on.n; a++) if (rank(AT(w, on.p[a].i).by) < rank(AT(w, on.p[k].i).by)) k = a;
        size_t i = on.p[k].i;
        float x = AT(w, i).by;
        if (k > 0 && k + 1 < on.n) {
            OnBack a = on.p[k - 1], b = on.p[k + 1];
            float t = (float)(on.p[k].place - a.place) / (float)(b.place - a.place);
            AT(w, a.i).by += x * (1.f - t);
            AT(w, b.i).by += x * t;
        } else if (k > 0) AT(w, on.p[k - 1].i).by += x;
        else AT(w, on.p[k + 1].i).by += x;
        for (size_t a = i; a + 1 < w.n; a++) w.p[a] = w.p[a + 1];
        w.n--;
    }
    return dress_most(w, n);
}

typedef struct { Mem *m; const IdsList *near; const SharesList *own, *was; SharesList *now; Floats keep; } Holding;
static void hold_some(void *of, size_t from, size_t to) {
    Holding *h = of;
    for (size_t v = from; v < to; v++) {
        const Ids *n = &AT(*h->near, v);
        const Shares *own = &AT(*h->own, v);
        Shares *out = &AT(*h->now, v);
        out->n = 0;
        if (!n->n) { for (size_t i = 0; i < own->n; i++) PUSH(h->m, *out, own->p[i]); continue; }
        float keep = AT(h->keep, v), all = 1.f / (1.f + keep), each = all / (float)n->n;
        for (size_t k = 0; k < n->n; k++) { const Shares *w = &AT(*h->was, n->p[k]); for (size_t i = 0; i < w->n; i++) share_more(h->m, out, w->p[i].bone, w->p[i].by * each); }
        for (size_t i = 0; i < own->n; i++) share_more(h->m, out, own->p[i].bone, own->p[i].by * (keep * all));
        size_t left = 0;
        for (size_t i = 0; i < out->n; i++) if (out->p[i].by > 1e-4f) out->p[left++] = out->p[i];
        out->n = left;
    }
}
/// Weights evened out along a sheet, each point holding on to its own by `keep`: 0 not at all, 1 as much as to all round it together.
SharesList dress_held(Mem *m, const IdsList *near, SharesList from, Floats keep, size_t times, unsigned threads) {
    SharesList own = {0}, a = {0}, b = {0};
    SIZED(m, own, from.n);
    ZEROES(m, a, from.n);
    ZEROES(m, b, from.n);
    for (size_t v = 0; v < from.n; v++) {
        Shares w = SAME_OF(m, from.p[v]);
        float s = mostf(shares_sum(&w), 1e-9f);
        for (size_t i = 0; i < w.n; i++) w.p[i].by /= s;
        own.p[v] = w;
        a.p[v] = SAME_OF(m, w);
    }
    for (size_t t = 0; t < times; t++) {
        Holding h = {m, near, &own, &a, &b, keep};
        share(own.n, 256, threads, hold_some, &h);
        SharesList c = a; a = b; b = c;
    }
    return a;
}
typedef struct { Mem *m; const RideWith *with; const SharesList *w; SharesList out; } Riding;
static void ride_some(void *of, size_t from, size_t to) {
    Riding *r = of;
    for (size_t v = from; v < to; v++) {
        const RideShares *s = &AT(*r->with, v);
        for (size_t i = 0; i < s->n; i++) {
            float by = SPOT(s->c, i).by;
            if (!(by > 0.f)) continue;
            const Shares *w = &AT(*r->w, s->c[i].v);
            for (size_t k = 0; k < w->n; k++) share_more(r->m, &AT(r->out, v), w->p[k].bone, by * w->p[k].by);
        }
    }
}
/// The weights of what goes along with a sheet of few points, each by a few of its points.
SharesList dress_ridden(Mem *m, const RideWith *with, const SharesList *w, unsigned threads) {
    Riding r = {.m = m, .with = with, .w = w};
    ZEROES(m, r.out, with->n);
    share(with->n, 512, threads, ride_some, &r);
    return r.out;
}
