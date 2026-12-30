// See figure.h.
#include "mimic/mimic.h"
#include "human/spoken.h"
#include "service/figure.h"
#include "view/folder.h"
#include "act/act.h"
#include "bones/bones.h"
#include "dress/mend.h"
#include "dress/swing.h"
#include "fig/fallen.h"
#include "fig/fig.h"
#include "fig/kept.h"
#include "judge/judge.h"
#include "keys/keys.h"
#include "over/over.h"
#include "played/played.h"
#include "reel/reel.h"
#include "probe/pack.h"
#include "service/putin.h"
#include "service/small.h"
#include <stdlib.h>
#include <strings.h>

// service/service.h and view/folder.h, whose words do not stand beside those of a figure.
Tree *service_fail(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
const char *service_inside(Mem *m, const char *root, Text rel, Tree **wrong);
const char *service_read(Mem *m, const char *path, bool text, Bytes *out), *service_near(Mem *m, const char *path, const char *rel, const char *why), *service_nearest(Mem *m, Text name, const char *const *names, size_t n);
const char *service_folder(Mem *m, const char *path);
const char *service_write(Mem *m, const char *path, const void *p, size_t n);
NearAsk call_near(Star *s);                                  // call/figure.h
Figure groom_in_strands(Mem *m, const Figure *f);            // groom/cards.h
const char *retopo_glb_obj(Mem *m, const void *glb, size_t n, const char *name, Bytes *out, size_t *fours, size_t *threes);   // retopo/quads.c
bool import_is_npz(const void *file, size_t n);               // model/npz.h
const char *import_npz(Mem *m, const void *file, size_t n, bool *colored, Bytes *glb);
bool is_alpha(uint32_t c);
bool is_numeric(uint32_t c);                                 // star/text.c

#define WRONG(k, ...) ((k)->wrong = service_fail((k)->m, __VA_ARGS__), NULL)
#define COUNT_(a) (sizeof(a) / sizeof *(a))
/// The most pixels a strip from `film` holds: frames times views times a cell squared.
static const double FILM_PIXELS = 8000000.;

static const Tree *get(const FigureCall *k, const char *key) { return jot_get(k->req, key); }
static const char *said(const FigureCall *k, const char *key) { Text t; return jot_word(get(k, key), &t) ? jot_word_of(k->m, t) : NULL; }
static bool yes(const FigureCall *k, const char *key) { return jot_yes(get(k, key)); }
/// Texts in a list, or one with commas in it.
static Words names(const FigureCall *k, const char *key) {
    const Tree *v = get(k, key);
    Words o = {0};
    Text t;
    if (jot_word(v, &t)) for (size_t i = 0, at = 0; i <= t.n; i++) {
        if (i < t.n && t.p[i] != ',') continue;
        PUSH(k->m, o, jot_word_of(k->m, jot_trim((Text){t.p + at, i - at})));
        at = i + 1;
    }
    else if (v->kind == JSON_LIST) for (size_t i = 0; i < v->n; i++) if (jot_word(v->p[i].is, &t)) PUSH(k->m, o, jot_word_of(k->m, t));
    return o;
}
static Floats numbers(const FigureCall *k, const char *key) {
    const Tree *v = get(k, key);
    Floats o = {0};
    double x;
    if (v->kind == JSON_LIST) for (size_t i = 0; i < v->n; i++) if (jot_f64(v->p[i].is, &x)) PUSH(k->m, o, (float)x);
    return o;
}
static uint64_t count(const FigureCall *k, const char *key, uint64_t or_, uint64_t least_, uint64_t most_) {
    uint64_t x;
    if (!jot_u64(get(k, key), &x)) x = or_;
    return x < least_ ? least_ : x > most_ ? most_ : x;
}

// ---- where it comes from
static bool is_file(const char *p) {
    return probe_file(p) || jot_ends(jot_t(p), ".npz");
}
/// `Path::file_stem`.
static const char *stem(Mem *m, const char *path) {
    const char *name = strrchr(path, '/'), *dot;
    name = name ? name + 1 : path;
    dot = strrchr(name, '.');
    return jot_word_of(m, (Text){name, dot && dot != name ? (size_t)(dot - name) : strlen(name)});
}
bool service_figure(FigureCall *k, const char *rel, const char *name, const FigWant *want, Figure *out, FigMaps *maps, FigNotes *unmade) {
    FigMaps no_maps;
    FigNotes none;
    if (!maps) maps = &no_maps;
    if (!unmade) unmade = &none;
    *maps = (FigMaps){0};
    *unmade = (FigNotes){0};
    k->bought = false;
    if (!(k->filed = is_file(rel))) return k->made(k->of, rel, name, want, out, maps, unmade, &k->wrong);
    Bytes b;
    const char *p = service_inside(k->m, k->root, jot_t(rel), &k->wrong), *why;
    if (!p) return false;
    bool colored;
    if ((why = service_read(k->own, p, false, &b)) || (import_is_npz(b.p, b.n) && (why = import_npz(k->own, b.p, b.n, &colored, &b))) || !fig_read(k->own, b.p, b.n, stem(k->own, p), k->threads, out, &why)) return WRONG(k, "%s: %s", rel, service_near(k->own, p, rel, why));
    k->bought = !judge_ours(b.p, b.n);
    return true;
}

// ---- what is told of it
static Tree *words(Mem *m, const char *const *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_words(m, jot_t(p[i]))); return l; }
static Tree *found(Mem *m, const RigFindings *l) {
    Tree *all = jot_list(m);
    for (size_t i = 0; i < l->n; i++) {
        const RigFinding *f = &l->p[i];
        Tree *o = jot_object(m);
        jot_set(m, o, "check", jot_words(m, jot_t(f->check)));
        jot_set(m, o, "severity", jot_words(m, jot_t(f->error ? "error" : "warning")));
        jot_set(m, o, "message", jot_words(m, jot_t(f->message)));
        jot_set(m, o, "fix", jot_words(m, jot_t(f->fix)));
        if (f->of.n) jot_set(m, o, "of", words(m, f->of.p, f->of.n));
        if (f->quiet) jot_set(m, o, "quiet", jot_bool(m, true));
        jot_push(m, all, o);
    }
    return all;
}
static bool clean(const RigFindings *l) { for (size_t i = 0; i < l->n; i++) if (l->p[i].error) return false; return true; }
/// All that is wrong in one clip: as it moves, what a viewer sees broken, hair that stands out. `own`: the body without its hair.
static JudgeMotion judged(Mem *m, const Figure *f, const Figure *own, size_t clip, RigFindings broken, const PlayedFaults *seen, bool filed, NearAsk near, unsigned threads) {
    JudgeMotion o = judge_clip(m, own, &AT(f->clips, clip), near, threads);
    broken_with(m, &o.findings, broken);
    played_with(m, &o.findings, seen, filed);
    const RigFindings wild = swing_wild(m, f, clip);
    for (size_t i = 0; i < wild.n; i++) PUSH(m, o.findings, wild.p[i]);
    o.ok = clean(&o.findings);
    return o;
}
/// The body and what it wears, for what asks where that is (`Figure::unhaired`).
static Figure unhaired(Mem *m, const Figure *f) { const Figure o = fig_unlined(m, f); return o.hairy.n ? groom_in_strands(m, &o) : o; }
// What was found of a figure as it stands, and of each of its clips, is found again by all of what it was found of: with one clip changed the
// others are not looked at anew. A key holds the whole body, without its clips, and the whole clip.
typedef struct { ShelfKey key; bool known; Tree *is; } Judged;
LIST(Judged, Judgeds);
static Judged had_judged(FigureCall *k, const uint8_t body[32], bool known, const void *with, size_t n) {
    Judged o = {.known = known};
    Bytes b = {0};
    JsonWrong w;
    if (!known) return o;
    o.key = shelf_key_with(&(ShelfKey){{0}}, body, 32);
    o.key = shelf_key_with(&o.key, with, n);
    if (shelf_get(k->m, k->shelf, "judged", &o.key, &b)) o.is = jot_read(k->m, (Text){(const char *)b.p, b.n}, &w);
    if (o.is && o.is->kind != JSON_LIST && jot_get(o.is, "findings")->kind != JSON_LIST) o.is = NULL;                     // (it is none of ours)
    return o;
}
static void keep_judged(FigureCall *k, const Judged *j) {
    if (!j->known) return;
    const Text t = jot_text(k->m, j->is, false);
    shelf_put(k->shelf, "judged", &j->key, &(Bytes){(uint8_t *)(uintptr_t)t.p, t.n, t.n});
}
static bool sound(const Tree *l) {
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) if (jot_is(jot_get(l->p[i].is, "severity"), "error")) return false;
    return true;
}
/// Of a list of findings those nobody asked for, told in one line by their kinds: `kinds`, `many` of each.
typedef struct { Words kinds; Ids many; } Hushed;
static void hush(FigureCall *k, Tree *l, Hushed *o) {
    if (l->kind != JSON_LIST) return;
    size_t n = 0;
    for (size_t i = 0; i < l->n; i++) {
        Tree *x = l->p[i].is;
        const Tree *check = jot_get(x, "check");
        if (jot_yes(jot_get(x, "quiet"))) {
            const char *is = jot_word_of(k->m, check->text);
            bool asked = false;
            for (size_t j = 0; j < k->asks; j++) asked |= !strcmp(k->more[j], is) || !strcmp(k->more[j], "all");
            jot_drop(x, "quiet");
            if (!asked) {
                size_t j = 0;
                while (j < o->kinds.n && strcmp(o->kinds.p[j], is)) j++;
                if (j == o->kinds.n) { PUSH(k->m, o->kinds, is); PUSH(k->m, o->many, 0); }
                AT(o->many, j)++;
                continue;
            }
        }
        l->p[n++] = l->p[i];
    }
    l->n = n;
}
/// What is said of a clip but for its hair: that hangs on the hair, and is soon looked at.
static Tree *clip_judged(FigureCall *k, const Figure *still, const Clip *c, RigFindings broken, const PlayedFaults *seen, NearAsk near) {
    Mem one, *m = k->m;
    mem_open(&one);
    JudgeMotion j = judge_clip(&one, still, c, near, k->threads);
    broken_with(&one, &j.findings, broken);
    if (k->bought) judge_bought(still, c, &j.findings);
    played_with(&one, &j.findings, seen, k->filed);
    Tree *o = jot_object(m);
    jot_set(m, o, "clip", jot_words(m, jot_t(j.clip)));
    jot_set(m, o, "seconds", jot_real32(m, j.seconds));
    jot_set(m, o, "fps", jot_real32(m, j.fps));
    jot_set(m, o, "ok", jot_bool(m, true));
    if (j.looped) jot_set(m, o, "looped", jot_bool(m, true));
    if (j.has_speed) jot_set(m, o, "ground_speed", jot_real32(m, j.ground_speed));
    if (j.has_goes) jot_set(m, o, "goes", jot_reals32(m, j.goes.c, 3));
    if (j.has_rate) jot_set(m, o, "turn_rate", jot_real32(m, j.turn_rate));
    jot_set(m, o, "findings", found(m, &j.findings));
    if (seen->n) jot_set(m, o, "strip", jot_bool(m, true));
    mem_close(&one);
    return o;
}
Tree *service_figure_said(FigureCall *k, const Figure *f, bool tree) {
    Mem *m = k->m, *own = k->own;
    const NearAsk near = call_near(star_open(own, NULL));
    const bool keeps = k->shelf && k->shelf->dir;
    RigFindings cloth = {0};
    RigFindingsList moving = {0};
    for (size_t i = 0; i < f->cloth.n; i++) {
        const ClothFindings *l = &f->cloth.p[i].said.findings;
        for (size_t j = 0; j < l->n; j++) PUSH(own, cloth, ((RigFinding){.check = "cloth", .error = l->p[j].bad, .message = l->p[j].message, .fix = l->p[j].fix}));
    }
    // Strips of hair are open sheets in the air, and are looked at as hair: what is seen broken is seen without them.
    const Figure bare = unhaired(own, f);
    // Nothing that is asked of one clip is told of the others, so none can hang on them. That a body is let go in one is said of all.
    Figure still = bare, whole = fig_unlined(own, f), some;
    // Nor is what no look at it asks after: how it is coloured (but for cloth of one thickness, whose back is meant to be seen), how its hair swings in all clips together and how long that took.
    for (int i = 0; i < 2; i++) {
        Figure *x = i ? &whole : &still;
        x->clips = (Clips){0};
        x->look = broken_look(own, &f->look);
        x->cloth = (Figure){0}.cloth;
        x->swung = (Figure){0}.swung;
        x->blend = (Figure){0}.blend;
        x->grooms = (Figure){0}.grooms;
        x->fine = (Figure){0}.fine;
    }
    // A fold is named after the pose it was made of, counted through all clips: one that lasts longer gives those after it other names.
    still.morphs = (Morphs){0};
    for (size_t i = 0; i < bare.morphs.n; i++) PUSH(own, still.morphs, ((Morph){.name = starts_with(bare.morphs.p[i].name, MEND_NAME) ? MEND_NAME : bare.morphs.p[i].name, .moves = bare.morphs.p[i].moves}));
    uint8_t let_go = 0, asked[2], body[2][32];
    for (size_t i = 0; i < f->clips.n; i++) let_go |= baked_whole(&f->clips.p[i]);
    const bool known = keeps && fig_known(&still, body[0]);
    asked[0] = (uint8_t)(let_go | k->bought << 1);
    asked[1] = (uint8_t)(k->filed ? 3 : 1);                    // (the clips are looked at as played/ has them, and a file by nothing else)
    Judgeds each = {0};
    Ats anew = {0};
    some = still;
    for (size_t i = 0; i < f->clips.n; i++) {
        Bytes b = {0};
        const bool is = known && fig_clip_keep(own, &b, &(FigClipOf){&still, &f->clips.p[i]});
        bytes_put(own, &b, asked, sizeof asked);
        PUSH(own, each, had_judged(k, body[0], is, b.p, b.n));
        if (each.p[i].is) continue;
        PUSH(own, anew, i);
        PUSH(own, some.clips, f->clips.p[i]);
    }
    // (What a cloth's fall said is of the figure too, and its hair is.)
    const Text fell = jot_text(own, found(own, &cloth), k->bought);
    // A body let go is judged with its clips, and is not kept.
    const bool all_known = known && !let_go && fig_known(&whole, body[1]);
    Judged all = had_judged(k, body[1], all_known, fell.p, fell.n);
    if (!all.is || anew.n) {
        const RigFindings seen = let_go ? (RigFindings){0} : broken_all(own, &some, &moving, k->threads);
        if (!all.is) {
            RigFindings l = judge_figure(own, let_go ? f : &whole, cloth, k->threads);
            broken_with(own, &l, seen);
            if (k->bought) judge_bought(&whole, NULL, &l);
            all.is = found(m, &l);
            keep_judged(k, &all);
        }
    }
    const PlayedTolds told = anew.n && !let_go ? played_told(own, &some, k->filed, k->threads) : (PlayedTolds){0};
    static const PlayedFaults NOTHING;
    const char *strip = NULL;
    for (size_t i = 0; i < anew.n; i++) {
        Judged *j = &each.p[anew.p[i]];
        j->is = clip_judged(k, &still, &some.clips.p[i], let_go ? (RigFindings){0} : AT(moving, i), told.n ? &AT(told, i).is : &NOTHING, near);
        keep_judged(k, j);
    }
    Tree *clips = jot_list(m), *v = jot_object(m);
    Hushed hushed = {0};
    hush(k, all.is, &hushed);
    for (size_t i = 0; i < f->clips.n; i++) {
        Tree *o = each.p[i].is, *l = jot_there(o, "findings");
        const RigFindings wild = swing_wild(own, f, i);
        const Tree *more = found(m, &wild);
        for (size_t q = 0; q < more->n; q++) jot_push(m, l, more->p[q].is);
        hush(k, l, &hushed);
        jot_set(m, o, "ok", jot_bool(m, sound(l)));
        if (!l->n) jot_drop(o, "findings");
        if (!strip && !jot_none(jot_get(o, "strip"))) strip = f->clips.p[i].name;
        jot_drop(o, "strip");
        jot_push(m, clips, o);
    }
    jot_set(m, v, "figure", jot_words(m, jot_t(f->name)));
    jot_set(m, v, "bones", jot_whole(m, (int64_t)f->joints.n));
    jot_set(m, v, "tris", jot_whole(m, (int64_t)faces_of(&f->mesh)));
    jot_set(m, v, "materials", words(m, f->mats.p, f->mats.n));
    jot_set(m, v, "rig_ok", jot_bool(m, sound(all.is)));
    jot_set(m, v, "findings", all.is);
    jot_set(m, v, "clips", clips);
    if (hushed.kinds.n) {
        const char *t = "";
        for (size_t i = 0; i < hushed.kinds.n; i++) t = AT(hushed.many, i) > 1 ? jot_fmt(m, "%s%s%s x%u", t, i ? ", " : "", hushed.kinds.p[i], hushed.many.p[i]) : jot_fmt(m, "%s%s%s", t, i ? ", " : "", hushed.kinds.p[i]);
        jot_set(m, v, "maybe", jot_words(m, jot_t(jot_fmt(m, "%s: mostly meant so; more=[one of these] tells it", t))));
    }
    if (strip) jot_set(m, v, "see", jot_say(m, "art_rig(path, clip=\"%s\") shows the worst moment of a clip in ten small pictures", strip));
    Box3 box;
    if (mesh_box(&f->mesh, &box)) {
        V3 lo = box.lo, hi = box.hi;
        for (int i = 0; i < 3; i++) { lo.c[i] = roundf(lo.c[i] * 1e3f) / 1e3f; hi.c[i] = roundf(hi.c[i] * 1e3f) / 1e3f; }
        jot_set(m, v, "min", jot_reals32(m, lo.c, 3));
        jot_set(m, v, "max", jot_reals32(m, hi.c, 3));
    }
    if (f->morphs.n) {
        Tree *l = jot_list(m);
        // All of the 52 are said as what they are: nobody reads so long a list.
        size_t of_all = 0;
        for (size_t i = 0; i < f->morphs.n; i++) of_all += speak_shape(f->morphs.p[i].name) >= 0;
        if (of_all == SPEAK_SHAPES) jot_push(m, l, jot_words(m, jot_t("the 52 of face capture (jawOpen, mouthSmileLeft ..) and tongueUp")));
        for (size_t i = 0; i < f->morphs.n; i++) if (of_all != SPEAK_SHAPES || speak_shape(f->morphs.p[i].name) < 0) jot_push(m, l, jot_words(m, jot_t(f->morphs.p[i].name)));
        jot_set(m, v, "face_shapes", l);
    }
    const Words owed = taken_owed(own, f), holds = hold_said(own, f);
    if (owed.n) jot_set(m, v, "credits", words(m, owed.p, owed.n));
    if (holds.n) jot_set(m, v, "holds", words(m, holds.p, holds.n));
    if (tree || f->joints.n <= 90) {
        // Each bone with what it hangs on said once: `spine_01 (pelvis)`.
        const Pose g = rig_stands(own, f);
        Tree *l = jot_list(m);
        for (size_t i = 0; i < f->joints.n; i++) {
            const Joint *j = &f->joints.p[i];
            const V3 at = AT(g, i).t;
            jot_push(m, l, jot_say(m, "%s < %s [%s %s %s]", j->name, j->parent == NO_BONE ? "-" : AT(f->joints, j->parent).name, jot_fix(m, (double)at.c[0], 2), jot_fix(m, (double)at.c[1], 2), jot_fix(m, (double)at.c[2], 2)));
        }
        jot_set(m, v, "tree", l);
    }
    return v;
}
static Tree *motion_said(Mem *m, const JudgeMotion *c) {
    Tree *v = jot_object(m), *feet = jot_list(m), *busy = jot_list(m), *did = jot_list(m);
    jot_set(m, v, "clip", jot_words(m, jot_t(c->clip)));
    jot_set(m, v, "seconds", jot_real32(m, c->seconds));
    jot_set(m, v, "fps", jot_real32(m, c->fps));
    jot_set(m, v, "looped", jot_bool(m, c->looped));
    for (size_t i = 0; i < c->feet.n; i++) {
        const JudgeFoot *f = &c->feet.p[i];
        Tree *o = jot_object(m), *l = jot_list(m);
        for (size_t j = 0; j < f->planted.n; j++) jot_push(m, l, jot_reals32(m, f->planted.p[j].c, 2));
        jot_set(m, o, "bone", jot_words(m, jot_t(f->bone)));
        jot_set(m, o, "planted", l);
        jot_set(m, o, "slide_cm", jot_real32(m, f->slide_cm));
        jot_push(m, feet, o);
    }
    jot_set(m, v, "feet", feet);
    jot_set(m, v, "travel", jot_reals32(m, c->travel.c, 3));
    if (c->has_speed) jot_set(m, v, "ground_speed", jot_real32(m, c->ground_speed));
    if (c->has_goes) jot_set(m, v, "goes", jot_reals32(m, c->goes.c, 3));
    if (c->has_rate) jot_set(m, v, "turn_rate", jot_real32(m, c->turn_rate));
    if (c->has_turns) jot_set(m, v, "root_turns", jot_real32(m, c->root_turns));
    if (c->has_went) jot_set(m, v, "root_goes", jot_real32(m, c->root_went));
    for (size_t i = 0; i < c->did.n; i++) jot_push(m, did, jot_of(m, &c->did.p[i]));
    if (did->n) jot_set(m, v, "did", did);
    for (size_t i = 0; i < c->busiest.n; i++) {
        Tree *l = jot_list(m);
        jot_push(m, l, jot_words(m, jot_t(c->busiest.p[i].name)));
        jot_push(m, l, jot_real32(m, c->busiest.p[i].much));
        jot_push(m, busy, l);
    }
    jot_set(m, v, "busiest", busy);
    jot_set(m, v, "still", words(m, c->still.p, c->still.n));
    jot_set(m, v, "ok", jot_bool(m, true));                  // the answer came: this is not the clip's, which is `clip_ok`
    jot_set(m, v, "findings", found(m, &c->findings));
    return v;
}
Tree *service_events(Mem *m, const Figure *f, size_t clip) {
    const Events told = watch_events(m, f, &AT(f->clips, clip));
    Tree *l = jot_list(m);
    for (size_t i = 0; i < told.n; i++) {
        const Event *e = &told.p[i];
        Tree *x = jot_object(m);
        jot_set(m, x, "name", jot_words(m, jot_t(e->name)));
        jot_set(m, x, "t", jot_real32(m, e->t));
        if (e->long_ >= 0.f) jot_set(m, x, "long", jot_real32(m, e->long_));
        if (e->bone) jot_set(m, x, "bone", jot_words(m, jot_t(e->bone)));
        jot_push(m, l, x);
    }
    return told.n ? l : NULL;
}
static Tree *rig(FigureCall *k, const FigWant *want, FigNotes *unmade, bool *folds);
static Tree *shown(FigureCall *k, const char *name, const char *what, const ViewSheet *sheet);
static Tree *bent(FigureCall *k, const Figure *f, double degrees);
static Tree *faced(FigureCall *k, const Figure *f);

// ---- as much of it as an answer needs (src/want.rs)
/// What was left out of what an answer was made from is told in it; what is wrong is said by all of it, for some of what is not there may only
/// not have been made.
static Tree *enough(FigureCall *k, FigWant want, Tree *(*make)(FigureCall *k, const FigWant *want, FigNotes *unmade, bool *folds)) {
    FigNotes left = {0};
    bool folds = false;
    Tree *v = make(k, &want, &left, &folds);
    if (!left.n) return v;
    if (!v) { const FigWant all = {0}; k->wrong = NULL; return make(k, &all, &left, &folds); }
    const char *l = "";
    for (size_t i = 0; i < left.n; i++) l = jot_fmt(k->m, "%s%s%s", l, i ? ", " : "", left.p[i]);
    jot_set(k->m, v, "not_looked_at", jot_say(k->m, "clips %s: not made for this, so not judged; build makes them all%s", l, folds ? ", and may put right what comes through cloth here" : ""));
    return v;
}
/// Clothes are given shapes for deep poses, chosen among all the clips: those of the clip it is in may lack some.
static bool folded(const Figure *f, const FigNotes *unmade) {
    const Ids *worn = member_layer(&f->mesh, "worn");
    if (!unmade->n || !f->clips.n || !worn) return false;
    for (size_t i = 0; i < worn->n; i++) if (worn->p[i]) return true;
    return false;
}

// ---- rig
static bool bent_told(FigureCall *k, const Figure *f, double degrees, Tree *v);
static bool written(FigureCall *k, const char *rel, const Bytes *b);
/// Where the bones are that were found, a limb a line, so that at= can put one right; the other side of a pair is not said again.
static Tree *limbs(Mem *m, const Figure *f) {
    Tree *o = jot_list(m); const Pose g = rig_stands(m, f); const char *line = ""; size_t many = 0; bool on = false, two = false;
    for (size_t j = 1; j <= f->joints.n; j++) {
        const Joint *x = j < f->joints.n ? &f->joints.p[j] : NULL; const size_t n = x ? strlen(x->name) : 0;
        const bool skip = x && ((n > 2 && !strcmp(x->name + n - 2, "_r")) || strstr(x->name, "_tip")), goes = x && on && x->parent == j - 1;
        if (*line && (!goes || skip)) { if (many++ < 24) jot_push(m, o, jot_say(m, "%s%s", line, two ? ", _r alike" : "")); line = ""; }
        on = x && !skip;
        if (on) two = n > 2 && !strcmp(x->name + n - 2, "_l");
        if (on) line = jot_fmt(m, "%s%s%s (%.2f, %.2f, %.2f)", line, *line ? ", " : "", x->name, (double)AT(g, j).t.c[0], (double)g.p[j].t.c[1], (double)g.p[j].t.c[2]);
    }
    if (many > 24) jot_push(m, o, jot_say(m, "and %zu more limbs", many - 24));
    return o;
}
/// Bones put into a mesh that is there, written as a .glb; then each joint bent, and what is wrong with it told.
static Tree *put_in(FigureCall *k, Figure *f, const FigMaps *maps, const char *out) {
    Mem *m = k->m; double degrees = 60.; const char *why; Tree *v = jot_object(m);
    if (!jot_ends(jot_t(out), ".glb")) return WRONG(k, "out is the .glb with bones, inside the worktree");
    if (!is_file(said(k, "path"))) return WRONG(k, "out puts bones into a file's mesh, a .glb, .npz or .obj; a recipe has f.rig() for that, and convert to write its figure");
    f->notes.n = 0;
    if ((why = service_put_in(k->own, k->req, f, k->threads))) return WRONG(k, "%s", why);
    const Bytes b = fig_write(k->own, f, maps, true);
    if (!written(k, out, &b)) return NULL;
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    jot_set(m, v, "bones", jot_whole(m, (int64_t)f->joints.n));
    if (jot_none(get(k, "joints"))) jot_set(m, v, "limbs", limbs(m, f));
    Words notes = {0};
    for (size_t i = 0; i < f->notes.n; i++) if (strncmp(f->notes.p[i], "rig(): bones by its shape", 25)) PUSH(m, notes, f->notes.p[i]);
    if (notes.n) jot_set(m, v, "notes", words(m, notes.p, notes.n));
    if (jot_f64(get(k, "bend"), &degrees) && degrees == 0.) return v;
    if (!(degrees >= 5. && degrees <= 150.)) return WRONG(k, "bend is how far each joint is turned, 5 to 150 degrees, or 0 for none, not %g", degrees);
    return bent_told(k, f, degrees, v) ? v : NULL;
}
static Tree *rig(FigureCall *k, const FigWant *want, FigNotes *unmade, bool *folds) {
    Mem *m = k->m, *own = k->own;
    const char *rel = said(k, "path"), *clip = said(k, "clip"), *why;
    if (!rel) return WRONG(k, "rig needs path: a .glb, an .fbx or a recipe");
    Figure f;
    FigMaps maps;
    if (!service_figure(k, rel, said(k, "figure"), want, &f, &maps, unmade)) return NULL;
    *folds = folded(&f, unmade);
    if (said(k, "out")) return put_in(k, &f, &maps, said(k, "out"));
    static const char *const WITH[] = {"joints", "at", "hard", "drop", "root_at", "only"};
    for (size_t i = 0; i < COUNT_(WITH); i++) if (!jot_none(get(k, WITH[i]))) return WRONG(k, "%s is for bones that are put in: out=\"boned.glb\" with it", WITH[i]);
    double degrees = 60.;
    if (!clip && (yes(k, "bend") || jot_f64(get(k, "bend"), &degrees))) return bent(k, &f, degrees);
    if (!clip && yes(k, "face")) return faced(k, &f);
    if (!clip) return service_figure_said(k, &f, yes(k, "tree"));
    const Clip *c;
    if (!judge_need(own, &f, clip, &c, &why)) return WRONG(k, "%s", why);
    const NearAsk near = call_near(star_open(own, NULL));
    const Figure bare = unhaired(own, &f);
    // It alone, as it is written.
    Figure only = bare;
    only.clips = (Clips){0};
    if (!baked_whole(c)) PUSH(own, only.clips, *c);
    const PlayedTolds acts = played_told(own, &only, k->filed, k->threads);
    const PlayedFaults seen = acts.n ? acts.p[0].is : (PlayedFaults){0};
    const JudgeMotion o = judged(own, &f, &bare, (size_t)(c - f.clips.p), broken_one(own, &bare, c, k->threads), &seen, k->filed, near, k->threads);
    Tree *v = motion_said(m, &o);
    if (acts.on && seen.n) {
        // The worst of it: near by, the part in orange and what it is in in blue, over the whole body; the moment itself is the one framed.
        const ViewSheet sheet = played_strip(own, acts.on, acts.p[0].clip, &seen.p[0]);
        Tree *made = sheet.wide ? shown(k, f.name, jot_fmt(m, "%s.worst", c->name), &sheet) : NULL;
        if (!made && sheet.wide) return NULL;
        if (made) {
            jot_set(m, v, "preview", jot_there(made, "path"));
            jot_set(m, v, "tokens", jot_there(made, "tokens"));
            jot_set(m, v, "shows", jot_say(m, "%s: %s", seen.p[0].is.check, seen.p[0].is.message));
        }
    }
    const Words bones = names(k, "bones");
    const Tree *gaps = get(k, "contacts");
    if (bones.n || (gaps->kind == JSON_LIST && gaps->n)) {
        Floats times = numbers(k, "times");
        if (!times.n && bones.n) for (int i = 0; i < 9; i++) PUSH(own, times, clip_length(c) * (float)i / 8.f);
        const Text t = jot_text(own, gaps, false);
        Json asked, track;
        JsonWrong w;
        if (!json_read(own, t.p, t.n, &asked, &w)) give_up("what was just written is no JSON");
        if (!judge_track(own, &f, c, bones, times, &asked, near, &track, &why)) return WRONG(k, "%s", why);
        jot_set(m, v, "track", jot_of(m, &track));
    }
    Tree *told = service_events(m, &f, (size_t)(c - f.clips.p));
    if (told) jot_set(m, v, "events", told);
    if (yes(k, "timing")) { const Words t = watch_timing(own, &f, c); jot_set(m, v, "timing", words(m, t.p, t.n)); }
    jot_set(m, v, "clip_ok", jot_bool(m, o.ok));
    return v;
}
Tree *service_rig(FigureCall *k) {
    const char *clip = said(k, "clip");
    return enough(k, (FigWant){.clips = &clip, .many = clip != NULL}, rig);
}

// ---- film
/// A name as one of a file.
static const char *plain(Mem *m, const char *s) {
    Bytes o = {0};
    const Text t = jot_t(s);
    for (size_t at = 0, n; at < t.n; at += n) {
        const uint32_t c = jot_letter(t, at, &n);
        if (is_alpha(c) || is_numeric(c) || c == '_' || c == '-') bytes_put(m, &o, t.p + at, n); else PUSH(m, o, (uint8_t)'_');
    }
    return jot_word_of(m, (Text){(const char *)o.p, o.n});
}
const char *figure_mark(const FigureCall *k, const char *but) {
    const Text t = jot_text(k->own, k->req, false);
    Json j;
    JsonWrong w;
    return json_read(k->own, t.p, t.n, &j, &w) ? folder_mark(k->m, &j, but) : "";
}
static bool written(FigureCall *k, const char *rel, const Bytes *b) {
    const char *to = service_inside(k->m, k->root, jot_t(rel), &k->wrong), *why;
    if (!to) return false;
    if ((why = service_write(k->m, to, b->p, b->n))) return WRONG(k, "%s: %s", rel, why);
    return true;
}
static Tree *shown(FigureCall *k, const char *name, const char *what, const ViewSheet *sheet) {
    Mem *m = k->m;
    const char *out = strcmp(what, "bent") ? said(k, "out") : NULL;
    const size_t n = out ? strlen(out) : 0;
    if (out && (n < 4 || strcasecmp(out + n - 4, ".png"))) return WRONG(k, "out is a .png inside the worktree, not %s; an .mp4 with video=true", out);
    const char *stem = jot_fmt(m, "%s.%s", plain(m, name), plain(m, what)), *mark = out ? "" : figure_mark(k, "clip");
    if (!out) out = jot_fmt(m, ".relay-art/views/%s%s.png", stem, mark);
    const Bytes png = view_png(k->own, sheet, k->threads);
    if (!written(k, out, &png)) return NULL;
    if (*mark) folder_few(m, k->root, ".relay-art/views", stem);
    Tree *v = jot_object(m);
    jot_set(m, v, "figure", jot_words(m, jot_t(name)));
    jot_set(m, v, "clip", jot_words(m, jot_t(what)));
    jot_set(m, v, "path", jot_words(m, jot_t(out)));
    jot_set(m, v, "width", jot_whole(m, sheet->wide));
    jot_set(m, v, "height", jot_whole(m, sheet->high));
    jot_set(m, v, "tokens", jot_whole(m, view_tokens(sheet->wide, sheet->high)));
    return v;
}
LIST(const uint8_t *, Frames);
/// The clip whole, at the pace it is played at, as a film; and what is shown of it to an agent.
static Tree *moving(FigureCall *k, const Figure *f, const Clip *c, ReelAsk ask, float shutter) {
    Mem *m = k->m, *own = k->own;
    const float end = clip_length(c);
    if (ask.views.n > 3) ask.views.n = 3;
    // No more than what a sheet of them all leaves room for in memory.
    float fps = end > 8.f ? 15.f : 30.f;
    size_t n = place((double)roundf(end * fps));
    n = n < 2 ? 2 : n > 300 ? 300 : n;
    if (end > 0.f) fps = (float)n / end;
    ask.times = (Floats){0};
    for (size_t i = 0; i < n; i++) PUSH(own, ask.times, end * (float)i / (float)n);
    const uint32_t most_ = (uint32_t)within(floor(sqrt(48e6 / (double)(n * ask.views.n))), 96., 720.), cell = (uint32_t)count(k, "size", 420, 96, 720);
    ask.cell = cell < most_ ? cell : most_;
    ask.open = shutter / fps;
    const ViewSheet sheet = reel_strip(own, f, c, &ask, k->threads);
    const size_t w = AT(sheet.panes, 0).area[2], h = sheet.panes.p[0].area[3];
    Frames frames = {0};
    for (size_t i = 0; i < sheet.panes.n; i++) {
        const uint32_t *a = sheet.panes.p[i].area;
        Bytes b = {0};
        SIZED(own, b, w * h * 3);
        for (size_t r = 0; r < h; r++) {
            const uint8_t *row = SPAN(sheet.rgba, ((a[1] + r) * sheet.wide + a[0]) * 4, w * 4);
            for (size_t x = 0; x < w; x++) for (size_t j = 0; j < 3; j++) b.p[(r * w + x) * 3 + j] = row[x * 4 + j];
        }
        PUSH(own, frames, b.p);
    }
    const FilmOf film = {.frames = frames.p, .n = frames.n, .size = {w, h}, .fps = fps};
    const char *room = service_inside(m, k->root, jot_t(".relay-art/views"), &k->wrong), *why, *stem = jot_fmt(m, "%s.%s", plain(m, f->name), plain(m, c->name)), *name = jot_fmt(m, ".relay-art/views/%s%s", stem, figure_mark(k, "clip")), *out = said(k, "out");
    if (!room) return NULL;
    if ((why = service_folder(m, room))) return WRONG(k, "%s: %s", room, why);
    FilmBy by = k->film;
    by.of = (void *)(uintptr_t)room;
    const FilmMade made = film_encode(own, &film, false, &by, k->threads);
    size_t size[2];
    const Bytes strip = film_strip(own, &film, 8, 1024, size), png = film_png(own, strip.p, size);
    const char *path = jot_fmt(m, "%s%s", name, strcmp(made.end, ".png") ? made.end : ".film.png"), *see = jot_fmt(m, "%s.png", name), *tail = path + strlen(path) - 4;
    if (!written(k, path, &made.bytes) || !written(k, see, &png)) return NULL;
    folder_few(m, k->root, ".relay-art/views", stem);
    if (out) {
        if (!jot_ends(jot_t(out), tail)) return WRONG(k, "out is a %s file here, not %s%s%s", tail, out, made.note ? ": " : "", made.note ? made.note : "");
        if (!written(k, out, &made.bytes)) return NULL;
        path = out;
    }
    Tree *v = jot_object(m);
    jot_set(m, v, "figure", jot_words(m, jot_t(f->name)));
    jot_set(m, v, "clip", jot_words(m, jot_t(c->name)));
    jot_set(m, v, "video", jot_words(m, jot_t(path)));
    jot_set(m, v, "path", jot_words(m, jot_t(see)));
    jot_set(m, v, "frames", jot_whole(m, (int64_t)n));
    jot_set(m, v, "fps", jot_real32(m, roundf(fps * 100.f) / 100.f));
    jot_set(m, v, "seconds", jot_real32(m, end));
    jot_set(m, v, "width", jot_whole(m, (int64_t)size[0]));
    jot_set(m, v, "height", jot_whole(m, (int64_t)size[1]));
    jot_set(m, v, "tokens", jot_whole(m, (int64_t)((size[0] * size[1] + 749) / 750)));
    if (made.note) jot_set(m, v, "note", jot_words(m, jot_t(made.note)));
    return v;
}
static bool painted(const Tree *v, ReelPaint *out) {
    static const char *const WAYS[] = {[REEL_MATERIALS] = "materials", [REEL_WEIGHTS] = "weights", [REEL_BONES] = "bones"};
    Text t;
    // A name alone, or as serde has it too, one with nothing behind it.
    if (v->kind == JSON_OBJECT && v->n == 1 && jot_none(v->p[0].is)) t = v->p[0].key;
    else if (!jot_word(v, &t)) return false;
    for (int i = 0; i < 3; i++) if (jot_alike(t, jot_t(WAYS[i]))) { *out = (ReelPaint)i; return true; }
    return false;
}
static bool has(const FigureCall *k, const char *key) { for (size_t i = 0; i < k->req->n; i++) if (jot_alike(k->req->p[i].key, jot_t(key))) return true; return false; }
static bool bone(FigureCall *k, const Figure *f, const char *name, size_t *out) {
    *out = rig_joint(f, name);
    if (*out != NO_BONE) return true;
    Words all = {0};
    for (size_t j = 0; j < f->joints.n; j++) PUSH(k->own, all, f->joints.p[j].name);
    const char *near = service_nearest(k->own, jot_t(name), all.p, all.n);
    return near ? WRONG(k, "no bone named %s; did you mean %s?", name, near) : WRONG(k, "no bone named %s; there are %s", name, rig_bones_said(k->own, f));
}
/// Of a clip that moves less than its pictures can show: how much, where, and what shows it. Nothing of any other.
static void too_still(FigureCall *k, Tree *v, const Figure *f, const Clip *c, const ReelAsk *ask) {
    Mem *own = k->own;
    Box3 box;
    if (ask->times.n < 2 || !mesh_box(&f->mesh, &box)) return;
    const float pixel = mostf(mostf(box.hi.c[0] - box.lo.c[0], box.hi.c[1] - box.lo.c[1]), box.hi.c[2] - box.lo.c[2]) / (float)ask->cell;
    V3s first = {0};
    float most = 0.f;
    size_t at = 0;
    for (size_t i = 0; i < ask->times.n; i++) {
        Pose p = {0};
        clip_at(own, c, ask->times.p[i], &p);
        const size_t n = place((double)roundf(ask->times.p[i] * c->fps));
        const V3s now = rig_posed(own, f, p, c->morphs.n ? c->morphs.p[n < c->morphs.n ? n : c->morphs.n - 1] : (Floats){0}, k->threads);
        if (!i) { first = now; continue; }
        for (size_t q = 0; q < now.n && q < first.n; q++) { const float far = len(sub(now.p[q], first.p[q])); if (far > most) { most = far; at = q; } }
        if (most > 2.f * pixel) return;
    }
    if (!(most > 0.f)) { jot_set(k->m, v, "moves", jot_words(k->m, jot_t("nothing: every picture is the same"))); return; }
    const Hang *h = at < f->skin.n ? &f->skin.p[at] : NULL;
    const V3 p = AT(first, at);
    const char *name = h && h->c[0].bone < f->joints.n ? f->joints.p[h->c[0].bone].name : "";
    jot_set(k->m, v, "moves", jot_say(k->m, "%.2g mm at most, less than these pictures show, at [%.4g, %.4g, %.4g]; near=[\"%s\", %.2g] shows it", (double)most * 1e3, (double)p.c[0], (double)p.c[1], (double)p.c[2], name, (double)mostf(most * 10.f, .005f)));
}
static Tree *film(FigureCall *k, const FigWant *want, FigNotes *unmade, bool *folds) {
    Mem *m = k->m, *own = k->own;
    const char *rel = said(k, "path"), *clip = said(k, "clip"), *why;
    if (!rel) return WRONG(k, "film needs path: a .glb, an .fbx or a recipe");
    Figure f;
    FigMaps maps;
    if (!service_figure(k, rel, said(k, "figure"), want, &f, &maps, unmade)) return NULL;
    *folds = folded(&f, unmade);
    const bool still = !clip && (!f.clips.n || yes(k, "rest"));
    const Clip *c = NULL;
    if (!still && !judge_need(own, &f, clip, &c, &why)) return WRONG(k, "%s", why);
    ReelAsk ask = {.paint = REEL_MATERIALS, .follow = yes(k, "follow")};
    if (has(k, "paint") && !painted(get(k, "paint"), &ask.paint)) return WRONG(k, "paint is materials, weights or bones");
    Words views = names(k, "views");
    if (!views.n) {
        static const char *const STILL_[] = {"front", "side", "35"}, *const MOVES[] = {"side", "front"};
        for (size_t i = 0; i < (still ? 3 : 2); i++) PUSH(own, views, still ? STILL_[i] : MOVES[i]);
    }
    for (size_t i = 0; i < views.n; i++) {
        ReelSight s;
        if (!reel_sight(views.p[i], &s)) return WRONG(k, "%s: a view is front, side, top, back, solid, or degrees to turn it", views.p[i]);
        PUSH(own, ask.views, s);
    }
    // A bone, or a bone and how much of what is round it.
    const Tree *near = get(k, "near");
    if (!jot_none(near)) {
        const Tree *n = near->kind == JSON_LIST ? jot_at(near, 0) : near;
        Text t;
        double r;
        if (!jot_word(n, &t)) return WRONG(k, "near is a bone, or [bone, metres]: \"hand_r\", [\"head\", 0.25]");
        if (!bone(k, &f, jot_word_of(m, t), &ask.near)) return NULL;
        ask.close = true;
        if (near->kind == JSON_LIST && jot_f64(jot_at(near, 1), &r)) ask.reach = (float)within(r, 0.01, 100.);
    }
    Floats times = numbers(k, "times");
    if (!c) {
        ask.cell = (uint32_t)count(k, "size", 480, 64, 1400);
        ask.follow = false;
        PUSH(own, ask.times, 0.f);
        const ViewSheet sheet = reel_strip(own, &f, NULL, &ask, k->threads);
        return shown(k, f.name, "rest", &sheet);
    }
    const float end = clip_length(c);
    // How much of a picture's time the lens is open.
    const Tree *open = get(k, "shutter");
    float shutter = 0.f;
    if (jot_yes(open)) shutter = 0.5f;
    else if (!jot_none(open) && !jot_no(open)) {
        double x;
        if (!jot_f64(open, &x) || !(x >= 0. && x <= 4.)) { const Text t = jot_text(m, open, false); return WRONG(k, "shutter is how much of a frame the lens is open, 0 to 4 (.5 as a film has it), not %.*s", TREE_T(t)); }
        shutter = (float)x;
    }
    if (yes(k, "video")) return moving(k, &f, c, ask, shutter);
    if (!times.n) {
        const size_t n = (size_t)count(k, "frames", 8, 1, 32);
        const Floats part = numbers(k, "between");
        const float a = part.n == 2 ? part.p[0] : 0.f, b = part.n == 2 ? part.p[1] : end;
        for (size_t i = 0; i < n; i++) PUSH(own, times, n == 1 ? a : a + (b - a) * (float)i / (float)(n - 1));
    }
    for (size_t i = 0; i < times.n; i++) if (times.p[i] > end * 1.25f + 0.25f)
        return WRONG(k, "times are seconds, and %s is %.3g s long: %.3g is far past its end%s", c->name, (double)end, (double)times.p[i], times.p[i] <= (float)c->frames.n ? jot_fmt(m, "; frame %.3g is at %.3g s", (double)times.p[i], (double)(times.p[i] / c->fps)) : "");
    if (times.n > 32) times.n = 32;
    // "hand_r.tip" is the hand and the far end of what it holds.
    const Words trails = names(k, "trails");
    for (size_t i = 0; i < trails.n; i++) {
        size_t n = strlen(trails.p[i]), j;
        const bool tip = jot_ends(jot_t(trails.p[i]), ".tip");
        while (jot_ends((Text){trails.p[i], n}, ".tip")) n -= 4;
        const char *word = jot_word_of(m, (Text){trails.p[i], n});
        ReelTip t = {0};
        j = rig_joint(&f, word);
        if (tip && j != NO_BONE) t.is = watch_tip(own, &f, j, &t.bone, &t.at);
        if (j != NO_BONE && (!tip || t.is)) {
            PUSH(own, ask.trails, j);
            PUSH(own, ask.tips, t);
            continue;
        }
        // "tail", "legs", or a bone's tip that holds nothing: the far end of that part.
        const KeysBody body = keys_body(own, &f);
        KeysRows parts;
        if (!keys_find(own, &body, word, &parts, &why)) return WRONG(k, "%s", why);
        for (size_t q = 0; q < parts.n && ask.trails.n < 16; q++) {
            const KeysRow *r = &parts.p[q];
            j = r->bones.p[r->bones.n - 1];
            // Of a bone of one, its own skin's end or the next joint.
            const V3 end = j == rig_joint(&f, word) ? trs_from(&(Trs){.t = add(AT(body.rest, j).t, mul(r->line, keys_long(&body, j))), .r = STILL, .s = v3(1.f, 1.f, 1.f)}, &body.rest.p[j]).t : r->end;
            PUSH(own, ask.trails, j);
            PUSH(own, ask.tips, ((ReelTip){.bone = j, .at = end, .end = true}));
        }
    }
    ask.onion = yes(k, "onion");
    const uint32_t asked = (uint32_t)count(k, "size", 260, 64, 1024);
    if (ask.views.n > 6) return WRONG(k, "%zu views; a strip shows at most 6", ask.views.n);
    // At most about 8 million pixels in all, so a strip stays a picture a model can read.
    const size_t many = (ask.onion ? 1 : times.n) * ask.views.n;
    const uint32_t side = (uint32_t)sqrt(FILM_PIXELS / (double)(many ? many : 1)), fits = side > 66 ? side - 2 : 64;
    ask.cell = asked < fits ? asked : fits;
    ask.times = times;
    ask.open = shutter / 30.f;
    const ViewSheet sheet = reel_strip(own, &f, c, &ask, k->threads);
    Tree *v = shown(k, f.name, c->name, &sheet);
    if (v && !ask.close && !trails.n) too_still(k, v, &f, c, &ask);
    if (v && ask.cell < asked) {
        jot_set(m, v, "size", jot_whole(m, ask.cell));
        jot_set(m, v, "note", jot_say(m, "each picture is %u px, not %u: so many frames and views at that size would be too large a strip", ask.cell, asked));
    }
    return v;
}
/// Each joint bent by itself, a picture each, and what that does to the skin there (c/bones).
typedef struct { size_t joint; const BonesFault *is; bool both; } Wronged;
static int worst_first(const void *a, const void *b) { const BonesFault *x = ((const Wronged *)a)->is, *y = ((const Wronged *)b)->is; return x->kind != y->kind ? (x->kind < y->kind ? -1 : 1) : x->much * mostf(x->area, 1e-6f) > y->much * mostf(y->area, 1e-6f) ? -1 : 1; }
static const char *amiss(Mem *m, const BonesFault *w) {
    const double much = (double)w->much, cm2 = (double)w->area * 1e4; const char *in = w->area > 0.f ? jot_fmt(m, "%.*f cm2", cm2 < 10. ? 1 : 0, cm2) : "";
    switch (w->kind) {
        case BONES_OFF: return jot_fmt(m, "%s stays behind, %.1f cm off %s", *w->of ? w->of : "a piece", much * 100., !strcmp(w->of, w->by) ? "the rest" : *w->by ? w->by : "the rest");
        case BONES_DRAWN: return jot_fmt(m, "%s of skin drawn out, up to %.1f times", in, much);
        case BONES_THROUGH: return jot_fmt(m, "%s comes %.1f cm through %s, %s", *w->of ? w->of : "skin", much * 100., !strcmp(w->of, w->by) ? "another piece of it" : w->by, in);
        case BONES_THIN: return jot_fmt(m, "keeps %.0f %% of its volume", much * 100.);
        case BONES_ROLLED: return jot_fmt(m, "turned about itself keeps %.0f %% of its volume", much * 100.);
        case BONES_FOLDED: return jot_fmt(m, "%s of skin stands inside out", in);
    }
    return "";
}
/// What is wrong with each joint when it is bent, the worst first, with a small picture of each: nothing of those that are well.
static bool bent_told(FigureCall *k, const Figure *f, double degrees, Tree *v) {
    static const char *const WHY[] = {[BONES_OFF] = "stays behind: it hangs on another bone than what it sits on", [BONES_DRAWN] = "drawn out: neighbours hang on bones far apart; the joint lies elsewhere, or skin of one limb hangs on another; made of stiff pieces: hard",
        [BONES_THROUGH] = "comes through: the two do not hang on the same bones alike; the cover's weights from what is under it, or that skin left out", [BONES_THIN] = "volume: half bones at the joint (twist()) keep more", [BONES_FOLDED] = "inside out: weights change over too short a way, or too few triangles",
        [BONES_ROLLED] = "turned: a twist bone along it (twist()) keeps more"};
    Mem *m = k->m, *own = k->own; const Figure bare = unhaired(own, f); const BonesBent b = bones_bend(own, &bare, (float)degrees, k->threads); LIST(Wronged, Wrongeds); Wrongeds all = {0}; LIST(ReelShot, Shots); Shots shots = {0}; Box3 box; bool of[BONES_ROLLED + 1] = {false};
    // (Of one that was just given bones it is no mistake: it is written.)
    if (!b.of.n && !jot_none(jot_get(v, "written"))) { jot_set(m, v, "bent", jot_words(m, jot_t("no joint has skin on both sides of it: nothing to bend"))); return true; }
    if (!b.of.n) { k->wrong = service_fail(m, "%s has no joint with skin on both sides of it to bend", f->name); return false; }
    for (size_t i = 0; i < b.of.n; i++) if (b.of.p[i].faults.n) {
        const BonesFault *w = &b.of.p[i].faults.p[0]; const char *twin = rig_twin(own, AT(f->joints, b.of.p[i].joint).name); bool is = false;
        // Left and right alike are said once.
        for (size_t q = 0; twin && q < all.n; q++) if (!strcmp(AT(f->joints, b.of.p[all.p[q].joint].joint).name, twin) && all.p[q].is->kind == w->kind) is = all.p[q].both = true;
        if (!is) PUSH(own, all, ((Wronged){i, w, false}));
    }
    jot_set(m, v, "bent", jot_say(m, "%zu joints by %g degrees, short thick ones less", b.of.n, degrees));
    jot_set(m, v, "joints_wrong", jot_whole(m, (int64_t)b.broken));
    if (!all.n || !mesh_box(&bare.mesh, &box)) return true;
    qsort(all.p, all.n, sizeof *all.p, worst_first);
    enum { SHOWN = 9 };
    Tree *l = jot_list(m), *why = jot_list(m);
    for (size_t i = 0; i < all.n; i++) {
        const BonesBend *x = &b.of.p[all.p[i].joint]; const BonesFault *w = all.p[i].is; const V3 side = dot(x->axis, w->way) < 0.f ? mul(x->axis, -1.f) : x->axis; const char *name = AT(f->joints, x->joint).name, *said_ = "";
        for (size_t q = 0; q < x->faults.n; q++) { bool again = false; for (size_t p = 0; p < q; p++) again |= x->faults.p[p].kind == x->faults.p[q].kind; if (!again) { said_ = jot_fmt(m, "%s%s%s", said_, q ? "; " : "", amiss(m, &x->faults.p[q])); of[x->faults.p[q].kind] = true; } }
        if (i < 2 * SHOWN) jot_push(m, l, jot_say(m, "%zu %s%s at %.0f degrees: %s, near (%.2f, %.2f, %.2f)", i + 1, name, all.p[i].both ? " and its other side" : "", (double)x->degrees, said_, (double)w->at.c[0], (double)w->at.c[1], (double)w->at.c[2]));
        if (i < SHOWN) PUSH(own, shots, ((ReelShot){all.p[i].joint + 1, w->at, w->now, add(w->way, mul(side, 0.8f)), mostf(2.f * x->thick, 0.012f * len(sub(box.hi, box.lo)))}));
    }
    if (all.n > 2 * SHOWN) jot_push(m, l, jot_say(m, "and %zu more", all.n - 2 * SHOWN));
    const ViewSheet sheet = reel_bent(own, &bare, &b.clip, shots.p, shots.n, 200, k->threads); const Tree *pic = shown(k, f->name, "bent", &sheet);
    if (!pic) return false;
    for (size_t i = 0; i < COUNT_(WHY); i++) if (of[i]) jot_push(m, why, jot_words(m, jot_t(WHY[i])));
    jot_set(m, v, "wrong", l); jot_set(m, v, "why", why);
    static const char *const KEPT[] = {"path", "width", "height", "tokens"};
    for (size_t i = 0; i < COUNT_(KEPT); i++) jot_set(m, v, KEPT[i], jot_copy(m, jot_get(pic, KEPT[i])));
    jot_set(m, v, "note", jot_words(m, jot_t("picture: by those numbers, each at rest and bent, the place ringed")));
    return true;
}
static Tree *bent(FigureCall *k, const Figure *f, double degrees) {
    if (!(degrees >= 5. && degrees <= 150.)) return WRONG(k, "bend is how far each joint is turned, 5 to 150 degrees, not %g", degrees);
    Tree *v = jot_object(k->m);
    jot_set(k->m, v, "figure", jot_words(k->m, jot_t(f->name)));
    return bent_told(k, f, degrees, v) ? v : NULL;
}
/// Its face in each of its shapes, a picture each, and what goes wrong there (c/mimic).
static Tree *faced(FigureCall *k, const Figure *f) {
    Mem *m = k->m, *own = k->own;
    Words shapes = {0};
    const Words views = names(k, "views"), only = names(k, "shapes");
    const Clip c = mimic_clip(own, f, only, &shapes);
    if (shapes.n < 2 && only.n) return WRONG(k, "%s has no shape that begins with %s", f->name, only.p[0]);
    if (shapes.n < 2) return WRONG(k, "%s has none of the 52 shapes of a face (jawOpen, eyeBlinkLeft ..): f.mimic() makes them on a head of your own or a file's, f.eyes(close=True) on a human()", f->name);
    ReelAsk ask = {.close = true};
    ReelSight sight;
    if (!reel_sight(views.n ? views.p[0] : "20", &sight)) return WRONG(k, "%s: a view is front, side, top, back, solid, or degrees to turn it", views.p[0]);
    PUSH(own, ask.views, sight);
    const Pose stands = rig_stands(own, f);
    const size_t l = rig_joint(f, "eye_l"), r = rig_joint(f, "eye_r");
    ask.near = l != NO_BONE ? l : rig_joint(f, "head");
    if (ask.near == NO_BONE) ask.near = 0;
    ask.reach = l != NO_BONE && r != NO_BONE ? 1.55f * len(sub(AT(stands, l).t, AT(stands, r).t)) : 0.f;
    Tree *said_ = jot_list(m);
    const MimicLooks looks = mimic_looks(own, f, k->threads);
    for (size_t i = 0; i < shapes.n; i++) {
        if (ask.times.n >= 32) break;
        const char *line = jot_fmt(m, "%zu %s", ask.times.n, shapes.p[i]);
        for (size_t q = 0; q < looks.n; q++) {
            const MimicLook *x = &looks.p[q];
            if (strcmp(x->shape, shapes.p[i])) continue;
            if (x->bare > 0.f) line = jot_fmt(m, "%s: THE LIDS DO NOT MEET, %.1f mm2 of the eye are seen", line, (double)(x->bare * 1e6f));
            if (x->sunk > 0.f) line = jot_fmt(m, "%s: SKIN GOES INTO THE EYE, %.1f mm", line, (double)(x->sunk * 1e3f));
            if (x->through > 0.f) line = jot_fmt(m, "%s: TEETH COME THROUGH THE %s, %.1f mm", line, x->under ? "SKIN UNDER THE JAW" : "LIPS", (double)(x->through * 1e3f));
        }
        jot_push(m, said_, jot_words(m, jot_t(line)));
        PUSH(own, ask.times, (float)i);
    }
    ask.cell = (uint32_t)count(k, "size", 260, 64, 500);
    const ViewSheet sheet = reel_strip(own, f, &c, &ask, k->threads);
    Tree *v = shown(k, f->name, "face", &sheet);
    if (!v) return NULL;
    jot_set(m, v, "shapes", said_);
    if (shapes.n > 32) jot_set(m, v, "note", jot_say(m, "the first 31 of %zu; shapes=[\"mouth\", \"brow\"] shows those that begin so", shapes.n - 1));
    return v;
}
Tree *service_film(FigureCall *k) {
    const char *clip = said(k, "clip");
    return enough(k, (FigWant){.still = !clip && yes(k, "rest"), .clips = &clip, .many = clip != NULL}, film);
}

// ---- convert
/// Any .glb as a small one for phones and the web; what it is made of stays as it is.
static Tree *made_small(FigureCall *k, const ServiceSmall *how, const char *rel, const char *out) {
    Mem *m = k->m, *own = k->own;
    const char *p = service_inside(m, k->root, jot_t(rel), &k->wrong), *why, *stem = strrchr(rel, '/') ? strrchr(rel, '/') + 1 : rel;
    Bytes b;
    ServiceMade one;
    if (!p) return NULL;
    if ((why = service_read(own, p, false, &b)) || (why = probe_whole(own, p, &b))) return WRONG(k, "%s: %s", rel, service_near(own, p, rel, why));
    const char *name = jot_word_of(own, (Text){stem, strlen(stem) - 4});
    if ((why = service_small_of(own, how, &name, &b, 1, &one))) return WRONG(k, "%s", why);
    if (!written(k, out, &one.glb)) return NULL;
    Tree *v = jot_copy(m, one.said);
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    return v;
}
static Tree *picture_packed(FigureCall *k, const char *rel, const char *out) {
    Mem *m = k->m, *own = k->own;
    const char *p = service_inside(m, k->root, jot_t(rel), &k->wrong), *why;
    Bytes b, to = {0};
    Tree *v;
    double fine;
    if (!p) return NULL;
    if (!jot_f64(get(k, "fine"), &fine)) fine = 75.;
    if (!(fine >= 1. && fine <= 100.)) return WRONG(k, "fine is 1 to 100: how much of a file it may be for how like it stays");
    if ((why = service_read(own, p, false, &b)) || (why = service_ktx(own, b.p, b.n, said(k, "pictures"), rel, fine, k->threads, &to, &v))) return WRONG(k, "%s: %s", rel, service_near(own, p, rel, why));
    if (!written(k, out, &to)) return NULL;
    v = jot_copy(m, v);
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    return v;
}
static Tree *as_numbers(FigureCall *k, const char *rel, const char *out) {
    Mem *m = k->m, *own = k->own;
    const char *p = service_inside(m, k->root, jot_t(rel), &k->wrong), *why;
    Bytes b, to = {0};
    Tree *v;
    if (!p) return NULL;
    if (!jot_ends(jot_t(rel), ".glb")) return WRONG(k, "a .npz is made of a .glb, which `export` writes of a recipe: not of %s", rel);
    if ((why = service_read(own, p, false, &b)) || (why = service_numbers(own, b.p, b.n, stem(own, p), k->threads, &to, &v))) return WRONG(k, "%s: %s", rel, why);
    if (!written(k, out, &to)) return NULL;
    v = jot_copy(m, v);
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    return v;
}
/// A model as an .obj, its faces of four as such, to go on with in another program (c/retopo).
static Tree *with_quads(FigureCall *k, const char *rel, const char *out) {
    Mem *m = k->m;
    const char *p = service_inside(m, k->root, jot_t(rel), &k->wrong), *why;
    Bytes b, to = {0};
    size_t fours, threes;
    if (!p) return NULL;
    if ((why = service_read(k->own, p, false, &b)) || (why = retopo_glb_obj(k->own, b.p, b.n, strrchr(rel, '/') ? strrchr(rel, '/') + 1 : rel, &to, &fours, &threes))) return WRONG(k, "%s: %s", rel, service_near(k->own, p, rel, why));
    if (!written(k, out, &to)) return NULL;
    Tree *v = jot_object(m);
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    jot_set(m, v, "quads", jot_whole(m, (int64_t)fours));
    jot_set(m, v, "tris", jot_whole(m, (int64_t)threes));
    return v;
}
Tree *service_convert(FigureCall *k) {
    Mem *m = k->m, *own = k->own;
    const char *rel = said(k, "path"), *out = said(k, "out"), *why;
    if (!rel) return WRONG(k, "convert needs path");
    if (out && jot_ends(jot_t(out), ".ktx2")) return picture_packed(k, rel, out);
    if (out && jot_ends(jot_t(out), ".npz")) return as_numbers(k, rel, out);
    if (out && jot_ends(jot_t(out), ".obj") && jot_ends(jot_t(rel), ".glb")) return with_quads(k, rel, out);
    if (!out || !jot_ends(jot_t(out), ".glb")) return WRONG(k, "convert needs out, a .glb inside the worktree, a .npz for numpy, a .ktx2 for a picture, or an .obj for a .glb's faces");
    ServiceSmall light;
    if ((why = service_small_ask(m, k->req, false, k->threads, &light))) return WRONG(k, "%s", why);
    light.want.plain = false;
    if (light.is && jot_ends(jot_t(rel), ".glb")) return made_small(k, &light, rel, out);
    Figure f;
    FigMaps maps;
    FigNotes unmade;
    const FigWant all = {0};
    if (!service_figure(k, rel, said(k, "figure"), &all, &f, &maps, &unmade)) return NULL;
    double x;
    const float turn = jot_f64(get(k, "turn"), &x) ? (float)x : 0.f, scale = jot_f64(get(k, "scale"), &x) ? (float)x : 1.f;
    if (scale <= 0.f) return WRONG(k, "scale is more than 0");
    if (turn != 0.f || scale != 1.f) f = judge_turned(own, &f, turn, scale);
    const Words keep = names(k, "clips");
    const Clip *c;
    for (size_t i = 0; i < keep.n; i++) if (!judge_need(own, &f, keep.p[i], &c, &why)) return WRONG(k, "%s", why);
    if (keep.n) {
        Clips some = {0};
        for (size_t i = 0; i < f.clips.n; i++) for (size_t j = 0; j < keep.n; j++) if (!strcmp(f.clips.p[i].name, keep.p[j])) { PUSH(own, some, f.clips.p[i]); break; }
        f.clips = some;
    }
    Bytes b = fig_write(own, &f, &maps, true);
    if (light.is) {
        ServiceMade one;
        if ((why = service_small_of(own, &light, &f.name, &b, 1, &one))) return WRONG(k, "%s: %s", rel, why);
        if (!written(k, out, &one.glb)) return NULL;
        Tree *v = jot_copy(m, one.said);
        jot_set(m, v, "written", jot_words(m, jot_t(out)));
        return v;
    }
    if (!written(k, out, &b)) return NULL;
    Tree *v = service_figure_said(k, &f, false);
    jot_out(v, "tree");
    jot_set(m, v, "written", jot_words(m, jot_t(out)));
    jot_set(m, v, "bytes", jot_whole(m, (int64_t)b.n));
    return v;
}

// ---- trace
static Tree *trace(FigureCall *k, const FigWant *want, FigNotes *unmade, bool *folds) {
    const Figure *f = NULL;
    Tree *v = service_traced(k, want, unmade, &f);
    if (f) *folds = folded(f, unmade);
    return v;
}
Tree *service_trace(FigureCall *k) {
    const char *clip = said(k, "clip");
    return enough(k, (FigWant){.still = !clip, .clips = &clip, .many = clip != NULL}, trace);
}
