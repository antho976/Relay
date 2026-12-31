// See figure.h: `measured` and the figures of `op_export` of src/service.rs.
#include "service/figure.h"
#include "dress/swing.h"
#include "fig/fig.h"
#include "judge/judge.h"
#include "fig/fallen.h"
#include "physics/physics.h"
#include "retarget/retarget.h"

NearAsk call_near(Star *s);                                              // call/figure.h
void mech_collision(Mem *m, const Figure *f, JsonOut *o);                // mech/mech.h
Figure groom_in_strands(Mem *m, const Figure *f);                          // groom/cards.h and groom/abc.h, which do not stand beside a motion's
bool groom_said(Mem *m, const Figure *f, float mb, Json *out);
bool groom_written(Mem *m, const Figure *f, unsigned threads, Bytes *file, Json *said);
Words groom_instead(Mem *m, const Figure *f);
bool groom_guides(Mem *m, const Figure *f, Figure *out);

static Tree *words(Mem *m, const char *const *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_words(m, jot_t(p[i]))); return l; }
static Tree *reals(Mem *m, const double *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_real(m, p[i])); return l; }
#define PUT(o, key, x) jot_set(m, o, key, x)

Tree *service_cloth_said(Mem *m, size_t points, double seconds, bool settled, double speed_mm, double stretch, double inside_mm, size_t crossings) {
    Tree *o = jot_object(m);
    PUT(o, "points", jot_whole(m, (int64_t)points));
    PUT(o, "seconds", jot_real(m, seconds));
    PUT(o, "ms", jot_real(m, 0.));
    PUT(o, "settled", jot_bool(m, settled));
    PUT(o, "speed_mm", jot_real(m, speed_mm));
    PUT(o, "stretch", jot_real(m, stretch));
    PUT(o, "inside_mm", jot_real(m, inside_mm));
    PUT(o, "crossings", jot_whole(m, (int64_t)crossings));
    return o;
}

Tree *service_measured(FigureCall *k, const FigAll *b, float hair_mb) {
    Mem *m = k->m;
    const Figure *f = b->is;
    Tree *v = service_figure_said(k, f, false), *l;
    if (b->many) { l = jot_list(m); for (size_t i = 0; i < b->many; i++) jot_push(m, l, jot_whole(m, (int64_t)faces_of(&b->lods[i].mesh))); PUT(v, "lods", l); }
    if (f->cloth.n) {
        l = jot_list(m);
        for (size_t i = 0; i < f->cloth.n; i++) { const ClothSaid *c = &f->cloth.p[i].said; jot_push(m, l, service_cloth_said(m, c->points, c->seconds, c->settled, c->speed_mm, c->stretch, c->inside_mm, c->crossings)); }
        PUT(v, "cloth", l);
    }
    if (f->swung.n) {
        l = jot_list(m);
        for (size_t i = 0; i < f->swung.n; i++) {
            const struct Swung *s = &f->swung.p[i];
            Tree *o = jot_object(m);
            PUT(o, "of", jot_words(m, jot_t(s->of)));
            PUT(o, "bones", jot_whole(m, (int64_t)s->bones));
            PUT(o, "off_mm", jot_reals32(m, s->off_mm, 2));
            if (s->limbs) PUT(o, "on_limbs_mm", jot_reals32(m, s->on_limbs_mm, 2));
            PUT(o, "swings_mm", jot_real32(m, s->swings_mm));
            PUT(o, "loop_mm", jot_real32(m, s->loop_mm));
            PUT(o, "ms", jot_real32(m, s->ms));
            jot_push(m, l, o);
        }
        PUT(v, "swing", l);
    }
    Json hair;
    if (groom_said(k->own, f, hair_mb, &hair)) PUT(v, "hair", jot_of(m, &hair));
    if (f->notes.n) PUT(v, "notes", words(m, f->notes.p, f->notes.n));
    return v;
}
Tree *service_file_said(FigureCall *k, const char *rel) {
    static const FigWant ALL;
    Figure f;
    if (!service_figure(k, rel, NULL, &ALL, &f, NULL, NULL)) return NULL;
    return f.joints.n > 1 || f.clips.n || !strcasecmp(rel + strlen(rel) - 4, ".fbx") ? service_figure_said(k, &f, false) : NULL;
}
Tree *service_file_torn(FigureCall *k, const char *rel) {
    static const FigWant ALL;
    Figure f;
    if (!service_figure(k, rel, NULL, &ALL, &f, NULL, NULL)) return NULL;
    const Tree *l = jot_get(service_figure_said(k, &f, false), "findings");
    Tree *o = jot_object(k->m), *some = jot_list(k->m);
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) if (jot_is(jot_get(l->p[i].is, "check"), "torn")) jot_push(k->m, some, l->p[i].is);
    jot_set(k->m, o, "findings", some);
    return o;
}
/// What most of a figure's part is of.
static const char *stuff_of(Mem *m, const Figure *f, uint32_t k) {
    const Layer *part = mesh_layer(&f->mesh, "part"), *named = mesh_layer(&f->mesh, "named"), *mat = mesh_layer(&f->mesh, "mat");
    const bool own = named && named->data.kind == OF_U32 && f->named.n;
    const Words *names = own ? &f->named : &f->mats;
    if (own) mat = named;
    Ids count = {0};
    size_t best = SIZE_MAX;
    if (!part || part->data.kind != OF_U32 || !mat || mat->data.kind != OF_U32) return jot_fmt(m, "part %u", k);
    for (size_t i = 0; i < names->n; i++) PUSH(m, count, 0);
    for (size_t t = 0; t < part->data.u32.n && t < mat->data.u32.n; t++) { const uint32_t s = AT(mat->data.u32, t); if (AT(part->data.u32, t) == k && s < count.n) count.p[s]++; }
    for (size_t i = 0; i < count.n; i++) if (count.p[i] && (best == SIZE_MAX || count.p[i] > count.p[best])) best = i;
    return best == SIZE_MAX ? jot_fmt(m, "part %u", k) : names->p[best];
}
FigureParts service_parts(Mem *m, const Figure *f, size_t worn) {
    FigureParts o = {0};
    // The strips of its hair come after what the recipe put on.
    const size_t n = f->parts.n, own = n > worn + f->hairy.n ? n - worn - f->hairy.n : 0;
    for (size_t k = 0; k < n; k++) {
        const char *name = f->parts.p[k];
        if (k >= own && k - own < worn) PUSH(m, o, ((FigurePart){name, k - own}));
        else PUSH(m, o, ((FigurePart){*name ? name : stuff_of(m, f, (uint32_t)k), SIZE_MAX}));
    }
    return o;
}
Bytes service_glb(Mem *m, const Figure *f, const FigMaps *maps) { return fig_write(m, f, maps, true); }
FigFiles service_glbs(Mem *m, const FigAll *b) {
    static const FigMaps NONE_;
    FigFiles o = {0};
    PUSH(m, o, ((FigFile){jot_fmt(m, "%s.glb", b->is->name), fig_write(m, b->is, &b->maps, true)}));
    for (size_t i = 0; i < b->many; i++) PUSH(m, o, ((FigFile){jot_fmt(m, "%s_LOD%zu.glb", b->is->name, i + 1), fig_write(m, &b->lods[i], b->lent ? &b->lent[i] : &NONE_, true)}));
    return o;
}
/// For a small file: the first version that has no more triangles than `most_` and not far fewer than `tris`, for whoever thinned it knew a face from a sleeve; else the
/// sparsest that has more. Its pictures are within it and its clips with it.
Bytes service_for_small(Mem *m, const FigAll *b, size_t tris, size_t most_) {
    Figure f = *b->is;
    FigMaps maps = {0};
    for (size_t i = 0; i < b->many && faces_of(&f.mesh) > most_; i++) {
        const size_t many = faces_of(&b->lods[i].mesh);
        if (b->lods[i].joints.n == b->is->joints.n && (many > most_ || many * 10 >= tris * 7)) { f = b->lods[i]; f.clips = b->is->clips; f.name = b->is->name; }
    }
    for (size_t i = 0; i < b->maps.n; i++) { FigMap x = b->maps.p[i]; x.within = true; PUSH(m, maps, x); }
    return fig_write(m, &f, &maps, true);
}
Tree *service_strands(Mem *m, const Figure *f, unsigned threads, FigFiles *out) {
    static const FigMaps NONE_;
    Bytes b;
    Json said;
    Figure guides;
    if (!groom_written(m, f, threads, &b, &said)) return NULL;
    Tree *v = jot_of(m, &said);
    const char *file = jot_fmt(m, "%s_Groom.abc", f->name);
    PUSH(m, *out, ((FigFile){file, b}));
    PUT(v, "file", jot_words(m, jot_t(file)));
    // Whoever finds the hairs without the manifest: what they are, and which materials are the strips that they stand in place of.
    Tree *alone = jot_copy(m, v), *strips = jot_list(m);
    const Words mats = groom_instead(m, f);
    for (size_t i = 0; i < mats.n; i++) jot_push(m, strips, jot_words(m, jot_t(AT(mats, i))));
    PUT(alone, "strips", strips);
    const char *list = jot_fmt(m, "%s_Groom.json", f->name);
    const Text said_ = jot_text(m, alone, false);
    Bytes words = {0};
    bytes_put(m, &words, said_.p, said_.n);
    PUSH(m, *out, ((FigFile){list, words}));
    PUT(v, "list", jot_words(m, jot_t(list)));
    if (groom_guides(m, f, &guides)) {
        Tree *o = jot_object(m);
        file = jot_fmt(m, "%s_Guides.glb", f->name);
        PUSH(m, *out, ((FigFile){file, fig_write(m, &guides, &NONE_, true)}));
        PUT(o, "file", jot_words(m, jot_t(file)));
        PUT(v, "guides", o);
    }
    return v;
}
size_t service_moves(Mem *m, const Figure *f, bool *held) { *held |= sense_in_hand(m, f).n != 0; return f->clips.n; }
FigNotes service_there(Mem *m, const Figure *f, const FigNotes *bones) { FigNotes o = {0}; for (size_t i = 0; i < bones->n; i++) if (rig_joint(f, bones->p[i]) != NO_BONE) PUSH(m, o, bones->p[i]); return o; }
FigureMesh service_mesh(const Figure *f) { return (FigureMesh){&f->mesh, f->mats.p, f->mats.n, f->hairy.p, f->hairy.n}; }
const Mesh *service_far(const FigAll *b, size_t i) { return &b->lods[i].mesh; }
Tree *service_budget(Mem *m, const Figure *f, const char *class_, size_t most_) {
    RigFinding x;
    if (!pieces_budget(m, f, class_, most_, &x)) return NULL;
    Tree *o = jot_object(m);
    PUT(o, "check", jot_words(m, jot_t(x.check)));
    PUT(o, "severity", jot_words(m, jot_t(x.error ? "error" : "warning")));
    PUT(o, "message", jot_words(m, jot_t(x.message)));
    PUT(o, "fix", jot_words(m, jot_t(x.fix)));
    return o;
}

// ---- a manifest's entry
/// Whether its root goes or turns.
static bool root_goes(const Clip *c) {
    const Trs *a = &c->frames.p[0].p[0], *b = &c->frames.p[c->frames.n - 1].p[0], *half = &c->frames.p[c->frames.n / 2].p[0];
    return len(sub(b->t, a->t)) > 0.01f || len(sub(half->t, a->t)) > 0.01f || quat_degrees(quat_mul(b->r, quat_inv(a->r))) > 2.f;
}
static Tree *clip_said(FigureCall *k, const Figure *f, const Figure *own, size_t i, NearAsk near) {
    Mem *m = k->m, one;
    const Clip *c = &f->clips.p[i];
    Tree *v = jot_object(m), *l;
    PUT(v, "name", jot_words(m, jot_t(c->name)));
    PUT(v, "seconds", jot_real32(m, clip_length(c)));
    PUT(v, "loop", jot_bool(m, c->looped));
    mem_open(&one);
    const JudgeMotion go = judge_clip(&one, own, c, near, k->threads);
    if (go.has_speed) PUT(v, "ground_speed", jot_real32(m, go.ground_speed));
    if (go.has_goes) PUT(v, "goes", jot_reals32(m, go.goes.c, 3));
    if (go.has_rate) PUT(v, "turn_rate", jot_real32(m, go.turn_rate));
    mem_close(&one);
    // For the game's sounds and sparks: what struck what, when, where and how hard.
    const PhSaid heard = phys_said(c);
    if (heard.hits.n) {
        l = jot_list(m);
        for (size_t h = 0; h < heard.hits.n; h++) {
            const Struck *s = &heard.hits.p[h];
            Tree *o = jot_object(m);
            PUT(o, "t", jot_real(m, s->t));
            PUT(o, "at", reals(m, s->at.c, 3));
            PUT(o, "bone", jot_words(m, jot_t(s->bone)));
            PUT(o, "on", jot_words(m, jot_t(s->on)));
            PUT(o, "stuff", words(m, s->stuff, 2));
            PUT(o, "speed", jot_real(m, s->speed));
            PUT(o, "push", jot_real(m, s->push));
            jot_push(m, l, o);
        }
        PUT(v, "hits", l);
    }
    if (heard.broke.n) {
        l = jot_list(m);
        for (size_t h = 0; h < heard.broke.n; h++) {
            Tree *o = jot_object(m);
            PUT(o, "what", jot_words(m, jot_t(heard.broke.p[h].name)));
            PUT(o, "t", jot_real(m, heard.broke.p[h].t));
            PUT(o, "into", jot_whole(m, (int64_t)heard.broke.p[h].into));
            jot_push(m, l, o);
        }
        PUT(v, "broke", l);
    }
    if ((l = service_events(m, f, i))) PUT(v, "events", l);
    return v;
}
static Tree *ragdoll(Mem *m, const FleshSaid *s) {
    Tree *v = jot_object(m), *bodies = jot_list(m), *joints = jot_list(m), *pass = jot_list(m);
    for (size_t i = 0; i < s->bodies.n; i++) {
        const FleshBody *b = &s->bodies.p[i];
        Tree *o = jot_object(m);
        PUT(o, "bone", jot_words(m, jot_t(b->bone)));
        PUT(o, "shape", jot_words(m, jot_t(b->capsule ? "capsule" : "box")));
        PUT(o, b->capsule ? "from" : "at", reals(m, b->a.c, 3));
        PUT(o, b->capsule ? "to" : "half", reals(m, b->b.c, 3));
        if (b->capsule) PUT(o, "radius", jot_real(m, b->radius));
        PUT(o, "mass_kg", jot_real(m, b->mass_kg));
        jot_push(m, bodies, o);
    }
    for (size_t i = 0; i < s->joints.n; i++) {
        const FleshJoint *j = &s->joints.p[i];
        Tree *o = jot_object(m);
        PUT(o, "bone", jot_words(m, jot_t(j->bone)));
        PUT(o, "on", jot_words(m, jot_t(j->on)));
        PUT(o, "frame", reals(m, j->frame.c, 4));
        PUT(o, "bend", reals(m, j->bend.c, 2));
        PUT(o, "side", reals(m, j->side.c, 2));
        PUT(o, "twist", reals(m, j->twist.c, 2));
        jot_push(m, joints, o);
    }
    for (size_t i = 0; i < s->pass.n; i++) jot_push(m, pass, words(m, (const char *const[2]){s->pass.p[i].theirs, s->pass.p[i].ours}, 2));
    PUT(v, "bodies", bodies);
    PUT(v, "constraints", joints);
    PUT(v, "pass", pass);
    return v;
}
void service_entry(FigureCall *k, const FigAll *b, const FigureWith *with, Tree *v) {
    Mem *m = k->m, *own = k->own;
    const Figure *f = b->is, bare = f->hairy.n ? groom_in_strands(own, f) : *f;
    const NearAsk near = call_near(star_open(own, NULL));
    Tree *clips = jot_list(m), *l;
    bool whole = false;
    for (size_t i = 0; i < f->clips.n; i++) { jot_push(m, clips, clip_said(k, f, &bare, i, near)); whole |= baked_whole(&f->clips.p[i]); }
    PUT(v, "bones", jot_whole(m, (int64_t)f->joints.n));
    PUT(v, "tris", jot_whole(m, (int64_t)faces_of(&f->mesh)));
    PUT(v, "clips", clips);
    // Whom its movement is owed to: their licence wants them named where the game names anybody.
    const Words owed = taken_owed(own, f);
    if (owed.n) PUT(v, "credits", words(m, owed.p, owed.n));
    if (b->many) {
        l = jot_list(m);
        for (size_t i = 0; i < b->many; i++) {
            Tree *o = jot_object(m);
            PUT(o, "file", jot_say(m, "%s_LOD%zu.glb", f->name, i + 1));
            PUT(o, "tris", jot_whole(m, (int64_t)faces_of(&b->lods[i].mesh)));
            jot_push(m, l, o);
        }
        PUT(v, "lods", l);
    }
    JsonOut o = json_out(own, false);
    JsonWrong w;
    mech_collision(own, f, &o);
    if ((l = jot_read(m, (Text){(const char *)o.to.p, o.to.n}, &w)) && !jot_none(l)) PUT(v, "collision", l);
    if (with->materials) PUT(v, "materials", with->materials);
    // Its hair by the strand, for the engine's own groom; the strips in its .glb are for where that is off.
    if (with->strands) PUT(v, "strands", with->strands);
    if (with->wears) PUT(v, "wears", with->wears);
    if (f->blend.n) {
        l = jot_list(m);
        for (size_t i = 0; i < f->blend.n; i++) {
            const Blend *s = &f->blend.p[i];
            Tree *x = jot_object(m), *axes = jot_object(m), *way = jot_list(m), *speed = jot_list(m), *all = jot_list(m);
            double most_ = 0.;
            for (size_t j = 0; j < s->of.n; j++) {
                const Sample *a = &s->of.p[j];
                Tree *one = jot_object(m);
                most_ = most(most_, a->speed);
                PUT(one, "clip", jot_words(m, jot_t(a->clip)));
                PUT(one, "speed", jot_real(m, a->speed));
                PUT(one, "direction", jot_real(m, a->direction));
                jot_push(m, all, one);
            }
            jot_push(m, way, jot_whole(m, -180));
            jot_push(m, way, jot_whole(m, 180));
            jot_push(m, speed, jot_whole(m, 0));
            jot_push(m, speed, jot_real(m, most_));
            PUT(axes, "direction", way);
            PUT(axes, "speed", speed);
            PUT(x, "name", jot_say(m, "%sLocomotion", s->name));
            PUT(x, "axes", axes);
            PUT(x, "units", jot_words(m, jot_t("degrees to its right, metres a second")));
            PUT(x, "sync", jot_words(m, jot_t("all in step: a left foot lands at the start of each")));
            PUT(x, "samples", all);
            jot_push(m, l, x);
        }
        PUT(v, "blend_spaces", l);
    }
    // What a controller plays when, by what for and what it comes out of and leads into; and where it can aim without its feet.
    if (f->sets.n) {
        Tree *aims = jot_list(m);
        size_t spaces = 0;
        l = jot_list(m);
        for (size_t i = 0; i < f->sets.n; i++) {
            const MoveSet *s = &f->sets.p[i];
            Tree *x = jot_object(m), *all = jot_list(m), *at = jot_list(m);
            size_t aimed = 0;
            for (size_t j = 0; j < s->of.n; j++) {
                const SetMove *a = &s->of.p[j];
                Tree *one = jot_object(m);
                const Clip *c = NULL;
                for (size_t q = 0; q < f->clips.n && !c; q++) if (!strcmp(f->clips.p[q].name, a->clip)) c = &f->clips.p[q];
                PUT(one, "clip", jot_words(m, jot_t(a->clip)));
                PUT(one, "for", jot_words(m, jot_t(a->group)));
                if (a->speed > 0.) PUT(one, "speed", jot_real(m, a->speed));
                if (a->direction != 0.) PUT(one, "direction", jot_real(m, a->direction));
                if (c) {
                    PUT(one, "loop", jot_bool(m, c->looped));
                    PUT(one, "root_motion", jot_bool(m, c->frames.n > 1 && root_goes(c)));
                    if (!c->looped) { if (*a->from) PUT(one, "from", jot_words(m, jot_t(a->from))); if (*a->to) PUT(one, "to", jot_words(m, jot_t(a->to))); }
                }
                jot_push(m, all, one);
                if (!a->aims) continue;
                aimed++;
                one = jot_object(m);
                PUT(one, "clip", jot_words(m, jot_t(a->clip)));
                PUT(one, "yaw", jot_real(m, a->aim.c[0]));
                PUT(one, "pitch", jot_real(m, a->aim.c[1]));
                jot_push(m, at, one);
            }
            PUT(x, "name", jot_words(m, jot_t(s->name)));
            PUT(x, "with", jot_words(m, jot_t(s->kind)));
            PUT(x, "first_person", jot_bool(m, s->first));
            PUT(x, "moves", all);
            jot_push(m, l, x);
            if (!aimed) continue;
            x = jot_object(m);
            PUT(x, "name", jot_say(m, "%sAim", s->name));
            PUT(x, "units", jot_words(m, jot_t("degrees to its right, degrees up; one pose each")));
            PUT(x, "samples", at);
            jot_push(m, aims, x);
            spaces++;
        }
        PUT(v, "move_sets", l);
        if (spaces) PUT(v, "aim_spaces", aims);
    }
    // The clips move them already; this is for a game that would rather move them itself.
    if (f->chains.n) {
        Tree *x = jot_object(m), *body = jot_list(m);
        l = jot_list(m);
        for (size_t i = 0; i < f->chains.n; i++) {
            const ChainOf *c = &f->chains.p[i];
            Tree *a = jot_object(m);
            PUT(a, "of", jot_words(m, jot_t(c->chain->of)));
            PUT(a, "parent", jot_words(m, jot_t(c->chain->parent)));
            PUT(a, "bones", words(m, c->bones.p, c->bones.n));
            PUT(a, "radius", jot_real32(m, c->chain->radius));
            jot_push(m, l, a);
        }
        const SwingLimbs limbs = swing_limbs(own, f);
        for (size_t i = 0; i < limbs.n; i++) {
            const SwingLimb *a = &limbs.p[i];
            Tree *one = jot_object(m);
            PUT(one, "bone", jot_words(m, jot_t(a->bone)));
            PUT(one, "from", jot_reals32(m, a->from.c, 3));
            PUT(one, "to", jot_reals32(m, a->to.c, 3));
            PUT(one, "radius", jot_real32(m, a->radius));
            jot_push(m, body, one);
        }
        PUT(x, "chains", l);
        PUT(x, "body", body);
        PUT(v, "swing", x);
    }
    // Its body as bodies and joints with weights and limits, for the engine's own ragdoll.
    FleshSaid flesh;
    if (!whole && flop_said(own, &bare, &flesh)) PUT(v, "ragdoll", ragdoll(m, &flesh));
    if (with->accepted) PUT(v, "accepted", with->accepted);
    retarget_worded(f, v);
}
