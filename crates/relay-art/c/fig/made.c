// A body with all its recipe asks of it done: sparser versions, its clips, what its materials are, and the files of it. src/engine.rs `figure_of`,
// with `take` of src/rig/act.rs.
#include "fig/ask.h"
#include "fig/body.h"
#include "fig/solid.h"
#include "fig/fig.h"
#include "fig/hair.h"
#include "fig/say.h"
#include "judge/judge.h"
#include "dress/moves.h"
#include "roam/roam.h"
#include "talk/talk.h"
#include "talk/take.h"
#include "dress/lap.h"
#include "flex/flex.h"
#include "dress/swing.h"
#include "dress/harness.h"
#include "over/over.h"
#include "fig/fallen.h"
#include "fig/mends.h"
#include "human/kept.h"
#include "fig/copy.h"
#include "fig/kept.h"
#include "open/open.h"
#include "open/steps.h"
#include "look/body.h"
#include "other/blake3/blake3.h"

bool groom_swings(const struct Groom *g);                                // groom/abc.h, the same
NearAsk call_near(Star *s);                                       // call/figure.h, which has other words for what a body moves by
void mech_rams(Mem *m, const Figure *f, Clip *c);                        // mech/mech.h, the same
typedef struct { const FigNeeds *n; } Clipping;

// ---- what a clip asks for
static bool stands(void *of, Mem *m, const Figure *f, const char *stance, Pose *out, const char **why) {
    Clipping *k = of; Clip c = {.fps = 30.f, .frames = member_still(m, f, 1)};
    const RPlay p = {.what = PLAY_WHAT_STANCE, .kind = recipe_words(stance), .seconds = {true, .1}, .power = 1., .seed = 1, .count = 1}; const PlayHelp h = {k->n->near, 1, NULL, NULL};
    if (!show_play(m, f, &c, &p, 1, true, false, (Pose){0}, &h, why)) return false;
    *out = c.frames.p[0];
    return true;
}
static void lives(void *of, Mem *m, const Figure *f, Clip *c, const RPlay *plays, size_t n, Jsons did, double begin) {
    NearAsk near = ((const Clipping *)of)->n->near;
    talk_lives(&near, m, f, c, plays, n, did, begin);
}
static bool face(void *of, Mem *m, const Figure *f, Clip *c, const RFaceAct *how, const char **why) {
    const FigNeeds *n = ((const Clipping *)of)->n; NearAsk near = n->near;
    if (how->how == FACE_HOW_TAKE) {
        // Read each time: no file of it is held.
        Bytes b = {0}; const char *stem = NULL, *path = fig_word(m, how->text), *bad = NULL; Take take;
        if (!n->ask || !n->ask->bytes || !n->ask->bytes(n->ask->of, how->text, &b, &stem)) { *why = rig_words(m, "capture(): %s cannot be read", path); return false; }
        if (!take_read(m, b.p, b.n, how->fps.is ? how->fps.v : 0., &take, &bad) || !talk_took(m, f, c, how, &take, &bad)) { *why = rig_words(m, "%s: %s", path, bad); return false; }
        return true;
    }
    return talk_act(&near, m, f, c, how, why);
}
static size_t arms_of(const size_t (*arms)[3], size_t many, LapArm out[2]) {
    many = many < 2 ? many : 2;
    for (size_t a = 0; a < many; a++) for (int k = 0; k < 3; k++) out[a].c[k] = arms[a][k];
    return many;
}
static void on_thighs(void *of, Mem *m, const Figure *f, Pose rest, Poses p, const size_t (*arms)[3], size_t many, const Floats much[2], bool fell, float fps) {
    LapArm a[2] = {0}; const size_t n = arms_of(arms, many, a);
    lap_on_thighs(m, f, rest, p, a, n, much, fell, fps, ((const Clipping *)of)->n->threads);
}
static void lies_flat(void *of, Mem *m, const Figure *f, Pose rest, Poses p, const size_t (*arms)[3], size_t many, const Floats much[2]) {
    LapArm a[2] = {0}; const size_t n = arms_of(arms, many, a);
    (void)of; lap_flat(m, f, rest, p, a, n, much);
}
static void calm(void *of, Mem *m, Poses p, const size_t (*arms)[3], size_t many, const Floats held[2], float most_) {
    LapArm a[2] = {0}; const size_t n = arms_of(arms, many, a);
    (void)of; lap_calm(m, p, a, n, held, most_);
}
static bool falls(void *of, Mem *m, const Figure *f, Clip *c, const RRagdoll *want, const char **why) {
    const Clipping *k = of; const Clips one = {c, 1, 1};
    return fig_fallen(m, f, c, want, k->n->near, fig_levels(m, one), k->n->threads, why);
}
static bool taken(void *of, Mem *m, const Figure *f, const RActUse *use, const RClipRecipe *r, Clip *out, const char **why) {
    const FigNeeds *n = ((const Clipping *)of)->n;
    JudgeFiles files = {n->near, n->of, n->file};
    return judge_take(&files, m, f, use, r, out, why);
}
static void girth(void *of, Mem *m, const Figure *f, Clip *c) { (void)of; hoop_clear(m, f, c); }
static void armoured(void *of, Mem *m, const Figure *f, Clip *c) { harness_drive(m, f, c, ((const Clipping *)of)->n->threads); }

/// The clips an act needs that come before it.
static void needs(const RAct *a, RTexts *out, Mem *m) {
#define MORE(t) do { Text t_ = (t); if (t_.n) PUSH(m, *out, t_); } while (0)
    switch (a->is) {
        case ACT_USE: if (!a->use.path.is && a->use.clip.is) PUSH(m, *out, a->use.clip.v); break;
        case ACT_LAYER: PUSH(m, *out, a->layer.clip); break;
        case ACT_WALK: if (a->walk->start.is) MORE(a->walk->start.v); if (a->walk->stop.is) MORE(a->walk->stop.v); break;
        case ACT_TURN: MORE(a->turn.stand); break;
        case ACT_GO: MORE(a->go.start); break;
        case ACT_PLAY: MORE(a->play->start); break;
        case ACT_POLISH: if (a->polish->how != POLISH_HOW_CUE) for (size_t i = 0; i < a->polish->names.n; i++) PUSH(m, *out, a->polish->names.p[i]); break;
        case ACT_ROAM: MORE(a->roam->start); MORE(a->roam->stop); break;
        default: break;
    }
#undef MORE
}
static bool staged(Mem *m, const RClipRecipe *r, const FigNeeds *n, Stage *out, RSpan *at, const char **why) {
    *out = (Stage){.floored = true};
    for (size_t i = 0; i < r->acts.n; i++) {
        const RActNoSpan *a = &r->acts.p[i];
        if (a->a.is != ACT_SCENE) continue;
        out->floored = a->a.scene.floor.is;
        out->floor = (float)a->a.scene.floor.v;
        for (size_t k = 0; k < a->a.scene.things.n; k++) {
            const RTextShape *t = &a->a.scene.things.p[k]; Mesh mesh; const char *bad = NULL, *name = fig_word(m, t->a);
            if (!n->shape(n->of, m, &t->b, &mesh, &bad)) { *at = a->b.a; *why = strstr(bad, FIG_LATER) ? bad : rig_words(m, "scene(): %s: %s", name, bad); return false; }
            stage_put(m, out, name, &mesh, false);
        }
    }
    return true;
}
/// Of the clips before it those it names: it is made of them alone, so another one before it changes nothing.
static Clips named(Mem *m, const RClipRecipe *r, Clips done) {
    RTexts of = {0}; Clips o = {0};
    for (size_t i = 0; i < r->acts.n; i++) needs(&r->acts.p[i].a, &of, m);
    for (size_t i = 0; i < done.n; i++) {
        bool is = false;
        for (size_t k = 0; k < of.n && !is; k++) is = !strcmp(fig_word(m, of.p[k]), done.p[i].name);
        if (is) PUSH(m, o, done.p[i]);
    }
    return o;
}
/// Whether an act plays a recorded face out of a file.
static bool taped(const RAct *a) { return a->is == ACT_FACE2 && a->face2->how == FACE_HOW_TAKE; }
/// Kept however soon it was made: a clip is small, and all of them are asked for whenever one is another (that is a quarter of a second).
#define CLIP_SOONER 0.25
/// `body`: what names `f` (`fig_known`), NULL: nothing is kept of it. `whose`: the recipe of it.
static bool clipped(Mem *m, const Figure *f, const RFigureRecipe *whose, const uint8_t *body, const RClipRecipe *r, Clips done, const FigNeeds *n, Clip *out, RSpan *at, const char **why) {
    Clipping k = {n}; Stage stage; size_t which = 0; const StandAsk stand = {&k, stands};
    const MadeHelp help = {.act = {.near = n->near, .threads = n->threads, .stand = stand, .of = &k, .fall = falls, .face = face}, .roam = {n->near, stand, {&k, on_thighs, lies_flat, calm}, n->threads}, .of = &k, .take = taken, .speaks = talk_seconds, .lives = lives, .girth = girth, .harness = armoured};
    *at = r->span;
    if (!staged(m, r, n, &stage, at, why)) return false;
    // One an earlier run made is there. What is taken out of a file is not kept: the file may be another by now.
    const FigShelf *l = body && n->ask ? n->ask->shelf : NULL; uint8_t key[32];
    for (size_t i = 0; l && i < r->acts.n; i++) if (r->acts.p[i].a.is == ACT_USE || taped(&r->acts.p[i].a)) l = NULL;
    const Clips from = named(m, r, done);
    if (l && !fig_clip_known(body, f, r, &stage, &from, key)) l = NULL;
    if (l) {
        Mem own; Bytes there;
        mem_open(&own);
        const bool had = l->had(n->ask->of, &own, whose, "clip", key, &there) && fig_clip_kept(m, &there, f, out);
        mem_close(&own);
        if (had) return true;
    }
    const double begun = l ? l->now() : 0.;
    bool ok = made_clip(m, f, r, &stage, from, &help, out, &which, why);
    // Where it is refused it is told what there was to choose from. (One that then is made is made of what it does not name, and is not kept.)
    if (!ok && from.n < done.n) { l = NULL; which = 0; ok = made_clip(m, f, r, &stage, done, &help, out, &which, why); }
    if (!ok && which < r->acts.n) *at = r->acts.p[which].b.a;
    if (ok) mech_rams(m, f, out);
    if (ok && l) l->keep(n->ask->of, whose, "clip", key, begun - CLIP_SOONER, fig_clip_keep, &(FigClipOf){f, out});
    return ok;
}
/// Those that need no other first, then the rest as soon as what they start from is there; every one knows only those before it.
/// Which of a recipe's clips are asked for, each with those it starts from. One the recipe has not is looked for among all.
static Flags wanted(Mem *m, const RClipRecipes *all, const FigWant *want) {
    Flags on = {0}; Ats todo = {0}; bool every = !want->still && !want->many;
    for (size_t k = 0; !want->still && k < want->many; k++) {
        size_t i = 0;
        while (i < all->n && !recipe_is(all->p[i].name, want->clips[k])) i++;
        if (i == all->n) every = true; else PUSH(m, todo, i);
    }
    SIZED(m, on, all->n);
    FILL(on, every);
    if (every || want->still) return on;
    while (todo.n) {
        const size_t i = todo.p[--todo.n]; RTexts of = {0};
        if (on.p[i]) continue;
        on.p[i] = 1;
        for (size_t a = 0; a < all->p[i].acts.n; a++) needs(&all->p[i].acts.p[a].a, &of, m);
        for (size_t k = 0; k < of.n; k++) for (size_t j = 0; j < i; j++) if (recipe_alike(all->p[j].name, of.p[k])) { PUSH(m, todo, j); break; }
    }
    return on;
}
bool fig_wants_all(const RFigureRecipe *r, const FigWant *want) {
    Mem own; bool all = true;
    if (want->still) return false;
    mem_open(&own);
    const Flags on = wanted(&own, &r->clips, want);
    for (size_t i = 0; i < on.n; i++) all &= on.p[i];
    mem_close(&own);
    return all;
}
static bool clips(Mem *m, const Figure *f, const RFigureRecipe *r, const RClipRecipes *all, Flags on, const FigNeeds *n, Clips *out, RSpan *at, const char **why) {
    Clips made = {0}; Flags is = {0}; size_t left = 0; bool first = true; uint8_t body[32];
    for (size_t i = 0; i < all->n; i++) left += AT(on, i);
    const bool known = left && n->ask && n->ask->shelf && fig_known(f, body);
    SIZED(m, made, all->n);
    SIZED(m, is, all->n);
    FILL(is, 0);
    while (left) {
        Flags now = {0};
        for (size_t i = 0; i < all->n; i++) {
            RTexts of = {0}; bool there = on.p[i] && !is.p[i];
            for (size_t a = 0; a < all->p[i].acts.n; a++) needs(&all->p[i].acts.p[a].a, &of, m);
            if (first && of.n) there = false;
            for (size_t k = 0; k < of.n && !first; k++) for (size_t j = 0; j < i; j++) if (recipe_alike(all->p[j].name, of.p[k])) { there &= is.p[j]; break; }
            PUSH(m, now, there);
        }
        Clips before = {0}; Ats from = {0};
        for (size_t i = 0; i < all->n; i++) { PUSH(m, from, before.n); if (is.p[i]) PUSH(m, before, made.p[i]); }
        for (size_t i = 0; i < all->n; i++) {
            if (!now.p[i]) continue;
            // The very list, as far as those that come before it.
            Clips done = {before.p, first ? 0 : from.p[i], first ? 0 : from.p[i]};
            if (!clipped(m, f, r, known ? body : NULL, &all->p[i], done, n, &made.p[i], at, why)) return false;
            left--;
        }
        for (size_t i = 0; i < all->n; i++) is.p[i] |= now.p[i];
        first = false;
    }
    for (size_t i = 0; i < all->n; i++) if (on.p[i]) PUSH(m, *out, made.p[i]);
    return true;
}
/// Whether the moves of clips with a length of their own fit in it, tried on the body alone: known before all it wears is made.
static bool soon(Mem *m, const RFigureRecipe *r, const FigNeeds *n, RSpan *at, const char **why) {
    RFigureRecipe bare; Ats some; Figure f; RSpan where; const char *bad; bool ok = true; Mem own;
    if (!judge_bare(m, r, &bare, &some)) return true;
    mem_open(&own);
    if (fig_body_once(&own, &bare, n, &f, &where, &bad)) for (size_t i = 0; ok && i < some.n; i++) {
        Clip c;
        if (clipped(&own, &f, r, NULL, &AT(r->clips, some.p[i]), (Clips){0}, n, &c, &where, &bad) || !judge_soon(bad)) continue;
        *at = where; *why = rig_words(m, "%s", bad); ok = false;
    }
    mem_close(&own);
    return ok;
}
const LevelAsk *fig_levels(Mem *m, Clips clips) {
    size_t cap = 0, room = 0; Height *h = mem_grow(m, NULL, &cap, clips.n + 1, sizeof *h); LevelAsk *o = mem_grow(m, NULL, &room, clips.n + 1, sizeof *o);
    for (size_t i = 0; i < clips.n; i++) { h[i] = ground_height(m, &clips.p[i].roam, clips.p[i].stage); o[i] = (LevelAsk){&h[i], ground_flatten}; }
    return o;
}
#define OWN(m, l) do { typeof(l) o_ = {0}; for (size_t i_ = 0; i_ < (l).n; i_++) PUSH(m, o_, (l).p[i_]); (l) = o_; } while (0)
void fig_owned(Mem *m, Figure *f) {
    OWN(m, f->joints);
    OWN(m, f->chains);
    OWN(m, f->clips);
    for (size_t c = 0; c < f->clips.n; c++) { OWN(m, f->clips.p[c].frames); for (size_t i = 0; i < f->clips.p[c].frames.n; i++) OWN(m, f->clips.p[c].frames.p[i]); }
}
/// The body as it is before anything is made of what it is of.
/// What of a figure would only ever come through in these clips, as cloth swung in them.
static Ids through(Mem *to, const Figure *f, const Swings *s, Clips clips, unsigned threads) {
    Mem own, *m = &own; Figure x = *f; Clips with = {0};
    mem_open(&own);
    for (size_t i = 0; i < clips.n && i < s->clips.n; i++) {
        Clip c = clips.p[i]; Poses frames = {0};
        for (size_t t = 0; t < c.frames.n && t < s->clips.p[i].n; t++) { Pose p = {0}; const Pose *a = &c.frames.p[t], *b = &s->clips.p[i].p[t]; for (size_t j = 0; j < a->n; j++) PUSH(m, p, a->p[j]); for (size_t j = 0; j < b->n; j++) PUSH(m, p, b->p[j]); PUSH(m, frames, p); }
        c.frames = frames;
        PUSH(m, with, c);
    }
    x.clips = (Clips){0};
    fig_owned(m, &x);
    x.skin = COPY_OF(m, f->skin);
    swing_onto(m, s, &x, threads);
    const Ids o = poke_buried(m, &x, with.p, with.n, threads);
    MEM_KEEP(to, &own, MEM_ROOT(o));
    return o;
}
static bool swung(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, Figure *lods, size_t many, FollowSims *sims, RSpan *at, const char **why) {
    Swings s; IdsList gone = {0}; const Figure bare = {.mesh = f->mesh, .skin = f->skin, .joints = f->joints};
    *at = r->span;
    if ((*why = swing_all(m, &bare, f->sways, f->clips, fig_levels(m, f->clips), r->draft == DRAFT_IS, n->threads, n->hoard, &s))) return false;
    *sims = s.sims;
    for (size_t i = 0; i <= many; i++) { const Ids x = through(m, i ? &lods[i - 1] : f, &s, f->clips, n->threads); PUSH(m, gone, x); }
    for (size_t i = 0; i <= many; i++) {
        Figure *x = i ? &lods[i - 1] : f; Flags keep = {0}; Clips own = {0};
        fig_owned(m, x);
        x->skin = COPY_OF(m, x->skin);
        for (size_t c = 0; c < x->clips.n; c++) { Clip k = x->clips.p[c]; Poses frames = {0}; for (size_t t = 0; t < k.frames.n; t++) { Pose p = COPY_OF(m, k.frames.p[t]); PUSH(m, frames, p); } k.frames = frames; PUSH(m, own, k); }
        x->clips = own;
        swing_onto(m, &s, x, n->threads);
        if (!gone.p[i].n) continue;
        SIZED(m, keep, faces_of(&x->mesh));
        FILL(keep, 1);
        for (size_t t = 0; t < gone.p[i].n; t++) AT(keep, gone.p[i].p[t]) = 0;
        *x = fig_with(m, x, keep);
    }
    return true;
}
/// What hangs from its belt swings outside of all that, however the cloth flies.
static void pends(Mem *m, Figure *f, unsigned threads) {
    PendOfs of = {0};
    for (size_t i = 0; i < f->hung.n; i++) { const struct Hung *h = &f->hung.p[i]; if (h->over && h->leaves.n) PUSH(m, of, ((PendOf){h->leaves.p[0].joint, h->base, h->leaves.p[0].axis, h->leaves.p[0].inner})); }
    if (!of.n || !f->clips.n) return;
    const PendSwung s = pend_swung(m, f, of, threads);
    pend_onto(&s, f->clips);
}
/// What was hung on it and not put on: whether an arm comes through it, by all its clips.
static void crossed(Mem *m, const RFigureRecipe *r, Figure *f, unsigned threads) {
    LIST(CrossHung, Hangs_); Hangs_ all = {0}; const size_t first = f->parts.n > r->parts.n ? f->parts.n - r->parts.n : 0;
    for (size_t i = 0; i < r->parts.n; i++) { const RHang *h = fig_cloth_hung(&r->parts.p[i].part.shape); if (h) PUSH(m, all, ((CrossHung){first + i, h})); }
    if (!all.n || !faces_of(&f->mesh)) return;
    ClothSaid said;
    if (cross_hung(m, f, all.p, all.n, &said, threads)) PUSH(m, f->cloth, ((struct FallSaid){said}));
}

// ---- what its clothes were given, for a draft
static void key_with(const RFigureRecipe *r, const Bytes *more, uint8_t key[32]) {
    const uint8_t light = r->texture ? 1 + r->texture->light : 0; blake3_hasher h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, &light, 1);
    if (more) blake3_hasher_update(&h, more->p, more->n);
    blake3_hasher_finalize(&h, key, 32);
}
void fig_mends_key(const RFigureRecipe *r, uint8_t key[32]) { key_with(r, NULL, key); }
void fig_size_key(const RFigureRecipe *r, uint8_t key[32]) {
    Mem own; RTexture t = *r->texture; blake3_hasher h;
    mem_open(&own);
    t.mats = (typeof(t.mats)){0};
    t.over = (typeof(t.over)){0};
    t.sets = COPY_OF(&own, t.sets);
    for (size_t i = 0; i < t.sets.n; i++) t.sets.p[i].size = 0;
    const Text said = recipe_texture_text(&own, &t);
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, said.p, said.n);
    blake3_hasher_finalize(&h, key, 32);
    mem_close(&own);
}
/// In these clips, and with this hanging on it.
static void mended_key(const RFigureRecipe *r, Flags on, uint8_t key[32]) {
    Mem own; Bytes b = {0};
    mem_open(&own);
    recipe_say_whole(&own, &b, recipe_way_RClipRecipes(), &r->clips);
    recipe_say_whole(&own, &b, recipe_way_RHungs(), &r->hung);
    bytes_put(&own, &b, on.p, on.n);
    key_with(r, &b, key);
    mem_close(&own);
}
static void laid_of(Mem *m, const Figure *lods, size_t many, uint8_t key[32]) {
    blake3_hasher h; (void)m;
    memset(key, 0, 32);
    if (!many) return;
    blake3_hasher_init(&h);
    for (size_t i = 0; i < many; i++) {
        const Mesh *x = &lods[i].mesh; const uint64_t n = x->at.n;
        blake3_hasher_update(&h, &n, sizeof n);
        blake3_hasher_update(&h, x->at.p, x->at.n * sizeof *x->at.p);
        blake3_hasher_update(&h, x->corners.p, x->corners.n * sizeof *x->corners.p);
    }
    blake3_hasher_finalize(&h, key, 32);
}
static bool mended_fill(Mem *m, Bytes *to, const void *of) { fig_mended_keep(m, to, of); return true; }
static bool mark_fill(Mem *m, Bytes *to, const void *of) { bytes_put(m, to, of, 32); return true; }
/// Whatever it took: the Rust has it in memory where it took less than is written down.
static void mended_keep(const RFigureRecipe *r, const FigNeeds *n, Flags on, const Mended *d, const FigMade *made) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; Mem own; FigMended is = {.is = *d}; uint8_t key[32], any[32], mark[32]; Bytes was;
    if (!l || !d->gone.n) return;
    mem_open(&own);
    laid_of(&own, made->lods, made->many, is.laid);
    mended_key(r, on, key);
    fig_mends_key(r, any);
    l->keep(n->ask->of, r, "mended", key, -HUGE_VAL, mended_fill, &is);
    l->keep(n->ask->of, r, "mends", any, -HUGE_VAL, mended_fill, &is);
    blake3_hasher h;
    blake3_hasher_init(&h);
    if (l->had(n->ask->of, &own, r, "mark", any, &was)) blake3_hasher_update(&h, was.p, was.n);
    blake3_hasher_update(&h, key, 32);
    blake3_hasher_finalize(&h, mark, 32);
    l->keep(n->ask->of, r, "mark", any, -HUGE_VAL, mark_fill, mark);
    mem_close(&own);
}
/// What the last whole one of this body needed serves a quick look, by whatever clips that was found; none where it was never whole.
static void mended_before(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Flags on, Figure *f, FigMade *made) {
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; FigMended is; uint8_t key[32], laid[32]; Bytes there;
    if (!l) return;
    mended_key(r, on, key);
    bool ok = l->had(n->ask->of, m, r, "mended", key, &there) && fig_mended_kept(m, there.p, there.n, f->mesh.at.n, &is);
    if (!ok) { fig_mends_key(r, key); ok = l->had(n->ask->of, m, r, "mends", key, &there) && fig_mended_kept(m, there.p, there.n, f->mesh.at.n, &is); }
    if (!ok) return;
    laid_of(m, made->lods, made->many, laid);
    if (memcmp(laid, is.laid, sizeof laid)) { FlexWith by = {.threads = n->threads, .hoard = n->hoard}; const MendAsk ask = flex_ask(&by); is.is = mend_for(m, &is.is, f, made->lods, made->many, &ask); }
    // Of ones that lay there as they are: a shape that moves a point this one has not is of no body, and is as if nothing had lain there.
    else for (size_t i = 0; i < is.is.lods.n && i < made->many; i++) for (size_t k = 0; k < is.is.lods.p[i].n; k++) for (size_t j = 0; j < is.is.lods.p[i].p[k].moves.n; j++) if (is.is.lods.p[i].p[k].moves.p[j].v >= made->lods[i].mesh.at.n) return;
    mend_onto(m, &is.is, f, made->lods, made->many);
}
/// on= names the materials a mark lies on: one that the figure has not takes the mark with it, and nothing of it is seen.
static void none_of(Mem *m, Figure *f, const char *call, const RTexts *on) {
    const char *has = "";
    for (size_t k = 0; k < f->mats.n; k++) has = rig_words(m, "%s%s%s", has, k ? ", " : "", f->mats.p[k]);
    for (size_t i = 0; i < on->n; i++) {
        const char *is = fig_word(m, AT(*on, i));
        size_t k = 0;
        while (k < f->mats.n && strcmp(f->mats.p[k], is)) k++;
        if (k == f->mats.n) PUSH(m, f->notes, rig_words(m, "%s(on=\"%s\") lies on nothing: its materials are %s", call, is, has));
    }
}

/// All of it in `m`, which is this figure's alone: after each step what nothing holds any more is let go. `again`: all clips are wanted after all.
static bool made_in(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const FigWant *want, FigMade *out, bool *again, RSpan *at, const char **why) {
    RFigureRecipe whole = *r;                                    // before anything was taken from it
    whole.opens = (ROpenSteps){0};
    const bool still = want->still; Figure f = {0}; size_t shares = r->done ? r->done->lods.n : 0, cap = 0; Clips made = {0}, all = {0}; Flags on = {0}; FollowSims sims = {0}; struct FigHair *hair = NULL;
    // Everything here that points anywhere and is used after a step: one more of these variables is one more root.
#define STEP_DONE() MEM_SIFT(m, MEM_ROOT(f), MEM_ROOT(made), MEM_ROOT(all), MEM_ROOT(on), MEM_ROOT(sims), MEM_ROOT(hair), MEM_ROOT(*out))
    *out = (FigMade){0};
    if (r->folk && n->ask && n->ask->folk) { *at = r->span; if (!n->ask->folk(n->ask->of, m, r, &f, &out->lods, &shares, &out->maps, why)) return false; }
    else if (!soon(m, r, n, at, why) || !fig_body_once(m, &whole, n, &f, at, why)) return false;
    STEP_DONE();
    if (r->texture && !fig_painted(m, &whole, n, &f, &out->maps, &out->px, at, why)) return false;
    STEP_DONE();
    if (r->opens.n) { if (!open_steps(m, r, n, &f, &out->maps, at, why)) return false; STEP_DONE(); }
    out->many = shares;
    if (!r->folk) out->lods = mem_grow(m, NULL, &cap, shares + 1, sizeof *out->lods);
    *at = r->texture ? r->texture->span : r->span;
    for (size_t i = 0; i < shares && !r->folk; i++) {
        size_t tris = place((double)faces_of(&f.mesh) * r->done->lods.p[i]);
        if (!fig_fewer_once(m, n, &f, f.clips, tris > 4 ? tris : 4, &out->lods[i], why)) return false;
        out->lods[i].clips = (Clips){0};
        { const bool own_ = mesh_layer(&f.mesh, "named") != NULL; const Words *names = own_ ? &f.named : &f.mats; const char *lost = fig_lost(m, &f.mesh, &out->lods[i].mesh, names->p, names->n, i + 1, n->threads); if (lost) PUSH(m, f.notes, lost); }
        if (r->texture) { out->lods[i].mesh = fig_lent(m, &out->lods[i].mesh); fig_untinted(m, &out->lods[i].mesh); }
        STEP_DONE();
    }
    if (!r->texture && (r->hides.n || r->stains.n || r->inks.n)) PUSH(m, f.notes, "skin(), stain() and ink() are painted by texture(), and it has none: nothing of them is there");
    if (r->texture) {
        for (size_t i = 0; i < r->hides.n; i++) none_of(m, &f, "skin", &AT(r->hides, i).on);
        for (size_t i = 0; i < r->stains.n; i++) none_of(m, &f, "stain", &AT(r->stains, i).on);
        for (size_t i = 0; i < r->inks.n; i++) none_of(m, &f, "ink", &AT(r->inks, i).on);
    }
    // In its shoes it stands higher: only now, for all that was fitted was so barefoot.
    if (f.lift != 0.f) { fig_raised(m, &f); for (size_t i = 0; i < shares; i++) fig_raised(m, &out->lods[i]); }
    // Where cloth swings, how it does in one is worked out with all the others.
    if ((r->draft != DRAFT_IS && f.sways.n) || f.clips.n) out->alike |= FIG_ANY_CLIP;
    on = wanted(m, &r->clips, want);
    if (want->many && !still && out->alike & FIG_ANY_CLIP) FILL(on, 1);
    if (!clips(m, &f, r, &r->clips, on, n, &made, at, why)) return false;
    for (size_t i = 0; i < made.n; i++) open_echo(m, &f, &made.p[i]);
    STEP_DONE();
    f.blend = (Blends){0};
    for (size_t i = 0; i < r->blend.n; i++) {
        Blend b = {fig_word(m, r->blend.p[i].a), {0}};
        for (size_t k = 0; k < r->blend.p[i].b.n; k++) { const RBlendSample *s = &r->blend.p[i].b.p[k]; PUSH(m, b.of, ((Sample){fig_word(m, s->clip), s->speed, s->direction})); }
        PUSH(m, f.blend, b);
    }
    f.sets = (MoveSets){0};
    for (size_t i = 0; i < r->sets.n; i++) {
        const RMoveSet *q = &r->sets.p[i];
        MoveSet b = {fig_word(m, q->name), fig_word(m, q->kind), q->first, {0}};
        for (size_t k = 0; k < q->moves.n; k++) { const RMove *x = &q->moves.p[k]; PUSH(m, b.of, ((SetMove){fig_word(m, x->clip), fig_word(m, x->group), fig_word(m, x->from), fig_word(m, x->to), x->speed, x->direction, x->aim.is, x->aim.v})); }
        PUSH(m, f.sets, b);
    }
    for (size_t i = 0; i < f.clips.n; i++) PUSH(m, all, f.clips.p[i]);
    for (size_t i = 0; i < made.n; i++) {
        // One named as the body's own takes its place.
        size_t k = 0;
        for (size_t j = 0; j < all.n; j++) if (strcmp(all.p[j].name, made.p[i].name)) all.p[k++] = all.p[j];
        all.n = k;
        PUSH(m, all, made.p[i]);
    }
    f.clips = all;
    if (!all.n) out->alike |= FIG_STILL;
    // Of one that stands, not the body's own either.
    if (still) { for (size_t i = 0; i < f.clips.n; i++) PUSH(m, out->unmade, f.clips.p[i].name); f.clips = (Clips){0}; }
    const size_t own = out->unmade.n;
    for (size_t i = 0; i < r->clips.n; i++) {
        const char *is = fig_word(m, r->clips.p[i].name); bool had = on.p[i];
        for (size_t k = 0; k < own; k++) had |= !strcmp(out->unmade.p[k], is);
        if (!had) PUSH(m, out->unmade, is);
    }
    const bool none = still && out->unmade.n;
    if (f.sways.n && !none && !swung(m, r, n, &f, out->lods, shares, &sims, at, why)) return false;
    STEP_DONE();
    // Hands on a lap lie on the coat as it fell, not as it would hang.
    if (!none && lap_lies(&f)) { const LapLaids laid = lap_swung(m, &f, n->threads); lap_onto(&laid, &f); }
    pends(m, &f, n->threads);
    if (r->hung.n) {
        if (!fig_hung(m, r, n, &f, out, at, why)) return false;
    }
    // Clothes in deep poses, by all that the clips made of them. What comes through in some pose is not mended for a quick look: it takes as long
    // as all else of it.
    // One of a crowd was tried on as it was made (folk/tried.c).
    if (r->draft == DRAFT_NO && !r->folk) {
        FlexWith by = {.sims = sims, .threads = n->threads, .hoard = n->hoard}; const MendAsk ask = flex_ask(&by); const Mended d = mend_of(m, &f, out->lods, shares, &ask);
        mended_keep(r, n, on, &d, out);
        mend_onto(m, &d, &f, out->lods, shares);
    } else if (r->draft == DRAFT_MAY) mended_before(m, r, n, on, &f, out);
    STEP_DONE();
    if (!none) crossed(m, r, &f, n->threads);
    // Hair last of all: it grows on what is there, and nothing there asks after it. No more triangles than were asked for, its strips counted.
    size_t strips = 0;
    if (fig_hairy(r) && !fig_hair(m, r, n, &f, out->lods, shares, &hair, &strips, at, why)) return false;
    // So is hair, and whether it swings is known now that it has grown.
    if (f.clips.n && r->draft != DRAFT_IS) for (size_t i = 0; i < f.grooms.n; i++) if (groom_swings(f.grooms.p[i])) { out->alike |= FIG_ANY_CLIP; if (out->unmade.n) { *again = true; return true; } }
    STEP_DONE();
    if (r->done && r->done->tris.is) {
        size_t many = r->done->tris.v > strips + 100 ? r->done->tris.v - strips : 100;
        *at = r->span;
        if (faces_of(&f.mesh) > many) {
            Figure low; Clips by = f.clips;
            if (!fig_fewer_once(m, n, &f, by, many > 4 ? many : 4, &low, why)) return false;
            f = low;
            for (size_t i = 0; i < shares; i++) { size_t tris = place((double)many * r->done->lods.p[i]); if (!fig_fewer_once(m, n, &out->lods[i], by, tris > 4 ? tris : 4, &low, why)) return false; out->lods[i] = low; }
        }
    }
    if (hair) fig_hair_onto(m, hair, &f, out->lods, shares, &out->maps);
    out->figure = f;
    out->worn = stuff_worn(m, r->name, r->texture, &r->stuffs);
    for (size_t i = 0; i < out->worn.n; i++) { RStuff *s = &out->worn.p[i]; if (s->two_sided.is && s->two_sided.v && lining_all(&f, fig_word(m, s->name))) s->two_sided.v = false; }
    return true;
#undef STEP_DONE
}
bool fig_made(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const FigWant *want, FigMade *out, RSpan *at, const char **why) {
    Mem own; bool again = false; FigNeeds with = *n; Hoard hoard; const FigShelf *l = n->ask && r->draft != DRAFT_IS ? n->ask->shelf : NULL;
    mem_open(&own);
    // Its small pieces lie under its name alone: each is known by what it was made from, whatever the figure was then.
    if (l) {
        Mem read; Bytes was = {0};
        mem_open(&read);
        if (!l->had_named(n->ask->of, &read, "hoard", r->name, &was)) was = (Bytes){0};
        hoard_open(&hoard, was);
        mem_close(&read);
        with.hoard = &hoard;
    }
    const bool ok = made_in(&own, r, &with, want, out, &again, at, why);
    if (l) {
        if (hoard_grew(&hoard)) l->keep_named(n->ask->of, "hoard", r->name, hoard_fill, &hoard);
        hoard_close(&hoard);
    }
    if (again) { mem_close(&own); return fig_made(m, r, n, &(FigWant){0}, out, at, why); }
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}

// ---- its files
void fig_stuff(Mem *m, const RStuff *s, const StuffHelp *help, Json *is) {
    Doc *d = stuff_doc(m, is); JsonOut o = json_out(m, false); JsonWrong w;
    stuff_onto(m, s, help, d);
    stuff_doc_put(&o, d);
    if (!json_read(m, o.to.p, o.to.n, is, &w)) give_up("what was written cannot be read");
}
static void looked(Mem *m, Figure *f, const RStuffs *worn, const StuffHelp *help) {
    Jsons all = {0};
    if (!worn->n) return;
    for (size_t i = 0; i < f->mats.n; i++) {
        Json is = f->look.materials.n == f->mats.n ? f->look.materials.p[i] : fig_plain(m, f->mats.p[i]); const RStuff *s = NULL;
        for (size_t k = 0; k < worn->n && !s; k++) if (recipe_is(worn->p[k].name, f->mats.p[i])) s = &worn->p[k];
        if (s) fig_stuff(m, s, help, &is);
        PUSH(m, all, is);
    }
    f->look.materials = all;
}
typedef struct { Text path; Figure f; } Read;
LIST(Read, Reads);
typedef struct { const FigAsk *ask; Reads read; uint8_t sum[32]; } Asking;
static const struct HeadLore *lore(void *of) { const FigAsk *a = ((Asking *)of)->ask; return a->lore(a->of); }
static bool part(void *of, Mem *m, const RPart *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner, Mesh *out, const char **why) { const FigAsk *a = ((Asking *)of)->ask; return a->part(a->of, m, p, asset, index, slot, inner, out, why); }
static bool shape(void *of, Mem *m, const RShape *s, Mesh *out, const char **why) { const FigAsk *a = ((Asking *)of)->ask; return a->shape(a->of, m, s, out, why); }
static const Figure *file(void *of, Text path) { const Reads *l = &((Asking *)of)->read; for (size_t i = 0; i < l->n; i++) if (recipe_alike(l->p[i].path, path)) return &l->p[i].f; return NULL; }
static bool read_in(Mem *m, Asking *a, Text path, const char **why) {
    Read r = {path, {0}}; Bytes b = {0}; const char *stem = NULL, *bad = NULL;
    if (file(a, path) || !a->ask->bytes || !a->ask->bytes(a->ask->of, path, &b, &stem)) return true;
    if (!fig_read(m, b.p, b.n, stem, a->ask->threads, &r.f, &bad)) { *why = rig_words(m, "%s: %s", fig_word(m, path), bad); return false; }
    blake3_hasher h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, a->sum, 32);
    blake3_hasher_update(&h, b.p, b.n);
    blake3_hasher_finalize(&h, a->sum, 32);
    PUSH(m, a->read, r);
    return true;
}
/// `a` and what is asked by it, with the bodies that the figure is made on read.
static bool asking(Mem *m, Asking *a, const RFigureRecipe *r, const FigAsk *ask, FigNeeds *out, const char **why) {
    *a = (Asking){.ask = ask};
    *out = (FigNeeds){.of = a, .ask = ask, .cloths = ask->cloths, .threads = ask->threads, .near = ask->run ? call_near(ask->run) : (NearAsk){0}, .lore = lore, .part = part, .shape = shape, .file = file, .hollows = ask->hollows, .paint = ask->paint, .shop = ask->shop, .stuffs = ask->stuffs};
    return (!r->base || read_in(m, a, r->base->path, why)) && (!r->weights.is || read_in(m, a, r->weights.v, why));
}
bool fig_needs(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigNeeds *out, const char **why) {
    size_t cap = 0; Asking *a = mem_grow(m, NULL, &cap, 1, sizeof *a);
    return asking(m, a, r, ask, out, why);
}
bool fig_body_alone(Mem *m, const RFigureRecipe *r, const FigAsk *ask, Figure *out, const char **why) { FigNeeds n; RSpan at; return fig_needs(m, r, ask, &n, why) && fig_body_once(m, r, &n, out, &at, why); }
/// A material's name without what says what it is of (paint/sheet.h, `sheet_bare`).
static const char *bare_of(const char *name) { static const char *const OF[] = {"SM_", "SK_", "S_", "M_"}; for (size_t i = 0; i < 4; i++) if (!strncmp(name, OF[i], strlen(OF[i]))) return name + strlen(OF[i]); return name; }
/// All that is asked for of a figure, made.
static bool all_of(Mem *m, const RFigureRecipe *r, const FigAsk *ask, const FigWant *want, FigMade *made, RSpan *at, const char **why) {
    size_t cap = 0; Asking *a = mem_grow(m, NULL, &cap, 1, sizeof *a); FigNeeds n;
    *at = r->base ? r->base->span : r->span;
    if (!asking(m, a, r, ask, &n, why)) return false;
    for (size_t i = 0; i < r->clips.n; i++) for (size_t k = 0; k < r->clips.p[i].acts.n; k++) {
        const RAct *x = &r->clips.p[i].acts.p[k].a;
        *at = r->clips.p[i].acts.p[k].b.a;
        if (x->is == ACT_USE && x->use.path.is && !read_in(m, a, x->use.path.v, why)) return false;
        // What a recording holds is part of what the figure is made of.
        Bytes b = {0}; const char *stem = NULL;
        if (taped(x) && ask->bytes && ask->bytes(ask->of, x->face2->text, &b, &stem)) { blake3_hasher h; blake3_hasher_init(&h); blake3_hasher_update(&h, a->sum, 32); blake3_hasher_update(&h, b.p, b.n); blake3_hasher_finalize(&h, a->sum, 32); }
    }
    // All its body is made from but the lines it stands on: no two bodies one tool paints may have marks of one key. JSON leaves out what is no part of a
    // body, its clips and hair and what is painted on it: marks say that themselves (skin.c). What its materials are and look like is left out here:
    // with it every mark was another's as soon as a colour was, and the whole skin was painted anew for another colour of hair.
    Mem said;
    mem_open(&said);
    blake3_hasher h; JsonOut o = json_out(&said, false); RFigureRecipe is = *r; uint8_t files[32] = {0};
    is.parts = COPY_OF(m, r->parts);
    for (size_t i = 0; i < is.parts.n; i++) is.parts.p[i].part.span = (RSpan){0};
    is.stuffs = (typeof(is.stuffs)){0};
    if (r->texture) { RTexture *t = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *t); *t = *r->texture; t->high = COPY_OF(m, t->high); for (size_t i = 0; i < t->high.n; i++) t->high.p[i].span = (RSpan){0}; t->mats = (typeof(t->mats)){0}; t->over = (typeof(t->over)){0}; is.texture = t; }
    recipe_json(&o, recipe_way_RFigureRecipe(), &is);
    if (ask->files) ask->files(ask->of, files);
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, a->sum, 32);
    blake3_hasher_update(&h, files, 32);
    blake3_hasher_update(&h, o.to.p, o.to.n);
    blake3_hasher_finalize(&h, n.key, 32);
    mem_close(&said);
    StandKept kept; bool ok = true;
    flesh_stand_open(&kept);
    n.kept = &kept;
    if (r->sim || r->stage) {
        *made = (FigMade){.worn = r->stuffs, .alike = FIG_ANY_CLIP | FIG_STILL};        // all of it, whatever is asked for
        ok = fig_let_go(m, r, &n, &made->figure, &made->maps, at, why);
    } else ok = fig_made(m, r, &n, want, made, at, why);
    mem_close(&kept.mem);
    return ok && (!r->look || guise_body(m, r, ask, made, why));
}
struct Figure *fig_room(Mem *m) { size_t cap = 0; return mem_grow(m, NULL, &cap, 1, sizeof(Figure)); }
bool fig_complete(Mem *m, const RFigureRecipe *r, const FigAsk *ask, const FigWant *want, FigAll *out, FigNotes *unmade, RSpan *at, const char **why) {
    FigMade made; size_t cap = 0; Figure *is;
    if (!all_of(m, r, ask, want, &made, at, why)) return false;
    is = mem_grow(m, NULL, &cap, 1, sizeof *is);
    *is = made.figure;
    looked(m, is, &made.worn, ask->stuffs);
    for (size_t i = 0; i < made.many; i++) looked(m, &made.lods[i], &made.worn, ask->stuffs);
    out->is = is; out->lods = made.lods; out->many = made.many; out->maps = made.maps; out->lent = made.lent; out->worn = made.worn; out->alike = made.alike; out->px = made.px;
    for (size_t i = 0; unmade && i < made.unmade.n; i++) PUSH(m, *unmade, made.unmade.p[i]);
    return true;
}
void fig_put(Figure *out, const FigAll *all) { *out = *all->is; }
const Figure *fig_far(const FigAll *all, size_t lod) { return &all->lods[lod]; }
Bytes fig_all_glb(Mem *m, const FigAll *all) { return fig_write(m, all->is, &all->maps, true); }
bool fig_files(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigFiles *out, FigNotes *notes, RSpan *at, const char **why) {
    const FigMaps none = {0}; const FigWant want = {0}; FigMade made; const char *name = fig_word(m, r->name);
    if (!all_of(m, r, ask, &want, &made, at, why)) return false;
    for (size_t i = 0; i <= made.many; i++) {
        Figure *f = i ? &made.lods[i - 1] : &made.figure; const FigMaps *own = !i ? &made.maps : made.lent ? &made.lent[i - 1] : &none;
        looked(m, f, &made.worn, ask->stuffs);
        PUSH(m, *out, ((FigFile){i ? rig_words(m, "%s_LOD%zu.glb", name, i) : rig_words(m, "%s.glb", name), fig_write(m, f, own, true)}));
    }
    // Pictures beside it go by the name of their material; a lamp hung on a body has those of the lamp by itself.
    for (size_t i = 0; i < made.maps.n; i++) for (size_t k = 0; k < made.maps.p[i].beside.n; k++) {
        const FigMap *x = &made.maps.p[i]; const char *bare = bare_of(x->material);
        PUSH(m, *out, ((FigFile){rig_words(m, "T_%s_%s", bare, x->beside.p[k].end), x->beside.p[k].b}));
    }
    for (size_t i = 0; i < made.figure.notes.n; i++) PUSH(m, *notes, made.figure.notes.p[i]);
    return true;
}
bool fig_mesh_in(Mem *m, const uint8_t *p, size_t n, const char *name, Mesh *out, FigNotes *mats, const char **why) {
    Figure f;
    if (!fig_read(m, p, n, name, 1, &f, why)) return false;
    *out = f.mesh;
    for (size_t i = 0; i < f.mats.n; i++) PUSH(m, *mats, f.mats.p[i]);
    return true;
}
bool fig_clips_alone(const uint8_t *p, size_t n) {
    Mem own;
    mem_open(&own);
    Figure f;
    const char *why;
    const bool o = fig_glb(&own, p, n, "clips", 1, &f, &why) && f.clips.n && !f.mesh.at.n;
    mem_close(&own);
    return o;
}
