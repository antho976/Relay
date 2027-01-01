#include <stdio.h>
#include "base/sort.h"
#include "render/in.h"
#include "render/scene.h"

void scene_tables(SceneTables *out) { surface_shine(&out->shine); material_linear(&out->linear); }

// ------------------------------------------------------------------ what is asked of it
/// Where a triangle lies, and the ways its corners face; of what is there many times, in its own space.
static inline Tri3 lies(const RenderScene *s, uint32_t tri) { return (Tri3){{scene_nook(s, &AT(s->faces, tri), 0)->at, scene_nook(s, &AT(s->faces, tri), 1)->at, scene_nook(s, &AT(s->faces, tri), 2)->at}}; }
static inline Tri3 looks(const RenderScene *s, uint32_t tri) { return (Tri3){{scene_nook(s, &AT(s->faces, tri), 0)->way, scene_nook(s, &AT(s->faces, tri), 1)->way, scene_nook(s, &AT(s->faces, tri), 2)->way}}; }
static inline bool about(const RenderScene *s, uint32_t tri) { return s->goes.is && tri >= s->goes.first; }

/// Where a triangle is at a moment, 0 to 1 through the time the picture takes.
Tri3 scene_corners(const RenderScene *s, uint32_t tri, float when) { return about(s, tri) ? moving_tri(&s->goes.tree, tri - s->goes.first, when) : lies(s, tri); }
Tri3 scene_corners_of(const RenderScene *s, const CrowdMet *m, float when) {
    if (m->of == ONCE) return scene_corners(s, m->tri, when);
    const Tri3 t = lies(s, m->tri);
    return crowd_corners(&s->crowd, m->of, &t);
}

static __attribute__((noinline)) Tri3 ways_then(const SceneGoes *g, uint32_t tri, float when) {
    // The last moment before, and how far on to the next: as `Moving` has it.
    float x = withinf(when, 0.f, 1.f) * (float)g->tree.steps;
    size_t k = place((double)x);
    if (k > g->tree.steps - 1) k = g->tree.steps - 1;
    float t = x - (float)k;
    const Tri *n = SPAN(g->normals, tri * (g->tree.steps + 1) + k, 2);
    Tri3 o;
    for (int c = 0; c < 3; c++) { V3 a = scene_unpacked(n[0].v[c]), b = scene_unpacked(n[1].v[c]); o.p[c] = lerp(a, b, t); }
    return o;
}
Tri3 scene_ways_of(const RenderScene *s, const CrowdMet *m, float when) {
    if (m->of == ONCE && about(s, m->tri)) return ways_then(&s->goes, m->tri - s->goes.first, when);
    const Tri3 n = looks(s, m->tri);
    return m->of == ONCE ? n : crowd_ways(&s->crowd, m->of, &n);
}
bool scene_tint(const RenderScene *s, const CrowdMet *m, V3 *out) {
    if (m->of == ONCE) return false;
    const uint8_t *t = AT(s->crowd.put, m->of).tint.c;
    if ((t[0] & t[1] & t[2] & t[3]) == 255) return false;
    *out = v3((float)t[0] / 255.f, (float)t[1] / 255.f, (float)t[2] / 255.f);
    return true;
}
static float twice(const Tri3 *t) { return len(cross(sub(t->p[1], t->p[0]), sub(t->p[2], t->p[0]))); }
bool scene_shrunk(const RenderScene *s, uint32_t tri, const Tri3 *now, float *out) {
    if (!about(s, tri)) return false;
    const Tri3 t = lies(s, tri);
    *out = twice(&t) / mostf(twice(now), 1e-20f);
    return true;
}

typedef struct { OnSees sees; void *of; uint32_t by; } Ask;
static bool ask(void *of, const Met *m) { const Ask *a = of; CrowdMet o = {m->t, m->u, m->v, m->tri + a->by, ONCE}; return a->sees(a->of, &o); }
/// The nearest triangle a ray meets at a moment, of those `sees` says yes to.
bool scene_first(const RenderScene *s, V3 o, V3 d, float far, float when, OnSees sees, void *of, CrowdMet *out) {
    Ask a = {sees, of, 0};
    Met m;
    bool met = wide_first(&s->tree, 0, o, d, far, ask, &a, &m);
    if (met) *out = (CrowdMet){m.t, m.u, m.v, m.tri, ONCE};
    if (s->goes.is) {
        a.by = s->goes.first;
        if (moving_first(&s->goes.tree, o, d, met ? out->t : far, when, ask, &a, &m)) { *out = (CrowdMet){m.t, m.u, m.v, m.tri + a.by, ONCE}; met = true; }
    }
    CrowdMet c;
    if (s->crowd.put.n && crowd_first(&s->crowd, o, d, met ? out->t : far, sees, of, &c)) { *out = c; met = true; }
    return met;
}
void scene_cove(const RenderScene *s, V3 mid, float reach, Cove *out) { if (s->goes.is || s->crowd.put.n || !wide_cove(&s->tree, mid, reach, out)) out->reach = 0.f; }
bool scene_first_in(const RenderScene *s, const Cove *nook, V3 o, V3 d, float far, float when, OnSees sees, void *of, CrowdMet *out) {
    if (cove_holds(nook, o, d, far)) {
        Ask a = {sees, of, 0};
        Met m;
        const int met = cove_first(nook, o, d, far, ask, &a, &m);
        if (met > 0) *out = (CrowdMet){m.t, m.u, m.v, m.tri, ONCE};
        if (met >= 0) return met;
    }
    return scene_first(s, o, d, far, when, sees, of, out);
}
/// Whether a ray gets through at a moment: `lets` is asked about each triangle on the way until it says no.
bool scene_passes(const RenderScene *s, V3 o, V3 d, float far, float when, OnSees lets, void *of) {
    Ask a = {lets, of, 0};
    if (!wide_passes(&s->tree, 0, o, d, far, ask, &a)) return false;
    a.by = s->goes.first;
    if (s->goes.is && !moving_passes(&s->goes.tree, o, d, far, when, ask, &a)) return false;
    return !s->crowd.put.n || crowd_passes(&s->crowd, o, d, far, lets, of);
}
static bool none(void *of, const Met *m) { (void)of; (void)m; return false; }
static bool none_on(void *of, const CrowdMet *m) { (void)of; (void)m; return false; }
bool scene_clear(const RenderScene *s, V3 o, V3 d, float far, float when) {
    return wide_passes(&s->tree, 0, o, d, far, none, NULL) && (!s->goes.is || moving_passes(&s->goes.tree, o, d, far, when, none, NULL)) && (!s->crowd.put.n || crowd_passes(&s->crowd, o, d, far, none_on, NULL));
}

/// A way in 32 bits, folded onto a square: within a hundredth of a degree.
static uint32_t fold(float x) { x = roundf(x * 32767.f); return (uint32_t)(int32_t)(x == x ? x : 0.f) + 32768u; }
uint32_t scene_packed(V3 n) {
    float k = 1.f / mostf(fabsf(n.c[0]) + fabsf(n.c[1]) + fabsf(n.c[2]), 1e-20f), x = n.c[0] * k, y = n.c[1] * k;
    if (!(n.c[2] >= 0.f)) { float a = (1.f - fabsf(y)) * copysignf(1.f, x); y = (1.f - fabsf(x)) * copysignf(1.f, y); x = a; }
    return fold(x) << 16 | fold(y);
}
V3 scene_unpacked(uint32_t p) {
    float x = (float)((int32_t)(p >> 16) - 32768) / 32767.f, y = (float)((int32_t)(p & 0xffff) - 32768) / 32767.f, z = 1.f - fabsf(x) - fabsf(y);
    return unit(z >= 0.f ? v3(x, y, z) : v3((1.f - fabsf(y)) * copysignf(1.f, x), (1.f - fabsf(x)) * copysignf(1.f, y), z));
}

// ------------------------------------------------------------------ whether glass closes
/// Every edge is met once each way. What is set in it closes it as well, eyes in a slime, as long as it goes most of the way round by
/// itself: a pane in a wall does not.
bool scene_closes(Mem *m, const Tri3 *tris, const bool *own, size_t n, float reach, unsigned threads) {
    Ids3 points = ids3_new(m, n * 3);
    typedef struct { bool own; int turn; } Side;
    LIST(Side, Sides);
    Sides sides = {0}; Keyeds keys = {0}, spare = {0};
    double way[3] = {0}, area = 0., step = (double)mostf(reach, 1e-9f) * 1e-6;
    for (size_t i = 0; i < n; i++) {
        const V3 *t = tris[i].p;
        if (own[i]) { V3 a = cross(sub(t[1], t[0]), sub(t[2], t[0])); for (int k = 0; k < 3; k++) way[k] += (double)a.c[k]; area += (double)len(a); }
        uint32_t id[3];
        for (int c = 0; c < 3; c++) { int64_t k[3]; for (int j = 0; j < 3; j++) k[j] = whole(round((double)t[c].c[j] / step)); id[c] = ids3_of(&points, k); }
        for (int c = 0; c < 3; c++) {
            uint32_t a = id[c], b = id[(c + 1) % 3];
            if (a == b) continue;
            PUSH(m, keys, (Keyed){a < b ? (uint64_t)a << 32 | b : (uint64_t)b << 32 | a, (uint32_t)sides.n});
            PUSH(m, sides, (Side){own[i], a < b ? 1 : -1});
        }
    }
    sort_keyed(m, &keys, &spare, threads);
    size_t of = 0, open = 0, opener = 0;
    for (size_t i = 0; i < keys.n;) {
        uint64_t k = AT(keys, i).key;
        bool its = false;
        int mine = 0, all = 0;
        for (; i < keys.n && AT(keys, i).key == k; i++) { Side e = AT(sides, AT(keys, i).v); its |= e.own; mine += e.own ? e.turn : 0; all += e.turn; }
        if (!its) continue;
        of++; open += mine != 0; opener += mine != 0 && all != 0;
    }
    // A hair of a crack where points just missed each other is no opening.
    bool round = sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]) <= area * .15;
    return open * 200 <= of || (round && opener * 200 <= of);
}

// ------------------------------------------------------------------ putting it together
/// How a thing turns the ways its surface faces.
typedef struct { double m[3][3]; } Turn;
static Turn turn_of(const Xf *a) { Turn t; xf_ways(a, t.m); return t; }
static V3 turn(const Turn *t, V3 n) {
    V3 o;
    for (int r = 0; r < 3; r++) o.c[r] = (float)(t->m[r][0] * (double)n.c[0] + t->m[r][1] * (double)n.c[1] + t->m[r][2] * (double)n.c[2]);
    return unit(o);
}

/// A mesh's layers as a picture wants them; `corners` of them, or none.
typedef struct { const V3 *normal; const V2 *uv, *uv2; const Rgba *color; const uint32_t *mat; } Skin;
static Skin skin_of(const Mesh *a) {
    size_t n = a->corners.n / 3 * 3;
    Skin s = {0};
    const Layer *l;
    if ((l = mesh_layer(a, "normal")) && l->data.kind == OF_V3) s.normal = SPAN(l->data.v3, 0, n);
    if ((l = mesh_layer(a, "uv")) && l->data.kind == OF_V2) s.uv = SPAN(l->data.v2, 0, n);
    if ((l = mesh_layer(a, "uv_fine")) && l->data.kind == OF_V2) s.uv2 = SPAN(l->data.v2, 0, n);
    if ((l = mesh_layer(a, "color")) && l->data.kind == OF_RGBA8) s.color = SPAN(l->data.rgba, 0, n);
    if ((l = mesh_layer(a, "mat")) && l->data.kind == OF_U32) s.mat = SPAN(l->data.u32, 0, n / 3);
    return s;
}

typedef struct { const V3 *from; V3 *to; const Xf *by; } Move;
static void moved(void *of, size_t a, size_t b) { const Move *w = of; for (size_t i = a; i < b; i++) w->to[i] = xf_point(w->by, w->from[i]); }
static V3s points_of(Mem *m, const Mesh *a, const Xf *by, unsigned threads) {
    V3s o = {0};
    SIZED(m, o, a->at.n);
    share(a->at.n, 4096, threads, moved, &(Move){a->at.p, o.p, by});
    return o;
}

/// A triangle as it is made, before it is known which of its corners others have too.
typedef struct { bool is; Tri3 tri; Nook nook[3]; Face face; } Made;
LIST(Made, Mades);
/// So many triangles of a mesh are made at a time.
enum { AT_ONCE = 65536 };
typedef struct { const Thing *t; Skin skin; const V3s *points; Turn way; bool flip, bare; uint32_t first; const Materials *mats; size_t from; Mades out; } Make;
static void corners_at(size_t f, bool flip, size_t c[3]) { c[0] = f * 3; c[1] = f * 3 + (flip ? 2 : 1); c[2] = f * 3 + (flip ? 1 : 2); }
/// The ways the corners face. One that faces the other way than its triangle is a broken file's: the triangle's is taken. A strip of
/// hair says which way that goes instead.
static Tri3 facing(const V3 *normal, const size_t c[3], const Turn *by, V3 ng, bool runs) {
    Tri3 o = {{ng, ng, ng}};
    if (normal) for (int k = 0; k < 3; k++) { V3 n = turn(by, normal[c[k]]); if (runs || dot(n, ng) > .02f) o.p[k] = n; }
    return o;
}
static void make(void *of, size_t from, size_t to) {
    const Make *w = of;
    const Mesh *a = w->t->mesh;
    size_t kinds = w->t->mats.n ? w->t->mats.n : 1;
    for (size_t i = from; i < to; i++) {
        const size_t f = w->from + i;
        Made *o = &AT(w->out, i);
        size_t c[3];
        corners_at(f, w->flip, c);
        o->is = false;
        for (int k = 0; k < 3; k++) o->tri.p[k] = AT(*w->points, AT(a->corners, c[k]));
        V3 raw = cross(sub(o->tri.p[1], o->tri.p[0]), sub(o->tri.p[2], o->tri.p[0]));
        // What stands on nothing seen (no area) is left out: it has no way to face.
        if (len(raw) <= 0.f || !isfinite(raw.c[0]) || !isfinite(raw.c[1]) || !isfinite(raw.c[2])) continue;
        V3 ng = unit(raw);
        size_t mat = w->skin.mat ? w->skin.mat[f] : 0;
        mat = w->first + (mat < kinds ? mat : kinds - 1);
        Face n = {.mat = (uint32_t)mat & 0x1fffffffu, .group = LAMP_NONE, .seen = w->t->seen, .subject = w->t->subject, .flat = true};
        const Tri3 ways = facing(w->skin.normal, c, &w->way, ng, AT(*w->mats, mat).hair);
        for (int k = 0; k < 3; k++) {
            o->nook[k] = (Nook){.at = o->tri.p[k], .way = ways.p[k], .color = w->skin.color ? w->skin.color[c[k]] : w->bare ? (Rgba){{255, 255, 255, 255}} : (Rgba){{0, 0, 0, 255}}};
            if (w->skin.uv) o->nook[k].uv = w->skin.uv[c[k]];
            n.flat = n.flat && dot(ways.p[k], ng) > .9999f;
        }
        o->is = true; o->face = n;
    }
}


/// Triangles that go about: which of the scene's each is, and its corners and their ways at each moment, one triangle after another.
typedef struct { Ids tri; Tri3s at; Tris ways; } Going;
typedef struct { size_t k; const V3s *points; V3s mid; float least; Flags *out; } Stirs;
static void stirs(void *of, size_t from, size_t to) {
    const Stirs *w = of;
    for (size_t v = from; v < to; v++) for (size_t k = 0; k < w->k && !w->out->p[v]; k++) w->out->p[v] = len(sub(AT(w->points[k], v), AT(w->mid, v))) > w->least;
}
/// Of a thing at each moment, the triangles of which any point ever gets `least` from where it is in the middle. A point that does not
/// is held there for all it is a corner of, so that no gap opens between what moves and what stands still. `f`: the faces taken.
static void going_of(Mem *m, Mem *aside, Mem *own, const Moments *moments, size_t ti, V3s mid, float least_, Ids f, uint32_t start, Going *out, unsigned threads) {
    size_t many = moments->n, half = many / 2;
    LIST(V3s, V3Lists); LIST(Turn, Turns); LIST(Skin, Skins);
    V3Lists points = {0}; Turns ways = {0}; Skins skins = {0};
    const Thing *t0 = &AT(AT(*moments, 0), ti), *th = &AT(AT(*moments, half), ti);
    for (size_t k = 0; k < many; k++) {
        const Thing *t = &AT(AT(*moments, k), ti);
        if (t->mesh->at.n != mid.n || t->mesh->corners.n != t0->mesh->corners.n) give_up("one mesh, at different moments");
        PUSH(own, points, k == half ? mid : points_of(own, t->mesh, &t->xf, threads));
        PUSH(own, ways, turn_of(&t->xf)); PUSH(own, skins, skin_of(t->mesh));
    }
    Flags moves = {0};
    SIZED(own, moves, mid.n); FILL(moves, 0);
    share(mid.n, 4096, threads, stirs, &(Stirs){many, points.p, mid, least_, &moves});
    bool flip = xf_size(&th->xf) < 0.;
    const uint32_t *mat = AT(skins, 0).mat;
    for (size_t i = 0; i < f.n; i++) {
        size_t c[3]; uint32_t v[3];
        corners_at(AT(f, i), flip, c);
        for (int j = 0; j < 3; j++) v[j] = AT(th->mesh->corners, c[j]);
        if (!AT(moves, v[0]) && !AT(moves, v[1]) && !AT(moves, v[2])) continue;
        size_t k0 = mat ? mat[c[0] / 3] : 0;
        bool runs = k0 < t0->mats.n && AT(t0->mats, k0).hair;
        PUSH(aside, out->tri, start + (uint32_t)i);
        for (size_t k = 0; k < many; k++) {
            Tri3 q; Tri w;
            for (int j = 0; j < 3; j++) q.p[j] = AT(moves, v[j]) ? AT(AT(points, k), v[j]) : AT(mid, v[j]);
            V3 ng = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
            Tri3 n = facing(AT(skins, k).normal, c, &AT(ways, k), ng, runs);
            for (int j = 0; j < 3; j++) w.v[j] = scene_packed(n.p[j]);
            PUSH(aside, out->at, q); PUSH(m, out->ways, w);
        }
    }
}

static const char *say(Mem *m, const char *a, const char *b) {
    LIST(char, Chars);
    Chars c = {0};
    SIZED(m, c, strlen(a) + strlen(b) + 1);
    snprintf(c.p, c.n, "%s%s", a, b);
    return c.p;
}

/// What glows: of one of the things that are there many times (`kind`), or of one that is there once.
typedef struct { size_t kind; V3 glow; Lits lit; } Glow;
LIST(Glow, Glowing);
typedef struct { size_t from, to; const Thing *t; } Kind_;
LIST(Kind_, Kinds);

/// Which corners of a mesh are held already: the last made of each of its points, and the one of that point made before each.
typedef struct { Ids last, before; size_t from; } Known;
/// The corner `n` of a mesh's point among those of the scene. A point has a few at most: one for each side of an edge, or of a seam in its picture.
static uint32_t known(Mem *m, Mem *own, Known *k, uint32_t point, const Nook *n, const V2 *second, Nooks *all, V2s *seconds) {
    uint32_t at = AT(k->last, point);
    for (int tries = 0; at && tries < 6; tries++) {
        if (!memcmp(&AT(*all, k->from + at - 1), n, sizeof *n) && (!second || !memcmp(&AT(*seconds, k->from + at - 1), second, sizeof *second))) return (uint32_t)(k->from + at - 1);
        at = AT(k->before, at - 1);
    }
    PUSH(own, k->before, AT(k->last, point));
    PUSH(m, *all, *n);
    if (second) { while (seconds->n < all->n - 1) PUSH(m, *seconds, ((V2){{0.f, 0.f}})); PUSH(m, *seconds, *second); }
    AT(k->last, point) = (uint32_t)k->before.n;
    return (uint32_t)all->n - 1;
}

/// Some of a scene's triangles where they lie, for a tree over them.
static TriPlaces places_of(const RenderScene *s, size_t from, size_t n) {
    return (TriPlaces){.n = n, .at = s->nooks.p, .corner = n ? AT(s->faces, from).nook : NULL, .at_step = sizeof(Nook), .corner_step = sizeof(Face)};
}
/// Which thing is the last of each mesh, in the order they are taken in: one mesh may be told of twice, its points are the same ones.
static Flags last_of(Mem *m, const Things *things) {
    Flags o = {0}; Keyeds keys = {0}, spare = {0};
    SIZED(m, o, things->n); FILL(o, 0);
    uint32_t n = 0;
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < things->n; i++) {
        if (!things->p[i].many.n != !pass) continue;
        PUSH(m, keys, (Keyed){(uint64_t)(uintptr_t)things->p[i].mesh->at.p, n++});
        PUSH(m, spare, (Keyed){0, (uint32_t)i});
    }
    Ids which = {0};
    for (size_t i = 0; i < spare.n; i++) PUSH(m, which, spare.p[i].v);
    sort_keyed(m, &keys, &spare, 1);                 // those of one mesh stay in their order
    for (size_t i = 0; i < keys.n; i++) if (i + 1 == keys.n || keys.p[i + 1].key != keys.p[i].key) AT(o, AT(which, keys.p[i].v)) = 1;
    return o;
}

RenderScene scene_new(Mem *m, const SceneTables *tables, Moments moments, float least_, Lamps list, const World *world, Catch catch_, unsigned threads) {
    return scene_over(m, tables, moments, least_, list, world, catch_, threads, (SceneOver){0});
}
RenderScene scene_over(Mem *m, const SceneTables *tables, Moments moments, float least_, Lamps list, const World *world, Catch catch_, unsigned threads, SceneOver over) {
    if (moments.n % 2 != 1) give_up("the same things, at an odd number of moments");
    for (size_t k = 0; k < moments.n; k++) if (AT(moments, k).n != AT(moments, 0).n) give_up("the same things, at an odd number of moments");
    const Things things = AT(moments, moments.n / 2);
    static _Atomic uint64_t made_so_far;
    RenderScene s = {.tables = tables, .catch_ = catch_, .id = ++made_so_far};
    Going going = {0}; Glowing glows = {0}; Kinds kinds = {0};
    const Xf stays = xf_none();
    Mem aside;                       // what only making it asks for
    mem_open(&aside);
    const bool lets_go = over.over && moments.n == 1;
    const Flags last = lets_go ? last_of(&aside, &things) : (Flags){0};
    // Room for all of them at once: lists of millions that grow lie there twice.
    size_t count = 0;
    for (size_t i = 0; i < things.n; i++) count += AT(things, i).mesh->corners.n / 3;
    SIZED(m, s.faces, count);
    s.faces.n = 0;
    // What is there many times comes after all that is there once, in its own space.
    for (int pass = 0; pass < 2; pass++) for (size_t ti = 0; ti < things.n; ti++) {
        const Thing *t = &AT(things, ti);
        bool once = !t->many.n;
        if (once != !pass) continue;
        size_t first = s.mats.n, own;
        own = t->mats.n;
        for (size_t i = 0; i < own; i++) PUSH(m, s.mats, AT(t->mats, i));
        if (!own) PUSH(m, s.mats, material_plain());
        while (s.whose.n < s.mats.n) PUSH(m, s.whose, (uint32_t)ti);
        // How dense the hair is of what is there many times nothing tells.
        if (!once) for (size_t i = first; i < s.mats.n; i++) AT(s.mats, i).hair = false;
        const Xf *xf = once ? &t->xf : &stays;
        Mem made;
        mem_open(&made);
        V3s points = points_of(&made, t->mesh, xf, threads);
        Make w = {.t = t, .skin = skin_of(t->mesh), .points = &points, .way = turn_of(xf), .flip = xf_size(xf) < 0., .bare = !own, .first = (uint32_t)first, .mats = &s.mats};
        const size_t start = s.faces.n, tris_of = t->mesh->corners.n / 3;
        Ids taken = {0};
        Known corners = {.from = s.nooks.n};
        SIZED(&made, corners.last, t->mesh->at.n); FILL(corners.last, 0);
        SIZED(&made, w.out, tris_of < AT_ONCE ? tris_of : AT_ONCE);
        for (; w.from < tris_of; w.from += AT_ONCE) {
            const size_t n = tris_of - w.from < AT_ONCE ? tris_of - w.from : AT_ONCE;
            share(n, 1024, threads, make, &w);
            for (size_t i = 0; i < n; i++) {
                Made *o = &AT(w.out, i);
                if (!o->is) continue;
                size_t c[3];
                corners_at(w.from + i, w.flip, c);
                for (int k = 0; k < 3; k++) o->face.nook[k] = known(m, &made, &corners, AT(t->mesh->corners, c[k]), &o->nook[k], w.skin.uv2 ? &w.skin.uv2[c[k]] : NULL, &s.nooks, &s.seconds);
                PUSH(m, s.faces, o->face);
                if (moments.n > 1 && once) PUSH(&made, taken, (uint32_t)(w.from + i));
            }
        }
        if (moments.n > 1 && once) going_of(m, &aside, &made, &moments, ti, points, least_, taken, (uint32_t)start, &going, threads);
        mem_close(&made);
        // Nothing painted: no stain, no wear.
        const bool colored = w.skin.color != NULL, laid = w.skin.uv != NULL;
        w.skin = (Skin){0};
        if (lets_go && AT(last, ti)) over.over(over.of, t->mesh);
        if (!colored) for (size_t i = first; i < s.mats.n; i++) { Material *a = &AT(s.mats, i); a->tint = a->wear.is = a->dirt.is = false; }
        for (size_t k = first; k < s.mats.n; k++) {
            Material *a = &AT(s.mats, k);
            size_t n = s.faces.n - start;
            const Face *faces = SPAN(s.faces, start, n);
            if (a->glass > 0.f && !a->thin && !a->water && !a->lens) {
                LIST(bool, Bools);
                Bools mine = {0};
                Tri3s tris = {0};
                Mem own_;
                mem_open(&own_);
                SIZED(&own_, mine, n); SIZED(&own_, tris, n);
                float reach = 0.f;
                for (size_t i = 0; i < n; i++) { mine.p[i] = faces[i].mat == k; tris.p[i] = lies(&s, (uint32_t)(start + i)); for (int c = 0; c < 9; c++) reach = mostf(reach, fabsf(tris.p[i].p[c / 3].c[c % 3])); }
                const bool closes = scene_closes(&own_, tris.p, mine.p, n, reach, threads);
                mem_close(&own_);
                if (!closes) {
                    PUSH(m, s.notes, say(m, a->name, " is glass on a surface that does not close, so it is drawn as a thin pane; close it, or say thin=True"));
                    material_as_pane(a);
                    continue;
                }
            }
            bool any = false;
            for (size_t i = 0; i < n && !any; i++) any = faces[i].mat == k;
            if (material_needs_uv(a) && !laid && any) PUSH(m, s.notes, say(m, a->name, " has a picture and its mesh no UVs: one point of it colours all"));
            V3 glow = material_mean_emit(a, &tables->linear);
            if (!any || !(glow.c[0] > 0.f || glow.c[1] > 0.f || glow.c[2] > 0.f)) continue;
            Lits lit = {0};
            for (size_t i = 0; i < n; i++) if (faces[i].mat == k) {
                const Tri3 at = lies(&s, (uint32_t)(start + i));
                PUSH(m, lit, (Lit){(uint32_t)(start + i), at, twice(&at) / 2.f});
            }
            PUSH(m, glows, (Glow){once ? SIZE_MAX : kinds.n, glow, lit});
        }
        if (!once) PUSH(m, kinds, (Kind_){start, s.faces.n, t});
    }
    size_t moving = going.tri.n, many = moments.n;
    if (moving) {
        // What goes about is put last, in the order it has.
        Flags goes = {0}; Ids to = {0}; Tri3s at = {0}; Faces faces = {0};
        SIZED(&aside, goes, s.faces.n); FILL(goes, 0);
        for (size_t i = 0; i < moving; i++) AT(goes, AT(going.tri, i)) = 1;
        size_t next[2] = {0, s.faces.n - moving}, still = next[1];
        SIZED(&aside, to, s.faces.n);
        for (size_t i = 0; i < s.faces.n; i++) {
            const size_t n = next[AT(goes, i)]++;
            AT(to, i) = (uint32_t)n;
            if (AT(goes, i)) PUSH(&aside, faces, AT(s.faces, i)); else AT(s.faces, n) = AT(s.faces, i);
        }
        for (size_t i = 0; i < moving; i++) AT(s.faces, still + i) = AT(faces, i);
        for (size_t g = 0; g < glows.n; g++) { Lits l = AT(glows, g).lit; for (size_t i = 0; i < l.n; i++) l.p[i].tri = AT(to, l.p[i].tri); }
        for (size_t i = 0; i < moving; i++) for (size_t k = 0; k < many; k++) {
            Tri3 q = AT(going.at, i * many + k);
            V3 ng = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
            Face *f = &AT(s.faces, still + i);
            for (int c = 0; c < 3; c++) f->flat = f->flat && dot(scene_unpacked(AT(going.ways, i * many + k).v[c]), ng) > .9999f;
        }
        for (size_t k = 0; k < many; k++) for (size_t i = 0; i < moving; i++) PUSH(&aside, at, AT(going.at, i * many + k));
        s.goes = (SceneGoes){.is = true, .first = (uint32_t)still, .normals = going.ways};
        if (!moving_new(m, at, many, threads, &s.goes.tree)) give_up("fewer than two moments");
    }
    // All of them are taken in: what no mesh was told of by its own name goes too, before the trees, which take as much as all the triangles.
    if (lets_go) over.over(over.of, NULL);
    // What goes about was moved past them.
    size_t first = (kinds.n ? AT(kinds, 0).from : s.faces.n) - moving;
    CrowdManys crowd = {0};
    for (size_t j = 0; j < kinds.n; j++) {
        const Kind_ *k = &AT(kinds, j);
        size_t from = k->from - moving, n = k->to - k->from;
        CrowdMany c = {.tris = places_of(&s, from, n), .first = (uint32_t)from};
        for (size_t i = 0; i < k->t->many.n; i++) {
            Xf a;
            const Twin *w = &AT(k->t->many, i);
            for (int r = 0; r < 3; r++) for (int x = 0; x < 4; x++) a.m[r][x] = (double)w->xf.m[r][x];
            PUSH(m, c.places, (CrowdPlace){xf_after(&k->t->xf, &a), w->tint});
        }
        PUSH(m, crowd, c);
    }
    s.crowd = crowd_new(m, crowd, CROWD_MORE, threads);
    // Each lamp is aimed for by itself, the brightest first; of a thing that is there many times each lamp of each.
    LIST(Groups, GroupLists);
    Groups groups = {0}; GroupLists own = {0};
    for (size_t i = 0; i < kinds.n; i++) PUSH(m, own, (Groups){0});
    for (size_t g = 0; g < glows.n; g++) {
        Glow a = AT(glows, g);
        LitLists apart = lamp_apart(m, a.lit, 256);
        for (size_t i = 0; i < apart.n; i++) {
            Lits l = AT(apart, i);
            Groups *to = a.kind == SIZE_MAX ? &groups : &AT(own, a.kind);
            for (size_t j = 0; j < l.n; j++) AT(s.faces, l.p[j].tri).group = (uint32_t)to->n;
            PUSH(m, *to, light_group(m, a.glow, l));
        }
    }
    // As far as any corner of one that goes about ever gets, it may light what is there.
    size_t single = groups.n;
    if (moving) for (size_t g = 0; g < single; g++) {
        Group *a = &AT(groups, g);
        for (size_t i = 0; i < a->tris.n; i++) for (size_t k = 0; k < many && a->tris.p[i].tri >= s.goes.first; k++) {
            Tri3 q = moving_tri(&s.goes.tree, a->tris.p[i].tri - s.goes.first, (float)k / (float)(many - 1));
            for (int c = 0; c < 3; c++) a->reach = mostf(a->reach, len(sub(q.p[c], a->mid)));
        }
    }
    Ids begin = {0}, of = {0};
    bool some = false;
    for (size_t i = 0; i < own.n; i++) some |= AT(own, i).n > 0;
    if (some) for (size_t i = 0; i < s.crowd.put.n; i++) {
        const CrowdPut *p = &AT(s.crowd.put, i);
        const Groups *mine = &AT(own, AT(s.crowd.kinds, p->kind).of);
        if (!mine->n || groups.n + mine->n > LAMP_ROOM) { PUSH(m, begin, UINT32_MAX); continue; }
        PUSH(m, begin, (uint32_t)(groups.n - single));
        for (size_t g = 0; g < mine->n; g++) PUSH(m, groups, light_put(&mine->p[g], &p->out));
    }
    Keyeds keys = {0}, spare = {0};
    for (size_t i = 0; i < groups.n; i++) PUSH(m, keys, (Keyed){(uint64_t)(~((uint32_t)rank(light_power(&AT(groups, i))) ^ 0x80000000u)), (uint32_t)i});
    sort_keyed(m, &keys, &spare, 1);
    Groups sorted = {0};
    SIZED(m, of, groups.n - single);
    for (size_t i = 0; i < groups.n; i++) {
        size_t was = AT(keys, i).v;
        const Group *g = &AT(groups, was);
        PUSH(m, sorted, *g);
        if (was >= single) AT(of, was - single) = (uint32_t)i;
        else for (size_t j = 0; j < g->tris.n; j++) AT(s.faces, g->tris.p[j].tri).group = (uint32_t)i;
    }
    s.lights = light_all(m, list, sorted, world, begin, of);
    for (size_t i = 0; i < s.faces.n; i++) s.asks |= !s.faces.p[i].seen;
    for (size_t i = 0; i < s.mats.n; i++) s.asks |= s.mats.p[i].holes != HOLES_NONE || s.mats.p[i].glass > 0.f || s.mats.p[i].ink;
    for (size_t i = 0; i < s.mats.n; i++) if (s.mats.p[i].bands > s.bands) s.bands = s.mats.p[i].bands;
    mem_close(&aside);
    s.tree = bvh_wide_of(m, places_of(&s, 0, first), threads);
    return s;
}

// ------------------------------------------------------------------ what flames cast
/// How much more a small flame gives than its picture's brightness has it, and what that comes to at most: square metres of it as seen
/// from one side. A torch as large as that gives what it shows.
#define CAST_BY 110.f
#define CAST_MOST .016f
static bool a_flame(const char *name) {
    for (; *name; name++) {
        int k = 0;
        while (k < 5 && (name[k] | 32) == "flame"[k]) k++;
        if (k == 5) return true;
    }
    return false;
}
/// A flame that is many see-through cards through one another, or several such: each by the box of its own, what it sends any way, and that much light from as large
/// a flame as it is seen to be.
typedef struct { V3 lo, hi, sends; } Shed;
LIST(Shed, Shedders);
static void shed_put(Mem *m, Shedders *all, Shed is) {
    for (size_t i = 0; i < all->n;) {
        const Shed *o = &all->p[i];
        bool meet = true;
        for (int k = 0; k < 3; k++) meet &= o->lo.c[k] <= is.hi.c[k] && is.lo.c[k] <= o->hi.c[k];
        if (!meet) { i++; continue; }
        is = (Shed){lower(is.lo, o->lo), upper(is.hi, o->hi), add(is.sends, o->sends)};
        all->p[i] = all->p[--all->n];
        i = 0;                                                       // larger now, it may meet one that it passed by
    }
    PUSH(m, *all, is);
}
static V3 shed_of(const Material *a, const Linear *l, const Skin *skin, size_t f) {
    enum { SIDE = 12 };
    V3 sum = {{0.f, 0.f, 0.f}};
    for (int i = 0; i < SIDE * SIDE; i++) {
        float u = ((float)(i % SIDE) + .5f) / (float)SIDE, v = ((float)(i / SIDE) + .5f) / (float)SIDE;
        if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
        V2 uv = {{0.f, 0.f}};
        if (skin->uv) for (int x = 0; x < 2; x++) uv.c[x] = skin->uv[f * 3].c[x] * (1.f - u - v) + skin->uv[f * 3 + 1].c[x] * u + skin->uv[f * 3 + 2].c[x] * v;
        Read r;
        material_read(a, l, uv, v3(1.f, 1.f, 1.f), 1.5f, 0.f, FLT_MAX, &r);
        sum = add(sum, mul(r.emit, material_there(a, l, uv, 1.f)));
    }
    return mul(sum, 1.f / (float)(SIDE * SIDE));
}
/// A picture shows a flame far darker than it is beside all it lights: the rest comes from a ball round it that no path meets.
Lamps scene_cast(Mem *m, const SceneTables *tables, Things things, size_t room) {
    Lamps out = {0};
    for (size_t ti = 0; ti < things.n; ti++) {
        const Thing *t = &AT(things, ti);
        Skin skin = skin_of(t->mesh);
        for (size_t k = 0; k < t->mats.n; k++) {
            const Material *a = &AT(t->mats, k);
            if (!a_flame(a->name) || !(a->emit.c[0] > 0.f || a->emit.c[1] > 0.f || a->emit.c[2] > 0.f)) continue;
            V3 sum = v3(0.f, 0.f, 0.f);
            float all = 0.f;
            Lits lit = {0};
            Shedders sheds = {0};
            for (size_t f = 0; f < t->mesh->corners.n / 3; f++) {
                size_t mat = skin.mat ? skin.mat[f] : 0;
                if ((mat < t->mats.n ? mat : t->mats.n - 1) != k) continue;
                Tri3 q; V2 mid = {{0.f, 0.f}}; Read r;
                for (int c = 0; c < 3; c++) q.p[c] = AT(t->mesh->at, AT(t->mesh->corners, f * 3 + (size_t)c));
                float area = twice(&q) / 2.f;
                if (material_sheds(a)) { shed_put(m, &sheds, (Shed){lower(lower(q.p[0], q.p[1]), q.p[2]), upper(upper(q.p[0], q.p[1]), q.p[2]), mul(shed_of(a, &tables->linear, &skin, f), area / 2.f)}); continue; }
                // By where it lies in its picture, of which a flame is a small part.
                if (skin.uv) for (int x = 0; x < 2; x++) mid.c[x] = (skin.uv[f * 3].c[x] + skin.uv[f * 3 + 1].c[x] + skin.uv[f * 3 + 2].c[x]) / 3.f;
                material_read(a, &tables->linear, mid, v3(1.f, 1.f, 1.f), 1.5f, 0.f, FLT_MAX, &r);
                sum = add(sum, mul(r.emit, area)); all += area;
                PUSH(m, lit, (Lit){(uint32_t)f, q, area});
            }
            if (all <= 0.f && !sheds.n) continue;
            V3 glow = mul(sum, all > 0.f ? 1.f / all : 0.f);
            LampAts flames = all > 0.f ? lamp_flames(m, lit) : (LampAts){0};
            for (size_t i = 0; i < sheds.n; i++) {
                const V3 d = sub(sheds.p[i].hi, sheds.p[i].lo);
                const float long_ = mostf(mostf(d.c[0], d.c[1]), d.c[2]), thin = leastf(leastf(d.c[0], d.c[1]), d.c[2]), mid = d.c[0] + d.c[1] + d.c[2] - long_ - thin;
                PUSH(m, flames, (LampAt){mul(add(sheds.p[i].lo, sheds.p[i].hi), .5f), long_ * .53f, mostf(long_ * mid * .5f, 1e-9f)});
            }
            for (size_t i = 0; i < flames.n; i++) {
                LampAt l = AT(flames, i);
                if (sheds.n) glow = mul(sheds.p[i].sends, 1.f / l.power);
                float gives = leastf(CAST_BY * l.power, CAST_MOST) - l.power;
                if (gives <= 0.f) continue;
                // As much each way as the flame seen from a side would, that much brighter.
                size_t n = !t->many.n ? 1 : t->many.n < room ? t->many.n : room;
                for (size_t j = 0; j < n && out.n < room; j++) {
                    Xf x = t->xf;
                    if (t->many.n) { Xf p; for (int r = 0; r < 12; r++) p.m[r / 4][r % 4] = (double)AT(t->many, j).xf.m[r / 4][r % 4]; x = xf_after(&t->xf, &p); }
                    Light b = light_ball(xf_point(&x, l.mid), l.reach * cbrtf((float)fabs(xf_size(&x))), v3(1.f, 1.f, 1.f));
                    b.glow = mul(glow, gives / (PI_F * l.reach * l.reach)); b.ghost = true;
                    PUSH(m, out, b);
                }
            }
        }
    }
    return out;
}
