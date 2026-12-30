#include <float.h>
#include <stdlib.h>
// A crowd made: its pieces once, each cut out of the figure it was dressed on and thinned, their pictures on one sheet, and then one person after
// another laid together of them (folk/folk.h).
#include "file/json.h"
#include "over/in.h"
#include "fig/body.h"
#include "fig/people.h"
#include "folk/in.h"
#include "folk/deal.h"
#include "look/body.h"
#include "paint/shelf.h"

typedef struct { Bytes key; FolkLike like; FolkBase base; } Base;
LIST(Base, Bases);
/// guise: the look all of it is made over in, NULL for real; one: the sheet as they share it then, bare: as it was, to read colours off.
struct FolkMade { const FolkSaid *said; const RGuise *guise; GuiseSheet one, bare; uint8_t key[32]; FolkMakePieces pieces; Bases bases; FolkSheet sheet, hair; Ids on_sheet, on_hair; uint32_t strands; size_t drawings; float strand; const char *mat, *mat_hair; Json look, look_hair; Words bones; Flags limbs; Joints mover; Clips clips; struct FolkMade *next; };

static const Ids *u32s(const Mesh *mesh, const char *name) { const Layer *l = mesh_layer(mesh, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
static bool said_of(const RTexts *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (recipe_is(l->p[i], name)) return true; return false; }
static Json material(Mem *m, const char *name, const Json *like) {
    JsonOut o = json_out(m, false); JsonWrong w; Json is; const Json *extras = like ? json_get(like, "extras") : NULL, *relay = extras ? json_get(extras, "relay") : NULL, *hair = relay ? json_get(relay, "hair") : NULL;
    json_open(&o, '{'); json_key(&o, "name"); json_say(&o, name);
    if (hair) { json_key(&o, "alphaMode"); json_say(&o, "MASK"); json_key(&o, "alphaCutoff"); json_real(&o, 0.36); json_key(&o, "doubleSided"); json_word(&o, "true"); }
    else { json_key(&o, "doubleSided"); json_word(&o, "true"); }
    json_key(&o, "extras"); json_open(&o, '{'); json_key(&o, "relay"); json_open(&o, '{');
    if (hair) { json_key(&o, "hair"); json_put(&o, hair); }
    json_key(&o, "tint"); json_word(&o, "true");
    json_close(&o, '}'); json_close(&o, '}'); json_close(&o, '}');
    if (!json_read(m, o.to.p, o.to.n, &is, &w)) give_up("a material that was written cannot be read");
    return is;
}

// ---- a piece
#define CROWN 0.045f                                               // of less than so many square metres hair is no head of it but a beard
/// Its mesh on the bones of everybody: what hung on a bone of its own hangs on the one that hung from.
static void hung(Mem *m, const Figure *f, const Words *bones, Hangs *skin) {
    Ids to = {0};
    for (size_t j = 0; j < f->joints.n; j++) {
        size_t at = NO_BONE;
        for (size_t up = j; up != NO_BONE && at == NO_BONE; up = AT(f->joints, up).parent) for (size_t k = 0; k < bones->n && at == NO_BONE; k++) if (!strcmp(bones->p[k], AT(f->joints, up).name)) at = k;
        PUSH(m, to, at == NO_BONE ? 0 : (uint32_t)at);
    }
    for (size_t v = 0; v < f->skin.n; v++) {
        Shares w = {0};
        for (int k = 0; k < HANGS; k++) {
            const Share x = f->skin.p[v].c[k]; const uint16_t b = (uint16_t)AT(to, x.bone); size_t i = 0;
            if (!(x.by > 0.f)) continue;
            while (i < w.n && w.p[i].bone != b) i++;
            if (i < w.n) w.p[i].by += x.by; else PUSH(m, w, ((Share){b, x.by}));
        }
        PUSH(m, *skin, rig_hang_on(w, 4));
    }
}
/// Points at one place are one point of the cloth, though each side of a seam has its own: they hang on the same bones, or it would come open.
typedef struct { V3 at; uint32_t v; } Spot; LIST(Spot, Spots);
static int by_place(const void *a, const void *b) { const Spot *x = a, *y = b; return x->at.c[0] != y->at.c[0] ? (x->at.c[0] < y->at.c[0] ? -1 : 1) : x->v < y->v ? -1 : x->v > y->v; }
static uint32_t root_of(Ids *of, uint32_t v) { while (AT(*of, v) != v) { of->p[v] = AT(*of, of->p[v]); v = of->p[v]; } return v; }
Ids folk_places(Mem *m, V3s at, float near) {
    Spots all = {0}; const size_t n = at.n; Ids o = {0};
    for (size_t v = 0; v < n; v++) { PUSH(m, all, ((Spot){at.p[v], (uint32_t)v})); PUSH(m, o, (uint32_t)v); }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_place);
    for (size_t i = 0; i < all.n; i++) for (size_t k = i + 1; k < all.n && all.p[k].at.c[0] - all.p[i].at.c[0] <= near; k++) if (len(sub(all.p[k].at, all.p[i].at)) <= near) {
        const uint32_t a = root_of(&o, all.p[i].v), b = root_of(&o, all.p[k].v);
        if (a < b) o.p[b] = a; else o.p[a] = b;
    }
    for (size_t v = 0; v < n; v++) o.p[v] = root_of(&o, (uint32_t)v);
    return o;
}
static void sewn(Mem *m, FolkThin *t, float near) {
    const size_t n = t->mesh.at.n;
    t->sewn = folk_places(m, t->mesh.at, near);
    // The weights of all at one place, summed at the first of them.
    LIST(Shares, All); All of = {0};
    SIZED(m, of, n); FILL(of, (Shares){0});
    for (size_t v = 0; v < n; v++) { Shares *w = &of.p[t->sewn.p[v]]; for (int j = 0; j < HANGS; j++) { const Share x = AT(t->skin, v).c[j]; size_t q = 0; if (!(x.by > 0.f)) continue; while (q < w->n && w->p[q].bone != x.bone) q++; if (q < w->n) w->p[q].by += x.by; else PUSH(m, *w, x); } }
    for (size_t v = 0; v < n; v++) if (t->sewn.p[v] == v && of.p[v].n) t->skin.p[v] = rig_hang_on(of.p[v], 4);
    for (size_t v = 0; v < n; v++) t->skin.p[v] = t->skin.p[t->sewn.p[v]];
}
/// A triangle that is a mere line, its third point on its long side, opens as the cloth bends there: its long side goes to the one beyond it instead.
static void unlined(Mem *m, Mesh *x) {
    Layer *uv = mesh_layer(x, "uv"), *normal = mesh_layer(x, "normal");
    x->corners = COPY_OF(m, x->corners);
    if (uv) uv->data.v2 = COPY_OF(m, uv->data.v2);
    if (normal) normal->data.v3 = COPY_OF(m, normal->data.v3);
    for (int turn = 0; turn < 3; turn++) for (size_t t = 0; t < faces_of(x); t++) {
        uint32_t *v = SPAN(x->corners, 3 * t, 3); float l[3], all = len(face_way(x, t)); int k = 0;
        for (int j = 0; j < 3; j++) { l[j] = len(sub(AT(x->at, v[(j + 1) % 3]), AT(x->at, v[j]))); if (l[j] > l[k]) k = j; }
        if (all > 0.06f * l[k] * l[k]) continue;
        const uint32_t a = v[k], b = v[(k + 1) % 3];
        for (size_t s = 0; s < faces_of(x); s++) for (int j = 0; j < 3 && s != t; j++) {
            uint32_t *w = SPAN(x->corners, 3 * s, 3);
            if (w[j] != b || w[(j + 1) % 3] != a) continue;
            // t: a b c, s: b a d. They become c d b and d c a, each corner as it was painted, where no seam runs between them.
            const size_t A = 3 * t + (size_t)k, B = 3 * t + (size_t)((k + 1) % 3), C = 3 * t + (size_t)((k + 2) % 3), B2 = 3 * s + (size_t)j, A2 = 3 * s + (size_t)((j + 1) % 3), D = 3 * s + (size_t)((j + 2) % 3);
            if (uv && (hypotf(uv->data.v2.p[A].c[0] - uv->data.v2.p[A2].c[0], uv->data.v2.p[A].c[1] - uv->data.v2.p[A2].c[1]) > 1e-4f || hypotf(uv->data.v2.p[B].c[0] - uv->data.v2.p[B2].c[0], uv->data.v2.p[B].c[1] - uv->data.v2.p[B2].c[1]) > 1e-4f)) goto next;
            const V3 pa = x->at.p[a], pb = x->at.p[b], pc = x->at.p[x->corners.p[C]], pd = x->at.p[x->corners.p[D]], one = cross(sub(pd, pc), sub(pb, pc)), two = cross(sub(pc, pd), sub(pa, pd)), way = face_way(x, s);
            if (!(dot(one, way) > 0.f) || !(dot(two, way) > 0.f)) goto next;
#define FLIPPED(list) do { const typeof((list).p[0]) a_ = (list).p[A], b_ = (list).p[B], c_ = (list).p[C], d_ = (list).p[D]; (list).p[3 * t] = c_; (list).p[3 * t + 1] = d_; (list).p[3 * t + 2] = b_; (list).p[3 * s] = d_; (list).p[3 * s + 1] = c_; (list).p[3 * s + 2] = a_; } while (0)
            if (uv) FLIPPED(uv->data.v2);
            if (normal) FLIPPED(normal->data.v3);
            FLIPPED(x->corners);
#undef FLIPPED
            goto next;
        }
next:;
    }
}
/// Where a rim was thinned away, its large triangles kept the ways it had faced: a hat with shadows like teeth. A corner that faces far off its own
/// triangle faces as those round it do that go on from it without an edge.
/// `far`: how far off is too far, as a cosine: the folds of cloth are meant to be softer than its triangles.
static void unbent(Mem *m, Mesh *x, const Ids *sewn, float far) {
    Layer *normal = mesh_layer(x, "normal"); Mem own; V3s ways = {0}; Ids first = {0}, next = {0};
    if (!normal || normal->data.kind != OF_V3) return;
    mem_open(&own);
    normal->data.v3 = COPY_OF(m, normal->data.v3);
    SIZED(&own, first, x->at.n); FILL(first, UINT32_MAX); SIZED(&own, next, x->corners.n);
    for (size_t t = 0; t < faces_of(x); t++) PUSH(&own, ways, face_way(x, t));
    for (size_t c = 0; c < x->corners.n; c++) { uint32_t *at = &AT(first, AT(*sewn, x->corners.p[c])); next.p[c] = *at; *at = (uint32_t)c; }
    for (size_t c = 0; c < x->corners.n; c++) {
        const V3 way = ways.p[c / 3], n = AT(normal->data.v3, c); const float l = len(way); V3 sum = {{0}};
        if (!(l > 1e-10f) || dot(n, way) > far * l) continue;
        for (uint32_t o = first.p[sewn->p[x->corners.p[c]]]; o != UINT32_MAX; o = next.p[o]) { const V3 w = ways.p[o / 3]; if (dot(w, way) > 0.7f * l * len(w)) sum = add(sum, w); }
        if (len(sum) > 1e-10f) normal->data.v3.p[c] = unit(sum);
    }
    mem_close(&own);
}
/// Only what is said to go through of a mesh's layers.
static Mesh plain(Mem *m, const Mesh *of) {
    static const char *const KEPT[] = {"normal", "uv"}; Mesh o = *of;
    o.layers = (Layers){0};
    for (size_t i = 0; i < 2; i++) { const Layer *l = mesh_layer(of, KEPT[i]); if (l) PUSH(m, o.layers, *l); }
    return o;
}
// Strips enough to cover a head are more triangles than one of a crowd has. So few of them are drawn on what fills them out: one skin round all
// the strips the same hair has where nobody counts, a little under their outside, painted as strands that run down it.
typedef struct { Mesh mesh[2]; Hangs skin[2]; V3 mid; } Round;             // for near by, and for where there are no strips over it
static bool hairy_face(const Figure *is, const FigAll *all, uint32_t mat) { for (size_t i = 0; i < all->maps.n; i++) if (!all->maps.p[i].made && !strcmp(all->maps.p[i].material, AT(is->mats, mat))) return true; return false; }
static bool rounded(Mem *m, const FolkAsk *ask, const struct FolkMade *f, const FolkPiece *p, Round *out, const char **why) {
    Mem own; FigAll all; RFigureRecipe r = *p->on; RFinish done = *r.done; RGroomRecipes full = {0}; const char *bad = NULL; Tris strips = {0}, skin = {0}; Ids from = {0}, body = {0};
    mem_open(&own);
    for (size_t i = 0; i < r.grooms.n; i++) { RGroomRecipe g = r.grooms.p[i]; g.tris.is = false; PUSH(&own, full, g); }
    done.lods = (Reals){0};
    r.done = &done; r.grooms = full;
    if (!ask->piece(ask->of, &own, &r, true, &all, &bad)) { *why = rig_words(m, "folk.piece() \"%s\": %s", fig_word(m, p->name), bad); mem_close(&own); return false; }
    const Figure *is = all.is; const Ids *mat = u32s(&is->mesh, "mat"), *named = u32s(&is->mesh, "named");
    for (uint32_t t = 0; mat && t < mat->n; t++) {
        const uint32_t *c = SPAN(is->mesh.corners, 3 * (size_t)t, 3); const char *of = named && t < named->n && named->p[t] < is->named.n ? is->named.p[named->p[t]] : AT(is->mats, mat->p[t]);
        if (hairy_face(is, &all, mat->p[t])) { PUSH(&own, strips, ((Tri){{c[0], c[1], c[2]}})); PUSH(&own, from, c[0]); }
        else if (!strcmp(of, "Skin") || !strcmp(of, "Head")) { PUSH(&own, skin, ((Tri){{c[0], c[1], c[2]}})); for (int k = 0; k < 3; k++) PUSH(&own, body, c[k]); }
    }
    // Round the head it grew on.
    const Pose g = rig_stands(&own, is);
    *out = (Round){.mid = v3(0.f, 0.f, 0.f)};
    for (size_t j = 0; j < is->joints.n; j++) if (!strcmp(is->joints.p[j].name, "head")) out->mid = add(AT(g, j).t, v3(0.f, 0.f, 0.09f));
    // Where it hangs its last few centimetres are strips alone: a shut shape would end there as if it were cut off with a spade.
    float low[24]; Tris inner = {0}; Ids corners = {0};
    for (int k = 0; k < 24; k++) low[k] = FLT_MAX;
#define ROUND_AT(t) const V3 q = sub(AT(is->mesh.at, strips.p[t].v[0]), out->mid); const size_t way = (size_t)within((double)((atan2f(q.c[0], -q.c[1]) / 6.2831853f + 0.5f) * 24.f), 0., 23.)
    for (size_t t = 0; t < strips.n; t++) { ROUND_AT(t); low[way] = leastf(low[way], q.c[2]); }
    for (size_t t = 0; t < strips.n; t++) { ROUND_AT(t); if (q.c[2] > -0.13f || q.c[2] > low[way] + 0.045f) PUSH(&own, inner, strips.p[t]); for (int k = 0; k < 3; k++) PUSH(&own, corners, strips.p[t].v[k]); }
#undef ROUND_AT
    const Bvh on = bvh_new(&own, mesh_tri3s(&own, is->mesh.at, body), ask->threads), near_ = bvh_new(&own, mesh_tri3s(&own, is->mesh.at, corners), ask->threads);
    for (int far = 0; far < 2 && skin.n; far++) {
        Mesh all_; Flags keep = {0}; Hangs held = {0};
        if (!folk_round(&own, is->mesh.at, far ? strips : inner, 0.0075f, 0.0135f, far ? 0.001f : -0.004f, ask->threads, &all_)) continue;
        for (size_t v = 0; v < all_.at.n; v++) { Near n; const uint32_t c = bvh_nearest(&near_, all_.at.p[v], 0.2f, &n) ? AT(from, n.tri) : 0; PUSH(&own, held, AT(is->skin, c)); }
        for (size_t t = 0; t < faces_of(&all_); t++) {
            const uint32_t *v = SPAN(all_.corners, 3 * t, 3); const V3 q = mul(add(add(AT(all_.at, v[0]), AT(all_.at, v[1])), AT(all_.at, v[2])), 1.f / 3.f), way = unit(face_way(&all_, t)); Near n; bool in = false;
            if (bvh_nearest(&on, q, 0.08f, &n)) {
                const Tri3 *x = &AT(on.tris, n.tri); const V3 up = unit(cross(sub(x->p[1], x->p[0]), sub(x->p[2], x->p[0]))), off = sub(q, n.at);
                // What is in the head, and the side of it that lies on the head.
                in = dot(off, up) < 0.0005f || (len(off) < 0.016f && dot(way, up) < -0.35f);
            }
            PUSH(&own, keep, !in);
        }
        Figure whole_ = {.name = "Hair", .mesh = all_, .skin = held};
        whole_ = fig_with(m, &whole_, keep);
        out->mesh[far] = whole_.mesh;
        Figure x = *is; x.skin = whole_.skin;
        hung(m, &x, &f->bones, &out->skin[far]);
    }
    MEM_KEEP(m, &own, MEM_ROOT(*out));
    return true;
}
/// Strips that would lie in it go out onto it, those that lay deepest the least.
static void strips_onto(const Bvh *on, V3s at) {
    for (size_t v = 0; v < at.n; v++) {
        Near n;
        if (!bvh_nearest(on, at.p[v], 0.05f, &n)) continue;
        const Tri3 *x = &AT(on->tris, n.tri); const V3 up = unit(cross(sub(x->p[1], x->p[0]), sub(x->p[2], x->p[0]))); const float deep = -dot(sub(at.p[v], n.at), up);
        if (deep > -0.003f) at.p[v] = add(n.at, mul(up, 0.003f + 0.006f * expf(-mostf(deep, 0.f) / 0.012f)));
    }
}
/// `solid`: there will be no strips over it at any level, and what is seen of it is hair.
static void mop_under(Mem *m, const Round *of, int k, uint32_t T, bool solid, FolkThin *o) {
    static const float SHARES[2][FOLK_NEAR] = {{0.075f, 0.042f, 0.026f}, {0.13f, 0.065f, 0.026f}}; const float *const SHARE = SHARES[solid]; const bool alone = solid || k == 2; const Mesh *shape = &of->mesh[alone]; const Hangs *hang = &of->skin[alone]; const size_t many = faces_of(shape);
    if (!many) return;
    float area = 0.f;
    for (size_t t = 0; t < many; t++) area += 0.5f * len(face_way(shape, t));
    // A moustache takes less than hair down to the waist.
    const float large = withinf(sqrtf(area / 0.16f), 0.2f, 1.4f); Mesh less = folk_few(m, shape, place((double)((float)T * SHARE[k] * large))); Hangs held = {0};
    const Bvh on = bvh_new(m, mesh_tri3s(m, shape->at, shape->corners), 1); Data uv = {.kind = OF_V2};
    for (size_t v = 0; v < less.at.n; v++) { Near n; const uint32_t c = bvh_nearest(&on, less.at.p[v], 0.2f, &n) ? AT(shape->corners, 3 * (size_t)n.tri) : 0; PUSH(m, held, AT(*hang, c)); }
    for (size_t c = 0; c < less.corners.n; c++) {
        // Down the hair and round the head; a triangle over the seam at the back goes on over it.
        const V3 q = sub(less.at.p[less.corners.p[c]], of->mid), first = sub(less.at.p[less.corners.p[c - c % 3]], of->mid); float a = atan2f(q.c[0], -q.c[1]) / 6.2831853f, b = atan2f(first.c[0], -first.c[1]) / 6.2831853f;
        a -= roundf(a - b);
        PUSH(m, uv.v2, ((V2){{0.5f + 0.45f * sinf(6.2831853f * a), withinf(0.72f + q.c[2] / 0.75f, 0.02f, 0.98f)}}));
    }
    if (!mesh_set(m, &less, "uv", BY_CORNER, &uv)) give_up("a layer of another length");
    less = plain(m, &less);
    const Bvh thin_ = bvh_new(m, mesh_tri3s(m, less.at, less.corners), 1);
    o->mesh.at = COPY_OF(m, o->mesh.at);
    strips_onto(&thin_, o->mesh.at);
    mesh_add(m, &o->mesh, &less);
    for (size_t v = 0; v < held.n; v++) PUSH(m, o->skin, held.p[v]);
    for (size_t t = 0; t < faces_of(&less); t++) PUSH(m, o->tinted, 0);
}
/// A sole is no inner side, whatever it is sewn to.
static bool under_foot(const Figure *is, size_t t) { const uint32_t *v = SPAN(is->mesh.corners, 3 * t, 3); return unit(face_way(&is->mesh, t)).c[2] < -0.7f && mostf(mostf(AT(is->mesh.at, v[0]).c[2], AT(is->mesh.at, v[1]).c[2]), AT(is->mesh.at, v[2]).c[2]) < 0.06f; }
static bool piece_in(Mem *m, FolkAsk *ask, struct FolkMade *f, const FolkPiece *p, FolkMakePiece *out, const char **why) {
    FigAll all; Figure own, only; Flags part = {0}, keep = {0}; const char *bad = NULL; const bool hair = p->is == FOLK_HAIR, skin = p->is == FOLK_SKIN; const FigMap *map = NULL;
    RFigureRecipe r = *p->on; RFinish done = *r.done; const uint32_t T = f->said->tris;
    // Strips are made fewer by who made them: thinned as cloth is they would be holes.
    if (hair) { done.lods = (Reals){0}; PUSH(m, done.lods, 0.42); r.done = &done; }
    if (!ask->piece(ask->of, m, &r, true, &all, &bad)) { *why = rig_words(m, "folk.piece() \"%s\": %s", fig_word(m, p->name), bad); return false; }
    const Figure *is = all.is; const Ids *named = u32s(&is->mesh, "named"), *mat = u32s(&is->mesh, "mat"), *of = u32s(&is->mesh, "part"), *worn = u32s(&is->mesh, "worn"); const size_t faces = faces_of(&is->mesh);
    if (!mat) { *why = rig_words(m, "folk.piece() \"%s\" has no material", fig_word(m, p->name)); return false; }
    for (size_t i = 0; i < all.maps.n; i++) if (hair ? !all.maps.p[i].made : !map && all.maps.p[i].made) map = &all.maps.p[i];
    if (!map) { *why = rig_words(m, "folk.piece() \"%s\" came out with no pictures", fig_word(m, p->name)); return false; }
#define IS(t) (hair ? !strcmp(AT(is->mats, AT(*mat, t)), map->material) : named && AT(*named, t) < is->named.n && (skin ? !strcmp(is->named.p[named->p[t]], "Skin") || !strcmp(is->named.p[named->p[t]], "Head") || !strcmp(is->named.p[named->p[t]], "Eye") : said_of(&p->mats, is->named.p[named->p[t]])))
    // What goes with it, a collar, the laces of a boot, is of a part that any of its own stuffs is on.
    for (size_t t = 0; t < faces; t++) { const uint32_t n = of ? AT(*of, t) : 0; while (part.n <= n) PUSH(m, part, 0); if (IS(t)) part.p[n] = 1; }
    SIZED(m, keep, faces);
    size_t many = 0;
    for (size_t t = 0; t < faces; t++) many += keep.p[t] = IS(t) || (!hair && !skin && of && of->p[t] && AT(part, of->p[t]) && !strcmp(AT(is->mats, mat->p[t]), map->material));
    // Cloth of one thickness, drawn on both sides: the inner side a garment has (rig's `worn`, the odd ones) is half of its triangles, and seen at a hem.
    // Of a stuff that has only the one, as the belt round a coat has, that is all of it.
    Flags outer = {0};
    const size_t kinds = is->named.n + 1;
#define PLACE_(t) (AT(*worn, t) / 2 * kinds + (named && named->p[t] < is->named.n ? named->p[t] : is->named.n))
    for (size_t t = 0; t < faces && worn; t++) { while (outer.n <= PLACE_(t)) PUSH(m, outer, 0); if (worn->p[t] % 2 == 0) outer.p[PLACE_(t)] = 1; }
    for (size_t t = 0; t < faces && worn; t++) if (keep.p[t] && worn->p[t] % 2 == 1 && (outer.p[PLACE_(t)] || !IS(t)) && !(r.shoes.n && under_foot(is, t))) { keep.p[t] = 0; many--; }
#undef PLACE_
#undef IS
    if (!many) { *why = rig_words(m, "folk.piece() \"%s\" has nothing on it of what its texture() names", fig_word(m, p->name)); return false; }
    own = *is;
    own.clips = (Clips){0}; own.morphs = (Morphs){0};
    only = fig_with(m, &own, keep);
    *out = (FolkMakePiece){.is = p, .drawings = map->drawings};
    for (int k = 0; k < 3; k++) out->pic.png[k] = map->file[k];
    out->pic.want = map->size;
    for (size_t t = 0; t < faces_of(&only.mesh); t++) out->area += 0.5f * len(face_way(&only.mesh, t));
    for (size_t i = 0; i < is->mats.n && i < is->look.materials.n; i++) if (!strcmp(is->mats.p[i], map->material)) out->look = is->look.materials.p[i];
    // Which of its tints is on which triangle: that which is not said for a stuff is for the one there is most of.
    Floats much = {0}; uint32_t main_ = 0; const Ids *now = u32s(&only.mesh, "named");
    SIZED(m, much, is->named.n + 1);
    FILL(much, 0.f);
    for (size_t t = 0; now && t < now->n; t++) AT(much, now->p[t] < is->named.n ? now->p[t] : is->named.n) += len(face_way(&only.mesh, t));
    for (uint32_t i = 1; i < is->named.n; i++) if (much.p[i] > much.p[main_] && (skin || said_of(&p->mats, is->named.p[i]))) main_ = i;
    // Whether toes are left on who has it on.
    out->shut = !skin && !hair;
    for (size_t t = 0; t < faces && out->shut && named && r.shoes.n; t++) if (named->p[t] < is->named.n && !strcmp(is->named.p[named->p[t]], "Skin")) {
        const Hang *h = &AT(is->skin, AT(is->mesh.corners, 3 * t)); out->shut = !(h->c[0].by > 0.6f && !strncmp(AT(is->joints, h->c[0].bone).name, "ball", 4));
    }
    out->shut = out->shut && r.shoes.n; out->shoe = r.shoes.n > 0 && !skin && !hair;
    // It stands on its soles: down again to the floor its bare feet were on.
    const size_t hip = rig_joint(is, "pelvis"); const Pose g = rig_stands(m, is);
    for (size_t i = 0; hip != NO_BONE && i < f->bases.p[out->base].like.bones.n; i++) if (!strcmp(f->bases.p[out->base].like.bones.p[i].name, "pelvis")) out->lift = AT(g, hip).t.c[2];
    Round round_ = {0};
    if (hair && !rounded(m, ask, f, p, &round_, why)) return false;
    static const float SHARES[2][FOLK_NEAR] = {{1.f, 0.42f, 0.15f}, {1.f, 0.7f, 0.42f}}; const float *const SHARE = SHARES[out->shoe]; bool soft = false;     // of a shoe with fewer the toe is gone, and one sees a foot in it
    for (size_t t = 0; t < faces && worn; t++) soft |= keep.p[t] && worn->p[t];
    const float large = withinf(sqrtf(out->area / 0.62f), 0.3f, 1.3f) * 0.18f * (float)T, wish = skin ? 0.62f * (float)T : large;
    for (int k = 0; k < FOLK_NEAR; k++) {
        FolkThin *o = &out->thin[k]; Figure less = only; const size_t tris = place((double)(wish * SHARE[k]));
        if (hair) {
            if (k == 1 && all.many) {
                Figure low = all.lods[0]; const Ids *m2 = u32s(&low.mesh, "mat"); Flags on = {0};
                low.morphs = (Morphs){0};
                for (size_t t = 0; m2 && t < m2->n; t++) PUSH(m, on, !strcmp(AT(low.mats, m2->p[t]), map->material));
                less = fig_with(m, &low, on);
            }
        } else if (faces_of(&only.mesh) > tris && !fig_fewer(m, &only, (Clips){0}, tris > 40 ? tris : 40, ask->threads, &less, why)) return false;
        const Ids *n = u32s(&less.mesh, "named");
        o->mesh = plain(m, &less.mesh);
        hung(m, &less, &f->bones, &o->skin);
        for (size_t t = 0; t < faces_of(&less.mesh); t++) {
            uint32_t tint = hair ? 0 : UINT32_MAX;
            if (skin) tint = n && AT(*n, t) < is->named.n && !strcmp(is->named.p[n->p[t]], "Eye") ? 1 : 0;
            for (uint32_t i = 0; !hair && !skin && n && i < p->tints.n; i++) if (n->p[t] < is->named.n && (p->tints.p[i].mat.n ? recipe_is(p->tints.p[i].mat, is->named.p[n->p[t]]) : n->p[t] == main_)) tint = i;
            PUSH(m, o->tinted, tint);
        }
        if (hair) {
            // From afar there are no strips, only what lies under them.
            if (k == 2) { o->mesh = (Mesh){0}; o->skin = (Hangs){0}; o->tinted = (Ids){0}; }
            o->mop = faces_of(&o->mesh);
            // A beard is too thin for that: near by what is under its strips is the skin, as dark as it.
            if (k == 2 || out->area > CROWN) mop_under(m, &round_, k, T, false, o);
            if (f->guise) { FolkThin *x = &out->solid[k]; mop_under(m, &round_, k, T, true, x); sewn(m, x, 2e-4f); }
        }
        if (!hair && !skin) unlined(m, &o->mesh);
        sewn(m, o, hair || skin ? 2e-4f : 2e-3f);
        if (!hair && !skin && faces_of(&only.mesh) > tris) unbent(m, &o->mesh, &o->sewn, soft ? 0.3f : 0.8f);
        if (!k) out->round = !hair && !skin && hip != NO_BONE && folk_goes_round(&o->mesh, AT(g, hip).t.c[2]);
        if (!k && !hair && !skin && hip != NO_BONE) { float lo = FLT_MAX, hi = -FLT_MAX; const float high = AT(g, hip).t.c[2]; for (size_t v = 0; v < o->mesh.at.n; v++) { lo = leastf(lo, o->mesh.at.p[v].c[2]); hi = mostf(hi, o->mesh.at.p[v].c[2]); } out->legs = !out->round && lo < 0.8f * high && hi > 0.92f * high; out->waist = lo < 0.8f * high && hi > 0.92f * high && hi < 1.32f * high; }
    }
    const size_t tints = hair ? 1 : skin ? 2 : p->tints.n;
    for (uint32_t i = 0; i < tints; i++) {
        Flags on = {0}; D3 mean = d3(.5, .5, .5);
        for (size_t t = 0; t < out->thin[0].tinted.n; t++) PUSH(m, on, out->thin[0].tinted.p[t] == i);
        folk_mean(m, &out->pic.png[0], &out->thin[0].mesh, on, &mean, NULL);
        PUSH(m, out->means, mean);
    }
    // From afar nobody has a picture: a shirt that is painted on a skin is a colour of its triangles.
    { Flags all = {0}; D3 mean; for (size_t t = 0; t < faces_of(&out->thin[2].mesh); t++) PUSH(m, all, 1); folk_mean(m, &out->pic.png[0], &out->thin[2].mesh, all, &mean, &out->far); }
    return true;
}

// ---- what all of them share
static bool base_of(Mem *m, FolkAsk *ask, struct FolkMade *f, const RHumanRecipe *who, uint32_t *out, const char **why) {
    RHumanRecipe h = *who; Base b = {0};
    h.tris = 0; h.brows = h.bare_brow = h.bare_lid = false; h.hair = (typeof(h.hair)){0};
    recipe_say_whole(m, &b.key, recipe_way_RHumanRecipe(), &h);
    for (size_t i = 0; i < f->bases.n; i++) if (f->bases.p[i].key.n == b.key.n && !memcmp(f->bases.p[i].key.p, b.key.p, b.key.n)) { *out = (uint32_t)i; return true; }
    if (!folk_like(m, ask->lore(ask->of), &h, ask->threads, &b.like, why)) return false;
    *out = (uint32_t)f->bases.n;
    PUSH(m, f->bases, b);
    return true;
}
/// How many of a sheet's pixels a metre of what is on it has, all of it taken together.
static void fine_as(const struct FolkMade *f, const Ids *on, FolkSheet *sheet) {
    double flat = 0., real_ = 0.;
    for (size_t i = 0; i < on->n && i < sheet->spots.n; i++) {
        const Mesh *x = &AT(f->pieces, on->p[i]).thin[0].mesh; const Layer *uv = mesh_layer(x, "uv"); const double by = (double)(sheet->spots.p[i].by * (float)sheet->side);
        if (!uv || uv->data.kind != OF_V2) continue;
        for (size_t t = 0; t < faces_of(x); t++) {
            const V2 a = AT(uv->data.v2, 3 * t), b = AT(uv->data.v2, 3 * t + 1), c = AT(uv->data.v2, 3 * t + 2);
            flat += fabs((double)((b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]))) * by * by; real_ += (double)len(face_way(x, t));
        }
    }
    sheet->px = real_ > 0. ? (float)round(sqrt(flat / real_)) : 0.f;
}
/// The sheet in the look they have. Colours are what it is multiplied by, so how light it is under each piece is asked again.
static bool over_all(Mem *m, const FolkAsk *ask, struct FolkMade *f, const char **why) {
    f->bare = (GuiseSheet){.material = f->mat, .size = f->sheet.side, .tint = true};
    f->bare.pic[GUISE_COLOR] = f->sheet.png[0]; f->bare.pic[GUISE_NORMAL] = f->sheet.png[1]; f->bare.pic[GUISE_ORM] = f->sheet.png[2];
    const char *own = rig_words(m, "%s_%c%.*s", f->mat, f->guise->kind.p[0] - 'a' + 'A', (int)f->guise->kind.n - 1, f->guise->kind.p + 1);
    if ((*why = guise_crowd_sheet(m, f->guise, &f->bare, own, (double)f->sheet.side / (double)mostf(f->sheet.px, 1.f), ask->threads, &f->one))) return false;
    if (guise_crowd_formed(guise_is(f->guise))) return true;
    f->mat = own; f->bare = (GuiseSheet){0};
    for (size_t i = 0; i < f->on_sheet.n; i++) {
        FolkMakePiece *p = &f->pieces.p[f->on_sheet.p[i]]; const FolkSpot s = AT(f->sheet.spots, i); Mem now;
        mem_open(&now);
        for (int far = 0; far < 2; far++) {
            const FolkThin *t = &p->thin[far ? 2 : 0]; Mesh mesh = t->mesh; Data d = {.kind = OF_V2}; const Layer *uv = mesh_layer(&mesh, "uv");
            mesh.layers = COPY_OF(&now, mesh.layers);
            for (size_t c = 0; uv && c < mesh.corners.n; c++) { const V2 x = AT(uv->data.v2, c); PUSH(&now, d.v2, ((V2){{s.at.c[0] + s.by * x.c[0], s.at.c[1] + s.by * x.c[1]}})); }
            if (!uv || !mesh_set(&now, &mesh, "uv", BY_CORNER, &d)) continue;
            for (uint32_t q = 0; !far && q < p->means.n; q++) { Flags on = {0}; for (size_t k = 0; k < t->tinted.n; k++) PUSH(&now, on, t->tinted.p[k] == q); folk_mean(&now, &f->one.pic[GUISE_COLOR], &mesh, on, &p->means.p[q], NULL); }
            if (far) { Flags on = {0}; D3 mean; p->far = (D3s){0}; for (size_t k = 0; k < t->tinted.n; k++) PUSH(&now, on, 1); folk_mean(m, &f->one.pic[GUISE_COLOR], &mesh, on, &mean, &p->far); }
        }
        mem_close(&now);
    }
    // What hair is drawn with, all of its place.
    const FolkSpot s = AT(f->sheet.spots, f->strands); Mesh quad = mesh_of_tris(m, (V3s){0}, (Tris){0}); Data d = {.kind = OF_V2}; Flags on = {0}; D3 mean; V3s at = {0}; Tris two = {0};
    for (int i = 0; i < 4; i++) PUSH(m, at, v3((float)(i & 1), (float)(i >> 1), 0.f));
    PUSH(m, two, ((Tri){{0, 1, 2}})); PUSH(m, two, ((Tri){{1, 3, 2}}));
    quad = mesh_of_tris(m, at, two);
    for (size_t c = 0; c < 6; c++) { const V3 x = at.p[quad.corners.p[c]]; PUSH(m, d.v2, ((V2){{s.at.c[0] + s.by * x.c[0], s.at.c[1] + s.by * x.c[1]}})); }
    PUSH(m, on, 1); PUSH(m, on, 1);
    if (mesh_set(m, &quad, "uv", BY_CORNER, &d) && folk_mean(m, &f->one.pic[GUISE_COLOR], &quad, on, &mean, NULL)) f->strand = (float)((mean.c[0] + mean.c[1] + mean.c[2]) / 3.);
    return true;
}
/// What one of a crowd wears of it at a level: hair in a look has no strips.
static const FolkThin *thin_of(const struct FolkMade *f, const FolkMakePiece *p, int level) { return f->guise && p->is->is == FOLK_HAIR ? &p->solid[level] : &p->thin[level]; }
/// The skin itself, and what lies on it closer than a cloth does.
static Flags close_to(Mem *m, const FolkMakePiece *p, const FolkThin *t) { Flags o = {0}; SIZED(m, o, t->mesh.at.n); FILL(o, p->is->is == FOLK_SKIN); return o; }
static bool made_in(Mem *m, FolkAsk *ask, const FolkSaid *said, const RGuise *look, struct FolkMade *f, const char **why) {
    FolkPics sheet = {0}, hair = {0};
    f->said = said; f->guise = look;
    f->mat = rig_words(m, "M_%s", fig_word(m, said->name)); f->mat_hair = rig_words(m, "M_%s_Hair", fig_word(m, said->name));
    for (size_t i = 0; i < said->pieces.n; i++) {
        const FolkPiece *p = &said->pieces.p[i]; FolkMakePiece o = {.is = p}; Mem own; uint32_t base = 0; bool worn = false;
        for (size_t k = 0; k < said->people.n && !worn; k++) { worn = said->people.p[k].skin == i; for (size_t q = 0; q < said->people.p[k].on.n; q++) worn |= said->people.p[k].on.p[q].piece == i; }
        if (!p->on || !worn) { PUSH(m, f->pieces, o); continue; }
        if (!base_of(m, ask, f, p->on->human, &base, why)) return false;
        if (!f->bones.n) for (size_t k = 0; k < f->bases.p[0].like.bones.n; k++) PUSH(m, f->bones, f->bases.p[0].like.bones.p[k].name);
        o.base = base;
        mem_open(&own);
        const bool ok = piece_in(&own, ask, f, p, &o, why);
        MEM_KEEP(m, &own, MEM_ROOT(o), MEM_ROOT(*why));
        if (!ok) return false;
        o.base = base;
        // How far its soles raise it: what its hips are over those of who it was made on.
        for (size_t k = 0; k < f->bases.p[base].like.bones.n; k++) if (!strcmp(f->bases.p[base].like.bones.p[k].name, "pelvis")) o.lift = o.lift != 0.f ? o.lift - f->bases.p[base].like.bones.p[k].at.c[2] : 0.f;
        if (fabsf(o.lift) < 1e-4f) o.lift = 0.f;
        for (int k = 0; k < FOLK_NEAR && o.lift != 0.f; k++) for (size_t v = 0; v < o.thin[k].mesh.at.n; v++) o.thin[k].mesh.at.p[v].c[2] -= o.lift;
        PUSH(m, f->pieces, o);
    }
    for (size_t i = 0; i < f->bases.n; i++) f->bases.p[i].base = folk_base(m, &f->bases.p[i].like, ask->threads);
    for (size_t i = 0; i < f->pieces.n; i++) {
        FolkMakePiece *p = &f->pieces.p[i];
        if (!p->pic.want) continue;
        for (int k = 0; k < FOLK_NEAR; k++) for (int s = 0; s < 2; s++) { FolkThin *t = s ? &p->solid[k] : &p->thin[k]; if (t->mesh.at.n && t == thin_of(f, p, k)) t->ties = folk_ties(m, &f->bases.p[p->base].base, t->mesh.at, close_to(m, p, t), p->is->is == FOLK_HAIR, ask->threads); }
        // As fine as it is painted, but no finer than its size on the sheet is worth: a hat needs less than a coat.
        FolkPic x = p->pic; const bool is = p->is->is == FOLK_HAIR;
        const float wide_ = is ? 0.f : 420.f * sqrtf(p->area * 1.7f); uint32_t want = 64;
        while ((float)want < wide_ * 0.72f && want < x.want) want *= 2;
        x.want = is ? (x.want > 1024 ? 1024 : x.want) : p->is->is == FOLK_SKIN ? x.want : want;
        if (is && look) continue;
        if (is) { PUSH(m, f->on_hair, (uint32_t)i); PUSH(m, hair, x); f->drawings += p->drawings; if (f->look_hair.kind == JSON_NULL) f->look_hair = material(m, f->mat_hair, &p->look); }
        else { PUSH(m, f->on_sheet, (uint32_t)i); PUSH(m, sheet, x); }
    }
    // Bones for skirts, on everybody where anybody has one: they share all of them.
    bool round_ = false;
    for (size_t i = 0; i < f->pieces.n; i++) round_ |= f->pieces.p[i].round;
    for (int c = 0; c < FOLK_COLUMNS && round_; c++) for (int k = 0; k < FOLK_DOWN; k++) PUSH(m, f->bones, folk_skirt_bone(m, c, k));
    for (size_t j = 0; j < f->bones.n; j++) PUSH(m, f->limbs, (uint8_t)folk_limb(f->bones.p[j]));
    if (said->mover) {
        FigAll all; Mem own; const char *bad = NULL;
        mem_open(&own);
        const bool ok = ask->piece(ask->of, &own, said->mover, false, &all, &bad);
        if (ok) { f->mover = all.is->joints; f->clips = all.is->clips; } else *why = rig_words(&own, "how a crowd walks: %s", bad);
        MEM_KEEP(m, &own, MEM_ROOT(f->mover), MEM_ROOT(f->clips), MEM_ROOT(*why));
        if (!ok) return false;
    }
    f->look = material(m, f->mat, NULL);
    const FolkPic strands = folk_strands(m, 256, &f->strand);
    f->strands = (uint32_t)sheet.n;
    PUSH(m, sheet, strands);
    // Where its colours are only read off it none is as fine as a face near by wants it.
    if (!folk_sheet(m, sheet, look && guise_crowd_formed(guise_is(look)) && said->size > 1024 ? 1024 : said->size, false, ask->threads, &f->sheet, why)) return false;
    if (hair.n && !folk_sheet(m, hair, said->size > 2048 ? said->size / 2 : said->size, true, ask->threads, &f->hair, why)) return false;
    fine_as(f, &f->on_sheet, &f->sheet);
    fine_as(f, &f->on_hair, &f->hair);
    return !look || over_all(m, ask, f, why);
}
static const struct FolkMade *made(FolkAsk *ask, const RFigureRecipe *r, const char **why) {
    const FolkSaid *said = folk_of(r, NULL); const RGuise *look = guise_is(r->look) == GUISE_REAL ? NULL : r->look; Mem own; size_t cap = 0; ShelfKey key;
    if (!said) { *why = "one of a crowd that is not there: only the recipe that has the crowd can make him"; return NULL; }
    memcpy(&key, r->folk->of.key, 32);
    if (look) { Bytes is = {0}; mem_open(&own); recipe_say_whole(&own, &is, recipe_way_RGuise(), look); key = shelf_key_with(&key, is.p, is.n); mem_close(&own); }
    for (struct FolkMade *f = ask->kept; f; f = f->next) if (!memcmp(f->key, &key, 32)) return f;
    struct FolkMade *f = mem_grow(ask->m, NULL, &cap, 1, sizeof *f);
    *f = (struct FolkMade){0};
    mem_open(&own);
    const bool ok = made_in(&own, ask, said, look, f, why);
    MEM_KEEP(ask->m, &own, MEM_ROOT(*f), MEM_ROOT(*why));
    if (!ok) return NULL;
    memcpy(f->key, &key, 32);
    f->next = ask->kept;
    ask->kept = f;
    return f;
}
bool folk_maps(FolkAsk *ask, Mem *m, const RFigureRecipe *r, FigMaps *out, const char **why) {
    const struct FolkMade *f = made(ask, r, why);
    if (!f) return false;
    *out = (FigMaps){0};
    if (f->guise && guise_crowd_formed(guise_is(f->guise))) { ask->looked(ask->of, m, &f->one, out); return true; }
    if (f->guise) {
        const FolkSheet s = {.png = {f->one.pic[GUISE_COLOR], f->one.pic[GUISE_NORMAL], f->one.pic[GUISE_ORM]}, .side = f->one.size, .px = roundf(f->sheet.px * (float)f->one.size / (float)f->sheet.side), .mean = f->sheet.mean};
        ask->maps(ask->of, m, f->mat, &s, 0, out);
        return true;
    }
    ask->maps(ask->of, m, f->mat, &f->sheet, 0, out);
    if (f->on_hair.n) ask->maps(ask->of, m, f->mat_hair, &f->hair, f->drawings, out);
    return true;
}

// ---- somebody
typedef struct { const FolkMakePiece *is; const FolkOn *on; FolkGoes goes; D3s tints; FolkSpot spot; bool hair, round; } Worn;
LIST(Worn, Worns);
static float rolled(uint32_t *d) { *d = *d * 1664525u + 1013904223u; return (float)(*d >> 8) / 16777216.f; }
static uint8_t byte_(double x) { return (uint8_t)(within(x, 0., 1.) * 255. + 0.5); }
/// What a picture's mean is to be multiplied by to come out in a colour. More than all of it there is not: the picture is as light as its cloth can be.
static D3 tinted(D3 want, D3 mean) { D3 o; for (int k = 0; k < 3; k++) o.c[k] = least(want.c[k] / most(mean.c[k], 1e-3), 1.); return o; }
static bool hair_is_crown(const FolkMakePiece *p) { return p->area > CROWN; }     // and not a beard
/// How much of what is right over each point of the head is hair: rays out of it, a little to every side.
typedef struct { const FolkLayer *skin; const Wide *hair; V3 head; Floats out; bool beard; } Scalp;
static void scalp_some(void *of, size_t from, size_t to) {
    const Scalp *w = of;
    for (size_t v = from; v < to; v++) {
        const V3 p = w->skin->at.p[v], n = w->skin->up.p[v]; int many = 0; Hit hit;
        w->out.p[v] = 0.f;
        // The face has none, whatever hangs over it: no more than what is a brow's height over its middle, or behind the ears.
        const V3 d = sub(p, w->head);
        if (w->beard ? len(d) > 0.2f || d.c[2] > 0.05f || d.c[1] > 0.01f : len(d) > 0.2f || !(d.c[2] > (d.c[1] < -0.04f ? 0.072f : 0.045f) || d.c[1] > 0.02f) || d.c[2] < -0.07f) continue;
        const V3 x = unit(cross(n, fabsf(n.c[2]) < 0.8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), y = cross(n, x);
        for (int i = 0; i < 9; i++) { const float a = 6.2831853f * (float)i / 8.f, s = i == 8 ? 0.f : 0.8f; many += wide_ray(w->hair, add(p, mul(n, -0.002f)), unit(add(n, add(mul(x, s * cosf(a)), mul(y, s * sinf(a))))), 0.022f, &hit); }
        // Not of a brow: a triangle there is large, and one dark corner would be a smudge down to the eyes.
        w->out.p[v] = !w->beard && d.c[1] < -0.04f && n.c[1] < -0.55f ? 0.f : withinf(((float)many - 3.f) / 5.f, 0.f, 1.f);
    }
}
static void scalp(Mem *m, const FolkLayer *skin, const FolkLayer *hair, V3 head, bool beard, unsigned threads, Floats *out) {
    Mem own; Ids c = {0}; Floats now = {0};
    SIZED(m, now, skin->at.n);
    mem_open(&own);
    for (size_t t = 0; t < hair->tris.n; t++) for (int k = 0; k < 3; k++) PUSH(&own, c, hair->tris.p[t].v[k]);
    const Wide tree = bvh_wide_over(&own, mesh_tri3s(&own, hair->at, c), threads); Scalp w = {skin, &tree, head, now, beard};
    share(skin->at.n, 64, threads, scalp_some, &w);
    while (out->n < now.n) PUSH(m, *out, 0.f);
    for (size_t v = 0; v < now.n; v++) out->p[v] = mostf(out->p[v], now.p[v] * (beard ? 0.8f : 1.f));
    mem_close(&own);
}
static FolkRound round_him(Mem *m, const struct FolkMade *f, const FolkThin *t, V3s at) {
    FolkRound o = {.at = at, .corners = t->mesh.corners, .sewn = t->sewn};
    for (size_t v = 0; v < at.n; v++) { float arm = 0.f; for (int j = 0; j < HANGS; j++) if (AT(f->limbs, AT(t->skin, v).c[j].bone) == FOLK_REST) arm += t->skin.p[v].c[j].by; PUSH(m, o.some, arm < 0.2f); }
    return o;
}
/// One make of all he wears put together. `flat`: with the mean colour of everything in its points, and hair as a mop, for what is made of him from afar.
static bool laid(Mem *m, const FolkAsk *ask, const struct FolkMade *f, uint32_t index, const FolkLike *like, const FolkSkirt *skirt, const Worns *worn, int level, bool flat, Figure *out, const char **why) {
    FolkLayers layers = {0}; Ids of = {0}; Mesh all = {0}; Hangs skin = {0}; uint32_t dice = index * 977u + 5u;
    (void)why;
    LIST(Mesh, Meshes_); Meshes_ meshes = {0};
    for (size_t i = 0; i < worn->n; i++) {
        const Worn *w = &worn->p[i]; const FolkThin *t = thin_of(f, w->is, level); FolkLayer l = {.mop = t->mop, .hair = w->hair, .beard = w->hair && !hair_is_crown(w->is), .skin = w->is->is->is == FOLK_SKIN, .round = w->round, .waist = w->is->waist}; Mesh mesh = t->mesh;
        if (!mesh.at.n) continue;
        l.at = folk_onto(m, &w->goes, &t->ties, mesh.at, &l.under, ask->threads);
        // A floor is as flat for everybody: a sole stands on it as it did, whatever the foot in it is like.
        for (size_t v = 0; v < mesh.at.n && w->is->shoe; v++) { const float high = mesh.at.p[v].c[2] + w->is->lift; l.at.p[v].c[2] += (mesh.at.p[v].c[2] - l.at.p[v].c[2]) * withinf(1.6f - high / 0.03f, 0.f, 1.f); }
        // The eyes are balls: they go over whole.
        const FolkLike *was = &f->bases.p[w->is->base].like;
        const Layer *normal = mesh_layer(&mesh, "normal"); Data up = {.kind = OF_V3};
        Flags eye = {0};
        SIZED(m, eye, mesh.at.n); FILL(eye, 0);
        SIZED(m, l.up, mesh.at.n); FILL(l.up, v3(0.f, 0.f, 0.f));
        for (size_t c = 0; l.skin && c < mesh.corners.n; c++) if (AT(t->tinted, c / 3) == 1) eye.p[mesh.corners.p[c]] = 1;
        for (size_t v = 0; v < mesh.at.n; v++) if (eye.p[v]) { const float side = mesh.at.p[v].c[0] < 0.f ? -1.f : 1.f; const V3 a = v3(side * was->eye.c[0], was->eye.c[1], was->eye.c[2]), b = v3(side * like->eye.c[0], like->eye.c[1], like->eye.c[2]); l.at.p[v] = add(b, mul(sub(mesh.at.p[v], a), like->ball / was->ball)); }
        for (size_t c = 0; c < mesh.corners.n; c++) { const uint32_t v = mesh.corners.p[c]; const V3 n = normal ? AT(normal->data.v3, c) : v3(0.f, 0.f, 1.f), to = eye.p[v] ? n : folk_up(&w->goes, &t->ties, v, n); PUSH(m, up.v3, to); l.up.p[v] = add(l.up.p[v], to); }
        for (size_t v = 0; v < l.up.n; v++) if (AT(t->sewn, v) != v) l.up.p[t->sewn.p[v]] = add(l.up.p[t->sewn.p[v]], l.up.p[v]);
        for (size_t v = 0; v < l.up.n; v++) l.up.p[v] = unit(l.up.p[t->sewn.p[v]]);
        l.sewn = t->sewn; l.hang = t->skin;
                for (size_t c = 0; c + 2 < mesh.corners.n; c += 3) PUSH(m, l.tris, ((Tri){{mesh.corners.p[c], mesh.corners.p[c + 1], mesh.corners.p[c + 2]}}));
        mesh.layers = COPY_OF(m, mesh.layers);
        if (!mesh_set(m, &mesh, "normal", BY_CORNER, &up)) give_up("a layer of another length");
        if (l.skin) {
            // In a shoe toes are looked for by nobody, and a foot from well inside of it: it has another arch than the one the shoe was made on.
            bool shod = false;
            for (size_t k = 0; k < worn->n; k++) shod |= worn->p[k].is->shut;
            SIZED(m, l.in, mesh.at.n);
            for (size_t v = 0; v < mesh.at.n; v++) { const V3 d = sub(l.at.p[v], like->head); PUSH(m, l.face, len(d) < 0.25f && d.c[1] < -0.035f && d.c[2] > -0.06f && d.c[2] < 0.115f && fabsf(d.c[0]) < 0.065f); }
            for (size_t v = 0; v < mesh.at.n; v++) { const Share *h = AT(t->skin, v).c; const char *bone = AT(f->bones, h[0].bone); l.in.p[v] = shod && !strncmp(bone, "ball", 4) ? FLT_MAX : shod && !strncmp(bone, "foot", 4) ? 0.02f : 0.008f; }
        }
        PUSH(m, layers, l); PUSH(m, of, (uint32_t)i); PUSH(m, meshes, mesh);
    }
    FolkRound skirts[2]; const FolkRound *over = NULL; int turn = 0;
    for (size_t i = layers.n; i-- > 0;) if (layers.p[i].round) { FolkRound *r = &skirts[turn]; *r = round_him(m, f, &worn->p[of.p[i]].is->thin[level], layers.p[i].at); folk_skirted(m, skirt, &f->bones, r, over, &layers.p[i].hang); over = r; turn = !turn; }
    folk_worn(m, &layers, &f->limbs, skirt->top, ask->threads);
    for (size_t i = 0; i < layers.n; i++) {
        const FolkLayer *l = &layers.p[i]; const Worn *w = &worn->p[of.p[i]]; const FolkThin *t = thin_of(f, w->is, level); Mesh mesh = meshes.p[i]; Hangs hangs = l->hang; Flags keep = l->keep; Ids tint = t->tinted;
        mesh.at = l->at;
        {
            Layer *uv = mesh_layer(&mesh, "uv"); Data d = {.kind = OF_V2};
            for (size_t c = 0; c < mesh.corners.n; c++) { const V2 x = uv ? AT(uv->data.v2, c) : (V2){{0.f, 0.f}}; const FolkSpot s = w->hair && c / 3 >= t->mop ? f->sheet.spots.p[f->strands] : w->spot; PUSH(m, d.v2, ((V2){{s.at.c[0] + s.by * x.c[0], s.at.c[1] + s.by * x.c[1]}})); }
            if (!mesh_set(m, &mesh, "uv", BY_CORNER, &d)) give_up("a layer of another length");
        }
        // Under hair a scalp is as dark as hair is: soft, for a hairline is.
        Floats under = {0}; D3 dark = d3(1., 1., 1.);
        if (l->skin && !flat) for (size_t q = 0; q < layers.n; q++) if (layers.p[q].hair && worn->p[of.p[q]].is->look.kind != JSON_NULL) {
            const Worn *h = &worn->p[of.p[q]]; const D3 had = w->is->means.p[0];
            for (int a = 0; a < 3; a++) dark.c[a] = within(h->tints.p[0].c[a] * h->is->means.p[0].c[a] * 0.8 / most(had.c[a], 1e-3), 0., 1.);
            scalp(m, l, &layers.p[q], like->head, !hair_is_crown(h->is), ask->threads, &under);
        }
        Data color = {.kind = OF_RGBA8}, mat = {.kind = OF_U32}, part = {.kind = OF_U32}, over = {.kind = OF_U32}, eyes = {.kind = OF_U32}; float lock = 1.f; const bool strips_too = t->mop > 0; const FolkLike *was = &f->bases.p[w->is->base].like; const bool skin_ = w->is->is->is == FOLK_SKIN;
        for (size_t t_ = 0; t_ < faces_of(&mesh); t_++) {
            const bool strips = w->hair && t_ < t->mop; const uint32_t k = AT(tint, t_); D3 c = k == UINT32_MAX ? d3(1., 1., 1.) : AT(w->tints, k);
            if (strips && t_ % 2 == 0) lock = 0.88f + 0.24f * rolled(&dice);
            // As dark as the strips over it are, and a little more, for it lies under them.
            if (w->hair && !strips) for (int a = 0; a < 3; a++) c.c[a] = within(c.c[a] * w->is->means.p[0].c[a] / (double)f->strand * (strips_too ? 0.72 : 0.92), 0., 1.);
            PUSH(m, mat.u32, strips); PUSH(m, part.u32, (uint32_t)i); PUSH(m, over.u32, skin_ || w->hair ? 0 : 2 * (uint32_t)i); PUSH(m, eyes.u32, skin_ && k == 1);
            for (int q = 0; q < 3; q++) {
                D3 x = c; const uint32_t v = AT(mesh.corners, 3 * t_ + (size_t)q);
                if (strips) x = dmul(x, (double)lock);
                if (skin_ && k == 0 && under.n) { const double much = (double)AT(under, v); for (int a = 0; a < 3; a++) x.c[a] += (dark.c[a] - x.c[a]) * much; }
                if (skin_ && k == 1) {
                    // Of an eye only the iris is coloured: so far round the ball from where it looks.
                    const V3 p = AT(t->mesh.at, v); const float side = p.c[0] < 0.f ? -1.f : 1.f; const V3 e = unit(sub(p, v3(side * was->eye.c[0], was->eye.c[1], was->eye.c[2])));
                    if (!(e.c[1] < 0.f && acosf(withinf(-e.c[1], -1.f, 1.f)) < 0.50f)) x = d3(1., 1., 1.);
                }
                if (flat) { const D3 mean = w->hair && !strips ? d3(f->strand, f->strand, f->strand) : (k == UINT32_MAX || (skin_ && k == 0)) && w->is->far.n ? AT(w->is->far, t_) : k == UINT32_MAX || k >= w->is->means.n ? d3(.4, .4, .4) : w->is->means.p[k]; for (int a = 0; a < 3; a++) x.c[a] *= mean.c[a]; if (skin_ && k == 1) for (int a = 0; a < 3; a++) x.c[a] = w->is->means.p[0].c[a] * w->tints.p[0].c[a]; }
                PUSH(m, color.rgba, ((Rgba){{byte_(x.c[0]), byte_(x.c[1]), byte_(x.c[2]), 255}}));
            }
        }
        if (!mesh_set(m, &mesh, "color", BY_CORNER, &color) || !mesh_set(m, &mesh, "mat", BY_FACE, &mat) || !mesh_set(m, &mesh, "part", BY_FACE, &part) || !mesh_set(m, &mesh, "worn", BY_FACE, &over)) give_up("a layer of another length");
        // A face of cubes is two dark ones: which are its eyes, look/body.c asks.
        if (guise_is(f->guise) == GUISE_VOXEL && !mesh_set(m, &mesh, "eyes", BY_FACE, &eyes)) give_up("a layer of another length");
        Data had = {.kind = OF_U32};
        SIZED(m, had.u32, mesh.at.n);
        for (size_t v = 0; v < mesh.at.n; v++) had.u32.p[v] = (uint32_t)(skin.n + v);
        for (size_t v = 0; v < hangs.n; v++) PUSH(m, skin, hangs.p[v]);
        if (!mesh_set(m, &mesh, "was", BY_POINT, &had)) give_up("a layer of another length");
        const Mesh kept = mesh_keep(m, &mesh, keep);
        if (faces_of(&kept)) mesh_add(m, &all, &kept);
    }
    const Ids *was = u32s(&all, "was"); Hangs held = {0};
    for (size_t v = 0; was && v < was->n; v++) PUSH(m, held, AT(skin, was->p[v]));
    size_t k = 0;
    for (size_t i = 0; i < all.layers.n; i++) if (strcmp(all.layers.p[i].name, "was")) all.layers.p[k++] = all.layers.p[i];
    all.layers.n = k;
    if (!flat) folk_ways(m, &all);
    out->mesh = all; out->skin = held;
    return true;
}
static int by_number(const void *a, const void *b) { uint64_t x, y; memcpy(&x, a, 8); memcpy(&y, b, 8); return x < y ? -1 : x > y; }
/// One skin of a few hundred triangles round all of him, each of the colour of what it lies on.
/// `rounds`: which of what he has on hangs round his legs.
static bool afar(Mem *m, const FolkAsk *ask, const struct FolkMade *f, const Figure *near, const Flags *rounds, size_t tris, float tall, Figure *out) {
    Mesh round_; Tris all = {0}; Ids corners = near->mesh.corners; const Layer *color = mesh_layer(&near->mesh, "color"); const Ids *part = u32s(&near->mesh, "part");
    for (size_t c = 0; c + 2 < corners.n; c += 3) PUSH(m, all, ((Tri){{corners.p[c], corners.p[c + 1], corners.p[c + 2]}}));
    // A skirt is shut at its hem: gone round from within too it would be two walls a finger apart, and what makes them few pulls one through the other.
    V3s at = COPY_OF(m, near->mesh.at);
    for (uint32_t i = 0; part && i < rounds->n; i++) if (rounds->p[i]) {
        const Ids place = folk_places(m, near->mesh.at, 1.5e-3f); LIST(uint64_t, Sides); Sides sides = {0}; float low = FLT_MAX; V3 mid = {{0}}; float many = 0.f;
        for (size_t t = 0; t < all.n; t++) if (part->p[t] == i) for (int k = 0; k < 3; k++) { const uint32_t a = place.p[all.p[t].v[k]], b = place.p[all.p[t].v[(k + 1) % 3]]; low = leastf(low, at.p[a].c[2]); if (a != b) PUSH(m, sides, (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a)); }
        if (sides.n) qsort(sides.p, sides.n, sizeof *sides.p, by_number);
        const size_t from = all.n;
        for (size_t k = 0; k < sides.n; k++) {
            if ((k && sides.p[k - 1] == sides.p[k]) || (k + 1 < sides.n && sides.p[k + 1] == sides.p[k])) continue;
            const uint32_t a = (uint32_t)(sides.p[k] >> 32), b = (uint32_t)sides.p[k];
            if (at.p[a].c[2] > low + 0.09f * tall || at.p[b].c[2] > low + 0.09f * tall) continue;
            mid = add(mid, mul(add(at.p[a], at.p[b]), 0.5f)); many += 1.f;
            PUSH(m, all, ((Tri){{a, b, (uint32_t)at.n}}));
        }
        if (many < 3.f) { all.n = from; continue; }
        PUSH(m, at, mul(mid, 1.f / many));
    }
    if (!color || !part || !folk_round(m, at, all, 0.0095f * tall, 0.020f * tall, 0.f, ask->threads, &round_)) return false;
    round_ = folk_few(m, &round_, tris);
    const Bvh tree = bvh_new(m, mesh_tri3s(m, near->mesh.at, corners), ask->threads); Data uv = {.kind = OF_V2}, rgba = {.kind = OF_RGBA8}, zero = {.kind = OF_U32};
    out->skin = (Hangs){0};
    for (size_t v = 0; v < round_.at.n; v++) { Near n; Hang h = near->skin.p[0]; if (bvh_nearest(&tree, round_.at.p[v], 0.5f, &n)) h = AT(near->skin, corners.p[3 * (size_t)n.tri]); PUSH(m, out->skin, h); }
    for (size_t t = 0; t < faces_of(&round_); t++) {
        // Of what most of it lies on: cloth ends at an edge, and runs into no skin.
        uint32_t of[7]; Near n[7]; int best = 0, votes = 0; const uint32_t *v = SPAN(round_.corners, 3 * t, 3);
        for (int k = 0; k < 7; k++) {
            static const float S[7][3] = {{.34f, .33f, .33f}, {.6f, .2f, .2f}, {.2f, .6f, .2f}, {.2f, .2f, .6f}, {.45f, .45f, .1f}, {.1f, .45f, .45f}, {.45f, .1f, .45f}}; V3 p = {{0}};
            for (int j = 0; j < 3; j++) p = add(p, mul(AT(round_.at, v[j]), S[k][j]));
            of[k] = bvh_nearest(&tree, p, 0.5f, &n[k]) ? AT(*part, n[k].tri) : UINT32_MAX;
        }
        for (int k = 0; k < 7; k++) { int same = 0; for (int j = 0; j < 7; j++) same += of[j] == of[k]; if (same > votes) { votes = same; best = k; } }
        const Rgba c = of[best] == UINT32_MAX ? (Rgba){{128, 128, 128, 255}} : AT(color->data.rgba, 3 * (size_t)n[best].tri);
        for (int j = 0; j < 3; j++) { PUSH(m, rgba.rgba, c); PUSH(m, uv.v2, f->sheet.white); }
        PUSH(m, zero.u32, 0);
    }
    if (!mesh_set(m, &round_, "uv", BY_CORNER, &uv) || !mesh_set(m, &round_, "color", BY_CORNER, &rgba) || !mesh_set(m, &round_, "mat", BY_FACE, &zero) || !mesh_set(m, &round_, "part", BY_FACE, &zero)) give_up("a layer of another length");
    out->mesh = round_;
    return true;
}
/// What lies all under a thing that goes round him and only ever comes through it as he moves is not needed. Of each such thing by itself: one lies
/// over the other.
static void bury(Mem *m, const Ids *rounds, Clips clips, unsigned threads, Figure *f) {
    for (size_t i = rounds->n; i--;) {
        const Ids *part = u32s(&f->mesh, "part"); Data swing = {.kind = OF_U32}; Figure x = *f; Flags keep = {0};
        for (size_t t = 0; part && t < part->n; t++) PUSH(m, swing.u32, part->p[t] == rounds->p[i]);
        x.mesh = f->mesh; x.mesh.layers = COPY_OF(m, f->mesh.layers);
        if (!mesh_set(m, &x.mesh, "swing", BY_FACE, &swing)) return;
        const Ids gone = poke_buried(m, &x, clips.p, clips.n, threads);
        if (!gone.n) continue;
        SIZED(m, keep, faces_of(&f->mesh)); FILL(keep, 1);
        for (size_t t = 0; t < gone.n; t++) { const FolkLimb is = folk_limb(AT(f->joints, AT(f->skin, f->mesh.corners.p[3 * (size_t)gone.p[t]]).c[0].bone).name); keep.p[gone.p[t]] = !AT(*part, gone.p[t]) && is != FOLK_LEFT && is != FOLK_RIGHT && is != FOLK_HIPS; }     // an arm hangs beside it
        *f = fig_with(m, f, keep);
    }
}
static void raised(Figure *f, float by) { for (size_t v = 0; v < f->mesh.at.n; v++) f->mesh.at.p[v].c[2] += by; }
static bool person_in(FolkAsk *ask, Mem *m, const struct FolkMade *f, uint32_t index, const FolkPerson *who, Figure *out, Figure **lods, size_t *many, const char **why) {
    FolkLike like; Worns worn = {0}; float lift = 0.f; Figure o = {0}; const float tall = (float)who->who->height; size_t cap = 0;
    if (!folk_like(m, ask->lore(ask->of), who->who, ask->threads, &like, why) || !skel_hang(m, like.bones, (NearAsk){0}, &o.joints, why)) return false;
    // Skin, and then all he has on, from the inside out.
    for (size_t i = 0; i <= who->on.n; i++) {
        const uint32_t at = i ? who->on.p[i - 1].piece : who->skin; const FolkMakePiece *p = &AT(f->pieces, at); Worn w = {.is = p, .on = i ? &who->on.p[i - 1] : NULL, .hair = p->is->is == FOLK_HAIR};
        if (!p->pic.want) continue;
        for (size_t k = 0; k < worn.n && !w.goes.base; k++) if (worn.p[k].is->base == p->base) w.goes = worn.p[k].goes;
        if (!w.goes.base) w.goes = folk_goes(m, &f->bases.p[p->base].base, &like, ask->threads);
        const Ids *on = w.hair ? &f->on_hair : &f->on_sheet;
        for (size_t k = 0; k < on->n; k++) if (on->p[k] == at) { const FolkSpots *spots = w.hair ? &f->hair.spots : &f->sheet.spots; w.spot = AT(*spots, k); }
        if (!i) { PUSH(m, w.tints, tinted(guise_crowd_color(f->guise, who->tone), p->means.p[0])); PUSH(m, w.tints, tinted(guise_crowd_color(f->guise, who->eyes), d3(0.36, 0.38, 0.37))); }
        else if (w.hair) { const D3 grey = d3(0.40, 0.385, 0.36); D3 c; for (int k = 0; k < 3; k++) c.c[k] = who->hair.c[k] + (grey.c[k] - who->hair.c[k]) * who->grey; PUSH(m, w.tints, tinted(guise_crowd_color(f->guise, c), p->means.p[0])); }
        else for (size_t k = 0; k < p->means.n; k++) PUSH(m, w.tints, tinted(guise_crowd_color(f->guise, AT(w.on->tints, k)), p->means.p[k]));
        lift = mostf(lift, p->lift);
        PUSH(m, worn, w);
    }
    if (!worn.n || worn.p[0].is->is->is != FOLK_SKIN) { *why = "somebody without a skin"; return false; }
    PUSH(m, o.mats, f->mat); PUSH(m, o.look.materials, f->look);
    if (f->on_hair.n) { PUSH(m, o.mats, f->mat_hair); PUSH(m, o.look.materials, f->look_hair); }
    PUSH(m, o.parts, "skin");
    for (size_t i = 0; i < who->on.n; i++) if (f->said->pieces.p[who->on.p[i].piece].on) {
        // Hair goes by its name in what looks at it later.
        const FolkPiece *p = &f->said->pieces.p[who->on.p[i].piece]; const char *name = fig_word(m, p->name);
        PUSH(m, o.parts, p->is == FOLK_HAIR && !strstr(name, "hair") && !strstr(name, "beard") ? rig_words(m, "%s, hair", name) : name);
    }
    for (size_t j = 0; j < o.joints.n; j++) if (o.joints.p[j].parent != NO_BONE && o.joints.p[o.joints.p[j].parent].parent == NO_BONE) o.joints.p[j].rest.t.c[2] += lift;
    FolkRounds rounds = {0}; FolkSkirt skirt;
    // A shirt goes round both legs too, but not in trousers.
    for (size_t i = 0; i < worn.n; i++) { bool in = false; for (size_t k = i + 1; k < worn.n; k++) in |= worn.p[k].is->legs; worn.p[i].round = worn.p[i].is->round && !in; }
    for (size_t i = 0; i < worn.n; i++) if (worn.p[i].round) {
        const FolkThin *t = &worn.p[i].is->thin[0];
        PUSH(m, rounds, round_him(m, f, t, folk_onto(m, &worn.p[i].goes, &t->ties, t->mesh.at, NULL, ask->threads)));
    }
    skirt = folk_skirt(m, &f->bones, &o.joints, lift, rounds);
    folk_skirt_joints(m, &skirt, &f->bones, lift, &o.joints);
    const Pose stands = rig_stands(m, &o); const size_t hips = rig_joint(&o, "pelvis");
    for (size_t i = 0; i < worn.n; i++) if (!worn.p[i].round && !worn.p[i].hair && skirt.is) folk_legs(&skirt, &f->bones, &stands, lift, folk_onto(m, &worn.p[i].goes, &worn.p[i].is->thin[0].ties, worn.p[i].is->thin[0].mesh.at, NULL, ask->threads), &worn.p[i].is->thin[0].skin);
    folk_skirt_chains(m, &skirt, &f->bones, &o);
    *out = o;
    *lods = mem_grow(m, NULL, &cap, 3, sizeof **lods);
    *many = 3;
    Figure flat = o;
    for (int k = 0; k < 3; k++) { Figure *x = k ? &(*lods)[k - 1] : out; *x = o; if (!laid(m, ask, f, index, &like, &skirt, &worn, k, false, x, why)) return false; }
    (*lods)[2] = o;
    if (!laid(m, ask, f, index, &like, &skirt, &worn, 2, true, &flat, why)) return false;
    Flags hung_ = {0};
    for (size_t i = 0; i < worn.n; i++) PUSH(m, hung_, worn.p[i].round);
    if (!afar(m, ask, f, &flat, &hung_, 400, tall / 1.75f, &(*lods)[2])) { *why = "nothing left of somebody from afar"; return false; }
    raised(out, lift);
    for (int k = 0; k < 3; k++) raised(&(*lods)[k], lift);
    FolkGirth girth = {0};
    for (size_t v = 0; v < out->mesh.at.n; v++) {
        const V3 p = out->mesh.at.p[v]; const size_t z = p.c[2] > lift ? (size_t)((p.c[2] - lift) / FOLK_SLICE) : 0; float arm = 0.f;
        for (int j = 0; j < HANGS; j++) if (AT(out->skin, v).c[j].by > 0.f && AT(f->limbs, out->skin.p[v].c[j].bone) == FOLK_REST) arm += out->skin.p[v].c[j].by;
        while (girth.wide.n <= z) { PUSH(m, girth.wide, 0.f); PUSH(m, girth.deep, 0.f); }
        if (arm < 0.2f) { girth.wide.p[z] = mostf(girth.wide.p[z], fabsf(p.c[0])); girth.deep.p[z] = mostf(girth.deep.p[z], fabsf(p.c[1])); }
    }
    // A walk and a stand of its own gait, on its own legs.
    // In a long narrow skirt nobody takes long steps.
    for (int k = 0; k < 2; k++) {
        const char *is = k ? "Idle" : "Walk", *from = folk_gait(m, is, who->gait); float step = 1.f, was = FLT_MAX;
        for (size_t i = 0; i < f->clips.n; i++) if (!strcmp(f->clips.p[i].name, from)) for (int again = 0;; again++) {
            Clip c = folk_walk(m, &f->clips.p[i], &f->mover, &out->joints, &girth, lift, (float)who->pace, step, is); const float wide_ = folk_skirt_walks(m, &skirt, &out->joints, hips, &c);
            if (k || again == 4 || wide_ < 1.4f || (again && was - wide_ < 0.02f)) { PUSH(m, out->clips, c); break; }
            step *= 0.9f; was = wide_;
        }
    }
    Flags loose = {0};
    for (size_t i = 0; i < o.parts.n; i++) PUSH(m, loose, i && strstr(o.parts.p[i], "hair") != NULL);
    for (size_t i = 0; i < who->on.n; i++) { const FolkPiece *p = &f->said->pieces.p[who->on.p[i].piece]; if (p->on && p->is == FOLK_HAIR) for (size_t k = 1; k < o.parts.n; k++) if (strstr(o.parts.p[k], fig_word(m, p->name))) loose.p[k] = 1; }
    // How far each may go in: no thigh is as thin as a skirt is wide.
    Flags hands = {0}; Floats left = {0}; static const char *const HAND[] = {"hand", "thumb", "index", "middle", "ring", "pinky"};
    for (size_t j = 0; j < o.joints.n; j++) { bool is = false; for (size_t k = 0; k < sizeof HAND / sizeof *HAND; k++) is |= !strncmp(o.joints.p[j].name, HAND[k], strlen(HAND[k])); PUSH(m, hands, is); }
    for (size_t i = 0; i < o.parts.n; i++) { float by = i ? 0.014f : 0.013f; for (size_t k = 0; k < worn.n; k++) if (worn.p[k].round && !strcmp(o.parts.p[i], fig_word(m, worn.p[k].is->is->name))) by = 0.04f; PUSH(m, left, by); }
    Floats hems = {0};
    for (size_t i = 0; i < o.parts.n; i++) PUSH(m, hems, FLT_MAX);
    { const Ids *part = u32s(&out->mesh, "part"); for (size_t c = 0; part && c < out->mesh.corners.n; c++) { const uint32_t p = part->p[c / 3]; if (worn.p[p].round) hems.p[p] = leastf(hems.p[p], out->mesh.at.p[out->mesh.corners.p[c]].c[2]); } }
    for (int k = 0; k < 2; k++) {
        Figure *x = k ? &(*lods)[0] : out; Flags face = {0};
        for (size_t v = 0; v < x->mesh.at.n; v++) { const V3 d = sub(sub(x->mesh.at.p[v], v3(0.f, 0.f, lift)), like.head); const Share h = AT(x->skin, v).c[0]; PUSH(m, face, (len(d) < 0.25f && d.c[2] > -0.06f) || AT(hands, h.bone)); }
        Figure walks = *x; walks.clips = out->clips;
        folk_tried(m, &walks, &loose, &face, &left, &hems, k ? 4 : HANGS, ask->threads);
        x->mesh = walks.mesh; x->skin = walks.skin;
    }
    Ids laps = {0};
    for (size_t i = 0; i < worn.n; i++) if (worn.p[i].round) PUSH(m, laps, (uint32_t)i);
    for (int k = 0; k < 3 && out->clips.n; k++) bury(m, &laps, out->clips, ask->threads, k ? &(*lods)[k - 1] : out);
    if (out->clips.n) {
        Flags stays = {0};
        for (size_t v = 0; v < out->mesh.at.n; v++) { const V3 d = sub(sub(out->mesh.at.p[v], v3(0.f, 0.f, lift)), like.head); PUSH(m, stays, len(d) < 0.25f && d.c[2] > -0.06f ? 1 : AT(hands, AT(out->skin, v).c[0].bone) ? 2 : 0); }
        folk_looked(m, out, &loose, &stays, &hems, HANGS, ask->threads);
    }
    return true;
}
enum { OTHERS = 4 };
/// Somebody whom his clothes do not suit wears what another of his kind has on, in other colours of the same pieces, and then what is spare: who that
/// is goes by where he stands in the crowd, so he is the same each time. False: there is nothing more to put on.
static bool dealt_anew(Mem *m, const FolkSaid *said, uint32_t index, uint32_t turn, FolkPerson *out) {
    const FolkPerson *who = &AT(said->people, index); uint32_t had = 0;
    *out = *who; out->on = (FolkOns){0};
    for (size_t k = 1; k < said->people.n && had < OTHERS; k++) {
        const FolkPerson *other = &said->people.p[(index + k) % said->people.n];
        if (other->kind != who->kind || had++ != turn) continue;
        for (size_t i = 0; i < other->on.n; i++) {
            FolkOn on = {.piece = other->on.p[i].piece}; const FolkTints *l = &AT(said->pieces, on.piece).tints;
            for (size_t t = 0; t < l->n; t++) PUSH(m, on.tints, AT(l->p[t].of, (index + turn + t) % l->p[t].of.n));
            PUSH(m, out->on, on);
        }
        return true;
    }
    for (size_t k = 0; k < said->spare.n; k++) if (said->spare.p[k].kind == who->kind && had++ == turn) { out->on = said->spare.p[k].on; return true; }
    return false;
}
bool folk_person(FolkAsk *ask, Mem *m, const RFigureRecipe *r, Figure *out, Figure **lods, size_t *many, const char **why) {
    const struct FolkMade *f = made(ask, r, why); Mem own;
    if (!f) return false;
    mem_open(&own);
    bool ok = person_in(ask, &own, f, r->folk->index, &AT(f->said->people, r->folk->index), out, lods, many, why);
    size_t wrong = ok ? folk_refused(&own, out, ask->threads) : 0;
    for (uint32_t turn = 0; ok && wrong; turn++) {
        FolkPerson who; Figure x, *far; size_t n;
        if (!dealt_anew(&own, f->said, r->folk->index, turn, &who)) break;
        ok = person_in(ask, &own, f, r->folk->index, &who, &x, &far, &n, why);
        const size_t now = ok ? folk_refused(&own, &x, ask->threads) : wrong;
        if (now < wrong) { wrong = now; *out = x; *lods = far; *many = n; }
    }
    // The look comes last: in each of them, and in none, the same people have the same on.
    ok = ok && (!f->guise || guise_crowd(&own, f->guise, &f->bare, out, *lods, *many, ask->threads, why));
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*lods), MEM_ROOT(*why));
    if (ok) { out->name = fig_word(m, r->name); for (size_t i = 0; i < *many; i++) (*lods)[i].name = out->name; }
    return ok;
}
