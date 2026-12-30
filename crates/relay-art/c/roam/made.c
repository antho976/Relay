#include <float.h>
#include "keys/keys.h"
#include "roam/roam.h"
#include "serpent/serpent.h"

// A clip as its recipe tells it, act by act: those that make one, those that go on from it, and what is done to all of it at the end.

/// What a clip goes over and holds where it is played for so many seconds: again and again (`round`), or once and held at its end.
typedef struct { float long_, seconds, by; bool round; } Round;
static bool in_round(const void *of, const float a[2], float out[2]) {
    const Round *r = of;
    const float from = a[0] + r->by * r->long_, to = a[1] + r->by * r->long_;
    if (!(from < r->seconds)) return false;
    out[0] = from;
    out[1] = to >= r->long_ && !r->round ? r->seconds : leastf(to, r->seconds);
    return true;
}
static Roamed rounds(Mem *m, const Clip *c, float seconds, bool round) {
    Round r = {clip_length(c), seconds, 0.f, round};
    const size_t n = round ? place((double)mostf(ceilf(seconds / r.long_ - 1e-3f), 1.f)) : 1;
    Roamed out = roamed_timed(m, &c->roam, (WhenAsk){&r, in_round});
    for (size_t k = 1; k < n; k++) {
        r.by = (float)k;
        Roamed more = roamed_timed(m, &c->roam, (WhenAsk){&r, in_round});
        for (size_t i = 0; i < more.borne.n; i++) PUSH(m, out.borne, more.borne.p[i]);
        for (size_t i = 0; i < more.grips.n; i++) PUSH(m, out.grips, more.grips.p[i]);
    }
    for (int k = 0; k < 3; k++) out.goes.c[k] = c->roam.goes.c[k] * (round ? seconds / r.long_ : leastf(seconds / r.long_, 1.f));
    return out;
}
static Clip still(Mem *m, const Figure *f, const RClipRecipe *r, double seconds) {
    size_t n = place(round(seconds * r->fps));
    n = (n > 1 ? n : 1) + 1;
    Clip c = {.name = member_text(m, r->name), .fps = (float)r->fps, .looped = r->looped, .frames = member_still(m, f, n)};
    if (f->morphs.n) for (size_t i = 0; i < n; i++) { Floats none = {0}; SIZED(m, none, f->morphs.n); for (size_t k = 0; k < none.n; k++) none.p[k] = 0.f; PUSH(m, c.morphs, none); }
    return c;
}
/// Whether it is of a million frames at most, and as short as clip() may be told to be: the Rust asks for all the memory there is.
static bool fits(const RClipRecipe *r, double seconds, const char **why) {
    if (!(seconds * r->fps <= 1048576.)) { *why = "a clip of over a million frames"; return false; }
    if (!(seconds <= 601.)) { *why = "it would take over 600 seconds, the most a clip lasts: go faster, or less far"; return false; }
    return true;
}
/// One of a single frame, for a move that says itself how long it is.
static Clip begun(Mem *m, const Figure *f, const RClipRecipe *r) { Clip c = still(m, f, r, 1. / r->fps); c.frames = member_still(m, f, 1); return c; }
static bool before_all(RActNoSpans acts, size_t nth) {                      // whether nothing before it moves the body
    for (size_t i = 0; i < nth; i++) if (acts.p[i].a.is != ACT_SCENE && acts.p[i].a.is != ACT_EXPECT) return false;
    return true;
}
static bool used(Mem *m, const Figure *f, const RActUse *use, const RClipRecipe *r, Clips done, const MadeHelp *help, Clip *out, const char **why) {
    if (use->path.is) {
        if (!help->take) { *why = rig_words(m, "%s was not read", member_text(m, use->path.v)); return false; }
        return help->take(help->of, m, f, use, r, out, why);
    }
    if (!use->clip.is) { *why = "use() needs a file or a clip"; return false; }
    const Clip *c;
    if (!act_earlier(m, f, done, member_text(m, use->clip.v), help->act.near, &c, why)) return false;
    *out = *c;
    if (c->looped && !r->looped && c->frames.n > 2) out->before = c->frames.p[c->frames.n - 2];
    return true;
}
/// The clip so far: what stands round it goes from act to act beside it, as acts that are no moves leave it alone.
typedef struct { Mem *m; const Figure *f; const RClipRecipe *r; const MadeHelp *help; Clips done; Clip c; bool is; Stage stage; } Making;
static bool named(Making *k, Text name, Pose *out, const char **why) {
    RWalk w = act_on_the_spot(90.);
    return act_stood(k->m, k->f, &w, member_text(k->m, name), k->done, &k->help->act, out, why);
}
static Clip taken(Making *k) {                                              // the clip as far as it is, or one that has yet to be
    Clip own = k->is ? k->c : begun(k->m, k->f, k->r);
    stage_give(k->m, &own, &k->stage);
    return own;
}
static void keep(Making *k, const Clip *own) { k->c = *own; k->is = true; k->stage = *stage_of(own); }
static bool goes(Making *k, size_t nth, const char **why) {
    const RActNoSpans acts = k->r->acts;
    LIST(RGo, Moves);
    Moves all = {0};
    for (size_t i = nth; i < acts.n && acts.p[i].a.is == ACT_GO; i++) PUSH(k->m, all, acts.p[i].a.go);
    const bool fresh = before_all(acts, nth), long_ = !k->is || !fresh;
    Pose first;
    if (k->is && !fresh) first = k->c.frames.p[k->c.frames.n - 1];
    else if (!named(k, all.p[0].start, &first, why)) return false;
    Clip own = taken(k);
    if (!go_moves(k->m, k->f, &own, all.p, all.n, fresh && !long_, first, &k->help->roam, why)) return false;
    keep(k, &own);
    return true;
}
static bool roams(Making *k, size_t nth, const char **why) {
    const RRoam *g = k->r->acts.p[nth].a.roam;
    const bool fresh = before_all(k->r->acts, nth);
    if (fresh && k->is) { *why = rig_words(k->m, "%s says itself how long it takes: give the clip no length, and `seconds` or `speed` here", roam_word(g)); return false; }
    Pose first = {0}, last = {0};
    if (k->is) { if (k->c.frames.n) first = k->c.frames.p[k->c.frames.n - 1]; } else if (g->start.n && !named(k, g->start, &first, why)) return false;
    if (g->stop.n && !named(k, g->stop, &last, why)) return false;
    Clip own = taken(k);
    if (!roam_go(k->m, k->f, &own, g, fresh, first, last, k->help->roam.threads, why)) return false;
    keep(k, &own);
    return true;
}
static PlayHelp play_help(const MadeHelp *h) { return (PlayHelp){h->act.near, h->act.threads, h->of, h->lives}; }
static bool plays(Making *k, size_t nth, const char **why) {
    Mem *m = k->m;
    const Figure *f = k->f;
    const RActNoSpans acts = k->r->acts;
    LIST(RPlay, Plays);
    Plays all = {0};
    for (size_t i = nth; i < acts.n && acts.p[i].a.is == ACT_PLAY; i++) PUSH(m, all, *acts.p[i].a.play);
    const bool fresh = before_all(acts, nth), long_ = k->is;
    Pose first = {0};
    if (k->is && !fresh) first = k->c.frames.p[k->c.frames.n - 1];
    else if (all.p[0].start.n && !named(k, all.p[0].start, &first, why)) return false;
    Clip own = taken(k);
    const size_t from = own.frames.n ? own.frames.n - 1 : 0;
    const bool has = own.frames.n > 0;
    const Trs root = has ? AT(own.frames.p[from], 0) : TRS_HERE;
    const PlayHelp help = play_help(k->help);
    if (!show_play(m, f, &own, all.p, all.n, fresh, long_, first, &help, why)) return false;
    // One that lies in the end lies on the floor with all that rests on it.
    if (all.p[all.n - 1].what == PLAY_WHAT_FALL) {
        const float end = clip_length(&own), size = sqrtf(motion_scale(f, rig_stands(m, f)));
        float land = 0.f;
        for (size_t i = own.events.n; i-- > 0;) if (!strcmp(own.events.p[i].name, "land")) { land = own.events.p[i].t; break; }
        land = mostf(land, (float)from / own.fps);
        const TouchAsk ask = {.start = leastf(land + 0.30f * size, end), .end = end, .fade = 0.25f * size};
        Clip laid = own;
        const char *none;
        laid.frames = member_copies(m, own.frames);
        if (touch_lay(m, f, &laid, &ask, k->help->act.threads, &none)) own = laid;
    }
    // Up on something its root is up there with it, and stays.
    if (!fresh && own.roam.has_stands && has) {
        own.frames = member_copies(m, own.frames);
        for (size_t i = from; i < own.frames.n; i++) {
            Pose p = own.frames.p[i];
            for (size_t j = 1; j < p.n; j++) if (f->joints.p[j].parent == 0) { Trs at = trs_then(&p.p[0], &p.p[j]); p.p[j] = trs_from(&at, &root); }
            p.p[0] = root;
        }
    }
    keep(k, &own);
    return true;
}
/// A hand that takes something where nothing else is told: the rest of it stands and breathes.
static void breathes(Making *k) {
    Mem *m = k->m;
    const bool long_ = k->is;
    Clip own = taken(k);
    const Clip was = own;
    LIST(const RGrab *, Grabs);
    Grabs all = {0};
    for (size_t i = 0; i < k->r->acts.n; i++) if (k->r->acts.p[i].a.is == ACT_GRAB) PUSH(m, all, k->r->acts.p[i].a.grab);
    const double seconds = long_ ? (double)clip_length(&own) : grab_needs(all.p, all.n);
    const RPlay idle = {.what = PLAY_WHAT_IDLE, .seconds = {true, seconds}, .power = 1., .seed = 1, .count = 1};
    const PlayHelp help = play_help(k->help);
    const char *none;
    if (show_play(m, k->f, &own, &idle, 1, true, long_, (Pose){0}, &help, &none)) k->c = own;
    else if (long_) k->c = was;
    else { k->c = still(m, k->f, k->r, seconds); stage_give(m, &k->c, &k->stage); }
    k->is = true;
}
/// What hands do with a weapon where nothing else is told: the rest of it stands ready, and once it is over as it stood before.
static bool stands(Making *k, const RWield *w, const char **why) {
    Mem *m = k->m;
    const bool long_ = k->is;
    const double seconds = long_ ? (double)clip_length(&k->c) : wield_long(w);
    if (!fits(k->r, seconds, why)) return false;
    if (w->first) { if (!k->is) k->c = still(m, k->f, k->r, seconds); k->is = true; return true; }
    Clip own = taken(k);
    const char *stance = wield_stance(w);
    const RPlay idle = {.what = PLAY_WHAT_IDLE, .seconds = {true, seconds}, .power = 1., .seed = 1, .count = 1, .stance = {true, stance ? recipe_words(stance) : w->stance}};
    const PlayHelp help = play_help(k->help);
    if (!show_play(m, k->f, &own, &idle, 1, true, long_, (Pose){0}, &help, why)) return false;
    const size_t n = own.frames.n;
    if (!own.looped && n > 1) {
        own.frames = member_copies(m, own.frames);
        const Pose first = member_copy(m, own.frames.p[0]);
        for (size_t i = 0; i < n; i++) {
            const float t = (float)i / own.fps, far = leastf(t, (float)(n - 1 - i) / own.fps), by = soft01f(clamp01f(far / 0.35f));
            for (size_t j = 0; j < first.n; j++) AT(own.frames.p[i], j) = trs_mix(&first.p[j], &AT(own.frames.p[i], j), by);
        }
    }
    keep(k, &own);
    return true;
}
static Floats face_copy(Mem *m, Floats was) { Floats o = {0}; SIZED(m, o, was.n); copy(o.p, was.p, was.n * sizeof(float)); return o; }
/// A row of bones: its first act makes the clip, one more on the same row goes on from there, and on another row, or with a time of its own, it is laid over what there is.
static bool serpents(Making *k, size_t nth, const char **why) {
    const RSerpentAct *a = k->r->acts.p[nth].a.serpent; Mem *m = k->m; size_t first = 0; bool same = false;
    for (size_t i = nth; i-- > 0 && !same;) same = k->r->acts.p[i].a.is == ACT_SERPENT && recipe_alike(k->r->acts.p[i].a.serpent->row, a->row);
    const bool after = same && !(a->from > 0.) && !a->end.is && !k->r->seconds.is;
    if (!k->is || after) {
        const double seconds = serpent_takes(m, k->f, a, k->help->act.near, why);
        if (seconds < 0. || !fits(k->r, seconds + (k->is ? (double)clip_length(&k->c) : 0.), why)) return false;
        if (!k->is) { k->c = still(m, k->f, k->r, seconds); k->is = true; }
        else {
            const size_t more = place(round(seconds * k->r->fps)); first = k->c.frames.n - 1;
            for (size_t i = 0; i < more; i++) { PUSH(m, k->c.frames, member_copy(m, AT(k->c.frames, first))); if (k->c.morphs.n) PUSH(m, k->c.morphs, face_copy(m, AT(k->c.morphs, first))); }
        }
    }
    stage_give(m, &k->c, &k->stage);
    if (!serpent_act(m, k->f, &k->c, a, first, k->help->act.near, why)) return false;
    k->stage = *stage_of(&k->c);
    return true;
}
static bool making(Making *k, size_t nth, const char **why) {
    Mem *m = k->m;
    const Figure *f = k->f;
    const RClipRecipe *r = k->r;
    const ActHelp *help = &k->help->act;
    const RActNoSpans acts = r->acts;
    const RAct *a = &acts.p[nth].a;
    if (a->is == ACT_USE) {
        Clip made;
        if (!used(m, f, &a->use, r, k->done, k->help, &made, why)) return false;
        // Its frames are its own from here: what is done to them after is not done to the clip they are from, nor to another that is held alike.
        made = member_clip(m, &made);
        // What a move of that clip goes on comes with it.
        const Stage *there = stage_of(&made);
        bool any = false;
        for (size_t i = 0; i < there->things.n; i++) any |= there->things.p[i]->made;
        if (!a->use.path.is && any) {
            Stage s = stage_copy(m, &k->stage);
            for (size_t i = 0; i < there->things.n; i++) if (there->things.p[i]->made) PUSH(m, s.things, there->things.p[i]);
            s.floored = there->floored;
            s.floor = there->floor;
            k->stage = s;
        }
        if (!k->is) { made.name = member_text(m, r->name); made.looped = r->looped; k->c = made; k->is = true; return true; }
        // A length of its own: the clip runs that long, again and again or held.
        const size_t n = k->c.frames.n, l = made.frames.n;
        Poses frames = {0};
        FloatsList morphs = {0};
        for (size_t i = 0; i < n; i++) {
            const size_t of = r->looped && l > 1 ? i % (l - 1) : i < l - 1 ? i : l - 1;
            PUSH(m, frames, member_copy(m, AT(made.frames, of)));
            if (made.morphs.n) PUSH(m, morphs, face_copy(m, AT(made.morphs, of)));
        }
        const float long_ = clip_length(&k->c);
        k->c.frames = frames;
        if (made.morphs.n) k->c.morphs = morphs;
        k->c.roam = rounds(m, &made, long_, r->looped && l > 1);
        return true;
    }
    if (a->is == ACT_SCENE) return true;
    // One go() after another is one performance; so is one act.
    if (a->is == ACT_GO) return (nth && acts.p[nth - 1].a.is == ACT_GO) || goes(k, nth, why);
    if (a->is == ACT_ROAM) return roams(k, nth, why);
    if (a->is == ACT_PLAY) return (nth && acts.p[nth - 1].a.is == ACT_PLAY) || plays(k, nth, why);
    if (a->is == ACT_SERPENT) return serpents(k, nth, why);
    if (a->is == ACT_GRAB && before_all(acts, nth)) breathes(k);
    if (a->is == ACT_WIELD) {
        const RWield *w = a->wield;
        if (before_all(acts, nth) && !stands(k, w, why)) return false;
        stage_give(m, &k->c, &k->stage);
        return wield_lay(m, f, &k->c, w, why);
    }
    if (a->is == ACT_LOW && k->is) return low_lay(m, f, &k->c, &a->low, why);
    if (a->is == ACT_POLISH && a->polish->how == POLISH_HOW_BLEND) {
        if (k->is) { *why = "blend() makes the whole clip: give the clip no length, and let nothing come before"; return false; }
        const Clip *of[2];
        Clip made;
        for (int i = 0; i < 2; i++) if (!act_earlier(m, f, k->done, member_text(m, AT(a->polish->names, i)), help->near, &of[i], why)) return false;
        if (!polish_blend(m, f, of[0], of[1], (float)a->polish->much, (float)r->fps, r->looped, help->threads, &made, why)) return false;
        made.name = member_text(m, r->name);
        k->c = made;
        return k->is = true;
    }
    if (!k->is && a->is == ACT_WALK) {
        const RWalk *w = a->walk;
        double seconds;
        RWalk path;
        if (!keys_known(m, f, w)) { if (!keys_takes(m, f, w, help->near, &seconds, why)) return false; }
        else if (w->path.n) { if (!act_path(m, f, w, help->near, &path, &seconds, why)) return false; }
        else if (!tread_stride(m, f, w, help->near, &seconds, why)) return false;
        else seconds = seconds / w->speed * turning_beats(w);
        if (!fits(r, seconds, why)) return false;
        k->c = still(m, f, r, seconds);
        k->is = true;
    }
    if (!k->is && a->is == ACT_TURN) {
        const RWalk w = act_on_the_spot(a->turn.by);
        Beats legs;
        bool run;
        double long_;
        if (!tread_gait(m, f, &w, help->near, &legs, &run, &long_, why)) return false;
        k->c = still(m, f, r, turning_beats(&w) * 0.95 * sqrt(long_ / 0.86));
        k->is = true;
    }
    if (!k->is && a->is == ACT_FACE2) {
        // What is said takes as long as it takes, and a moment after it.
        double end = 0.;
        for (size_t i = nth; k->help->speaks && i < acts.n; i++) {
            const RFaceAct *x = acts.p[i].a.is == ACT_FACE2 ? acts.p[i].a.face2 : NULL;
            if (!x || (x->how != FACE_HOW_SAY && x->how != FACE_HOW_HEAR)) continue;
            end = most(end, x->end.is ? x->end.v : x->sounds.n ? AT(x->sounds, x->sounds.n - 1).a + 0.3 : x->start + k->help->speaks(m, x->text));
        }
        if (end > 0.) {
            if (!fits(r, end + 0.4, why)) return false;
            k->c = still(m, f, r, end + 0.4);
            k->is = true;
        }
    }
    if (!k->is) { *why = "say how long the clip is, clip(name, seconds), or start it with use()"; return false; }
    stage_give(m, &k->c, &k->stage);
    if (a->is == ACT_WALK || a->is == ACT_TURN) for (size_t i = nth; i-- > 0;) if (acts.p[i].a.is == ACT_ROAM) {
        *why = rig_words(m, "walk() and turn() make the whole clip, and what %s did before is gone: give each a clip of its own, and one after the other with then()", roam_word(acts.p[i].a.roam));
        return false;
    }
    // An act writes into the frames one after another: two that lie in one place would both be what the last of them is.
    for (size_t i = 1; i < k->c.frames.n; i++) if (k->c.frames.p[i].p == k->c.frames.p[i - 1].p && k->c.frames.p[i].n) give_up("two frames of a clip in one place");
    if (!act_work(m, f, &k->c, nth, acts, k->done, help, why)) return false;
    k->stage = *stage_of(&k->c);
    return true;
}
/// Whether each of its bones is somewhere: a hundred kilometres off nothing of a body is left in a float, and what looks at its skin later is at it for
/// minutes a frame.
static bool stays_near(Mem *m, const Figure *f, const Clip *c, const char **why) {
    for (size_t i = 0; i < c->frames.n; i++) for (size_t j = 0; j < c->frames.p[i].n; j++) {
        const V3 t = c->frames.p[i].p[j].t;
        if (fabsf(t.c[0]) <= 1e5f && fabsf(t.c[1]) <= 1e5f && fabsf(t.c[2]) <= 1e5f) continue;
        *why = rig_words(m, "at %.2f s %s is over 100 km from where it hangs: places are in metres, .1 is a hand's width", (double)i / (double)c->fps, AT(f->joints, j).name);
        return false;
    }
    return true;
}
bool made_clip(Mem *m, const Figure *f, const RClipRecipe *r, const Stage *stage, Clips done, const MadeHelp *help, Clip *out, size_t *at, const char **why) {
    Making k = {.m = m, .f = f, .r = r, .help = help, .done = done, .stage = *stage};
    *at = 0;
    if (r->seconds.is) { if (!fits(r, r->seconds.v, why)) return false; k.c = still(m, f, r, r->seconds.v); k.is = true; }
    for (size_t nth = 0; nth < r->acts.n; nth++) if (!making(&k, nth, why) || (k.is && !stays_near(m, f, &k.c, why))) { *at = nth; return false; }
    Clip c = k.is ? k.c : still(m, f, r, 1.);
    Props props = {0};
    for (size_t i = 0; i < c.props.n; i++) { const Prop *p = &c.props.p[i]; if (p->thing == NO_BONE || (p->thing < k.stage.things.n && !strcmp(k.stage.things.p[p->thing]->name, p->name))) PUSH(m, props, *p); }
    c.props = props;
    stage_give(m, &c, &k.stage);
    float fist = 0.f;
    bool acted = false;
    for (size_t i = 0; i < r->acts.n; i++) acted |= r->acts.p[i].a.is == ACT_PLAY || r->acts.p[i].a.is == ACT_WIELD;
    for (size_t i = 0; i < r->acts.n; i++) {
        if (r->acts.p[i].a.is != ACT_WALK) continue;
        Beats legs;
        bool run;
        double long_;
        const char *none;
        if (tread_gait(m, f, r->acts.p[i].a.walk, help->act.near, &legs, &run, &long_, &none)) { fist = stride_fist(r->acts.p[i].a.walk, run, long_); break; }
    }
    // From here on its frames are its own.
    c.frames = member_copies(m, c.frames);
    hold_drive(m, f, &c, acted, fist, help->act.threads);
    if (help->girth) {
        const Poses was = hold_both(f) ? member_copies(m, c.frames) : (Poses){0};
        help->girth(help->of, m, f, &c);
        if (was.n) hold_kept(f, &c, was);
    }
    hold_alone(m, f, &c, help->act.threads);
    rig_drive(m, f, &c);
    if (help->harness) help->harness(help->of, m, f, &c);
    // A quaternion and its opposite are one turn; a file's blending wants neighbours alike.
    for (size_t i = 0; i < c.frames.n; i++) for (size_t j = 0; j < c.frames.p[i].n; j++) {
        Trs *q = &c.frames.p[i].p[j];
        q->r = quat_norm(q->r);
        if (!i) continue;
        const Quat p = AT(c.frames.p[i - 1], j).r;
        float all = -0.f;
        for (int n = 0; n < 4; n++) all += p.c[n] * q->r.c[n];
        if (all < 0.f) for (int n = 0; n < 4; n++) q->r.c[n] = -q->r.c[n];
    }
    *out = c;
    return true;
}
