// Where on a body hair grows: a head's own frame, its hairline, and roots spread over skin. The C of src/groom/head.rs.
#include "base/sort.h"
#include "groom/in.h"
#include "human/head.h"

// ---- a face as it is on the usual head
// The layers a mesh keeps visage_marks in: tex/'s headers cannot stand beside a recipe's.
enum { MARKS = 6 };
static const char *const mark_names[MARKS] = {"mark:face.x", "mark:face.y", "mark:face.z", "mark:face.lip", "mark:face.lid", "mark:face.ear"};
static size_t tris_of(const Mesh *x) { return x->corners.n / 3; }
static bool usually_new(Mem *m, const Figure *f, unsigned threads, Usually *out) {
    const Floats *l[MARKS];
    for (int k = 0; k < MARKS; k++) {
        const Layer *x = mesh_layer(&f->mesh, mark_names[k]);
        if (!x || x->data.kind != OF_F32) return false;
        l[k] = &x->data.f32;
    }
    Tri3s tris = {0};
    *out = (Usually){0};
    // What is no face is marked as far below it.
    for (size_t t = 0; t < tris_of(&f->mesh); t++) {
        const uint32_t *v = SPAN(f->mesh.corners, t * 3, 3);
        if (!(AT(*l[2], v[0]) > -19.f && AT(*l[2], v[1]) > -19.f && AT(*l[2], v[2]) > -19.f)) continue;
        Tri3 tri;
        UsualTri of;
        for (int c = 0; c < 3; c++) {
            tri.p[c] = AT(f->mesh.at, v[c]);
            // Of a coarse face a side may go over the middle: left is told from right, as the marks do not.
            for (int k = 0; k < 6; k++) of.c[c][k] = k ? AT(*l[k], v[c]) : copysignf(AT(*l[0], v[c]), tri.p[c].c[0]);
        }
        PUSH(m, tris, tri);
        PUSH(m, out->of, of);
    }
    if (!tris.n) return false;
    out->tree = bvh_new(m, tris, threads);
    return true;
}
static bool usually_at(const Usually *u, V3 p, float most_, HeadUsual *out) {
    Near h;
    if (!bvh_nearest(&u->tree, p, most_, &h)) return false;
    const Tri3 *t = &AT(u->tree.tris, h.tri);
    V3 a = t->p[0], ab = sub(t->p[1], a), ac = sub(t->p[2], a), n = cross(ab, ac), q = sub(h.at, a);
    float all = mostf(dot(n, n), 1e-20f), v = dot(cross(q, ac), n) / all, w = dot(cross(ab, q), n) / all, x[6];
    const UsualTri *m = &AT(u->of, h.tri);
    for (int k = 0; k < 6; k++) x[k] = m->c[0][k] * (1.f - v - w) + m->c[1][k] * v + m->c[2][k] * w;
    *out = (HeadUsual){v3(fabsf(x[0]), x[1], x[2]), x[3], x[4], x[5]};
    return true;
}
/// The box round what is ear on both sides, its places by `at` and `cm`, their sideways way without its sign.
static bool usually_ears(const Usually *u, const GroomHead *h, Box3 *out) {
    bool has = false;
    for (size_t t = 0; t < u->of.n; t++) {
        const UsualTri *m = &AT(u->of, t);
        if (!(m->c[0][5] > 0.5f && m->c[1][5] > 0.5f && m->c[2][5] > 0.5f)) continue;
        for (int c = 0; c < 3; c++) {
            const V3 p = AT(u->tree.tris, t).p[c]; const GroomWas w = groom_was(h, p);
            V3 l = mul(sub(was_at(&w, p), h->at), 1.f / h->size);
            l.c[0] = fabsf(l.c[0]);
            if (!has) *out = (Box3){l, l};
            has = true;
            out->lo = lower(out->lo, l);
            out->hi = upper(out->hi, l);
        }
    }
    return has;
}
/// Where the lashes stand on one lid of the eye at `eye`, from its inner corner to the outer: the front of its rim.
static V3s usually_rim(Mem *m, const GroomHead *h, uint32_t which, V3 eye, bool low, float reach) {
    const Usually *u = &h->usual; const GroomMoved *moved = h->moved; const GroomWas w = moved ? moved->by(moved->of, which) : (GroomWas){0};
    const float side = signf(eye.c[0]);
    eye = now_at(&w, eye);
    if (w.is) reach /= w.large;
    V3s on = {0}, out = {0};
    Keyeds keys = {0}, spare = {0};
    for (size_t t = 0; t < u->of.n; t++) {
        const Tri3 *tri = &AT(u->tree.tris, t);
        const UsualTri *of = &AT(u->of, t);
        bool off = false;
        for (int c = 0; c < 3; c++) off |= len(sub(tri->p[c], eye)) > reach || (of->c[c][4] > 5.f) != low;
        if (off || (moved && moved->which(moved->of, mul(add(add(tri->p[0], tri->p[1]), tri->p[2]), 1.f / 3.f)) != which)) continue;
        for (int k = 0; k < 3; k++) {
            int o = (k + 1) % 3;
            float a = of->c[k][4] - (low ? 10.f : 0.f) - 0.33f, b = of->c[o][4] - (low ? 10.f : 0.f) - 0.33f;
            if ((a < 0.f) == (b < 0.f)) continue;
            V3 p = lerp(tri->p[k], tri->p[o], a / (a - b)), d = was_way(&w, sub(p, eye));
            // Round the eye from the nose outward: the corner there may lie below its middle.
            float turn = atan2f(low ? -d.c[2] : d.c[2], d.c[0] * side), key = turn < -1.57079632679489661923132169163975144f ? -turn - TAU_ : -turn;
            PUSH(m, keys, ((Keyed){(uint32_t)rank(key) ^ 0x80000000u, (uint32_t)on.n}));
            PUSH(m, on, p);
        }
    }
    sort_keyed(m, &keys, &spare, 1);
    for (size_t i = 0; i < keys.n; i++) PUSH(m, out, AT(on, AT(keys, i).v));
    return out;
}

// ---- a head
GroomHead groom_head_none(V3 at, float size) { return (GroomHead){.at = at, .cm = v3(size, size, size), .size = size, .brows = 0.5f, .full = 1.f, .many = 1}; }
bool groom_head_of(Mem *m, const Figure *f, const Figure *bare, const HumanRecipe *human, const GroomWith *with, GroomHead *out, const char **why) {
    Pose g = rig_stands(m, f);
    size_t j = NO_BONE;
    for (size_t i = 0; i < f->joints.n && j == NO_BONE; i++) if (!strcmp(moved_plain(m, AT(f->joints, i).name), "head")) j = i;
    GroomHead h = {.ground = with->ground, .many = 1};
    if (human) {
        SkelBones b;
        if (!human_bones(m, human, &b, why)) return false;
        h.face = whole_face(m, with->lore, human, b, with->threads);
        h.has_face = true;
        V3 was = {{0.f, 0.f, 0.f}};
        for (size_t i = 0; i < b.n; i++) if (!strcmp(AT(b, i).name, "head")) { was = AT(b, i).at; break; }
        h.moved = with->moved;
        h.lift = j == NO_BONE ? v3(0.f, 0.f, 0.f) : sub(AT(g, j).t, was);
        // Of the ways its parts went that one is the head's which brings its bone back where it was.
        for (uint32_t k = 1; j != NO_BONE && h.moved && k <= h.moved->n; k++) { const GroomWas w = h.moved->by(h.moved->of, k); const V3 d = sub(was_at(&w, AT(g, j).t), was); if (len(d) < len(h.lift)) h.lift = d; }
        h.at = add(h.face.at, h.lift);
        h.size = h.face.cm;
        h.cm = v3(h.size, h.size, h.size);
        h.rims = h.has_usual = usually_new(m, bare, with->threads, &h.usual);
        if (!h.has_usual) h.has_usual = usually_new(m, f, with->threads, &h.usual);
        // The skin that is worn on has no marks of a face on it: then those of the body as it is seen.
        h.has_ears = h.has_usual && usually_ears(&h.usual, &h, &h.ears);
        if (h.moved) {
            h.many = 0;
            for (uint32_t k = 0; k <= h.moved->n; k++) if (h.many < GROOM_HEADS && h.has_usual && usually_rim(m, &h, k, add(h.face.eye, h.lift), false, 3.f * h.size).n > 8) h.went[h.many++] = k;
            if (!h.many) h.many = 1;
        }
        h.brows = lash_brow_of(human);
        h.full = lash_brow_full(human);
        *out = h;
        return true;
    }
    if (j == NO_BONE) { *why = "no bone named head: hair needs one, or on= a material it grows on, or lines="; return false; }
    V3s own = {0};
    V3 foot = AT(g, j).t;
    float top = -FLT_MAX;
    for (size_t i = 0; i < least_of(bare->mesh.at.n, bare->skin.n); i++) {
        float held = -0.f;
        const Hang *w = &AT(bare->skin, i);
        for (int k = 0; k < HANGS; k++) if (w->c[k].bone == j) held += w->c[k].by;
        if (!(held > 0.6f)) continue;
        PUSH(m, own, AT(bare->mesh.at, i));
        top = mostf(top, AT(bare->mesh.at, i).c[2]);
    }
    if (own.n < 12 || top <= foot.c[2] + 1e-4f) { *why = "no skin hangs on the bone head, so there is nowhere for hair to grow"; return false; }
    float up = (top - foot.c[2]) / 23.2f, span[2][2];
    // The upper half of it, between brow and crown: no jaw, no ears.
    bool any = false;
    for (size_t i = 0; i < own.n; i++) {
        V3 p = AT(own, i);
        if (!(p.c[2] >= foot.c[2] + 13.5f * up && p.c[2] < foot.c[2] + 21.f * up)) continue;
        for (int k = 0; k < 2; k++) {
            if (!any || rank(p.c[k]) < rank(span[k][0])) span[k][0] = p.c[k];
            if (!any || rank(p.c[k]) > rank(span[k][1])) span[k][1] = p.c[k];
        }
        any = true;
    }
    if (!any) for (int k = 0; k < 2; k++) { span[k][0] = foot.c[k] - 8.f * up; span[k][1] = foot.c[k] + 8.f * up; }
    h.cm = v3(withinf((span[0][1] - span[0][0]) / 14.8f, 0.5f * up, 2.f * up), withinf((span[1][1] - span[1][0]) / 19.4f, 0.5f * up, 2.f * up), up);
    h.at = v3((span[0][0] + span[0][1]) / 2.f, span[1][0] + 9.3f * h.cm.c[1], foot.c[2] + 11.7f * up);
    h.size = cbrtf(h.cm.c[0] * h.cm.c[1] * h.cm.c[2]);
    h.brows = 0.5f;
    h.full = 1.f;
    *out = h;
    return true;
}
/// Of the body as it is seen a helmet or a hood hides skin: what is left says nothing of a place under it, and there the face goes by its own
/// measures.
bool groom_head_usual(const GroomHead *h, V3 p, HeadUsual *out) { return h->has_usual && usually_at(&h->usual, p, (h->rims ? 3.f : 0.6f) * h->size, out); }
static V3 as_was(const GroomHead *h, V3 p) { const GroomWas w = groom_was(h, p); return was_at(&w, p); }
float groom_head_scalp(const GroomHead *h, V3 p) {
    HeadUsual u;
    if (groom_head_usual(h, p, &u)) {
        // Its edge is no drawn line.
        float off = 0.4f * groom_drift(mul(u.at, 0.7f), 51).c[0] + 0.25f * groom_drift(mul(u.at, 2.1f), 52).c[0];
        V3 at = v3(u.at.c[0], u.at.c[1], u.at.c[2] + off);
        // Behind its edge it is thin for a finger's width yet.
        return growth_scalp(at, u.ear) * (0.20f + 0.80f * ease(growth_hairline(at) / 3.2f));
    }
    if (h->rims) return 0.f;
    if (h->has_face) return facial_is(&h->face, FACE_IS_SCALP, sub(as_was(h, p), h->lift));
    V3 l = head_l(h, p);
    float ear = (fabsf(l.c[0]) - 7.9f) / 0.4f;
    bool by = l.c[2] > 3.2f || fabsf(l.c[1] - 1.6f) > 3.f;
    return ease(facial_hairline(v3(fabsf(l.c[0]), l.c[1], l.c[2])) / 0.9f + 0.35f) * (by ? 1.f : 1.f - ease(ear));
}
float groom_head_above(const GroomHead *h, V3 p) {
    HeadUsual u;
    if (groom_head_usual(h, p, &u)) return growth_hairline(u.at);
    V3 l = head_l(h, p);
    return facial_hairline(v3(fabsf(l.c[0]), l.c[1], l.c[2]));
}
/// Whether a place is so near the brows that a face with a corner there may lie across them.
bool groom_head_by_brows(const GroomHead *h, V3 p) {
    HeadUsual u;
    float along;
    if (!groom_head_usual(h, p, &u)) return groom_head_grows(h, "brows", p) > 0.f;
    return u.at.c[1] < -3.5f && growth_off_brow(h->ground, u.at, h->brows, &along) < 1.8f;
}
static float beard_at(const GroomHead *h, const HeadUsual *u, V3 p) {
    if (!u) return facial_is(&h->face, FACE_IS_BEARD, p);
    // It thins out over a finger's width, and goes on up to the lower lip in a tuft.
    float b = growth_beard(u->at, u->lip, u->ear), x = fabsf(u->at.c[0]), z = u->at.c[2];
    float edge = 0.5f * groom_drift(mul(u->at, 0.9f), 53).c[0] + 0.5f * groom_drift(mul(u->at, 2.6f), 54).c[0];
    // Of a moustache, which has a thumb's width and no more, all but the edge is full.
    b = leastf(b * (1.f + 1.1f * ease((z + 7.7f) / 0.5f) * ease((3.9f - x) / 0.9f)), 1.f);
    float tuft = ease((1.55f - x) / 0.9f) * ease((-7.2f - z) / 0.5f) * ease((z + 10.6f) / 0.8f) * ease((u->lip - 1.05f) / 0.2f);
    return mostf(b * (0.30f + 0.70f * ease(b * 1.1f + 0.25f * edge)), 0.8f * tuft);
}
/// How much hair of a kind grows at a place of the face.
float groom_head_grows(const GroomHead *h, const char *kind, V3 p) {
    if (!h->has_face) return 0.f;
    HeadUsual u;
    bool of = groom_head_usual(h, p, &u);
    if (h->rims && !of) return 0.f;
    p = sub(as_was(h, p), h->lift);
    if (!strcmp(kind, "brows")) return of ? growth_brow(h->ground, u.at, h->brows) : facial_is(&h->face, FACE_IS_BROW, p);
    V3 l = facial_cm(&h->face, v3(fabsf(p.c[0]), p.c[1], p.c[2])), mouth = facial_cm(&h->face, h->face.mouth.c[0]);
    float beard = beard_at(h, of ? &u : NULL, p);
    if (!strcmp(kind, "moustache")) return beard * (0.35f + 0.65f * ease(l.c[0] / 0.7f)) * ease((l.c[2] - mouth.c[2]) / 0.3f + 0.5f) * ease((mouth.c[0] + 1.f - l.c[0]) / 0.5f);
    if (!strcmp(kind, "goatee")) return beard * ease((mouth.c[0] + 0.7f - l.c[0]) / 0.6f);
    // Over the lip it grows closest, but for the bare groove under the nose.
    return beard * (l.c[2] > mouth.c[2] && l.c[0] < mouth.c[0] + 1.f ? 1.15f + 0.20f * ease(l.c[0] / 0.6f) : 0.66f);
}
/// Where lashes stand on a lid, the left eye's or the right one's, from the nose outward; nothing where the skin does not say.
V3s groom_head_rim(Mem *m, const GroomHead *h, uint32_t k, float side, bool low) {
    if (!h->has_usual || !h->has_face || !h->rims) return (V3s){0};
    V3 eye = h->face.eye;
    return usually_rim(m, h, k, add(v3(eye.c[0] * side, eye.c[1], eye.c[2]), h->lift), low, 3.f * h->face.cm);
}
/// Over the mouth: how far above the edge of the upper lip a place is, its own centimetres.
bool groom_head_over_lip(const GroomHead *h, V3 p, float *out) {
    if (!h->has_face) return false;
    const RHumanFace *f = &h->face;
    p = sub(as_was(h, p), h->lift);
    V3 l = facial_cm(f, v3(fabsf(p.c[0]), p.c[1], p.c[2])), end = facial_cm(f, f->mouth.c[0]);
    float line = facial_cm(f, v3(0.f, 0.f, facial_lips_at(f, leastf(fabsf(p.c[0]), f->mouth.c[0].c[0])))).c[2];
    *out = l.c[2] - line - 0.45f;
    return l.c[2] > line && l.c[0] < end.c[0] + 1.1f && l.c[1] < end.c[1] + 1.5f;
}
/// Whether a place is in one of the named parts of the head, with a soft edge.
float groom_head_place(const GroomHead *h, Text name, V3 p) {
    V3 l = head_l(h, p);
    float round = atan2f(l.c[0], 1.f - l.c[1]);
    if (recipe_is(name, "top")) return ease((l.c[2] - 6.2f) / 0.8f + 0.5f);
    if (recipe_is(name, "sides")) return 1.f - ease((l.c[2] - 6.2f) / 0.8f + 0.5f);
    if (recipe_is(name, "front")) return ease((-0.5f - l.c[1]) / 1.2f + 0.5f);
    if (recipe_is(name, "back")) return ease((l.c[1] + 0.5f) / 1.2f + 0.5f);
    if (recipe_is(name, "nape")) return ease((0.5f - l.c[2]) / 1.f + 0.5f) * ease((fabsf(round) - 1.5f) / 0.2f + 0.5f);
    if (recipe_is(name, "left")) return ease(l.c[0] / 0.5f + 0.5f);
    if (recipe_is(name, "right")) return ease(-l.c[0] / 0.5f + 0.5f);
    return 1.f;
}

// ---- skin hair may grow on
typedef struct { const GroomGrows *how; const V3s *at; const Flags *near; Floats *out; } Asking;
static void ask_some(void *of, size_t from, size_t to) {
    const Asking *a = of;
    for (size_t i = from; i < to; i++) AT(*a->out, i) = AT(*a->near, i) ? a->how->much(a->how->of, AT(*a->at, i)) : 0.f;
}
GroomSkin groom_skin_new(Mem *m, const Figure *from, const GroomGrows *how, unsigned threads) {
    GroomSkin s = {.from = from};
    const Mesh *x = &from->mesh;
    Mem own;
    mem_open(&own);
    Tris all = {0};
    Flags near = {0};
    Floats grows = {0};
    SIZED(&own, near, x->at.n);
    for (size_t t = 0; t < tris_of(x); t++) {
        if (!how->may(how->of, t)) continue;
        const uint32_t *v = SPAN(x->corners, t * 3, 3);
        PUSH(&own, all, ((Tri){{v[0], v[1], v[2]}}));
        for (int k = 0; k < 3; k++) AT(near, v[k]) = 1;
    }
    SIZED(&own, grows, x->at.n);
    if (how->at) for (size_t i = 0; i < x->at.n; i++) AT(grows, i) = AT(*how->at, i);
    else share(x->at.n, 256, threads, ask_some, &(Asking){how, &x->at, &near, &grows});
    double sum = 0.;
    for (size_t i = 0; i < all.n; i++) {
        Tri t = AT(all, i);
        V3 much = v3(AT(grows, t.v[0]), AT(grows, t.v[1]), AT(grows, t.v[2]));
        if (!(much.c[0] > 0.f || much.c[1] > 0.f || much.c[2] > 0.f)) continue;
        V3 a = AT(x->at, t.v[0]), b = AT(x->at, t.v[1]), c = AT(x->at, t.v[2]);
        sum += (double)len(cross(sub(b, a), sub(c, a))) / 2. * (double)((much.c[0] + much.c[1] + much.c[2]) / 3.f);
        PUSH(m, s.tris, t);
        PUSH(m, s.much, much);
        PUSH(m, s.sum, sum);
    }
    Mesh bare = mesh_of_tris(&own, x->at, s.tris);
    s.up = rig_smooth_normals(m, &bare);
    mem_close(&own);
    return s;
}
/// The skin itself, for a cap over it.
GroomCap *groom_skin_cap(Mem *m, const GroomSkin *s, const GroomHead *head) {
    struct { GroomCap *p; size_t n, cap; } one = {0};
    PUSH(m, one, ((GroomCap){.mid = head->at}));
    GroomCap *c = one.p;
    for (uint32_t i = 0; head->moved && i < head->many; i++) {
        const GroomWas w = groom_went(head, i);
        PUSH(m, c->heads, now_at(&w, head->at));
        PUSH(m, c->heads, now_way(&w, v3(1.f, 0.f, 0.f)));
        PUSH(m, c->heads, now_way(&w, v3(0.f, 0.f, 1.f)));
    }
    Mem own;
    mem_open(&own);
    Ids to = {0};
    SIZED(&own, to, s->from->mesh.at.n);
    FILL(to, UINT32_MAX);
    for (size_t i = 0; i < s->tris.n; i++) {
        Tri t = AT(s->tris, i);
        for (int k = 0; k < 3; k++) {
            uint32_t v = t.v[k];
            if (AT(to, v) == UINT32_MAX) {
                AT(to, v) = (uint32_t)c->at.n;
                PUSH(m, c->at, AT(s->from->mesh.at, v));
                PUSH(m, c->up, AT(s->up, v));
                PUSH(m, c->much, AT(s->much, i).c[k]);
                PUSH(m, c->hang, AT(s->from->skin, v));
            }
            t.v[k] = AT(to, v);
        }
        PUSH(m, c->tris, t);
    }
    mem_close(&own);
    return c;
}
static GroomSeed seed_at(const GroomSkin *s, size_t t, float u, float v) {
    if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
    const float w[3] = {1.f - u - v, u, v};
    Tri tri = AT(s->tris, t);
    V3 p[3], n[3], m = AT(s->much, t);
    for (int k = 0; k < 3; k++) { p[k] = AT(s->from->mesh.at, tri.v[k]); n[k] = AT(s->up, tri.v[k]); }
#define OF(x) add(mul((x)[0], w[0]), add(mul((x)[1], w[1]), mul((x)[2], w[2])))
    return (GroomSeed){OF(p), unit(OF(n)), m.c[0] * w[0] + m.c[1] * w[1] + m.c[2] * w[2], (uint32_t)t, {w[0], w[1], w[2]}};
}
/// The first place whose sum is not under `x`.
static size_t first_from(const Reals *sum, double x) {
    size_t lo = 0, hi = sum->n;
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (AT(*sum, mid) < x) lo = mid + 1; else hi = mid; }
    return least_of(lo, sum->n - 1);
}
typedef struct { const GroomSkin *s; size_t many; uint32_t seed; GroomSeeds *out; } Scatter;
static void scatter_some(void *of, size_t from, size_t to) {
    const Scatter *a = of;
    const double all = skin_area(a->s);
    for (size_t at = from; at < to; at++) {
        const uint32_t i = (uint32_t)at;
        // One in each of as many equal shares; where on its triangle, by its edge's own thinness.
        double x = ((double)i + (double)luck_of(a->seed, i, 1)) / (double)a->many * all;
        size_t t = first_from(&a->s->sum, x);
        GroomSeed s = seed_at(a->s, t, luck_of(a->seed, i, 2), luck_of(a->seed, i, 3));
        V3 much = AT(a->s->much, t);
        float top = mostf(mostf(mostf(0.f, much.c[0]), much.c[1]), much.c[2]);
        for (uint32_t k = 0; k < 4; k++) {
            if (luck_of(a->seed, i, 4 + k) * top <= s.much) break;
            s = seed_at(a->s, t, luck_of(a->seed, i, 12 + k), luck_of(a->seed, i, 22 + k));
        }
        AT(*a->out, at) = s;
    }
}
void groom_skin_scatter(Mem *m, const GroomSkin *s, size_t many, uint32_t seed, unsigned threads, GroomSeeds *out) {
    if (skin_area(s) <= 0.) many = 0;
    SIZED(m, *out, many);
    share(many, 1024, threads, scatter_some, &(Scatter){s, many, seed, out});
}
GroomSeeds groom_skin_spread(Mem *m, const GroomSkin *s, float apart, uint32_t seed) {
    GroomSeeds out = {0};
    Mem own;
    mem_open(&own);
    // By area alone: the edge is to be led as well as the middle.
    Reals sums = {0};
    double sum = 0.;
    for (size_t i = 0; i < s->tris.n; i++) {
        Tri t = AT(s->tris, i);
        V3 a = AT(s->from->mesh.at, t.v[0]);
        sum += (double)len(cross(sub(AT(s->from->mesh.at, t.v[1]), a), sub(AT(s->from->mesh.at, t.v[2]), a))) / 2.;
        PUSH(&own, sums, sum);
    }
    if (sums.n) {
        const uint32_t tries = (uint32_t)place(within((sum / (double)(apart * apart)) * 9., 16., 1.2e6));
        GroomNear near = near_new(apart);
        const double start = (double)luck_of(seed, 0, 77);
        for (uint32_t i = 0; i < tries; i++) {
            // Evenly strewn, not in order: the golden step goes over all of it again and again.
            double x = (double)i * 0.6180339887498949 + start;
            size_t t = first_from(&sums, (x - trunc(x)) * sum);
            GroomSeed g = seed_at(s, t, luck_of(seed, i, 71), luck_of(seed, i, 72));
            if (g.much <= 0.02f || groom_near_any(&near, g.at, apart)) continue;
            groom_near_put(&own, &near, g.at, (uint32_t)out.n);
            PUSH(m, out, g);
        }
    }
    mem_close(&own);
    return out;
}
/// What a place of it hangs on.
Hang groom_skin_hang(const GroomSkin *s, const GroomSeed *at) {
    Share w[HANGS * 3];
    size_t n = 0;
    Tri t = AT(s->tris, at->tri);
    for (int c = 0; c < 3; c++) {
        const Hang *h = &AT(s->from->skin, t.v[c]);
        for (int k = 0; k < HANGS && h->c[k].by > 0.f; k++) {
            size_t i = 0;
            while (i < n && w[i].bone != h->c[k].bone) i++;
            if (i < n) SPOT(w, i).by += h->c[k].by * at->on[c];
            else { SPOT(w, n) = (Share){h->c[k].bone, h->c[k].by * at->on[c]}; n++; }
        }
    }
    return rig_hang_on((Shares){w, n, n}, 4);
}

// ---- places by where they are
static void cell_of(const GroomNear *n, V3 p, uint32_t k[3]) { for (int c = 0; c < 3; c++) k[c] = (uint32_t)to_i32(floorf(p.c[c] / n->cell)); }
void groom_near_put(Mem *m, GroomNear *n, V3 p, uint32_t i) {
    uint32_t k[3], own = (uint32_t)n->at.n;
    cell_of(n, p, k);
    uint32_t cell = map_get(&n->first, k[0], k[1], k[2]);
    if (cell == UINT32_MAX) {
        cell = (uint32_t)n->head.n;
        map_set(m, &n->first, k[0], k[1], k[2], cell);
        PUSH(m, n->head, own);
        PUSH(m, n->last, own);
    } else { AT(n->next, AT(n->last, cell)) = own; AT(n->last, cell) = own; }
    PUSH(m, n->next, UINT32_MAX);
    PUSH(m, n->at, p);
    PUSH(m, n->own, i);
}
bool groom_near_any(const GroomNear *n, V3 p, float r) {
    uint32_t k[3];
    cell_of(n, p, k);
    int32_t far = to_i32(ceilf(r / n->cell));
    // Long locks among short ones reach over more cells than there are locks: those are asked one by one.
    if (powf(2.f * (float)far + 1.f, 3.f) > (float)n->at.n) { for (size_t i = 0; i < n->at.n; i++) if (len(sub(n->at.p[i], p)) < r) return true; return false; }
    for (int32_t x = -far; x <= far; x++) for (int32_t y = -far; y <= far; y++) for (int32_t z = -far; z <= far; z++) {
        uint32_t cell = map_get(&n->first, k[0] + (uint32_t)x, k[1] + (uint32_t)y, k[2] + (uint32_t)z);
        if (cell == UINT32_MAX) continue;
        for (uint32_t i = AT(n->head, cell); i != UINT32_MAX; i = AT(n->next, i)) if (len(sub(AT(n->at, i), p)) < r) return true;
    }
    return false;
}
size_t groom_near_few(const GroomNear *n, V3 p, size_t most_, GroomMay may, const void *of, uint32_t with, GroomFound *out) {
    uint32_t k[3];
    size_t many = 0;
    cell_of(n, p, k);
    for (int32_t r = 0; r < 12; r++) {
        for (int32_t x = -r; x <= r; x++) for (int32_t y = -r; y <= r; y++) {
            bool side = abs(x) == r || abs(y) == r;
            for (int32_t z = -r; z <= r; z += side || !r ? 1 : 2 * r) {
                uint32_t cell = map_get(&n->first, k[0] + (uint32_t)x, k[1] + (uint32_t)y, k[2] + (uint32_t)z);
                if (cell == UINT32_MAX) continue;
                for (uint32_t i = AT(n->head, cell); i != UINT32_MAX; i = AT(n->next, i)) {
                    uint32_t own = AT(n->own, i);
                    if (may && !may(of, own, with)) continue;
                    float d = len(sub(AT(n->at, i), p));
                    int32_t key = rank(d);
                    size_t j = many;
                    while (j && (key < rank(out[j - 1].d) || (key == rank(out[j - 1].d) && own < out[j - 1].i))) j--;
                    if (j >= most_) continue;
                    if (many < most_) many++;
                    for (size_t o = many - 1; o > j; o--) out[o] = out[o - 1];
                    out[j] = (GroomFound){d, own};
                }
            }
        }
        // What is found within this ring is surely nearer than all beyond it.
        if (many == most_ && out[many - 1].d <= (float)r * n->cell) break;
    }
    return many;
}
