// A person made whole in one call: a skin over an anatomy with a face that opens its eyes and mouth, weights that suit each joint, and shapes
// for its face. The C of src/rig/human/mod.rs.
#include <stdio.h>
#include "human/head.h"
#include "human/speak.h"

/// The plane head and body part at: how far over it a place is. low: that of one made of the field, cut lower. rise: how fast it goes up at the
/// sides, where the shoulders of one with hardly a neck stand up to its jaw: a level one ran out over them, in a corner and a fold.
typedef struct { float z, drop, lean, neck_y, slope_from, throat, s, rise; bool low, brute; } Parting;
static float at_neck(const void *of, V3 p) {
    const Parting *c = of;
    float x = p.c[2] - c->z, side = fabsf(p.c[0]);
    x -= c->low ? 1.1f * mostf(side - c->slope_from, 0.f) : c->lean * (p.c[1] - c->neck_y) + (c->brute ? 1.1f * mostf(side - 0.15f * c->s, 0.f) : c->rise * mostf(side - c->slope_from, 0.f));
    return x + (c->drop > 0.f ? withinf(1.5f * (c->throat - p.c[1]), 0.f, c->drop) : 0.f);
}

/// How long an edge of the skin should be at a place, before it is made to suit a number of triangles: a middle, how far round it, and the
/// size there, larger further off.
typedef struct { V3 at; float r, size; } SizeSpot;
LIST(SizeSpot, SizeSpots);
/// most: the size away from all of them. folds: it has rolls of flesh, with creases between them. rim: how far apart the points of the head's
/// rim are, which the skin's next to it begin with.
typedef struct { const FleshField *f; float s, most, rim; SizeSpots spots; bool folds; } Sizes;
static float size_at(const Sizes *z, V3 p, float off) {
    V3 q = v3(fabsf(p.c[0]), p.c[1], p.c[2]);
    float h = z->most * z->s;
    for (size_t i = 0; i < z->spots.n; i++) { const SizeSpot *a = &AT(z->spots, i); h = leastf(h, a->size + 0.22f * mostf(len(sub(q, a->at)) - a->r, 0.f)); }
    // Fingers and what the recipe added are thinner than their place says.
    float thin = flesh_from_part(z->f, q, PART_BIT(PART_OWN));
    h = leastf(h, 0.010f * z->s + 0.3f * mostf(thin, 0.f));
    if (z->rim > 0.f) h = leastf(h, 1.2f * z->rim + 0.4f * off);
    return z->folds ? leastf(h, 0.0060f * z->s + 0.30f * flesh_crease(z->f, q)) : h;
}

/// All that the cuts, the sizes and the loops over points ask of the body being made.
typedef struct {
    Parting neck;
    const FleshField *f, *bare;
    V3 hand_at, long_, wrist;
    float foot_z, reach, cell, fc, nc, hc, s;
    bool headed, armed, legged, caged;
    Sizes sizes;
    float wide[3], by[4];
    bool is[4];
    const Map3 *stay;
} Body;
static float at_hand(const Body *b, V3 p) { return dot(sub(p, b->hand_at), b->long_); }
static float at_foot(const Body *b, V3 p) { return b->foot_z - p.c[2]; }
/// Its rim is looked for about the wrist alone: under a long arm the same plane goes on through the ankle's.
static float at_wrist(const Body *b, V3 p) { return b->armed && len(sub(p, b->wrist)) < b->reach ? at_hand(b, p) : -1.f; }
static float along(const Body *b, int k, V3 p) { return k == 0 ? at_neck(&b->neck, p) : k == 1 ? at_wrist(b, p) : at_foot(b, p); }
#define ASK(name, says) static float name(const void *of, V3 p) { const Body *b = of; return says; }
#define ARMS (PART_BIT(PART_ARM) | PART_BIT(PART_FINGER))
static float own_side(const void *of, V3 p) { (void)of; return p.c[0]; }
ASK(under_neck, -at_neck(&b->neck, p) - b->cell * 0.6f)
ASK(over_foot, -at_foot(b, p) - b->cell * 0.5f)
// The plane at the wrist cuts the arm alone, not the leg it would pass.
ASK(before_hand, flesh_from_part(b->f, p, ARMS) < flesh_from_part(b->f, p, PART_ALL & ~(ARMS | PART_BIT(PART_WHOLE))) ? -at_hand(b, p) - b->cell * 0.5f : b->s)
ASK(over_neck, at_neck(&b->neck, p) - b->hc * 0.6f)
ASK(on_hand, at_hand(b, p) - b->fc * 0.6f)
ASK(on_foot, at_foot(b, p) - b->nc * 0.6f)
ASK(wrist_cut, at_wrist(b, p))
ASK(foot_cut, at_foot(b, p))
ASK(plain_size, size_at(&b->sizes, p, 0.f))
ASK(neck_line, p.c[0] < 0.13f * b->s ? at_neck(&b->neck, p) : NAN)
typedef struct { const Body *b; float by; } SizeBy;
static float part_size(const void *of, V3 p) { const SizeBy *x = of; return size_at(&x->b->sizes, p, 0.f) * x->by; }
/// Along the seams a size runs from the one's to the other's.
static float seam_size(const void *of, V3 p) {
    static const int WITH[3] = {3, 1, 2};
    const Body *b = of;
    float to = b->by[0];
    for (int k = 0; k < 3; k++) if (b->is[WITH[k]]) to += (b->by[WITH[k]] - to) * easef(leastf(along(b, k, p), 1.f) / b->wide[k] * 0.5f + 0.5f);
    return size_at(&b->sizes, p, b->headed ? fabsf(at_neck(&b->neck, p)) : 0.f) * to;
}
/// Head and body part along edges. A head from the cage has every point of its rim, so none of them goes, not even into the next one.
static bool stays(const void *of, V3 p, V3 q) {
    const Body *b = of;
    if (b->caged) return p.c[0] == q.c[0] && p.c[1] == q.c[1] && p.c[2] == q.c[2] && map_get3(b->stay, p) != UINT32_MAX;
    return b->headed && p.c[0] < 0.13f * b->s && q.c[0] < 0.13f * b->s && fabsf(at_neck(&b->neck, p)) < 1e-4f && fabsf(at_neck(&b->neck, q)) < 1e-4f;
}
static float off_cast(const void *of, V3 p) { return cast_off(of, p); }

/// What of a body's triangles is whose: of all the head's, and of the rest the hands' and the feet's.
typedef struct { float head, hand, foot; } TriShares;
static TriShares shares_of(uint32_t tris, bool folds) {
    // By how large the parts of a usual body are where each has triangles as large as its place asks for.
    static const float LINE[10][4] = {{4e3f, 0.443f, 0.266f, 0.218f}, {6e3f, 0.40f, 0.266f, 0.218f}, {8e3f, 0.417f, 0.266f, 0.218f}, {12e3f, 0.47f, 0.266f, 0.217f}, {16e3f, 0.474f, 0.292f, 0.235f}, {25e3f, 0.476f, 0.332f, 0.261f}, {40e3f, 0.36f, 0.33f, 0.244f}, {60e3f, 0.335f, 0.33f, 0.244f}, {120e3f, 0.32f, 0.242f, 0.244f}, {160e3f, 0.317f, 0.178f, 0.181f}};
    float x = withinf((float)tris, LINE[0][0], LINE[9][0]);
    int i = 1;
    while (i < 9 && !(x < LINE[i][0])) i++;
    const float *a = LINE[i - 1], *b = LINE[i];
    float t = logf(x / a[0]) / logf(b[0] / a[0]), o[3];
    for (int k = 0; k < 3; k++) o[k] = a[k + 1] + (b[k + 1] - a[k + 1]) * t;
    // Rolls of flesh with creases between them take more than a smooth trunk.
    float k = folds ? 0.62f : 1.f;
    return (TriShares){o[0], o[1] * k, o[2] * k};
}
/// How much a figure of so many triangles spends on what is small: 0 in the smallest, 1 where they are plenty.
static float plenty(uint32_t tris) { return withinf(((float)tris - 5e3f) / 9e3f, 0.f, 1.f); }
uint32_t whole_fringe(uint32_t tris) { return 130 + (uint32_t)place((double)(470.f * plenty(tris) + 430.f * withinf(((float)tris - 14e3f) / 2e4f, 0.f, 1.f))); }

RHumanFace whole_face(Mem *m, const HeadLore *l, const HumanRecipe *h, SkelBones b, unsigned threads) {
    if (cast_caged(h)) return cast_face(m, l, h, b, threads);
    BodyMake make = {.m = m, .threads = threads, .part = part_of(PART_HEAD)};
    return mien_pieces(&make, h, b);
}
static bool same_v(V3 a, V3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
static bool close_to(V3 a, V3 b) { return len(sub(a, b)) < 1e-4f; }
const char *whole_twinned(Mem *m, HumanMores more, const char *whose) {
    for (size_t i = 0; i < more.n; i++) {
        const HumanMore *x = &AT(more, i);
        bool has = false;
        for (size_t j = 0; j < more.n && !has; j++) {
            const HumanMore *y = &AT(more, j);
            if (!same_v(y->r, x->r) || x->is_bar != y->is_bar) continue;
            has = x->is_bar ? close_to(over_x(x->bar[0]), y->bar[0]) && close_to(over_x(x->bar[1]), y->bar[1]) : close_to(over_x(x->at), y->at);
        }
        if (!has) return rig_words(m, "what is added to %s body has to be on both sides (both=True), or in the middle at x = 0: the skin is made of one half and its mirror. Add one-sided things as solids, f.add(...)", whose);
    }
    return NULL;
}
WholeFound whole_found(Mem *m, HumanGroups parts) {
    WholeFound out = {0};
    for (uint32_t k = 0; k < parts.n; k++) {
        const HumanGroup *g = &AT(parts, k);
        for (uint32_t v = 0; v < g->at.n; v++) {
            if (map_get3(&out.at, AT(g->at, v)) != UINT32_MAX) continue;
            map_set3(m, &out.at, AT(g->at, v), (uint32_t)out.found.n);
            PUSH(m, out.found, ((Edge){{k, v}}));
        }
    }
    return out;
}
/// What a neck that does not close says: what hangs over it is what the recipe can change.
static const char *neck_fault(Mem *m, const HumanRecipe *h, const char *e) {
    static const char *const OVER[5] = {"chins", "jowls", "neck", "cheeks", "all"};
    const char *all = NULL;
    uint32_t line = 0;
    for (size_t i = 0; i < h->fat.n; i++) for (int k = 0; k < 5; k++) if (!strcmp(AT(h->fat, i).at, OVER[k])) {
        const char *q = rig_quoted(m, OVER[k]);
        all = all ? rig_words(m, "%s and %s", all, q) : q;
        line = AT(h->fat, i).line;
    }
    if (all) return rig_words(m, "neck: %s: what fat() at line %u hangs there runs over where head and body join: leave out %s", e, line, all);
    return rig_words(m, "neck: %s: this body's neck=, head=, shoulders= or weight= is too far from its kind's usual", e);
}

/// A body whose skin hangs on the bones it has: what a bone it is made without held, the next one toward its middle holds.
static void pared(Mem *m, Human *out, const HumanRecipe *h) {
    const char *why;
    SkelBones bones;
    if (!h->without.n || !human_bones(m, h, &bones, &why)) return;
    Ids to = {0};
    for (size_t j = 0; j < out->names.n; j++) {
        size_t i = j;
        while (i < bones.n && !human_keeps(h, AT(bones, i).name) && AT(bones, i).on) {
            const char *up = AT(bones, i).on;
            size_t k = 0;
            while (k < out->names.n && strcmp(AT(out->names, k), up)) k++;
            if (k == out->names.n || k == i || !strcmp(AT(bones, i).name, up)) break;
            i = k;
        }
        PUSH(m, to, (uint32_t)i);
    }
    for (size_t g = 0; g < out->parts.n; g++) {
        SharesList hang = AT(out->parts, g).hang;
        for (size_t v = 0; v < hang.n; v++) {
            Shares *w = &AT(hang, v);
            size_t n = 0;
            for (size_t i = 0; i < w->n; i++) {
                uint16_t b = (uint16_t)AT(to, AT(*w, i).bone);
                float by = AT(*w, i).by;
                size_t k = 0;
                while (k < n && AT(*w, k).bone != b) k++;
                if (k < n) AT(*w, k).by += by;
                else AT(*w, n++) = (Share){b, by};
            }
            w->n = n;
        }
    }
    // Names it has no bone for are of none of its points; the first stands in for them.
    const char *first = AT(out->names, 0);
    for (size_t i = 0; i < out->names.n; i++) if (!human_keeps(h, AT(out->names, i))) AT(out->names, i) = first;
}

typedef struct { bool is; Carried by; } Held;
LIST(Held, Helds);
/// What the loops over the finished half's points and the whole's know.
typedef struct {
    const Body *b;
    const HeadCast *cast;
    const HeadNear *near;
    size_t lumps, n;            // where what the recipe melted into the head begins; how many points the left half has
    Ids own, twin;
    Helds on_lump;
    V3s at, up;
    MienMarks marks;
    float cm;
    const Uneven *uneven;
} Points;
static size_t of_left(const Points *o, size_t v) { return v < o->n ? v : AT(o->twin, v); }
static uint32_t own_of(const Points *o, size_t v) { return v < o->own.n ? AT(o->own, v) : UINT32_MAX; }
/// The other half's: a place or a way of the left, mirrored.
static V3 mirrored(const Points *o, size_t v, V3 p) { return v >= o->n ? over_x(p) : p; }
static V3 slope_at(const Points *o, size_t v, V3 p) { return unit(flesh_slope(v < o->lumps ? o->b->bare : o->b->f, p, 0.0006f * o->b->s)); }
static void face_some(void *of, size_t from, size_t to) {
    const Points *o = of;
    const HeadCast *c = o->cast;
    for (size_t v = from; v < to; v++) {
        V3 p = AT(o->at, v);
        uint32_t k = own_of(o, v);
        // A lump's rim faces as the skin it comes out of, so that the light runs on over it.
        if (c && v >= o->lumps && v - o->lumps < o->on_lump.n && AT(o->on_lump, v - o->lumps).is) {
            float off = easef((cast_off(c, p) / o->cm + 0.05f) / 0.45f);
            if (off < 1.f) { AT(o->up, v) = unit(lerp(skull_carried(&AT(o->on_lump, v - o->lumps).by, c->up), slope_at(o, v, p), off)); continue; }
        }
        if (!c || k == UINT32_MAX) { AT(o->up, v) = slope_at(o, v, p); continue; }
        V3 u = AT(c->up, k);
        float neck = AT(c->is, 4 * (size_t)k + 1);
        AT(o->up, v) = neck < 0.02f ? u : unit(lerp(u, slope_at(o, v, p), easef(neck)));
    }
}
static void nudge_some(void *of, size_t from, size_t to) { const Points *o = of; for (size_t v = from; v < to; v++) AT(o->at, v) = uneven_on(o->uneven, AT(o->at, v)); }
static void nudge_up(void *of, size_t from, size_t to) { const Points *o = of; for (size_t v = from; v < to; v++) AT(o->up, v) = uneven_up(o->uneven, AT(o->at, v), AT(o->up, v)); }
static void nudge(const Uneven *u, V3s at, unsigned threads) { Points o = {.uneven = u, .at = at}; if (u) share(at.n, 1024, threads, nudge_some, &o); }

/// A piece of the body that is not skin, for `aside`.
typedef struct { Rind s; const char *mat; bool both, has_down; float down; const V3s *with, *usual; const V2s *uv; } Aside;     // usual: the tongue's points on the usual head
typedef struct { Mem *m; unsigned threads; const HumanRecipe *h; const RHumanFace *face; const HeadNear *near; const Uneven *uneven; uint16_t head_bone; Human *out; bool close; } AsideTo;
static bool still_way(const char *name) { size_t l = strlen(name); if (l > 1 && name[l - 2] == '_' && (name[l - 1] == 'l' || name[l - 1] == 'r')) l -= 2; return (l == 5 && !memcmp(name, "blink", 5)) || (l == 6 && !memcmp(name, "squint", 6)); }
static void hung_on(Mem *m, HumanGroup *g, uint16_t bone) {
    SIZED(m, g->hang, g->at.n);
    for (size_t v = 0; v < g->at.n; v++) { AT(g->hang, v) = (Shares){0}; PUSH(m, AT(g->hang, v), ((Share){bone, 1.f})); }
}
/// The ball of an eye and the clear skin before it, which stay and turn as one.
static bool of_eye(const char *mat) { return !strcmp(mat, "Eye") || globe_is_clear(mat); }
static void lay_aside(const AsideTo *t, Aside x) {
    Mem *m = t->m;
    size_t n = x.s.at.n;
    Ids twin = x.both ? rind_mirror_apart(m, &x.s) : rind_mirror(m, &x.s);
    if (!x.s.tris.n) return;
    HumanGroup g = {.at = x.s.at, .tris = x.s.tris};
#define LID(v) (v < n ? AT(*x.with, v) : over_x(AT(*x.with, AT(twin, v))))
    // What lies on the skin goes with it, a lash with the lid it grows from, turned as the lid turns.
    bool with_skin = t->near && (!strcmp(x.mat, "Hair") || !strcmp(x.mat, "EyeWater") || (!strcmp(x.mat, "Mouth") && !x.has_down));
    Helds held = {0};
    if (with_skin) { SIZED(m, held, g.at.n); for (size_t v = 0; v < g.at.n; v++) { Held *k = &AT(held, v); *k = (Held){0}; k->is = beside_held(t->near, x.with ? LID(v) : AT(g.at, v), &k->by); } }
    for (size_t i = 0; i < t->h->shapes.n; i++) {
        HumanMove move = {.name = AT(t->h->shapes, i)};
        SIZED(m, move.by, g.at.n);
        // Eyes stay; teeth and tongue go with the jaw alone.
        int said = speak_shape(move.name);
        bool still = of_eye(x.mat) || (x.has_down && strcmp(move.name, "jaw_open") && said < 0);
        for (size_t v = 0; v < g.at.n; v++) {
            V3 p = AT(g.at, v), d = v3(0.f, 0.f, 0.f);
            float yaw, up;
            if (still && t->close && of_eye(x.mat) && speak_look(said, p.c[0] > 0.f, &yaw, &up)) {
                V3 mid = p.c[0] > 0.f ? t->face->eye : over_x(t->face->eye), o = sub(p, mid);
                AT(move.by, v) = sub(quat_turn(quat_mul(quat_axis(v3(0.f, 0.f, 1.f), to_radians(yaw)), quat_axis(v3(1.f, 0.f, 0.f), to_radians(-up))), o), o);
                continue;
            }
            if (still) { AT(move.by, v) = d; continue; }
            if (said >= 0 && x.has_down) {
                V3 q = facial_cm(t->face, v < n ? p : over_x(p));
                d = mul(speak_inside(v < n ? said : speak_twin(said), q, x.down, x.usual ? &AT(*x.usual, v < n ? v : AT(twin, v)) : NULL, skull_scanned(t->h) ? SPEAK_JAW : 1.30f * t->face->jaw, facial_cm(t->face, t->face->hinge)), t->face->cm);
                if (v >= n) d = over_x(d);
            } else if (with_skin) {
                d = beside_moved(t->near, move.name, AT(held, v).is ? &AT(held, v).by : NULL, p.c[0]);
                if (x.with && still_way(move.name)) {
                    float a = -withinf(d.c[2] / t->face->lid, -1.2f, 1.2f), sn = sinf(a), cs = cosf(a);
                    V3 o = sub(p, LID(v));
                    d = add(d, sub(v3(o.c[0], o.c[1] * cs + o.c[2] * sn, o.c[2] * cs - o.c[1] * sn), o));
                }
            } else {
                MienMark mark = {.has_lid = x.with != NULL, .has_inside = x.has_down, .inside = x.down};
                if (x.with) mark.lid = LID(v);
                d = mien_moved(t->face, move.name, p, &mark);
            }
            AT(move.by, v) = d;
        }
        PUSH(m, g.moves, move);
    }
#undef LID
    for (size_t v = 0; x.uv && v < g.at.n; v++) PUSH(m, g.uv, AT(*x.uv, v % n));
    if (!of_eye(x.mat)) nudge(t->uneven, g.at, t->threads);
    SIZED(m, g.mats, g.tris.n);
    FILL(g.mats, x.mat);
    SIZED(m, g.up, g.at.n);
    FILL(g.up, v3(0.f, 0.f, 0.f));
    // A tooth is round at its edges, however few its triangles.
    if (t->close && (x.usual || !strcmp(x.mat, "Teeth"))) { V3s up = cage_normals(m, g.at, g.tris); copy(g.up.p, up.p, g.up.n * sizeof *g.up.p); }
    hung_on(m, &g, t->head_bone);
    PUSH(m, t->out->parts, g);
}

static HeadCast *cast_kept(Mem *m, HeadCast c) { size_t cap = 0; HeadCast *k = mem_grow(m, NULL, &cap, 1, sizeof *k); *k = c; return k; }
static void no_molds(Fleshes *p) { size_t n = 0; for (size_t i = 0; i < p->n; i++) if (AT(*p, i).shape.is != SHAPE_MOLD) AT(*p, n++) = AT(*p, i); p->n = n; }
static FleshShape egg_shape(V3 at, V3 r) { Form f = {.is = FORM_EGG, .a = at, .b = r}; grow_rows(d3(0., 0., 0.), f.turn); return as_form(f); }
static RindRoom room_of(V3 lo, V3 hi, float cell) { return (RindRoom){v3(-2.f * cell, lo.c[1], lo.c[2]), {{{1.f, 0.f, 0.f}}, {{0.f, 1.f, 0.f}}, {{0.f, 0.f, 1.f}}}, v3(hi.c[0] + 2.f * cell, hi.c[1] - lo.c[1], hi.c[2] - lo.c[2]), cell}; }
typedef struct { uint32_t piece; const char *mat; } Stuff;
LIST(Stuff, Stuffs);

/// Where the skin's triangles are to be small.
static void small_spots(Mem *m, Body *o, const HumanRecipe *h, SkelBones b, const RHumanFace *face, float k, unsigned threads) {
    SizeSpots *all = &o->sizes.spots;
    float cm = face->cm, s = o->s;
    V3 e = face->eye, ankle = body_bone(b, "foot_l"), elbow = body_bone(b, "lowerarm_l");
#define SPOT_AT(at, r, size) PUSH(m, *all, ((SizeSpot){at, r, size}))
#define P(x, y, z) add(face->at, v3((x) * cm, (y) * cm, (z) * cm))
    if (!o->caged) {
        SPOT_AT(add(e, v3(0.f, -face->lid * 0.8f, 0.f)), face->lid * 1.0f, 0.21f * cm);
        SPOT_AT(face->mouth.c[1], 1.3f * cm, 0.19f * cm);
        SPOT_AT(face->mouth.c[0], 0.8f * cm, 0.19f * cm);
        SPOT_AT(add(face->nose, v3(0.5f * cm, 0.7f * cm, -0.3f * cm)), 1.3f * cm, 0.32f * cm);
        SPOT_AT(P(3.0f, -7.5f, -3.f), 6.0f * cm, 0.62f * cm);
        SPOT_AT(P(0.f, 0.5f, 2.f), 12.f * cm, 1.15f * cm);
    }
    SPOT_AT(add(o->wrist, mul(o->long_, 0.045f * k)), 0.045f * k, 0.0066f * k);
    SPOT_AT(o->wrist, 0.03f * k, 0.0085f * k);
    SPOT_AT(add(body_bone(b, "ball_l"), v3(0.f, -0.01f * s, 0.f)), 0.055f * s, 0.0085f * s);
    SPOT_AT(ankle, 0.08f * s, 0.0115f * s);
    // An elbow bends as far as a knee and is half as thick: its outline has corners unless its loops are close.
    if (h->tris > 25000) SPOT_AT(elbow, 0.045f * s, 0.0088f * s); else SPOT_AT(elbow, 0.03f * s, 0.0125f * s);
    SPOT_AT(body_bone(b, "calf_l"), 0.04f * s, 0.015f * s);
    SPOT_AT(body_bone(b, "upperarm_l"), 0.05f * s, 0.017f * s);
    // A collar bone is a ridge of a centimetre: on triangles of two it was a row of dents.
    if (o->armed && body_moulded(h) && h->tris > 25000) for (int i = 0; i < 5; i++) SPOT_AT(flesh_onto(o->bare, body_collar(b, 0.1f + 0.2f * (float)i), 0.002f * s, 0.06f * s, 6), 0.018f * s, 0.0085f * s);
    if (!o->caged) for (int i = 0; i < 4; i++) {
        static const float T[4] = {0.f, 0.35f, 0.7f, 1.f};
        SPOT_AT(P(facial_cm(face, face->ear).c[0] + 0.9f, 2.2f, (-2.6f + 5.4f * T[i]) * face->ear_size), 0.9f * cm * face->ear_size, 0.34f * cm);
    }
    for (int n = 0; n < 5; n++) for (int i = 1; i <= 3; i++) { char name[24]; snprintf(name, sizeof name, "%.12s_0%d_l", hand_NAMES[n], i); SPOT_AT(body_bone(b, name), 0.016f * k, 0.0048f * k); }
    // The ends of digits are the roundest there is of a body, and between two toes the narrowest.
    Digits digits = hand_digits(h, b);
    for (int i = 0; i < 5; i++) { const Digit *d = &digits.c[i]; SPOT_AT(add(d->at[3], mul(unit(sub(d->at[2], d->at[3])), 0.005f * k)), 0.006f * k, (h->tris > 25000 ? 0.0028f : 0.0034f) * k); }
    FootFrame toes = foot_frame(m, h, b, s, threads);
    for (int i = 0; i < 5; i++) for (int j = 1; j < 4; j++) SPOT_AT(toes.toes[i][j], 0.013f * toes.k, (i == 0 ? h->tris > 60000 ? 0.0044f : 0.0052f : 0.0040f) * toes.k);
    // The two sides of the ball, which are its outline from above; and in a body made to be baked, the cords on its back.
    static const float BALL[5][6] = {{-0.040f, -0.094f, 0.018f, 0.014f, 0.0068f, 0}, {0.042f, -0.068f, 0.014f, 0.012f, 0.0068f, 0}, {0.001f, 0.074f, 0.026f, 0.018f, 0.0105f, 0}, {0.002f, -0.052f, 0.045f, 0.045f, 0.0055f, 1}, {0.001f, 0.080f, 0.028f, 0.022f, 0.0075f, 1}};
    for (int i = 0; i < 5; i++) { const float *q = BALL[i]; if (q[5] == 0.f || h->tris > 60000) SPOT_AT(foot_place(&toes, v3(q[0], q[1], q[2])), q[3] * toes.k, q[4] * toes.k); }
    for (int i = 0; i < 4; i++) for (int j = 1; j < 4; j++) SPOT_AT(mul(add(toes.toes[i][j], toes.toes[i + 1][j]), 0.5f), 0.005f * toes.k, 0.0030f * toes.k);
#undef SPOT_AT
#undef P
    // A body of few triangles is one seen from afar: its fingers and toes do not take what its back needs.
    float far = withinf(sqrtf(22000.f / (float)h->tris), 1.f, 1.3f);
    for (size_t i = 0; i < all->n; i++) { SizeSpot *x = &AT(*all, i); if (x->at.c[2] < ankle.c[2] + 0.03f * s || (o->armed && x->at.c[0] > o->wrist.c[0] - 0.04f * s)) x->size *= far; }
}

/// Of a usual person: how high up the neck head and body part, and how the parting rises to the sides.
static Parting parting_of(const HumanRecipe *h, SkelBones b, const FleshField *body, float s) {
    V3 neck = body_bone(b, "neck_01"), skull = body_bone(b, "head"); float cm, wide = 0.f;
    cast_place(h, b, &cm);
    Parting o = {.lean = 0.2f, .neck_y = body_bone(b, "neck_02").c[1], .slope_from = 0.05f * s, .throat = neck.c[1] - 0.045f * s, .s = s};
    o.z = neck.c[2] + (skull.c[2] - neck.c[2]) * cast_parting(b, body, cm, &wide);
    o.rise = 0.9f * easef((wide - 7.8f) / 2.f);
    return o;
}
bool whole_like(Mem *m, const HeadLore *l, const HumanRecipe *h, unsigned threads, WholeLike *out, const char **why) {
    *out = (WholeLike){0};
    if (!body_moulded(h) || !cast_caged(h) || h->without.n || h->fat.n || h->weight > 1.) { *why = "a body that is not made as people usually are has no points like theirs"; return false; }
    if (!human_bones(m, h, &out->bones, why)) return false;
    Mem own; mem_open(&own);
    Mould skin = mould_new(m, h, out->bones, threads);
    // Of the skin as it was laid out, not made rounder: only where the neck runs is asked of it.
    Tris flat = {0}; Fleshes one = {0};
    for (size_t i = 0; i < skin.faces.n; i++) { const uint32_t *f = AT(skin.faces, i).v; PUSH(&own, flat, (Tri){{f[0], f[1], f[2]}}); PUSH(&own, flat, (Tri){{f[0], f[2], f[3]}}); }
    PUSH(&own, one, flesh_new(as_stand(flesh_stand_new(&own, skin.at, flat, skin.fine, 0.024f * body_scale(out->bones), threads)), flesh_join(0.f), part_of(PART_WHOLE)));
    const FleshField body = flesh_field(&own, one, threads);
    const Parting neck = parting_of(h, out->bones, &body, body_scale(out->bones));
    HeadCast head = cast_new(m, l, h, out->bones, &body, (PlaceNumber){at_neck, &neck}, &(ChinHeavy){0}, threads);
    out->skin = skin.at; out->faces = skin.faces; out->head = head.at; out->is = head.is; out->cm = head.cm;
    out->tris = cast_tris(m, &head, SIZE_MAX / 4);
    out->face = cast_face(m, l, h, out->bones, threads);
    for (size_t i = 0; i < skin.at.n; i++) PUSH(m, out->under, at_neck(&neck, AT(skin.at, i)) < 0.f);
    out->odd = uneven_new(h, &out->face, &out->uneven);
    mem_close(&own);
    return true;
}
bool whole_make(Mem *m, const HeadLore *l, const HumanRecipe *h, HumanMores more, unsigned threads, Human *out, const char **why) { return whole_make_of(m, l, h, more, NULL, threads, out, why); }
bool whole_make_of(Mem *m, const HeadLore *l, const HumanRecipe *h, HumanMores more, StandKept *kept, unsigned threads, Human *out, const char **why) {
    SkelBones b;
    *out = (Human){0};
    if (!human_bones(m, h, &b, why)) return false;
    float s = body_scale(b);
    Words names = {0};
    for (size_t i = 0; i < b.n; i++) PUSH(m, names, AT(b, i).name);
    BodyMake make = {.m = m, .threads = threads, .pieces = body_pieces_of(m, h, b, kept, threads), .part = part_of(PART_HEAD)};
    Body o = {.s = s, .headed = human_has(h, "head"), .armed = human_has(h, "arms"), .legged = !human_lacks(h, "legs")};
    bool headed = o.headed, armed = o.armed, legged = o.legged, fat = h->weight > 1. || h->fat.n;
    // A head from the cage takes the neck's upper half with it: its rim runs round it nearly level, clear of the shoulders.
    bool caged = o.caged = headed && cast_caged(h);
    V3 neck = body_bone(b, "neck_01"), skull = body_bone(b, "head");
    float neck_y = body_bone(b, "neck_02").c[1], plane[2];
    bool brute = snout_plane(h, b, neck_y, plane);
    // One made of the field is cut lower. That cut rises away from the neck, so that a neck's slope down to the shoulder is the body's however
    // thick it is. And it falls in front of a fat one, under all its chins.
    o.neck = (Parting){.lean = brute ? plane[0] : 0.2f, .neck_y = neck_y, .slope_from = 0.05f * s, .throat = neck.c[1] - 0.045f * s, .s = s, .low = !caged, .brute = brute};
#define UP_NECK(t) (neck.c[2] + (skull.c[2] - neck.c[2]) * (t))
    FleshField body = {0};
    if (caged) body = flesh_field(m, make.pieces, threads);
    float cm, drop = fat ? 0.14f * s : 0.f;
    if (caged) cast_place(h, b, &cm);
    float wide = 0.f;
    o.neck.z = brute ? plane[1] : UP_NECK(caged ? cast_parting(b, &body, cm, &wide) : 0.42f);
    if (!brute) o.neck.rise = 0.9f * easef((wide - 7.8f) / 2.f);
    o.neck.drop = caged ? 0.f : drop;
    PlaceNumber cut = {at_neck, &o.neck};
    HeadCast *cast = NULL;
    if (caged) cast = cast_kept(m, cast_new(m, l, h, b, &body, cut, &(ChinHeavy){0}, threads));
    RHumanFace face = caged ? cast_face(m, l, h, b, threads) : mien_pieces(&make, h, b);
#define SHOWN(c) flesh_new(as_mold(&(c)->far), flesh_join(0.001f * s), part_of(PART_HEAD))
    if (fat) {
        // Flesh is laid over the head there is; then the head goes on the neck that then is, with its own chins.
        if (cast) PUSH(m, make.pieces, SHOWN(cast));
        make.pieces = fat_lay(m, h, b, &face, make.pieces, threads);
        if (caged) {
            no_molds(&make.pieces);
            // Low, so that there is a neck for its chins and rolls, and up at the sides, clear of its shoulders. One whose head hangs before
            // its shoulders keeps the slanting parting it has.
            if (!brute) { o.neck.z = UP_NECK(0.42f); o.neck.low = true; o.neck.drop = 0.f; }
            ChinHeavy heavy = cast_heavy(h);
            body = flesh_field(m, make.pieces, threads);
            cast = cast_kept(m, cast_new(m, l, h, b, &body, cut, &heavy, threads));
        }
    }
    if (cast) PUSH(m, make.pieces, SHOWN(cast));
    float neck_z = -at_neck(&o.neck, v3(0.f, neck_y, 0.f));
    if (!headed || !armed || !legged) {
        size_t n = 0;
        for (size_t i = 0; i < make.pieces.n; i++) {
            PartIs is = AT(make.pieces, i).part.is;
            if (!((!headed && is == PART_HEAD) || (!armed && (is == PART_ARM || is == PART_FINGER)) || (!legged && is == PART_LEG))) AT(make.pieces, n++) = AT(make.pieces, i);
        }
        make.pieces.n = n;
        // What it ends in is smooth, whether something is put there or not.
        make.part = part_of(PART_TRUNK);
#define END(z, wide) body_put(&make, egg_shape(v3(0.f, neck.c[1], (z) + 0.5f * s), v3((wide) * s, (wide) * s, 0.5f * s)), flesh_take(0.05f * s), false)
        if (human_lacks(h, "trunk")) END(body_bone(b, "pelvis").c[2] + 0.07f * s, 0.6f);
        else if (!headed) END(neck.c[2] + 0.015f * s, 0.13f);
        // Under the hips it is round, for a tail, a coil or smoke to begin at.
        if (!legged) body_put(&make, egg_shape(v3(0.f, neck.c[1], body_bone(b, "thigh_l").c[2] - 0.555f * s), v3(0.6f * s, 0.6f * s, 0.5f * s)), flesh_take(0.05f * s), false);
#undef END
    }
    // The legs stand apart however heavy they are.
    V3 thigh = body_bone(b, "thigh_l");
    make.part = part_of(PART_LEG);
    if (legged) body_put(&make, egg_shape(v3(0.f, thigh.c[1], thigh.c[2] - 0.40f * s), v3((brute ? 0.016f : 0.006f) * s, 0.25f * s, 0.31f * s)), flesh_take(0.012f * s), false);
    if (fat && legged) {
        // Fat ones all the way down: a slit from the fork to the feet.
        float wide = (brute ? 0.015f : 0.007f) * s, fork = thigh.c[2] - 0.075f * s;
        RingList rings = {0};
        PUSH(m, rings, ((Ring){0.f, {wide, wide, 0.22f * s, 0.22f * s}, {0.f, 0.f}, 2.f}));
        PUSH(m, rings, ((Ring){fork, {wide, wide, 0.22f * s, 0.22f * s}, {0.f, 0.f}, 2.f}));
        body_put(&make, as_limb(limb_new(m, v3(0.f, thigh.c[1], fork), v3(0.f, 0.f, -1.f), v3(1.f, 0.f, 0.f), rings, (const float[2]){0.004f * s, 0.004f * s})), flesh_take(0.008f * s), false);
    }
    Stuffs stuff = {0};
    for (size_t i = 0; i < more.n; i++) {
        const HumanMore *x = &AT(more, i);
        size_t bone = 0;
        while (bone < names.n && strcmp(AT(names, bone), x->bone)) bone++;
        if (bone == names.n) PUSH(m, names, x->bone);
        Form form = {.is = x->is_bar ? FORM_BAR : FORM_EGG};
        if (x->is_bar) { form.a = x->bar[0]; form.b = x->bar[1]; form.ra = x->r.c[0]; form.rb = x->r.c[1]; } else { form.a = x->at; form.b = x->r; copy(form.turn, x->turn, sizeof form.turn); }
        if (x->mat) PUSH(m, stuff, ((Stuff){(uint32_t)make.pieces.n, x->mat}));
        PUSH(m, make.pieces, flesh_new(as_form(form), x->hollow ? flesh_take(x->melt) : flesh_join(x->melt), (BodyPart){PART_OWN, (uint16_t)bone}));
    }
    if ((*why = whole_twinned(m, more, "a human"))) return false;
    FleshField f = flesh_field(m, make.pieces, threads), without = {0};
    if (cast && more.n) cast_sink(m, cast, &f, threads);
    // The body's skin is made without the head on it, whose cut end would stand out all round the neck.
    if (cast) { Fleshes p = {0}; for (size_t i = 0; i < f.pieces.n; i++) if (AT(f.pieces, i).shape.is != SHAPE_MOLD) PUSH(m, p, AT(f.pieces, i)); without = flesh_field(m, p, threads); }
    const FleshField *bare = cast ? &without : &f;
    // ---- each part of the left half in its own grid
    cm = face.cm;
    V3 wrist = body_bone(b, "hand_l"), elbow = body_bone(b, "lowerarm_l"), ankle = body_bone(b, "foot_l"), long_ = unit(sub(wrist, elbow));
    float k = len(sub(body_bone(b, "middle_01_l"), wrist)) / 0.0855f, foot_z = ankle.c[2] + 0.012f * s;
    V3 hand_at = add(wrist, mul(long_, -0.014f * k)), side = v3(0.f, -1.f, 0.f);
    Box3 all = flesh_bounds(bare), top_box = flesh_round(&f, PART_BIT(PART_HEAD) | PART_BIT(PART_OWN));
    V3 lo = all.lo, hi = all.hi, hlo = top_box.lo, hhi = top_box.hi;
    float cell = (h->tris > 120000 ? 0.0043f : 0.0052f) * s, hc = 0.155f * cm, fc = 0.0017f * k, nc = 0.0019f * mostf(k, s * 0.7f);
    if ((*why = rind_roomy(m, all, cell)) || (headed && !caged && (*why = rind_roomy(m, top_box, hc)))) return false;
    side = unit(sub(side, mul(long_, dot(side, long_))));
    if (!legged) foot_z = lo.c[2] - 8.f * cell;                     // no foot to be sewn on: what goes on from its hips goes down as far as it likes
    V3 ahead = cross(long_, side);
    // As far under the floor as the feet go: great ones melt deeper than a person's. By whole cells, so that his are as they were.
    float under = -0.01f * s - withinf(ceilf((-0.01f * s - lo.c[2]) / nc + 3.f), 0.f, 60.f) * nc, feet = (float)h->feet;
    o.f = &f; o.bare = bare; o.hand_at = hand_at; o.long_ = long_; o.wrist = wrist; o.foot_z = foot_z; o.reach = 0.16f * mostf(k, s);
    o.cell = cell; o.fc = fc; o.nc = nc; o.hc = hc;
#define KEEP(rind, ask, snap) rind_keep(&step, rind, (PlaceNumber){ask, &o}, snap, threads)
    Mem step;                                                       // the grid each is cut of, and what it was before each cut, go with it
    Rind skin, hand = {0}, foot = {0}, field_top = {0};
    {
        RindRoom r = room_of(v3(0.f, lo.c[1], foot_z - 4.f * cell), v3(hi.c[0], hi.c[1], headed ? leastf(neck_z + (brute ? 0.30f : 0.16f) * s, hi.c[2]) : hi.c[2] + 2.f * cell), cell);
        mem_open(&step);
        skin = rind_of(&step, bare, &r, threads);
        KEEP(&skin, own_side, cell * 0.3f);
        if (headed) KEEP(&skin, under_neck, cell * 0.25f);
        KEEP(&skin, over_foot, cell * 0.25f);
        if (armed) KEEP(&skin, before_hand, cell * 0.25f);
        rind_largest(&step, &skin, body_bone(b, "pelvis"));
        MEM_KEEP(m, &step, MEM_ROOT(skin));
    }
    if (headed && !caged) {
        RindRoom r = room_of(v3(0.f, fat ? lo.c[1] : hlo.c[1] - 2.f * hc, neck_z - 4.f * hc - drop), v3(mostf(hhi.c[0], 0.f) + 3.f * hc, hhi.c[1] + 2.f * hc, hhi.c[2] + 3.f * hc), hc);
        mem_open(&step);
        field_top = rind_of(&step, bare, &r, threads);
        KEEP(&field_top, own_side, hc * 0.3f);
        KEEP(&field_top, over_neck, hc * 0.25f);
        rind_largest(&step, &field_top, face.nose);
        MEM_KEEP(m, &step, MEM_ROOT(field_top));
    }
    if (armed) {
        RindRoom r = {add(hand_at, add(mul(long_, -4.f * fc), add(mul(side, -0.075f * k), mul(ahead, -0.05f * k)))), {long_, side, ahead}, v3(0.25f * k, 0.17f * k, 0.12f * k), fc};
        mem_open(&step);
        hand = rind_of(&step, bare, &r, threads);
        KEEP(&hand, on_hand, fc * 0.25f);
        rind_largest(&step, &hand, body_bone(b, "middle_02_l"));
        MEM_KEEP(m, &step, MEM_ROOT(hand));
    }
    if (legged) {
        RindRoom r = room_of(v3(0.f, ankle.c[1] - 0.26f * s * feet, under), v3(ankle.c[0] + 0.12f * s * feet, ankle.c[1] + 0.16f * s * feet, foot_z + 4.f * nc), nc);
        mem_open(&step);
        foot = rind_of(&step, bare, &r, threads);
        KEEP(&foot, own_side, nc * 0.3f);
        KEEP(&foot, on_foot, nc * 0.25f);
        rind_largest(&step, &foot, body_bone(b, "ball_l"));
        MEM_KEEP(m, &step, MEM_ROOT(foot));
    }
    // ---- even triangles, as many as were asked for
    small_spots(m, &o, h, b, &face, k, threads);
    // One of very many is made to be baked: the muscles of its back are to be in it, and its fingers have enough.
    float baked = withinf(((float)h->tris - 60000.f) / 140000.f, 0.f, 1.f);
    o.sizes.f = bare; o.sizes.s = s; o.sizes.most = 0.021f - 0.0135f * baked;
    for (size_t i = 0; i < f.pieces.n; i++) o.sizes.folds |= AT(f.pieces, i).what.is == FLESH_HANG;
    // Eyes, teeth and lashes have their own triangles, fewer in a small figure, and the skin has what they leave.
    float fine = plenty(h->tris);
    bool maw = brute, scanned = caged && skull_scanned(h), people = scanned && !maw;      // a great mouth has teeth of its own
    const MienEye eyes = h->plain_eyes ? (MienEye){.ball = mien_eye_plain(m, &face, fine)} : mien_eye(m, &face, fine, speak_close(h));
    Rind eye = eyes.ball, upper, lower, tongue, floor = {0}, gums[2] = {{{0}, {0}}, {{0}, {0}}}, wet_corner = {0}, lash = {0};
    V3s laid = {0};
    if (people) { SkullMouth x = cast_mouth(m, l, h, b, h->tris); upper = x.c[0]; lower = x.c[1]; gums[0] = x.c[2]; tongue = x.c[3]; if (speak_close(h)) { floor = tongue; tongue = x.tongue; laid = x.usual; } }
    else { MienTeeth x = mien_teeth(m, &face, fine, maw); upper = x.upper; lower = x.lower; tongue = x.tongue; }
    if (maw) for (int i = 0; i < 2; i++) gums[i] = mien_gum(m, &face, fine, i == 1);
    // One that is to be seen close has more of its triangles in its face, and its eyes stand in water.
    bool close = speak_close(h);
    Rind tear = {0};
    // Of one that was never scanned the tongue is put where the usual one lies.
    if (close && !people) for (size_t v = 0; v < tongue.at.n; v++) { V3 q = sub(facial_cm(&face, AT(tongue.at, v)), facial_cm(&face, face.mouth.c[1])); PUSH(m, laid, v3(q.c[0], q.c[1] - 10.5f, withinf(q.c[2], -1.f, 1.f) - 7.1f)); }
    V3s lash_with = {0};
    if (cast) {
        HeadLids lids = cast_lids(m, cast);
        wet_corner = lash_caruncle(m, cast_corner(cast), face.eye, cm, fine);
        lash = lash_grown(m, lids.c[0], lids.c[1], face.eye, cm, (float)h->masc, h->seed + 5, fine, &lash_with);
        if (close) tear = speak_tear(m, lids.c[1], face.eye, cm, fine);
    }
    size_t aside = 0;
    if (headed) {
        // Brows and lashes that are strips lie on it later, and are paid for here: one of the two on each half.
        size_t strips = ((size_t)(h->bare_brow && h->brows) + (h->bare_lid && h->brows)) * whole_fringe(h->tris) / 2;
        bool lashed = h->brows && !h->bare_lid;
        enum { FIELD_BROWS = 150 };                                 // about how many triangles the brow and the lashes of a head made of the field have on one side
        aside = mien_eye_paid(&face, fine) + upper.tris.n + lower.tris.n + tongue.tris.n + gums[0].tris.n + gums[1].tris.n + strips;
        aside += cast ? wet_corner.tris.n + (lashed ? lash.tris.n : 0) : lashed ? FIELD_BROWS : 0;
        aside += tear.tris.n;
    }
    bool rolls = h->weight > 1.;
    for (size_t i = 0; i < h->fat.n; i++) { const char *at = AT(h->fat, i).at; rolls |= strcmp(at, "chins") && strcmp(at, "jowls") && strcmp(at, "cheeks"); }
    TriShares part = shares_of(h->tris, rolls);
    if (close) part.head += (0.58f - part.head) * withinf(((float)h->tris - 12e3f) / 28e3f, 0.f, 1.f);
    float half = (float)h->tris / 2.f, heads = mostf(half * part.head - (float)aside, 480.f);
    // A head made of the cage has its triangles before the body has, and of what is the head's alone.
    HeadTop top = {0};
    if (cast) top = crown_new(m, cast, place((double)heads));
    // Each part of the body is made even by itself, out of triangles of its own: what one of them is changes nothing of the others. What lies
    // along its cuts is left as fine as it was cut, for the next step.
    PlaceNumber cuts[3] = {cut, {wrist_cut, &o}, {foot_cut, &o}};
    o.wide[0] = 0.045f * s; o.wide[1] = 0.024f * k; o.wide[2] = 0.030f * s;
    o.is[0] = true; o.is[1] = armed; o.is[2] = legged; o.is[3] = headed && !caged;
    Rind *parts[4] = {&skin, &hand, &foot, &field_top};
    float count[4], given[4];
    for (int i = 0; i < 4; i++) count[i] = rind_count_on(m, parts[i], (PlaceNumber){plain_size, &o}, threads);
    if (!(armed && headed && !h->without.n) || brute) {
        // What lacks a part, or is of other measures than a person's, shares out as its parts are large.
        float left = half * (!headed || !caged ? 1.f : 1.f - part.head) - (caged ? 0.f : (float)aside), sum = -0.f;
        for (int i = 0; i < 4; i++) sum += o.is[i] ? count[i] : 0.f;
        for (int i = 0; i < 4; i++) given[i] = mostf(left, 1000.f) * count[i] / sum;
    } else {
        float left = half * (1.f - part.head);
        given[0] = left * (1.f - part.hand - part.foot);
        given[1] = left * part.hand;
        given[2] = left * part.foot;
        given[3] = heads;
    }
    // Evened out it has some more than its area says.
    for (int i = 0; i < 4; i++) o.by[i] = sqrtf(1.08f * count[i] / given[i]);
    bool quick = h->tris > 120000 || o.sizes.folds;
    for (int i = 0; i < 4; i++) if (o.is[i]) {
        Map3 raw = {0};
        for (size_t v = 0; v < parts[i]->at.n; v++) {
            V3 p = AT(parts[i]->at, v);
            for (int j = headed ? 0 : 1; j < 3; j++) if (fabsf(along(&o, j, p)) < 0.3f * o.wide[j]) { map_set3(m, &raw, p, 0); break; }
        }
        SizeBy by = {&o, o.by[i]};
        rind_even(m, parts[i], bare, (PlaceNumber){part_size, &by}, 9, &raw, quick, threads);
    }
    // Then they are sewn together, and only the skin along the seams is made even again.
    const char *bad;
    if (headed && !caged && (bad = rind_sew(m, &skin, &field_top, cuts[0], cell * 1.5f))) { *why = neck_fault(m, h, bad); return false; }
    if (armed && (bad = rind_sew(m, &skin, &hand, cuts[1], cell * 1.5f))) { *why = rig_words(m, "wrist: %s: does its hand touch something of it? arms= or hands= nearer to 1, or another weight=, parts them", bad); return false; }
    if (legged && (bad = rind_sew(m, &skin, &foot, cuts[2], cell * 1.5f))) { *why = rig_words(m, "ankle: %s", bad); return false; }
    Map3 stay = {0}, held = {0};
    if (cast) {
        o.sizes.rim = crown_apart(m, &top, cut);
        if ((bad = crown_sew(m, &top, &skin, cut, cell * 1.8f, &stay))) { *why = neck_fault(m, h, bad); return false; }
    }
    o.stay = &stay;
    for (size_t v = 0; v < skin.at.n; v++) {
        V3 p = AT(skin.at, v);
        bool far = true;
        for (int j = 0; j < 3 && far; j++) far = fabsf(along(&o, j, p)) > o.wide[j];
        if (far) map_set3(m, &held, p, 0);
    }
    for (size_t i = 0; i < stay.slots.n; i++) if (AT(stay.slots, i).v != UINT32_MAX) { const uint32_t *q = AT(stay.slots, i).k; map_set(m, &held, q[0], q[1], q[2], 0); }
    PlaceNumber size = {seam_size, &o};
    rind_even(m, &skin, bare, size, 9, &held, quick, threads);
    if (headed && !caged) { Flags over = {0}, on = {0}; rind_score(m, &skin, (PlaceNumber){neck_line, &o}, 0.35f * number_at(size, v3(0.f, 0.f, neck_z)), &over, &on, threads); }
    rind_unfold(&skin, bare, 0.0006f * s, (EdgeStays){stays, &o}, threads);
    rind_compact(m, &skin);
    // The sole lies on the floor.
    for (size_t v = 0; v < skin.at.n; v++) { float *z = &AT(skin.at, v).c[2]; if (*z < 0.0015f * s) *z = mostf(*z, 0.f); }
    Points w = {.b = &o, .cast = cast, .cm = cm};
    Flags is = {0};
    if (cast) crown_put(m, &top, &skin, &w.own, &is);
    // What the recipe melts into the head stands on it.
    size_t lumps = w.lumps = skin.at.n;
    if (cast && more.n) {
        Rind x = lump_out(m, &f, (PlaceNumber){off_cast, cast}, cut, cm, size, threads);
        for (size_t v = 0; v < x.at.n; v++) { PUSH(m, w.own, UINT32_MAX); PUSH(m, skin.at, AT(x.at, v)); }
        for (size_t t = 0; t < x.tris.n; t++) { Tri q = AT(x.tris, t); PUSH(m, is, SIDE_HEAD); for (int j = 0; j < 3; j++) q.v[j] += (uint32_t)lumps; PUSH(m, skin.tris, q); }
    }
    MienCut marks = {0};
    if (headed && !caged) marks = mien_open(m, &skin, &face, threads);
    else {
        SIZED(m, marks.at, skin.at.n);
        FILL(marks.at, (MienMark){0});
        SIZED(m, marks.wet, skin.tris.n);
        for (size_t t = 0; t < marks.wet.n; t++) AT(marks.wet, t) = caged && AT(is, t) == SIDE_MOUTH;
    }
    // ---- what it hangs on, how it faces, and what moves it
    HeadNear near = {0};
    if (cast) {
        near = beside_new(m, cast, h->shapes, threads);
        w.near = &near;
        for (size_t v = lumps; v < skin.at.n; v++) { Held x = {0}; x.is = beside_within(&near, AT(skin.at, v), 100.f * cm, &x.by); PUSH(m, w.on_lump, x); }
    }
    w.at = skin.at;
    size_t n = w.n = skin.at.n, half_tris = skin.tris.n;
    SIZED(m, w.up, n);
    share(n, 256, threads, face_some, &w);
    V3s rim = {0};
    for (size_t v = 0; v < marks.at.n; v++) if (AT(marks.at, v).has_lid) PUSH(m, rim, AT(marks.at, v).lid);
    w.marks = marks.at;
    w.twin = rind_mirror(m, &skin);
    w.at = skin.at;
    HumanGroup g = {.at = skin.at, .tris = skin.tris};
    Flags heads_own = {0};
    if (cast) for (size_t v = 0; v < skin.at.n; v++) { uint32_t own = own_of(&w, of_left(&w, v)); PUSH(m, heads_own, own != UINT32_MAX && AT(cast->is, 4 * (size_t)own + 1) < 0.02f); }
    g.hang = hang_new(m, &f, h, b, names, skin.at, heads_own, threads);
    hang_even(m, g.hang, skin.tris, names, hang_HAND, 6, 4, threads);
    HangRound round[5];
    size_t rounds = 0;
    for (int i = armed ? 0 : 1; i < 2; i++) for (int j = 0; j < 2; j++) {
        V3 p = i ? thigh : body_bone(b, "upperarm_l");
        round[rounds++] = (HangRound){v3(p.c[0] * (j ? -1.f : 1.f), p.c[1], p.c[2]), (i ? 0.16f : 0.14f) * s, (i ? 0.028f : 0.034f) * s};
    }
    // Under the fork each step goes one way with one thigh's skin and back with the other's, side by side: in blades, if a few triangles take it.
    V3 fork = v3(0.f, thigh.c[1], thigh.c[2]);
    while (fork.c[2] > 0.5f * thigh.c[2] && flesh_at(&f, fork) < 0.f) fork.c[2] -= 0.004f * s;
    round[rounds++] = (HangRound){fork, 0.14f * s, 0.055f * s};
    hang_run_over(m, g.hang, skin.at, skin.tris, round, rounds, threads);
    for (size_t i = 0; i < f.pieces.n; i++) if (AT(f.pieces, i).part.is == PART_FLESH) { hang_even(m, g.hang, skin.tris, names, (const char *const[]){"upperarm_"}, 1, 14, threads); break; }
    uint16_t head_bone = 0;
    for (size_t i = 0; i < names.n; i++) if (!strcmp(AT(names, i), "head")) { head_bone = (uint16_t)i; break; }
#define MARK(v) (&AT(w.marks, of_left(&w, v)))
    for (size_t v = 0; v < g.hang.n; v++) {
        uint32_t own = own_of(&w, of_left(&w, v));
        if (!(MARK(v)->has_inside || MARK(v)->has_lid || (cast && own != UINT32_MAX && AT(cast->is, 4 * (size_t)own + 2) > 0.02f))) continue;
        AT(g.hang, v) = (Shares){0};
        PUSH(m, AT(g.hang, v), ((Share){head_bone, 1.f}));
    }
    for (size_t t = 0; t < g.tris.n; t++) {
        size_t first = t % half_tris;
        if (first < marks.wet.n && AT(marks.wet, first)) { PUSH(m, g.mats, "Mouth"); continue; }
        V3 p = v3(0.f, 0.f, 0.f);
        for (int j = 0; j < 3; j++) p = add(p, AT(g.at, AT(g.tris, t).v[j]));
        p = mul(p, 1.f / 3.f);
        const char *mat = NULL;
        float d = 0.f;
        for (size_t i = 0; i < stuff.n; i++) { float x = fabsf(grow_far(&AT(f.pieces, AT(stuff, i).piece).shape.form, p)); if (!mat || rank(x) < rank(d)) { d = x; mat = AT(stuff, i).mat; } }
        if (mat && d < 0.004f * s && d < fabsf(flesh_from_part(&f, p, PART_ALL & ~PART_BIT(PART_OWN)))) { PUSH(m, g.mats, mat); continue; }
        bool on_top = is.n ? AT(is, first) == SIDE_HEAD : headed && at_neck(&o.neck, p) > 0.f;
        PUSH(m, g.mats, on_top ? "Head" : "Skin");
    }
    for (size_t i = 0; i < h->shapes.n; i++) {
        HumanMove move = {.name = AT(h->shapes, i)};
        SIZED(m, move.by, g.at.n);
        const V3s *by = cast ? beside_of(&near, move.name) : NULL, *across = cast ? beside_of(&near, speak_across(move.name)) : NULL;
        for (size_t v = 0; v < g.at.n; v++) {
            V3 p = AT(g.at, v), d = v3(0.f, 0.f, 0.f);
            size_t left = of_left(&w, v);
            if (!cast) {
                MienMark mark = AT(w.marks, left);
                if (mark.has_lid) mark.lid = mirrored(&w, v, mark.lid);
                d = mien_moved(&face, move.name, p.c[2] > neck_z - 0.06f * s ? p : v3(0.f, 1e3f, 0.f), &mark);
            } else if (left >= lumps) { const Held *x = &AT(w.on_lump, left - lumps); d = beside_moved(&near, move.name, x->is ? &x->by : NULL, p.c[0]); }
            else {
                uint32_t own = own_of(&w, left);
                const V3s *of = v < n ? by : across;
                if (own != UINT32_MAX && of && own < of->n) {
                    V3 q = mul(mirrored(&w, v, AT(*of, own)), cast_sided(move.name, p.c[0], cm));
                    if (!(len(q) < 2e-6f)) d = q;
                }
            }
            AT(move.by, v) = d;
        }
        PUSH(m, g.moves, move);
    }
    if (!scanned) for (size_t i = 0; i < g.moves.n; i++) if (!strcmp(AT(g.moves, i).name, "jaw_open")) {
        Flags on = {0};
        for (size_t t = 0; t < g.tris.n; t++) PUSH(m, on, (uint8_t)(strcmp(AT(g.mats, t), "Mouth") != 0));
        unfold_moves(g.at, g.tris, on.p, AT(g.moves, i).by);
    }
    for (size_t v = 0; v < g.at.n; v++) { const MienMark *q = MARK(v); PUSH(m, g.up, q->lip || q->has_inside || q->has_lid ? v3(0.f, 0.f, 0.f) : mirrored(&w, v, AT(w.up, of_left(&w, v)))); }
    const BustBase *usual = skull_base(l, h);
    Rind scalp = {0};
    if (h->has_hair) {
        for (size_t v = 0; v < g.at.n; v++) PUSH(m, scalp.at, AT(g.at, v));
        for (size_t t = 0; t < g.tris.n; t++) {
            bool on = !strcmp(AT(g.mats, t), "Head");
            for (int j = 0; j < 3 && on; j++) { uint32_t own = own_of(&w, of_left(&w, AT(g.tris, t).v[j])); on = own == UINT32_MAX || !(AT(usual->over, own).c[2] > 0.5f); }
            if (on) PUSH(m, scalp.tris, AT(g.tris, t));
        }
        rind_compact(m, &scalp);
    }
    if (cast) for (size_t v = 0; v < g.at.n; v++) {
        size_t left = of_left(&w, v);
        uint32_t own = own_of(&w, left);
        Six q = {{0.f, 0.f, -20.f, 3.f, 3.f, 0.f}};
        if (own != UINT32_MAX) { V3 p = AT(usual->still, own), over = AT(usual->over, own); q = (Six){{p.c[0], p.c[1], p.c[2], over.c[0], over.c[1], over.c[2]}}; }
        else if (left >= lumps && AT(w.on_lump, left - lumps).is) {
            // Painted as the skin it grows from, but for lips and lids; as far off the usual head as off this one, so that a red nose fades
            // along a snout.
            const Carried *c = &AT(w.on_lump, left - lumps).by;
            V3 p = AT(g.at, left), at[3];
            float off = easef((cast_off(cast, p) / cm - 0.05f) / 0.4f);
            const V3s from[3] = {usual->still, usual->over, cast->at};
            for (int i = 0; i < 3; i++) for (int a = 0; a < 3; a++) { float sum = -0.f; for (int j = 0; j < 3; j++) sum += AT(SPOT(from, i), c->v.v[j]).c[a] * c->by.c[j]; at[i].c[a] = sum; }
            for (int a = 0; a < 3; a++) q.c[a] = at[0].c[a] + (p.c[a] - at[2].c[a]) / cm;
            for (int a = 0; a < 2; a++) q.c[3 + a] = at[1].c[a] + (3.f - at[1].c[a]) * off;
            q.c[5] = at[1].c[2] * (1.f - off);
        }
        if (v >= n) q.c[0] = -q.c[0];
        PUSH(m, g.still, q);
    }
    // The two sides of a face are not quite alike.
    Uneven odd;
    const Uneven *uneven = cast && uneven_new(h, &face, &odd) ? &odd : NULL;
    if (uneven) { Points x = {.uneven = uneven, .at = g.at, .up = g.up}; share(g.at.n, 1024, threads, nudge_up, &x); }
    nudge(uneven, g.at, threads);
    PUSH(m, out->parts, g);
    for (size_t i = 0; i < names.n; i++) PUSH(m, out->names, AT(names, i));
    // ---- what is not skin
    if (!headed) { pared(m, out, h); return true; }
    AsideTo to = {m, threads, h, &face, cast ? &near : NULL, uneven, head_bone, out, close};
#define LAY(rind, what, ...) lay_aside(&to, (Aside){.s = rind, .mat = what, __VA_ARGS__})
    LAY(eye, "Eye", .both = true, .uv = eyes.uv.n ? &eyes.uv : NULL);
    if (eyes.clear.tris.n) LAY(eyes.clear, "Cornea", .both = true, .uv = &eyes.clear_uv);
    LAY(upper, "Teeth", .has_down = true, .down = 0.f);
    LAY(lower, "Teeth", .has_down = true, .down = 1.f);
    LAY(tongue, "Mouth", .has_down = true, .down = people ? 1.f : 0.85f, .usual = close ? &laid : NULL);
    LAY(floor, "Mouth", .has_down = true, .down = 1.f);
    if (maw || scanned) for (int i = 0; i < 2; i++) LAY(gums[i], "Mouth", .has_down = true, .down = i ? 1.f : 0.f);
    Rind x;
    if (cast && snout_tusk(m, h, cast, cm, &x)) LAY(x, "Tusk", .both = true, .has_down = true, .down = 1.f);
    if (cast && snout_socket(m, h, cast, cm, &x)) LAY(x, "Mouth", .both = true, .has_down = true, .down = 1.f);
    // The brows of a head from the cage are drawn on it, hair by hair; one made of the field wears them.
    if (cast) { LAY(wet_corner, "Mouth", .both = true); if (close) LAY(tear, "EyeWater", .both = true); }
    else {
        MienHairs own = mien_brow_and_lash(m, &face, &f, (float)h->masc, rim);
        lash = own.lash;
        lash_with = own.with;
        if (h->brows && !h->bare_brow) LAY(own.brow, "Hair", .both = true);
    }
    if (h->brows && !h->bare_lid) LAY(lash, "Hair", .both = true, .with = &lash_with);
    if (h->has_hair) {
        static const char *const ON[4] = {"head", "neck_02", "neck_01", "spine_05"};
        V3 at[4];
        uint16_t ids[4] = {0};
        for (int i = 0; i < 4; i++) { at[i] = body_bone(b, ON[i]); for (size_t j = 0; j < names.n; j++) if (!strcmp(AT(names, j), ON[i])) { ids[i] = (uint16_t)j; break; } }
        // Each lock a group of its own: its grain is then painted along it.
        Tresses hair = tress_grow(m, &h->hair, &face, &f, &scalp, threads);
        for (size_t i = 0; i < hair.n; i++) {
            const Tress *y = &AT(hair, i);
            HumanGroup q = {.at = y->skin.at, .tris = y->skin.tris};
            Helds on = {0};
            if (y->face && cast) { SIZED(m, on, q.at.n); for (size_t v = 0; v < q.at.n; v++) { Held *z = &AT(on, v); *z = (Held){0}; z->is = beside_held(&near, AT(q.at, v), &z->by); } }
            for (size_t j = 0; j < h->shapes.n; j++) {
                HumanMove move = {.name = AT(h->shapes, j)};
                SIZED(m, move.by, q.at.n);
                for (size_t v = 0; v < q.at.n; v++) {
                    V3 p = AT(q.at, v);
                    AT(move.by, v) = !y->face ? v3(0.f, 0.f, 0.f) : cast ? beside_moved(&near, move.name, AT(on, v).is ? &AT(on, v).by : NULL, p.c[0]) : mien_moved(&face, move.name, p, &(MienMark){0});
                }
                PUSH(m, q.moves, move);
            }
            SIZED(m, q.hang, q.at.n);
            for (size_t v = 0; v < q.at.n; v++) {
                float by[4];
                Shares z = {0};
                tress_hang(AT(q.at, v), at, by);
                for (int j = 0; j < 4; j++) if (by[j] > 0.f) PUSH(m, z, ((Share){ids[j], by[j]}));
                AT(q.hang, v) = z;
            }
            nudge(uneven, q.at, threads);
            SIZED(m, q.mats, q.tris.n);
            FILL(q.mats, h->hair.mat);
            SIZED(m, q.up, q.at.n);
            FILL(q.up, v3(0.f, 0.f, 0.f));
            PUSH(m, out->parts, q);
        }
    }
    pared(m, out, h);
    return true;
}
