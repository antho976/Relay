// A figure that answers what a picture asks of it: `Given` of src/render/draw.rs, as far as it is about bones.
#include "shown/rig.h"
#include "shown/near.h"
#include "fig/fig.h"
#include "shown/in.h"

Bvh solid_tree(Mem *mem, const Mesh *m, unsigned threads);       // solid/in.h
RBoneRecipes fig_bones(Mem *m, const Figure *f, Pose g);         // fig/say.h

/// Its pose, and how much of each shape its face has. With no clip its hands are shut on what they hold all the same.
static Pose posed(Mem *m, const Figure *f, DrawPose at, Floats *amounts) {
    *amounts = (Floats){0};
    if (at.clip < 0) return hold_standing(m, f);
    const Clip *c = &AT(f->clips, (size_t)at.clip);
    const float end = clip_length(c);
    float t = at.time;
    if (clip_round(c) && end > 0.f && t > end) { t = fmodf(t, end); if (t < 0.f) t += end; } else t = withinf(t, 0.f, end);
    Pose p = {0};
    t = clip_near(m, c, t, at.off, &p);
    // Face shapes change by frame as bones do.
    const float x = t * c->fps;
    size_t i = place((double)x);
    const size_t last = c->morphs.n ? c->morphs.n - 1 : 0;
    if (i > last) i = last;
    if (i + 1 < c->morphs.n) {
        const Floats *a = &c->morphs.p[i], *b = &c->morphs.p[i + 1];
        for (size_t k = 0; k < a->n && k < b->n; k++) PUSH(m, *amounts, a->p[k] + (b->p[k] - a->p[k]) * withinf(x - (float)i, 0.f, 1.f));
    } else if (i < c->morphs.n) *amounts = c->morphs.p[i];
    return p;
}
void shown_moves(Mem *m, const ShownBody *b, DrawPose at, Xfs *moves, Floats *amounts) {
    *moves = (Xfs){0};
    *amounts = (Floats){0};
    if (at.clip < 0) return;
    const Pose p = posed(m, b->f, at, amounts);
    rig_moves(m, b->f, p, moves);
}
static bool mesh(const void *of, Mem *m, DrawPose at, Mesh *out) {
    const ShownBody *b = of;
    Floats amounts;
    const Pose p = posed(m, b->f, at, &amounts);
    *out = lining_posed(m, b->f, p, amounts, b->threads);
    return true;
}
static bool joint(const void *of, Text name, uint32_t *which) {
    const Figure *f = ((const ShownBody *)of)->f;
    for (size_t i = 0; i < f->joints.n; i++) if (strlen(f->joints.p[i].name) == name.n && !memcmp(f->joints.p[i].name, name.p, name.n)) { *which = (uint32_t)i; return true; }
    return false;
}
static Trs now(Mem *m, const Figure *f, DrawPose at, uint32_t which) { Floats amounts; const Pose p = rig_where(m, f, posed(m, f, at, &amounts)); return AT(p, which); }
static V3 bone(const void *of, DrawPose at, uint32_t which) {
    Mem own;
    mem_open(&own);
    const V3 o = now(&own, ((const ShownBody *)of)->f, at, which).t;
    mem_close(&own);
    return o;
}
/// A place on a bone as a recipe says one: `head+0,.1,.12`, `spine_04:.5@0`. It goes with the bone.
static bool spot(Mem *m, const Figure *f, Pose rest, Text name, uint32_t which, V3 *out, const char **why) {
    const RBoneRecipes bones = fig_bones(m, f, rest);
    CallRead read = {m, call_near(star_open(m, NULL)), NULL};
    const char *said = rig_words(m, "%.*s", (int)name.n, name.p);
    V3 p;
    if (strchr(said, '@')) {
        const PlaceAsk ask = call_line_ask(&read, &bones);
        OnSkin on;
        const Bvh tree = solid_tree(m, &f->mesh, 1);
        if (!mount_point(m, &ask, &tree, said, NULL, &on, why)) return false;
        p = on.at;
    } else {
        RReal6 l;
        if (!call_line_look(&read, &bones, name, &l)) { *why = read.why; return false; }
        p = v3((float)l.c[0], (float)l.c[1], (float)l.c[2]);
    }
    // As seen from its bone.
    const Trs here = {.t = p, .r = TRS_HERE.r, .s = TRS_HERE.s}, was = trs_from(&here, &AT(rest, which));
    *out = was.t;
    return true;
}
static bool mount(const void *of, DrawPose at, Text name, uint32_t which, V3 *out, Mem *m, const char **why) {
    const Figure *f = ((const ShownBody *)of)->f;
    V3 p;
    if (!spot(m, f, rig_stands(m, f), name, which, &p, why)) return false;
    const Trs is = now(m, f, at, which);
    *out = trs_point(&is, p);
    return true;
}
bool shown_spot(Mem *m, const ShownBones *bones, const Mesh *mesh, Text name, uint32_t which, V3 *out, const char **why) {
    Figure f = {.mesh = *mesh};
    Pose rest = {0};
    V3 p;
    for (size_t i = 0; i < bones->n; i++) {
        const ShownBone *b = &bones->p[i];
        PUSH(m, f.joints, ((Joint){.name = b->name, .parent = b->up}));
        PUSH(m, rest, ((Trs){.t = b->at, .r = {{b->turn[0], b->turn[1], b->turn[2], b->turn[3]}}, .s = b->size}));
    }
    if (!spot(m, &f, rest, name, which, &p, why)) return false;
    *out = trs_point(&AT(rest, which), p);
    return true;
}
static uint32_t holds(const void *of, uint32_t point) { const Figure *f = ((const ShownBody *)of)->f; return point < f->skin.n ? f->skin.p[point].c[0].bone : 0; }
static void points(const void *of, Mem *m, DrawPose at, const uint32_t *some, size_t n, V3 *out) {
    const Figure *f = ((const ShownBody *)of)->f;
    Floats amounts;
    Ids which = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, which, some[i]);
    const V3s p = rig_points(m, f, posed(m, f, at, &amounts), which);
    copy(out, p.p, n * sizeof *out);
}
static Floats moments(const void *of, Mem *m, int clip, uint32_t most_) { const Figure *f = ((const ShownBody *)of)->f; return watch_moments(m, f, &AT(f->clips, (size_t)clip), most_); }

const ShownBody *shown_of(const DrawModel *a) { return a->body && a->body->mesh == mesh ? a->of : NULL; }
static DrawNames names(Mem *m, const Words *w) { DrawNames o = {0}; for (size_t i = 0; i < w->n; i++) PUSH(m, o, w->p[i]); return o; }
static DrawModel *model(Mem *m, const Figure *f, unsigned threads) {
    size_t cap = 0, one = 0, two = 0;
    ShownBody *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
    DrawBody *by = mem_grow(m, NULL, &one, 1, sizeof *by);
    DrawModel *o = mem_grow(m, NULL, &two, 1, sizeof *o);
    *b = (ShownBody){f, threads};
    *by = (DrawBody){mesh, joint, bone, mount, holds, points, moments, shown_grooms(f), shown_groom, shown_guides, shown_strands};
    *o = (DrawModel){.name = f->name, .mesh = f->mesh, .mats = names(m, &f->mats), .named = names(m, &f->named), .parts = names(m, &f->parts), .thing = !f->skin.n || f->joints.n < 3, .poses = f->holds.n != 0, .of = b, .body = by};
    for (size_t i = 0; i < f->joints.n; i++) PUSH(m, o->joints, f->joints.p[i].name);
    for (size_t i = 0; i < f->clips.n; i++) PUSH(m, o->clips, ((DrawClip){f->clips.p[i].name, clip_length(&f->clips.p[i]), clip_round(&f->clips.p[i])}));
    return o;
}
static const Json *listed(Mem *m, const Jsons *l) {
    size_t cap = 0;
    Json *o = mem_grow(m, NULL, &cap, 1, sizeof *o);
    *o = (Json){.kind = JSON_LIST, .n = l->n};
    o->list = l->p;
    return o;
}
static ShownFigure shown(Mem *m, const Figure *whole, const Figure *combed, const Figure *made, unsigned threads) {
    ShownFigure o = {.whole = model(m, whole, threads), .combed = combed ? model(m, combed, threads) : NULL, .hairy = whole->hairy.n != 0, .made = made};
    o.look.materials = listed(m, &whole->look.materials);
    o.look.textures = listed(m, &whole->look.textures);
    for (size_t i = 0; i < whole->look.images.n; i++) { const Bytes *b = &whole->look.images.p[i].bytes; PUSH(m, o.look.images, ((LookImage){b->p, b->n})); }
    const Layer *worn = mesh_layer(&made->mesh, "worn");
    for (size_t i = 0; made->clips.n && worn && worn->data.kind == OF_U32 && i < worn->data.u32.n; i++) o.folds |= worn->data.u32.p[i] > 0;
    RigFindings grips = {0};
    hold_check(m, whole, &grips);
    for (size_t i = 0; i < grips.n; i++) if (grips.p[i].error) PUSH(m, o.grips, rig_words(m, "%s. %s", grips.p[i].message, grips.p[i].fix));
    return o;
}
bool shown_figure(Mem *m, const Figure *made, const FigMaps *maps, const char *name, unsigned threads, ShownFigure *out, const char **why) {
    Mem own;                                 // the file it is read from is made on the way
    mem_open(&own);
    const Figure *bare = shown_combed(&own, made), *whole = maps->n ? shown_filed(&own, made, &bare, maps, name, threads, why) : shown_plain(&own, made);
    if (!whole) { MEM_KEEP(m, &own, MEM_ROOT(*why)); return false; }
    *out = shown(&own, whole, bare, made, threads);
    MEM_KEEP(m, &own, MEM_ROOT(*out));
    return true;
}
bool shown_file(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, ShownFigure *out, const char **why) {
    size_t cap = 0;
    Figure *f = mem_grow(m, NULL, &cap, 1, sizeof *f);
    if (!fig_read(m, bytes, n, name, threads, f, why)) return false;
    *out = shown(m, f, NULL, f, threads);
    return true;
}

// ---- what its clip has round it
Givens shown_round(Mem *m, const Given *g, int clip, const Box3s *there, unsigned threads) {
    const ShownBody *of = shown_of(g->model);
    if (!of) return (Givens){0};
    const Figure *f = of->f;
    const Xf put = draw_place(g, &(DrawCell){0});
    const LevelRounds l = level_round(m, &AT(f->clips, (size_t)clip), &put, g->ask.time, there, threads);
    Givens out = {0};
    for (size_t i = 0; i < l.n; i++) {
        const LevelRound *t = &l.p[i];
        size_t cap = 0;
        DrawModel *a = mem_grow(m, NULL, &cap, 1, sizeof *a);
        *a = (DrawModel){.name = t->name, .mesh = t->mesh, .thing = true};
        PUSH(m, a->mats, t->name);
        Given o = {.model = a, .ask = g->ask, .put = g->put, .beside = true};
        o.ask.of = t->name;
        o.ask.clip = NULL;
        o.ask.mats = (NamedMats){0};
        if (t->carried) o.carried = (DrawCarried){t->carried, level_carried};
        Material mat = material_plain();
        mat.name = t->name;
        mat.color = t->color;
        mat.rough = t->rough;
        PUSH(m, o.mats, mat);
        PUSH(m, out, o);
    }
    return out;
}
