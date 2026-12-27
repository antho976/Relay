// src/hide/mod.rs in C.
#include "hide/work.h"

// ---- small things
/// What it is drawn as, how many a square metre, how wide in millimetres, and how tall for its width.
typedef struct { const char *name; HideSpot spot; float many, wide[2], tall; } Little;
static const Little LITTLE[11] = {
    {"freckles", HIDE_SPOT_FRECKLE, 9000.f, {0.9f, 2.8f}, 0.f},
    {"moles", HIDE_SPOT_MOLE, 26.f, {1.4f, 4.2f}, 0.12f},
    {"spots", HIDE_SPOT_FRECKLE, 420.f, {3.f, 9.f}, 0.f},
    {"warts", HIDE_SPOT_WART, 520.f, {2.5f, 11.f}, 0.26f},
    {"pits", HIDE_SPOT_PIT, 1600.f, {2.0f, 6.f}, 0.30f},
    {"boils", HIDE_SPOT_BOIL, 320.f, {2.5f, 7.f}, 0.20f},
    {"sores", HIDE_SPOT_SORE, 260.f, {9.f, 26.f}, 0.05f},
    {"bumps", HIDE_SPOT_BUMP, 26000.f, {1.2f, 3.2f}, 0.13f},
    {"blotches", HIDE_SPOT_BLOTCH, 190.f, {14.f, 55.f}, 0.f},
    {"pale", HIDE_SPOT_PALE, 150.f, {14.f, 60.f}, 0.f},
    {"bruises", HIDE_SPOT_BRUISE, 9.f, {25.f, 75.f}, 0.f},
};
enum { GRAIN = 256 };

const char *hide_plain(Mem *m, Text t) {
    size_t cap = 0;
    char *p = mem_grow(m, NULL, &cap, t.n + 1, 1);
    copy(p, t.p, t.n);
    p[t.n] = 0;
    return p;
}
LIST(char, Letters);
const char *hide_named(Mem *m, const char *said, const char *was, const char *is) {
    Letters out = {0};
    size_t n = strlen(was);
    while (*said) {
        if (!strncmp(said, was, n)) { for (const char *c = is; *c; c++) PUSH(m, out, *c); said += n; }
        else { PUSH(m, out, *said); said++; }
    }
    PUSH(m, out, 0);
    return out.p;
}
HideMarks hide_none(const uint8_t key[32]) {
    HideMarks out = {.side = 1.f, .s = 1.f};
    copy(out.key, key, 32);
    return out;
}
static bool is_one(Text kind) { return hide_says(kind, "scar") || hide_says(kind, "cut") || hide_says(kind, "stitches") || hide_says(kind, "drawn"); }
/// How far lines have come at an age: 0 until twenty, 1 at seventy.
static float lined(double age) { return (float)within((age - 22.) / 50., 0., 1.25); }

static const Ids *u32s(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
Words hide_skins(Mem *m, const RHideRecipes *hides, const RInkRecipes *inks, bool human, const Figure *f) {
    Words out = {0};
    for (size_t i = 0; i < hides->n; i++) for (size_t k = 0; k < AT(*hides, i).on.n; k++) PUSH(m, out, hide_plain(m, AT(AT(*hides, i).on, k)));
    if (out.n) return out;
    if (human) { PUSH(m, out, "Skin"); PUSH(m, out, "Head"); return out; }
    bool named = true;
    for (size_t i = 0; i < inks->n; i++) named = named && AT(*inks, i).on.n;
    if (!hides->n && named) return out;
    const Ids *slot = u32s(&f->mesh, "mat"), *part = u32s(&f->mesh, "part");
    Flags has = {0};
    SIZED(m, has, f->mats.n);
    FILL(has, 0);
    for (size_t i = 0; slot && i < slot->n; i++) if ((!part || i >= part->n || !AT(*part, i)) && AT(*slot, i) < has.n) AT(has, AT(*slot, i)) = 1;
    for (size_t i = 0; i < f->mats.n; i++) if (AT(has, i)) PUSH(m, out, AT(f->mats, i));
    return out;
}

bool hide_guessed(Mem *m, const Figure *f, const HideFace *own, V3 from, HideFace *out) {
    size_t head = rig_joint(f, "head");
    if (head == NO_BONE) return false;
    Pose rest = rig_stands(m, f);
    V3 at = AT(rest, head).t;
    float top = at.c[2];
    size_t n = f->mesh.at.n < f->skin.n ? f->mesh.at.n : f->skin.n;
    for (size_t v = 0; v < n; v++) {
        bool on_it = false;
        for (int i = 0; i < HANGS; i++) on_it = on_it || (AT(f->skin, v).c[i].bone == head && AT(f->skin, v).c[i].by > 0.6f);
        if (on_it) top = mostf(top, AT(f->mesh.at, v).c[2]);
    }
    float k = (top - at.c[2]) / 23.2f / own->cm;
    if (!(k >= 0.2f && k < 20.f)) return false;
#define TO(p) add(at, mul(sub(p, from), k))
    *out = *own;
    out->at = TO(own->at); out->cm = own->cm * k; out->eye = TO(own->eye); out->ball = own->ball * k; out->lid = own->lid * k;
    for (int i = 0; i < 2; i++) out->mouth[i] = TO(own->mouth[i]);
    out->nose = TO(own->nose); out->cheek = TO(own->cheek); out->ear = TO(own->ear); out->chin = TO(own->chin); out->hinge = TO(own->hinge);
    out->brow = (V3s){0};
    for (size_t i = 0; i < own->brow.n; i++) PUSH(m, out->brow, TO(AT(own->brow, i)));
#undef TO
    return true;
}

// ---- places
typedef struct { const HideGround *g; const char *w; HideFoot *f; float *by; } Middling;
static void weighed(void *of, size_t from, size_t to) {
    const Middling *a = of;
    HideHung hang;
    for (size_t k = from; k < to; k++) {
        a->f[k] = hide_any(a->g, 0x31d, (uint32_t)k);
        hide_hang(a->g, &a->f[k], &hang);
        float x = hide_word(a->g, a->w, &a->f[k], &hang);
        a->by[k] = x * x * x;
    }
}
/// The middle of what a word says, on its left side when it has two.
static bool middle(Mem *m, const HideGround *g, const char *w, unsigned threads, HideFoot *out) {
    enum { ALL = 6000 };
    HideFeet f = {0};
    Floats by = {0};
    SIZED(m, f, ALL);
    SIZED(m, by, ALL);
    Middling a = {g, w, f.p, by.p};
    share(ALL, GRAIN, threads, weighed, &a);
#define SUM(what) ({ float sum_ = -0.f; for (size_t k_ = 0; k_ < ALL; k_++) if (AT(by, k_) > 0.02f) { const HideFoot *o = &AT(f, k_); (void)o; sum_ += (what) * AT(by, k_); } sum_; })
    float n = mostf(SUM(1.f), 1e-9f);
    // On both sides and little between: the left one.
    bool apart = SUM(fabsf(o->at.c[0]) > 0.035f * g->s ? 1.f : 0.f) / n > 0.8f;
#define LEFT (!apart || o->at.c[0] > 0.f ? 1.f : 0.f)
    float all = mostf(SUM(LEFT), 1e-9f);
    V3 p;
    for (int i = 0; i < 3; i++) p.c[i] = SUM(o->at.c[i] * LEFT) / all;
#undef LEFT
#undef SUM
    return hide_near(g, p, 0.5f * g->s, out);
}
static bool found_round(Mem *m, const HideGround *g, const float look[6], float x, float r, const char *at, HideFounds *out, const char **why) {
    V3 from = v3(look[0] * x, look[1], look[2]), way = v3(look[3] * x, look[4], look[5]);
    HideFoot foot;
    float rim = 0.f;
    if (!hide_out(g, from, way, 0.8f * g->s, &foot) && !hide_hole(g, from, way, &foot, &rim)) {
        rim = 0.f;
        if (!hide_near(g, from, 0.3f * g->s, &foot)) { *why = rig_words(m, "skin() at %s: there is no skin there", rig_quoted(m, at)); return false; }
    }
    PUSH(m, *out, (HideFound){{NULL, foot.at, foot.up, r, rim}, true, foot});
    return true;
}
bool hide_find(Mem *m, const HideGround *g, const PlaceAsk *look, const RTexts *all, bool one, bool both, const double *reach, unsigned threads, HideFounds *out, const char **why) {
    for (size_t i = 0; i < all->n; i++) {
        const char *at = hide_plain(m, AT(*all, i)), *w = NULL;
        for (int k = 0; k < HIDE_WORDS && !w; k++) if (!strcmp(hide_WORDS[k], at)) w = hide_WORDS[k];
        if (w) {
            if (hide_of_face(w) && !g->face) { *why = rig_words(m, "skin() at %s: this body has no head to have that on", rig_quoted(m, at)); return false; }
            HideFound f = {.of = {.word = w}}, o = f;
            f.has = one && middle(m, g, w, threads, &f.mid);
            if (f.has && both && fabsf(f.mid.at.c[0]) > 0.02f * g->s) {
                o.has = hide_near(g, v3(-f.mid.at.c[0], f.mid.at.c[1], f.mid.at.c[2]), 0.05f * g->s, &o.mid);
                PUSH(m, *out, o);
            }
            PUSH(m, *out, f);
            continue;
        }
        D3 from, way;
        const char *no = "";
        if (!look->look(look->of, m, at, &from, &way, &no)) { *why = rig_words(m, "skin() `at`: %s", no); return false; }
        float l[6];
        for (int k = 0; k < 3; k++) { l[k] = (float)from.c[k]; l[k + 3] = (float)way.c[k]; }
        float r = reach ? (float)*reach : 0.09f * g->s;
        if (!found_round(m, g, l, 1.f, r, at, out, why)) return false;
        if (both && (fabsf(l[0]) > 1e-4f || fabsf(l[3]) > 1e-3f) && !found_round(m, g, l, -1.f, r, at, out, why)) return false;
    }
    return true;
}

// ---- many small ones over a place
typedef struct { Mem *m; const HideGround *g; HideStrokes strokes; HideDots dots; Floats pores; unsigned threads; } Work;
typedef struct { uint32_t i; HideFoot f; float w; } Lies;
LIST(Lies, LiesList);
typedef struct { Mem *m; const HideGround *g; const HideWhere *at; uint32_t seed; LiesList *made; } Strew;
static float of_many(uint32_t seed, uint32_t i, uint32_t j) { return chance(seed ^ 0x9d07, i * 16 + j); }
static void lying(void *of, size_t from, size_t to) {
    const Strew *a = of;
    const HideWhere *w = a->at;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        HideFoot f;
        HideHung hang;
        if (w->word) f = hide_any(a->g, a->seed, i);
        else {
            V3 x = flat(fabsf(w->up.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f), w->up);
            float turn = of_many(a->seed, i, 0) * TAU_F, off = sqrtf(w->rim * w->rim + of_many(a->seed, i, 1) * w->r * (w->r + 2.f * w->rim));
            if (!hide_near(a->g, on(on(w->at, x, off * cosf(turn)), cross(w->up, x), off * sinf(turn)), (w->r + w->rim) * 1.2f, &f)) continue;
        }
        hide_hang(a->g, &f, &hang);
        float by = hide_on(w, a->g, &f, &hang);
        if (of_many(a->seed, i, 2) < by) PUSH(a->m, a->made[from / GRAIN], (Lies){i, f, by});
    }
}
/// What stands on the skin by boxes: `first` of a box's by its hash, and the next one with the same.
typedef struct { BoxAt box; V3 at; float r; uint32_t next; } Stands;
LIST(Stands, StandsList);
static size_t slot(BoxAt b, size_t n) { return (((uint32_t)b.c[0] * 73856093u) ^ ((uint32_t)b.c[1] * 19349663u) ^ ((uint32_t)b.c[2] * 83492791u)) & (n - 1); }
static bool taken(const Ids *first, const StandsList *all, BoxAt b, V3 at, float r) {
    for (int k = 0; k < 27; k++) {
        BoxAt q = {{b.c[0] + k / 9 - 1, b.c[1] + k / 3 % 3 - 1, b.c[2] + k % 3 - 1}};
        for (uint32_t i = AT(*first, slot(q, first->n)); i != UINT32_MAX; i = AT(*all, i).next) {
            const Stands *s = &AT(*all, i);
            if (!memcmp(&s->box, &q, sizeof q) && len(sub(s->at, at)) < (r + s->r) * 0.92f) return true;
        }
    }
    return false;
}
static void many(Work *w, const Little *k, const HideWhere *at, float much, const double *size, uint32_t seed) {
    const HideGround *g = w->g;
    float s = g->s;
    much = mostf(much, 0.f);
    // Twice as large, four times fewer.
    float wide[2] = {size ? (float)*size * 0.35f : k->wide[0] * 1e-3f * s, size ? (float)*size : k->wide[1] * 1e-3f * s};
    float dense = k->many / (s * s) * leastf(sq(k->wide[1] * 1e-3f * s / wide[1]), 60.f) * much * 2.f;
    uint32_t n = to_u32(roundf(withinf(at->word ? dense * hide_area(g) : mostf(dense * PI_F * at->r * (at->r + 2.f * at->rim), 1.f), 0.f, 300000.f)));
    Strew a = {w->m, g, at, seed, HIDE_PIECES(w->m, LiesList, n, GRAIN)};
    share(n, GRAIN, w->threads, lying, &a);
    LiesList found = {0};
    HIDE_JOINED(w->m, a.made, n, GRAIN, found);
    // A place that is named has one at least, in its middle and as large as it has room for.
    bool whole = false;
    if (dense > 0.f && found.n < 2 && !at->word && at->rim == 0.f) {
        HideFoot f;
        if (hide_near(g, at->at, 0.05f * s, &f)) { found.n = 0; PUSH(w->m, found, (Lies){0, f, 1.f}); whole = 2.f * at->r <= wide[1] * 1.6f; }
    }
    // Those that would lie on each other do not, unless they are flat.
    float side = mostf(wide[1], 1e-4f);
    bool level = k->spot == HIDE_SPOT_FRECKLE || k->spot == HIDE_SPOT_BLOTCH || k->spot == HIDE_SPOT_PALE || k->spot == HIDE_SPOT_BRUISE;
    Ids first = {0};
    StandsList there = {0};
    if (!level) { size_t want = 16; while (want < found.n * 2) want *= 2; SIZED(w->m, first, want); FILL(first, UINT32_MAX); }
    for (size_t q = 0; q < found.n; q++) {
        Lies l = AT(found, q);
        uint32_t i = l.i;
        float u = of_many(seed, i, 3), r = (wide[0] + (wide[1] - wide[0]) * (whole ? 1.f : u * u * u)) / 2.f * (0.6f + 0.4f * l.w);
        if (!level) {
            BoxAt b = boxed(l.f.at, side);
            if (taken(&first, &there, b, l.f.at, r)) continue;
            uint32_t *head = &AT(first, slot(b, first.n));
            PUSH(w->m, there, (Stands){b, l.f.at, r, *head});
            *head = (uint32_t)(there.n - 1);
        }
        float turn = of_many(seed, i, 4) * TAU_F;
        V3 x = hide_across(g, &l.f), way = add(mul(x, cosf(turn)), mul(cross(l.f.up, x), sinf(turn)));
        float tall = level ? (0.35f + 0.65f * of_many(seed, i, 5)) * leastf(0.5f + much, 1.f) : r * 2.f * k->tall * (0.7f + 0.6f * of_many(seed, i, 5));
        PUSH(w->m, w->dots, (HideDot){k->spot, l.f.at, l.f.up, flat(way, l.f.up), 1.f + 0.35f * of_many(seed, i, 6), r, tall, seed ^ i * 2654435761u});
    }
}

// ---- one thing at one place
static V3s walked(Mem *m, const HideGround *g, const HideFoot *f, V3 way, float back, float long_, float step, uint32_t seed) {
    HideFoot at = *f, n;
    V3 d = mul(way, back);
    V3s l = {0};
    uint32_t times_ = to_u32(ceilf(long_ / 2.f / step));
    for (uint32_t k = 0; k < times_; k++) {
        float bend = 0.16f * (chance(seed, k + (back > 0.f ? 50u : 90u)) - 0.5f);
        d = unit(add(d, mul(cross(at.up, d), bend)));
        if (!hide_step(g, &at, d, step, &n)) break;
        d = flat(d, n.up);
        at = n;
        PUSH(m, l, at.at);
    }
    return l;
}
/// A line over the skin both ways from a place, `turn` degrees from across the limb.
static V3s both_ways(Mem *m, const HideGround *g, const HideFoot *f, float turn, float long_, uint32_t seed) {
    V3 a = hide_across(g, f);
    float t = to_radians(turn);
    V3 way = add(mul(a, cosf(t)), mul(cross(f->up, a), sinf(t)));
    float step = withinf(long_ / 14.f, 0.001f * g->s, 0.01f * g->s);
    V3s back = walked(m, g, f, way, -1.f, long_, step, seed), ahead = walked(m, g, f, way, 1.f, long_, step, seed), l = {0};
    for (size_t i = back.n; i--;) PUSH(m, l, AT(back, i));
    PUSH(m, l, f->at);
    for (size_t i = 0; i < ahead.n; i++) PUSH(m, l, AT(ahead, i));
    return l;
}
/// Lines all over a place. up: they run along the limb.
typedef struct { Mem *m; const HideGround *g; const HideWhere *at; HideLine line; bool up; float l, w, deep, times; uint32_t seed; HideStrokes *made; } Hangs_;
static void hanging(void *of, size_t from, size_t to) {
    const Hangs_ *a = of;
    const HideGround *g = a->g;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        HideFoot f = hide_any(g, a->seed, i);
        HideHung hang;
        hide_hang(g, &f, &hang);
        float by = hide_on(a->at, g, &f, &hang), own[5];
        for (uint32_t k = 0; k < 5; k++) own[k] = chance(a->seed ^ 0x5a9, i * 8 + k);
        if (own[0] > by) continue;
        float turn = (a->up ? 90.f : 0.f) + (own[1] - 0.5f) * 26.f;
        V3s p = both_ways(a->m, g, &f, turn, a->l * (0.5f + own[2]), a->seed ^ i);
        if (p.n < 4) continue;
        // What sags hangs lowest in its middle.
        if (!a->up) {
            float n = (float)p.n - 1.f;
            for (size_t k = 0; k < p.n; k++) { float t = (float)k / n * 2.f - 1.f; AT(p, k).c[2] -= 0.16f * a->l * (1.f - t * t); }
            p = hide_lay(a->m, g, p, 0.05f * g->s);
        }
        if (p.n > 3) PUSH(a->m, a->made[from / GRAIN], hide_stroke(a->m, a->line, hide_smooth(a->m, p, 2), a->w * (0.6f + 0.8f * own[3]), a->deep * by * (0.5f + own[4]) * a->times, a->seed ^ i));
    }
}
/// Thread through both sides of a cut, with the skin dented where it goes in.
static void sewn(Work *w, V3s l, float wide, uint32_t seed) {
    const HideGround *g = w->g;
    float mm = 1e-3f * g->s, apart = 7.f * mm, left = apart * 0.5f;
    for (size_t k = 0; k + 1 < l.n; k++) {
        V3 a = AT(l, k), b = AT(l, k + 1);
        left -= len(sub(b, a));
        if (left > 0.f) continue;
        left += apart;
        HideFoot f, n;
        if (!hide_near(g, lerp(a, b, 0.5f), 0.01f, &f)) continue;
        uint32_t own = seed ^ (uint32_t)k;
        float j = chance(seed ^ 0x7e, (uint32_t)k) - 0.5f;
        V3 along = flat(sub(b, a), f.up), side = unit(add(cross(f.up, along), mul(along, 0.3f * j)));
        float half = wide + (3.6f + 1.2f * j) * mm;
        V3s bar = {0};
        for (int i = -2; i < 3; i++) if (hide_near(g, on(f.at, side, (float)i / 2.f * half), 0.01f, &n)) PUSH(w->m, bar, n.at);
        if (bar.n < 3) continue;
        for (int e = 0; e < 2; e++) PUSH(w->m, w->dots, (HideDot){HIDE_SPOT_PIT, AT(bar, e ? bar.n - 1 : 0), f.up, side, 1.2f, 1.1f * mm, 0.45f * mm, own});
        PUSH(w->m, w->strokes, hide_even(w->m, HIDE_LINE_THREAD, bar, 0.42f * mm, 0.75f * mm, own));
    }
}
/// Skin drawn together toward a hole: long folds out from its edge, that fork and fade.
typedef struct { Mem *m; const HideGround *g; const HideFoot *f; V3 a, b; float hole, far, much, wide, deep, long_; bool cut; uint32_t seed, round, n; HideStrokes *made; } Draws;
static bool edge(const Draws *a, V3 out, float r, HideFoot *p) {
    V3 to = on(a->f->at, out, r), up = a->f->up;
    if (!hide_near(a->g, to, mostf(a->hole * 1.5f, 0.01f), p)) return false;
    if (!a->cut) return true;
    V3 d = sub(p->at, to);
    return len(sub(d, mul(up, dot(d, up)))) < 0.04f * a->hole + 0.6f * fabsf(dot(d, up));
}
static void drawing(void *of, size_t from, size_t to) {
    const Draws *a = of;
    for (size_t q = from; q < to; q++) {
        uint32_t i = (uint32_t)q;
        float own[4];
        for (uint32_t k = 0; k < 4; k++) own[k] = chance(a->seed ^ (a->round * 977 + 5), i * 8 + k);
        float t = ((float)i + 0.7f * (own[0] - 0.5f)) / (float)a->n * TAU_F;
        V3 out = add(mul(a->a, cosf(t)), mul(a->b, sinf(t))), d = out;
        HideFoot at, next;
        // A cut one's edge is where skin is first met on the way out from its middle.
        bool met = false;
        if (!a->cut) met = edge(a, out, a->hole * (1.f + 0.12f * own[1]), &at);
        else for (int k = 1; k < 80 && !met; k++) met = edge(a, out, (float)k * 0.04f * a->hole, &at);
        if (!met) continue;
        float long_ = a->far * a->long_ * (0.45f + 0.75f * own[2]), step = withinf(a->hole * 0.12f, 0.0015f, 0.02f);
        V3s l = {0};
        PUSH(a->m, l, at.at);
        uint32_t times_ = to_u32(long_ / step);
        for (uint32_t k = 0; k < times_; k++) {
            // Outward, wandering a little.
            V3 way = flat(sub(at.at, a->f->at), at.up);
            d = unit(add(mul(d, 0.6f), mul(way, 0.4f)));
            d = unit(add(d, mul(cross(at.up, d), 0.35f * (chance(a->seed ^ i, k + 300 * a->round) - 0.5f))));
            if (!hide_step(a->g, &at, d, step, &next)) break;
            at = next;
            PUSH(a->m, l, at.at);
        }
        if (l.n < 4) continue;
        l = hide_smooth(a->m, l, 2);
        float n = (float)l.n - 1.f, size = leastf(a->hole * 0.6f + 0.02f * a->g->s, a->hole * 1.6f);
        HideStroke s = {.line = HIDE_LINE_CREASE, .at = l, .seed = a->seed ^ i};
        for (size_t k = 0; k < l.n; k++) {
            float x = (float)k / n;
            PUSH(a->m, s.wide, size * a->wide * (1.f - 0.55f * x));
            PUSH(a->m, s.deep, size * a->deep * a->much * 2.f * (0.6f + 0.8f * own[3]) * powf(1.f - x, 0.8f) * ease(x * 14.f + 0.35f));
        }
        PUSH(a->m, a->made[from / 8], s);
    }
}
static void drawn(Work *w, const HideFoot *f, float hole, bool cut, float far, float much, uint32_t seed) {
    // About as many as fit round it, deep ones first and finer ones between.
    static const float sizes[3][4] = {{0.16f, 0.034f, 0.022f, 1.f}, {0.075f, 0.016f, 0.010f, 0.6f}, {0.032f, 0.006f, 0.0035f, 0.34f}};
    V3 a = flat(fabsf(f->up.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f), f->up);
    for (uint32_t round_ = 0; round_ < 3; round_++) {
        const float *z = sizes[round_];
        uint32_t n = to_u32(roundf(TAU_F / z[0]));
        Draws d = {w->m, w->g, f, a, cross(f->up, a), hole, far, much, z[1], z[2], z[3], cut, seed, round_, n, HIDE_PIECES(w->m, HideStrokes, n, 8)};
        share(n, 8, w->threads, drawing, &d);
        HIDE_JOINED(w->m, d.made, n, 8, w->strokes);
    }
}

typedef struct { const HideGround *g; const HideWhere *at; float much; float *pores; } Pored;
static void pored(void *of, size_t from, size_t to) {
    const Pored *a = of;
    HideHung hang;
    HideFoot f;
    for (size_t v = from; v < to; v++) if (hide_near(a->g, AT(a->g->mesh->at, v), 1e-4f, &f)) {
        hide_hang(a->g, &f, &hang);
        a->pores[v] += (a->much * 3.f - a->pores[v]) * hide_on(a->at, a->g, &f, &hang);
    }
}
static bool put(Work *w, const RHideRecipe *h, HideFounds all, size_t which, uint32_t seed, const char **why) {
    const HideGround *g = w->g;
    const HideFound *at = &AT(all, which);
    Text kind = h->kind.v;
    float s = g->s, much = (float)h->much, mm = 1e-3f * s;
    const double *size = h->size.is ? &h->size.v : NULL;
#define IS(word) hide_says(kind, word)
#define LONG(usual) (h->long_.is ? (float)h->long_.v : (usual) * s)
#define WIDE(usual) (size ? (float)*size / 2.f : (usual) * mm)
    for (int i = 0; i < 11; i++) if (IS(LITTLE[i].name)) { many(w, &LITTLE[i], &at->of, much, size, seed); return true; }
    if (IS("pores")) {
        Pored a = {g, &at->of, much, w->pores.p};
        share(w->pores.n, GRAIN, w->threads, pored, &a);
    } else if (IS("wrinkles")) {
        // One call: each place it names is one of theirs.
        if (which) return true;
        HideWheres where = {0};
        for (size_t i = 0; i < all.n; i++) PUSH(w->m, where, AT(all, i).of);
        HideLines l = {g, 0.35f + 1.1f * much, 0.4f + 1.1f * much, seed, where, w->threads};
        hide_joints(w->m, &l, &w->strokes);
        hide_face_lines(w->m, &l, &w->strokes);
        hide_fine(w->m, &l, true, &w->strokes);
        hide_fine(w->m, &l, false, &w->strokes);
    } else if (IS("veins")) {
        float l = (float)h->long_.v, wide = size ? (float)*size : 0.f;
        hide_veins_at(w->m, g, &at->of, much, h->long_.is ? &l : NULL, size ? &wide : NULL, seed, &w->strokes);
    } else if (IS("sag") || IS("stretchmarks") || IS("cords")) {
        // How many, how long and wide in millimetres, how deep, and whether they run along the limb.
        static const struct { HideLine line; float many, l, w, deep; bool up; } of[3] = {{HIDE_LINE_FOLD, 260.f, 75.f, 2.6f, 1.5f, false}, {HIDE_LINE_CORD, 130.f, 90.f, 3.2f, 1.6f, true}, {HIDE_LINE_SCAR, 900.f, 26.f, 1.1f, -0.12f, true}};
        int k = IS("sag") ? 0 : IS("cords") ? 1 : 2;
        uint32_t n = to_u32(leastf(of[k].many * 2.f * much / (s * s) * hide_area(g), 60000.f));
        Hangs_ a = {w->m, g, &at->of, of[k].line, of[k].up, LONG(of[k].l * 1e-3f), WIDE(of[k].w), of[k].deep * mm * (0.4f + 0.6f * much), size ? (float)*size / 2.f / (2.6f * mm) : 1.f, seed, HIDE_PIECES(w->m, HideStrokes, n, GRAIN)};
        share(n, GRAIN, w->threads, hanging, &a);
        HIDE_JOINED(w->m, a.made, n, GRAIN, w->strokes);
    } else if (IS("scar") || IS("cut") || IS("stitches")) {
        const char *name = rig_quoted(w->m, hide_plain(w->m, kind));
        if (!at->has) { *why = rig_words(w->m, "skin(%s): there is no skin at that place", name); return false; }
        V3s l = both_ways(w->m, g, &at->mid, (float)h->turn, LONG(0.07f), seed);
        if (l.n < 4) { *why = rig_words(w->m, "skin(%s): there is not that much skin at that place; a smaller long=", name); return false; }
        l = hide_smooth(w->m, l, 3);
        float wide = IS("cut") ? WIDE(1.3f) : IS("scar") ? WIDE(2.0f) : WIDE(0.8f);
        float deep = IS("cut") ? 1.1f * (0.4f + 1.2f * much) : IS("scar") ? 0.35f * (0.3f + 1.4f * much) : 0.7f;
        PUSH(w->m, w->strokes, hide_stroke(w->m, IS("scar") ? HIDE_LINE_SCAR : HIDE_LINE_CUT, l, wide, deep * mm, seed));
        if (IS("stitches")) sewn(w, l, wide, seed);
    } else if (IS("drawn")) {
        if (!at->has) { *why = "skin(\"drawn\"): there is no skin at that place"; return false; }
        // Round a mouth that is cut there, from its own edge.
        HideFoot n;
        float open = hide_near(g, at->mid.at, 3.f * s, &n) ? len(sub(n.at, at->mid.at)) : 0.f;
        bool cut = open > 0.004f * s;
        float hole = mostf(size ? (float)*size / 2.f : 0.02f * s, open);
        drawn(w, &at->mid, hole, cut, h->reach.is ? (float)h->reach.v : leastf(hole * 2.2f, hole * 0.6f + 0.07f * s), much, seed);
    } else { *why = rig_words(w->m, "skin() has no kind %s", rig_quoted(w->m, hide_plain(w->m, kind))); return false; }
    return true;
#undef IS
#undef LONG
#undef WIDE
}

// ---- what the skin is at each point with nothing said
typedef struct { const HideGround *g; float thick, old; } Usual;
static float most_of(const float *l, size_t n) { float x = 0.f; for (size_t i = 0; i < n; i++) x = mostf(x, l[i]); return x; }
#define MOST_OF(...) ({ const float l_[] = {__VA_ARGS__}; most_of(l_, sizeof l_ / sizeof *l_); })
static void usual(void *of, const HideFoot *f, void *into) {
    const Usual *u = of;
    const HideGround *g = u->g;
    MarkedHere *out = into;
    float thick = u->thick;
    HideHung hang;
    hide_hang(g, f, &hang);
#define W(word) hide_word(g, word, f, &hang)
    // How coarsely pores lie, and how much its skin shows the small fields between its lines.
    float face = W("face"), nose = W("nose"), cheeks = W("cheeks"), brow = W("brow"), eyes = W("eyes"), hands = W("hands"), joints = W("joints"), neck = W("neck"), palms = W("palms"), soles = W("soles");
    float pore = 0.16f + 0.10f * W("trunk") + face * 0.30f + nose * 0.75f + cheeks * 0.42f + W("chin") * 0.35f + brow * 0.20f - eyes * 0.25f;
    float grain = 0.45f + 0.75f * hands + 0.7f * joints + 0.35f * neck - 0.15f * face;
    float bare = mostf(1.f - 0.85f * palms - 0.85f * soles, 0.f);
    // The zones: worn, fair, red with blood, wet; and how much it bends there.
    float side = f->at.c[0] < 0.f ? -1.f : 1.f, arms = W("arms"), legs = W("legs"), elbows = W("elbows"), knees = W("knees"), knuckles = W("knuckles"), lips = W("lips"), nape = W("nape"), chest = W("chest"), belly = W("belly");
    // The outside of an arm looks away from the body, up and back; of a leg away and ahead.
    float arm = ease(0.45f + 0.75f * (0.65f * f->up.c[2] + 0.55f * f->up.c[0] * side + 0.45f * f->up.c[1]));
    float leg = ease(0.45f + 0.75f * (0.75f * f->up.c[0] * side - 0.35f * f->up.c[1]));
    // On a thick hide its blood is at the nose's tip and fades from there: as much on all of the nose is a patch with a rim.
    float rosy = thick > 0.9f ? 0.74f : 1.f;
    float bends = leastf(MOST_OF(joints, elbows, knees, knuckles, neck * 0.7f), 1.f);
    float worn = leastf(MOST_OF(W("back"), W("shoulders"), nape, 0.8f * W("scalp"), 0.7f * brow, elbows, knees, knuckles, 0.75f * arms * arm, 0.6f * legs * leg, 0.6f * hands, 0.6f * W("feet")), 1.f);
    float fair = leastf(MOST_OF(belly, 0.6f * chest, palms, soles, 0.75f * arms * (1.f - arm), 0.55f * legs * (1.f - leg), 0.5f * neck * (1.f - nape)), 1.f);
    float flush = leastf(MOST_OF(0.8f * elbows, 0.8f * knees, knuckles, 0.8f * W("toes"), W("ears"), rosy * (thick > 0.9f ? cube(nose) : 0.9f * nose), 0.6f * cheeks, lips, 0.7f * eyes, 0.35f * belly), 1.f);
    // Of two noughts the Rust's compiler left the first here, 0 and never -0.
    float wet = leastf(MOST_OF(lips * lips, 0.7f * rosy * nose * nose, 0.6f * cube(eyes), 0.35f * brow, 0.25f * nape, 0.08f * chest), 1.f);
    if (wet == 0.f) wet = 0.f;
#undef W
    // Skin that is much bent lies in folds, and thick skin everywhere but where it is soft.
    // On a person's arm those folds, a centimetre apart, look like an elephant's.
    float folded = thick * thick * (0.25f + 0.55f * worn + 0.45f * bends - 0.35f * fair) + (1.f - thick) * 0.30f * bends * (0.3f + 0.7f * u->old);
    float netted = thick * (0.55f + 0.45f * worn) + (1.f - thick) * (0.10f + 0.35f * bends + 0.25f * u->old), deep;
    *out = (MarkedHere){{withinf(pore * bare, 0.f, 1.2f), withinf(grain * (0.3f + 0.7f * bare), 0.f, 1.3f), worn * thick, fair * thick, flush * thick, wet, withinf(folded, 0.f, 1.f), withinf(netted, 0.f, 1.f)}, {{0.f, 0.f, 0.f}}};
    if (!hide_on_face(g, f->at, f->up, &out->way, &deep)) out->way = hide_across(g, f);
}

// ---- all of it
typedef struct { Mem *m; const HideLines *l; HideStrokes made[4]; } Lays;
static void lays(void *of, size_t from, size_t to) {
    Lays *a = of;
    for (size_t i = from; i < to; i++) switch (i) {
        case 0: hide_joints(a->m, a->l, &a->made[0]); break;
        case 1: hide_face_lines(a->m, a->l, &a->made[1]); break;
        default: hide_fine(a->m, a->l, i == 2, &SPOT(a->made, i)); break;
    }
}
static V3 over(V3 v, float s) { return v3(v.c[0] * s, v.c[1], v.c[2]); }
/// With what comes of its age: `whole` is what the last call without a kind said, `who` the person it is.
static void aged(Work *w, const RHideRecipe *whole, const HidePerson *who, double age) {
    const HideGround *g = w->g;
    uint32_t seed = whole ? whole->seed : 1;
#define SAY(what, usual) (float)(whole && whole->what.is ? whole->what.v : (usual))
    // A brute's thick hide creases early.
    bool brute = who && who->brute;
    float old = brute ? mostf(lined(age), 0.75f) : lined(age), much = SAY(wrinkles, brute ? 1.3 : 1.);
    FILL(w->pores, SAY(pores, age < 14. ? 0.35 : 1.));
    if (much > 0.f) {
        HideLines l = {g, old, much, seed, {0}, w->threads};
        // The fine ones share themselves out; the others are few.
        Lays a = {.m = w->m, .l = &l};
        lays(&a, 0, 4);
        for (int k = 0; k < 4; k++) for (size_t i = 0; i < a.made[k].n; i++) PUSH(w->m, w->strokes, AT(a.made[k], i));
    }
    // They stand out on lean, strong and old hands.
    double lean = who ? 1. - least(who->weight, 1.) : 0.5, strong = who ? who->muscle : 0.5, masc = who ? who->masc : 0.5;
    much = SAY(veins, age < 14. ? 0. : within(0.10 + 0.35 * (double)old + 0.35 * (lean - 0.4) + 0.3 * (strong - 0.5) + 0.15 * masc, 0., 1.));
#undef SAY
    if (much > 0.02f) hide_veins(w->m, g, much, seed, &w->strokes);
    if ((whole && whole->age.is) || who) {
        // Years in the sun: a few spots on hands and brow.
        static const char *const where[4] = {"hands", "brow", "forearms", "scalp"};
        float sun = (float)within((age - 48.) / 30., 0., 1.);
        for (int i = 0; i < 4 && sun > 0.f; i++) { HideWhere at = {.word = where[i]}; many(w, &LITTLE[2], &at, 0.8f * sun, NULL, seed ^ 0x50); }
    }
}
/// The lines of its toes and its nails, both sides'.
static void digits(Work *w, const RHideRecipe *whole, const HidePerson *who) {
    const HideGround *g = w->g;
    float much = whole && whole->wrinkles.is ? (float)whole->wrinkles.v : 1.f;
    for (int side = 0; side < 2 && much > 0.f; side++) {
        HideToes rows = {0};
        for (size_t i = 0; i < who->toes.n; i++) { HideToe t = AT(who->toes, i); for (int k = 0; k < 4; k++) t.c[k] = over(t.c[k], side ? -1.f : 1.f); PUSH(w->m, rows, t); }
        HideLines l = {g, lined(whole && whole->age.is ? whole->age.v : who->age), much, whole ? whole->seed : 1, {0}, w->threads};
        hide_toes(w->m, &l, rows, &w->strokes);
    }
    for (size_t i = 0; i < who->nails.n; i++) for (int side = 0; side < 2; side++) {
        HideNail n = AT(who->nails, i);
        float s = side ? -1.f : 1.f;
        HideFoot f;
        if (!hide_out(g, over(n.at, s), over(n.up, s), 0.05f * g->s, &f)) continue;
        V3 way = flat(over(n.way, s), f.up);
        PUSH(w->m, w->dots, (HideDot){HIDE_SPOT_NAIL, f.at, flat(add(f.up, over(n.up, s)), way), way, n.long_ / n.wide, n.wide, 0.00042f * g->s * sqrtf(n.wide / 0.0057f), 0x4a + (uint32_t)i});
    }
}
static bool put_all(Work *w, const HideOver *a, const RHideRecipe *h, const char **why) {
    HideFounds found = {0};
    if (!hide_find(w->m, w->g, a->places, &h->at, is_one(h->kind.v), h->both, h->reach.is ? &h->reach.v : NULL, w->threads, &found, why)) return false;
    for (size_t i = 0; i < found.n; i++) if (!put(w, h, found, i, h->seed + (uint32_t)i * 101, why)) return false;
    return true;
}
bool hide_made(Mem *m, const HideOver *a, const RHideRecipes *all, const uint8_t key[32], HideMarks *out, RSpan *where, const char **why) {
    const HidePerson *who = a->person;
    HideGround g = hide_ground(m, a->f, a->mesh, a->hangs, a->face, a->is, a->threads);
    if (!g.faces.n) { *out = hide_none(key); return true; }
    Work w = {.m = m, .g = &g, .threads = a->threads};
    SIZED(m, w.pores, a->mesh->at.n);
    FILL(w.pores, 1.f);
    // The whole of it first, as the last call without a kind said it; a body made by human() has one unasked.
    const RHideRecipe *whole = NULL;
    for (size_t i = 0; i < all->n; i++) if (!AT(*all, i).kind.is) whole = &AT(*all, i);
    bool has_age = (whole && whole->age.is) || who;
    double age = whole && whole->age.is ? whole->age.v : who ? who->age : 0.;
    if (has_age) aged(&w, whole, who, age);
    if (who && who->boned) digits(&w, whole, who);
    // An ogre's hide has more on it unasked, less where a call says otherwise.
    for (size_t i = 0; who && i < who->own.n; i++) {
        const HideOwn *o = &AT(who->own, i);
        bool said = false;
        for (size_t k = 0; k < all->n; k++) said = said || (AT(*all, k).kind.is && hide_says(AT(*all, k).kind.v, o->kind));
        if (said) continue;
        Text at = recipe_words(o->at);
        RHideRecipe h = {.kind = {true, recipe_words(o->kind)}, .at = {&at, 1, 1}, .much = o->much, .seed = 7};
        if (!put_all(&w, a, &h, why)) { *where = (RSpan){0}; return false; }
    }
    for (size_t i = 0; i < all->n; i++) if (AT(*all, i).kind.is && !put_all(&w, a, &AT(*all, i), why)) { *where = AT(*all, i).span; return false; }
    *out = hide_marks(m, key, w.strokes, w.dots, a->threads);
    out->s = g.s;
    SIZED(m, out->skin, a->mesh->at.n);
    memset(out->skin.p, 0, out->skin.n * sizeof *out->skin.p);
    Usual u = {&g, who && who->brute ? 1.f : 0.28f, has_age ? lined(age) : 0.3f};
    hide_each(m, &g, a->threads, out->skin.p, sizeof *out->skin.p, usual, &u);
    for (size_t v = 0; v < out->skin.n; v++) { MarkedHere *h = &AT(out->skin, v); float k = AT(w.pores, v); h->is[0] *= k; h->is[1] *= 0.4f + 0.6f * leastf(k, 1.5f); }
    return true;
}
