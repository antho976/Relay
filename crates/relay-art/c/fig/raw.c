// src/rig/mod.rs, `Raw::figure`: the figure of what a file holds.
#include "base/sort.h"
#include "fig/fig.h"

// ---- which bones there are, and what they are called
static void bones_between(RawNodes *nodes) {
    // What stands between two joints is one too, or the lower would lose its place.
    for (size_t i = 0; i < nodes->n; i++) {
        if (!AT(*nodes, i).joint) continue;
        size_t up = AT(*nodes, i).parent;
        while (up != NO_BONE && !AT(*nodes, up).joint) up = AT(*nodes, up).parent;
        if (up == NO_BONE) continue;
        for (size_t q = AT(*nodes, i).parent; q != up; q = AT(*nodes, q).parent) AT(*nodes, q).joint = true;
    }
}
/// The bones, those with fewer above them first.
static Ats in_order(Mem *m, const RawNodes *nodes) {
    Ats deep = {0}, out = {0};
    Keyeds by = {0}, spare = {0};
    for (size_t i = 0; i < nodes->n; i++) {
        size_t p = AT(*nodes, i).parent;
        PUSH(m, deep, p == NO_BONE ? 0 : AT(deep, p) + 1);
        if (AT(*nodes, i).joint) PUSH(m, by, (Keyed){AT(deep, i), (uint32_t)i});
    }
    sort_keyed(m, &by, &spare, 1);
    for (size_t i = 0; i < by.n; i++) PUSH(m, out, AT(by, i).v);
    return out;
}
static uint64_t name_hash(const char *s) { uint64_t h = 0xcbf29ce484222325u; for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x100000001b3u; return h ^ h >> 29; }
/// Names that are taken, a table of 2^k places for at most half as many.
typedef struct { const char *name; size_t next; } Name;          // next: the number the next bone of that name tries first; those before it are taken
LIST(Name, Names);
typedef struct { Names at; size_t n; } Taken;
/// The place of a name; `*is`: it was there already.
static Name *take(Taken *t, const char *name, bool *is) {
    size_t mask = t->at.n - 1;
    for (size_t i = name_hash(name) & mask;; i = (i + 1) & mask) {
        Name *p = &AT(t->at, i);
        *is = p->name && !strcmp(p->name, name);
        if (*is) return p;
        if (p->name) continue;
        if (++t->n * 2 > t->at.n) give_up("more names than there is room for");
        *p = (Name){name, 2};
        return p;
    }
}
typedef struct { Mem *m; Raw *raw; Ats order, place; Joints joints; size_t roots; } Bones;
static void named(Bones *b) {
    Mem *m = b->m;
    const RawNodes *nodes = &b->raw->nodes;
    Taken used = {0};
    size_t room = 16;
    while (room < b->order.n * 2) room *= 2;
    SIZED(m, used.at, room);
    FILL(used.at, ((Name){NULL, 0}));
    SIZED(m, b->place, nodes->n);
    FILL(b->place, NO_BONE);
    for (size_t k = 0; k < b->order.n; k++) {
        const RawNode *x = &AT(*nodes, AT(b->order, k));
        AT(b->place, AT(b->order, k)) = k;
        const char *name = x->name;
        bool is;
        Name *first = take(&used, name, &is);
        if (is) {
            for (; is; first->next++) { name = rig_words(m, "%s_%zu", x->name, first->next); (void)take(&used, name, &is); }
            PUSH(m, b->raw->notes, rig_words(m, "two bones are named %s; one is now %s", x->name, name));
        }
        size_t up = x->parent;
        while (up != NO_BONE && !AT(*nodes, up).joint) up = AT(*nodes, up).parent;
        b->roots += up == NO_BONE;
        PUSH(m, b->joints, (Joint){name, up == NO_BONE ? NO_BONE : AT(b->place, up), TRS_HERE});
    }
    if (!b->joints.n) PUSH(m, b->joints, (Joint){"root", NO_BONE, TRS_HERE});
    if (b->roots > 1) PUSH(m, b->raw->notes, rig_words(m, "%zu bones hang on nothing; a game wants one root", b->roots));
}

// ---- where they stand
/// Sizes that were only units (an armature at 0.01) go: a bone at rest is of size 1.
static Trs whole_one(const Trs *g, const Trs *base) {
    Trs o = *g;
    for (int k = 0; k < 3; k++) {
        o.s.c[k] = 1.f;
        if (!(fabsf(base->s.c[k]) > 1e-9f)) continue;
        float s = g->s.c[k] / base->s.c[k];
        o.s.c[k] = fabsf(s - 1.f) < 1e-3f ? 1.f : s;
    }
    return o;
}
/// How it stood when the skin was made. A bone no skin holds keeps its place on the one above.
static Pose stood_then(const Bones *b) {
    Pose still = {0}, stood = {0};
    for (size_t k = 0; k < b->order.n; k++) {
        const RawNode *x = &AT(b->raw->nodes, AT(b->order, k));
        PUSH(b->m, still, trs_of(&x->world));
        size_t p = AT(b->joints, k).parent;
        Trs g = AT(still, k);
        if (x->bound) g = trs_of(&x->bind);
        else if (p != NO_BONE) { Trs in = trs_from(&AT(still, k), &AT(still, p)); g = trs_then(&AT(stood, p), &in); }
        PUSH(b->m, stood, g);
    }
    return stood;
}
typedef struct { const Bones *b; const Pose *stood; const RawClip *raw; Clip *clip; } Clipped;
static void frames_of(void *of, size_t from, size_t to) {
    const Clipped *c = of;
    Mem m;
    mem_open(&m);
    Pose g = {0}, l = {0};
    for (size_t f = from; f < to; f++) {
        const RawXfs *w = &AT(c->raw->worlds, f);
        g.n = 0;
        for (size_t k = 0; k < c->b->order.n; k++) { Trs t = trs_of(&AT(*w, AT(c->b->order, k))); PUSH(&m, g, whole_one(&t, &AT(*c->stood, k))); }
        if (!g.n) PUSH(&m, l, TRS_HERE); else rig_locals(&m, &c->b->joints, g, &l);
        Pose *out = &AT(c->clip->frames, f);
        copy(SPAN(*out, 0, l.n), l.p, l.n * sizeof *l.p);
        l.n = 0;
    }
    mem_close(&m);
}
static Clips clips_of(const Bones *b, const Pose *stood, unsigned threads) {
    Clips out = {0};
    for (size_t i = 0; i < b->raw->clips.n; i++) {
        const RawClip *r = &AT(b->raw->clips, i);
        Clip c = {.name = r->name, .fps = r->fps};
        SIZED(b->m, c.frames, r->worlds.n);
        for (size_t f = 0; f < c.frames.n; f++) { AT(c.frames, f) = (Pose){0}; SIZED(b->m, AT(c.frames, f), b->order.n ? b->order.n : 1); }
        Clipped of = {b, stood, r, &c};
        share(c.frames.n, 8, threads, frames_of, &of);
        PUSH(b->m, out, c);
    }
    return out;
}

// ---- the meshes as one; points at one place with one set of weights are one point
typedef struct { V3 at; Hang hang; uint64_t moved; } Spot;
typedef struct {
    Bones *b;
    V3s at; Hangs skin; Tris tris; Ids mat; V3s normal; V2s uv; Rgbas color;
    bool colored, tiled;
    V2s uv2;
    Morphs morphs;
    size_t loose;
} All;
static uint16_t holder(const Bones *b, size_t i) {
    for (; i != NO_BONE; i = AT(b->raw->nodes, i).parent) if (AT(b->place, i) != NO_BONE) return (uint16_t)AT(b->place, i);
    return 0;
}
static uint64_t spot_mix(const Spot *s) {
    uint64_t h = s->moved;
    uint32_t w[3 + 2 * HANGS];
    memcpy(w, &s->at, 12);
    for (size_t k = 0; k < HANGS; k++) { SPOT(w, 3 + 2 * k) = s->hang.c[k].bone; memcpy(&SPOT(w, 4 + 2 * k), &s->hang.c[k].by, 4); }
    for (size_t i = 0; i < 3 + 2 * HANGS; i++) { h = (h ^ SPOT(w, i)) * 0x9e3779b97f4a7c15u; h ^= h >> 32; }
    return h;
}
static bool spot_same(const All *a, size_t v, const Spot *s, uint64_t moved) {
    if (moved != s->moved || memcmp(&AT(a->at, v), &s->at, sizeof s->at)) return false;
    const Hang *h = &AT(a->skin, v);
    for (int k = 0; k < HANGS; k++) if (h->c[k].bone != s->hang.c[k].bone || memcmp(&h->c[k].by, &s->hang.c[k].by, 4)) return false;
    return true;
}
LIST(uint64_t, Marks);
/// What each point is moved by, as one number: points a morph pulls apart stay apart.
static Marks moved_by(Mem *m, const RawMesh *x) {
    Marks o = {0};
    SIZED(m, o, x->at.n);
    FILL(o, 0);
    for (size_t k = 0; k < x->morphs.n; k++) {
        const MoveList *l = &AT(x->morphs, k).moves;
        for (size_t i = 0; i < l->n; i++) for (int j = 0; j < 3; j++) {
            uint32_t bits;
            uint64_t *at = &AT(o, AT(*l, i).v);
            memcpy(&bits, &AT(*l, i).by.c[j], 4);
            *at = (*at ^ bits ^ (uint64_t)k << 32) * 0x0100000001b3u;
        }
    }
    return o;
}
/// Which of the figure's points each of a mesh's is; new ones are put there. None is one of another mesh's.
static Ids points_of(All *a, const RawMesh *x, const Marks *moved) {
    Mem *m = a->b->m;
    Ids of = {0}, table = {0};
    Marks own = {0};                // of the points that are new, what they are moved by
    size_t room = 16, first = a->at.n;
    while (room < x->at.n * 2) room *= 2;
    SIZED(m, table, room);
    FILL(table, 0);
    uint16_t rigid = holder(a->b, x->node);
    for (size_t v = 0; v < x->at.n; v++) {
        Spot s = {.at = AT(x->at, v), .moved = AT(*moved, v), .hang = rig_whole(rigid)};
        if (x->skinned) {
            const RawShares *on = &AT(x->skin, v);
            Shares w = {0};
            for (size_t i = 0; i < on->n; i++) PUSH(m, w, (Share){holder(a->b, AT(*on, i).node), AT(*on, i).by});
            s.hang = rig_hang(w);
        }
        size_t i = spot_mix(&s) & (room - 1);
        while (AT(table, i) && !spot_same(a, first + AT(table, i) - 1, &s, AT(own, AT(table, i) - 1))) i = (i + 1) & (room - 1);
        if (!AT(table, i)) {
            PUSH(m, a->at, s.at);
            PUSH(m, a->skin, s.hang);
            PUSH(m, own, s.moved);
            AT(table, i) = (uint32_t)own.n;
        }
        PUSH(m, of, (uint32_t)(first + AT(table, i) - 1));
    }
    return of;
}
static void morphs_of(All *a, const RawMesh *x, const Ids *of) {
    Mem *m = a->b->m;
    for (size_t k = 0; k < x->morphs.n; k++) {
        const Morph *f = &AT(x->morphs, k);
        size_t i = 0;
        while (i < a->morphs.n && strcmp(AT(a->morphs, i).name, f->name)) i++;
        if (i == a->morphs.n) PUSH(m, a->morphs, (Morph){.name = f->name});
        Keyeds by = {0}, spare = {0};
        for (size_t j = 0; j < f->moves.n; j++) PUSH(m, by, (Keyed){AT(*of, AT(f->moves, j).v), (uint32_t)j});
        sort_keyed(m, &by, &spare, 1);
        for (size_t j = 0; j < by.n; j++) if (!j || AT(by, j).key != AT(by, j - 1).key) PUSH(m, AT(a->morphs, i).moves, (Move){(uint32_t)AT(by, j).key, AT(f->moves, AT(by, j).v).by});
    }
}
static void add_mesh(All *a, const RawMesh *x) {
    Mem *m = a->b->m;
    for (size_t v = 0; x->skinned && v < x->skin.n; v++) {
        const RawShares *on = &AT(x->skin, v);
        bool none = true;
        for (size_t i = 0; i < on->n; i++) none &= AT(*on, i).by <= 0.f;
        a->loose += none;
    }
    Marks moved = moved_by(m, x);
    Ids of = points_of(a, x, &moved);
    morphs_of(a, x, &of);
    for (size_t t = 0; t < x->tris.n; t++) {
        Tri tri = AT(x->tris, t);
        for (int k = 0; k < 3; k++) tri.v[k] = AT(of, tri.v[k]);
        if (tri.v[0] == tri.v[1] || tri.v[1] == tri.v[2] || tri.v[0] == tri.v[2]) continue;
        PUSH(m, a->tris, tri);
        PUSH(m, a->mat, t < x->mat.n ? AT(x->mat, t) : 0);
        for (size_t c = t * 3; c < t * 3 + 3; c++) {
            PUSH(m, a->normal, c < x->normal.n ? AT(x->normal, c) : v3(0.f, 0.f, 0.f));
            PUSH(m, a->uv, c < x->uv.n ? AT(x->uv, c) : (V2){{0.f, 0.f}});
            if (a->tiled) PUSH(m, a->uv2, c < x->uv2.n ? AT(x->uv2, c) : (V2){{0.f, 0.f}});
            if (a->colored) PUSH(m, a->color, c < x->color.n ? AT(x->color, c) : (Rgba){{255, 255, 255, 255}});
        }
    }
}
/// Each morph's amount, a frame, of the first clip of the file with that name.
static void amounts(Mem *m, const RawClips *raw, const Morphs *morphs, Clip *c) {
    size_t r = 0;
    while (r < raw->n && strcmp(AT(*raw, r).name, c->name)) r++;
    if (r == raw->n || !AT(*raw, r).morphs.n) return;
    const RawMorphs *of = &AT(*raw, r).morphs;
    Ats which = {0};
    for (size_t k = 0; k < morphs->n; k++) {
        size_t i = 0;
        while (i < of->n && strcmp(AT(*of, i).name, AT(*morphs, k).name)) i++;
        PUSH(m, which, i);
    }
    for (size_t f = 0; f < c->frames.n; f++) {
        Floats w = {0};
        // Of two clips with one name the other may be shorter, at which the Rust stops: 0 there.
        for (size_t k = 0; k < which.n; k++) { size_t i = AT(which, k); PUSH(m, w, i < of->n && f < AT(*of, i).by.n ? AT(AT(*of, i).by, f) : 0.f); }
        PUSH(m, c->morphs, w);
    }
}
static bool none(V3 n) { return n.c[0] == 0.f && n.c[1] == 0.f && n.c[2] == 0.f; }
static Mesh one_mesh(All *a) {
    Mem *m = a->b->m;
    Mesh mesh = mesh_of_tris(m, a->at, a->tris);
    mesh_set(m, &mesh, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = a->mat});
    mesh_set(m, &mesh, "uv", BY_CORNER, &(Data){.kind = OF_V2, .v2 = a->uv});
    if (a->tiled) mesh_set(m, &mesh, "uv_fine", BY_CORNER, &(Data){.kind = OF_V2, .v2 = a->uv2});
    if (a->colored) mesh_set(m, &mesh, "color", BY_CORNER, &(Data){.kind = OF_RGBA8, .rgba = a->color});
    bool any = false;
    for (size_t c = 0; c < a->normal.n; c++) any |= none(AT(a->normal, c));
    if (any) {
        V3s smooth = rig_smooth_normals(m, &mesh);
        for (size_t c = 0; c < a->normal.n; c++) if (none(AT(a->normal, c))) AT(a->normal, c) = AT(smooth, AT(mesh.corners, c));
    }
    mesh_set(m, &mesh, "normal", BY_CORNER, &(Data){.kind = OF_V3, .v3 = a->normal});
    return mesh;
}
const char *fig_of_raw(Mem *m, Raw *raw, const char *name, unsigned threads, Figure *out) {
    bool skinned = false, joint = false;
    for (size_t i = 0; i < raw->meshes.n; i++) skinned |= AT(raw->meshes, i).skinned;
    for (size_t i = 0; i < raw->nodes.n; i++) joint |= AT(raw->nodes, i).joint;
    // A thing with no skin moves by its nodes: each that holds a mesh or is moved is a bone.
    if (!skinned && !joint) for (size_t i = 0; i < raw->meshes.n; i++) AT(raw->nodes, AT(raw->meshes, i).node).joint = true;
    bones_between(&raw->nodes);
    Bones b = {.m = m, .raw = raw, .order = in_order(m, &raw->nodes)};
    named(&b);
    Pose stood = stood_then(&b), rest = {0}, local = {0};
    for (size_t k = 0; k < stood.n; k++) PUSH(m, rest, whole_one(&AT(stood, k), &AT(stood, k)));
    if (b.order.n) {
        rig_locals(m, &b.joints, rest, &local);
        for (size_t k = 0; k < local.n; k++) AT(b.joints, k).rest = AT(local, k);
    }
    *out = (Figure){.name = name, .clips = clips_of(&b, &stood, threads), .mats = raw->mats, .look = raw->look, .notes = raw->notes, .joints = b.joints};
    if (!skinned && !raw->clips.n && b.roots > 1) {
        // A still thing in pieces is one thing.
        Joints one = {0};
        PUSH(m, one, (Joint){"root", NO_BONE, TRS_HERE});
        out->joints = one;
        out->notes = (Words){0};
        for (size_t i = 0; i < b.place.n; i++) if (AT(b.place, i) != NO_BONE) AT(b.place, i) = 0;
    }
    // A bone is told by sixteen bits: the 65537th was taken for the first.
    if (out->joints.n > UINT16_MAX) return rig_words(m, "it has %zu bones, more than a figure can: %d", out->joints.n, UINT16_MAX);
    All all = {.b = &b};
    for (size_t i = 0; i < raw->meshes.n; i++) { all.colored |= AT(raw->meshes, i).color.n > 0; all.tiled |= AT(raw->meshes, i).uv2.n > 0; }
    for (size_t i = 0; i < raw->meshes.n; i++) add_mesh(&all, &AT(raw->meshes, i));
    for (size_t i = 0; i < out->clips.n; i++) amounts(m, &raw->clips, &all.morphs, &AT(out->clips, i));
    out->loose = all.loose;
    out->mesh = one_mesh(&all);
    out->skin = all.skin;
    out->morphs = all.morphs;
    if (!out->mats.n) PUSH(m, out->mats, "Default");
    return NULL;
}
