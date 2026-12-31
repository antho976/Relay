// The last files looked at, unpacked: a look at one that has not changed reads nothing, and of one that has only the pictures that are new.
#include "onlook/in.h"
#include "model/npz.h"
#include "other/blake3/blake3.h"
#include "probe/probe.h"
#include "view/folder.h"

void onlook_lap(Onlook *o, const char *what) {
    const double now = shoot_now(), took = now - o->since;
    o->since = now;
    for (size_t i = 0; i < o->laps.n; i++) if (!strcmp(o->laps.p[i].what, what)) { o->laps.p[i].secs += took; return; }
    PUSH(o->m, o->laps, ((OnlookLap){what, took}));
}
OnlookKept *onlook_kept(Mem *m) {
    size_t cap = 0;
    OnlookKept *k = mem_grow(m, NULL, &cap, 1, sizeof *k);
    if (pthread_mutex_init(&k->lock, NULL)) give_up("no lock to be had");
    return k;
}
static void gone(OnlookModel *a) { if (a->is) mem_close(&a->mem); if (a->combed) mem_close(&a->comb); *a = (OnlookModel){0}; }
void onlook_let(OnlookKept *k) {
    pthread_mutex_lock(&k->lock);
    for (size_t i = 0; i < ONLOOK_MODELS; i++) gone(&SPOT(k->of, i));
    pthread_mutex_unlock(&k->lock);
}
static void key_of(const void *p, size_t n, uint8_t out[32]) {
    blake3_hasher h;
    blake3_hasher_init(&h);
    if (n) blake3_hasher_update(&h, p, n);
    blake3_hasher_finalize(&h, out, 32);
}
static double near_(float x, double by) { return round((double)x * by) / by + 0.; }
const char *onlook_place(Mem *m, const OnlookModel *a, V3 p) {
    const double by = a->big < 5.f ? 1e3 : 1e2;
    return SAY("[%g, %g, %g]", near_(p.c[0], by), near_(p.c[1], by), near_(p.c[2], by));
}

// ---- its pictures, side by side
typedef struct { Mem *m; const LookImages *all; Ids which; LookSeen *to; } Unpacking;
static void unpack_some(void *of, size_t from, size_t to) {
    Unpacking *u = of;
    for (size_t i = from; i < to; i++) {
        const LookImage *f = &AT(*u->all, AT(u->which, i));
        Mem own;
        Picture *p, got;
        const char *why;
        mem_open(&own);
        // One that cannot be read is told of by who lays it on (look_of), which tries again.
        if (look_picture(&own, f->p, f->n, &got, &why)) {
            size_t one = 0;
            p = mem_grow(&own, NULL, &one, 1, sizeof *p);
            *p = got;
            MEM_KEEP(u->m, &own, MEM_ROOT(p));
            u->to[i].is = p;
        } else mem_close(&own);
    }
}
static const Picture *same_of(Mem *m, const Picture *was) {
    size_t one = 0;
    Rgbas px = {0};
    Picture *p = mem_grow(m, NULL, &one, 1, sizeof *p);
    SIZED(m, px, was->wide * was->high);
    copy(px.p, was->px, px.n * sizeof *px.p);
    *p = (Picture){.wide = was->wide, .high = was->high, .px = px.p};
    return p;
}
/// All a file's pictures, each once. Those `old` has are not unpacked again.
static void unpacked(OnlookModel *a, const OnlookModel *old, unsigned threads) {
    Mem *m = &a->mem;
    const LookImages *all = &a->f.look.images;
    Unpacking u = {.m = m, .all = all};
    struct LookSeens new_ = {0};
    for (size_t i = 0; i < all->n; i++) {
        LookSeen s = {0};
        bool had = false;
        key_of(all->p[i].p, all->p[i].n, s.key);
        for (size_t k = 0; k < a->seen.n && !had; k++) had = !memcmp(a->seen.p[k].key, s.key, 32);
        for (size_t k = 0; k < new_.n && !had; k++) had = !memcmp(new_.p[k].key, s.key, 32);
        if (had) continue;
        for (size_t k = 0; old && k < old->seen.n && !s.is; k++) if (!memcmp(old->seen.p[k].key, s.key, 32)) s.is = same_of(m, old->seen.p[k].is);
        if (s.is) PUSH(m, a->seen, s); else { PUSH(m, u.which, (uint32_t)i); PUSH(m, new_, s); }
    }
    u.to = new_.p;
    share(new_.n, 1, threads, unpack_some, &u);
    for (size_t i = 0; i < new_.n; i++) if (new_.p[i].is) PUSH(m, a->seen, new_.p[i]);
}

// ---- its parts by their names
/// A file's nodes, where it has more than one that is seen: what whoever made it calls its parts.
static void named(OnlookModel *a, const ProbeFile *f) {
    Mem *m = &a->mem;
    const Mesh *s = a->body.mesh;
    const size_t n = s->corners.n / 3;
    if (f->tris.n < n || f->parts.n < 2) return;
    // The same triangles in the same order, those of no area left out, or there is no telling whose they are.
    const float off = a->big * 1e-4f;
    Ids whose = {0};
    for (size_t i = 0; i < f->tris.n; i++) {
        const size_t t = whose.n;
        bool is = t < n;
        for (size_t k = 0; k < 3 && is; k++) is = len(sub(AT(f->at, AT(f->tris, i).v[k]), AT(s->at, AT(s->corners, t * 3 + k)))) <= off;
        if (is) PUSH(m, whose, AT(f->part, i));
        else if (f->tris.n - i <= n - t) return;
    }
    if (whose.n != n) return;
    BodyPieces l = {0};
    Ids to = {0}, of = {0};
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbePart *p = &f->parts.p[i];
        size_t k = 0;
        const char *name = p->name && *p->name ? p->name : "a part with no name";
        while (k < l.n && strcmp(l.p[k].name, name)) k++;
        if (k == l.n) PUSH(m, l, ((BodyPiece){.name = SAY("%s", name), .mat = p->mat < f->mats.n ? SAY("%s", f->mats.p[p->mat].name) : "", .kind = BODY_OWN, .bone = -1}));
        PUSH(m, to, (uint32_t)k);
    }
    if (l.n < 2) return;
    for (size_t t = 0; t < n; t++) { const uint32_t k = AT(to, whose.p[t]); PUSH(m, of, k); PUSH(m, AT(l, k).tris, (uint32_t)t); }
    a->body.parts = l;
    a->body.part = of;
}
/// Flames, smoke and what else is laid over the rest as a card. A pane of one colour is glass by another name, and glass has a form.
static bool through(const Material *x) { return x->glass <= 0.f && x->holes == HOLES_BLEND && (x->emit.c[0] + x->emit.c[1] + x->emit.c[2] > 0.f || (x->alpha < .97f && x->color_map.of)); }
/// Flames hide what is in them: clay is of the rest, unless there is no rest.
static void formed(OnlookModel *a) {
    Mem *m = &a->mem;
    const Mesh *s = a->body.mesh;
    const Layer *l = mesh_layer(s, "mat");
    const size_t n = s->corners.n / 3;
    Flags keep = {0};
    size_t left = 0;
    a->form = a->body;
    if (!l || l->data.kind != OF_U32) { a->glassy = a->body.looks.n && a->body.looks.p[0].glass > 0.f; return; }
    double glass = 0., all = 0.;
    for (size_t t = 0; t < n; t++) {
        const uint32_t k = AT(l->data.u32, t);
        const Tri3 q = review_tri(s, t);
        const double is = (double)len(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
        all += is;
        if (k < a->body.looks.n && a->body.looks.p[k].glass > 0.f) { a->glass = true; glass += is; }
    }
    a->glassy = glass > all * .03;
    for (size_t t = 0; t < n; t++) { const uint32_t k = AT(l->data.u32, t); const bool is = k >= a->body.looks.n || !through(&a->body.looks.p[k]); PUSH(m, keep, is); left += is; }
    if (left == n || !left) return;
    size_t cap = 0;
    Mesh *q = mem_grow(m, NULL, &cap, 1, sizeof *q);
    *q = mesh_keep(m, s, keep);
    a->form.mesh = q;
    a->form.part = (Ids){0};
    for (size_t t = 0; t < n; t++) if (keep.p[t]) PUSH(m, a->form.part, AT(a->body.part, t));
}

/// Only what of a picture is there and what is a hole, for its colours are no matter of form.
static const Picture *grey_of(Mem *m, const Picture *p) {
    enum { SIDE = 2048 };
    const size_t side = p->wide > p->high ? p->wide : p->high, by = (side + SIDE - 1) / SIDE, w = p->wide / by, h = p->high / by;
    Rgbas px = {0};
    size_t one = 0;
    if (!w || !h) return p;
    SIZED(m, px, w * h);
    for (size_t i = 0; i < px.n; i++) {
        uint32_t sum = 0;
        for (size_t k = 0; k < by * by; k++) sum += p->px[(i / w * by + k / by) * p->wide + i % w * by + k % by].c[3];
        px.p[i] = (Rgba){{255, 255, 255, (uint8_t)(sum / (uint32_t)(by * by))}};
    }
    Picture *o = mem_grow(m, NULL, &one, 1, sizeof *o);
    *o = (Picture){.wide = w, .high = h, .px = px.p};
    return o;
}
static Materials clayed(Mem *m, const Materials *l, bool hides) {
    Materials o = {0};
    for (size_t i = 0; i < l->n; i++) {
        const Material *was = &l->p[i];
        Material x = material_plain();
        x.name = was->name;
        x.color = v3(.3f, .295f, .285f);
        x.rough = .62f;
        x.tint = true;
        x.holes = was->holes;
        x.cut = was->cut;
        x.alpha = was->alpha;
        // What one looks through is not there at all.
        if (hides && through(was)) { x.holes = HOLES_CUT; x.cut = .5f; x.alpha = 0.f; PUSH(m, o, x); continue; }
        // One picture that many stuffs have is made once.
        for (size_t k = 0; k < i && x.holes != HOLES_NONE && was->color_map.of && !x.color_map.of; k++) if (l->p[k].color_map.of == was->color_map.of && o.p[k].color_map.of) { x.color_map = was->color_map; x.color_map.of = o.p[k].color_map.of; }
        if (x.holes != HOLES_NONE && was->color_map.of && !x.color_map.of) { x.color_map = was->color_map; x.color_map.of = grey_of(m, was->color_map.of); }
        PUSH(m, o, x);
    }
    return o;
}
static bool boxed(OnlookModel *a) {
    const Mesh *s = &a->f.whole->mesh;
    a->lo = v3(FLT_MAX, FLT_MAX, FLT_MAX);
    a->hi = mul(a->lo, -1.f);
    for (size_t i = 0; i < s->corners.n; i++) {
        const V3 p = AT(s->at, s->corners.p[i]);
        for (int k = 0; k < 3; k++) if (!(fabsf(p.c[k]) < 1e9f)) return false;
        a->lo = lower(a->lo, p);
        a->hi = upper(a->hi, p);
    }
    return true;
}
static bool ends(const char *s, const char *with) { const size_t n = strlen(s), k = strlen(with); return n >= k && !strcasecmp(s + n - k, with); }
OnlookModel *onlook_model(Onlook *o, const char *root, const char *path) {
    OnlookKept *k = o->k;
    Mem *m = o->m;
    Bytes b;
    uint8_t key[32];
    const bool fbx = ends(path, ".fbx");
    const unsigned threads = o->with->threads;
    if (!fbx && !ends(path, ".glb") && !ends(path, ".npz")) { o->why = SAY("%s: look takes a .glb, an .fbx or numpy's .npz; a recipe's assets: art_view", path); return NULL; }
    if (!folder_read(m, root, path, &b, &o->why)) return NULL;
    if ((o->why = import_over(m, &b))) { o->why = SAY("%s: %s", path, o->why); return NULL; }
    key_of(b.p, b.n, key);
    onlook_lap(o, "read");
    OnlookModel *to = &k->of[0], *last = NULL;
    for (size_t i = 0; i < ONLOOK_MODELS; i++) {
        OnlookModel *a = &SPOT(k->of, i);
        if (a->is && a->fbx == fbx && !memcmp(a->key, key, 32)) { a->used = shoot_now(); return a; }
        if (a->is && (!last || a->used > last->used)) last = a;
        if (to->is && (!a->is || a->used < to->used)) to = a;
    }
    // The older gives way, and before it goes hands on those of its pictures that are the same.
    gone(to);
    to->is = true;
    to->fbx = fbx;
    to->used = shoot_now();
    memcpy(to->key, key, 32);
    mem_open(&to->mem);
    Mem *own = &to->mem;
    ProbeFile f;
    const char *why = NULL, *slash = strrchr(path, '/'), *name = slash ? slash + 1 : path;
    bytes_put(own, &to->file, b.p, b.n);
    if (!shown_file(own, to->file.p, to->file.n, ask_say(own, "%.*s", (int)(strlen(name) - 4), name), threads, &to->f, &why)) goto bad;
    if (!to->f.whole->mesh.corners.n) { why = "it holds no triangles"; goto bad; }
    if (!boxed(to)) { why = "its places are not numbers a picture can be made of"; goto bad; }
    onlook_lap(o, "parts");
    unpacked(to, last, threads);
    onlook_lap(o, "pictures");
    LookKit kit;
    Notes notes = {0};
    look_kit(&kit, own, o->with->shelf, threads);
    *kit.seen = to->seen;
    const LookMats looks = look_of(&kit, &to->f.look, to->f.whole->mats.p, to->f.whole->mats.n, &notes);
    to->body = (BodyOf){.name = to->f.whole->name, .mesh = &to->f.whole->mesh};
    for (size_t i = 0; i < looks.n; i++) {
        const LookMat *l = &looks.p[i];
        Material x = l->mat;
        material_ready(own, &x, threads);
        PUSH(own, to->lit, x);
        PUSH(own, to->body.mats, x.name);
        PUSH(own, to->body.more, ((BodyMore){l->ao, l->ao_file.p, l->ao_file.n, l->both}));
        PUSH(own, to->body.parts, ((BodyPiece){.name = x.name, .mat = x.name, .kind = BODY_OWN, .bone = -1}));
    }
    to->body.looks = to->lit;
    const V3 d = sub(to->hi, to->lo);
    to->big = mostf(mostf(d.c[0], d.c[1]), mostf(d.c[2], 1e-6f));
    const Layer *mats = mesh_layer(to->body.mesh, "mat");
    for (size_t t = 0; t < to->body.mesh->corners.n / 3; t++) {
        const uint32_t i = mats && mats->data.kind == OF_U32 ? AT(mats->data.u32, t) : 0;
        while (i >= to->body.parts.n && to->body.parts.n < 65536) PUSH(own, to->body.parts, ((BodyPiece){.name = "", .mat = "", .kind = BODY_OWN, .bone = -1}));
        const uint32_t p = i < to->body.parts.n ? i : 0;
        PUSH(own, to->body.part, p);
        PUSH(own, AT(to->body.parts, p).tris, (uint32_t)t);
    }
    if (!fbx && !probe_read(m, to->file.p, to->file.n, &f)) named(to, &f);
    formed(to);
    to->clay = clayed(own, &to->lit, to->form.mesh != to->body.mesh);
    onlook_lap(o, "materials");
    to->tree = bvh_new(own, mesh_tri3s(own, to->body.mesh->at, to->body.mesh->corners), threads);
    to->facts = sight_facts(own, &to->body, to->body.mesh);
    onlook_lap(o, "tree");
    return to;
bad: {
        // Which mesh it is and what mends it, where the one that measures knows.
        ProbeFile f;
        const char *more = !fbx && to->file.n ? probe_read(m, to->file.p, to->file.n, &f) : NULL;
        if (more) why = more;
    }
    o->why = SAY("%s: %s", path, why);
    gone(to);
    return NULL;
}
void onlook_hairs(Onlook *o, OnlookModel *a, const char *root, const char *path) {
    HairsFile f;
    const char *why;
    const bool is = hairs_beside(o->m, root, path, &f, &why);
    if (a->combed && is && !memcmp(a->comb_key, f.key, sizeof f.key)) return;
    if (a->combed) mem_close(&a->comb);
    a->combed = false;
    a->hairs = NULL;
    a->bald = NULL;
    a->strips = (DrawNames){0};
    if (!is && !why) return;
    a->combed = true;
    mem_open(&a->comb);
    memcpy(a->comb_key, f.key, sizeof f.key);
    if (is) a->hairs = hairs_on(&a->comb, root, a->f.whole, &f, (HairsHow){.threads = o->with->threads}, &why);
    for (size_t i = 0; a->hairs && i < f.strips.n; i++) PUSH(&a->comb, a->strips, ask_say(&a->comb, "%s", f.strips.p[i]));
    if (!a->hairs) a->bald = ask_say(&a->comb, "%s", why);
    onlook_lap(o, "hairs");
}
void onlook_great(Onlook *o, OnlookModel *a) {
    Mem own, *m = &own;
    ProbeFile f;
    LIST(const Picture *, Each);
    Each each = {0};
    if (a->fbx) return;                             // an .fbx is not what c/probe reads
    mem_open(m);
    if (!probe_read(m, a->file.p, a->file.n, &f)) {
        for (size_t i = 0; i < f.images.n; i++) {
            const Picture *is = NULL;
            uint8_t key[32];
            if (f.images.p[i].p) { key_of(f.images.p[i].p, f.images.p[i].n, key); for (size_t k = 0; k < a->seen.n && !is; k++) if (!memcmp(a->seen.p[k].key, key, 32)) is = a->seen.p[k].is; }
            PUSH(m, each, is);
        }
        a->great = probe_great(&a->mem, &f, each.n ? each.p : NULL, o->with->threads);
    }
    mem_close(m);
}
