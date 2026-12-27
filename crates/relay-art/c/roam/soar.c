#include "roam/aloft.h"

// A beast on its own wings.
static inline float ease(float x) { return soft01f(clamp01f(x)); }
typedef struct { size_t of[3]; bool fore; } FlyLeg;
LIST(FlyLeg, FlyLegs);
/// How it is at one moment in the air: how high, how pitched and banked, where in its wings' beat, how far they beat, how far shut they are, and
/// how far its legs are drawn up.
typedef struct { float up, pitch, bank, beat, wide, shut, tuck, crouch; } Soar;
static Pose moment(Mem *m, const Gear *g, const Figure *f, size_t pelvis, FlyLegs legs, float size, const Soar *a) {
    Pose p = rig_rest(m, f);
#define GIVE(j, q) member_give(g->rest, p, j, q)
#define X(d) turn_by(XWAY, d)
#define Y(d) turn_by(YWAY, d)
#define Z(d) turn_by(ZWAY, d)
    if (pelvis == NO_BONE) return p;
    const size_t on = AT(f->joints, pelvis).parent;
    // It rises as the wings come down, a little after them.
    const float heave = -0.055f * size * cosf(a->beat - 0.5f) * a->wide;
    AT(p, pelvis).t = add(f->joints.p[pelvis].rest.t, quat_turn(quat_inv(on == NO_BONE ? STILL : AT(g->rest, on).r), v3(0.f, 0.f, a->up + heave - a->crouch * 0.16f * size)));
    GIVE(pelvis, quat_mul(Y(a->bank), X(-a->pitch + 2.5f * cosf(a->beat - 0.9f) * a->wide)));
    float n = (float)(g->spine.n ? g->spine.n : 1);
    for (size_t k = 0; k < g->spine.n; k++) GIVE(g->spine.p[k], X(-3.5f * cosf(a->beat - 0.7f) * a->wide / n));
    n = (float)(g->neck.n ? g->neck.n : 1);
    for (size_t k = 0; k < g->neck.n; k++) GIVE(g->neck.p[k], quat_mul(Z(-a->bank * 0.25f / n), X((14.f * a->tuck + a->pitch * 0.5f + 5.f * cosf(a->beat - 1.1f - 0.25f * (float)k) * a->wide) / n)));
    if (g->head != NO_BONE) GIVE(g->head, X(-8.f * a->tuck + a->pitch * 0.4f - 3.f * cosf(a->beat - 1.6f) * a->wide));
    n = (float)(g->tail.n ? g->tail.n : 1);
    for (size_t k = 0; k < g->tail.n; k++) { const float late = a->beat - 0.8f - 0.55f * (float)k; GIVE(g->tail.p[k], quat_mul(Z(-a->bank * 0.35f / n), X((-6.f * a->tuck - a->pitch * 0.4f + 20.f * cosf(late) * a->wide) / n))); }
    // Down in a strong slow sweep; up drawn in and quick.
    const float down = sinf(a->beat), open = 1.f - a->shut;
    for (size_t i = 0; i < g->wings.n; i++) {
        const Wing *w = &g->wings.p[i];
        const float shut = clamp01f(a->shut + (1.f - a->shut) * a->wide * 0.30f * mostf(-down, 0.f));
        AT(p, w->j).r = quat_slerp(AT(f->joints, w->j).rest.r, w->folded, shut);
        // -1 at the top of the beat, 1 at its foot.
#define LATE(x) (-cosf(a->beat - (x)))
        Quat q;
        if (w->part == WING_UPPER) q = quat_mul(Y(w->side * open * (24.f + 44.f * a->wide * LATE(0.f))), X(-7.f * down * a->wide * open));
        else if (w->part == WING_FORE) q = Y(w->side * open * a->wide * 15.f * LATE(0.55f));
        else if (w->part == WING_FINGER) q = Y(w->side * open * a->wide * 9.f * LATE(0.95f));
        else q = Y(w->side * open * a->wide * 10.f * LATE(1.35f));
        GIVE(w->j, q);
    }
    // Forefeet folded under the chest, hind feet trailing.
    Pose at = rig_where(m, f, p);
#define REST(k) AT(g->rest, l->of[k]).t
    for (size_t i = 0; i < legs.n; i++) {
        const FlyLeg *l = &legs.p[i];
        const V3 hip = AT(at, l->of[0]).t, stood = REST(2);
        const float long_ = len(sub(REST(0), REST(1))) + len(sub(REST(1), REST(2))), side = REST(2).c[0] - REST(0).c[0], sway = 0.03f * cosf(a->beat - (l->fore ? 1.2f : 1.8f)) * a->wide, far = long_ * (l->fore ? 0.62f : 0.86f);
        const V3 way = unit(l->fore ? v3(0.10f * signf(side), 0.10f + sway, -1.f) : v3(0.12f * signf(side), 0.85f + sway, -0.62f));
        V3 to;
        for (int k = 0; k < 3; k++) { to.c[k] = hip.c[k] + way.c[k] * far; to.c[k] = stood.c[k] + (to.c[k] - stood.c[k]) * a->tuck; }
        member_bend(f, p, l->of, to, NULL, 1.f, 0.f);
        member_turned(f, p, l->of[2], quat_norm(quat_mul(X(a->tuck * (l->fore ? 62.f : 74.f)), AT(g->rest, l->of[2]).r)), 1.f);
    }
    return p;
}
typedef enum { HOVER, FLAP, GLIDE, TAKE_OFF, LANDS } Flies;
static const char *plain32(Mem *m, float x) {                               // as `{}` writes it
    char t[REAL_ROOM];
    size_t n = real32_text(x, t);
    if (n > 2 && t[n - 1] == '0' && t[n - 2] == '.') n -= 2;
    return rig_words(m, "%.*s", (int)n, t);
}
bool soar_fly(Mem *m, const Figure *f, Clip *c, const RRoam *r, bool fresh, const char **why) {
    static const char *const FLIES[5] = {"hover", "flap", "glide", "take_off", "land"}, *const FEET[4] = {"forefoot_l", "forefoot_r", "foot_l", "foot_r"};
    const Gear g = wings_new(m, f);
    const char *said = member_text(m, r->part);
    if (!strcmp(said, "forward")) said = "flap";
    int is = -1;
    for (int i = 0; i < 5; i++) if (!strcmp(said, FLIES[i])) is = i;
    const char *word = rig_quoted(m, said);
    if (is < 0) { *why = rig_words(m, "fly(%s) is for a person's body; a beast's has hover, flap, glide, take_off, land", word); return false; }
    const Flies what = (Flies)is;
    if (!g.wings.n) { *why = "fly() beats wings: this body has no bones named wing_01_l, wing_02_l and on; beast(\"dragon\") and beast(\"wyvern\") have them"; return false; }
    const Words names = moved_plains(m, f);
    FlyLegs legs = {0};
    for (int i = 0; i < 4; i++) {
        // One whose arms are its wings has none before.
        FlyLeg l = {.fore = i < 2};
        const size_t j = member_find(names, FEET[i]), mid = j == NO_BONE ? NO_BONE : AT(f->joints, j).parent, top = mid == NO_BONE ? NO_BONE : AT(f->joints, mid).parent;
        if (j == NO_BONE && l.fore) continue;
        if (j == NO_BONE) { *why = rig_words(m, "fly() found no %s", FEET[i]); return false; }
        if (top == NO_BONE) { *why = "a foot needs a leg"; return false; }
        l.of[0] = top; l.of[1] = mid; l.of[2] = j;
        PUSH(m, legs, l);
    }
    const size_t pelvis = member_find(names, "pelvis");
    if (pelvis == NO_BONE) { *why = "fly() found no pelvis"; return false; }
    const float size = AT(g.rest, pelvis).t.c[2] / 0.85f, slow = sqrtf(withinf(size / 0.8f, 0.1f, 6.f));
    const bool once = what == TAKE_OFF || what == LANDS;
    if (once == c->looped) { *why = rig_words(m, once ? "fly(%s) is done once: clip(…) without loop=True" : "fly(%s) goes round and round: clip(…, loop=True); \"take_off\" and \"land\" are done once", word); return false; }
    const float beat = 0.62f * slow, usual = what == HOVER ? 2.f * beat * 1.05f : what == FLAP ? 2.f * beat : what == GLIDE ? 3.6f * slow : 1.5f * slow, end = (float)(r->seconds.is ? r->seconds.v : (double)usual);
    if (!(end >= 0.3f * slow && end <= 20.f)) { *why = rig_words(m, "fly(%s) takes %.1f to 20 seconds of this body, not %.2f", word, (double)(0.3f * slow), (double)end); return false; }
    const float speed = what == FLAP ? (float)(r->speed.is ? r->speed.v : (double)(9.f * slow)) : what == GLIDE ? (float)(r->speed.is ? r->speed.v : (double)(11.f * slow)) : 0.f;
    const float bank = -(float)(r->bank.is ? r->bank.v : 0.), high = r->high.is ? (float)r->high.v : 1.6f * size;
    if (!(high >= 0.2f * size && high <= 30.f * size)) { *why = rig_words(m, "fly(%s): `high` is %.1f to %.0f metres for this body, not %s", word, (double)(0.2f * size), (double)(30.f * size), plain32(m, high)); return false; }
    const float beats = mostf(roundf(end / ((what == HOVER ? 1.05f : 1.f) * beat)), 1.f);
    const size_t n = place((double)roundf(end * c->fps)) + 1, base = fresh ? 0 : c->frames.n - 1;
    Trs root = TRS_HERE;
    if (!fresh && c->frames.n) { root = trs_from(&AT(c->frames.p[c->frames.n - 1], 0), &AT(f->joints, 0).rest); root.s = v3(1.f, 1.f, 1.f); }
    Poses frames = {0};
    for (size_t i = 0; i < base; i++) PUSH(m, frames, c->frames.p[i]);
    for (size_t i = 0; i < n; i++) {
        float u = (float)i / (float)(n - 1);
        const float on = u;
        Soar a;
        if (what == GLIDE) a = (Soar){0.03f * size * sinf(u * TAUf), 1.5f * sinf(u * TAUf + 1.f), bank + 2.5f * sinf(u * TAUf + 0.4f), u * TAUf, 0.06f, 0.04f, 1.f, 0.f};
        else if (what == HOVER) a = (Soar){0.f, 26.f, bank, u * beats * TAUf, 1.f, 0.f, 0.8f, 0.f};
        else if (what == FLAP) a = (Soar){0.f, 3.f, bank, u * beats * TAUf, 0.9f, 0.f, 1.f, 0.f};
        else {
            // Down with the wings up, off with their first beat; landing is that turned round, with softer legs.
            const float off = 0.40f;
            if (what == LANDS) u = 1.f - u;
            const float gone = mostf((u - off) / (1.f - off), 0.f);
            a = (Soar){high * ease(powf(gone, 0.85f)), 26.f * ease((u - 0.25f) / 0.35f), 0.f, (u - off) / (1.f - off) * TAUf * (u > off ? 2.f : 0.001f), ease((u - 0.12f) / 0.24f), 1.f - ease((u - 0.02f) / 0.32f), 0.8f * ease((gone - 0.06f) / 0.5f), ease(u / 0.26f) * (1.f - ease((u - 0.30f) / 0.10f))};
        }
        Pose p = moment(m, &g, f, pelvis, legs, size, &a);
        const Trs by = trs_at(r->travel ? v3(0.f, -speed * on * end, 0.f) : v3(0.f, 0.f, 0.f)), go = trs_then(&root, &by);
        AT(p, 0) = trs_then(&go, &AT(p, 0));
        PUSH(m, frames, p);
    }
    if (c->looped && !r->travel) frames.p[frames.n - 1] = member_copy(m, frames.p[base]);
    const float begin = (float)base / c->fps;
    c->frames = frames;
    c->roam.goes = r->travel ? v3(0.f, 0.f, 0.f) : v3(0.f, -speed * end, 0.f);
    ADDED(m, c->roam.borne, (BorneTime){(what == TAKE_OFF ? 0.40f * end : 0.f) + begin, (what == LANDS ? 0.60f * end : end) + begin, BORNE_AIR});
#define SAY(name, t) ADDED(m, c->events, (Event){name, begin + (t), -1.f, NULL})
    if (what == TAKE_OFF) SAY("takeoff", 0.40f * end);
    if (what == LANDS) SAY("footstep", 0.60f * end);
    if (!once && what != GLIDE) for (size_t i = 0; i < place((double)beats); i++) SAY("flap", ((float)i + 0.25f) / beats * end);
    if (c->morphs.n) {
        const Floats last = c->morphs.p[c->morphs.n - 1];
        FloatsList all = {0};
        for (size_t i = 0; i < base + n; i++) PUSH(m, all, i < c->morphs.n ? c->morphs.p[i] : last);
        c->morphs = member_faces(m, all);
    }
    return true;
}
