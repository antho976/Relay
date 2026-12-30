// The checks on one built asset (check.h).
#define _GNU_SOURCE
#include "check/check.h"
#include "forge/forge.h"
#include "probe/probe.h"
#include "solid/rim.h"
#include <float.h>

#define WIND "mark:wind"
static const double PI = 3.14159265358979323846264338327950288;

CheckRules check_usual(void) {
    return (CheckRules){.name = "default", .budget = 120000, .max_materials = 12, .max_hull_verts = 255, .size_min = {0.0005f, 0.0005f, 0.0005f}, .size_max = {50.f, 50.f, 20.f}, .pivot = "any", .name_prefix = "SM_",
        .collision = "optional", .texel = 1.f, .texels = {150.f, 40000.f}, .texture_max = 4096, .texture_mb = 90.f};
}
CheckConfig check_plain(void) { return (CheckConfig){.defaults = check_usual(), .generate = {.seconds = 900.f, .seeds = 1}}; }
bool check_glob(const char *pattern, const char *text) {
    const char *star = strchr(pattern, '*');
    if (!star) return !strcmp(pattern, text);
    size_t n = (size_t)(star - pattern);
    if (strncmp(pattern, text, n)) return false;
    text += n;
    for (;;) {
        const char *part = star + 1, *next = strchr(part, '*');
        n = next ? (size_t)(next - part) : strlen(part);
        Text rest = jot_t(text);
        if (!next) return jot_ends(rest, part);
        const char *at = n ? memmem(rest.p, rest.n, part, n) : text;
        if (!at) return false;
        text = at + n;
        star = next;
    }
}
const CheckRules *check_rules(const CheckConfig *c, const char *name) {
    for (size_t i = 0; i < c->classes.n; i++) for (size_t k = 0; k < c->classes.p[i].matches.n; k++) if (check_glob(c->classes.p[i].matches.p[k], name)) return &c->classes.p[i];
    return &c->defaults;
}
bool check_embeds(const CheckConfig *c, const char *name) { for (size_t i = 0; i < c->embed.n; i++) if (check_glob(c->embed.p[i], name)) return true; return false; }

/// How soon somebody who looks at the model sees what a check found.
unsigned check_seen(Text check) {
    static const char *const FIRST[] = {"torn", "shows", "poke", "plate", "inside_out", "flipped", "clip", "held", "hinge", "facing", "brief"};
    static const char *const SECOND[] = {"loose", "cloth", "jump", "stretch", "slide", "ground", "balance", "floats", "open", "loop", "expect"};
    static const char *const THIRD[] = {"weights", "uv_overlap", "uv_outside", "uv_stretch", "black", "white", "weight", "lifeless", "size", "bake_miss", "scale", "reach"};
#define IN(list) for (size_t i = 0; i < sizeof list / sizeof *list; i++) if (jot_alike(check, jot_t(list[i])))
    IN(FIRST) return 0;
    IN(SECOND) return 1;
    IN(THIRD) return 2;
#undef IN
    return 3;
}
void check_sort(CheckFindings *of) {
    // A few, and what is alike stays in its order.
    for (size_t i = 1; i < of->n; i++) {
        CheckFinding f = of->p[i];
        unsigned key = (f.error ? 0 : 4) + check_seen(jot_t(f.check));
        size_t k = i;
        for (; k && (of->p[k - 1].error ? 0 : 4) + check_seen(jot_t(of->p[k - 1].check)) > key; k--) of->p[k] = of->p[k - 1];
        of->p[k] = f;
    }
}

// ---- what a shape is
/// A lathe with sides enough and a profile that goes round in no half turn of a few steps: the corners it has are meant.
static bool turned_well(const RShape *s) {
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    if (s->is != R_SHAPE_LATHE) return false;
    double run = 0., most_ = 0., last = 0.;
    bool any = false;
    const D2s *p = &s->lathe.prof;
    for (size_t i = 1; i < p->n; i++) {
        D2 a = p->p[i - 1], b = p->p[i];
        if (a.c[0] == b.c[0] && a.c[1] == b.c[1]) continue;
        double way = atan2(b.c[1] - a.c[1], b.c[0] - a.c[0]);
        if (any) {
            double x = fmod(way - last + PI, 2. * PI);
            if (x < 0.) x += 2. * PI;
            double turn = x - PI;
            run = !(fabs(turn) >= 0.26 && fabs(turn) < 1.) ? 0. : run * turn >= 0. ? run + turn : turn;
            most_ = most(most_, fabs(run));
        }
        any = true;
        last = way;
    }
    return s->lathe.seg >= 32 && most_ < 2.97;
}
/// model::own_sides: how many sides it has is its generator's choice.
static bool own_sides(const RShape *s) {
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    if (s->is == R_SHAPE_BOX) return s->box.seg == 1;           // one step was asked for: an edge cut off
    if (s->is != R_SHAPE_SOLID || s->solid->is != SOLID_MODEL) return false;
    const ROp *o = s->solid->model;
    switch (o->is) {
        case R_OP_GROWN: case R_OP_FORGED: case R_OP_FASTEN: case R_OP_HAT: case R_OP_SADDLE: case R_OP_TIED: case R_OP_VEHICLE: case OP_SERPENT: case OP_COMB: return true;
        case R_OP_ROPE: return o->rope.seg == 0;
        case R_OP_CHAIN: return o->chain.seg == 0;
        default: return false;
    }
}
static bool is_clay(const RShape *s) {
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    return s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MODEL && s->solid->model->is == R_OP_CLAY;
}
/// world::whole: a thing the tool built, or copies of such, and nothing else; `goods`: of its props alone.
static bool whole_thing(const RShape *s, bool goods) {
    while (s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    if (s->is != R_SHAPE_SOLID || s->solid->is != SOLID_MODEL) return false;
    const ROp *o = s->solid->model;
    if (o->is == R_OP_GROWN) return !goods || o->grown.what.is == GROWN_KIND_PROP;
    if (o->is != R_OP_COPIES) return false;
    for (size_t i = 0; i < o->copies.of.n; i++) if (!whole_thing(&o->copies.of.p[i], goods)) return false;
    return true;
}

// ---- looks
static uint32_t top(Ids *up, uint32_t x) { while (AT(*up, x) != x) { AT(*up, x) = AT(*up, AT(*up, x)); x = AT(*up, x); } return x; }
static void joined(Ids *up, uint32_t a, uint32_t b) { a = top(up, a); b = top(up, b); AT(*up, a > b ? a : b) = a < b ? a : b; }
typedef struct { bool is; double volume; size_t face; V3 lo, hi; } Shut;
LIST(Shut, Shuts);
/// Of the first closed piece that faces inward: its middle, a face of it, and whether it is a hollow within another.
static V3 inward(const Mesh *of, size_t *face, bool *hidden) {
    Mem own;
    mem_open(&own);
    Ids up = {0};
    Shuts all = {0};
    V3 at = v3(0.f, 0.f, 0.f);
    SIZED(&own, up, of->at.n);
    SIZED(&own, all, of->at.n);
    for (uint32_t i = 0; i < up.n; i++) up.p[i] = i;
    FILL(all, ((Shut){0}));
    for (size_t t = 0; t < faces_of(of); t++) for (uint32_t c = AT(of->from, t) + 1; c < AT(of->from, t + 1); c++) joined(&up, AT(of->corners, AT(of->from, t)), AT(of->corners, c));
    for (size_t t = 0; t < faces_of(of); t++) {
        uint32_t c = AT(of->corners, AT(of->from, t));
        V3 p = AT(of->at, c), n = face_way(of, t);
        Shut *e = &AT(all, top(&up, c));
        if (!e->is) *e = (Shut){true, 0., t, p, p};
        e->volume += ddot(wide(p), wide(n));
        for (uint32_t k = AT(of->from, t); k < AT(of->from, t + 1); k++) { V3 q = AT(of->at, AT(of->corners, k)); e->lo = lower(e->lo, q); e->hi = upper(e->hi, q); }
    }
    *face = SIZE_MAX;
    *hidden = false;
    const Shut *o = NULL;
    for (size_t i = 0; i < all.n && !o; i++) if (all.p[i].is && all.p[i].volume < 0.) o = &all.p[i];
    if (o) {
        for (size_t i = 0; i < all.n; i++) {
            const Shut *w = &all.p[i];
            bool round_it = w->is && w->volume > 0.;
            for (int k = 0; k < 3; k++) round_it = round_it && w->lo.c[k] < o->lo.c[k] && w->hi.c[k] > o->hi.c[k];
            *hidden |= round_it;
        }
        for (int k = 0; k < 3; k++) at.c[k] = (o->lo.c[k] + o->hi.c[k]) / 2.f;
        *face = o->face;
    }
    mem_close(&own);
    return at;
}
static const Data *layer_of(const Mesh *m, const char *name, uint32_t kind) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == kind ? &l->data : NULL; }

static V3 middle_of(const Mesh *w, size_t face) {
    V3 p = v3(0.f, 0.f, 0.f);
    if (face == SIZE_MAX) return p;
    uint32_t from = AT(w->from, face), to = AT(w->from, face + 1);
    for (int k = 0; k < 3; k++) { float sum = -0.f; for (uint32_t c = from; c < to; c++) sum += AT(w->at, AT(w->corners, c)).c[k]; p.c[k] = sum / (float)(to - from); }
    return p;
}
/// A corner between two faces: its ends, which way it runs, how far it turns, and what of it is seen.
typedef struct { uint32_t ends[2], face; V3 way; float turn, l, by; bool seen; } Corner;
LIST(Corner, Corners);
/// Whether each corner is one step of a line that goes round the body in small bends, as a rim's or a hoop's does: the body is round enough there, and
/// its profile has the corner. The corners of a round of few sides go on straight, or bend as much as they turn, or end in the small ones of a bevel. `points`: how many the mesh has.
static Flags rings_of(Mem *m, const Corners *all, size_t points) {
    enum { LOOKS = 64 };
    Flags is = {0};
    Ids first = {0}, next = {0};
    SIZED(m, is, all->n); SIZED(m, first, points); SIZED(m, next, all->n * 2);
    FILL(first, NONE);
    for (size_t i = 0; i < next.n; i++) { uint32_t *of = &AT(first, AT(*all, i / 2).ends[i % 2]); next.p[i] = *of; *of = (uint32_t)i; }
    for (size_t i = 0; i < all->n; i++) {
        const Corner *a = &all->p[i];
        int goes_on = 0;
        for (int k = 0; k < 2 && a->seen; k++) {
            uint32_t j = AT(first, a->ends[k]);
            bool on = false;
            for (int looks = 0; j != NONE && looks < LOOKS && !on; looks++, j = AT(next, j)) {
                const Corner *b = &AT(*all, j / 2);
                const float bend = acosf(withinf(fabsf(dot(a->way, b->way)), 0.f, 1.f));
                on = b != a && bend > .02f && bend < leastf(.45f, a->turn * .7f) && b->turn > a->turn * .5f && b->turn < a->turn * 2.f && b->l > a->l * .2f && b->l < a->l * 5.f;
            }
            goes_on += on;
        }
        is.p[i] = goes_on == 2;
    }
    return is;
}
/// What makes such a shape rounder: a box has no lathe to give more sides, nor has clay.
static const char *rounder(Mem *m, const RShape *s) {
    static const char SQUARE[] = "meant square: .bevel(.001) on its edges";
    while (s && s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MOVED) s = &s->solid->moved.of;
    if (!s) return "round: more sides or points where it turns; meant square: .bevel(.001) on its edges";
    switch (s->is) {
        case R_SHAPE_BOX: return jot_fmt(m, "round: seg=%u on the box; meant square: a smaller bev=", (s->box.seg + 1) / 2 * 2 + 2);
        case R_SHAPE_SHEET: return jot_fmt(m, "round: more points in its outline there, or seg=%u where it is the bevel; meant square: a smaller bev=", s->sheet.seg + 2);
        case R_SHAPE_LATHE: return jot_fmt(m, "round: seg=%u on the lathe, or more points in its profile there; %s", s->lathe.seg < 48 ? 48u : s->lathe.seg * 2, SQUARE);
        case R_SHAPE_TUBE: return jot_fmt(m, "round: seg= up on the tube, or more points on its way there; %s", SQUARE);
        case R_SHAPE_LOFT: return "round: more points in its loops, or more loops, where it turns; meant square: done(sharp=30)";
        case R_SHAPE_MESH: return "round: more of your own points where it turns; meant square: done(sharp=30)";
        default: break;
    }
    if (s->solid->is == SOLID_MODEL && s->solid->model->is == R_OP_CLAY) return "a finer clay: done(tris=) with more";
    return jot_fmt(m, "round: more sides (seg=) or points where it turns, or of clay in it done(tris=) with more; %s", SQUARE);
}
/// What gives a prop away close to: corners on what should be round, and sides nobody touched. `pixel`: how large one of its pictures is on it,
/// metres; 0 where it has none.
static BuiltLooks unfinished(Mem *m, const Mesh *of, const RAssetRecipe *recipe, bool sculpted, const Flags *own_, const Flags *clay, float pixel, unsigned threads) {
    BuiltLooks out = {0};
    const Data *normals = layer_of(of, "normal", OF_V3);
    if (!normals) return out;
    Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    mesh_box(of, &box);
    float size = 0.f;
    for (int k = 0; k < 3; k++) size = mostf(size, box.hi.c[k] - box.lo.c[k]);
    Mem own;
    mem_open(&own);
    const Mesh bare = mesh_bare(&own, of, "part");
    Mesh w = mesh_weld(&own, &bare, 1e-6f, threads);
    if (w.corners.n != normals->v3.n) { mem_close(&own); return out; }
    EdgeMap e = edges_of(&own, &w, threads);
    size_t faces = faces_of(&w);
    V3s ways = {0};
    Floats area = {0};
    Ids side = {0};
    SIZED(&own, ways, faces);
    SIZED(&own, area, faces);
    SIZED(&own, side, faces);
    for (size_t f = 0; f < faces; f++) { V3 raw = face_way(&w, f); ways.p[f] = unit(raw); area.p[f] = len(raw); side.p[f] = (uint32_t)f; }
    const Data *part = layer_of(&w, "part", OF_U32);
    // An edge the light runs over as if it were round, whose corner stands out by more than half a millimetre: at arm's length that is most of a
    // pixel. What has finer pictures is made to be seen from nearer, where a pixel of them is one of the screen's.
    float shows = pixel > 0.f ? withinf(pixel * 0.6f, 1.2e-4f, 5e-4f) : 5e-4f, rough = 0.f, off = 0.f;
    size_t there = SIZE_MAX;
    Corners corners = {0};
    for (size_t i = 0; i < e.ends.n; i++) {
        uint32_t two[2];
        if (!edge_twins(&e, i, two)) continue;
        float turn = acosf(withinf(dot(AT(ways, two[0]), AT(ways, two[1])), -1.f, 1.f));
        if (turn < 0.01f) { joined(&side, two[0], two[1]); continue; }
        uint32_t c = AT(e.corners, AT(e.start, i));
        // Shaded round: no way of its own, and over the edge the same one. A ridge that has two there is drawn as the ridge it is.
        const uint32_t d = AT(e.corners, AT(e.start, i) + 1), d1 = AT(w.from, two[1] + 1), over = d + 1 == d1 ? AT(w.from, two[1]) : d + 1;
        bool smooth = dot(AT(normals->v3, c), AT(ways, two[0])) < 0.9995f && dot(AT(normals->v3, c), AT(normals->v3, AT(w.corners, over) == AT(w.corners, c) ? over : d)) > 0.98f;
        // What a generator made has as many sides as it gives it.
        if (sculpted || !(turn >= 0.1f)) continue;
        Edge v = e.ends.p[i];
        const V3 along = sub(AT(w.at, v.v[1]), AT(w.at, v.v[0]));
        PUSH(&own, corners, ((Corner){{v.v[0], v.v[1]}, two[0], unit(along), turn, len(along), 0.f, false}));
        if (!smooth || !(turn >= 0.26f && turn < 1.f)) continue;
        bool thinned = false;
        if (part) { uint32_t p = AT(part->u32, two[0]); if (p < own_->n && own_->p[p]) continue; thinned = p < clay->n && clay->p[p]; }
        float l = len(along);
        // The faces' width across it.
        float wide_ = leastf(leastf(AT(area, two[0]), AT(area, two[1])) * 2.f / mostf(l, 1e-6f), l * 40.f), by = wide_ / 2.f * tanf(turn / 4.f);
        if (thinned) { if (by > shows) { rough += l; if (by > off) { off = by; there = two[0]; } } continue; }
        if (by > shows) { corners.p[corners.n - 1].seen = true; corners.p[corners.n - 1].by = by; }
    }
    // Two things look alike here and want another cure: a round of too few sides, and a corner of the profile of one that has enough.
    const Flags ring = rings_of(&own, &corners, w.at.n);
    float long_[2] = {0.f}, worst_[2] = {0.f}, high[2] = {0.f};
    size_t where_[2] = {SIZE_MAX, SIZE_MAX};
    for (size_t i = 0; i < corners.n; i++) {
        const Corner *c = &corners.p[i];
        if (!c->seen) continue;
        const int k = ring.p[i];
        long_[k] += c->l; high[k] = mostf(high[k], c->by);
        if (c->turn > worst_[k]) { worst_[k] = c->turn; where_[k] = c->face; }
    }
    // Clay has creases of its own, round an eye or under a lip, about its length of them; that it was left too few triangles shows all over it.
    if (rough > size * 5.f) {
        V3 p = middle_of(&w, there);
        PUSH(m, out, (BuiltLook){"coarse", jot_fmt(m, "%zu triangles are few for this clay: its corners show, by up to %s mm at (%s, %s, %s)", faces, jot_fix(m, (double)(off * 1000.f), 1), jot_fix(m, (double)p.c[0], 3), jot_fix(m, (double)p.c[1], 3), jot_fix(m, (double)p.c[2], 3)),
            jot_fmt(m, "done(tris=%zu)", (faces * (rough > size * 12.f ? 4 : 2) + 999) / 1000 * 1000), there});
    }
    const float much = size * (pixel > 0.f ? 0.25f : 1.f);
    if (long_[0] <= much && long_[0] + long_[1] > much) {
        const V3 p = middle_of(&w, where_[1]);
        PUSH(m, out, (BuiltLook){"coarse", jot_fmt(m, "a corner of %s degrees that runs round the body, at (%s, %s, %s), is shaded as if it were round, and stands out by %s mm: light smears over it",
            jot_fix(m, (double)(worst_[1] * 57.2957795130823208767982548141051703f), 0), jot_fix(m, (double)p.c[0], 3), jot_fix(m, (double)p.c[1], 3), jot_fix(m, (double)p.c[2], 3), jot_fix(m, (double)(high[1] * 1000.f), 1)),
            "a corner: done(sharp=30), or .bevel(.001) on it; a bend: two or three more points in the profile there, not more sides round it", where_[1]});
    }
    if (long_[0] > much) {
        const float worst = worst_[0], most_ = high[0];
        const size_t at = where_[0];
        float sides = roundf(6.28318530717958647692528676655900577f / worst);
        V3 p = middle_of(&w, at);
        const size_t which = part && at < part->u32.n ? AT(part->u32, at) : SIZE_MAX;
        PUSH(m, out, (BuiltLook){"coarse", jot_fmt(m, "a surface shaded round turns by a corner of %s degrees, at (%s, %s, %s), as something of %s sides does, and stands out by %s mm there: seen close, it shows",
            jot_fix(m, (double)(worst * 57.2957795130823208767981548141051703f), 0), jot_fix(m, (double)p.c[0], 3), jot_fix(m, (double)p.c[1], 3), jot_fix(m, (double)p.c[2], 3), jot_f32(m, sides), jot_fix(m, (double)mostf(most_ * 1000.f, 0.1f), 1)),
            rounder(m, which < recipe->parts.n ? &recipe->parts.p[which].shape : NULL), at});
    }
    if (!sculpted) {
        Floats sums = {0};
        SIZED(&own, sums, faces);
        FILL(sums, 0.f);
        for (uint32_t f = 0; f < faces; f++) sums.p[top(&side, f)] += area.p[f];
        float all = -0.f, a = 0.f;
        size_t large = SIZE_MAX;
        for (size_t f = 0; f < faces; f++) all += area.p[f];
        for (uint32_t f = 0; f < faces; f++) if (side.p[f] == f && (large == SIZE_MAX || rank(sums.p[f]) > rank(a))) { large = f; a = sums.p[f]; }
        if (large != SIZE_MAX && a > 0.02f && a > all * 0.12f)
            PUSH(m, out, (BuiltLook){"untouched", jot_fmt(m, "a side of %s m2 is dead flat, its edges as they were cut: seen close, it looks unfinished", jot_fix(m, (double)a, 2)),
                "sculpt it: solid.box(..).weather(\"stone\" | \"wood\" | \"metal\" | \"clay\"), art_spec(\"sculpt\")", large});
    }
    mem_close(&own);
    return out;
}

/// What to do about too many triangles: which parts have most of them, and what makes each of those fewer.
static const char *heavy(Mem *m, const Mesh *of, const RAssetRecipe *recipe, uint64_t budget) {
    const Data *part = layer_of(of, "part", OF_U32);
    size_t n = recipe ? recipe->parts.n : 0, faces = faces_of(of);
    bool sculpted = false;
    RU32Opt tris;
    for (size_t i = 0; i < n; i++) sculpted |= recipe_fine(&recipe->parts.p[i].shape, &tris);
    // Of all the numbers there are, some of no part of the recipe: those take a place among the three too.
    Ids many = {0};
    for (size_t i = 0; part && i < part->u32.n; i++) { while (many.n <= part->u32.p[i]) PUSH(m, many, 0); many.p[part->u32.p[i]]++; }
    // Beads set in a loop are one line of the recipe: together they may be the costliest, each by itself never is.
    Ids like = {0};
    for (size_t i = 0; i < many.n; i++) PUSH(m, like, many.p[i] != 0);
    for (size_t i = 0; i < n && i < many.n; i++) for (size_t k = 0; many.p[i] && k < i; k++) {
        const RPart *a = &recipe->parts.p[i], *b = &recipe->parts.p[k];
        if (!many.p[k] || a->span.line != b->span.line || a->span.by != b->span.by || a->shape.is != b->shape.is) continue;
        many.p[k] += many.p[i];
        many.p[i] = 0;
        like.p[k]++;
    }
    Bytes said = {0};
    for (int k = 0; k < 3; k++) {
        size_t p = SIZE_MAX;
        for (size_t i = 0; i < many.n; i++) if (many.p[i] && (p == SIZE_MAX || many.p[i] > many.p[p])) p = i;
        if (p == SIZE_MAX) break;
        uint64_t c = many.p[p];
        many.p[p] = 0;
        if (p >= n) continue;
        const RPart *is = &recipe->parts.p[p];
        const RShape *s = &is->shape;
        const char *how = recipe_fine(s, &tris) ? "done(tris=)" : s->is == R_SHAPE_LATHE ? jot_fmt(m, "seg=%u, not %u", s->lathe.seg / 2 > 8 ? s->lathe.seg / 2 : 8, s->lathe.seg) : s->is == R_SHAPE_TUBE ? "smaller n=, or fewer points"
            : s->is == R_SHAPE_BOX || s->is == R_SHAPE_SHEET ? "bev=0" : NULL;
        if (!how && recipe_combed(s)) how = jot_fmt(m, "tris=%llu in its comb()", (unsigned long long)(c * budget / (faces ? faces : 1)));
        if (!how) { uint64_t t = c * budget / (faces ? faces : 1) / AT(like, p); how = jot_fmt(m, ".fewer(tris=%llu)", (unsigned long long)(t > (AT(like, p) > 1 ? 20u : 100u) ? t : AT(like, p) > 1 ? 20u : 100u)); }
        const char *one = jot_fmt(m, "%s%s%s at line %u%s, %llu (%s)", said.n ? "; " : "", AT(like, p) > 1 ? jot_fmt(m, "%u times ", AT(like, p)) : "", recipe_shape_name(s), is->span.line, is->span.by && is->span.by != is->span.line ? jot_fmt(m, " (called from line %u)", is->span.by) : "", (unsigned long long)c, how);
        bytes_put(m, &said, one, strlen(one));
    }
    bytes_put(m, &said, "", 1);
    return jot_fmt(m, "%s%s%s%sor a larger budget for its class in art.toml: Nanite takes 200,000 as easily", said.n > 1 ? "most are in: " : "", (const char *)said.p, said.n > 1 ? "; " : "", sculpted ? "" : jot_fmt(m, "done(tris=%llu) takes them where it shows least, keep= holds a part; ", (unsigned long long)budget));
}

// ---- pictures
static bool told_of(const void *of, const char *name) { const RStuffs *s = of; for (size_t i = 0; i < s->n; i++) if (recipe_is(s->p[i].name, name)) return true; return false; }
static V3 color_of(const void *of, const char *name) { (void)of; StuffGuess g = make_guess(NULL, jot_t(name)); return v3(g.color[0], g.color[1], g.color[2]); }
CheckFindings check_pictures(Mem *m, const MatsFindings *of) { CheckFindings o = {0}; for (size_t i = 0; i < of->n; i++) PUSH(m, o, (CheckFinding){.check = of->p[i].check, .error = of->p[i].error, .message = of->p[i].message, .fix = of->p[i].fix}); return o; }
CheckFindings check_maps(Mem *m, const Maps *maps, const CheckRules *rules, bool tile, const RStuffs *stuffs) {
    MatsRules r = {.name = rules->name, .texels = {rules->texels[0], rules->texels[1]}, .texture_max = rules->texture_max, .texture_mb = rules->texture_mb};
    static const RStuffs UNSAID = {0};
    MatsFindings f = mats_check(m, maps, &r, tile, (MatsTold){stuffs ? stuffs : &UNSAID, told_of, color_of});
    return check_pictures(m, &f);
}
CheckFindings check_file(Mem *m, const uint8_t *glb, size_t n, const CheckRules *rules) {
    MatsRules r = {.name = rules->name, .texels = {rules->texels[0], rules->texels[1]}, .texture_max = rules->texture_max, .texture_mb = rules->texture_mb};
    MatsFindings f = mats_check_file(m, glb, n, &r);
    return check_pictures(m, &f);
}

// ---- where
bool check_place(const char *s, V3 *out) {
    for (; *s; s++) {
        if (*s != '(' && *s != '[') continue;
        const char *at = s + 1;
        V3 p;
        int k = 0;
        for (; k < 3; k++) {
            char *end;
            // Not all that strtod takes for a number: no `nan`, no `inf`, no 0x1p3.
            const size_t digits = strspn(at, " -+.0123456789e");
            const double x = strtod(at, &end);
            if (end == at || (size_t)(end - at) > digits || !(fabs(x) < 1e9) || *end != (k < 2 ? ',' : *s == '(' ? ')' : ']')) break;
            p.c[k] = (float)x;
            at = end + 1;
        }
        if (k == 3) { *out = p; return true; }
    }
    return false;
}
/// Says where a finding is, unless its words do.
static void put_at(Mem *m, CheckFinding *f, V3 p) {
    V3 said;
    if (!isfinite(p.c[0] + p.c[1] + p.c[2])) return;
    f->has_put = true;
    f->put = p;
    if (!check_place(f->message, &said)) f->message = jot_fmt(m, "%s, at %s", f->message, probe_at(m, p));
}
/// Edges of a kind: their places, the most first.
static ProbeSpots edges_at(Mem *m, const Mesh *of, const EdgeMap *e, EdgeKind kind) {
    ProbeSpots l = {0};
    Box3 box;
    for (size_t i = 0; i < e->ends.n; i++) if (edge_kind(e, of, i) == kind) { const Edge v = e->ends.p[i]; PUSH(m, l, ((ProbeSpot){lerp(AT(of->at, v.v[0]), AT(of->at, v.v[1]), .5f), 1.f, 1, 0, NULL})); }
    return mesh_box(of, &box) ? probe_grouped(m, &l, len(sub(box.hi, box.lo)) * 0.06f) : l;
}
static const char *said_at(Mem *m, const ProbeSpots *l) { static const ProbeFile NO_PARTS; return l->n ? jot_fmt(m, ", at %s", probe_where(m, &NO_PARTS, l, 2, NULL)) : ""; }

/// The face whose picture is pulled the longest one way, or the first with a corner outside it; `mat` UINT32_MAX: of any material.
static size_t pulled(const Mesh *s, const V2s *uv, const Ids *slot, uint32_t mat, bool outside) {
    size_t at = SIZE_MAX;
    double worst = 0.;
    for (size_t f = 0; f < faces_of(s); f++) {
        if (mat != UINT32_MAX && AT(*slot, f) != mat) continue;
        const V2 *c = SPAN(*uv, f * 3, 3);
        if (outside) { for (int k = 0; k < 3; k++) for (int x = 0; x < 2; x++) if (!(c[k].c[x] >= -1e-4f && c[k].c[x] <= 1.f + 1e-4f)) return f; continue; }
        const V3 o = AT(s->at, AT(s->corners, f * 3)), a = sub(AT(s->at, AT(s->corners, f * 3 + 1)), o), b = sub(AT(s->at, AT(s->corners, f * 3 + 2)), o);
        const double u1 = (double)(c[1].c[0] - c[0].c[0]), v1 = (double)(c[1].c[1] - c[0].c[1]), u2 = (double)(c[2].c[0] - c[0].c[0]), v2 = (double)(c[2].c[1] - c[0].c[1]), det = u1 * v2 - u2 * v1;
        const D3 du = dsub(dmul(wide(a), v2), dmul(wide(b), v1)), dv = dsub(dmul(wide(b), u1), dmul(wide(a), u2));
        const double e = ddot(du, du), g = ddot(dv, dv), h = sqrt((e - g) * (e - g) + 4. * ddot(du, dv) * ddot(du, dv)), area = (double)len(face_way(s, f));
        // By how much of it one sees too: a sliver pulled a hundred times says nothing.
        const double much = det != 0. && e + g - h > 0. ? (least(sqrt((e + g + h) / (e + g - h)), 20.) - 1.35) * area : 0.;
        if (much > worst) { worst = much; at = f; }
    }
    return at;
}
/// Where most faces lie on a place of the picture that another has too.
static size_t twice(const Mesh *s, const V2s *uv, const Ids *slot, uint32_t mat) {
    enum { SIDE = 1024 };
    Mem own;
    mem_open(&own);
    Ids of = {0}, many = {0};
    SIZED(&own, of, SIDE * SIDE);
    SIZED(&own, many, faces_of(s));
    FILL(of, UINT32_MAX);
    FILL(many, 0);
    const double side = (double)SIDE;
    size_t at = SIZE_MAX;
    for (size_t f = 0; f < faces_of(s); f++) {
        if (mat != UINT32_MAX && AT(*slot, f) != mat) continue;
        const V2 *c = SPAN(*uv, f * 3, 3);
        double q[3][2], lo[2] = {side, side}, hi[2] = {0., 0.};
        for (int k = 0; k < 3; k++) for (int x = 0; x < 2; x++) { q[k][x] = (double)c[k].c[x] * side; lo[x] = least(lo[x], q[k][x]); hi[x] = most(hi[x], q[k][x]); }
        const double all = (q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1]);
        if (!(fabs(all) > 1e-9) || !(lo[0] >= 0. && lo[1] >= 0. && hi[0] <= side && hi[1] <= side)) continue;
        for (size_t y = place(lo[1]); y < SIDE && (double)y + .5 < hi[1]; y++) for (size_t x = place(lo[0]); x < SIDE && (double)x + .5 < hi[0]; x++) {
            bool in = true;
            for (int k = 0; k < 3 && in; k++) { const double *a = q[(k + 1) % 3], *b = q[(k + 2) % 3]; in = ((b[0] - a[0]) * ((double)y + .5 - a[1]) - (b[1] - a[1]) * ((double)x + .5 - a[0])) / all > 1e-6; }
            if (!in) continue;
            uint32_t *was = &AT(of, y * SIDE + x);
            if (*was != UINT32_MAX) { many.p[f]++; if (at == SIZE_MAX || many.p[f] > many.p[at]) at = f; }
            *was = (uint32_t)f;
        }
    }
    mem_close(&own);
    return at;
}
void check_drawn(Mem *m, CheckFindings *of, const Mesh *s, const Words *mats, const Maps *maps) {
    const Data *uv = layer_of(s, "uv", OF_V2), *slot = layer_of(s, "mat", OF_U32);
    if (!uv || uv->v2.n != s->corners.n || s->corners.n != faces_of(s) * 3) return;
    for (size_t i = 0; i < of->n; i++) {
        CheckFinding *f = &of->p[i];
        const bool out = !strcmp(f->check, "uv_outside"), two = !strcmp(f->check, "uv_overlap");
        if (f->has_put || !(out || two || !strcmp(f->check, "uv_stretch"))) continue;
        // Of a model with several sets of pictures its words begin with whose set it is.
        uint32_t mat = UINT32_MAX;
        for (size_t k = 0; maps->others.n && slot && k < mats->n; k++) { const size_t n = strlen(mats->p[k]); if (!strncmp(f->message, mats->p[k], n) && f->message[n] == ':') mat = (uint32_t)k; }
        if (maps->others.n && mat == UINT32_MAX) continue;
        const size_t at = two ? twice(s, &uv->v2, slot ? &slot->u32 : NULL, mat) : pulled(s, &uv->v2, slot ? &slot->u32 : NULL, mat, out);
        if (at != SIZE_MAX) put_at(m, f, middle_of(s, at));
    }
}

// ---- all of it
typedef struct { Mem *m; const Mesh *of; const RAssetRecipe *recipe; CheckFindings out; } Told;
static void tell(Told *t, const char *check, bool error, const char *message, const char *fix, size_t face) {
    CheckFinding f = {.check = check, .error = error, .message = message, .fix = fix};
    const Data *part = layer_of(t->of, "part", OF_U32);
    if (face != SIZE_MAX && part && t->recipe) { uint32_t p = AT(part->u32, face); if (p < t->recipe->parts.n) { f.has_at = true; f.at = t->recipe->parts.p[p].span; } }
    V3 at;
    if (face != SIZE_MAX) put_at(t->m, &f, middle_of(t->of, face)); else if (check_place(message, &at)) { f.has_put = true; f.put = at; }
    // A def that adds every part is the line of them all: which call of it this one is of tells them apart.
    if (f.has_at && f.at.by && f.at.by != f.at.line) f.message = jot_fmt(t->m, "%s (called from line %u)", message, f.at.by);
    PUSH(t->m, t->out, f);
}
static float round4(float x) { return roundf(x * 1e4f) / 1e4f; }
static const char *rounded(Mem *m, V3 v) { for (int k = 0; k < 3; k++) v.c[k] = round4(v.c[k]); return jot_d32s(m, v.c, 3); }
static bool has(const Words *l, const char *w) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], w)) return true; return false; }
/// The first of these faces that is of the part most of them are of, and how many are: a fault lies where there is most of it.
static size_t most_of(const Mesh *of, const Ids *faces, size_t *there) {
    const Data *part = layer_of(of, "part", OF_U32);
    *there = faces->n;
    if (!part) return faces->p[0];
    Mem own;
    mem_open(&own);
    uint32_t parts = 0;
    for (size_t i = 0; i < faces->n; i++) parts = AT(part->u32, faces->p[i]) >= parts ? AT(part->u32, faces->p[i]) + 1 : parts;
    Ids many = {0};
    SIZED(&own, many, parts);
    FILL(many, 0);
    uint32_t worst = 0;
    for (size_t i = 0; i < faces->n; i++) AT(many, AT(part->u32, faces->p[i]))++;
    for (uint32_t p = 0; p < parts; p++) if (many.p[p] > AT(many, worst)) worst = p;
    *there = AT(many, worst);
    size_t first = faces->p[0];
    for (size_t i = faces->n; i--;) if (AT(part->u32, faces->p[i]) == worst) first = faces->p[i];
    mem_close(&own);
    return first;
}
/// Whether something was cut out of it, moved and bevelled since or not.
static bool was_cut(const RShape *s) {
    while (s->is == R_SHAPE_SOLID) {
        const RSolid *o = s->solid;
        if (o->is == SOLID_MIX) { if (recipe_is(o->mix.how, "cut")) return true; s = &o->mix.of; }
        else if (o->is == SOLID_MOVED) s = &o->moved.of;
        else if (o->is == SOLID_BEVEL) s = &o->bevel.of;
        else return false;
    }
    return false;
}

/// Whether it was hit and lost a piece: what shows there is rough, and no round of few sides.
static bool was_hit(const RShape *s) {
    for (; s && s->is == R_SHAPE_SOLID; s = recipe_under(s)) if (s->solid->is == SOLID_STRUCK) return true;
    return false;
}
/// The lathe a part is, moved and rounded since or not, whose outline neither ends on the axis nor where it began: one looks in at the end, and nothing can be cut out of it.
static const RShapeLathe *left_open(const RShape *s) {
    for (; s && s->is == R_SHAPE_SOLID; s = recipe_under(s)) if (s->solid->is == SOLID_THICKEN || s->solid->is == SOLID_MIX || s->solid->is == SOLID_SCULPT || s->solid->is == SOLID_FEWER) return NULL;
    if (!s || s->is != R_SHAPE_LATHE || s->lathe.prof.n < 2) return NULL;
    const D2 a = s->lathe.prof.p[0], z = s->lathe.prof.p[s->lathe.prof.n - 1];
    return (a.c[0] < 1e-6 && z.c[0] < 1e-6) || hypot(a.c[0] - z.c[0], a.c[1] - z.c[1]) < 1e-9 ? NULL : &s->lathe;
}
/// The sheet in it whose rim came out narrowest for what was asked: `fits`, how wide it is.
static const RShapeSheet *narrowed(const RShape *s, double *fits) {
    const RShapeSheet *worst = NULL;
    double by = 0.;
    for (; s; s = recipe_under(s)) {
        for (size_t i = 0; s->is == R_SHAPE_SOLID && s->solid->is == SOLID_MIX && i < s->solid->mix.with.n; i++) {
            double one = 0.;
            const RShapeSheet *o = narrowed(&s->solid->mix.with.p[i], &one);
            if (o && (!worst || one / o->bev < by)) { worst = o; *fits = one; by = one / o->bev; }
        }
        if (s->is != R_SHAPE_SHEET || s->sheet.bev == 0.0015 || !(s->sheet.bev > 0.)) continue;
        D2 at;
        const double one = solid_sheet_rim(s->sheet.outer, s->sheet.holes.p, s->sheet.holes.n, s->sheet.t, s->sheet.bev, &at);
        if (one < 0. || one >= least(s->sheet.bev, s->sheet.t * 0.49) * .999) continue;
        if (!worst || one / s->sheet.bev < by) { worst = &s->sheet; *fits = one; by = one / s->sheet.bev; }
    }
    return worst;
}
/// Whether it was made dense to be bent, and never thinned again.
static bool still_dense(const RShape *s) {
    for (; s && s->is == R_SHAPE_SOLID;) {
        const RSolid *o = s->solid;
        if (o->is == SOLID_FEWER || o->is == SOLID_SCULPT) return false;
        if (o->is == SOLID_DENSE) return true;
        s = o->is == SOLID_MODEL && o->model->is == OP_LATTICE ? &o->model->lattice.of : recipe_under(s);
    }
    return false;
}
/// Of what was made dense: the part that has the most triangles its form does not need, measured by thinning it. `error`: how far off that may be.
static void tell_dense(Told *t, const Data *part) {
    enum { FEW = 2000, MANY = 200000 };
    const RAssetRecipe *r = t->recipe;
    size_t worst = SIZE_MAX, had = 0, left = 0;
    double error = 0.;
    for (size_t i = 0; i < r->parts.n; i++) {
        if (!still_dense(&r->parts.p[i].shape)) continue;
        Mem own;
        mem_open(&own);
        Flags is = {0};
        size_t n = 0;
        for (size_t f = 0; f < part->u32.n; f++) { PUSH(&own, is, part->u32.p[f] == i); n += part->u32.p[f] == i; }
        if (n > FEW && n < MANY) {
            Mesh one = mesh_keep(&own, t->of, is), few;
            one.layers.n = 0;                               // its form alone
            one = mesh_weld(&own, &one, 1e-6f, 1);
            Box3 box = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
            mesh_box(&one, &box);
            // As far off as nobody sees: a two-thousandth of it, half a millimetre at most.
            const double by = least((double)len(sub(box.hi, box.lo)) / 2000., .0005);
            if (!solid_fewer(&own, &one, 0, (float)by, &few) && faces_of(&few) * 2 < n && n - faces_of(&few) > had - left) { worst = i; had = n; left = faces_of(&few); error = by; }
        }
        mem_close(&own);
    }
    size_t face = SIZE_MAX;
    for (size_t f = part->u32.n; f--;) if (part->u32.p[f] == worst) face = f;
    if (face == SIZE_MAX) return;
    // Two digits are enough to type.
    const double digit = pow(10., floor(log10(error)) - 1.), said = floor(error / digit) * digit;
    tell(t, "dense", false, jot_fmt(t->m, "%zu triangles where some %zu have the same form: dense() was for the bending, and most of what it made lies flat again", had, left), jot_fmt(t->m, ".fewer(error=%.2g) after the last bend", said), face);
}
/// What is wrong with how its parts were made, and the mesh alone does not say: each once, of the first part that has it.
/// The clay of a shape, under whatever was done to it; NULL: none.
static const RClay *clay_of(const RShape *s) {
    for (; s && s->is == R_SHAPE_SOLID; s = recipe_under(s)) if (s->solid->is == SOLID_MODEL && s->solid->model->is == R_OP_CLAY) return &s->solid->model->clay;
    return NULL;
}
/// Lines drawn on clay whose points lie too far apart for them: their feet come out toothed, a tooth a point. Three points and more go to half a line.
static void tell_toothed(Told *t, const Data *part) {
    const RAssetRecipe *r = t->recipe;
    for (size_t i = 0; i < r->parts.n; i++) {
        const RClay *c = clay_of(&r->parts.p[i].shape);
        if (!c || !(c->fine > 0.)) continue;
        double least_ = 1e9;
        for (size_t k = 0; k < c->steps.n; k++) { const RClayStep *s = &c->steps.p[k]; if (s->is == CLAY_IS_DRAW && s->wide.is && s->wide.v.c[0] > 0.) least_ = least(least_, least(s->wide.v.c[0], s->wide.v.c[1])); }
        if (!(least_ < c->fine * 3.)) continue;
        size_t face = SIZE_MAX;
        for (size_t f = part->u32.n; f--;) if (part->u32.p[f] == i) face = f;
        if (face == SIZE_MAX) continue;
        tell(t, "toothed", false, jot_fmt(t->m, "a line %s m wide is drawn on clay with points %s m apart: too few for its foot, which comes out toothed", jot_r64(t->m, least_), jot_r64(t->m, c->fine)),
            jot_fmt(t->m, "fine=%.1g; or fine relief as height= of a layer of tex", least_ / 6.), face);
        return;
    }
}
/// Glass or a drink that hardly any light comes through: as wide as it is on the whole, it has its colour many times over. A body's middle way through is
/// four times its room by its skin, of a bottle's wall twice the wall.
static const RStuff *stuff_of(const RAssetRecipe *r, size_t part) { for (size_t k = r->stuffs.n; k--;) if (recipe_alike(r->stuffs.p[k].name, r->parts.p[part].mat)) return &r->stuffs.p[k]; return NULL; }
static void tell_dark(Told *t, const Data *part) {
    const RAssetRecipe *r = t->recipe;
    for (size_t i = 0; i < r->parts.n; i++) {
        const RStuff *s = stuff_of(r, i);
        if (!s || !(s->glass > .5) || !s->color.is || !s->depth.is || !(s->depth.v > 0.)) continue;
        double room = 0., skin = 0.;
        size_t face = SIZE_MAX;
        for (size_t f = 0; f < part->u32.n; f++) {
            if (part->u32.p[f] != i) continue;
            const V3 a = AT(t->of->at, AT(t->of->corners, f * 3)), b = AT(t->of->at, AT(t->of->corners, f * 3 + 1)), c = AT(t->of->at, AT(t->of->corners, f * 3 + 2)), n = cross(sub(b, a), sub(c, a));
            room += (double)dot(a, n) / 6.;
            skin += (double)len(n) / 2.;
            if (face == SIZE_MAX) face = f;
        }
        if (face == SIZE_MAX || !(room > 0.) || !(skin > 0.)) continue;
        const double wide_ = 4. * room / skin, c = most(s->color.v.c[0], most(s->color.v.c[1], s->color.v.c[2]));
        const double left = pow(within(c, .001, 1.), wide_ / s->depth.v);
        if (left > .12) continue;
        tell(t, "dark", false, jot_fmt(t->m, "%.*s lets %.1f%% of the light through: it has its colour after depth=%s m and is some %.2g m thick", (int)s->name.n, s->name.p, left * 100., jot_r64(t->m, s->depth.v), wide_),
            jot_fmt(t->m, "depth=%.2g shows the colour itself; or a brighter one", wide_), face);
        return;
    }
}
/// A drink that does not fill its glass: where air is left between them one sees a dark fleck, or a core smaller than the bottle. Within the wall by a hair it is well.
static void tell_gap(Told *t, const Data *part) {
    const RAssetRecipe *r = t->recipe;
    const float NEAR = .0015f;
    Tri3s wall = {0};
    Flags drink = {0};
    bool any = false;
    for (size_t i = 0; i < r->parts.n; i++) {
        const RStuff *s = stuff_of(r, i);
        const bool clear = s && s->glass > .3, thin = clear && s->ior.is && s->ior.v > 1.2 && s->ior.v < 1.45;
        PUSH(t->m, drink, thin ? 1 : clear ? 2 : 0);
        any |= thin;
    }
    if (!any) return;
#define POINT(f, k) AT(t->of->at, AT(t->of->corners, (f) * 3 + (k)))
    for (size_t f = 0; f < part->u32.n; f++) if (part->u32.p[f] < drink.n && AT(drink, part->u32.p[f]) == 2) { const Tri3 one = {{POINT(f, 0), POINT(f, 1), POINT(f, 2)}}; PUSH(t->m, wall, one); }
    if (!wall.n) return;
    const Bvh tree = bvh_new(t->m, wall, 1);
    for (size_t i = 0; i < r->parts.n; i++) {
        if (AT(drink, i) != 1) continue;
        double in = 0., out = 0.;
        float worst = 0.f;
        size_t face = SIZE_MAX;
        for (size_t f = 0; f < part->u32.n; f++) {
            if (part->u32.p[f] != i) continue;
            const V3 a = POINT(f, 0), b = POINT(f, 1), c = POINT(f, 2), way = cross(sub(b, a), sub(c, a));
            const double wide_ = (double)len(way) / 8.;
            for (int k = 0; k < 4 && wide_ > 0.; k++) {
                const V3 p = k == 3 ? mul(add(add(a, b), c), 1.f / 3.f) : mul(add(k ? b : a, k == 1 ? c : k ? a : b), .5f);
                Near n;
                if (!probe_near(&tree, p, NEAR, NULL, NULL, &n)) continue;
                const Tri3 *w = &AT(tree.tris, n.tri);
                const V3 off = sub(p, n.at);
                if (dot(off, cross(sub(w->p[1], w->p[0]), sub(w->p[2], w->p[0]))) <= 0.f) { in += wide_; continue; }
                // Its flat top meets the wall at its rim, and is no side of it.
                if (-dot(off, way) < .5f * n.d * len(way)) continue;
                out += wide_;
                if (n.d > worst) { worst = n.d; face = f; }
            }
        }
        if (face == SIZE_MAX || worst < 2e-5f || out < .03 * (in + out)) continue;
        const Text name = r->parts.p[i].mat;
        tell(t, "gap", false, jot_fmt(t->m, "%.*s stands off the glass round it by up to %s mm, over %.0f%% of its side: air between them shows as dark flecks, or as a core smaller than the bottle", (int)name.n, name.p, jot_fix(t->m, (double)worst * 1e3, 2), out / (in + out) * 100.),
            jot_fmt(t->m, "%s mm wider, so that its side ends within the wall, with as many rows and seg= as the wall", jot_fix(t->m, (double)worst * 1e3 + .2, 1)), face);
        return;
    }
#undef POINT
}
/// Where a standing body could go, if what stands for the thing in the engine let it: a hatch, a doorway or the middle of a ring that a hull fills. `at`: where one stands there.
/// Only for a collision asked for by a maker: one hull round everything is so on purpose, and has its own word.
typedef struct { D3s way; Reals far; Box3 box; } Stop;
LIST(Stop, Stops);
static bool stands_clear(const Bvh *skin, V3 foot) {
    static const float WIDE = .3f, HEAD = 1.7f;
    for (int k = 0; k < 4; k++) { Near n; if (bvh_nearest(skin, add(foot, v3(0.f, 0.f, WIDE + .01f + (HEAD - 2.f * WIDE) * (float)k / 3.f)), WIDE, &n)) return false; }
    return true;
}
static bool fills(const Stop *s, const Bvh *skin, V3 foot) {
    for (int k = 0; k < 2; k++) if (foot.c[k] < s->box.lo.c[k] || foot.c[k] > s->box.hi.c[k]) return false;
    double from = 0., to = 1.7;
    for (size_t i = 0; i < s->way.n; i++) {
        const D3 w = s->way.p[i];
        const double d = s->far.p[i] - ddot(w, wide(foot));
        if (fabs(w.c[2]) < 1e-9) { if (d < 0.) return false; continue; }
        if (w.c[2] > 0.) to = least(to, d / w.c[2]); else from = most(from, d / w.c[2]);
    }
    if (to - from >= .8) return true;
    // Little of it: a stair or a kerb that a slope stands for has the thing itself below. A hatch has nothing, and a rim round it; a stone on the ground has none.
    Hit h;
    if (to - from < .1 || bvh_ray(skin, add(foot, v3(0.f, 0.f, (float)from)), v3(0.f, 0.f, -1.f), .5f, &h)) return false;
    // As high all round as what fills it: rubble lies here and there, and one steps over it.
    for (int k = 0; k < 16; k++) {
        const float turn = (float)(k / 2) * .785398f;
        if (!bvh_ray(skin, add(foot, v3(0.f, 0.f, (float)(from + (to - from) * (k % 2 ? .9 : .1)))), v3(cosf(turn), sinf(turn), 0.f), 3.f, &h)) return false;
    }
    return true;
}
static bool walled_up(const Mesh *of, const Meshes *stops, unsigned threads, V3 *at) {
    enum { SIDE = 40 };
    Mem own;
    mem_open(&own);
    Box3 b;
    bool found = false;
    if (!mesh_box(of, &b) || (b.hi.c[0] - b.lo.c[0] < .9f && b.hi.c[1] - b.lo.c[1] < .9f)) { mem_close(&own); return false; }
    const Bvh skin = bvh_new(&own, mesh_tri3s(&own, of->at, of->corners), threads);
    Stops all = {0};
    for (size_t i = 0; i < stops->n; i++) {
        const Mesh *c = &stops->p[i];
        Stop s = {0};
        if (!mesh_box(c, &s.box) || c->corners.n != faces_of(c) * 3) continue;
        for (size_t f = 0; f < faces_of(c); f++) {
            const uint32_t *v = SPAN(c->corners, f * 3, 3);
            const D3 p = wide(AT(c->at, v[0])), n = dcross(dsub(wide(AT(c->at, v[1])), p), dsub(wide(AT(c->at, v[2])), p));
            const double l = sqrt(ddot(n, n));
            if (!(l > 1e-12)) continue;
            const D3 w = d3(n.c[0] / l, n.c[1] / l, n.c[2] / l);
            PUSH(&own, s.way, w);
            PUSH(&own, s.far, ddot(w, p));
        }
        PUSH(&own, all, s);
    }
    // One walks in from outside: what is shut off all round is nobody's way.
    size_t n[3];
    float step[3], lo[3];
    for (int k = 0; k < 3; k++) {
        const float e = b.hi.c[k] - b.lo.c[k] + (k < 2 ? 1.f : 0.f);
        const size_t many = place((double)(e / .15f)) + 2;
        n[k] = many > SIDE ? SIDE : many;
        step[k] = e / (float)(n[k] - 1);
        lo[k] = b.lo.c[k] - (k < 2 ? .5f : 0.f);
    }
    Flags seen = {0};
    SIZED(&own, seen, n[0] * n[1] * n[2]);
    FILL(seen, false);
    Ids next = {0};
    for (size_t c = 0; c < seen.n; c++) {
        const size_t i = c % n[0], j = c / n[0] % n[1], k = c / (n[0] * n[1]);
        if (i && j && i + 1 < n[0] && j + 1 < n[1] && k + 1 < n[2]) continue;
        seen.p[c] = true;
        if (stands_clear(&skin, v3(lo[0] + (float)i * step[0], lo[1] + (float)j * step[1], lo[2] + (float)k * step[2]))) PUSH(&own, next, (uint32_t)c);
    }
    const size_t by[3] = {1, n[0], n[0] * n[1]};
    for (size_t q = 0; q < next.n && !found; q++) {
        const size_t c = next.p[q], is[3] = {c % n[0], c / n[0] % n[1], c / (n[0] * n[1])};
        const V3 foot = v3(lo[0] + (float)is[0] * step[0], lo[1] + (float)is[1] * step[1], lo[2] + (float)is[2] * step[2]);
        for (size_t i = 0; i < all.n && !found; i++) found = fills(&all.p[i], &skin, foot);
        if (found) { *at = foot; break; }
        for (int w = 0; w < 6; w++) {
            const int k = w / 2;
            if (w % 2 ? SPOT(is, k) + 1 >= SPOT(n, k) : !SPOT(is, k)) continue;
            const size_t to = w % 2 ? c + SPOT(by, k) : c - SPOT(by, k);
            if (AT(seen, to)) continue;
            seen.p[to] = true;
            const V3 there = v3(foot.c[0] + (k == 0 ? (w % 2 ? step[0] : -step[0]) : 0.f), foot.c[1] + (k == 1 ? (w % 2 ? step[1] : -step[1]) : 0.f), foot.c[2] + (k == 2 ? (w % 2 ? step[2] : -step[2]) : 0.f));
            if (stands_clear(&skin, there)) PUSH(&own, next, (uint32_t)to);
        }
    }
    mem_close(&own);
    return found;
}
/// A layer that says where glass is clear, on what is no glass: it says nothing there.
static void tell_clear(Told *t) {
    const RAssetRecipe *r = t->recipe;
    for (size_t i = 0; r->texture && i < r->texture->mats.n; i++) {
        const RTextMat *of = &r->texture->mats.p[i];
        bool said = false, glass = false;
        for (size_t k = 0; k < of->b.layers.n; k++) said |= of->b.layers.p[k].clear != NULL;
        for (size_t k = 0; k < r->stuffs.n; k++) if (recipe_alike(r->stuffs.p[k].name, of->a)) glass = r->stuffs.p[k].glass > 0.;
        if (!said || glass) continue;
        tell(t, "clear", false, jot_fmt(t->m, "a layer of %.*s says clear=, and it is no glass: nothing is seen through", (int)of->a.n, of->a.p), jot_fmt(t->m, "material(\"%.*s\", glass=1); a hole in it: alpha=", (int)of->a.n, of->a.p), SIZE_MAX);
    }
}
/// An open sheet that is seen by its back alone: tea in a cup whose faces look down. A picture here draws both sides, and an engine does not.
static void tell_turned(Told *t, const Data *part, const EdgeMap *e) {
    enum { FACES = 160, WAYS = 24 };
    const RAssetRecipe *r = t->recipe;
    Mem own;
    mem_open(&own);
    Ids open = {0};
    SIZED(&own, open, r->parts.n);
    FILL(open, 0);
    for (size_t i = 0; i < e->ends.n; i++) {
        if (edge_kind(e, t->of, i) != EDGE_OPEN) continue;
        const uint32_t p = AT(part->u32, AT(e->corner_face, AT(e->corners, AT(e->start, i))));
        if (p < open.n) open.p[p] = 1;
    }
    for (size_t i = 0; i < r->parts.n; i++) for (size_t k = 0; k < r->stuffs.n; k++) if (recipe_alike(r->stuffs.p[k].name, r->parts.p[i].mat) && r->stuffs.p[k].two_sided.is && r->stuffs.p[k].two_sided.v) AT(open, i) = 0;
    // Their faces, part by part: those of `i` from `start` of it to that of the next.
    Ids start = {0}, faces = {0}, put = {0};
    SIZED(&own, start, r->parts.n + 1);
    FILL(start, 0);
    for (size_t f = 0; f < part->u32.n; f++) { const uint32_t p = part->u32.p[f]; if (p < open.n && open.p[p]) AT(start, p + 1)++; }
    for (size_t i = 1; i < start.n; i++) start.p[i] += start.p[i - 1];
    SIZED(&own, faces, start.p[start.n - 1]);
    SIZED(&own, put, start.n);
    for (size_t i = 0; i < start.n; i++) put.p[i] = start.p[i];
    for (size_t f = 0; f < part->u32.n; f++) { const uint32_t p = part->u32.p[f]; if (p < open.n && open.p[p]) { AT(faces, AT(put, p)) = (uint32_t)f; put.p[p]++; } }
    Bvh tree = {0};
    bool made = false;
    size_t many = 0, face = SIZE_MAX, of_ = 0;
    double most_ = 0.;
    for (size_t i = 0; i < open.n; i++) {
        const size_t from = start.p[i], n_ = start.p[i + 1] - from;
        if (!n_) continue;
        if (!made) { tree = bvh_new(&own, mesh_tri3s(&own, t->of->at, t->of->corners), 1); made = true; }
        double all = 0., front = 0., back = 0., size = 0.;
        size_t seen = SIZE_MAX;
        const size_t step = n_ / FACES + 1;
        for (size_t q = 0; q < n_; q += step) {
            const size_t f = AT(faces, from + q);
            const uint32_t *v = SPAN(t->of->corners, f * 3, 3);
            const V3 a = AT(t->of->at, v[0]), b = AT(t->of->at, v[1]), c = AT(t->of->at, v[2]), n = cross(sub(b, a), sub(c, a)), mid = mul(add(add(a, b), c), 1.f / 3.f);
            const double w = (double)len(n);
            if (!(w > 1e-12)) continue;
            size_t side[2] = {0, 0};
            for (int k = 0; k < WAYS; k++) {
                // All round, evenly: each way counts for the side it leaves by.
                const float z = 1.f - 2.f * ((float)k + .5f) / (float)WAYS, h = sqrtf(1.f - z * z), g = (float)k * 2.39996323f;
                const V3 d = v3(h * cosf(g), h * sinf(g), z);
                Hit x;
                if (!bvh_ray(&tree, add(mid, mul(d, 1e-4f)), d, 1e4f, &x)) side[dot(d, n) < 0.f]++;
            }
            all += w * (double)WAYS / 2.;
            front += w * (double)side[0];
            back += w * (double)side[1];
            size += w;
            if (seen == SIZE_MAX && side[1]) seen = f;
        }
        if (!(all > 0.) || front > all * .02 || back < all * .15) continue;
        many++;
        if (size * (double)step > most_) { most_ = size * (double)step; face = seen; of_ = i; }
    }
    if (many) {
        const Text name = r->parts.p[of_].mat;
        tell(t, "turned", false, jot_fmt(t->m, "an open sheet of %.*s has its faces to what is behind it, and its back is what is seen: an engine leaves it out%s", (int)name.n, name.p, many > 1 ? jot_fmt(t->m, "; %zu more are so", many - 1) : ""),
            jot_fmt(t->m, "its points in the other order (a surface: 1 - v for v), .thicken(t), or material(\"%.*s\", two_sided=True)", (int)name.n, name.p), face);
    }
    mem_close(&own);
}
static void made_so(Told *t, const Data *part) {
    const RAssetRecipe *r = t->recipe;
    size_t open = 0, tight = 0, of_open = SIZE_MAX, of_tight = SIZE_MAX;
    const RShapeLathe *lathe = NULL;
    const RShapeSheet *sheet = NULL;
    double fits = 0.;
    for (size_t i = 0; i < r->parts.n; i++) {
        const RPart *p = &r->parts.p[i];
        bool both = false;
        for (size_t k = 0; k < r->stuffs.n; k++) both |= recipe_alike(r->stuffs.p[k].name, p->mat) && r->stuffs.p[k].two_sided.is && r->stuffs.p[k].two_sided.v;
        const RShapeLathe *l = both ? NULL : left_open(&p->shape);
        if (l && !open++) { lathe = l; of_open = i; }
        double one = 0.;
        const RShapeSheet *s = narrowed(&p->shape, &one);
        if (s && !tight++) { sheet = s; of_tight = i; fits = one; }
    }
    size_t face[2] = {SIZE_MAX, SIZE_MAX};
    for (size_t f = part->u32.n; f--;) { if (part->u32.p[f] == of_open) face[0] = f; if (part->u32.p[f] == of_tight) face[1] = f; }
    if (lathe && face[0] != SIZE_MAX) {
        const D2 a = lathe->prof.p[0], z = lathe->prof.p[lathe->prof.n - 1];
        tell(t, "unclosed", false, jot_fmt(t->m, "a lathe is not closed: its outline begins at [%s, %s] and ends at [%s, %s]%s", jot_r64(t->m, a.c[0]), jot_r64(t->m, a.c[1]), jot_r64(t->m, z.c[0]), jot_r64(t->m, z.c[1]), open > 1 ? jot_fmt(t->m, "; so are %zu more", open - 1) : ""),
            "begin and end at r = 0, or a ring on the point it began; a thin wall: .thicken(t), or material(two_sided=True). Fine as it is where both ends lie inside another part", face[0]);
    }
    if (sheet && face[1] != SIZE_MAX)
        tell(t, "bev", false, jot_fmt(t->m, "a sheet's bev=%s does not fit its narrowest place, so its rim is rounded by %s%s", jot_r64(t->m, sheet->bev), jot_r64(t->m, round(fits * 1e6) / 1e6), tight > 1 ? jot_fmt(t->m, "; %zu more are like it", tight - 1) : ""),
            "a smaller bev=, or more room between its holes and its outline", face[1]);
    tell_dense(t, part);
    tell_toothed(t, part);
    tell_dark(t, part);
    tell_gap(t, part);
    tell_clear(t);
}

CheckSaid check_asset(Mem *m, const Built *b, const RAssetRecipe *recipe, const CheckRules *rules, unsigned threads) {
    enum { OUTDOORS = 1500000, GROWN = 400000 };
    const Mesh *of = &b->mesh;
    const Report *r = &b->report;
    size_t faces = faces_of(of);
    Told t = {m, of, recipe, {0}};
#define F(...) jot_fmt(m, __VA_ARGS__)
#define WHERE_NONE SIZE_MAX
    // Of nothing nothing else is worth saying: no size, no UVs and no hull are of one mistake.
    if (!faces) {
        const bool none = recipe && !recipe->parts.n;
        tell(&t, "empty", true, none ? F("there is nothing in %s: no part was put on it before done()", b->name) : F("nothing is left of %s: its parts have no surface, as with points that are all in one place, or a cut that takes all", b->name),
            none ? "a.add(solid.box((1, 1, 1)), \"Steel\") before a.done()" : "look at what its parts are made of, and give each a size on every axis", WHERE_NONE);
        return (CheckSaid){b->name, rules->name, false, r->tris, t.out};
    }
    // What lies out of doors is as large as it is, and Nanite draws it; a tree is as many leaves as it has, and is given coarser ones to be far away.
    // What has another look than real is judged by its form alone: how fine it is painted, tiled and carved is the look's own.
    const bool looked = recipe && recipe->look && !recipe_is(recipe->look->kind, "real");
    bool scenic = recipe && recipe->scenic, grown_all = recipe && recipe->parts.n, whole_all = grown_all;
    for (size_t i = 0; recipe && i < recipe->parts.n; i++) { grown_all = grown_all && recipe_grown(&recipe->parts.p[i].shape); whole_all = whole_all && whole_thing(&recipe->parts.p[i].shape, false); }
    uint64_t budget = rules->budget, least_ = scenic ? OUTDOORS : grown_all ? GROWN : 0;
    if (budget < least_) budget = least_;
    if (r->tris > budget) tell(&t, "budget", true, F("%zu triangles, over the %llu budget of class %s", r->tris, (unsigned long long)budget, rules->name), heavy(m, of, recipe, budget), WHERE_NONE);
    // A house has its walls, its roof, its panes, and what is behind them.
    uint64_t most_ = scenic && rules->max_materials < 16 ? 16 : rules->max_materials;
    if (b->mats.n > most_) tell(&t, "materials", true, F("%zu material slots, most is %llu", b->mats.n, (unsigned long long)most_), "merge materials that look alike", WHERE_NONE);
    if (has(&b->mats, "")) tell(&t, "materials", false, "a part has no material name", "give every shape a mat", WHERE_NONE);
    // How a file of the maker's own is called is not for us to say.
    if (recipe && strncmp(b->name, rules->name_prefix, strlen(rules->name_prefix))) tell(&t, "name", true, F("%s does not start with %s", b->name, rules->name_prefix), F("rename it %s%s", rules->name_prefix, b->name), WHERE_NONE);
    // UVs: finite, in reach, and at the class's density.
    const Data *uvs = layer_of(of, "uv", OF_V2), *slots = layer_of(of, "mat", OF_U32);
    if (uvs) {
        const V2s *uv = &uvs->v2;
        size_t bad = SIZE_MAX;
        for (size_t i = 0; i < uv->n && bad == SIZE_MAX; i++) { const float *u = uv->p[i].c; if (!isfinite(u[0]) || !isfinite(u[1]) || fabsf(u[0]) > 1e4f || fabsf(u[1]) > 1e4f) bad = i; }
        if (bad != SIZE_MAX) tell(&t, "uv", true, "a UV is out of range", "check uvscale", bad / 3);
        Reals ua = {0}, wa = {0};
        size_t n = b->mats.n ? b->mats.n : 1;
        SIZED(m, ua, n);
        SIZED(m, wa, n);
        FILL(ua, 0.);
        FILL(wa, 0.);
        bool wind = layer_of(of, WIND, OF_F32) != NULL;
        for (size_t f = 0; f < faces; f++) {
            const V2 *c = SPAN(*uv, f * 3, 3);
            // A leaf holds the whole of its picture, however small it is.
            bool leaf = wind;
            for (int k = 0; k < 3; k++) for (int x = 0; x < 2; x++) leaf = leaf && c[k].c[x] >= 0.f && c[k].c[x] <= 1.f;
            if (leaf) continue;
            double a = fabs((double)((c[1].c[0] - c[0].c[0]) * (c[2].c[1] - c[0].c[1]) - (c[2].c[0] - c[0].c[0]) * (c[1].c[1] - c[0].c[1]))) / 2.;
            size_t s = slots ? AT(slots->u32, f) : 0;
            if (s < n) { ua.p[s] += a; wa.p[s] += (double)len(face_way(of, f)); }
        }
        for (size_t s = 0; s < n; s++) {
            const char *mat = s < b->mats.n ? b->mats.p[s] : NULL;
            // What is painted has its own picture, and is measured in pixels.
            if (!(wa.p[s] > 1e-6) || (mat && (has(&b->worn, mat) || (b->painted && sheet_of(&b->maps, mat))))) continue;
            // Water's places are metres of the way it runs, and seconds of its fall; goods are measured by the tool, and what shines has no picture.
            bool runs = recipe && mat && recipe_eyed(recipe, recipe_words(mat)), falls;
            for (size_t i = 0; recipe && mat && i < recipe->parts.n; i++) {
                const RPart *p = &recipe->parts.p[i];
                runs |= recipe_is(p->mat, mat) && (recipe_watery(&p->shape, &falls) || recipe_stony(&p->shape) || recipe_paved(&p->shape) || whole_thing(&p->shape, true) || recipe_shines(&p->shape));
            }
            float density = (float)sqrt(ua.p[s] / wa.p[s]);
            if (!runs && !looked && (density > rules->texel * 2.f || density < rules->texel / 2.f))
                tell(&t, "texel", false, F("%s has %s UV metres per metre, the class wants about %s", mat ? mat : "?", jot_fix(m, (double)density, 2), jot_f32(m, rules->texel)), "set uvscale on its parts", WHERE_NONE);
        }
    } else tell(&t, "uv", true, "no UVs", "build it from a recipe, or unwrap it", WHERE_NONE);
    // What is painted has its wear in its pictures, and so has no colour at its corners.
    bool bare = !b->mats.n;
    for (size_t i = 0; i < b->mats.n; i++) bare |= !has(&b->worn, b->mats.p[i]);
    if (!layer_of(of, "color", OF_RGBA8) && bare) tell(&t, "color", true, "no vertex colour", "finish it with done()", WHERE_NONE);
    // Faces: degenerate, flipped, inside out, open where it must be closed. Of the flat ones the part that has the most is named, not the first that has one.
    size_t flats = 0;
    Ids flat = {0};
    for (size_t f = 0; f < faces; f++) {
        const float wide = len(face_way(of, f));
        if (wide >= 1e-10f) continue;
        // A corner's facet a hundredth of a millimetre across is small, and has a way it faces: a sliver has none.
        float side = 0.f;
        for (size_t k = 0; k < 3; k++) { const V3 e = sub(AT(of->at, AT(of->corners, f * 3 + (k + 1) % 3)), AT(of->at, AT(of->corners, f * 3 + k))); side = mostf(side, dot(e, e)); }
        if (wide < 1e-12f || wide < .03f * side) PUSH(m, flat, (uint32_t)f);
    }
    flats = flat.n;
    // Two among a hundred thousand of a portal's are no fault of a line, and cost nothing.
    if (flats && (!scenic || flats * 1000 > faces)) {
        size_t there, worst = most_of(of, &flat, &there);
        const Data *part = layer_of(of, "part", OF_U32);
        const bool cut = part && recipe && AT(part->u32, worst) < recipe->parts.n && was_cut(&recipe->parts.p[AT(part->u32, worst)].shape);
        tell(&t, "degenerate", false, F("%zu triangles have no area, %sthe first at %s", flats, there < flats ? F("%zu of them in one part, there ", there) : "", rounded(m, AT(of->at, AT(of->corners, worst * 3)))),
            cut ? "a cut leaves slivers in long thin faces, and paint has gaps on those: .remesh(edge) before the cut, edge about a twentieth of the body" : "look for a lathe point on the axis repeated, or a zero-length span", worst);
    }
    ProbeSpots back = {0};
    EdgeMap e = {0};
    // Cubes that touch along an edge, or glass ones beside a wall: large faces laid over them end where no face of the other does, and of the four that
    // meet there two are left that look turned over. Each is laid by which side of a cube it is, so none is.
    const size_t over = looked && recipe_is(recipe->look->kind, "voxel") ? 0 : r->flipped;
    const bool shared = r->crowded && !(recipe && recipe->stand) && !(whole_all && r->crowded * 200 < faces);
    if (over || shared) {
        e = edges_of(m, of, threads);
        if (over) back = edges_at(m, of, &e, EDGE_FLIPPED);
    }
    if (r->open && recipe && recipe->parts.n && !looked && !scenic && !grown_all && mesh_layer(of, "part")) {
        const Data *part = layer_of(of, "part", OF_U32);
        const EdgeMap open = e.ends.n ? e : edges_of(m, of, threads);
        if (part && part->u32.n == faces) tell_turned(&t, part, &open);
    }
    if (over) tell(&t, "flipped", true, F("%zu edges have faces turned over against each other%s", over, said_at(m, &back)), "a shape is mirrored or a loft runs backwards; check its rot and point order", WHERE_NONE);
    // The line round what is drawn faces inward, as it is meant to: of the rest it is asked.
    size_t turned = r->inside_out;
    Mesh inked = *of;
    if (turned && looked && slots) {
        Flags own = {0};
        for (size_t f = 0; f < faces; f++) { const uint32_t s = AT(slots->u32, f); PUSH(m, own, s >= b->mats.n || strcmp(b->mats.p[s], "M_Ink") != 0); }
        inked = mesh_keep(m, of, own);
        turned = mesh_report(&inked, threads).inside_out;
    }
    if (turned) {
        size_t face;
        bool hidden;
        V3 at = inward(&inked, &face, &hidden);
        tell(&t, "inside_out", true, F("%zu closed pieces face inward, the first at %s%s", turned, rounded(m, at), hidden ? ", a hollow shut in a solid" : ""),
            hidden ? "a cut ends inside the solid and leaves a hollow nobody sees: let the cutter reach out of its face, or leave that cut out" : "turn the part over: inside=False on a lathe; of your own points or file, each triangle the other way round, f[:, ::-1]", face);
    }
    // Blocks of a house the tool built touch along an edge here and there: each is closed, and no line of a recipe could move one.
    if (shared) {
        Ids at = {0};
        for (size_t i = 0; i < e.ends.n; i++) if (edge_kind(&e, of, i) == EDGE_CROWDED) PUSH(m, at, AT(e.corners, AT(e.start, i)));
        // By the face of a corner of each; the corner itself is where to look.
        Ids of_ = {0};
        for (size_t i = 0; i < at.n; i++) PUSH(m, of_, AT(e.corner_face, at.p[i]));
        size_t there, worst = of_.n ? most_of(of, &of_, &there) : WHERE_NONE, corner = 0;
        for (size_t i = at.n; i--;) if (of_.p[i] == worst) corner = at.p[i];
        tell(&t, "non_manifold", false, worst == WHERE_NONE ? F("%zu edges have three faces or more", r->crowded) : F("%zu edges have three faces or more, %sthe first at %s", r->crowded,
            there < at.n ? F("%zu of them in one part, there ", there) : "", rounded(m, AT(of->at, AT(of->corners, corner)))), "two parts share an edge exactly; move one by 0.1 mm", worst);
    }
    if (rules->closed && r->open)
        tell(&t, "open", true, F("%zu open edges; class %s must be closed, the first at %s", r->open, rules->name, r->leaks ? F("Some(%s)", rounded(m, r->leak)) : "None"), "cap the tube or loft there (cap=True)", WHERE_NONE);
    // Size and pivot. Land is as large as it is, and a tree as tall.
    V3 size = sub(r->hi, r->lo);
    bool grown = mesh_layer(of, "mark:high") || (mesh_layer(of, WIND) && size.c[2] < 120.f) || scenic;
    for (int k = 0; k < 3 && !grown; k++) {
        if (!(size.c[k] < rules->size_min[k] || size.c[k] > rules->size_max[k])) continue;
        tell(&t, "size", true, F("%s is %s m on %c, class %s allows %s to %s", b->name, jot_f32(m, round4(size.c[k])), "xyz"[k], rules->name, jot_f32(m, rules->size_min[k]), jot_f32(m, rules->size_max[k])),
            size.c[k] > rules->size_max[k] ? "recipes are in metres; something as large as a building is of a class of its own in art.toml, with a larger size_max: spec checks"
                : size.c[k] > 0.f ? "recipes are in metres: 5 mm is .005" : F("it is flat: give it a thickness on %c, such as .002 (a sheet's t=)", "xyz"[k]), WHERE_NONE);
        break;
    }
    if (!strcmp(rules->pivot, "base") && fabsf(r->lo.c[2]) > 0.001f)
        tell(&t, "pivot", true, F("bottom is at z = %s, the class wants it at 0", jot_f32(m, round4(r->lo.c[2]))), F("move every part by %s on z", jot_f32(m, round4(-r->lo.c[2]))), WHERE_NONE);
    if (!strcmp(rules->pivot, "center")) {
        V3 c;
        for (int k = 0; k < 3; k++) c.c[k] = (r->lo.c[k] + r->hi.c[k]) / 2.f;
        if (fabsf(c.c[0]) > 0.001f || fabsf(c.c[1]) > 0.001f || fabsf(c.c[2]) > 0.001f) tell(&t, "pivot", true, F("centre is at %s, the class wants the origin", rounded(m, c)), "build it round the origin", WHERE_NONE);
    }
    // Collision.
    if (!strcmp(rules->collision, "required") && !b->collision.n) tell(&t, "collision", true, "no collision", "done(collide=\"hull\") or add hull() boxes", WHERE_NONE);
    if (!strcmp(rules->collision, "none") && b->collision.n)
        tell(&t, "collision", false, F("%zu collision meshes on a class that has none", b->collision.n), "give it a class that wants collision, or set that class's collision to \"optional\"", WHERE_NONE);
    // One hull round something a body could go into or through (a room, a doorway) fills it.
    if (b->collision.n == 1) {
        Report h = mesh_report(&b->collision.p[0], threads);
        V3 e = sub(h.hi, h.lo);
        if (e.c[0] >= 0.7f && e.c[1] >= 0.7f && e.c[2] >= 1.8f && r->closed && h.volume > 0. && r->volume < 0.3 * h.volume)
            tell(&t, "collision", true, F("its one hull is solid through the %s%% of it that is open: a body can't go into it or through it", jot_fix(m, (1. - r->volume / h.volume) * 100., 0)), "done(\"mesh\") collides with its own shape, in pieces", WHERE_NONE);
    }
    V3 shut;
    const int how = recipe && recipe->done ? (int)recipe->done->collide.is : R_COLLIDE_HULL;
    if (b->collision.n && !grown && (how == R_COLLIDE_MESH || how == R_COLLIDE_CONVEX || how == R_COLLIDE_BOXES) && walled_up(of, &b->collision, threads, &shut))
        tell(&t, "collision", false, F("what stands for it in the engine is solid where it is open, so a body can't pass at %s", rounded(m, shut)),
            how == R_COLLIDE_MESH ? "hull() boxes round the opening, and done(\"boxes\")" : "done(\"mesh\") follows its own shape", WHERE_NONE);
    for (size_t i = 0; i < b->collision.n; i++) {
        const Mesh *c = &b->collision.p[i];
        if (c->at.n > rules->max_hull_verts) tell(&t, "hull", true, F("UCX_%s_%02zu has %zu corners, most is %llu", b->name, i, c->at.n, (unsigned long long)rules->max_hull_verts), "use collide=\"boxes\" with a few hull() boxes", WHERE_NONE);
        if (!mesh_report(c, threads).closed) tell(&t, "hull", true, F("UCX_%s_%02zu is not closed", b->name, i), "give the hull box a size above zero on every axis", WHERE_NONE);
    }
    // What nobody sees and a body runs into: a box in centimetres round a thing in metres, or one that stands elsewhere.
    for (size_t i = 0; i < b->collision.n && !grown; i++) {
        const Mesh *c = &b->collision.p[i];
        const Report h = mesh_report(c, threads);
        float own = 0.f, past = 0.f;
        for (int k = 0; k < 3; k++) { own = mostf(own, size.c[k]); past = mostf(past, mostf(r->lo.c[k] - h.lo.c[k], h.hi.c[k] - r->hi.c[k])); }
        if (!(past > 1.f + 2.f * own)) continue;
        const V3 is = sub(h.hi, h.lo);
        tell(&t, "hull", true, F("UCX_%s_%02zu reaches %s m past what is seen: it is %s x %s x %s m, and %s is %s x %s x %s m", b->name, i, jot_f32(m, round4(past)), jot_f32(m, round4(is.c[0])), jot_f32(m, round4(is.c[1])), jot_f32(m, round4(is.c[2])), b->name, jot_f32(m, round4(size.c[0])), jot_f32(m, round4(size.c[1])), jot_f32(m, round4(size.c[2]))),
            "a hull() box is in metres, and where the part is that it stands for", WHERE_NONE);
        break;
    }
    for (size_t i = 0; i < b->cloth.n; i++) {
        const ClothTold *c = &b->cloth.p[i];
        for (size_t k = 0; k < c->wrong.n; k++) {
            const ClothWrong *f = &c->wrong.p[k];
            CheckFinding one = {.check = "cloth", .error = f->bad, .message = f->message, .fix = f->fix};
            if (recipe && c->part < recipe->parts.n) { one.has_at = true; one.at = recipe->parts.p[c->part].span; }
            PUSH(m, t.out, one);
        }
    }
    if (recipe && !recipe->itself && strncmp(b->name, "SM_Near", 7) && layer_of(of, "part", OF_U32)) made_so(&t, layer_of(of, "part", OF_U32));
    // What came by itself is not the recipe's to mend: only what an engine would refuse is said of it.
    bool ready = recipe && recipe->itself, itself = ready || !strncmp(b->name, "SM_Near", 7), sculpted = net_marked(of), close = !looked && (rules->has_close ? rules->close : !scenic && (sculpted || b->painted));
    // Eyes by themselves are to be put in a head of another file, and hang in the air until then.
    bool eyes = recipe && recipe->eyes.n;
    for (size_t i = 0; eyes && i < recipe->parts.n; i++) eyes = recipe_eyed(recipe, recipe->parts.p[i].mat);
    for (size_t i = 0; i < b->looks.n && !itself; i++) if (!eyes || strcmp(b->looks.p[i].check, "floats")) tell(&t, b->looks.p[i].check, false, b->looks.p[i].message, b->looks.p[i].fix, b->looks.p[i].face);
    // Not of a broken piece or a file from elsewhere, which no line of a recipe can mend.
    if (recipe && !looked && !(rules->has_close && !rules->close)) {
        Flags own = {0}, clay = {0};
        for (size_t i = 0; i < recipe->parts.n; i++) { const RShape *s = &recipe->parts.p[i].shape; PUSH(m, own, own_sides(s) || turned_well(s) || recipe_eyed(recipe, recipe->parts.p[i].mat) || was_hit(s)); PUSH(m, clay, is_clay(s)); }
        BuiltLooks l = unfinished(m, of, recipe, sculpted, &own, &clay, b->painted ? 1.f / mostf(b->maps.said.px_per_m, 1.f) : 0.f, threads);
        for (size_t i = 0; i < l.n; i++) {
            bool coarse = !strcmp(l.p[i].check, "coarse");
            if (!itself && (!coarse || !whole_all) && (close || (coarse && !scenic))) tell(&t, l.p[i].check, false, l.p[i].message, l.p[i].fix, l.p[i].face);
        }
        if (close && !ready) {
            Mem its;
            mem_open(&its);
            ForgeLooks f = unheld_looks(&its, of, &recipe->parts, threads);
            MEM_KEEP(m, &its, MEM_ROOT(f));
            for (size_t i = 0; i < f.n; i++) tell(&t, f.p[i].check, false, f.p[i].message, f.p[i].fix, f.p[i].face);
        }
        if (close && !ready && !b->painted && !b->worn.n)
            tell(&t, "unbaked", false, sculpted ? "it is sculpted but not painted: its pits, grain and marks are lost, and a tile repeats over it" : "only repeating tiles are on it: seen close, nothing on it is its own",
                sculpted ? "a.texture({\"Mat\": tex.like(..)}) bakes them" : "a.texture({\"Mat\": tex.like(..)}) paints it", WHERE_NONE);
    }
    for (size_t i = 0; i < b->notes.n; i++) {
        const char *w = b->notes.p[i];
        const bool bad = *w == '!';
        if (!strncmp(w + bad, "LOD", 3) && !bad && itself) continue;       // the tool's own choice, and nobody's line to mend
        if (!strncmp(w + bad, "LOD", 3)) tell(&t, "lod_lost", bad, w + bad, "a larger share: lods=[.5, .25]; or fewer, simpler of those parts", WHERE_NONE);
        else tell(&t, "collision", false, w, "use collide=\"boxes\" or \"mesh\"", WHERE_NONE);
    }
    for (size_t i = 0; i < b->came.n; i++) tell(&t, "file", false, b->came.p[i], !strncmp(b->came.p[i], "done(", 5) ? ".fewer(tris=) thins one solid, or leave tris= out" : r->closed ? "mended: every edge has its two faces now" : "what could be mended is; the rest is to be closed where the file is made", WHERE_NONE);
    // A look has as few pixels as it wants.
    CheckRules few = *rules;
    if (looked) { few.texels[0] = 0.f; few.texels[1] = HUGE_VALF; }
    if (b->painted) { CheckFindings f = check_maps(m, &b->maps, &few, recipe && recipe->stand, &b->stuffs); check_drawn(m, &f, of, &b->mats, &b->maps); for (size_t i = 0; i < f.n; i++) PUSH(m, t.out, f.p[i]); }
    bool ok = true;
    for (size_t i = 0; i < t.out.n; i++) ok = ok && !t.out.p[i].error;
    check_sort(&t.out);
    return (CheckSaid){b->name, rules->name, ok, r->tris, t.out};
#undef F
}

// ---- as an answer has it
Tree *check_span(Mem *m, const RSpan *at) { Tree *o = jot_object(m); jot_set(m, o, "file", jot_words(m, at->file)); jot_set(m, o, "line", jot_whole(m, at->line)); jot_set(m, o, "col", jot_whole(m, at->col)); return o; }
Tree *check_findings(Mem *m, const CheckFindings *of) {
    Tree *l = jot_list(m);
    for (size_t i = 0; i < of->n; i++) {
        const CheckFinding *f = &of->p[i];
        Tree *o = jot_object(m);
        jot_set(m, o, "check", jot_words(m, jot_t(f->check)));
        jot_set(m, o, "severity", jot_words(m, f->error ? jot_t("error") : jot_t("warning")));
        jot_set(m, o, "message", jot_words(m, jot_t(f->message)));
        jot_set(m, o, "fix", jot_words(m, jot_t(f->fix)));
        if (f->has_at) jot_set(m, o, "at", check_span(m, &f->at));
        jot_push(m, l, o);
    }
    return l;
}
Tree *check_tree(Mem *m, const CheckSaid *c) {
    Tree *o = jot_object(m);
    jot_set(m, o, "asset", jot_words(m, jot_t(c->asset)));
    jot_set(m, o, "class", jot_words(m, jot_t(c->class_)));
    jot_set(m, o, "ok", jot_bool(m, c->ok));
    jot_set(m, o, "triangles", jot_whole(m, (int64_t)c->tris));
    if (c->findings.n) jot_set(m, o, "findings", check_findings(m, &c->findings));
    return o;
}
