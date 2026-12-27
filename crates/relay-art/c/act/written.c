#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "act/show.h"
#include <stdlib.h>

static const unsigned char BLOWS[] = {
#embed "../../src/rig/acting/blows.txt" suffix(, 0)
};
static const unsigned char SCORES[] = {
#embed "../../src/rig/acting/scores.txt" suffix(, 0)
};
static const unsigned char RECORDED[] = {
#embed "../../src/rig/acting/recorded.txt" suffix(, 0)
};
/// As a body that lets go of itself comes down: the arms and the head after all the rest.
static const Lag LATE = {.chest = 0.02, .head = 0.05, .shoulder = 0.03, .arm = {0.05, 0.07}, .wrist = {0.12, 0.14}};
static const Lag QUIET = {.hips = -0.05, .pelvis = -0.04, .chest = -0.01, .arm = {0.03, 0.02}, .wrist = {0.08, 0.06}};

/// The words of the next line that is no comment and not empty; false at the end.
static bool next_line(Mem *m, const char **at, Words *w) {
    while (**at) {
        const char *end = strchr(*at, '\n'), *s = *at;
        size_t n = end ? (size_t)(end - s) : strlen(s);
        *at = s + n + (end != NULL);
        if (*s == '#') continue;
        w->n = 0;
        for (size_t i = 0; i < n;) {
            while (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r')) i++;
            size_t from = i;
            while (i < n && s[i] != ' ' && s[i] != '\t' && s[i] != '\r') i++;
            if (i > from) PUSH(m, *w, rig_words(m, "%.*s", (int)(i - from), s + from));
        }
        if (w->n) return true;
    }
    return false;
}
static float number(const char *s) { return strtof(s, NULL); }
static size_t numbers(const char *s, float *out, size_t most) {
    size_t n = 0;
    while (n < most) {
        char *end;
        out[n++] = strtof(s, &end);
        if (*end != ',') break;
        s = end + 1;
    }
    return n;
}
static const char *after(const char *word, char c) { const char *s = strchr(word, c); return s ? s + 1 : NULL; }       // what stands after a sign, or NULL
static bool say_of(const char *word, Say *out) {
    const char *v = after(word, '=');
    size_t n = v ? (size_t)(v - word) - 1 : 0;
    if (!v || n >= sizeof out->key) return false;
    *out = (Say){0};
    memcpy(out->key, word, n);
    out->n = numbers(v, out->v, 6);
    return true;
}
/// What a line says put on a pose. `two`: both hands are on what it holds, which is nearer the body then, or the second does not reach.
void written_lay(DollSet *s, Says says, bool two) {
    for (size_t i = 0; i < says.n; i++) {
        const Say *q = &says.p[i];
        const char *k = q->key;
        const float *v = q->v;
        size_t n = strlen(k);
        int side = n && k[n - 1] == '1';
        float *to = NULL;
        size_t many = 3;
        if (eq(k, "hips")) to = s->hips;
        else if (eq(k, "pelvis")) to = s->pelvis;
        else if (eq(k, "chest")) to = s->chest;
        else if (eq(k, "head")) to = s->head;
        else if (starts_with(k, "sh")) { to = s->shoulder[side]; many = 2; }
        else if (starts_with(k, "arm")) { to = s->arm[side]; many = 4; }
        else if (starts_with(k, "wrist")) to = s->wrist[side];
        else if (starts_with(k, "aim")) { doll_aim(s, side, v3(v[0], v[1], v[2]), v3(v[3], v[4], v[5])); continue; }
        if (!to || q->n != many) give_up("an act that is written wrong");
        memcpy(to, v, many * sizeof *to);
        if (two && eq(k, "arm1")) { to[0] = to[0] * (to[0] > 0.f ? 0.55f : 0.8f) - 6.f; to[2] *= 0.82f; }
    }
}

Blow written_blow(Mem *m, const char *kind, const DollSet *guard, bool two) {
    Blow b = {.wind = *guard, .top = *guard, .hit = *guard, .past = *guard, .over = *guard};
    static const char *const AT_[8] = {"up", "wind", "top", "mid", "hit", "past", "over", "back"};
    const char *at = (const char *)BLOWS;
    Words w = {0};
    bool has_top = false, has_over = false;
    // None of that name is the slash.
    for (int pass = 0; pass < 2; pass++) {
        bool found = false;
        DollSet now = *guard;
        at = (const char *)BLOWS;
        while (next_line(m, &at, &w)) {
            const char *by = after(w.p[0], '=');
            int is = -1;
            for (int i = 0; i < 8; i++) if (eq(w.p[0], AT_[i]) || (by && starts_with(w.p[0], AT_[i]) && w.p[0][strlen(AT_[i])] == '=')) is = i;
            if (is < 0) {
                if (found) break;
                if (!eq(w.p[0], pass ? "slash" : kind)) continue;
                found = true;
                for (size_t i = 1; i < w.n; i++) {
                    if (i <= 5) b.long_[i - 1] = (double)number(w.p[i]);
                    else if (starts_with(w.p[i], "lunge=")) b.lunge = number(w.p[i] + 6);
                    else if (eq(w.p[i], "drive")) b.drive = true;
                }
                continue;
            }
            if (!found) continue;
            bool guarded = is < 2;
            Says says = {0};
            for (size_t i = 1; i < w.n; i++) {
                Say say;
                if (starts_with(w.p[i], "from=")) guarded = eq(w.p[i], "from=guard");
                else if (say_of(w.p[i], &say)) PUSH(m, says, say);
            }
            if (guarded) now = *guard;
            written_lay(&now, says, two);
            double when = by ? (double)number(by) : 0.;
            BlowPose pose = {now, when};
            switch (is) {
                case 0: PUSH(m, b.ups, pose); break;
                case 1: b.wind = now; break;
                case 2: b.top = now; has_top = true; break;
                case 3: PUSH(m, b.mids, pose); break;
                case 4: b.hit = now; break;
                case 5: b.past = now; break;
                case 6: b.over = now; has_over = true; break;
                default: PUSH(m, b.backs, pose);
            }
        }
        if (found) break;
    }
    if (!has_top) {
        // The hips go first: the chest and the hand are still on their way back.
        DollSet next = b.mids.n ? b.mids.p[0].set : b.hit, s = doll_mix(guard, &b.wind, 1.05f), on = doll_mix(&b.wind, &next, 0.22f);
        memcpy(s.hips, on.hips, sizeof s.hips);
        memcpy(s.pelvis, on.pelvis, sizeof s.pelvis);
        memcpy(s.aim, b.wind.aim, sizeof s.aim);
        memcpy(s.wrist, b.wind.wrist, sizeof s.wrist);
        // The arm that does not strike pulls the shoulders round with them.
        int free_ = ONE_OF(kind, "jab", "hook", "bash");
        memcpy(s.arm[free_], on.arm[free_], sizeof s.arm[free_]);
        b.top = s;
    }
    if (!has_over) { b.over = doll_mix(&b.hit, &b.past, 1.10f); memcpy(b.over.aim, b.past.aim, sizeof b.over.aim); }
    return b;
}

static DollSet still(const DollSet *g) {                                    // its trunk at nothing, its arms as they are
    DollSet s = *g;
    memset(s.hips, 0, sizeof s.hips);
    memset(s.pelvis, 0, sizeof s.pelvis);
    memset(s.chest, 0, sizeof s.chest);
    memset(s.head, 0, sizeof s.head);
    memset(s.shoulder, 0, sizeof s.shoulder);
    return s;
}
Parries written_parry(Mem *m, const char *kind) {
    Parries out = {0};
    Words w = {0};
    bool on = false;
    for (const char *at = (const char *)RECORDED; next_line(m, &at, &w);) {
        if (!starts_with(w.p[0], "at=")) { on = eq(w.p[0], kind); continue; }
        if (!on) continue;
        Parry p = {.at = strtod(w.p[0] + 3, NULL) / 30., .off = still(&doll_EASY)};
        Says says = {0};
        for (size_t i = 1; i < w.n; i++) {
            Say say;
            if (!say_of(w.p[i], &say)) continue;
            if (eq(say.key, "arm1") && say.n == 4) memcpy(p.arm, say.v, sizeof p.arm);
            else if (eq(say.key, "blade") && say.n == 3) p.blade = v3(say.v[0], say.v[1], say.v[2]);
            else PUSH(m, says, say);
        }
        written_lay(&p.off, says, false);
        PUSH(m, out, p);
    }
    return out;
}
DollSet written_parried(const Parry *p, const DollSet *g, float far) {
    DollSet s = *g;
    const DollSet *o = &p->off;
    for (int i = 0; i < 3; i++) { s.hips[i] += o->hips[i]; s.pelvis[i] += o->pelvis[i]; s.chest[i] += o->chest[i]; s.head[i] += o->head[i]; }
    for (int k = 0; k < 2; k++) for (int i = 0; i < 2; i++) s.shoulder[k][i] += o->shoulder[k][i];
    for (int i = 0; i < 4; i++) s.arm[1][i] += (p->arm[i] - s.arm[1][i]) * far;
    return s;
}

static const Lag *lagged(const char *v) { return eq(v, "together") ? &doll_TOGETHER : eq(v, "whip") ? &doll_WHIP : &LATE; }
static const char *until(Mem *m, const char *s, char c) { const char *e = strchr(s, c); return e ? rig_words(m, "%.*s", (int)(e - s), s) : s; }
bool written_of(Mem *m, const char *name, Written *out) {
    Words w = {0};
    bool found = false;
    *out = (Written){.again = 1};
    for (const char *at = (const char *)SCORES; next_line(m, &at, &w);) {
        if (w.p[0][0] != '@') {
            if (found) break;
            if (!eq(w.p[0], name)) continue;
            found = true;
            out->long_ = (double)number(w.p[1]);
            for (size_t i = 2; i < w.n; i++) {
                const char *x = w.p[i];
                if (eq(x, "laid")) out->laid = true;
                else if (starts_with(x, "again=")) { out->again = place((double)number(x + 6)); out->each = (double)number(after(x, ':')); }
                else out->lag = lagged(x);
            }
            continue;
        }
        if (!found) continue;
        SaidLine l = {.at = (double)number(w.p[0] + 1)};
        for (size_t i = 1; i < w.n; i++) {
            const char *x = w.p[i], *v = after(x, '=');
            if (eq(x, "hold")) { l.hold = true; continue; }
            if (eq(x, "again")) { l.again = true; continue; }
            if (!v) give_up("an act that is written wrong");
            const char *key = until(m, x, '='), *head = until(m, v, ':'), *more = after(v, ':'), *last = more ? after(more, ':') : NULL;
            int side = strchr(key, '1') != NULL;
            float n[6] = {0};
            if (eq(key, "from")) l.guard = eq(v, "guard");
            else if (eq(key, "lag")) l.lag = lagged(v);
            else if (eq(key, "low")) { l.has_low = true; l.low = number(v); }
            else if (eq(key, "lie")) { l.has_lie = true; l.lie = number(v); }
            else if (starts_with(key, "air")) { SaidFoot a = {.k = side}; numbers(v, a.v, 6); PUSH(m, l.air, a); }
            else if (starts_with(key, "heel")) PUSH(m, l.heels, (SaidFoot){.k = side, .v = {number(v)}});
            else if (starts_with(key, "reach")) { numbers(v, n, 3); l.reaches[side] = true; l.reach[side] = v3(n[0], n[1], n[2]); }
            else if (eq(key, "arm0e") || eq(key, "arm1e")) { l.swings[side] = true; l.swing[side] = number(v); }
            else if (starts_with(key, "fingers")) PUSH(m, l.fingers, (SaidFingers){side, head, more ? number(more) : 1.f});
            else if (eq(key, "event")) PUSH(m, l.events, (SaidEvent){head, more ? (double)number(more) : -1.});
            else if (starts_with(key, "step")) {
                SaidStep s = {.k = side, .home = eq(head, "home"), .long_ = (double)(more ? number(more) : 0.28f), .high = last ? number(last) : 0.07f};
                if (!s.home) numbers(head, s.to, 3);
                PUSH(m, l.steps, s);
            } else { Say say; if (say_of(x, &say)) PUSH(m, l.says, say); }
        }
        PUSH(m, out->lines, l);
    }
    return found;
}

static void adds(float *a, const float *b, size_t n, float w) { for (size_t i = 0; i < n; i++) a[i] += b[i] * w; }
/// The three poses of a hit taken (struck, thrown, caught) as so much of each written one: the trunk's are laid on how it stands, a free arm goes
/// to its own. One from the side is told for a body thrown to its left; less than none is the other way.
void written_blend(Mem *m, const DollSet *g, const char *kind, const char *const names[3], const float much[3], const bool free_[2], DollSet all[3]) {
    for (size_t i = 0; i < 3; i++) {
        DollSet out = *g;
        for (int part = 0; part < 3; part++) {
            Written s;
            if (!(fabsf(much[part]) > 1e-4f)) continue;
            if (!written_of(m, rig_words(m, "%s%s", names[part], kind), &s) && !written_of(m, names[part], &s)) continue;
            DollSet to = still(g);
            for (size_t l = 0; l <= i && l < s.lines.n; l++) written_lay(&to, s.lines.p[l].says, false);
            if (much[part] < 0.f) to = doll_mirrored(&to);
            float w = fabsf(much[part]);
            adds(out.hips, to.hips, 3, w);
            adds(out.pelvis, to.pelvis, 3, w);
            adds(out.chest, to.chest, 3, w);
            adds(out.head, to.head, 3, w);
            for (int k = 0; k < 2; k++) {
                adds(out.shoulder[k], to.shoulder[k], 2, w);
                // One that holds what points gives way and keeps it.
                float by = leastf(w, 1.f) * (free_[k] ? 1.f : 0.3f);
                for (int j = 0; j < 4; j++) out.arm[k][j] += (to.arm[k][j] - g->arm[k][j]) * by;
                if (free_[k]) for (int j = 0; j < 3; j++) out.wrist[k][j] += (to.wrist[k][j] - g->wrist[k][j]) * by;
            }
        }
        for (int k = 0; k < 2; k++) out.arm[k][2] = withinf(out.arm[k][2], 0.3f, 0.97f);
        all[i] = out;
    }
}

static void over_by(float *a, const float *b, size_t n, float much) { for (size_t i = 0; i < n; i++) a[i] = b[i] + a[i] * much; }
typedef struct { double at; const SaidLine *l; } LineAt;
LIST(LineAt, LinesAt);
double show_written(Show *s, const Written *w, double pace, double hold, size_t count, float much, DollSet *last) {
    Mem *m = s->m;
    double t = s->now, late = 0.;
    DollSet g = s->stance.set, from = w->laid ? still(&g) : g, told = from, now = g;
    float home[2][3];
    for (int k = 0; k < 2; k++) memcpy(home[k], s->spot[show_side(s, k)], sizeof home[k]);
    size_t n = w->again > count ? w->again : count, first = 0, turns = 0;
    if (!n) n = 1;
    while (first < w->lines.n && !w->lines.p[first].again) first++;
    while (first + turns < w->lines.n && w->lines.p[first + turns].again) turns++;
    LinesAt all = {0};
    for (size_t i = 0; i < first; i++) PUSH(m, all, (LineAt){w->lines.p[i].at, &w->lines.p[i]});
    for (size_t i = 0; i < n; i++) for (size_t j = first; j < first + turns; j++) PUSH(m, all, (LineAt){w->lines.p[j].at + w->each * (double)i, &w->lines.p[j]});
    for (size_t j = first + turns; j < w->lines.n; j++) PUSH(m, all, (LineAt){w->lines.p[j].at + w->each * (double)(n - 1), &w->lines.p[j]});
    for (size_t i = 0; i < all.n; i++) {
        const SaidLine *l = all.p[i].l;
        if (l->guard) told = from;
        written_lay(&told, l->says, false);
        now = told;
        if (w->laid) {
            over_by(now.hips, g.hips, 3, much);
            over_by(now.pelvis, g.pelvis, 3, much);
            over_by(now.chest, g.chest, 3, much);
            over_by(now.head, g.head, 3, much);
            for (int k = 0; k < 2; k++) {
                over_by(now.shoulder[k], g.shoulder[k], 2, much);
                if (s->stance.aims[k]) { memcpy(now.arm[k], g.arm[k], sizeof g.arm[k]); memcpy(now.wrist[k], g.wrist[k], sizeof g.wrist[k]); memcpy(now.aim[k], g.aim[k], sizeof g.aim[k]); }
            }
        }
        if (l->has_low) now.hips[2] = l->low - s->d.mid.c[2] / s->d.leg;
        bool free_[2];
        for (int k = 0; k < 2; k++) { free_[k] = !(w->laid && s->stance.aims[k]); if (free_[k] && l->swings[k]) now.arm[k][3] = l->swing[k]; }
        for (int k = 0; k < 2; k++) {
            if (!free_[k]) continue;
            if (l->reaches[k]) gesture_reach(s, &now, k, l->reach[k]);
            doll_ease(&s->d, show_side(s, k), &now, NULL);
            if (l->reaches[k]) gesture_reach(s, &now, k, l->reach[k]);
        }
        // The next goes on from here.
        if (!w->laid) told = now;
        for (int k = 0; k < 2; k++) if (free_[k]) { memcpy(told.arm[k], now.arm[k], sizeof now.arm[k]); memcpy(told.wrist[k], now.wrist[k], sizeof now.wrist[k]); memcpy(told.aim[k], now.aim[k], sizeof now.aim[k]); }
        double at = t + all.p[i].at * pace + late;
        for (size_t j = 0; j < l->steps.n; j++) {
            const SaidStep *q = &l->steps.p[j];
            int kk = show_side(s, q->k);
            float to[3];
            if (q->home) memcpy(to, home[q->k], sizeof to); else show_stood(s, kk, q->to, to);
            show_step(s, kk, at - q->long_ * pace, at, to, q->high);
        }
        for (size_t j = 0; j < l->heels.n; j++) { int kk = show_side(s, l->heels.p[j].k); show_pivot(s, kk, at, s->spot[kk][2], l->heels.p[j].v[0], EASE_SMOOTH); }
        for (size_t j = 0; j < l->air.n; j++) {
            int kk = show_side(s, l->air.p[j].k);
            const float *v = l->air.p[j].v;
            Keys had = s->s.foot[kk];
            if (!had.n || had.p[had.n - 1].t < t) show_plant(s, kk, t);
            float ankle = AT(s->d.rest, s->d.legs[kk][2]).t.c[2];
            V3 p = base_point(&s->base, v3(v[0] * s->d.half * SIDE_OF(kk), -v[1] * s->d.leg, ankle + v[2] * s->d.leg));
            score_step(m, &s->s, kk, at, doll_air(&s->d, kk, p, v[3], s->base.yaw + v[4] * SIDE_OF(kk), v[5]), EASE_SMOOTH);
        }
        if (l->has_lie) key1(m, &s->lying, at, l->lie, EASE_SMOOTH);
        show_key(s, at, &now, l->lag ? l->lag : w->lag ? w->lag : &QUIET, EASE_SMOOTH);
        for (size_t j = 0; j < l->fingers.n; j++) { const SaidFingers *q = &l->fingers.p[j]; if (!(w->laid && s->stance.aims[q->k])) show_fingers(s, q->k, at, q->pose, q->much); }
        for (size_t j = 0; j < l->events.n; j++) { const SaidEvent *q = &l->events.p[j]; show_event(s, q->name, at, q->long_ < 0. ? -1. : q->long_ * pace, show_hand(s, 1)); }
        if (l->hold && hold > 0.) { late += hold; show_key(s, at + hold, &now, &doll_TOGETHER, EASE_SMOOTH); }
    }
    *last = now;
    return all.n ? t + all.p[all.n - 1].at * pace + late : t;
}
