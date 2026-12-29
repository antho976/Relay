#include "human/head.h"
#include "human/speak.h"
#include "tex/noise.h"
#include "base/sort.h"
#include <float.h>
#include <stdio.h>
#include <stdlib.h>

/// meshoptimizer's simplifier (solid/thin.c). Said here again: solid/in.h has other things by the names of ours.
Ids thin_checked(Mem *mem, Ids index, V3s at, Floats wears, Floats weights, Flags held, size_t aim, float error, uint32_t options);
enum { ABSOLUTE = 4 };
static inline V3 none3(void) { return v3(0.f, 0.f, 0.f); }
static inline float square1(float x) { return x * x; }
#define IS(c, v, k) AT((c)->is, (size_t)(v) * 4 + (k))

// ---- one's own head, in its centimetres
/// What a head goes by, off what its person is told to be.
static float slider(const void *of, const char *n) { const HumanRecipe *h = of; return human_face(h, n) + human_born(h, n); }
static BustLike like(const HumanRecipe *h) {
    // Weight past the usual hangs on it, laid by `fat`.
    double much = most(h->weight - 1., 0.);
    for (size_t i = 0; i < h->fat.n; i++) { const HumanFat *f = &AT(h->fat, i); if (!strcmp(f->at, "cheeks") || !strcmp(f->at, "all")) much = most(much, f->much); }
    float cheeks = (float)much, heavy = ((float)least(h->weight, 1.) - 0.5f) * 2.f + 0.6f * leastf(cheeks, 1.f);
    return (BustLike){slider, h, (float)h->masc, human_old(h), human_young(h), mostf(heavy, 0.f), mostf(-heavy, 0.f)};
}
/// One of the recorded shapes on a head that was never scanned, out of those it has.
static V3s put_together(Mem *m, const BustBase *b, const BustHead *h, int shape) {
    const SpeakPart *of = speak_made(shape);
    const char *name = speak_NAMES[shape];
    bool right = speak_twin(shape) < shape, closes = !strcmp(name, "mouthClose");
    V3s d = {0};
    SIZED(m, d, h->on.n);
    FILL(d, none3());
    for (int k = 0; k < 4 && of[k].name; k++) {
        V3s x = bust_feel(m, b, h, of[k].name);
        for (size_t i = 0; i < d.n; i++) AT(d, i) = add(AT(d, i), mul(AT(x, i), of[k].by * (of[k].side ? cast_sided(right ? "_r" : "_l", AT(b->on, i).c[0], 1.f) : 1.f)));
    }
    V3 aside = speak_aside(shape, 1.f), lips = AT(h->on, bust_point(b, "Lb10"));
    lips.c[0] = 0.f;
    for (size_t i = 0; i < d.n; i++) AT(d, i) = add(AT(d, i), speak_lips(shape, sub(AT(h->on, i), lips)));
    if (!closes && len(aside) == 0.f) return d;
    // What goes with the jaw goes with it here too; and lips that meet over an open one come from both sides.
    V3s jaw = bust_feel(m, b, h, "jaw_open");
    V3 line = AT(h->on, bust_point(b, "Lb5")), low = mul(AT(jaw, bust_point(b, "Lb10")), 1.30f);
    float most_ = 1e-6f;
    for (size_t i = 0; i < d.n; i++) most_ = mostf(most_, len(AT(jaw, i)));
    for (size_t i = 0; i < d.n; i++) {
        const BustOf *o = &AT(b->of, i);
        if (!closes) { AT(d, i) = mul(aside, easef(len(AT(jaw, i)) / most_)); continue; }
        V3 p = AT(h->on, i);
        bool under = o->is == OF_LIP || o->is == OF_BAG ? o->k > 5 : p.c[2] < line.c[2];
        float off = fabsf(p.c[2] - line.c[2]), in = 1.f - square1(leastf(p.c[0] / mostf(line.c[0], 0.5f), 1.f));
        AT(d, i) = under ? mul(AT(jaw, i), -0.62f * 1.30f * (1.f - easef((off - 0.6f) / 2.6f))) : mul(low, 0.40f * in * (1.f - easef((off - 0.5f) / 1.9f)));
    }
    return d;
}
static V3s felt(Mem *m, const HeadLore *l, const BustBase *b, const BustHead *h, const char *name) {
    int said = b->has_chains ? -1 : speak_shape(name);
    return b->has_chains ? skull_feel(m, l, h, name) : said >= 0 ? put_together(m, b, h, said) : bust_feel(m, b, h, name);
}
/// A living face at rest is not a slack one: the corners of its mouth are held, its lower lids stand up to the eye, and the lids and the
/// brow bear a little on what it looks at; one is a little merrier than the next.
static void at_rest(const HeadLore *l, BustHead *h, const HumanRecipe *who) {
    const BustBase *b = skull_base(l, who);
    float masc = (float)who->masc, old = human_old(who), still = 1.f - 0.8f * leastf(old, 1.f), die[4];
    bool scanned = b->has_chains;
    for (int k = 1; k < 4; k++) die[k] = noise_unit(noise_hash(k, 3, 29, human_own(who)));
    // People sit for a scan with their brows a little up and their mouths let go: at ease neither is so.
    static const char *const NAMES[3] = {"smile", "squint", "brow_down"};
    float by[3] = {
        0.03f + 0.06f * die[1] + (scanned ? 0.08f + 0.05f * leastf(old, 1.f) : -0.02f * old),
        scanned ? 0.04f * die[2] : 0.08f + 0.12f * die[2],
        (0.10f * die[3] + 0.08f * masc + (scanned ? 0.07f * still : 0.f)) * (scanned ? 1.f - human_young(who) : 1.f)};
    Mem own;
    mem_open(&own);
    V3s d[3];
    for (int k = 0; k < 3; k++) d[k] = felt(&own, l, b, h, NAMES[k]);
    for (size_t i = 0; i < h->on.n; i++) for (int k = 0; k < 3; k++) AT(h->on, i) = add(AT(h->on, i), mul(AT(d[k], i), by[k]));
    mem_close(&own);
    if (scanned) skull_at_ease(l, h, who);
}
BustHead cast_blocked(Mem *m, const HeadLore *l, const HumanRecipe *h, unsigned threads) {
    bool person = !brute_of(h->kind), scanned = skull_scanned(h);
    BustLike by = like(h);
    BustHead made = scanned ? skull_head(m, l, h, &by, threads) : bust_head(m, &l->base, &by);
    if (person) at_rest(l, &made, h); else if (scanned) skull_at_ease(l, &made, h);
    snout_pressed(l, h, &made);
    if (scanned) skull_lie(l, &made);
    if (scanned && speak_close(h)) speak_seal(&l->scan, made.on);
    return made;
}
V3 cast_place(const HumanRecipe *h, SkelBones b, float *cm) {
    // The template's head stands on its bone at the chin's height.
    V3 head = body_bone(b, "head");
    if (!brute_cm(h, b, cm)) *cm = ((float)h->height - head.c[2]) / 23.2f;
    return v3(0.f, head.c[1] + 1.4f * *cm, head.c[2] + 11.7f * *cm);
}
/// Its teeth, upper and lower, its upper gum, and its tongue in the lower one, on its body: as many triangles as a figure of `tris` gives them.
SkullMouth cast_mouth(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, uint32_t tris) {
    float cm;
    V3 at = cast_place(h, b, &cm);
    // A small one keeps what it has for its body.
    size_t k = tris / (tris < 10000 ? 80 : 55);
    k = k < 60 ? 60 : k > 1800 ? 1800 : k;
    // Every tooth by itself, and the tongue round.
    if (speak_close(h)) k = tris / 20 < k ? k : tris / 20 > 4200 ? 4200 : tris / 20;
    BustLike by = like(h);
    return skull_mouth(m, l, h, &by, at, cm, (size_t[4]){k, k * 3 / 5, k / 5, speak_close(h) ? k / 4 : k * 2 / 5});
}

// ---- where the parts of such a head are
typedef struct { Mem *m; const HeadLore *l; const BustBase *c; V3s fine, plain; V3 at; float cm; } Named;
static Ids row(Mem *m, const BustBase *b, const char *r, int from, int to, int then) {
    Ids out = {0};
    char name[8];
    for (int k = from; k < to; k++) { snprintf(name, sizeof name, "%s%d", r, k); PUSH(m, out, (uint32_t)bust_point(b, name)); }
    if (then >= 0) { snprintf(name, sizeof name, "%s%d", r, then); PUSH(m, out, (uint32_t)bust_point(b, name)); }
    return out;
}
/// On a scan a name is where the usual head of the cage has it.
static V3 cage_at(const Named *n, const char *name) { return AT(n->l->base.on, bust_point(&n->l->base, name)); }
static V3 named(const Named *n, const char *name) { return n->c->has_chains ? skull_there(n->l, n->fine, cage_at(n, name)) : AT(n->fine, bust_point(n->c, name)); }
static V3 usual(const Named *n, const char *name) { return n->c->has_chains ? skull_there(n->l, n->plain, cage_at(n, name)) : AT(n->c->on, bust_point(n->c, name)); }
static V3 shift(const Named *n, const char *name) { return sub(named(n, name), usual(n, name)); }
static V3s on_line(const Named *n, Ids line, bool placed) {
    Ids all = cage_chain(n->m, &n->c->nets, line);
    V3s out = {0};
    SIZED(n->m, out, all.n);
    for (size_t i = 0; i < all.n; i++) { V3 p = AT(n->fine, AT(all, i)); AT(out, i) = placed ? place_at(n->at, n->cm, p) : p; }
    return out;
}
/// Places in the model across and up, in order.
static V2s flat(const Named *n, Ids line) {
    V3s p = on_line(n, line, true);
    V2s v = {0};
    SIZED(n->m, v, p.n);
    for (size_t i = 0; i < p.n; i++) AT(v, i) = (V2){{AT(p, i).c[0], AT(p, i).c[2]}};
    return skull_level(n->m, v);
}
static V2s rim_line(const Named *n, const RHumanFace *f, Ids line) {
    V3s p = on_line(n, line, true);
    V2s v = {0};
    SIZED(n->m, v, p.n);
    for (size_t i = 0; i < p.n; i++) { V3 e = facial_at_eye(f, AT(p, i)); AT(v, i) = (V2){{e.c[0], e.c[1]}}; }
    return skull_level(n->m, v);
}
#define READ(line, x) skull_read((line).p, (line).n, x)
static void lines(const Named *n, RHumanFace *f, V2s upper, V2s lower, V2s up_lid, V2s low_lid, V2s up_red, V2s low_red) {
    size_t cap = 0;
    RFaceLines *l = mem_grow(n->m, NULL, &cap, 1, sizeof *l);
    memset(l, 0, sizeof *l);
    l->lids.c[0] = up_lid, l->lids.c[1] = low_lid, l->red.c[0] = up_red, l->red.c[1] = low_red;
    SIZED(n->m, l->line, upper.n);
    for (size_t i = 0; i < upper.n; i++) { float x = AT(upper, i).c[0]; AT(l->line, i) = (V2){{x, (READ(upper, x) + READ(lower, x)) / 2.f}}; }
    float up = 0.f, low = 0.f, wide = 0.f, cm = n->cm;
    for (size_t i = 0; i < up_lid.n; i++) { up = mostf(up, AT(up_lid, i).c[1]); wide = mostf(wide, fabsf(AT(up_lid, i).c[0])); }
    for (size_t i = 0; i < low_lid.n; i++) low = leastf(low, AT(low_lid, i).c[1]);
    f->open = v3(up, -low, wide);
    f->lips = (V2){{(READ(up_red, 0.5f * cm) - READ(l->line, 0.5f * cm)) / cm, (READ(l->line, 0.f) - READ(low_red, 0.f)) / cm}};
    f->lines = l;
}
/// The brow lies on the edge of the bone: between the socket's rim and the loop over it.
static V3s brow(const Named *n, const HumanRecipe *h) {
    BrowLies all = lash_brow_lies(lash_brow_of(h));
    V3s out = {0};
    for (int i = 0; i < 5; i++) {
        char name[4] = {'E', 'f', (char)('0' + all.c[i].k), 0};
        V3 a = named(n, name);
        name[1] = 'g';
        V3 q = lerp(a, named(n, name), all.c[i].t);
        q.c[2] = q.c[2] - 0.12f * mostf(human_face(h, "brow"), 0.f);
        PUSH(n->m, out, place_at(n->at, n->cm, q));
    }
    return out;
}
static float tilted(V3 inner, V3 outer) { return atanf((outer.c[2] - inner.c[2]) / (outer.c[0] - inner.c[0])); }
/// The same of a head made from the scans.
static RHumanFace seen(const Named *n, const HumanRecipe *h, BustEye e) {
    const BustBase *c = n->c;
    const Scan *s = &n->l->scan;
    V3s up = on_line(n, c->lid[0], false), low = on_line(n, c->lid[1], false), a = on_line(n, c->line[0], false), b = on_line(n, c->line[1], false);
    float front = -0.f, cm = n->cm;
    for (size_t i = 0; i < up.n; i++) front += len(sub(AT(up, i), e.at));
    for (size_t i = 0; i < low.n; i++) front += len(sub(AT(low, i), e.at));
    front = front / (float)(up.n + low.n);
    V3 tip = none3();
    for (size_t i = 0; i < n->fine.n && i < c->still.n; i++) { V3 q = AT(n->fine, i); float z = AT(c->still, i).c[2]; if (q.c[0] == 0.f && z >= -5.2f && z < -2.f && q.c[1] < tip.c[1]) tip = q; }
#define P(q) place_at(n->at, cm, q)
    RHumanFace f = {.at = n->at, .cm = cm, .eye = P(e.at), .ball = BUST_BALL * e.size * cm, .lid = front * cm, .open = v3(0.4f, 0.4f, 0.9f)};
    f.tilt = tilted(AT(up, 0), AT(up, up.n - 1));
    f.mouth.c[0] = P(lerp(AT(a, a.n - 1), AT(b, b.n - 1), 0.5f));
    f.mouth.c[1] = P(lerp(AT(a, 0), AT(b, 0), 0.5f));
    f.nose = P(tip);
    f.nose_wide = 1.f + shift(n, "N7w").c[0] / 1.87f;
    f.ear = P(add(v3(7.15f, 0.9f, -2.7f), shift(n, "A14")));             // where the middle of a scan's ear is grown on, on the usual one
    f.ear_size = 0.94f * len(sub(named(n, "H4"), named(n, "H11"))) / len(sub(usual(n, "H4"), usual(n, "H11")));
    f.chin = P(named(n, "Jb0"));
    f.hinge = P(v3(5.6f, s->jaw[1], s->jaw[2]));
    f.jaw = s->jaw[0];
    f.iris = SKULL_IRIS;
    f.cheek = P(add(v3(4.5f, -8.2f, -3.6f), shift(n, "Ee11")));
    f.brow = brow(n, h);
    V2s upper = flat(n, c->line[0]), lower = flat(n, c->line[1]), up_lid = rim_line(n, &f, c->lid[0]), low_lid = rim_line(n, &f, c->lid[1]);
    lines(n, &f, upper, lower, up_lid, low_lid, flat(n, c->red[0]), flat(n, c->red[1]));
    return f;
}
RHumanFace cast_face(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, unsigned threads) {
    const BustBase *c = skull_base(l, h);
    BustHead made = cast_blocked(m, l, h, threads);
    BustEye e = made.eye;
    float cm;
    V3 at = cast_place(h, b, &cm);
    Named own = {.m = m, .l = l, .c = c, .at = at, .cm = cm}, *n = &own;
    own.fine = cage_smooth3(m, &c->nets, cage_through(m, &c->nets, made.on, 6));
    if (c->has_chains) { own.plain = cage_smooth3(m, &c->nets, cage_through(m, &c->nets, c->on, 2)); return seen(n, h, e); }
    V3s ring = on_line(n, row(m, c, "Eb", 0, 16, 0), false);
    float front = -0.f;
    for (size_t i = 0; i < ring.n; i++) front += len(sub(AT(ring, i), e.at));
    front = front / (16.f * 8.f + 1.f);
    RHumanFace f = {.at = at, .cm = cm, .eye = P(e.at), .ball = BUST_BALL * e.size * cm, .lid = front * cm, .open = v3(0.4f, 0.4f, 0.9f)};
    f.tilt = tilted(named(n, "Ea0"), named(n, "Ea8"));
    f.mouth.c[0] = P(named(n, "Lb5"));
    f.mouth.c[1] = P(lerp(named(n, "Lb0"), named(n, "Lb10"), 0.5f));
    f.nose = P(named(n, "N7m"));
    f.nose_wide = named(n, "N7w").c[0] / 1.87f;
    f.cheek = P(add(v3(4.5f, -7.6f, -3.6f), shift(n, "Ee11")));
    f.ear = P(add(v3(6.75f, 1.15f, -1.0f), shift(n, "A14")));
    f.ear_size = len(sub(named(n, "H4"), named(n, "H11"))) / len(sub(usual(n, "H4"), usual(n, "H11")));
    f.chin = P(named(n, "Jb0"));
    f.hinge = P(add(BUST_HINGE, sub(e.at, BUST_EYE)));
#undef P
    f.jaw = BUST_JAW;
    f.iris = FACE_IRIS;
    f.brow = brow(n, h);
    V2s up_lid = rim_line(n, &f, row(m, c, "Ea", 0, 9, -1)), low_lid = rim_line(n, &f, row(m, c, "Ea", 8, 16, 0));
    V2s upper = flat(n, row(m, c, "Lb", 0, 6, -1)), lower = flat(n, row(m, c, "Lb", 5, 11, -1));
    lines(n, &f, upper, lower, up_lid, low_lid, flat(n, row(m, c, "Ld", 0, 6, -1)), flat(n, row(m, c, "Ld", 5, 11, -1)));
    return f;
}

// ---- on its body
typedef struct { const FleshField *body; PlaceNumber cut; V3 neck, head; float cm; bool has_axis; V3 axis; } Neck;
/// The middle of the neck at a height.
static V3 within_neck(const Neck *n, float z) {
    V3 a = n->neck, c = n->head;
    float t = withinf((z - a.c[2]) / mostf(c.c[2] - a.c[2], 1e-6f), -1.f, 2.f);
    return v3(0.f, a.c[1] + (c.c[1] - a.c[1]) * t, z);
}
static Neck neck_of(SkelBones b, const FleshField *body, PlaceNumber cut, float cm) {
    Neck n = {.body = body, .cut = cut, .neck = body_bone(b, "neck_01"), .head = body_bone(b, "head"), .cm = cm};
    // Where the plane head and body part at crosses the middle of the neck, when it is as steep as on one that carries its head before its
    // chest: there the middle at another height is not in the neck at all.
    if (number_at(cut, none3()) - number_at(cut, v3(0.f, 1.f, 0.f)) < 0.25f) return n;
    float a = n.neck.c[2], c = n.head.c[2], lo = a - (c - a), hi = c + (c - a);
    for (int i = 0; i < 24; i++) { float mid = (lo + hi) / 2.f; if (number_at(cut, within_neck(&n, mid)) < 0.f) lo = mid; else hi = mid; }
    n.has_axis = true;
    n.axis = within_neck(&n, (lo + hi) / 2.f);
    return n;
}
static V3 level(const Neck *n, V3 q) { q.c[2] -= number_at(n->cut, q); return q; }
/// Where a ray out of the middle of the neck, in the plane head and body part at, leaves the skin.
static V3 leaves(const Neck *n, V3 to) {
    V3 from = n->has_axis ? n->axis : level(n, within_neck(n, to.c[2])), way = unit(v3(to.c[0], to.c[1] - from.c[1], 0.f));
#define ALONG(s) level(n, add(from, mul(way, s)))
    float lo = 0.f, step = 0.25f * n->cm;
    while (lo < 24.f * n->cm && flesh_at(n->body, ALONG(lo + step)) < 0.f) lo += step;
    float hi = lo + step;
    for (int i = 0; i < 12; i++) { float mid = (lo + hi) / 2.f; if (flesh_at(n->body, ALONG(mid)) < 0.f) lo = mid; else hi = mid; }
    return ALONG((lo + hi) / 2.f);
#undef ALONG
}
static float over_z(const void *of, V3 p) { return p.c[2] - *(const float *)of; }
/// Over a slender neck's middle, but clear of heavy shoulders. side: how far off the middle the skin is there, in the head's centimetres.
float cast_parting(SkelBones b, const FleshField *body, float cm, float *side) {
    float a = body_bone(b, "neck_01").c[2], c = body_bone(b, "head").c[2], wide[8], least_ = FLT_MAX;
    for (int i = 0; i < 8; i++) {
        float z = a + (c - a) * (0.60f + 0.05f * (float)i);
        Neck n = neck_of(b, body, (PlaceNumber){over_z, &z}, cm);
        wide[i] = leaves(&n, v3(1.f, within_neck(&n, z).c[1], z)).c[0];
        least_ = leastf(least_, wide[i]);
    }
    int at = 0;
    while (at < 7 && !(wide[at] < 1.16f * least_)) at++;
    *side = wide[at] / cm;
    return 0.60f + 0.05f * (float)at;
}
static V3 on_neck(const Neck *n, V3 q) {
    float cm = n->cm;
    if (n->has_axis) {
        // Its neck is short and its shoulders stand up behind it: what is not near the skin already belongs elsewhere.
        V3 by = sub(flesh_onto(n->body, flesh_onto(n->body, q, cm * 0.1f, 1.2f * cm, 3), cm * 0.1f, 1.2f * cm, 3), q);
        return add(q, mul(by, leastf(1.2f * cm / mostf(len(by), 1e-9f), 1.f)));
    }
    for (int i = 0; i < 3; i++) q = flesh_onto(n->body, q, cm * 0.1f, 2.f * cm, 3);
    return q;
}
typedef struct { float round, off; } RimAt;
LIST(RimAt, RimLine);
typedef struct { const Neck *n; const BustBase *c; const BustHead *made; V3 at; float cm, mid; V3s from_jaw, on, fine; Floats is; RimLine rim; } Casting;
/// The neck's rows brought to where the body begins, and on to its skin.
static void cast_some(void *of, size_t a, size_t to) {
    Casting *j = of;
    const Neck *n = j->n;
    float cm = j->cm;
#define P(q) place_at(j->at, cm, q)
    for (size_t i = a; i < to; i++) {
        V3 q = AT(j->made->on, i), m = P(q);
        const BustOf *o = &AT(j->c->of, i);
        if (o->is == OF_NECK) {
            float t = o->down, low = -16.5f + 0.85f * withinf((q.c[1] + 3.9f) / 10.f, 0.f, 1.f);
            // As far as the last row has to go to lie both on the body and in the plane, which rises with the shoulder.
            V3 from = P(v3(q.c[0], q.c[1], low));
            if (n->has_axis) {
                V3 end = leaves(n, v3(from.c[0], from.c[1] - P(v3(0.f, j->mid, 0.f)).c[1] + n->axis.c[1], from.c[2])), jaw;
                if (j->c->has_chains) jaw = P(AT(j->from_jaw, i));
                else {
                    // The point of the head its column of the neck hangs from.
                    const char *name = AT(j->c->names, i);
                    char above[16];
                    if (name[0] == 'J') snprintf(above, sizeof above, "Jd%s", name + 2); else snprintf(above, sizeof above, "S14%s", name + 3);
                    jaw = P(AT(j->made->on, bust_point(j->c, above)));
                }
                m = lerp(jaw, end, t);
            } else {
                V3 end = leaves(n, from);
                m.c[2] += (end.c[2] - P(v3(0.f, 0.f, low)).c[2]) * t;
                V3 by = on_neck(n, m);
                m = lerp(m, v3(by.c[0], by.c[1], m.c[2]), easef(t / 0.7f));
            }
        }
        if (q.c[0] == 0.f) m.c[0] = 0.f;
        AT(j->on, i) = m;
    }
#undef P
}
static float round_it(const Casting *j, V3 q) { return atan2f(q.c[0], j->at.c[1] + 1.2f * j->cm - q.c[1]); }
/// How far the rim still is from the plane, by its way round the neck: the rows over it move with it, and keep apart.
static float above(const Casting *j, V3 q) {
    float a = round_it(j, q);
    const RimAt *l = j->rim.p;
    size_t i = 0, n = j->rim.n;
    while (n) { size_t h = n / 2; if (l[i + h].round < a) { i += h + 1; n -= h + 1; } else n = h; }
    if (i && i < j->rim.n) return l[i - 1].off + (l[i].off - l[i - 1].off) * ((a - l[i - 1].round) / mostf(l[i].round - l[i - 1].round, 1e-6f));
    return i ? l[i - 1].off : j->rim.n ? l[0].off : 0.f;
}
/// The neck's cords and what else the body has there, finer than the cage could say it.
static void cast_fine(void *of, size_t a, size_t end) {
    Casting *j = of;
    for (size_t i = a; i < end; i++) {
        float k = AT(j->is, i * 4 + 1);
        if (!(k > 0.02f)) continue;
        V3 q = AT(j->fine, i), to = q;
        to.c[2] -= above(j, q) * easef((k - 0.4f) / 0.6f);
        // What it lies on is found at its own height, so that a sloping shoulder brings no row down on the next.
        V3 on = on_neck(j->n, to);
        to = lerp(to, v3(on.c[0], on.c[1], to.c[2]), easef(k / 0.7f));
        if (k > 0.999f) to = leaves(j->n, to);
        AT(j->fine, i) = v3(q.c[0] == 0.f ? 0.f : mostf(to.c[0], 1e-5f), to.c[1], to.c[2]);
    }
}
/// behind: the first number of a place in the middle at the back, where places are said by the way round; 0 where they are not.
typedef struct { V3s at, next; Ids on, from, near; Floats by; float behind; } Relax;
static void relax_some(void *of, size_t a, size_t to) {
    Relax *r = of;
    for (size_t j = a; j < to; j++) {
        uint32_t i = AT(r->on, j);
        V3 p = AT(r->at, i), sum = none3();
        // Beside the middle what is off it is there twice, once on the other side.
        bool mid = p.c[0] == 0.f || (r->behind > 0.f && p.c[0] == r->behind);
        float all = 0.f;
        for (uint32_t e = AT(r->from, i); e < AT(r->from, i + 1); e++) { V3 q = AT(r->at, AT(r->near, e)); float k = mid && q.c[0] != p.c[0] ? 2.f : 1.f; sum = add(sum, mul(v3(mid ? p.c[0] : q.c[0], q.c[1], q.c[2]), k)); all += k; }
        AT(r->next, j) = lerp(p, mul(sum, 1.f / all), AT(r->by, j));
        if (mid) AT(r->next, j).c[0] = p.c[0];
    }
}
/// The neck's rows drawn even between jaw and rim: a scan has them as its shoulders were, close here and wide there, and laid on another
/// body they would crease.
static void relax_by(const BustBase *b, V3s at, Floats much, float behind, int rounds, unsigned threads) {
    const CageNet *net = &AT(b->nets, b->nets.n - 1);
    Mem own;
    mem_open(&own);
    Relax r = {.at = at, .behind = behind};
    Ids room = {0};
    for (uint32_t i = 0; i < at.n; i++) if (AT(much, i) > 0.f) { PUSH(&own, r.on, i); PUSH(&own, r.by, AT(much, i)); }
    SIZED(&own, r.from, at.n + 1);
    FILL(r.from, 0);
    for (size_t i = 0; i < net->sides.n; i++) { AT(r.from, AT(net->sides, i).a + 1)++; AT(r.from, AT(net->sides, i).b + 1)++; }
    for (size_t v = 0; v < at.n; v++) AT(r.from, v + 1) += AT(r.from, v);
    SIZED(&own, r.near, AT(r.from, at.n));
    SIZED(&own, room, at.n);
    copy(room.p, r.from.p, at.n * sizeof *room.p);
    for (size_t i = 0; i < net->sides.n; i++) { const CageSide *s = &AT(net->sides, i); AT(r.near, AT(room, s->a)++) = s->b; AT(r.near, AT(room, s->b)++) = s->a; }
    SIZED(&own, r.next, r.on.n);
    for (int t = 0; t < rounds; t++) { share(r.on.n, 512, threads, relax_some, &r); for (size_t j = 0; j < r.on.n; j++) AT(at, AT(r.on, j)) = AT(r.next, j); }
    mem_close(&own);
}
static void relax(const BustBase *b, V3s at, Floats is, int rounds, unsigned threads) {
    Mem own;
    mem_open(&own);
    Floats much = {0};
    SIZED(&own, much, at.n);
    for (size_t i = 0; i < at.n; i++) { float k = AT(is, i * 4 + 1); AT(much, i) = k > 0.05f && k < 0.999f ? 0.6f * easef((k - 0.05f) / 0.3f) : 0.f; }
    relax_by(b, at, much, 0.f, rounds, threads);
    mem_close(&own);
}
typedef struct { const Casting *j; V3s row; Floats much; bool nape; } Throat;
static void throat_some(void *of, size_t a, size_t to) {
    Throat *t = of;
    const Casting *j = t->j;
    for (size_t i = a; i < to; i++) {
        V3 q = AT(j->fine, i);
        // A head that hangs before its shoulders has a nape laid by its own columns.
        float k = AT(j->is, i * 4 + 1), round = fabsf(round_it(j, q)), front = easef((1.25f - round) / 0.6f), far = FLT_MAX;
        float on = t->nape ? 1.f - front : front, reach = t->nape ? 2.4f : 2.8f;
        if (on <= 0.f || k >= 0.999f || AT(j->is, i * 4 + 2) > 0.02f) { AT(t->much, i) = 0.f; continue; }
        if (k <= 0.05f) for (size_t e = 0; e < t->row.n; e++) { V3 d = sub(AT(t->row, e), q); far = leastf(far, dot(d, d)); }
        AT(t->much, i) = 0.6f * on * (k > 0.05f ? 1.f : easef((reach - sqrtf(far) / j->cm) / 2.f));
    }
}
#define BEHIND 3.14159274f
/// Under the chin a scan's skin goes in as far as its own neck was thin, and the body's throat stands before that: a fold and a step on every
/// neck. From the floor of the mouth to the body's first row the throat is one drawn skin. So is the nape, from the skull down: a scan's is
/// 6.5 cm high, and squeezed into two under a head that sits low it stood out over the shoulders in a rim that crossed itself.
static void throat(const Casting *j, bool nape, unsigned threads) {
    Mem own;
    mem_open(&own);
    Throat t = {.j = j, .nape = nape};
    const float most_ = nape ? FLT_MAX : 1.4f;
    for (size_t i = 0; i < j->fine.n; i++) { float k = AT(j->is, i * 4 + 1); if (k > 0.05f && k < 0.30f && fabsf(round_it(j, AT(j->fine, i))) < most_) PUSH(&own, t.row, AT(j->fine, i)); }
    SIZED(&own, t.much, j->fine.n);
    share(j->fine.n, 256, threads, throat_some, &t);
    // Drawn by the way round, how far out and how high: drawn as it stands in the room it would go in round the neck as a film does.
    // The nape about the middle of its own neck: under a large head a thin one stands wholly before the middle of a usual one. About that, a
    // stout man's throat would stand out under his chin.
    float ends[2] = {FLT_MAX, -FLT_MAX};
    for (size_t i = 0; i < j->fine.n && nape; i++) if (AT(j->is, i * 4 + 1) > 0.999f && AT(j->fine, i).c[0] == 0.f) { float y = AT(j->fine, i).c[1]; ends[0] = leastf(ends[0], y); ends[1] = mostf(ends[1], y); }
    const float mid = ends[0] < ends[1] ? 0.5f * (ends[0] + ends[1]) : j->at.c[1] + 1.2f * j->cm;
    V3s by = {0};
    SIZED(&own, by, j->fine.n);
    for (size_t i = 0; i < by.n; i++) { V3 q = AT(j->fine, i); AT(by, i) = v3(q.c[0] != 0.f ? atan2f(q.c[0], mid - q.c[1]) : q.c[1] > mid ? BEHIND : 0.f, hypotf(q.c[0], mid - q.c[1]), q.c[2]); }
    relax_by(j->c, by, t.much, BEHIND, 160, threads);
    for (size_t i = 0; i < by.n; i++) if (AT(t.much, i) > 0.f) {
        V3 b = AT(by, i);
        AT(j->fine, i) = v3(b.c[0] == 0.f || b.c[0] == BEHIND ? 0.f : b.c[1] * sinf(b.c[0]), mid - b.c[1] * cosf(b.c[0]), b.c[2]);
    }
    mem_close(&own);
}
typedef struct { const Bvh *tree; Tris shut; V3s at, up; Mold *far; PlaceNumber cut; float cm; } Off;
static void off_some(void *of, size_t a, size_t to) {
    Off *o = of;
    const Mold *f = o->far;
    size_t last = SIZE_MAX;
    for (size_t i = a; i < to; i++) {
        size_t n[3] = {i % f->n[0], i / f->n[0] % f->n[1], i / f->n[0] / f->n[1]};
        V3 q;
        for (int k = 0; k < 3; k++) q.c[k] = f->lo.c[k] + (float)n[k] * f->cell;
        // The right half is the left one's mirror.
        q.c[0] = fabsf(q.c[0]);
        Near near;
        // It is no farther than what was nearest to the place before: so nothing beyond that is looked at.
        float most_ = last == SIZE_MAX ? 1.f : leastf(len(sub(nearest_on(q, &AT(o->tree->tris, last)), q)) * 1.001f + 1e-6f, 1.f);
        if (!bvh_nearest(o->tree, q, most_, &near)) { AT(f->far, i) = 1.f; continue; }
        last = near.tri;
        Carried c = skull_shares(near.at, AT(o->shut, near.tri), o->at);
        float d = dot(sub(q, near.at), skull_carried(&c, o->up)) < 0.f ? -near.d : near.d;
        // It ends where the body begins: under its open rim nothing says which side is in.
        AT(f->far, i) = mostf(d, -number_at(o->cut, q) - 0.15f * o->cm);
    }
}
static Tris whole_net(Mem *m, const HeadCast *c) {
    CageTris all = cage_tris(m, &c->base->nets, c->at, (CageLevel){.all = BUST_LEVELS});
    Tris t = {0};
    SIZED(m, t, all.n);
    for (size_t i = 0; i < t.n; i++) AT(t, i) = AT(all, i).t;
    return t;
}
static void faced(Mem *m, HeadCast *c, Tris t) {
    c->up = cage_normals(m, c->at, t);
    for (size_t i = 0; i < c->at.n; i++) if (AT(c->at, i).c[0] == 0.f) { V3 *n = &AT(c->up, i); *n = unit(v3(0.f, n->c[1], n->c[2])); }
}
/// How far off a head a place is, its mouth shut and without its inside.
static Mold off(Mem *m, const HeadCast *c, PlaceNumber cut, unsigned threads) {
    Mem own;
    mem_open(&own);
    CageTris all = cage_tris(&own, &c->base->nets, c->at, (CageLevel){.all = 2});
    Tris shut = {0};
    Tri3s tri = {0};
    for (size_t i = 0; i < all.n; i++) {
        Tri t = AT(all, i).t;
        if (!(IS(c, t.v[0], 2) < 0.02f && IS(c, t.v[1], 2) < 0.02f && IS(c, t.v[2], 2) < 0.02f)) continue;
        PUSH(&own, shut, t);
        PUSH(&own, tri, ((Tri3){{AT(c->at, t.v[0]), AT(c->at, t.v[1]), AT(c->at, t.v[2])}}));
    }
    Bvh tree = bvh_new(&own, tri, threads);
    Box3 b = bvh_box(&tree);
    float cell = 0.33f * c->cm;
    Mold f = {.lo = v3(-2.f * cell, b.lo.c[1] - 4.f * cell, b.lo.c[2] - 2.f * cell), .cell = cell};
    for (int k = 0; k < 3; k++) f.n[k] = place((double)ceilf((b.hi.c[k] + 4.f * cell - f.lo.c[k]) / cell)) + 1;
    if (f.n[0] > 1u << 10 || f.n[1] > 1u << 10 || f.n[2] > 1u << 10) give_up("a head too large for its own measure");
    SIZED(m, f.far, f.n[0] * f.n[1] * f.n[2]);
    Off o = {&tree, shut, c->at, c->up, &f, cut, c->cm};
    share(f.far.n, 1024, threads, off_some, &o);
    mem_close(&own);
    return f;
}
HeadCast cast_new(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, const FleshField *body, PlaceNumber cut, const ChinHeavy *heavy, unsigned threads) {
    const BustBase *c = skull_base(l, h);
    BustHead made = cast_blocked(m, l, h, threads);
    float cm;
    V3 at = cast_place(h, b, &cm);
    Neck neck = neck_of(b, body, cut, cm);
    Mem own;
    mem_open(&own);
    Casting j = {.n = &neck, .c = c, .made = &made, .at = at, .cm = cm};
    // The middle of the cage's own last row, which such a neck is not under.
    size_t last = 0;
    j.mid = -0.f;
    for (size_t i = 0; i < made.on.n; i++) if (AT(made.on, i).c[0] == 0.f && AT(c->of, i).is == OF_NECK && AT(c->of, i).down >= 1.f) { j.mid += AT(made.on, i).c[1]; last++; }
    j.mid = j.mid / (float)(last ? last : 1);
    // Where each column of a scan's neck hangs from: they are not whole, so neighbours hang from neighbouring places.
    if (c->has_chains && neck.has_axis) {
        const Scan *s = &l->scan;
        Ids rows = {0};
        V3s next = {0};
        SIZED(&own, j.from_jaw, s->hung.n);
        for (uint32_t i = 0; i < s->hung.n; i++) { AT(j.from_jaw, i) = AT(made.on, AT(s->hung, i)); if (AT(c->of, i).is == OF_NECK) PUSH(&own, rows, i); }
        SIZED(&own, next, rows.n);
        for (int t = 0; t < 24; t++) {
            for (size_t r = 0; r < rows.n; r++) {
                uint32_t i = AT(rows, r), a = AT(s->beside_from, i), z = AT(s->beside_from, i + 1);
                V3 sum = none3();
                for (uint32_t e = a; e < z; e++) sum = add(sum, AT(j.from_jaw, AT(s->beside, e)));
                AT(next, r) = mul(sum, 1.f / (float)(z - a));
            }
            for (size_t r = 0; r < rows.n; r++) { V3 *x = &AT(j.from_jaw, AT(rows, r)), q = AT(next, r); *x = v3(x->c[0] == 0.f ? 0.f : q.c[0], q.c[1], q.c[2]); }
        }
    }
    SIZED(&own, j.on, made.on.n);
    share(made.on.n, 64, threads, cast_some, &j);
    Floats part = {0};
    SIZED(&own, part, c->of.n * 4);
    for (size_t i = 0; i < c->of.n; i++) {
        const BustOf *o = &AT(c->of, i);
        AT(part, i * 4) = 1.f;
        AT(part, i * 4 + 1) = o->is == OF_NECK ? o->down : 0.f;
        AT(part, i * 4 + 2) = o->is == OF_BAG ? 1.f : 0.f;
        AT(part, i * 4 + 3) = o->is == OF_NECK ? 0.f : o->is == OF_BAG || o->is == OF_LIP ? (float)o->k / 10.f : 0.5f;
    }
    j.is = cage_smooth(m, &c->nets, part.p, 4);
    j.fine = cage_smooth3(m, &c->nets, cage_through(&own, &c->nets, j.on, 6));
    // By the way round, and of like ones by how far off.
    Keyeds key = {0}, spare = {0};
    RimLine rim = {0};
    for (size_t i = 0; i < j.fine.n; i++) if (AT(j.is, i * 4 + 1) > 0.999f) {
        RimAt r = {round_it(&j, AT(j.fine, i)), number_at(cut, AT(j.fine, i))};
        PUSH(&own, key, ((Keyed){(uint64_t)((uint32_t)rank(r.round) ^ 0x80000000u) << 32 | ((uint32_t)rank(r.off) ^ 0x80000000u), (uint32_t)rim.n}));
        PUSH(&own, rim, r);
    }
    sort_keyed(&own, &key, &spare, 1);
    for (size_t i = 0; i < key.n; i++) PUSH(&own, j.rim, AT(rim, AT(key, i).v));
    share(j.fine.n, 256, threads, cast_fine, &j);
    // Kept in centimetres: what a face does is said in them.
    for (size_t i = 0; i < j.on.n; i++) AT(made.on, i) = mul(sub(AT(j.on, i), at), 1.f / cm);
    if (c->has_chains) relax(c, j.fine, j.is, 14, threads);
    if (chin_any(heavy)) {
        j.fine = chin_fatten(m, c, j.fine, body, at, cm, heavy, threads);
        if (c->has_chains) relax(c, j.fine, j.is, 8, threads);
    }
    if (c->has_chains) throat(&j, false, threads);
    if (c->has_chains && !j.n->has_axis) throat(&j, true, threads);
    HeadCast out = {.at = j.fine, .is = j.is, .lore = l, .base = c, .head = made, .cm = cm, .deep = speak_close(h) ? speak_deep(h) : 0.f};
    faced(m, &out, whole_net(&own, &out));
    out.far = off(m, &out, cut, threads);
    mem_close(&own);
    return out;
}
typedef struct { const FleshField *f; HeadCast *c; Flags on; Box3s taken; } Sinks;
static void own_near(void *of, size_t a, size_t to) { Sinks *s = of; for (size_t i = a; i < to; i++) AT(s->on, i) = flesh_from_part(s->f, AT(s->c->at, i), PART_BIT(PART_OWN)) < 0.7f * s->c->cm; }
static void sink_some(void *of, size_t a, size_t to) { Sinks *s = of; for (size_t i = a; i < to; i++) if (IS(s->c, i, 2) < 0.02f) AT(s->c->at, i) = lump_taken_on(s->taken, s->c->cm, s->f, AT(s->c->at, i)); }
static float off_head(const void *of, V3 p) { return cast_off(of, p); }
/// Its skin sunk into what the recipe takes out of it, and closer where the recipe adds to it.
void cast_sink(Mem *m, HeadCast *c, const FleshField *f, unsigned threads) {
    Mem own;
    mem_open(&own);
    Sinks s = {.f = f, .c = c};
    SIZED(&own, s.on, c->at.n);
    share(c->at.n, 256, threads, own_near, &s);
    SIZED(m, c->borne, cage_faces(&AT(c->base->nets, 0)));
    FILL(c->borne, 0);
    CageTris all = cage_tris(&own, &c->base->nets, c->at, (CageLevel){.all = BUST_LEVELS});
    for (size_t i = 0; i < all.n; i++) { CageTri t = AT(all, i); if (AT(s.on, t.t.v[0]) || AT(s.on, t.t.v[1]) || AT(s.on, t.t.v[2])) AT(c->borne, t.of) = 1; }
    s.taken = lump_taken(&own, f, (PlaceNumber){off_head, c}, c->cm);
    if (s.taken.n) { share(c->at.n, 256, threads, sink_some, &s); faced(m, c, whole_net(&own, c)); }
    mem_close(&own);
}

// ---- its triangles
/// miss: by net, then face, how far flat faces miss the surface; heed: how much that counts; end: the longest edge of a face at the open end.
typedef struct { const HeadCast *c; size_t faces, levels; Floats miss, heed, end; float may, least; } Cutting;
static size_t first_level(const Cutting *u, size_t f, float may) { size_t l = 0; while (l < u->levels && !(AT(u->miss, l * u->faces + f) * AT(u->heed, f) < may)) l++; return l; }
static size_t level_of(const void *of, size_t f) {
    const Cutting *u = of;
    size_t l = first_level(u, f, u->may);
    while (l < u->levels && !(AT(u->end, f) / (float)(1 << l) <= u->least)) l++;
    return l;
}
/// Round its open end no edge is long beside the rest: twice the middling one.
static float least_of(Mem *m, const Cutting *u, float may) {
    LIST(uint64_t, Longs);
    Longs l = {0};
    for (size_t f = 0; f < u->faces; f++) if (AT(u->end, f) > 0.f) { int n = 1 << first_level(u, f, may); for (int k = 0; k < n; k++) PUSH(m, l, (uint32_t)rank(AT(u->end, f) / (float)n) ^ 0x80000000u); }
    if (!l.n) return 2.f;
    sort_numbers(l.p, l.n);
    int32_t b = (int32_t)((uint32_t)AT(l, l.n / 2) ^ 0x80000000u);
    float x;
    b ^= (int32_t)((uint32_t)(b >> 31) >> 1);
    memcpy(&x, &b, 4);
    return 2.f * x;
}
static CageTris cut_about(Mem *m, Cutting *u, size_t ask) {
    const CageNet *net = &AT(u->c->base->nets, 0);
    float lo = 1e-6f * u->c->cm, hi = u->c->cm;
    Mem own;
    mem_open(&own);
    for (int i = 0; i < 30; i++) {
        u->may = sqrtf(lo * hi);
        u->least = least_of(&own, u, u->may);
        size_t n = 0;
        for (size_t f = 0; f < u->faces; f++) { size_t many = AT(net->from, f + 1) - AT(net->from, f), l = level_of(u, f); n += l ? (many * 2) << (2 * (l - 1)) : many - 2; }
        if (n > ask) lo = u->may; else hi = u->may;
    }
    u->may = hi;
    u->least = least_of(&own, u, hi);
    mem_close(&own);
    return cage_tris(m, &u->c->base->nets, u->c->at, (CageLevel){.at = level_of, .of = u});
}
static HeadTris fewer(Mem *m, const HeadCast *c, HeadTris all, size_t want);
/// About `want` triangles, where the smooth surface is missed most.
HeadTris cast_tris(Mem *m, const HeadCast *c, size_t want) {
    const BustBase *b = c->base;
    const CageNet *net = &AT(b->nets, 0);
    Mem own;
    mem_open(&own);
    Cutting u = {.c = c, .faces = cage_faces(net), .levels = b->nets.n - 1};
    u.miss = cage_misses(&own, &b->nets, c->at);
    Flags bag = {0}, rims = {0};
    SIZED(&own, u.heed, u.faces);
    SIZED(&own, u.end, u.faces);
    SIZED(&own, bag, u.faces);
    SIZED(&own, rims, net->mid.n);
    FILL(rims, 0);
    // The nostrils' rims are thin, and seen from below.
    if (b->names.n) for (int r = 0; r < 2; r++) { Ids v = row(&own, b, r ? "Nh" : "Nr", 0, 8, -1); for (size_t i = 0; i < v.n; i++) AT(rims, AT(v, i)) = 1; }
    for (size_t f = 0; f < u.faces; f++) {
        size_t many, thin = 0;
        const uint32_t *v = cage_face(net, f, &many);
        // What is looked at counts for more than what is behind it or in the dark.
        float heed = FLT_MAX, end = 0.f;
        bool in = false;
        for (size_t k = 0; k < many; k++) {
            const BustOf *o = &AT(b->of, v[k]), *next = &AT(b->of, v[(k + 1) % many]);
            float x = 1.f;
            if (o->is == OF_LID && o->r > 0 && o->r < 6) x = 2.6f; else if (o->is == OF_LIP) x = 2.2f; else if (o->is == OF_BAG) x = 0.08f; else if (o->is == OF_EAR) x = 1.5f;
            heed = leastf(heed, x);
            thin += AT(rims, v[k]);
            in |= o->is == OF_BAG;
            if (o->is == OF_NECK && o->down >= 1.f && next->is == OF_NECK && next->down >= 1.f) end = mostf(end, len(sub(AT(c->at, v[k]), AT(c->at, v[(k + 1) % many]))));
        }
        if (thin > 1) heed = heed * 2.f;
        if (f < c->borne.n && AT(c->borne, f)) heed = heed * 8.f;
        // Of a face that is seen close all that moves counts, and what is round behind it for less.
        if (c->deep > 0.f) { V3 q = AT(b->still, v[0]); heed = heed * (in ? 2.f : q.c[1] < -5.f && q.c[2] > -10.5f && q.c[2] < 7.f ? 2.4f : 0.5f); }
        AT(u.heed, f) = heed;
        AT(u.end, f) = end;
        AT(bag, f) = in;
    }
    // Where a finer face meets a coarser one there are more than each has by itself: asked for so much less.
    size_t ask = want;
    CageTris all = cut_about(&own, &u, want);
    for (int i = 0; i < 4 && all.n * 100 > want * 102; i++) { ask = ask * want / all.n; all = cut_about(&own, &u, ask); }
    HeadTris out = {0};
    bool many = all.n * 100 > want * 104;
    Mem *to = many ? &own : m;
    SIZED(to, out, all.n);
    for (size_t i = 0; i < all.n; i++) AT(out, i) = (HeadTri){AT(all, i).t, AT(bag, AT(all, i).of)};
    if (many) out = fewer(m, c, out, want);
    mem_close(&own);
    return out;
}
typedef struct { uint32_t a, b, n[2]; } Between;
LIST(Between, Betweens);
typedef struct { const HeadCast *c; HeadTris all; Ids of, to; V3s at; Floats up, tilt; Flags stay; size_t want, few; bool small; } Fewer;
static HeadTris less(Mem *m, const Fewer *u) {
    HeadTris out = {0};
    Mem own;
    mem_open(&own);
    for (int wet = 0; wet < (u->small ? 1 : 2); wet++) {
        Ids index = {0};
        for (size_t i = 0; i < u->all.n; i++) { const HeadTri *t = &AT(u->all, i); if (u->small || t->wet == wet) for (int k = 0; k < 3; k++) PUSH(&own, index, AT(u->to, t->t.v[k])); }
        size_t most_ = u->small ? u->want : wet ? u->few : u->want > u->few ? u->want - u->few : 0;
        if (!index.n) continue;
        // How it is turned counts beside where it is: a face is read by its shading.
        Ids kept = thin_checked(&own, index, u->at, u->up, u->tilt, u->stay, most_ * 3 < index.n ? most_ * 3 : index.n, FLT_MAX, ABSOLUTE);
        for (size_t i = 0; i + 2 < kept.n; i += 3) {
            HeadTri t = {{{0, 0, 0}}, wet};
            for (size_t k = 0; k < 3; k++) { t.t.v[k] = AT(u->of, AT(kept, i + k)); if (u->small && IS(u->c, t.t.v[k], 2) > 0.5f) t.wet = true; }
            PUSH(m, out, t);
        }
    }
    mem_close(&own);
    return out;
}
#define RIM(v) (IS(c, v, 1) > 0.999f)
static Between *between(Mem *m, Map3 *sides, Betweens *all, uint32_t a, uint32_t b) {
    uint32_t lo = a < b ? a : b, hi = a < b ? b : a, at = map_get(sides, lo, hi, 0);
    if (at == UINT32_MAX) { at = (uint32_t)all->n; map_set(m, sides, lo, hi, 0, at); PUSH(m, *all, ((Between){lo, hi, {0, 0}})); }
    return &AT(*all, at);
}
/// Whether what is left of the rim is one line from the middle in front to the middle behind.
static bool rim_whole(const HeadCast *c, HeadTris made) {
    Mem own;
    mem_open(&own);
    Map3 has = {0}, ends = {0};
    Edges all = {0}, open = {0};
    for (size_t i = 0; i < made.n; i++) for (int k = 0; k < 3; k++) {
        uint32_t a = AT(made, i).t.v[k], b = AT(made, i).t.v[(k + 1) % 3];
        if (!RIM(a) || !RIM(b) || map_get(&has, a, b, 0) != UINT32_MAX) continue;
        map_set(&own, &has, a, b, 0, 1);
        PUSH(&own, all, ((Edge){{a, b}}));
    }
    // One way on from each point: of two the last counts.
    Map3 from = {0};
    for (size_t i = 0; i < all.n; i++) {
        Edge e = AT(all, i);
        if (map_get(&has, e.v[1], e.v[0], 0) != UINT32_MAX) continue;
        uint32_t at = map_get(&from, e.v[0], 0, 0);
        if (at == UINT32_MAX) { map_set(&own, &from, e.v[0], 0, 0, (uint32_t)open.n); PUSH(&own, open, e); } else AT(open, at) = e;
    }
    size_t ended = 0, begins = 0;
    for (size_t i = 0; i < open.n; i++) if (map_get(&ends, AT(open, i).v[1], 0, 0) == UINT32_MAX) { map_set(&own, &ends, AT(open, i).v[1], 0, 0, 1); ended++; }
    for (size_t i = 0; i < open.n; i++) if (map_get(&ends, AT(open, i).v[0], 0, 0) == UINT32_MAX) begins++;
    mem_close(&own);
    return begins == 1 && ended == open.n;
}
/// Splinters are what is left where points of one line went: the edge along each is turned across the two triangles it parts.
static V3 facing(const HeadCast *c, Tri t) { return cross(sub(AT(c->at, t.v[1]), AT(c->at, t.v[0])), sub(AT(c->at, t.v[2]), AT(c->at, t.v[0]))); }
static float side_long(const HeadCast *c, Tri t, int k) { return len(sub(AT(c->at, t.v[k]), AT(c->at, t.v[(k + 1) % 3]))); }
static float splinter(const HeadCast *c, Tri t) { float l = mostf(mostf(mostf(0.f, side_long(c, t, 0)), side_long(c, t, 1)), side_long(c, t, 2)); return l * l / mostf(len(facing(c, t)), 1e-12f); }
static void splinters_turned(const HeadCast *c, HeadTris tris) {
    for (int time = 0; time < 4; time++) {
        Mem own;
        mem_open(&own);
        Map3 at = {0};
        Flags done = {0};
        SIZED(&own, done, tris.n);
        FILL(done, 0);
        bool any = false;
        for (size_t i = 0; i < tris.n; i++) for (int k = 0; k < 3; k++) map_set(&own, &at, AT(tris, i).t.v[k], AT(tris, i).t.v[(k + 1) % 3], 0, (uint32_t)i);
        for (uint32_t i = 0; i < tris.n; i++) {
            HeadTri t = AT(tris, i);
            float was = splinter(c, t.t);
            if (AT(done, i) || was < 16.f) continue;
            int k = 0;
            for (int s = 1; s < 3; s++) if (rank(side_long(c, t.t, s)) >= rank(side_long(c, t.t, k))) k = s;
            uint32_t a = t.t.v[k], b = t.t.v[(k + 1) % 3], e = t.t.v[(k + 2) % 3], j = map_get(&at, b, a, 0), d = UINT32_MAX;
            if (j == UINT32_MAX || AT(done, j) || j == i || AT(tris, j).wet != t.wet) continue;
            for (int s = 2; s >= 0; s--) { uint32_t v = AT(tris, j).t.v[s]; if (v != a && v != b) d = v; }
            if (d == UINT32_MAX || map_get(&at, e, d, 0) != UINT32_MAX || map_get(&at, d, e, 0) != UINT32_MAX) continue;
            Tri x = {{e, a, d}}, y = {{d, b, e}};
            V3 way = add(facing(c, t.t), facing(c, AT(tris, j).t));
            if (dot(facing(c, x), way) <= 0.f || dot(facing(c, y), way) <= 0.f || mostf(splinter(c, x), splinter(c, y)) >= mostf(was, splinter(c, AT(tris, j).t))) continue;
            AT(tris, i).t = x;
            AT(tris, j).t = y;
            AT(done, i) = AT(done, j) = 1;
            any = true;
        }
        mem_close(&own);
        if (!any) break;
    }
}
/// Fewer than the cage itself has: points fall away where they are missed least. What is open stays as it is, for the body, the eyes and
/// the lashes meet it there, and so does the line where the mouth's inside begins. And so does what is round the brows: hair asks the
/// skin's points whether it grows there.
static HeadTris fewer(Mem *m, const HeadCast *c, HeadTris all, size_t want) {
    const BustBase *b = c->base;
    Mem own;
    mem_open(&own);
    Fewer u = {.c = c, .all = all, .want = want};
    SIZED(&own, u.to, c->at.n);
    FILL(u.to, UINT32_MAX);
    for (size_t i = 0; i < all.n; i++) for (int k = 0; k < 3; k++) AT(u.to, AT(all, i).t.v[k]) = 0;
    for (uint32_t v = 0; v < c->at.n; v++) if (!AT(u.to, v)) { AT(u.to, v) = (uint32_t)u.of.n; PUSH(&own, u.of, v); }
    Map3 where = {0};
    Betweens sides = {0};
    size_t bags = 0;
    for (size_t i = 0; i < all.n; i++) { const HeadTri *t = &AT(all, i); bags += t->wet; for (int k = 0; k < 3; k++) between(&own, &where, &sides, t->t.v[k], t->t.v[(k + 1) % 3])->n[t->wet]++; }
    // A small head made from a scan has no triangles to give to rims and to its mouth's inside: all of it thins as one.
    bool small = u.small = b->has_chains && want < 1500;
    SIZED(&own, u.stay, u.of.n);
    FILL(u.stay, 0);
#define STAY(v) AT(u.stay, AT(u.to, v)) = 1
    for (size_t i = 0; i < sides.n && !small; i++) {
        const Between *s = &AT(sides, i);
        // The middle of a half head is open too, and may lose points along itself.
        bool mid = AT(c->at, s->a).c[0] == 0.f && AT(c->at, s->b).c[0] == 0.f;
        // A scan's rim is fine for a small figure, and may thin out with what is over it: the body is sewn to what is left.
        bool rim = b->has_chains && RIM(s->a) && AT(c->at, s->a).c[0] > 0.f && RIM(s->b) && AT(c->at, s->b).c[0] > 0.f;
        if ((s->n[0] + s->n[1] == 1 && !mid && !rim) || (s->n[0] > 0 && s->n[1] > 0)) { STAY(s->a); STAY(s->b); }
    }
    // The rim thins evenly: from the middle in front to the middle behind some of its points stay, each as far along it from the last, and
    // what lies between two of them may go. Left to itself it keeps a few short edges beside a long one.
    if (b->has_chains && !small) {
        Edges rim = {0};
        for (size_t i = 0; i < sides.n; i++) { const Between *s = &AT(sides, i); if (s->n[0] + s->n[1] == 1 && RIM(s->a) && RIM(s->b)) PUSH(&own, rim, ((Edge){{s->a, s->b}})); }
        Ids line = {0}, ends = {0};
        SIZED(&own, ends, c->at.n);
        FILL(ends, 0);
        for (size_t i = 0; i < rim.n; i++) { AT(ends, AT(rim, i).v[0])++; AT(ends, AT(rim, i).v[1])++; }
        for (uint32_t v = 0; v < c->at.n; v++) if (AT(ends, v) == 1) { PUSH(&own, line, v); AT(ends, v) = 0; break; }
        // `ends` is nothing now for those the line has.
        while (line.n) {
            uint32_t v = AT(line, line.n - 1), was = line.n > 1 ? AT(line, line.n - 2) : UINT32_MAX, next = UINT32_MAX;
            for (size_t i = 0; i < rim.n && next == UINT32_MAX; i++) { Edge e = AT(rim, i); if (e.v[0] == v && e.v[1] != was) next = e.v[1]; else if (e.v[1] == v && e.v[0] != was) next = e.v[0]; }
            if (next == UINT32_MAX || !AT(ends, next)) break;
            AT(ends, next) = 0;
            PUSH(&own, line, next);
        }
#define FAR(i) len(sub(AT(c->at, AT(line, i)), AT(c->at, AT(line, (i) - 1))))
        float long_ = -0.f, gone = 0.f;
        for (size_t i = 1; i < line.n; i++) long_ += FAR(i);
        // Two of its own steps, or three where few are to be had.
        size_t parts = (line.n ? line.n - 1 : 0) / (want < 3500 ? 3 : 2), kept = 0;
        parts = parts > 8 ? parts : 8;
        for (size_t i = 0; i < line.n; i++) {
            if (i) gone += FAR(i);
            if (gone >= long_ * ((float)kept - 0.25f) / (float)parts || i + 1 == line.n) { STAY(AT(line, i)); kept++; }
        }
#undef FAR
    }
    // Lashes stand on the lids' front rims, and an eye is read by them.
    if (b->has_chains && want > 1000) for (int k = 0; k < (want > 2500 ? 4 : 2); k++) {
        Ids l = k < 2 ? b->lid[k] : b->edge[k - 2];
        for (size_t i = 0; i < l.n; i++) if (AT(u.to, AT(l, i)) != UINT32_MAX) STAY(AT(l, i));
    }
    // A scan has so many of them that a small head would be all brow.
    const GrowthGround *g = c->lore->ground;
    if (!small) {
        Flags brow = {0};
        SIZED(&own, brow, u.of.n);
        for (size_t i = 0; i < u.of.n; i++) { V3 q = AT(b->still, AT(u.of, i)); AT(brow, i) = growth_brow(g, q, 0.f) > 0.f || growth_brow(g, q, 0.5f) > 0.f || growth_brow(g, q, 1.f) > 0.f; }
        for (size_t i = 0; i < all.n; i++) { const uint32_t *t = AT(all, i).t.v; if (AT(brow, AT(u.to, t[0])) || AT(brow, AT(u.to, t[1])) || AT(brow, AT(u.to, t[2]))) for (int k = 0; k < 3; k++) STAY(t[k]); }
    }
    // A few of them on a small one, along the brow's lower edge and its upper: the paint of a brow needs triangles that lie in it.
    if (small && want > 400) for (int i = 0; i < 12; i++) {
        V3 q = growth_brow_at(g, 0.16f + 0.68f * (float)(i / 2) / 5.f, 0.5f);
        q.c[2] = q.c[2] + (i % 2 ? 0.24f : -0.24f);
        size_t best = SIZE_MAX;
        float least_ = 0.f;
        for (size_t k = 0; k < u.of.n; k++) {
            if (!(AT(c->at, AT(u.of, k)).c[0] > 0.f)) continue;
            V3 d = sub(AT(b->still, AT(u.of, k)), q);
            float far = dot(d, d);
            if (best == SIZE_MAX || rank(far) < rank(least_)) { best = k; least_ = far; }
        }
        if (best != SIZE_MAX) AT(u.stay, best) = 1;
    }
    SIZED(&own, u.at, u.of.n);
    SIZED(&own, u.up, u.of.n * 3);
    SIZED(&own, u.tilt, 3);
    FILL(u.tilt, 0.35f * c->cm);
    for (size_t i = 0; i < u.of.n; i++) { AT(u.at, i) = AT(c->at, AT(u.of, i)); for (size_t k = 0; k < 3; k++) AT(u.up, i * 3 + k) = AT(c->up, AT(u.of, i)).c[k]; }
    // It is dark in there.
    u.few = bags * 2 / 5 < want / 9 ? bags * 2 / 5 : want / 9;
    HeadTris made = less(m, &u);
    // The body is sewn to the neck's rim: a sliver folded over beside it breaks the seam open. Then what is beside the rim stays too.
    if (!rim_whole(c, made)) {
        for (size_t i = 0; i < all.n; i++) { const uint32_t *t = AT(all, i).t.v; if (RIM(t[0]) || RIM(t[1]) || RIM(t[2])) for (int k = 0; k < 3; k++) STAY(t[k]); }
        made = less(m, &u);
    }
#undef STAY
    if (!small) splinters_turned(c, made);
    mem_close(&own);
    return made;
}

HeadLids cast_lids(Mem *m, const HeadCast *c) {
    const BustBase *b = c->base;
    HeadLids out = {0};
    Mem own;
    mem_open(&own);
    for (int k = 0; k < 2; k++) {
        Ids line = {0};
        if (b->has_chains) line = b->lid[k];
        else if (!k) line = row(&own, b, "Eb", 0, 9, -1);
        else { Ids r = row(&own, b, "Eb", 8, 16, -1); PUSH(&own, line, (uint32_t)bust_point(b, "Eb0")); for (size_t i = r.n; i; i--) PUSH(&own, line, AT(r, i - 1)); }
        Ids all = cage_chain(&own, &b->nets, line);
        SIZED(m, out.c[k], all.n);
        for (size_t i = 0; i < all.n; i++) AT(out.c[k], i) = AT(c->at, AT(all, i));
    }
    mem_close(&own);
    return out;
}
V3 cast_corner(const HeadCast *c) { return AT(c->at, c->base->has_chains ? AT(c->base->lid[0], 0) : bust_point(c->base, "Ea0")); }
static V3s made_smooth(Mem *m, const CageNets *n, V3s by) { Mem own; mem_open(&own); V3s out = cage_smooth3(m, n, cage_through(&own, n, by, 6)); mem_close(&own); return out; }
/// A shape that draws the middle aside. The net takes the other half for the mirror of this one, and holds what is across at nought in the
/// middle: so what both sides do alike is made smooth by itself, and what they do against each other with its axes changed about.
static V3s smooth_aside(Mem *m, const CageNets *n, V3s a, V3s b) {
    Mem own;
    mem_open(&own);
    V3s even = {0}, up = {0}, back = {0};
    for (size_t i = 0; i < a.n; i++) {
        V3 p = mul(add(AT(a, i), AT(b, i)), 0.5f), q = mul(sub(AT(a, i), AT(b, i)), 0.5f);
        PUSH(&own, even, p);
        PUSH(&own, up, v3(q.c[2], q.c[0], 0.f));
        PUSH(&own, back, v3(q.c[1], 0.f, 0.f));
    }
    V3s out = made_smooth(m, n, even);
    up = made_smooth(&own, n, up);
    back = made_smooth(&own, n, back);
    for (size_t i = 0; i < out.n; i++) AT(out, i) = add(AT(out, i), v3(AT(up, i).c[1], AT(back, i).c[0], AT(up, i).c[0]));
    mem_close(&own);
    return out;
}
V3s cast_feels(Mem *m, const HeadCast *c, const char *name) {
    Mem own;
    mem_open(&own);
    V3s one = felt(&own, c->lore, c->base, &c->head, name);
    bool aside = false;
    if (speak_shape(name) >= 0) for (size_t i = 0; i < one.n; i++) aside |= AT(c->head.on, i).c[0] == 0.f && fabsf(AT(one, i).c[0]) > 1e-4f;
    V3s by = aside ? smooth_aside(m, &c->base->nets, one, felt(&own, c->lore, c->base, &c->head, speak_across(name))) : made_smooth(m, &c->base->nets, one);
    mem_close(&own);
    // Folds are finer than the net a head was scanned on.
    int said = speak_shape(name);
    if (said >= 0 && c->deep > 0.f && by.n <= c->base->still.n) for (size_t i = 0; i < by.n; i++) {
        if (IS(c, i, 1) > 0.f || IS(c, i, 2) > 0.02f || AT(c->base->over, i).c[0] < 1.1f || AT(c->base->over, i).c[1] < 0.6f) continue;
        float in = speak_fold(said, AT(c->base->still, i), AT(c->up, i), c->deep);
        if (in != 0.f) AT(by, i) = add(AT(by, i), mul(AT(c->up, i), in));
    }
    for (size_t i = 0; i < by.n; i++) AT(by, i) = mul(AT(by, i), c->cm);
    return by;
}
static char side_named(const char *name) { size_t n = strlen(name); return n > 1 && name[n - 2] == '_' && (name[n - 1] == 'l' || name[n - 1] == 'r') ? name[n - 1] : 0; }
float cast_sided(const char *name, float x, float cm) {
    char side = side_named(name);
    return side == 'l' ? easef((x / cm + 0.6f) / 1.2f) : side == 'r' ? easef((0.6f - x / cm) / 1.2f) : 1.f;
}
const char *cast_whole(Mem *m, const char *name) {
    size_t n = strlen(name) - (side_named(name) ? 2 : 0), cap = 0;
    char *s = mem_grow(m, NULL, &cap, n + 1, 1);
    memcpy(s, name, n);
    s[n] = 0;
    return s;
}

// ---- asked near it
typedef struct { Mem *m; const HeadCast *c; HumanMoves *moves; } Feeling;
static void feel_some(void *of, size_t a, size_t to) { Feeling *f = of; for (size_t i = a; i < to; i++) { HumanMove *x = &AT(*f->moves, i); x->by = cast_feels(f->m, f->c, x->name); } }
HeadNear beside_new(Mem *m, const HeadCast *c, Words names, unsigned threads) {
    HeadNear n = {.cast = c};
    CageTris all = cage_tris(m, &c->base->nets, c->at, (CageLevel){.all = 1});
    Tri3s tri = {0};
    for (size_t i = 0; i < all.n; i++) {
        Tri t = AT(all, i).t;
        if (!(IS(c, t.v[0], 2) < 0.02f && IS(c, t.v[1], 2) < 0.02f && IS(c, t.v[2], 2) < 0.02f)) continue;
        PUSH(m, n.tris, t);
        PUSH(m, tri, ((Tri3){{AT(c->at, t.v[0]), AT(c->at, t.v[1]), AT(c->at, t.v[2])}}));
    }
    n.tree = bvh_new(m, tri, threads);
    for (size_t i = 0; i < names.n; i++) {
        const char *w = cast_whole(m, AT(names, i)), *of[2] = {w, speak_across(w)};
        for (int j = 0; j < 2; j++) {
            bool has = false;
            for (size_t k = 0; k < n.moves.n; k++) has |= !strcmp(AT(n.moves, k).name, of[j]);
            if (!has) PUSH(m, n.moves, ((HumanMove){of[j], {0}}));
        }
    }
    Feeling f = {m, c, &n.moves};
    share(n.moves.n, 1, threads, feel_some, &f);
    return n;
}
const V3s *beside_of(const HeadNear *n, const char *name) {
    size_t l = strlen(name) - (side_named(name) ? 2 : 0);
    for (size_t i = 0; i < n->moves.n; i++) { const char *x = AT(n->moves, i).name; if (strlen(x) == l && !memcmp(x, name, l)) return &AT(n->moves, i).by; }
    return NULL;
}
bool beside_within(const HeadNear *n, V3 on, float most_, Carried *out) {
    Near near;
    if (!bvh_nearest(&n->tree, v3(fabsf(on.c[0]), on.c[1], on.c[2]), most_, &near)) return false;
    *out = skull_shares(near.at, AT(n->tris, near.tri), n->cast->at);
    return true;
}
V3 beside_moved(const HeadNear *n, const char *name, const Carried *held, float x) {
    // The other half does what this one does in the shape of the other side.
    if (x < 0.f) name = speak_across(name);
    const V3s *by = beside_of(n, name);
    if (!held || !by || !by->n) return none3();
    V3 d = skull_carried(held, *by);
    return mul(v3(x < 0.f ? -d.c[0] : d.c[0], d.c[1], d.c[2]), cast_sided(name, x, n->cast->cm));
}

// ---- its triangles, sewn to the body's
HeadTop crown_new(Mem *m, const HeadCast *c, size_t want) {
    HeadTop t = {0};
    Mem own;
    mem_open(&own);
    Ids to = {0};
    SIZED(&own, to, c->at.n);
    FILL(to, UINT32_MAX);
    HeadTris all = cast_tris(&own, c, want);
    for (size_t i = 0; i < all.n; i++) {
        Tri x = AT(all, i).t;
        for (int k = 0; k < 3; k++) {
            uint32_t *at = &AT(to, x.v[k]);
            if (*at == UINT32_MAX) { *at = (uint32_t)t.from.n; PUSH(m, t.from, x.v[k]); PUSH(m, t.skin.at, AT(c->at, x.v[k])); }
            x.v[k] = *at;
        }
        PUSH(m, t.skin.tris, x);
        PUSH(m, t.wet, AT(all, i).wet);
    }
    mem_close(&own);
    return t;
}
float crown_apart(Mem *m, const HeadTop *t, PlaceNumber cut) {
    V3s rim = {0};
    for (size_t i = 0; i < t->skin.at.n; i++) if (fabsf(number_at(cut, AT(t->skin.at, i))) < 1e-5f) PUSH(m, rim, AT(t->skin.at, i));
    if (rim.n < 3) return 0.f;
    float mid = -0.f, sum = -0.f;
    for (size_t i = 0; i < rim.n; i++) mid += AT(rim, i).c[1];
    mid = mid / (float)rim.n;
    Keyeds key = {0}, spare = {0};
    for (uint32_t i = 0; i < rim.n; i++) PUSH(m, key, ((Keyed){(uint32_t)rank(atan2f(AT(rim, i).c[0], mid - AT(rim, i).c[1])) ^ 0x80000000u, i}));
    sort_keyed(m, &key, &spare, 1);
    for (size_t i = 1; i < key.n; i++) sum += len(sub(AT(rim, AT(key, i).v), AT(rim, AT(key, i - 1).v)));
    return sum / (float)(rim.n - 1);
}
const char *crown_sew(Mem *m, const HeadTop *t, Rind *s, PlaceNumber cut, float near, Map3 *held) {
    rind_cap_loose(m, s, cut, near);
    size_t own = s->tris.n, n = t->skin.tris.n;
    const char *why = rind_sew(m, s, &t->skin, cut, near);
    if (why) return why;
    memmove(s->tris.p + own, SPAN(s->tris, own + n, s->tris.n - own - n), (s->tris.n - own - n) * sizeof *s->tris.p);
    s->tris.n -= n;
    for (size_t i = 0; i < t->skin.at.n; i++) map_set3(m, held, AT(t->skin.at, i), 1);
    return NULL;
}
void crown_put(Mem *m, const HeadTop *t, Rind *s, Ids *of, Flags *is) {
    Mem own;
    mem_open(&own);
    Map3 was = {0};
    Ids to = {0};
    for (size_t v = 0; v < s->at.n; v++) map_set3(&own, &was, AT(s->at, v), (uint32_t)v);
    SIZED(m, *of, s->at.n);
    FILL(*of, UINT32_MAX);
    for (size_t i = 0; i < t->skin.at.n; i++) {
        uint32_t v = map_get3(&was, AT(t->skin.at, i));
        if (v == UINT32_MAX) { v = (uint32_t)s->at.n; PUSH(m, s->at, AT(t->skin.at, i)); PUSH(m, *of, UINT32_MAX); }
        AT(*of, v) = AT(t->from, i);
        PUSH(&own, to, v);
    }
    SIZED(m, *is, s->tris.n);
    FILL(*is, SIDE_BODY);
    for (size_t i = 0; i < t->skin.tris.n; i++) {
        Tri x = AT(t->skin.tris, i);
        for (int k = 0; k < 3; k++) x.v[k] = AT(to, x.v[k]);
        PUSH(m, s->tris, x);
        PUSH(m, *is, AT(t->wet, i) ? SIDE_MOUTH : SIDE_HEAD);
    }
    mem_close(&own);
}
