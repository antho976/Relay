// What src/rig/act.rs does besides making one clip (judge.h): a clip of a file put on this body, and which clips are tried before all is made.
#include "file/bytes.h"
#include "judge/judge.h"
#include "retarget/retarget.h"
#include "rig/motion.h"

bool judge_need(Mem *m, const Figure *f, const char *clip, const Clip **out, const char **why) {
    Bytes l = {0};
    for (size_t i = 0; clip && i < f->clips.n; i++) if (!strcmp(f->clips.p[i].name, clip)) { *out = &f->clips.p[i]; return true; }
    // One text that grows: each name with all before it anew was 2 GB for a file of 20,000 clips.
    for (size_t i = 0; i < f->clips.n; i++) { bytes_put(m, &l, ", ", i ? 2 : 0); bytes_put(m, &l, f->clips.p[i].name, strlen(f->clips.p[i].name)); }
    PUSH(m, l, 0);
    const char *all = (const char *)l.p;
    if (clip) *why = rig_words(m, "no clip named %s; it has %s", clip, all);
    else if (f->clips.n == 1) { *out = f->clips.p; return true; }
    else *why = f->clips.n ? rig_words(m, "name a clip: %s", all) : "it has no clips";
    return false;
}
static void one(const Joint *j, Trs *t, Quat q, float scale) {
    t->t = mul(t->t, scale);
    if (j->parent == NO_BONE) { t->t = quat_turn(q, t->t); t->r = quat_mul(q, t->r); }
}
Figure judge_turned(Mem *m, const Figure *f, float degrees, float scale) {
    Quat q = quat_axis(v3(0.f, 0.f, 1.f), to_radians(degrees));
    Figure o = *f;
    o.joints = (Joints){0};
    for (size_t j = 0; j < f->joints.n; j++) { Joint k = f->joints.p[j]; one(&f->joints.p[j], &k.rest, q, scale); PUSH(m, o.joints, k); }
    o.clips = (Clips){0};
    for (size_t i = 0; i < f->clips.n; i++) {
        Clip c = f->clips.p[i];
        c.frames = member_copies(m, c.frames);
        for (size_t k = 0; k < c.frames.n; k++) for (size_t j = 0; j < f->joints.n && j < c.frames.p[k].n; j++) one(&f->joints.p[j], &c.frames.p[k].p[j], q, scale);
        PUSH(m, o.clips, c);
    }
    o.mesh.at = (V3s){0};
    for (size_t v = 0; v < f->mesh.at.n; v++) PUSH(m, o.mesh.at, quat_turn(q, mul(f->mesh.at.p[v], scale)));
    o.mesh.layers = (Layers){0};
    for (size_t i = 0; i < f->mesh.layers.n; i++) PUSH(m, o.mesh.layers, f->mesh.layers.p[i]);
    const Layer *n = mesh_layer(&f->mesh, "normal");
    if (n && n->data.kind == OF_V3) {
        Data d = {.kind = OF_V3};
        d.v3 = (V3s){0};
        for (size_t i = 0; i < n->data.v3.n; i++) PUSH(m, d.v3, quat_turn(q, n->data.v3.p[i]));
        mesh_set(m, &o.mesh, "normal", BY_CORNER, &d);
    }
    o.morphs = (Morphs){0};
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph h = {.name = f->morphs.p[i].name};
        for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) { Move w = f->morphs.p[i].moves.p[k]; w.by = quat_turn(q, mul(w.by, scale)); PUSH(m, h.moves, w); }
        PUSH(m, o.morphs, h);
    }
    return o;
}
bool judge_take(void *files, Mem *m, const Figure *f, const RActUse *use, const RClipRecipe *r, Clip *out, const char **why) {
    const JudgeFiles *with = files;
    const char *path = member_text(m, use->path.v);
    float fps = (float)r->fps;
    const Figure *from = with->figure ? with->figure(with->of, use->path.v) : NULL;
    const Clip *is;
    if (!from) { *why = rig_words(m, "%s was not read", path); return false; }
    if (!judge_need(m, from, use->clip.is ? member_text(m, use->clip.v) : NULL, &is, why)) { *why = rig_words(m, "%s: %s", path, *why); return false; }
    // By what its bones are, whoever named them; a map of the recipe's own is by its file's names.
    Figure known = *from;
    if (!use->map.n) { known.clips = (Clips){(Clip *)(uintptr_t)is, 1, 1}; if (!retarget_in(m, &known, (Pair2s){0}, false, 1, why)) return false; is = known.clips.p; from = &known; }
    Clip c = *is;
    c.looped |= r->looped;
    // A body that faces another way does the same things that way: turned to face as this one does.
    float round = moved_facing(m, from, f);
    Figure faced;
    if (fabsf(round) > 1.f) {
        faced = *from;
        faced.clips = (Clips){&c, 1, 1};
        faced = judge_turned(m, &faced, round, 1.f);
        from = &faced;
        c = faced.clips.p[0];
    }
    Pair2s map = {0};
    for (size_t i = 0; i < use->map.n; i++) PUSH(m, map, (Pair2){member_text(m, use->map.p[i].a), member_text(m, use->map.p[i].b)});
    if (!moved_onto(m, from, &c, f, fps, map, out, why)) return false;
    if (!use->map.n && !use->apart) {
        RetargetHands hands;
        retarget_hands(from, &c, f, out, &hands);
        if (hands.left > 0.02f) PUSH(m, out->notes, rig_words(m, "its hands are %.0f cm further apart than theirs at %.2f s, where they hold one thing: hand_l and hand_r do not reach", (double)hands.left * 100., (double)hands.at));
        const char *lost = retarget_lost(m, from, &c, f);
        if (lost) PUSH(m, out->notes, lost);
    }
    if (use->feet) {
        Footings feet = moved_footing(m, from, &c, f, map);
        for (size_t q = 0; q < feet.n; q++) {
            size_t limb[3];
            V3s way = feet.p[q].to;
            if (!member_of(f, feet.p[q].foot, limb)) continue;
            for (size_t i = 0; i < out->frames.n; i++) {
                float t = (float)i / fps * c.fps;
                size_t k = place((double)floorf(t)), last = way.n - 1;
                if (k > last) k = last;
                V3 to = lerp(AT(way, k), AT(way, k + 1 < last ? k + 1 : last), t - truncf(t));
                member_bend(f, out->frames.p[i], limb, to, NULL, 1.f, 0.f);
            }
        }
        // Its feet are of another shape: they stand when the other's do, on their own soles.
        V3 way;
        Stands stands = moved_standing(m, from, &c, f, fps, out->frames.n, map, &way);
        sole_hold(m, f, out, stands, way);
    }
    sole_helpers(m, f, out);
    return true;
}

bool judge_bare(Mem *m, const RFigureRecipe *r, RFigureRecipe *bare, Ats *clips) {
    *clips = (Ats){0};
    for (size_t i = 0; i < r->clips.n; i++) {
        const RClipRecipe *c = &r->clips.p[i];
        bool sits = false, scene = false, moves = false, used = false;
        for (size_t k = 0; k < c->acts.n; k++) {
            const RAct *a = &c->acts.p[k].a;
            sits |= a->is == ACT_GO && a->go.to == GO_TO_SIT;
            scene |= a->is == ACT_SCENE;
            moves |= a->is == ACT_PLAY || a->is == ACT_GO;
            used |= a->is == ACT_USE;
        }
        if ((c->seconds.is || (sits && scene)) && moves && !used) PUSH(m, *clips, i);
    }
    if (!clips->n || !(r->parts.n + r->plates.n + r->clothes.n)) { clips->n = 0; return false; }
    RFigureRecipe b = *r;
    b.parts = (RWorns){0};
    b.clothes = (RGarments){0};
    b.panels = (RPanelRecipes){0};
    b.plates = (RPlateRecipes){0};
    b.shoes = (RShoesRecipes){0};
    b.gloves = (RGlovesRecipes){0};
    b.holds = (RHoldRecipes){0};
    b.clips = (RClipRecipes){0};
    b.hung = (RHungs){0};
    b.faces = (RFaceShapes){0};
    b.weights = (RTextOpt){0};
    b.texture = NULL;
    b.twist = NULL;
    if (r->human) {
        size_t cap = 0;
        RHumanRecipe *h = mem_grow(m, NULL, &cap, 1, sizeof *h);
        *h = *r->human;
        h->tris = 3000;
        b.human = h;
    }
    *bare = b;
    return true;
}
bool judge_soon(const char *why) { return starts_with(why, "its acts take") || starts_with(why, "go(): its moves take") || starts_with(why, "go(\"sit\")"); }
