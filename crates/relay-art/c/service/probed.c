// `check` of a model's file, whoever made it, what `review` hears of it, and its parts as `query` asks of them: c/probe, as answers.
#include "service/body.h"
#include "check/spoilt.h"
#include "eye/through.h"
#include "model/npz.h"
#include "probe/great.h"
#include "service/faults.h"
#include "service/onto.h"
#include <ctype.h>
#include <string.h>

typedef struct { const char *name; ProbeFile file; ProbeForm form; ProbeSkins skins; ProbeFinds finds; Bytes bytes; } Probed;

static bool opened(Duty *a, const char *rel, Probed *o) {
    Mem *m = a->m;
    const char *p = service_inside(m, a->root, jot_t(rel), &a->wrong), *why;
    if (!p) return false;
    if ((why = service_read(m, p, false, &o->bytes)) || (why = import_over(m, &o->bytes)) || (why = probe_read(m, o->bytes.p, o->bytes.n, &o->file))) return WRONG(a, "%s: %s", rel, service_near(m, p, rel, why));
    const char *stem = strrchr(p, '/') + 1, *dot = strrchr(stem, '.');
    o->name = jot_word_of(m, (Text){stem, dot && dot != stem ? (size_t)(dot - stem) : strlen(stem)});
    return true;
}
/// What every model made of a file's parts needs of the whole file, worked out once: each with its own `to` asked for parts times points, and a file of
/// 0.6 MB for more than 15 GB. `to` (of each point) and `slot` (of each stuff) are all PROBE_NONE between one part and the next.
typedef struct { bool done; Ids to, slot; __typeof__(((Built *)0)->collision) hulls; } Once;
static int smaller(const void *a, const void *b) { const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
/// Its triangles from one part to before another, as one of the tool's own models.
static Built *built(Duty *a, const Probed *g, const char *name, const Flags *parts, Once *once) {
    Mem *m = a->m;
    const ProbeFile *f = &g->file;
    Built *o = NEW(m, Built, {.name = name});
    Ids *to = &once->to, *slot = &once->slot, worn = {0};
    if (!once->done) {
        once->done = true;
        SIZED(m, *to, f->at.n);
        FILL(*to, PROBE_NONE);
        SIZED(m, *slot, f->mats.n);
        FILL(*slot, PROBE_NONE);
        for (size_t i = 0; i < f->hulls.n; i++) PUSH(m, once->hulls, f->hulls.p[i]);
    }
    Tris tris = {0};
    V3s at = {0};
    Data mat = {.kind = OF_U32, .u32 = {0}}, part = {.kind = OF_U32, .u32 = {0}};
    // Only the stuffs that these parts wear, in the file's order. A face counts in these, and one without any past the last.
    for (size_t i = 0; i < f->parts.n; i++) if ((!parts || AT(*parts, i)) && f->parts.p[i].mat < slot->n && slot->p[f->parts.p[i].mat] == PROBE_NONE) { slot->p[f->parts.p[i].mat] = 0; PUSH(m, worn, f->parts.p[i].mat); }
    if (worn.n > 1) qsort(worn.p, worn.n, sizeof *worn.p, smaller);
    for (size_t i = 0; i < worn.n; i++) { slot->p[worn.p[i]] = (uint32_t)i; PUSH(m, o->mats, f->mats.p[worn.p[i]].name); }
    for (size_t i = 0; i < f->parts.n; i++) {
        if (parts && !AT(*parts, i)) continue;
        for (size_t t = f->parts.p[i].from; t < f->parts.p[i].to; t++) {
            Tri x;
            for (size_t k = 0; k < 3; k++) {
                const uint32_t v = AT(f->tris, t).v[k];
                if (AT(*to, v) == PROBE_NONE) { to->p[v] = (uint32_t)at.n; PUSH(m, at, AT(f->at, v)); }
                x.v[k] = to->p[v];
            }
            PUSH(m, tris, x);
            PUSH(m, mat.u32, f->parts.p[i].mat < f->mats.n ? slot->p[f->parts.p[i].mat] : (uint32_t)o->mats.n);
            PUSH(m, part.u32, (uint32_t)i);
        }
    }
    for (size_t i = 0; i < f->parts.n; i++) if (!parts || AT(*parts, i)) for (size_t t = f->parts.p[i].from; t < f->parts.p[i].to; t++) for (size_t k = 0; k < 3; k++) AT(*to, AT(f->tris, t).v[k]) = PROBE_NONE;
    o->mesh = mesh_of_tris(m, at, tris);
    if (!mesh_set(m, &o->mesh, "mat", BY_FACE, &mat) || !mesh_set(m, &o->mesh, "part", BY_FACE, &part)) give_up("a triangle without its stuff");
    for (size_t i = 0; i < worn.n; i++) slot->p[worn.p[i]] = PROBE_NONE;
    o->collision = once->hulls;                                             // read by all, grown by none
    return o;
}
/// What a project's art.toml asks of a file of this name; of the tool's own rules only what holds for any model.
static bool ruled(Duty *a, Probed *g) {
    static const char *const OTHERS[] = {"uv", "texel", "color", "degenerate", "flipped", "inside_out", "non_manifold", NULL};
    Mem *m = a->m;
    CheckConfig cfg;
    const ProbeSpots none = {0};
    if (!duty_config(a, &cfg)) return false;
    // As it is called inside, whatever the file is.
    const char *name = g->file.name ? g->file.name : g->name;
    const CheckRules *rules = check_rules(&cfg, name);
    // What no class of the project's is for may be a hero's car or a whole chess set: it is told of only where it is plainly too much for one thing in a game
    // (of 150 good models four are over 120,000 triangles and one over four times that, two have more than 12 stuffs and none more than 23), and it is no fault.
    CheckRules wide_ = *rules;
    // The tool's own files are no other: a recipe's classes have judged it where it was exported, and what a maker's own code wrote (m.write) is a mesh of theirs.
    const bool any = rules == &cfg.defaults;
    if (any) { wide_.budget *= 4; wide_.texture_mb *= 4.f; if (wide_.max_materials < 32) wide_.max_materials = 32; rules = &wide_; }
    Built *b = built(a, g, name, NULL, &(Once){0});
    Mesh welded = mesh_weld(m, &b->mesh, 1e-6f, a->tool->threads);
    b->report = mesh_report(&welded, a->tool->threads);
    CheckFindings l = check_asset(m, b, NULL, rules, a->tool->threads).findings, more = check_file(m, g->bytes.p, g->bytes.n, rules);
    for (size_t i = 0; i < more.n; i++) PUSH(m, l, more.p[i]);
    for (size_t i = 0; i < l.n; i++) {
        const CheckFinding *f = &l.p[i];
        bool told = !strcmp(f->check, "name") && (!g->file.ours || g->file.bones || g->file.clips);
        for (size_t k = 0; OTHERS[k]; k++) told |= !strcmp(f->check, OTHERS[k]);
        const bool much = !strcmp(f->check, "budget");
        const char *t = any && much ? jot_fmt(m, "%zu triangles, more than four times what a thing of no class of its own may have here (%llu)", b->report.tris, (unsigned long long)cfg.defaults.budget) : f->message;
        // Which stuffs have the most of them, where there is more than one.
        size_t most_[3] = {SIZE_MAX, SIZE_MAX, SIZE_MAX};
        for (size_t k = 0; much && g->skins.n > 1 && k < g->skins.n; k++) for (size_t q = 0, x = k; q < 3; q++) if (x != SIZE_MAX && (SPOT(most_, q) == SIZE_MAX || g->skins.p[SPOT(most_, q)].tris < g->skins.p[x].tris)) { const size_t was = SPOT(most_, q); SPOT(most_, q) = x; x = was; }
        for (size_t q = 0; q < 3; q++) if (SPOT(most_, q) != SIZE_MAX) t = jot_fmt(m, "%s%s%s %zu", t, q ? ", " : "; the most are of ", g->skins.p[SPOT(most_, q)].name, g->skins.p[SPOT(most_, q)].tris);
        if (!told) PUSH(m, g->finds, ((ProbeFind){f->check, f->error && !(any && (much || !strcmp(f->check, "materials"))), t, !strcmp(f->check, "budget") ? "fewer triangles, or a larger budget for its class in art.toml: Nanite takes 200,000 as easily" : !strcmp(f->check, "size") ? "scale it (a .glb is in metres)" : f->fix, none, NULL, false, {{0}, {0}, 0.f}}));
    }
    return true;
}
/// A pole laid through a cloth: its end stands out of it. `look` tells of it too, and of all else that goes through something.
static void speared(Mem *m, Probed *g, unsigned threads) {
    ThroughOf of = {.s = &g->form.mesh, .edges = &g->form.edges, .piece = &g->form.piece, .tree = &g->form.tree, .pieces = g->form.pieces.n, .size = g->form.big, .poles = true};
    SIZED(m, of.skip, of.pieces);
    for (size_t i = 0; i < of.pieces; i++) {
        const uint32_t mat = AT(g->file.parts, AT(g->form.pieces, i).part).mat;
        of.skip.p[i] = mat < g->file.mats.n && (g->file.mats.p[mat].clear || g->file.mats.p[mat].blend || g->file.mats.p[mat].cut || g->file.mats.p[mat].glows);
    }
    const Throughs l = through_find(m, &of, threads);
    ProbeSpots at = {0};
    const char *what = "";
    for (size_t i = 0; i < l.n; i++) {
        const Through *t = &l.p[i];
        if (!t->sheet) continue;
        const uint32_t a = AT(g->form.pieces, t->a).part;
        const V3 d = mul(add(AT(g->form.pieces, t->a).lo, AT(g->form.pieces, t->a).hi), .5f);
        PUSH(m, at, ((ProbeSpot){t->at, t->out, 1, a, NULL}));
        what = jot_fmt(m, "%s%s(%.3f, %.3f, %.3f), %s of %s about (%.2f, %.2f, %.2f)", what, at.n > 1 ? "; " : "", (double)t->at.c[0], (double)t->at.c[1], (double)t->at.c[2], probe_mm(m, (double)t->out), AT(g->file.parts, a).name, (double)d.c[0], (double)d.c[1], (double)d.c[2]);
    }
    if (at.n) PUSH(m, g->finds, ((ProbeFind){"speared", false, jot_fmt(m, "%zu pole%s through a cloth, the end out of it: %s", at.n, at.n == 1 ? " goes" : "s go", what), "lay the cloth over that end, or end it under the cloth", at, "m out", false, {{0}, {0}, 0.f}}));
}
static bool looked(Duty *a, const char *rel, Probed *g) {
    Mem *m = a->m;
    if (!opened(a, rel, g)) return false;
    if (!g->file.tris.n) return WRONG(a, "%s holds no triangles%s", rel, g->file.lines ? ", only points or lines" : "");
    g->form = probe_form(m, &g->file, a->tool->threads, &g->finds);
    probe_out(m, &g->file, &g->form, a->tool->threads, &g->finds);
    speared(m, g, a->tool->threads);
    if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
    g->skins = probe_skin(m, &g->file, &g->form, a->tool->threads, &g->finds);
    check_spoilt(m, &g->file, &g->form, a->tool->threads, &g->finds);
    return ruled(a, g);
}

static const char *number(Mem *m, double x) { return x >= 100. ? jot_fmt(m, "%.0f", x) : jot_fmt(m, "%.3g", x); }
static const char *box_of(Mem *m, V3 lo, V3 hi) { const V3 s = sub(hi, lo); return jot_fmt(m, "%.3f x %.3f x %.3f m", (double)s.c[0], (double)s.c[1], (double)s.c[2]); }
static const char *many(Mem *m, size_t n, const char *one) { return jot_fmt(m, "%zu %s%s", n, one, n == 1 ? "" : "s"); }
static const char *skin_said(Mem *m, const ProbeSkin *s) {
    const char *t = jot_fmt(m, "%s: %zu tris", s->name, s->tris);
    if (*s->maps) t = jot_fmt(m, "%s; %s", t, s->maps);
    if (!s->uv) return jot_fmt(m, "%s; no UVs", t);
    if (!*s->maps) return jot_fmt(m, "%s; no pictures; %s", t, many(m, s->charts, "UV piece"));
    t = jot_fmt(m, "%s; %s px/m (%s to %s)", t, number(m, s->texel[1]), number(m, s->texel[0]), number(m, s->texel[2]));
    if (!s->tiles) t = jot_fmt(m, "%s; %.0f %% used", t, s->used * 100.);
    return jot_fmt(m, "%s; %s, %s of seams%s", t, many(m, s->charts, "UV piece"), probe_mm(m, s->seams), s->tiles ? "; tiled" : "");
}
static Tree *line(Mem *m, const char *t) { return jot_words(m, jot_t(t)); }
static Tree *finding(Mem *m, const ProbeFind *f) { return line(m, jot_fmt(m, "%s%s: %s%s%s", f->error ? "ERROR " : "", f->check, f->message, *f->fix ? ". Fix: " : "", f->fix)); }
static bool asks(const Words *l, const char *w) { return duty_among(l, w) || duty_among(l, "all"); }

static Tree *beside(Duty *a, const Probed *g, const char *rel) {
    Mem *m = a->m;
    Probed o = {0};
    if (!duty_figure_file(rel)) return WRONG(a, "beside is a model's file (.glb, .gltf): export the recipe first, or art_diff for two recipes");
    if (!opened(a, rel, &o)) return NULL;
    if (!o.file.tris.n) return WRONG(a, "%s holds no triangles", rel);
    o.form = probe_shape(m, &o.file, a->tool->threads);
    // Triangles that are all no more than a line or a point: to measure to them told that all fits to the hair.
    if (!faces_of(&o.form.mesh)) return WRONG(a, "%s has no surface: each of its triangles is only a line or a point", rel);
    if (!faces_of(&g->form.mesh)) return WRONG(a, "it has no surface to hold beside another: each of its triangles is only a line or a point");
    const ProbeBeside b = probe_beside(m, &g->form, &o.form, a->tool->threads);
    Tree *l = jot_list(m);
    jot_push(m, l, line(m, jot_fmt(m, "%.2f mm apart on average, %.2f %% of its longest side; it is %s, yours %s", b.both * 1e3, b.both / (double)o.form.big * 100., box_of(m, b.lo, b.hi), box_of(m, g->form.lo, g->form.hi))));
    for (int k = 0; k < 2; k++) {
        const ProbeApart *x = k ? &b.other : &b.mine;
        const char *t = jot_fmt(m, "%s: mean %.2f, middle %.2f, 95 in 100 under %.2f, most %.2f mm", k ? "it to yours" : "yours to it", x->mean * 1e3, x->middle * 1e3, x->most95 * 1e3, x->worst * 1e3);
        for (size_t i = 0; i < x->at.n; i++) t = jot_fmt(m, "%s%s%s %s %s", t, i ? "; " : ". Worst: ", probe_at(m, x->at.p[i].at), probe_mm(m, (double)x->at.p[i].much), x->at.p[i].also);
        jot_push(m, l, line(m, t));
    }
    // Two that stand in different places are far apart whatever their shape.
    const V3 off = sub(mul(add(b.lo, b.hi), .5f), mul(add(g->form.lo, g->form.hi), .5f));
    if (len(off) > 0.05f * o.form.big) jot_push(m, l, line(m, jot_fmt(m, "their middles are %s apart, by %s: both are measured as they stand", probe_mm(m, (double)len(off)), probe_at(m, off))));
    return l;
}
static bool sized(Duty *a, Probed *g, const Tree *v) {
    Mem *m = a->m;
    const ProbeSpots none = {0};
    V3 want;
    if (!duty_place(v, &want) || !(want.c[0] >= 0.f && want.c[1] >= 0.f && want.c[2] >= 0.f)) return WRONG(a, "size is [wide, deep, high] in metres, 0 for one that does not matter");
    const V3 is = sub(g->form.hi, g->form.lo);
    const char *t = "";
    // Twenty times too large or more on every side is a slip of the unit, not of the model.
    double least_ = INFINITY;
    for (int k = 0; k < 3; k++) if (want.c[k] > 0.f) least_ = least(least_, (double)(want.c[k] / mostf(is.c[k], 1e-6f)));
    const double cm = !isfinite(least_) || least_ < 20. ? 0. : least_ < 300. ? 100. : 1000.;
    for (int k = 0; k < 3; k++) if (want.c[k] > 0.f && fabsf(is.c[k] / want.c[k] - 1.f) > 0.02f) t = jot_fmt(m, "%s%s%.3f m on %c, asked %.3f (%+.0f %%)", t, *t ? "; " : "", (double)is.c[k], "xyz"[k], (double)want.c[k], (double)(is.c[k] / want.c[k] - 1.f) * 100.);
    if (*t) PUSH(m, g->finds, ((ProbeFind){"size", true, t, cm > 0. ? jot_fmt(m, "size= is in metres, such as [%.3g, %.3g, %.3g]", (double)want.c[0] / cm, (double)want.c[1] / cm, (double)want.c[2] / cm) : "scale it", none, NULL, false, {{0}, {0}, 0.f}}));
    return true;
}
/// What is wrong comes first, then what has places, in the order it was found.
static void ordered(Mem *m, ProbeFinds *l) {
    ProbeFinds o = {0};
    for (int k = 0; k < 2; k++) for (size_t i = 0; i < l->n; i++) if (l->p[i].error == !k) PUSH(m, o, l->p[i]);
    *l = o;
}

/// Whether one of a name's words is one: `Lid_2`, `boxLid`, `drawers`, but no `solid`.
static bool worded(const char *name, const char *word) {
    const size_t n = strlen(word);
    for (size_t i = 0; name[i]; i++) {
        if (strncasecmp(name + i, word, n)) continue;
        const char c = name[i], was = i ? name[i - 1] : '_';
        if (isalpha((unsigned char)was) && !(islower((unsigned char)was) && isupper((unsigned char)c))) continue;
        const char *then = name + i + n + (name[i + n] == 's');
        if (!islower((unsigned char)*then)) return true;
    }
    return false;
}
/// Parts that turn or slide, as their names say and a pivot of their own bears out: all that is judged here is how they lie in the file, and a flap that goes up through a drawer shows
/// in no one pose. Of 93 models of makers it is true of the 9 that have such parts and said of no other. NULL: fewer than two, or clips move them.
static const char *moving_said(Mem *m, const ProbeFile *f, float big) {
    static const char *const WORDS[] = {"lid", "flap", "hasp", "drawer", "door", "hatch", "gate", "shutter", "lever", "trigger", "crank", "pedal", "latch"};
    if (f->clips || f->bones) return NULL;
    Ids seen = {0};
    const char *names = "";
    for (size_t i = 0; i < f->parts.n && i < f->node.n; i++) {
        const uint32_t k = f->node.p[i];
        if (k >= f->stands.n || !f->stands.p[k].name || !(len(f->stands.p[k].at) > 1e-4f * big)) continue;
        bool is = false;
        for (size_t w = 0; w < sizeof WORDS / sizeof *WORDS && !is; w++) is = worded(f->stands.p[k].name, WORDS[w]);
        for (size_t j = 0; j < seen.n && is; j++) is = seen.p[j] != k;
        if (!is) continue;
        PUSH(m, seen, k);
        if (seen.n <= 3) names = jot_fmt(m, "%s%s%s", names, seen.n > 1 ? ", " : "", f->stands.p[k].name);
    }
    return seen.n < 2 ? NULL : jot_fmt(m, "%s%s move: this is one pose, and ra.works(..).go() tries the whole way", names, seen.n > 3 ? jot_fmt(m, " and %zu more", seen.n - 3) : "");
}

Tree *duty_probed(Duty *a, const char *rel) {
    Mem *m = a->m;
    Probed g = {0};
    const Words more = duty_names(a, "more");
    const char *with = duty_said(a, a->req, "beside");
    const Tree *high = jot_get(a->req, "high");
    const Tree *size = jot_get(a->req, "size");
    Tree *moves = NULL;
    const size_t n = strlen(rel);
    if (n < 4 || strcasecmp(rel + n - 4, ".fbx")) {
        if (!looked(a, rel, &g) || (size->kind != JSON_NULL && !sized(a, &g, size))) return NULL;
    } else if (with || high->kind != JSON_NULL || size->kind != JSON_NULL || more.n) return WRONG(a, "beside, high, size and more are for a .glb or .gltf");
    // What has bones or moves is told of as `rig` tells it, and its shape after that.
    if (!(g.form.big > 0.f) || g.file.bones || g.file.clips) {
        FigureCall *k = duty_figures(a);
        k->more = more.p; k->asks = more.n;
        moves = service_file_said(k, rel);
        k->asks = 0;
        if (!moves) { if (k->wrong) a->wrong = k->wrong; else if (!(g.form.big > 0.f)) return WRONG(a, "%s: nothing in it to look at", rel); if (k->wrong) return NULL; }
        if (!(g.form.big > 0.f)) return moves;
    }
    const ProbeFile *f = &g.file;
    const ProbeForm *s = &g.form;
    Tree *held = high->kind != JSON_NULL ? duty_onto(a, f, high, &g.finds) : NULL;
    if (a->wrong) return NULL;
    ordered(m, &g.finds);
    Tree *v = moves ? moves : jot_object(m), *l = jot_list(m), *of = moves ? jot_object(m) : v, *skins = jot_list(m);
    if (!moves) jot_set(m, v, "path", jot_words(m, jot_t(rel)));
    size_t failed = 0;
    const char *t = jot_fmt(m, "%zu tris, %s, %s, %s; %s, %.3g m2, low at z %.3f; %s", f->tris.n, many(m, f->parts.n, "part"), many(m, s->pieces.n, "loose piece"), many(m, g.skins.n, "material"), box_of(m, s->lo, s->hi), s->area, fabsf(s->lo.c[2]) < 5e-4f ? 0. : (double)s->lo.c[2],
        !s->open ? "closed" : s->under > 0. ? jot_fmt(m, "%zu open edges, %s of them on the ground", s->open, probe_mm(m, s->under)) : jot_fmt(m, "%zu open edges", s->open));
    if (s->aloft) t = jot_fmt(m, "%s; %s in the air, the furthest %s from all else, at %s%s%s", t, many(m, s->aloft, "piece"), probe_mm(m, (double)s->gap.much), probe_at(m, s->gap.at), s->gap.part < f->parts.n && f->parts.n > 1 ? " on " : "", s->gap.part < f->parts.n && f->parts.n > 1 ? f->parts.p[s->gap.part].name : "");
    if (f->hulls.n) t = jot_fmt(m, "%s; %s to bump into", t, many(m, f->hulls.n, "hull"));
    if (f->lines) t = jot_fmt(m, "%s; %s of points or lines not looked at", t, many(m, f->lines, "surface"));
    const char *moving = moving_said(m, f, s->big);
    if (moving) t = jot_fmt(m, "%s; %s", t, moving);
    jot_set(m, of, "is", line(m, t));
    for (size_t i = 0; i < g.skins.n && (i < 6 || asks(&more, "skins")); i++) jot_push(m, skins, line(m, skin_said(m, &g.skins.p[i])));
    if (g.skins.n > skins->n) jot_push(m, skins, line(m, jot_fmt(m, "%zu more: more=[\"skins\"]", g.skins.n - skins->n)));
    jot_set(m, of, "skins", skins);
    const char *hushed = "";
    for (size_t i = 0; i < g.finds.n; i++) {
        const ProbeFind *x = &g.finds.p[i];
        failed += x->error;
        if (x->quiet && !asks(&more, x->check)) {
            // One that there is nothing to do about is told to who asks, and not hinted at.
            if (!strncmp(x->fix, "nothing", 7)) continue;
            // Each kind once, where it is first met.
            size_t many = 0;
            bool first = true;
            for (size_t k = 0; k < g.finds.n; k++) if (g.finds.p[k].quiet && !strcmp(g.finds.p[k].check, x->check)) { many++; first &= k >= i; }
            if (first) hushed = many > 1 ? jot_fmt(m, "%s%s%s x%zu", hushed, *hushed ? ", " : "", x->check, many) : jot_fmt(m, "%s%s%s", hushed, *hushed ? ", " : "", x->check);
            continue;
        }
        jot_push(m, l, finding(m, x));
    }
    jot_set(m, of, "findings", l);
    // Whoever wrote the file by hand looks for a place there in the file's own numbers, and glTF has y up.
    bool placed = false;
    for (size_t i = 0; i < g.finds.n; i++) placed |= g.finds.p[i].at.n && (!g.finds.p[i].quiet || asks(&more, g.finds.p[i].check));
    if (placed && n > 4 && (!strcasecmp(rel + n - 4, ".glb") || !strcasecmp(rel + n - 5, ".gltf"))) jot_set(m, of, "places_are", jot_words(m, jot_t("z up, front to -y: x, -z, y of the file")));
    if (*hushed) jot_set(m, of, "maybe", line(m, jot_fmt(m, "%s: more=[one of these] tells it", hushed)));
    if (held && held->n) jot_set(m, of, "high", held);
    if (with) { Tree *b = beside(a, &g, with); if (!b) return NULL; jot_set(m, of, "beside", b); }
    // For who asks: every place, of what is named.
    Tree *places = NULL;
    for (size_t i = 0; i < g.finds.n; i++) {
        const ProbeFind *x = &g.finds.p[i];
        if (!x->at.n || !asks(&more, x->check)) continue;
        Tree *all = jot_list(m);
        for (size_t k = 0; k < x->at.n && k < 60; k++) {
            const ProbeSpot *p = &x->at.p[k];
            jot_push(m, all, line(m, jot_fmt(m, "%s %s %s x%u%s%s", probe_at(m, p->at), p->part < f->parts.n ? f->parts.p[p->part].name : "", number(m, (double)p->much), p->many, p->also ? " " : "", p->also ? p->also : "")));
        }
        if (!places) places = jot_object(m);
        jot_set(m, places, jot_fmt(m, "%s%s%s", x->check, x->unit ? ", " : "", x->unit ? x->unit : ""), all);
    }
    if (places) jot_set(m, of, "places", places);
    if (asks(&more, "parts")) {
        Tree *all = jot_list(m);
        LIST(Box3, Boxes);
        Boxes boxes = {0};
        SIZED(m, boxes, f->parts.n);
        for (size_t i = 0; i < f->parts.n && i < 200; i++) {
            const ProbePart *p = &f->parts.p[i];
            if (p->from == p->to) continue;
            Box3 b = {AT(f->at, AT(f->tris, p->from).v[0]), AT(f->at, AT(f->tris, p->from).v[0])};
            for (size_t k = p->from; k < p->to; k++) for (size_t c = 0; c < 3; c++) { b.lo = lower(b.lo, AT(f->at, AT(f->tris, k).v[c])); b.hi = upper(b.hi, AT(f->at, AT(f->tris, k).v[c])); }
            size_t pieces = 0;
            for (size_t k = 0; k < s->pieces.n; k++) pieces += s->pieces.p[k].part == i;
            jot_push(m, all, line(m, jot_fmt(m, "%s: %zu tris, %s, %s to %s, %s", p->name, p->to - p->from, p->mat < f->mats.n ? f->mats.p[p->mat].name : "no material", probe_at(m, b.lo), probe_at(m, b.hi), many(m, pieces, "piece"))));
        }
        jot_set(m, of, "parts", all);
    }
    for (size_t i = 0; i < more.n; i++) {
        bool is = !strcmp(more.p[i], "all") || !strcmp(more.p[i], "parts") || !strcmp(more.p[i], "skins");
        // What there is none of is said so, and is no wrong call.
        static const char *const CHECKS[] = {"hole", "one_sided", "crowded", "turned", "inside_out", "through", "flat", "against", "normals", "thin", "slot", "spike", "in_air", "glass", "glass_rim", "into", "speared", "shows", "sunk", "foot",
            "uv", "uv_lost", "uv_outside", "uv_stretch", "uv_overlap", "uv_waste", "texels_uneven", "normal_mirrored",
            "normal_not", "normal_green", "normal_mixed", "color_dark", "color_bright", "metal_unsaid", "metal_copy", "metal_dark", "metal_named", "cut_empty", "buried", "uv_bleed", "blurred", "streaks", "tile_edge", "repeats", "light_painted"}, *const MOVES[] = {"torn", "poke", "jump", "loop", "slide", "ground", "touch", "balance", "clip", "stretch", "hinge", "weight", "arc", "settle", "lifeless", "held", "length",
            "root", "name", "sides", "weights", "size", "file",
            "odd_one", "flicker", "crack", "smeared", "tilted", "origin", "lod_lost", "seam"};
        const char *names = "all, parts, skins";
        bool found = is;
        for (size_t k = 0; k < g.finds.n; k++) found |= !strcmp(more.p[i], g.finds.p[k].check);
        is = found;
        for (size_t k = 0; k < sizeof CHECKS / sizeof *CHECKS; k++) { is |= !strcmp(more.p[i], CHECKS[k]); names = jot_fmt(m, "%s, %s", names, CHECKS[k]); }
        for (size_t k = 0; moves && k < sizeof MOVES / sizeof *MOVES; k++) {
            is |= !strcmp(more.p[i], MOVES[k]);
            found |= !strcmp(more.p[i], MOVES[k]);              // they stand with the clips
            names = jot_fmt(m, "%s, %s", names, MOVES[k]);
        }
        if (is && !found) {
            if (!places) jot_set(m, of, "places", places = jot_object(m));
            jot_set(m, places, more.p[i], line(m, "none"));
        }
        if (!is) return WRONG(a, "more has no `%s`; it takes %s", more.p[i], names);
    }
    if (failed) jot_set(m, of, "failed", jot_whole(m, (int64_t)failed));
    if (moves) jot_set(m, v, "shape", of);
    return v;
}
/// What spoils a file's picture or an engine will show, beside a picture of it: `wrong`, at most three. Not what only its unpacked pictures tell, for that takes longer than the view: `look` has it.
void duty_great(Duty *a, const char *rel, Tree *v) {
    enum { GREAT = 3 };
    Mem *m = a->m;
    const size_t n = strlen(rel);
    Bytes b;
    ProbeFile f;
    const char *p;
    Tree *no = NULL;
    if (n < 4 || (strcasecmp(rel + n - 4, ".glb") && strcasecmp(rel + n - 4, ".npz")) || !v || jot_none(jot_get(v, "path")) || !jot_none(jot_get(v, "wrong"))) return;
    // The view itself has said what stops it from being read.
    if (!(p = service_inside(m, a->root, jot_t(rel), &no)) || service_read(m, p, false, &b) || import_over(m, &b)) return;
    const char *why = probe_read(m, b.p, b.n, &f);
    if (why) { Tree *l = jot_list(m); jot_push(m, l, jot_words(m, jot_t(why))); jot_set(m, v, "wrong", l); return; }
    const ProbeGreats g = probe_great(m, &f, NULL, a->tool->threads);
    Tree *l = jot_list(m);
    for (size_t i = 0; i < g.n && i < GREAT; i++) jot_push(m, l, jot_words(m, jot_t(jot_fmt(m, "%s: %s%s%s", g.p[i].check, g.p[i].placed ? probe_at(m, g.p[i].at) : "", g.p[i].placed ? " (z up): " : "", g.p[i].text))));
    if (l->n) jot_set(m, v, "wrong", l);
}
bool duty_probe_found(Duty *a, const char *rel, Tree **out) {
    Mem *m = a->m;
    Probed g = {0};
    const size_t n = strlen(rel);
    *out = jot_list(m);
    if (n >= 4 && !strcasecmp(rel + n - 4, ".fbx")) return true;
    if (!looked(a, rel, &g)) return false;
    for (size_t i = 0; i < g.finds.n; i++) {
        const ProbeFind *f = &g.finds.p[i];
        if (f->quiet) continue;
        Tree *o = jot_object(m);
        jot_set(m, o, "check", jot_words(m, jot_t(f->check)));
        jot_set(m, o, "severity", jot_words(m, jot_t(f->error || !strcmp(f->check, "bare") ? "error" : "warning")));
        jot_set(m, o, "message", jot_words(m, jot_t(f->message)));
        jot_set(m, o, "fix", jot_words(m, jot_t(f->fix)));
        jot_push(m, *out, o);
    }
    return true;
}
/// How much there is at one place, by what its finding counts.
static const char *much_said(Mem *m, const ProbeFind *f, const ProbeSpot *s) {
    const char *u = f->unit ? f->unit : "", *t = "";
    if (!strcmp(u, "count")) t = s->many > 1 ? jot_fmt(m, "%u %s", s->many, f->marks.lines.n && strcmp(f->check, "flat") ? "edges" : "faces") : "";
    else if (!strcmp(u, "m2")) t = jot_fmt(m, "%s cm2", number(m, (double)s->much * 1e4));
    else if (!strcmp(u, "pixels")) t = jot_fmt(m, "%s pixels", number(m, (double)s->much));
    else if (!strcmp(u, "m") || !strncmp(u, "m ", 2)) t = u[1] && strncmp(u, "m2", 2) ? jot_fmt(m, "%s%s", probe_mm(m, (double)s->much), u + 1) : probe_mm(m, (double)s->much);
    return s->also && strncmp(u, "m to", 4) ? jot_fmt(m, "%s%s%s", t, *t ? ", " : "", s->also) : t;
}
/// And of its worst place what the finding is, as its words have it before they come to the places.
static const char *told_first(Mem *m, const ProbeFind *f, const ProbeSpot *s) {
    const char *much = much_said(m, f, s), *end = f->message + strlen(f->message);
    for (const char *p = f->message; *p && p < end; p++) if ((!strncmp(p, ": ", 2) && (p[2] == '(' || (p[2] >= '0' && p[2] <= '9'))) || !strncmp(p, " at (", 5)) end = p;
    const char *t = jot_word_of(m, (Text){f->message, (size_t)(end - f->message)});
    return *much && f->at.n > 1 ? jot_fmt(m, "%s; here %s", t, much) : t;
}
bool duty_probe_places(Duty *a, const char *rel, const Bytes *file, const CheckFindings *checks, struct SightFaultsOf *out) {
    // What the checks of a recipe's model call what these call otherwise.
    static const char *const SAME[][2] = {{"non_manifold", "crowded"}, {"flipped", "turned"}, {"open", "hole"}, {"degenerate", "flat"}};
    Mem *m = a->m;
    Probed *g = NEW(m, Probed, {0});
    const char *why;
    if (file) { g->bytes = *file; if ((why = probe_read(m, file->p, file->n, &g->file))) return WRONG(a, "%s: %s", rel, why); }
    else if (!opened(a, rel, g)) return false;
    if (!g->file.tris.n) return true;
    g->file.marked = true;
    g->form = probe_form(m, &g->file, a->tool->threads, &g->finds);
    probe_out(m, &g->file, &g->form, a->tool->threads, &g->finds);
    speared(m, g, a->tool->threads);
    if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
    g->skins = probe_skin(m, &g->file, &g->form, a->tool->threads, &g->finds);
    check_spoilt(m, &g->file, &g->form, a->tool->threads, &g->finds);
    if (!checks && !ruled(a, g)) return false;
    for (size_t c = 0; c < (checks ? checks->n : 1); c++) {
        const CheckFinding *is = checks ? &checks->p[c] : NULL;
        const char *name = is ? is->check : NULL;
        bool has = false;
        if (is && !faults_wanted(out, is->check)) continue;
        for (size_t k = 0; is && k < sizeof SAME / sizeof *SAME; k++) if (!strcmp(SAME[k][0], name)) name = SAME[k][1];
        for (size_t i = 0; i < g->finds.n; i++) {
            const ProbeFind *f = &g->finds.p[i];
            if (is ? strcmp(f->check, name) != 0 : !faults_wanted(out, f->check) || (f->quiet && !out->only.n)) continue;
            if (!f->at.n) { if (!is) faults_beside(m, out, f->check); continue; }
            has = true;
            for (size_t k = 0; k < f->at.n && k < SIGHT_PLACES; k++) {
                const ProbeSpot *s = &f->at.p[k];
                // A piece is as large as it is.
                const float reach = f->marks.reach > 0.f ? f->marks.reach : f->marks.lines.n ? s->much * 1.5f : g->form.big * 2.f;
                PUSH(m, out->l, ((SightFault){.check = is ? is->check : f->check, .says = k ? much_said(m, f, s) : told_first(m, f, s), .error = is ? is->error : f->error, .nth = k, .at = s->at, .reach = reach, .faces = f->marks.faces.n ? &f->marks.faces : NULL, .lines = f->marks.lines.n ? &f->marks.lines : NULL, .how = f->unit && !strcmp(f->unit, "m round") ? SIGHT_RIM : SIGHT_HERE}));
            }
        }
        if (!is || has) continue;
        if (!is->has_put) { faults_beside(m, out, is->check); continue; }
        static const char *const PIECE[] = {"floats", "unfastened", "loose_end", "off_centre", "inside_out", NULL}, *const SIDE_[] = {"coarse", "untouched", NULL};
        SightHow how = SIGHT_HERE;
        for (int k = 0; PIECE[k]; k++) if (!strcmp(is->check, PIECE[k])) how = SIGHT_PIECE;
        for (int k = 0; SIDE_[k]; k++) if (!strcmp(is->check, SIDE_[k])) how = SIGHT_SIDE;
        PUSH(m, out->l, ((SightFault){.check = is->check, .says = duty_placeless(m, is->message), .error = is->error, .at = is->put, .how = how}));
    }
    return true;
}
bool duty_probe_made(Duty *a, const char *rel, const Words *only, Made *out) {
    Mem *m = a->m;
    Probed g = {0};
    if (!opened(a, rel, &g)) return false;
    const ProbeFile *f = &g.file;
    *out = (Made){0};
    out->r.recipe = NEW(m, RRecipe, {0});
    Words names = {0};
    for (size_t i = 0; i < f->parts.n; i++) if (!duty_among(&names, f->parts.p[i].name)) PUSH(m, names, f->parts.p[i].name);
    Words want = only ? *only : names;
    Once once = {0};
    Flags parts = {0};
    SIZED(m, parts, f->parts.n);
    for (size_t i = 0; i < want.n; i++) {
        const char *name = want.p[i];
        const bool all = only && (!strcmp(name, "all") || (!strcmp(name, g.name) && !duty_among(&names, name)));
        for (size_t k = 0; k < f->parts.n; k++) parts.p[k] = all || !strcmp(f->parts.p[k].name, name);
        if (!all && !duty_among(&names, name)) {
            const char *l = "all";
            for (size_t k = 0; k < names.n && k < 30; k++) l = jot_fmt(m, "%s, %s", l, names.p[k]);
            return WRONG(a, "%s has no part %s; it has %s%s", rel, name, l, names.n > 30 ? " .." : "");
        }
        Built *b = built(a, &g, name, &parts, &once);
        b->report = mesh_report(&b->mesh, a->tool->threads);
        PUSH(m, out->ones, ((BuiltOne){.name = name, .built = b}));
    }
    return true;
}
/// `{"turn": node, "axis": "z", "to": 110}` of a model's file: what the node and all that hangs on it meet on the way there.
Tree *duty_turned(Duty *a, const char *rel, const Tree *q) {
    static const char *const AXES[] = {"x", "y", "z"};
    enum { TOLD = 12 };
    Mem *m = a->m;
    Probed g = {0};
    V3 way = {{0.f, 0.f, 1.f}}, at;
    double to = 90.;
    const char *name = duty_said(a, q, "turn"), *names = "", *axis = duty_said(a, q, "axis");
    const Tree *by = jot_get(q, "axis"), *stands = jot_get(q, "at");
    if (!name) return WRONG(a, "turn is a node by its name: {\"turn\": \"Door\", \"axis\": \"z\", \"to\": 110}, in degrees; at= another place than its own to turn about");
    for (size_t i = 0; i < q->n; i++) {
        const char *k = jot_word_of(m, q->p[i].key);
        if (strcmp(k, "turn") && strcmp(k, "axis") && strcmp(k, "to") && strcmp(k, "at")) return WRONG(a, "turn has no `%s`; it takes axis, to (degrees) and at", k);
    }
    if (axis) { size_t k = 0; while (k < 3 && strcmp(axis, AXES[k])) k++; if (k == 3) return WRONG(a, "axis is x, y or z (up), or a way [x, y, z]"); way = v3(k == 0, k == 1, k == 2); }
    else if (by->kind != JSON_NULL && (!duty_place(by, &way) || !(len(way) > 1e-6f) || !(len(way) < 1e6f))) return WRONG(a, "axis is x, y or z (up), or a way [x, y, z]");
    if (jot_get(q, "to")->kind != JSON_NULL && (!duty_number(q, "to", &to) || !(fabs(to) >= .1 && fabs(to) <= 360.))) return WRONG(a, "to is how many degrees it turns, up to 360 one way or the other");
    if (!opened(a, rel, &g)) return NULL;
    if (!g.file.tris.n) return WRONG(a, "%s holds no triangles", rel);
    uint32_t node = PROBE_NONE;
    for (size_t i = 0; i < g.file.stands.n; i++) {
        const char *is = g.file.stands.p[i].name;
        if (!strcmp(is, name) && node == PROBE_NONE) node = (uint32_t)i;
        if (i < 40) names = jot_fmt(m, "%s%s%s", names, i ? ", " : "", is);
    }
    if (node == PROBE_NONE) return WRONG(a, "%s has no node %s; it has %s%s", rel, name, names, g.file.stands.n > 40 ? " .." : "");
    at = g.file.stands.p[node].at;
    if (stands->kind != JSON_NULL && !duty_place(stands, &at)) return WRONG(a, "at is a place [x, y, z] in metres");
    if (!(len(at) < 1e6f)) return WRONG(a, "at is a place [x, y, z] in metres");
    g.form = probe_shape(m, &g.file, a->tool->threads);
    probe_pieces(m, &g.file, &g.form);
    if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
    const ProbeTurned t = probe_turned(m, &g.file, &g.form, node, at, way, (float)to, a->tool->threads);
    if (!t.tris) return WRONG(a, "nothing hangs on %s that could turn", name);
    if (t.tris == g.form.mesh.corners.n / 3) return WRONG(a, "all of %s hangs on %s: nothing is left that it could meet", rel, name);
    Tree *v = jot_object(m), *o = jot_object(m), *l = jot_list(m);
    const char *with = "";
    size_t n = 0;
    for (size_t i = 0; i < g.file.parts.n; i++) if (probe_hangs(&g.file, g.file.node.p[i], node) && n++ < TOLD) with = jot_fmt(m, "%s%s%s", with, *with ? ", " : "", g.file.parts.p[i].name);
    jot_set(m, o, "node", jot_words(m, jot_t(name)));
    jot_set(m, o, "turns", jot_say(m, "%zu tris: %s%s", t.tris, with, n > TOLD ? " .." : ""));
    jot_set(m, o, "about", jot_say(m, "%s, to %g degrees", probe_at(m, at), to));
    if (!t.met.n) jot_set(m, o, "free", jot_bool(m, true));
    else {
        float first = 1e9f;
        for (size_t i = 0; i < t.met.n; i++) if (fabsf(t.met.p[i].from) < fabsf(first)) first = t.met.p[i].from;
        jot_set(m, o, "free_to", jot_real(m, round((double)first * 10.) / 10.));
        for (size_t i = 0; i < t.met.n && i < TOLD; i++) {
            const ProbeMeets *x = &t.met.p[i];
            jot_push(m, l, jot_say(m, "%s meets %s at %.3g degrees, at %s", g.file.parts.p[x->mine].name, g.file.parts.p[x->other].name, (double)x->till, probe_at(m, x->at)));
        }
        if (t.met.n > TOLD) jot_push(m, l, jot_say(m, "%zu more", t.met.n - TOLD));
        jot_set(m, o, "meets", l);
    }
    jot_set(m, v, "turn", o);
    return v;
}
