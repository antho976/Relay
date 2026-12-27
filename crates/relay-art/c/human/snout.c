// The heads of brute.c's kinds: a person's pressed into an ogre's, a troll's, an orc's, its tusks and the gum they stand in, and what its
// hide has on it unasked. The C of the rest of src/rig/human/brute.rs.
#include "human/head.h"
#include <stdio.h>

#define PICK(i, ...) (((const float[]){__VA_ARGS__})[i])
#define TAU_ 6.28318530717958647692528676655900577f
static float mix(float a, float b, float t) { return a + (b - a) * t; }
static inline float square(float x) { return x * x; }

static const HideOwn OGRE[18] = {
    {"blotches", "all", 0.12}, {"pale", "belly", 0.25}, {"warts", "back", 0.45}, {"warts", "shoulders", 0.5}, {"warts", "forearms", 0.35},
    {"moles", "all", 0.6}, {"spots", "all", 0.5}, {"cords", "neck", 0.8}, {"sag", "belly", 0.5}, {"sag", "elbows", 0.6},
    {"sag", "knees", 0.6}, {"veins", "forearms", 0.7}, {"veins", "hands", 0.7}, {"veins", "scalp", 0.4}, {"pale", "knuckles", 0.8},
    {"bruises", "all", 0.5}, {"scar", "chest", 0.8}, {"scar", "shoulders", 0.8},
};
static const HideOwn TROLL[15] = {
    {"bumps", "back", 0.6}, {"bumps", "shoulders", 0.6}, {"warts", "all", 0.55}, {"pits", "back", 0.5}, {"spots", "all", 0.8},
    {"blotches", "all", 0.2}, {"cords", "neck", 0.9}, {"sag", "belly", 0.7}, {"sag", "elbows", 0.8}, {"sag", "knees", 0.8},
    {"veins", "forearms", 0.9}, {"veins", "hands", 0.8}, {"pale", "knuckles", 0.7}, {"bruises", "all", 0.4}, {"scar", "back", 0.8},
};
static const HideOwn ORC[18] = {
    {"bumps", "shoulders", 0.45}, {"bumps", "back", 0.45}, {"blotches", "all", 0.2}, {"blotches", "joints", 0.7}, {"spots", "all", 0.5},
    {"moles", "all", 0.4}, {"warts", "back", 0.25}, {"cords", "neck", 0.8}, {"veins", "forearms", 0.9}, {"veins", "hands", 0.7},
    {"veins", "scalp", 0.4}, {"pale", "knuckles", 0.7}, {"sag", "elbows", 0.5}, {"sag", "knees", 0.5}, {"scar", "cheeks", 0.9},
    {"scar", "chest", 1.0}, {"scar", "shoulders", 0.9}, {"scar", "forearms", 0.8},
};
const HideOwn *snout_hide(const char *kind, size_t *n) {
#define SAID(name, list) if (!strcmp(kind, name)) { *n = sizeof list / sizeof *list; return list; }
    SAID("ogre", OGRE)
    SAID("troll", TROLL)
    SAID("orc", ORC)
#undef SAID
    *n = 0;
    return NULL;
}
bool snout_colours(const char *kind, D3 *skin, D3 *eyes) {
    static const struct { const char *kind; D3 skin, eyes; } ALL[3] = {
        {"ogre", {{0.235, 0.172, 0.118}}, {{0.50, 0.27, 0.04}}}, {"troll", {{0.125, 0.140, 0.118}}, {{0.60, 0.40, 0.05}}}, {"orc", {{0.088, 0.098, 0.056}}, {{0.46, 0.15, 0.03}}}};
    for (int i = 0; i < 3; i++) if (!strcmp(ALL[i].kind, kind)) { *skin = ALL[i].skin; *eyes = ALL[i].eyes; return true; }
    return false;
}

static size_t ring(const BustBase *b, char r, int k) { char name[8]; snprintf(name, sizeof name, "%c%d", r, k); return bust_point(b, name); }
/// How near a point is to the eye, which goes as one.
static float by_eye(V3 p, const BustEye *e) {
    V3 d = sub(p, e->at);
    return p.c[1] < -4.f ? 1.f - easef((sqrtf(d.c[0] * d.c[0] + d.c[2] * d.c[2]) / e->size - 1.5f) / 2.0f) : 0.f;
}
/// The cage of a person's head made this one's.
static void onto(const Brute *x, const BustBase *b, BustHead *h) {
    V3 was = h->eye.at, to = brute_press(x, was), root = v3(0.f, 0.f, 0.f);
    // The shelf stands out over the eye, which stays where it is.
    to.c[1] = was.c[1] + 0.25f;
    to.c[0] -= x->eyes[0];
    to.c[2] -= x->eyes[1];
    float n = 0.f;
    for (size_t i = 0; i < b->on.n; i++) if (AT(b->of, i).is == OF_EAR && AT(b->of, i).r == 0) { root = add(root, AT(b->on, i)); n += 1.f; }
    root = mul(root, 1.f / mostf(n, 1.f));
    V3 ear = sub(brute_press(x, root), root);
    // Lips part round a tusk.
    float at = x->tusk[2] * AT(h->on, bust_point(b, "Lb5")).c[0];
    for (size_t i = 0; i < h->on.n; i++) {
        V3 p = AT(h->on, i), q = brute_press(x, p);
        const BustOf *of = &AT(b->of, i);
        q = lerp(q, add(to, mul(sub(p, was), x->small)), by_eye(p, &h->eye));
        if (of->is == OF_EAR) q = lerp(q, add(p, ear), PICK(of->r, 0.4f, 0.85f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f));
        else if (of->is == OF_LIP && of->k != 5) {
            float w = square(mostf(1.f - square((p.c[0] - at) / 1.5f), 0.f)) * PICK(of->r, 0.8f, 1.f, 0.9f, 0.7f, 0.45f, 0.2f), gap = x->tusk[1] * w;
            if (of->k < 5) { q.c[2] += 0.75f * gap; q.c[1] += 0.35f * gap; }
            else {
                q.c[2] -= 0.80f * gap;
                q.c[1] -= 0.70f * gap;
                // The lip stands in a roll about what has pushed it aside.
                float wide = mostf(1.f - square((p.c[0] - at) / 2.6f), 0.f) * PICK(of->r, 0.f, 0.10f, 0.45f, 0.80f, 0.70f, 0.30f);
                q.c[1] -= 0.55f * x->tusk[1] * wide;
            }
        }
        // The neck is the body's.
        else if (of->is == OF_NECK) q = lerp(q, p, easef(of->down / 0.85f));
        if (p.c[0] == 0.f) q.c[0] = 0.f;
        AT(h->on, i) = q;
    }
    // Its ear grows out of the side of the head: whole with it before and under the hole, and on a broad stalk behind.
    for (int k = 0; k < 16; k++) {
        V3 in = AT(h->on, ring(b, 'A', k)), rim = AT(h->on, ring(b, 'H', k)), d = sub(AT(b->on, ring(b, 'H', k)), root);
        float held = easef((0.9f - d.c[1]) / 1.8f) * easef((1.6f - d.c[2]) / 1.6f);
        for (int i = 0; i < 4; i++) { V3 *v = &AT(h->on, ring(b, "BHTU"[i], k)); *v = lerp(*v, in, PICK(i, 0.85f, 0.72f, 0.50f, 0.24f) * held); }
        V3 *stalk = &AT(h->on, ring(b, 'B', k));
        *stalk = lerp(*stalk, lerp(in, rim, 0.30f), 0.35f * (1.f - held));
    }
    h->eye.at = to;
    h->eye.size *= x->small;
}
static float between(float r, const float v[4]) { size_t k = place((double)r); k = k < 2 ? k : 2; return mix(v[k], v[k + 1], r - (float)k); }
/// The same of a head made from the scans: each point goes as far as its place on the usual head does.
static void onto_scan(const Brute *x, const HeadLore *l, BustHead *h) {
    static const float ROUND_IT[4] = {1.f, 0.7f, 0.4f, 0.f}, ROLL_OF[4] = {0.1f, 0.8f, 0.5f, 0.f};
    const BustBase *b = &l->scan.base;
    Mem own;
    mem_open(&own);
    V3s before = {0};
    SIZED(&own, before, h->on.n);
    copy(before.p, h->on.p, before.n * sizeof *before.p);
#define GO(p) sub(brute_press(x, p), p)
    V3 was = h->eye.at, to = add(was, GO(BUST_EYE)), ear = GO(v3(7.0f, 0.6f, -2.4f));
    to.c[1] = was.c[1] + 0.25f;
    to.c[0] -= x->eyes[0];
    to.c[2] -= x->eyes[1];
    float at = x->tusk[2] * (b->line[1].n ? AT(h->on, AT(b->line[1], b->line[1].n - 1)).c[0] : 2.6f);
    for (size_t i = 0; i < h->on.n; i++) {
        V3 p = AT(h->on, i), q = add(p, GO(AT(b->still, i)));
        const BustOf *of = &AT(b->of, i);
        q = lerp(q, add(to, mul(sub(p, was), x->small)), by_eye(p, &h->eye));
        // An ear is no larger for a broader skull: it goes with its root.
        q = lerp(q, add(p, ear), easef(AT(b->over, i).c[2] / 0.6f));
        bool up;
        float r = skull_over_lips(l, i, &up);
        if (r < 3.f && of->is != OF_NECK) {
            float gap = x->tusk[1] * square(mostf(1.f - square((p.c[0] - at) / 1.5f), 0.f)) * between(r, ROUND_IT);
            if (up) { q.c[2] += 0.75f * gap; q.c[1] += 0.35f * gap; }
            else { q.c[2] -= 0.80f * gap; q.c[1] -= 0.70f * gap + 0.55f * x->tusk[1] * mostf(1.f - square((p.c[0] - at) / 2.6f), 0.f) * between(r, ROLL_OF); }
        }
        if (of->is == OF_NECK) q = lerp(q, p, easef(of->down / 0.5f));
        if (p.c[0] == 0.f) q.c[0] = 0.f;
        AT(h->on, i) = q;
    }
#undef GO
    skull_soften(l, before, h->on, 6);
    h->eye.at = to;
    h->eye.size *= x->small;
    mem_close(&own);
}
void snout_pressed(const HeadLore *l, const HumanRecipe *h, BustHead *head) {
    const Brute *x = brute_of(h->kind);
    if (!x) return;
    if (skull_scanned(h)) onto_scan(x, l, head); else onto(x, &l->base, head);
}
/// It goes from under the chin to under the back of the skull, for between them there is hardly a neck.
bool snout_plane(const HumanRecipe *h, SkelBones b, float y, float out[2]) {
    const Brute *x = brute_of(h->kind);
    if (!x) return false;
    float cm, front = -4.5f, low = brute_press(x, v3(0.f, -7.5f, -11.7f)).c[2] - 1.2f, lean = (-6.f - low) / (8.f - front);
    V3 at = cast_place(h, b, &cm);
    out[0] = lean;
    out[1] = at.c[2] + low * cm + lean * (y - at.c[1] - front * cm);
    return true;
}

// ---- tusks
static V3s along(Mem *m, const HeadCast *c, Ids line) {
    Ids all = cage_chain(m, &c->base->nets, line);
    V3s out = {0};
    SIZED(m, out, all.n);
    for (size_t i = 0; i < all.n; i++) AT(out, i) = AT(c->at, AT(all, i));
    return out;
}
static Ids lip_row(Mem *m, const BustBase *b, const char *r, int from, int to) {
    Ids out = {0};
    for (int k = from; k < to; k++) { char name[8]; snprintf(name, sizeof name, "%s%d", r, k); PUSH(m, out, (uint32_t)bust_point(b, name)); }
    return out;
}
static V3 by_side(V3s l, float x) {
    V3 best = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < l.n; i++) if (!i || rank(fabsf(AT(l, i).c[0] - x)) < rank(fabsf(best.c[0] - x))) best = AT(l, i);
    return best;
}
/// A curve through five places.
static V3 curve(const V3 line[5], float t) {
    float u = withinf(t, 0.f, 1.f) * 4.f;
    int k = (int)place((double)u);
    k = k < 3 ? k : 3;
    V3 a = line[k ? k - 1 : 0], b = line[k], c = line[k + 1], d = line[k + 2 < 5 ? k + 2 : 4], o;
    t = u - (float)k;
    for (int i = 0; i < 3; i++) {
        float p0 = a.c[i], p1 = b.c[i], p2 = c.c[i], p3 = d.c[i];
        o.c[i] = 0.5f * (2.f * p1 + (p2 - p0) * t + (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * t * t + (3.f * p1 - p0 - 3.f * p2 + p3) * t * t * t);
    }
    return o;
}
#define TRI(s, a, b, c) PUSH(m, (s)->tris, ((Tri){{a, b, c}}))
/// Out of the gum behind the lower lip, between the lips, and up before the upper one.
bool snout_tusk(Mem *m, const HumanRecipe *h, const HeadCast *c, float cm, Rind *s) {
    const Brute *brute = brute_of(h->kind);
    if (!brute || brute->tusk[0] <= 0.f) return false;
    const float *x = brute->tusk;
    const BustBase *b = c->base;
    *s = (Rind){0};
    V3s bite = along(m, c, b->has_chains ? b->line[1] : lip_row(m, b, "Lb", 5, 11)), over = along(m, c, b->has_chains ? b->red[0] : lip_row(m, b, "Ld", 0, 6));
    float far = 0.f;
    for (size_t i = 0; i < bite.n; i++) far = mostf(far, AT(bite, i).c[0]);
    far *= x[2];
    // Where the lips bite there, and the front of the upper one.
    V3 at = by_side(bite, far), up = by_side(over, far);
    float r = x[1] * cm, front = leastf(up.c[1], at.c[1]);
    V3 line[5] = {
        v3(at.c[0] * 0.90f, at.c[1] + 1.25f * cm, at.c[2] - 1.35f * cm),
        v3(at.c[0] * 0.95f, at.c[1] + 0.45f * cm, at.c[2] - 0.55f * cm),
        v3(at.c[0], lerp(at, v3(0.f, front, 0.f), 0.7f).c[1] - 0.20f * r, at.c[2] + 0.12f * cm),
        v3(at.c[0] + 0.45f * x[3] * x[0] * cm, front - 0.95f * r, at.c[2] + 0.45f * x[0] * cm),
        v3(at.c[0] + 0.80f * x[3] * x[0] * cm, front - 0.70f * r, at.c[2] + x[0] * cm),
    };
    // RingList round a curve through them, drawn to a point that is a little worn.
    enum { N = 14, M = 10 };
    for (int i = 0; i < N; i++) {
        float t = (float)i / (float)N;
        V3 p = curve(line, t), way = unit(sub(curve(line, t + 0.02f), curve(line, t - 0.02f))), side = unit(cross(way, v3(0.f, 1.f, 0.05f))), out = cross(side, way);
        float wide = r * (t < 0.5f ? mix(0.92f, 1.f, t * 2.f) : powf(mostf(1.f - powf((t - 0.5f) / 0.5f, 1.7f), 0.f), 0.75f) * 0.93f + 0.07f);
        for (int j = 0; j < M; j++) { float turn = (float)j / (float)M * TAU_, sn = sinf(turn), cs = cosf(turn); PUSH(m, s->at, add(p, add(mul(side, wide * cs), mul(out, wide * 0.92f * sn)))); }
    }
    uint32_t end = (uint32_t)s->at.n;
    PUSH(m, s->at, curve(line, 1.f));
    PUSH(m, s->at, add(curve(line, 0.f), mul(sub(curve(line, 0.f), curve(line, 0.04f)), 0.5f)));
    for (uint32_t j = 0; j < M; j++) {
        uint32_t k = (j + 1) % M;
        for (uint32_t i = 0; i < N - 1; i++) { TRI(s, i * M + j, i * M + k, (i + 1) * M + k); TRI(s, i * M + j, (i + 1) * M + k, (i + 1) * M + j); }
        TRI(s, (N - 1) * M + j, (N - 1) * M + k, end);
        TRI(s, k, j, end + 1);
    }
    // Faces out, whichever way it was wound.
    float vol = -0.f;
    for (size_t i = 0; i < s->tris.n; i++) { Tri t = AT(s->tris, i); vol += dot(sub(AT(s->at, t.v[0]), line[2]), cross(sub(AT(s->at, t.v[1]), line[2]), sub(AT(s->at, t.v[2]), line[2]))); }
    if (vol < 0.f) for (size_t i = 0; i < s->tris.n; i++) { Tri *t = &AT(s->tris, i); uint32_t was = t->v[1]; t->v[1] = t->v[2]; t->v[2] = was; }
    return true;
}
typedef struct { V3 mid, u, v; } Oval;
static Oval oval(const Rind *t, size_t i) {
    const V3 *p = SPAN(t->at, i * 10, 10);
    V3 mid = v3(0.f, 0.f, 0.f);
    for (int k = 0; k < 10; k++) mid = add(mid, p[k]);
    mid = mul(mid, 1.f / 10.f);
    float turn = 2.f / 10.f * TAU_, sn = sinf(turn), cs = cosf(turn);
    V3 u = sub(p[0], mid);
    return (Oval){mid, u, mul(sub(sub(p[2], mid), mul(u, cs)), 1.f / sn)};
}
bool snout_socket(Mem *m, const HumanRecipe *h, const HeadCast *c, float cm, Rind *s) {
    // About the tusk's own first rings, wider: from under the lip's edge, over a swollen roll, to a rim that lies close round it.
    static const float ROWS[8][2] = {{4.f, 0.05f}, {5.4f, 0.22f}, {6.3f, 0.33f}, {6.9f, 0.36f}, {7.4f, 0.31f}, {7.75f, 0.21f}, {7.95f, 0.09f}, {7.9f, -0.08f}};
    enum { M = 20 };
    Rind t;
    if (!snout_tusk(m, h, c, cm, &t)) return false;
    float r = brute_of(h->kind)->tusk[1] * cm;
    *s = (Rind){0};
    for (int n = 0; n < 8; n++) {
        size_t k = place((double)ROWS[n][0]);
        float f = ROWS[n][0] - (float)k;
        Oval a = oval(&t, k), b = oval(&t, k + 1);
        V3 o = lerp(a.mid, b.mid, f), u = lerp(a.u, b.u, f), v = lerp(a.v, b.v, f);
        for (int j = 0; j < M; j++) {
            // No swelling is even all round.
            float turn = (float)j / (float)M * TAU_;
            V3 p = add(mul(u, cosf(turn)), mul(v, sinf(turn)));
            PUSH(m, s->at, add(o, add(p, mul(unit(p), r * ROWS[n][1] * (1.f + 0.20f * sinf(2.f * turn + (float)n * 0.3f) + 0.13f * sinf(5.f * turn + 1.f))))));
        }
    }
    // Wound as the tusk is.
    bool same = AT(t.tris, 0).v[1] == 1;
    for (uint32_t n = 0; n < 7; n++) for (uint32_t j = 0; j < M; j++) {
        uint32_t k = (j + 1) % M, a = n * M + j, b = n * M + k, d = (n + 1) * M + k, e = (n + 1) * M + j;
        if (same) { TRI(s, a, b, d); TRI(s, a, d, e); } else { TRI(s, a, d, b); TRI(s, a, e, d); }
    }
    return true;
}
