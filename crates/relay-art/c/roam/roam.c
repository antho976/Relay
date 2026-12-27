#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "roam/aloft.h"

// Getting about where the floor is not flat, or not there: a move worked out as from the middle, and put into a clip where that has come to.
const char *roam_word(const RRoam *r) { return r->how == ROAM_HOW_STAIRS ? "stairs()" : r->how == ROAM_HOW_SWIM ? "swim()" : r->how == ROAM_HOW_FLY ? "fly()" : "climb()"; }
static bool is(Text a, const char *b) { size_t n = strlen(b); return a.n == n && !memcmp(a.p, b, n); }
/// Where the feet of a pose stand, seen from its root.
static void stood(const Doll *d, Pose pose, Heel out[2]) {
    for (int k = 0; k < 2; k++) {
        const size_t j = d->legs[k][2];
        if (!pose.n) { V2 h = doll_home(d, k); out[k] = (Heel){v3(h.c[0], h.c[1], 0.f), SIDE_OF(k) * 7.f}; continue; }
        const Trs root = member_at(d->f, pose, 0), at = member_at(d->f, pose, j), from = {root.t, quat_mul(root.r, quat_inv(AT(d->rest, 0).r)), {{1.f, 1.f, 1.f}}}, own = trs_from(&at, &from);
        out[k] = (Heel){v3(own.t.c[0], own.t.c[1], 0.f), to_degrees(2.f * asinf(quat_yaw(quat_mul(own.r, quat_inv(AT(d->rest, j).r))).c[2]))};
    }
}
static V3 minus(const void *by, V3 p) { return sub(p, *(const V3 *)by); }
static V3 seen(const void *of, V3 p) { const Trs *base = of; return quat_turn(quat_inv(base->r), sub(p, base->t)); }
typedef struct { size_t at; Event e; } Told;
static int by_time(const void *a, const void *b) {
    const Told *x = a, *y = b;
    if (rank(x->e.t) != rank(y->e.t)) return rank(x->e.t) < rank(y->e.t) ? -1 : 1;
    return x->at < y->at ? -1 : 1;
}
/// All of it from its end to its start, begun where that is.
static void turned_back(Mem *m, Made *o, Clip *own, const Doll *d, bool spot) {
    const float z = clip_length(own);
    // On its spot it begins where a whole round would have brought it.
    const V3 round_ = spot ? o->part.goes : v3(0.f, 0.f, 0.f);
    for (size_t i = 0, n = own->frames.n; i < n / 2; i++) { Pose p = own->frames.p[i]; own->frames.p[i] = own->frames.p[n - 1 - i]; own->frames.p[n - 1 - i] = p; }
    for (int k = 0; k < 3; k++) o->part.goes.c[k] = -o->part.goes.c[k];
    // Where a limb leaves, going up, it takes hold on the way down, and what it took hold of it lets go.
    LIST(Told, Tolds);
    Tolds all = {0};
    for (size_t i = 0; i < o->events.n; i++) {
        Event e = o->events.p[i];
        e.t = mostf(z - e.t - (e.long_ < 0.f ? 0.f : e.long_), 0.f);
        if (strcmp(e.name, "grab") && strcmp(e.name, "footstep")) PUSH(m, all, (Told){all.n, e});
    }
    for (int l = 0; l < 4; l++) {
        const size_t j = l < 2 ? made_hand(d, l) : d->legs[l - 2][2];
        if (j == NO_BONE) continue;
        for (size_t i = 0; i < o->part.holds[l].n; i++) { double to = o->part.holds[l].p[i].to; if (to > 0. && (float)to < z - 1e-3f) PUSH(m, all, (Told){all.n, {l < 2 ? "grab" : "footstep", z - (float)to, -1.f, AT(d->f->joints, j).name}}); }
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_time);
    o->events = (Events){0};
    for (size_t i = 0; i < all.n; i++) PUSH(m, o->events, all.p[i].e);
    for (size_t i = 0; i < o->roam.borne.n; i++) { BorneTime *b = &o->roam.borne.p[i]; const float from = z - b->to, to = z - b->from; b->from = from < 0.6f / own->fps ? 0.f : from; b->to = to; }
    for (size_t i = 0; i < o->roam.grips.n; i++) { GripTime *g = &o->roam.grips.p[i]; const float from = mostf(z - g->to, 0.f), to = z - g->from; g->from = from; g->to = to; }
    const V3 first = own->frames.n ? sub(AT(own->frames.p[0], 0).t, AT(d->f->joints, 0).rest.t) : v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < own->frames.n; i++) {
        // The first and the last of a loop may be one list.
        Pose p = own->frames.p[i] = member_copy(m, own->frames.p[i]);
        AT(p, 0).t = sub(AT(p, 0).t, first);
    }
    const V3 by = add(first, round_);
    for (size_t i = 0; i < o->things.n; i++) o->things.p[i].mesh = roamed_moved(m, &o->things.p[i].mesh, (Elsewhere){&by, minus});
    if (o->floor != FLOOR_NONE) { o->floor = FLOOR_AT; o->floor_at = -by.c[2]; }
    o->roam.stands = -by.c[2];
}
static const char *written(Mem *m, double v) {                              // a number as one would write it
    if (v < 1e6) return rig_words(m, "%.0f", v);
    if (isinf(v)) return "inf";
    char t[32];
    snprintf(t, sizeof t, "%.0e", v);
    const char *e = strchr(t, 'e');
    return rig_words(m, "%.*se%d", (int)(e - t), t, atoi(e + 1));
}

// ---- things put away on its back
typedef struct { const Stowed *a; int k; } Away1;
typedef struct { Mem *m; const Doll *d; Away1 all[2]; size_t n, long_; float fps; unsigned threads; } Aways;
/// Standing, with the first few of them on its back and the others in its hands.
static Pose stands(const Aways *w, Pose p, size_t first) {
    bool busy[2] = {true, true};
    p = member_copy(w->m, p);
    for (size_t i = first; i < w->n; i++) { p = stow_held(w->m, w->all[i].a, w->d, w->all[i].k, p); busy[w->all[i].k] = false; }
    Poses two = {0};
    PUSH(w->m, two, p);
    PUSH(w->m, two, member_copy(w->m, p));
    clear_hands(w->m, w->d->f, two, w->fps, false, busy, false, (MuchAsk){0}, w->threads);
    p = two.p[0];
    for (size_t i = 0; i < first; i++) stow_onto(w->m, w->all[i].a, w->d, p);
    return p;
}
/// One after the other, each from a stand to the next. `gone`: how much each hand has let go of its own.
static Poses put_away(const Aways *w, Pose p, Floats gone[2]) {
    Mem *m = w->m;
    Poses o = {0};
    gone[0] = gone[1] = (Floats){0};
    for (size_t i = 0; i < w->n; i++) {
        Pose then = i + 1 < w->n ? stands(w, p, i + 1) : member_copy(m, p);
        for (size_t q = 0; q <= i; q++) stow_onto(m, w->all[q].a, w->d, then);
        Floats let;
        Poses way = stow_goes(m, w->all[i].a, w->d, w->all[i].k, stands(w, p, i), then, w->long_, &let);
        for (size_t s = 0; s < way.n; s++) {
            float much[2] = {0.f, 0.f};
            for (size_t q = 0; q < i; q++) stow_onto(m, w->all[q].a, w->d, way.p[s]);
            for (size_t q = 0; q < w->n; q++) much[w->all[q].k] = q < i ? 1.f : q == i ? let.p[s] : 0.f;
            PUSH(m, o, way.p[s]);
            for (int k = 0; k < 2; k++) PUSH(m, gone[k], much[k]);
        }
    }
    return o;
}
static bool later(const void *of, const float a[2], float out[2]) { float by = *(const float *)of; out[0] = a[0] + by; out[1] = a[1] + by; return true; }
typedef struct { const Trs *base; float pit; } Cut;
static V3 cut_off(const void *of, V3 q) { const Cut *c = of; V3 v = seen(c->base, q); return v.c[1] < -c->pit ? trs_point(c->base, v3(v.c[0], -c->pit, v.c[2])) : q; }
static V3 behind(const void *of, V3 q) { return v3(q.c[0], leastf(q.c[1], *(const float *)of), q.c[2]); }

bool roam_go(Mem *m, const Figure *f, Clip *c, const RRoam *told, bool fresh, Pose first, Pose last, unsigned threads, const char **why) {
    if (told->how == ROAM_HOW_FLY && creature_acts(m, f)) return soar_fly(m, f, c, told, fresh, why);
    Doll doll;
    if (!doll_new(m, f, &doll, why)) return false;
    const Doll *d = &doll;
    RRoam own_ = *told;
    const RRoam *r = &own_;
    // No more than there is any sense in, and than there is room for.
    const double most_ = (double)(60.f * d->size);
    const RRealOpt sizes[3] = {r->high, r->deep, r->wide};
    for (int i = 0; i < 3; i++) if (sizes[i].is && sizes[i].v > most_) {
        const char *of = r->how == ROAM_HOW_STAIRS && i == 0 ? "of `rise`" : r->how == ROAM_HOW_STAIRS && i == 1 ? "of `tread`" : r->how == ROAM_HOW_LADDER && i == 0 ? "of `rung`" : i == 0 ? "of `high`" : i == 1 ? "of `deep`" : "of `wide`";
        *why = rig_words(m, "%s: %s m %s is more than a clip of this body goes: up to %.0f m%s", roam_word(r), written(m, sizes[i].v), of, most_, r->how == ROAM_HOW_FLY ? ", and on from there with fly(\"forward\")" : "");
        return false;
    }
    // What a hand has in it is none of its palm.
    const PartOns had = sense_in_hand(m, f);
    Ids not = {0};
    Ats bones = {0};
    for (size_t i = 0; i < had.n; i++) { PUSH(m, not, (uint32_t)had.p[i].part); PUSH(m, bones, had.p[i].bone); }
    Hand hands[2];
    Perch s = {.m = m, .d = d, .looped = c->looped};
    bool full[2] = {false, false};
    Stowed away[2] = {0};
    for (int k = 0; k < 2; k++) {
        const char *name = k ? "hand_r" : "hand_l", *none;
        const size_t j = rig_joint(f, name);
        for (size_t i = 0; j != NO_BONE && i < bones.n; i++) full[k] |= rig_under(f, bones.p[i], j);
        if (fingers_of(m, f, name, not, &hands[k], &none) && fingers_has_fingers(&hands[k])) s.hands[k] = &hands[k];
    }
    // A hand that has to climb has what is in it put away on its back, all through the move.
    for (int k = 1; k >= 0; k--) {
        const bool asks = r->how == ROAM_HOW_STAIRS ? r->hand.is && r->hand.v == (size_t)k : r->how == ROAM_HOW_SWIM || r->how == ROAM_HOW_FLY ? false : r->how == ROAM_HOW_VAULT ? k == 1 : true;
        if (full[k] && asks) away[k] = stow_of(m, d, k, bones, &away[1 - k]);
    }
    for (int k = 0; k < 2; k++) s.full[k] = full[k] = full[k] && !away[k].is;
    // On from where it is: all is worked out as from the middle, and put there.
    Trs base = TRS_HERE;
    if (!fresh && c->frames.n) { const Trs p = AT(c->frames.p[c->frames.n - 1], 0); base = trs_from(&p, &AT(f->joints, 0).rest); base.t = p.t; base.s = v3(1.f, 1.f, 1.f); }
    // What goes on from hanging does so from the same edge.
    const bool has_edge = c->roam.has_edge && !fresh && (r->how == ROAM_HOW_PULL_UP || r->how == ROAM_HOW_DROP);
    const V3 edge = c->roam.edge;
    c->roam.has_edge = false;
    c->roam.edge = v3(0.f, 0.f, 0.f);
    if (has_edge) own_.high = (RRealOpt){true, (double)(edge.c[2] - base.t.c[2])};
    // Down onto the ground from as high over it as it is, which is where it has been until now.
    const bool down = r->how == ROAM_HOW_FLY && is(r->part, "land") && !fresh && clip_borne(c, c->frames.n - 1) == BORNE_AIR;
    if (down) {
        const Stage *on = stage_of(c);
        const float floor_ = on->floored ? on->floor : 0.f;
        if (!r->high.is) own_.high = (RRealOpt){true, (double)(base.t.c[2] - floor_)};
        const float high = (float)r->high.v;
        if (high < 0.1f * d->size) { *why = rig_words(m, "fly(\"land\"): it is %.2f m over the floor already: `high` says from how far up it comes, or put fly(\"take_off\") before it", (double)high); return false; }
        base.t.c[2] -= high;
        const V3 at = v3(base.t.c[0], base.t.c[1], base.t.c[2] + 0.05f * d->size);
        bool there = on->floored && !(fabsf(on->floor - base.t.c[2]) > 0.03f * d->size);
        for (size_t k = 1; k <= on->things.n && !there; k++) { float z; there = stage_under(on, k, at, &z) && fabsf(z - base.t.c[2]) < 0.03f * d->size; }
        if (!there) ADDED(m, c->notes, rig_words(m, "fly(\"land\") from %.2f m comes down where nothing is: it is %.2f m over the floor; leave `high` out, or stand something there with scene()", (double)high, (double)(base.t.c[2] + high - floor_)));
    }
    const bool swaps = r->how == ROAM_HOW_LADDER && is(r->way, "down");
    stood(d, swaps ? last : first, s.feet[0]);
    stood(d, swaps ? first : last, s.feet[1]);
    Made made = {0};
    bool ok;
    switch (r->how) {
        case ROAM_HOW_STAIRS: ok = stairs_go(&s, r, &made, why); break;
        case ROAM_HOW_LADDER: ok = climb_ladder(&s, r, &made, why); break;
        case ROAM_HOW_VAULT: ok = climb_vault(&s, r, &made, why); break;
        case ROAM_HOW_ROPE: ok = climb_rope(&s, r, &made, why); break;
        case ROAM_HOW_CLIFF: ok = climb_cliff(&s, r, &made, why); break;
        case ROAM_HOW_SWIM: ok = swim_go(&s, r, &made, why); break;
        case ROAM_HOW_FLY: ok = glide_go(&s, r, &made, why); break;
        default: ok = ledge_go(&s, r, &made, why);
    }
    if (!ok) return false;
    const bool spot = c->looped && !r->travel;
    if (has_edge && made.has_edge) {
        const V3 off = sub(edge, trs_point(&base, made.edge));
        base.t = add(base.t, off);
        // Its root is still where it was.
        const V3 v = quat_turn(quat_inv(base.r), off);
        KEY(made.part.root, 0., -v.c[0], -v.c[1], -v.c[2]);
        made.things.n = 0;
    }
    Clip own = {.fps = c->fps, .looped = c->looped};
    // What goes down as it goes up, the other way round: it ends as it would begin.
    const bool back = (r->how == ROAM_HOW_LADDER || r->how == ROAM_HOW_ROPE || r->how == ROAM_HOW_CLIFF) && is(r->way, "down");
    const Pose ends[2] = {c->looped ? (Pose){0} : back ? last : first, c->looped ? (Pose){0} : back ? first : last};
    Stage solid = {0};
    for (size_t i = 0; i < made.things.n; i++) stage_put(m, &solid, made.things.p[i].name, &made.things.p[i].mesh, false);
    if (has_edge) for (size_t i = 0; i < stage_of(c)->things.n; i++) { const StageThing *t = stage_of(c)->things.p[i]; Mesh b = roamed_moved(m, &t->mesh, (Elsewhere){&base, seen}); stage_put(m, &solid, t->name, &b, false); }
    airborne_onto(m, d, &own, &made.part, s.hands, spot, ends, &solid, threads);
    if (made.things.n || has_edge) for (int l = 0; l < 4; l++) {
        const Clings held = airborne_held(m, &made.part, l);
        for (size_t i = 0; i < held.n; i++) { const double from = most(held.p[i].from, 0.), to = least(held.p[i].to, made.part.seconds); if (to - from > 0.05) PUSH(m, made.roam.grips, (GripTime){(size_t)l, (float)from, (float)to}); }
    }
    for (int k = 0; k < 2; k++) if (full[k] && made.part.holds[k].n) ADDED(m, c->notes, rig_words(m, "%s takes hold with %s, which has something in it already: make this clip on a figure with that hand empty (the thing on its back, f.add(…, at=) a socket there)", roam_word(r), k ? "hand_r" : "hand_l"));
    if (back) turned_back(m, &made, &own, d, spot);
    // Put away before it, where it begins standing, and taken again after it, where it ends so.
    Floats gone[2] = {0};
    float late = 0.f;
    const float whole_ = clip_length(&own);
    Aways w = {.m = m, .d = d, .fps = c->fps, .threads = threads};
    for (int k = 1; k >= 0; k--) if (away[k].is) w.all[w.n++] = (Away1){&away[k], k};
    if (w.n) {
        w.long_ = place(round(1.5 * d->slow * (double)c->fps));
        if (w.long_ < 6) w.long_ = 6;
        const bool may = !c->looped, begins = may && (r->how == ROAM_HOW_STAIRS || r->how == ROAM_HOW_LADDER || r->how == ROAM_HOW_MANTLE || r->how == ROAM_HOW_HANG);
        const bool stops = may && (r->how == ROAM_HOW_STAIRS || r->how == ROAM_HOW_LADDER || r->how == ROAM_HOW_MANTLE || r->how == ROAM_HOW_PULL_UP || r->how == ROAM_HOW_DROP);
        if (!own.frames.n) { *why = rig_words(m, "%s: nothing came of it", roam_word(r)); return false; }
        const Pose from = member_copy(m, own.frames.p[0]), to = member_copy(m, own.frames.p[own.frames.n - 1]);
        Poses frames = {0};
        if (begins) frames = put_away(&w, from, gone);
        late = (float)frames.n / c->fps;
        for (size_t i = 0; i < own.frames.n; i++) {
            Pose p = member_copy(m, own.frames.p[i]);
            for (size_t q = 0; q < w.n; q++) stow_onto(m, w.all[q].a, d, p);
            PUSH(m, frames, p);
            for (int k = 0; k < 2; k++) PUSH(m, gone[k], 1.f);
        }
        if (stops) {
            Floats let[2];
            const Poses after = put_away(&w, to, let);
            for (size_t i = after.n; i-- > 0;) { PUSH(m, frames, after.p[i]); for (int k = 0; k < 2; k++) PUSH(m, gone[k], let[k].p[i]); }
        }
        own.frames = frames;
        for (size_t i = 0; i < made.events.n; i++) made.events.p[i].t += late;
        made.roam = roamed_timed(m, &made.roam, (WhenAsk){&late, later});
        made.roam.away = (Ats){0};
        for (size_t q = 0; q < w.n; q++) PUSH(m, made.roam.away, w.all[q].a->bone);
    }
    const float begin = fresh ? 0.f : clip_length(c);
    if (!fresh) {
        if (made.floor == FLOOR_NONE) { made.floor = FLOOR_KEPT; roamed_floor(m, f, c, &base, own.frames, &made.roam); }
        // What it stood on goes no further than to the edge it goes down over. And the edge begins behind its heels.
        if (made.roam.has_pit) {
            float heel = -FLT_MAX;
            for (int k = 0; k < 2; k++) heel = mostf(heel, s.feet[0][k].at.c[1]);
            heel += 0.07f * d->size;
            if (made.things.n) made.things.p[0].mesh = roamed_moved(m, &made.things.p[0].mesh, (Elsewhere){&heel, behind});
            const Cut cut = {&base, made.roam.pit};
            Stage there = stage_copy(m, stage_of(c));
            stage_cut(m, &there, base.t, (Elsewhere){&cut, cut_off});
            stage_give(m, c, &there);
        }
    }
    Poses frames = {0};
    if (!fresh) for (size_t i = 0; i + 1 < c->frames.n; i++) PUSH(m, frames, c->frames.p[i]);
    for (size_t i = 0; i < own.frames.n; i++) {
        Pose p = member_copy(m, own.frames.p[i]);
        const Trs p0 = AT(p, 0);
        AT(p, 0) = (Trs){trs_point(&base, p0.t), quat_norm(quat_mul(base.r, p0.r)), p0.s};
        PUSH(m, frames, p);
    }
    c->frames = frames;
    // A hand that takes hold lets go what it carries as far as its fingers are asked.
    const size_t n = frames.n, at = place((double)roundf(begin * c->fps));
    for (int k = 0; k < 2; k++) {
        // One whose thing is on its back has it no more, nor has the other that goes on the same thing.
        const int of = away[k].is ? k : 1 - k;
        bool none = away[k].is, goes = false;
        for (size_t i = 0; i < f->holds.n; i++) goes |= f->holds.p[i]->hand->side == (size_t)k && f->holds.p[i]->has_on && f->holds.p[i]->follows;
        none |= away[of].is && goes;
        if (!made.part.holds[k].n && !none) continue;
        Floats much = {0};
        size_t which = 0;
        while (which < c->free.n && c->free.p[which].side != (size_t)k) which++;
        const Floats was = which < c->free.n ? c->free.p[which].by : (Floats){0};
        for (size_t i = 0; i < at; i++) PUSH(m, much, i < was.n ? was.p[i] : 0.f);
        for (size_t i = 0; i + at < n; i++) {
            const float t = (float)i / c->fps - late;
            PUSH(m, much, none ? (i < gone[of].n ? gone[of].p[i] : 1.f) : airborne_busy(m, &made.part, k, least((double)(back ? whole_ - t : t), made.part.seconds)));
        }
        ADDED(m, c->free, (Free){(size_t)k, much});
        if (which + 1 < c->free.n) { c->free.p[which].by = much; c->free.n--; }
    }
    c->morphs = (FloatsList){0};
    if (f->morphs.n) for (size_t i = 0; i < n; i++) { Floats none = {0}; SIZED(m, none, f->morphs.n); for (size_t q = 0; q < none.n; q++) none.p[q] = 0.f; PUSH(m, c->morphs, none); }
    if (made.floor != FLOOR_KEPT || made.things.n) {
        Stage there = stage_copy(m, stage_of(c));
        if (made.floor != FLOOR_KEPT) { there.floored = made.floor == FLOOR_AT; there.floor = made.floor == FLOOR_AT ? made.floor_at + base.t.c[2] : 0.f; }
        for (size_t i = 0; i < made.things.n; i++) { Mesh b = roamed_moved(m, &made.things.p[i].mesh, (Elsewhere){&base, roamed_point}); stage_put(m, &there, made.things.p[i].name, &b, true); }
        stage_give(m, c, &there);
    }
    for (size_t i = 0; i < made.events.n; i++) { Event e = made.events.p[i]; e.t += begin; ADDED(m, c->events, e); }
    Roamed *o = &c->roam;
    for (size_t i = 0; i < made.roam.away.n; i++) ADDED(m, o->away, made.roam.away.p[i]);
    for (size_t i = 0; i < made.roam.borne.n; i++) { BorneTime b = made.roam.borne.p[i]; b.from += begin; b.to += begin; ADDED(m, o->borne, b); }
    for (size_t i = 0; i < made.roam.grips.n; i++) { GripTime g = made.roam.grips.p[i]; g.from += begin; g.to += begin; ADDED(m, o->grips, g); }
    if (made.roam.under != UNDER_NONE) { o->under = made.roam.under; o->slope[0] = made.roam.slope[0]; o->slope[1] = made.roam.slope[1]; }
    if (made.roam.has_water) { o->has_water = true; o->water = made.roam.water + base.t.c[2]; }
    if (made.has_edge && r->how == ROAM_HOW_HANG) { o->has_edge = true; o->edge = trs_point(&base, made.edge); }
    o->has_stands = made.roam.has_stands || down;
    o->stands = made.roam.has_stands ? made.roam.stands + base.t.c[2] : down ? 0.f + base.t.c[2] : 0.f;
    if (fresh) { o->has_pit = made.roam.has_pit; o->pit = made.roam.pit; }
    else if (!o->has_pit && made.roam.has_pit) { o->has_pit = true; o->pit = quat_turn(base.r, v3(0.f, -1.f, 0.f)).c[1] < -0.999f ? made.roam.pit - base.t.c[1] : 0.2f * d->size; }
    if (spot) o->goes = made.part.goes;
    if (w.n) {
        Jsons on = {0};
        for (int k = 0; k < 2; k++) if (away[k].is) PUSH(m, on, limb_said(AT(f->joints, away[k].bone).name));
        member_tell(m, &made.did, "on_its_back", (Json){.kind = JSON_LIST, .n = on.n, .list = on.p});
    }
    member_did(m, c, "roams", limb_object(made.did));
    return true;
}
