// Where a picture's effects are: each put on what it is said to be on, at every moment of the picture. The C of src/render/shaped.rs.
#include "ask/draw.h"
#include <float.h>

static Text text(const char *s) { return (Text){s, strlen(s)}; }
static bool same(const char *a, const char *b) { return a && b && !strcmp(a, b); }
static const char *quoted(Mem *m, const DrawSet *all, Text t) { Text q = opts_quoted(all->kit->star, t); return ask_say(m, "%.*s", (int)q.n, q.p); }
static float share_of(float open, size_t k, size_t many) { return open * ((float)k / (float)(many - 1) - .5f); }

// ---- the places of an effect
static bool of_bone(Mem *m, const DrawSet *all, const char *name, const DrawCell *c, V3 *at) {
    bool has = false;
    const char *why;
    for (size_t i = 0; i < all->n; i++) has |= draw_joint(all->given[i].model, text(name));
    return has && draw_placed(m, all, &(MoodSpot){name, v3(0.f, 0.f, 0.f)}, c, at, NULL, &why);
}
/// The hand that is held higher.
static bool hand(Mem *m, const DrawSet *all, const DrawCell *c, V3 *at) {
    V3 l, r;
    bool has_l = of_bone(m, all, "hand_l", c, &l), has_r = of_bone(m, all, "hand_r", c, &r);
    if (has_l && has_r) *at = l.c[2] > r.c[2] + .02f ? l : r;
    else if (has_l) *at = l;
    else if (has_r) *at = r;
    return has_l || has_r;
}
static bool wick(Mem *m, const DrawSet *all, const DrawCell *c, V3 *at) {
    const char *why;
    for (size_t i = 0; i < all->n; i++) {
        const Given *g = &all->given[i];
        for (size_t k = 0; k < g->mats.n + g->model->named.n; k++) {
            const char *name = k < g->mats.n ? g->mats.p[k].name : AT(g->model->named, k - g->mats.n);
            for (const char *p = name; *p; p++) if ((p[0] | 32) == 'w' && (p[1] | 32) == 'i' && (p[2] | 32) == 'c' && (p[3] | 32) == 'k')
                return draw_placed(m, all, &(MoodSpot){name, v3(0.f, 0.f, 0.f)}, c, at, NULL, &why);
        }
    }
    return false;
}
static bool placed(Mem *m, const DrawSet *all, const FxAsk *a, const MoodSpot *s, const DrawCell *c, V3 *at, const char **why) {
    const char *w;
    if (draw_placed(m, all, s, c, at, NULL, &w)) return true;
    *why = ask_say(m, "effect %s: %s", a->name.n ? quoted(m, all, a->name) : "in effects", w);
    return false;
}
static bool places(Mem *m, const DrawSet *all, const FxAsk *a, const DrawCell *c, const DrawRound *r, V3s *out, const char **why) {
    V3 p;
    *out = (V3s){0};
#define ONE(...) do { V3 one_ = (__VA_ARGS__); PUSH(m, *out, one_); } while (0)
    if (a->path.n) {
        for (size_t i = 0; i < a->path.n; i++) { if (!placed(m, all, a, &a->path.p[i], c, &p, why)) return false; ONE(p); }
        return true;
    }
    const V3 none = v3(0.f, 0.f, 0.f);
    // A campfire burns among its logs and not on top of them, where they are no higher than it is.
    if (a->kind == FX_FLAME && same(a->like.name, "campfire")) {
        V3 lo = none, hi = v3(FLT_MAX, FLT_MAX, FLT_MAX), off = none;
        if (a->has_at && a->at.of) {
            V3s own;
            off = a->at.at;
            if (draw_part_any(m, all, text(a->at.of), c, &own)) { Box3 b = draw_box(own.p, own.n); lo = b.lo; hi = b.hi; }
        } else if (!a->has_at && r->things) { lo = r->lo; hi = r->hi; }
        if (hi.c[2] - lo.c[2] < a->size * 1.2f) { ONE(add(v3((lo.c[0] + hi.c[0]) / 2.f, (lo.c[1] + hi.c[1]) / 2.f, lo.c[2] + a->size * a->like.sunk + .01f), off)); return true; }
    }
    if (a->has_at) {
        if (!placed(m, all, a, &a->at, c, &p, why)) return false;
        ONE(p);
        if (a->has_to) { if (!placed(m, all, a, &a->to, c, &p, why)) return false; ONE(p); }
        return true;
    }
    // Told nothing: where one would look for it.
    V3 mid = mul(add(r->lo, r->hi), .5f), top = v3(mid.c[0], mid.c[1], r->hi.c[2]), to = none;
    float tall = mostf(r->hi.c[2] - r->lo.c[2], 1e-3f);
    if (a->has_to && !placed(m, all, a, &a->to, c, &to, why)) return false;
    switch ((FxKind)a->kind) {
    case FX_ORB:
        if (!r->things) ONE(v3(0.f, 0.f, a->size));
        else if (hand(m, all, c, &p)) ONE(add(p, v3(0.f, 0.f, a->size * .5f + .09f)));
        else ONE(add(top, v3(0.f, 0.f, a->size * .75f)));
        return true;
    case FX_BEAM: case FX_LIGHTNING: case FX_STREAM:
        if (!a->has_to) to = r->things ? top : none;
        ONE(add(to, v3(0.f, 0.f, r->things ? mostf(tall, 1.f) * 1.6f : 2.4f)));
        ONE(to);
        return true;
    case FX_RING: ONE(r->things ? v3(mid.c[0], mid.c[1], r->lo.c[2] + .004f) : v3(0.f, 0.f, .004f)); return true;
    // On a wick, when there is one; else on top.
    case FX_FLAME: if (!r->things) ONE(none); else if (wick(m, all, c, &p)) ONE(p); else ONE(top); return true;
    case FX_SPLASH: case FX_EXPLOSION: ONE(r->things ? v3(mid.c[0], mid.c[1], r->lo.c[2]) : none); return true;
    // Winds up round what is there.
    case FX_WATER: {
        V3 foot = r->things ? v3(mid.c[0], mid.c[1], r->lo.c[2]) : none;
        float wide_ = r->things ? mostf(mostf(r->hi.c[0] - r->lo.c[0], r->hi.c[1] - r->lo.c[1]), tall * .35f) * .62f : .45f, high = r->things ? tall : 1.4f;
        for (int i = 0; i <= 14; i++) {
            float x = (float)i / 14.f, at = x * 9.2f + 2.4f, s = sinf(at), k = cosf(at), q = wide_ * (1.08f - .25f * x);
            ONE(add(foot, v3(q * k, q * s, high * (.12f + .8f * x))));
        }
        return true;
    }
    case FX_SHIELD: case FX_AURA: ONE(r->things ? mid : v3(0.f, 0.f, a->size * .5f)); return true;
    case FX_TRAIL: {
        size_t which;
        uint32_t ends[2];
        V3 two[2];
        if (!a->on) { *why = ask_say(m, "effect %s: a trail is behind what moves: say on=\"Steel\", what a blade is made of, or the near and far end of it, at=\"hand_r\", to=\"middle_03_r\"", quoted(m, all, a->name)); return false; }
        if (!draw_ends(all, text(a->on), &which, ends)) { *why = ask_say(m, "effect %s: nothing in the picture is named %s for the trail to be behind: a thing or a material is, as \"Steel\"", quoted(m, all, a->name), quoted(m, all, text(a->on))); return false; }
        draw_points(&all->given[which], all->clips[which], c, ends, 2, two);
        ONE(two[0]);
        ONE(two[1]);
        return true;
    }
    case FX_LEAVES: case FX_PETALS: case FX_FEATHERS: case FX_ASH: case FX_SNOW: case FX_RAIN: case FX_DUST: ONE(r->things ? mid : v3(0.f, 0.f, 1.f)); return true;
    case FX_MUZZLE: if (!r->things) { ONE(none); return true; } break;
    case FX_KINDS: break;
    }
    ONE(mid);
    return true;
#undef ONE
}
/// Each effect as what it is on makes it: a torch burns on all of its rag, as far down as that goes, and not on its top alone.
FxAsks draw_rooted(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c) {
    FxAsks out = {0};
    for (size_t i = 0; i < n; i++) {
        FxAsk a = fx[i];
        for (size_t k = 0; k < all->n && a.kind == FX_FLAME && same(a.like.name, "torch") && a.has_at && a.at.of; k++) {
            V3s p;
            // Of a whole thing no one knows which part of it burns.
            if (same(all->given[k].model->name, a.at.of) || same(all->given[k].ask.of, a.at.of) || !draw_part(m, all, text(a.at.of), k, c, &p)) continue;
            Box3 b = draw_box(p.p, p.n);
            a.like.sunk = withinf((b.hi.c[2] - b.lo.c[2]) / a.size, a.like.sunk, .42f);
            break;
        }
        PUSH(m, out, a);
    }
    return out;
}

// ---- where each is at each moment
static bool one_here(Mem *m, const DrawSet *all, const FxAsk *a, const DrawCell *cell, const DrawRound *round, float open, size_t many, FxHere *out, const char **why) {
    bool lively = false, bare = !a->has_at && !round->things;
    for (size_t i = 0; i < all->n; i++) lively |= all->clips[i] >= 0 || draw_goes(&all->given[i]);
    if (a->has_at && !a->at.of) bare = true;
    if (a->has_at && a->at.of) for (size_t i = 0; i < all->n; i++) bare |= draw_joint(all->given[i].model, text(a->at.of)) && !same(all->given[i].model->name, a->at.of) && !same(all->given[i].ask.of, a->at.of);
    size_t back = a->kind == FX_TRAIL ? 28 : a->kind == FX_FLAME && lively ? 8 : 0;
    for (size_t k = 0; k < many; k++) {
        DrawCell c = k * 2 + 1 == many ? *cell : cell_at(cell, share_of(open, k, many));
        FxHere *h = &out[k];
        *h = (FxHere){.pasts = back ? back + 1 : 0, .bare = a->kind == FX_FLAME && a->like.sunk > .2f && bare};
        size_t cap = 0;
        h->past = mem_grow(m, NULL, &cap, back + 1, sizeof *h->past);
        for (size_t i = 0; i < h->pasts; i++) {
            // The cell's own turn goes on from where the moment has it, as the Rust's `at` does of one that is off already.
            DrawCell was = cell_at(&c, c.off - a->seconds * (float)i / (float)back);
            if (!places(m, all, a, &was, round, &h->past[i], why)) return false;
        }
        if (!places(m, all, a, &c, round, &h->at, why)) return false;
    }
    if (a->kind != FX_TRAIL || !a->on) return true;
    // Of the two ends of a thing, the one that goes farther is the far one: a sword is held by the other.
    // (With less than two places it has no ends; the Rust stops there.)
    for (size_t k = 0; k < many; k++) for (size_t i = 0; i < out[k].pasts; i++) if (out[k].past[i].n < 2) return true;
    float gone[2] = {-0.f, -0.f};
    for (int e = 0; e < 2; e++) for (size_t k = 0; k < many; k++) for (size_t i = 0; i + 1 < out[k].pasts; i++) gone[e] += len(sub(AT(out[k].past[i + 1], e), AT(out[k].past[i], e)));
    if (!(gone[0] > gone[1])) return true;
    for (size_t k = 0; k < many; k++) for (size_t i = 0; i <= out[k].pasts; i++) {
        V3s *l = i < out[k].pasts ? &out[k].past[i] : &out[k].at;
        for (size_t x = 0; x < l->n / 2; x++) { V3 t = AT(*l, x); AT(*l, x) = AT(*l, l->n - 1 - x); AT(*l, l->n - 1 - x) = t; }
    }
    return true;
}
bool draw_here(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, float open, FxHere **out, size_t *many, const char **why) {
    size_t cap = 0;
    *many = open > 0.f ? 3 : 1;
    *out = mem_grow(m, NULL, &cap, n * *many + 1, sizeof **out);
    for (size_t i = 0; i < n; i++) if (!one_here(m, all, &fx[i], c, round, open, *many, *out + i * *many, why)) return false;
    return true;
}
bool draw_fires(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, DrawFires *out, const char **why) {
    *out = (DrawFires){0};
    for (size_t i = 0; i < n; i++) {
        const FxAsk *a = &fx[i];
        FxHere h;
        if (a->kind != FX_FLAME || !(a->like.churn > 0.f)) continue;
        if (!one_here(m, all, a, c, round, 0.f, 1, &h, why)) return false;
        for (size_t k = 0; k < h.at.n; k++) PUSH(m, *out, (DrawFire){h.at.p[k], a->size, (a->like.base + a->like.slim) * a->wide * a->size});
    }
    return true;
}
/// What of an effect the camera is to have in its picture: its places, and how far it reaches round them.
void draw_reach(Mem *m, const FxAsk *a, const FxHere *h, bool alone, V3s *out) {
    FxKind k = (FxKind)a->kind;
    float r = a->size;
    if (fx_flies(k)) { if (!alone) return; r = a->has_at ? a->wide : .8f; }
    if (k == FX_ORB) r = a->size * .72f;
    if (k == FX_MUZZLE) r = a->size * (alone ? 1.1f : .5f);
    if (k == FX_RING || k == FX_SHIELD) r = a->size * .57f;
    if (k == FX_TRAIL) r = .02f;
    if (k == FX_AURA) r = 0.f;
    // They may come from far out of the picture.
    if ((k == FX_BEAM || k == FX_LIGHTNING || k == FX_STREAM) && !alone) return;
    if (k == FX_EXPLOSION || k == FX_SPLASH || k == FX_FLAME) {
        // From something that blows up the picture steps back; alone it has all of its cloud in it. A flame stands on its place.
        float z = a->size * .72f;
        if (k == FX_EXPLOSION) { r = a->size * .58f; z = a->size * (alone ? 1.15f : .8f); }
        if (k == FX_SPLASH) { r = a->size * .8f; z = a->size * .95f; }        // its highest fingers and what they let go
        if (k == FX_FLAME) { r = (a->like.base + a->like.slim) * a->wide * a->size * 1.2f; z = a->size * (a->smoke > 0.f && alone ? 2.6f : 1.12f); }
        const V3 o[6] = {v3(r, 0.f, 0.f), v3(-r, 0.f, 0.f), v3(0.f, r, 0.f), v3(0.f, -r, 0.f), v3(0.f, 0.f, z), v3(0.f, 0.f, -.1f * a->size)};
        for (size_t i = 0; i < h->at.n; i++) for (size_t j = 0; j < (k == FX_FLAME ? 6u : 5u); j++) PUSH(m, *out, add(h->at.p[i], o[j]));
        return;
    }
    for (size_t i = 0; i <= h->pasts; i++) {
        const V3s *l = i ? &h->past[i - 1] : &h->at;
        for (size_t j = 0; j < l->n; j++) for (int e = 0; e < 6; e++) { V3 q = l->p[j]; q.c[e / 2] += e % 2 == 0 ? r : -r; PUSH(m, *out, q); }
    }
}
static bool in_picture(const Eye *eye, V3 p) {
    float at[2];
    if (!(dot(sub(p, eye->at), eye->back) < 0.f)) return false;
    eye_see(eye, p, at);
    return at[0] >= 0.f && at[0] <= 1.f && at[1] >= 0.f && at[1] <= 1.f;
}
/// Whether the eye sees some of it: a place of it, or one on its way.
bool draw_in_view(const FxAsk *a, const FxHere *h, const Eye *eye) {
    static const float ups[3] = {0.f, .3f, .6f};
    if (fx_flies((FxKind)a->kind)) return false;
    for (size_t i = 0; i < h->at.n; i++) for (int k = 0; k < 3; k++) if (in_picture(eye, add(h->at.p[i], v3(0.f, 0.f, ups[k] * a->size)))) return true;
    for (size_t i = 0; i + 1 < h->at.n; i++) for (int k = 1; k < 16; k++) if (in_picture(eye, add(h->at.p[i], mul(sub(h->at.p[i + 1], h->at.p[i]), (float)k / 16.f)))) return true;
    return false;
}

// ---- made
/// Points all over what an aura is on, no farther apart than `least`.
static bool body(Mem *m, const DrawSet *all, const FxAsk *a, const DrawCell *c, float least, V3s *out, const char **why) {
    V3s t = {0};
    *out = (V3s){0};
    if (a->kind != FX_AURA) return true;
    if (a->on) {
        if (!draw_part_any(m, all, text(a->on), c, &t)) { *why = ask_say(m, "effect %s: nothing in the picture is named %s for the aura to be on: a thing or a material is", quoted(m, all, a->name), quoted(m, all, text(a->on))); return false; }
    } else {
        if (!all->n) { *why = "an aura is on something: give the picture an `of` too"; return false; }
        if (!draw_part(m, all, text(all->given[0].model->name), 0, c, &t)) return true;
    }
    for (size_t i = 0; i + 3 <= t.n; i += 3) {
        const V3 *p = &t.p[i];
        float far = 0.f;
        for (int k = 0; k < 3; k++) far = mostf(far, len(sub(p[k], p[(k + 1) % 3])));
        size_t many = place((double)ceilf(far / least));
        many = many < 1 ? 1 : many > 40 ? 40 : many;
        for (size_t x = 0; x <= many; x++) for (size_t y = 0; y <= many - x; y++) {
            float u = (float)x / (float)many, v = (float)y / (float)many;
            PUSH(m, *out, add(mul(p[0], 1.f - u - v), add(mul(p[1], u), mul(p[2], v))));
        }
    }
    return true;
}
/// The second it is. A thing shown at a time of its clip has its effects as they are then.
static float clock_(const DrawSet *all, const DrawCell *c) {
    float t = 0.f;
    for (size_t i = 0; i < all->n; i++) t = mostf(t, all->given[i].ask.time);
    return cell_now(c) + t;
}
/// Those that are things and no light, at each of so many moments of a picture. `eye` sees all of it, `across` pixels wide.
bool draw_solids(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, float open, size_t many, const Eye *eye, uint32_t across, unsigned threads, FxSolids *out, const char **why) {
    Floats offs = {0};
    *out = (FxSolids){0};
    for (size_t k = 0; k < many; k++) PUSH(m, offs, many < 2 ? 0.f : share_of(open, k, many));
    for (size_t i = 0; i < n; i++) {
        FxHere *here;
        size_t moments;
        FxSolid s;
        if (!fx_faced((FxKind)fx[i].kind)) continue;
        if (!draw_here(m, all, &fx[i], 1, c, round, open, &here, &moments, why)) return false;
        FxNow now = {.ask = &fx[i], .time = clock_(all, c), .open = open, .here = here, .moments = moments, .eye = eye, .across = across, .exposure = 1.f, .threads = threads};
        if (fx_solid(m, &now, offs.p, offs.n, &s)) PUSH(m, *out, s);
    }
    return true;
}
static float fire_worth(const void *of, V3 p, const V3 *n) { return flame_worth(of, p, n); }
static bool fire_aim(const void *of, V3 p, V2 u, Aim *out) { return flame_aim(of, p, u.c, out); }
/// All of them as light in the air, for one picture.
bool draw_glows(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, float open, const Eye *eye, uint32_t across, const Eye *whole, uint32_t whole_across, float exposure, bool film, unsigned threads, Lamps *lights, FxGlows **out, const char **why) {
    LIST(FxGlow, Made);
    Made made = {0};
    *out = NULL;
    for (size_t i = 0; i < n; i++) {
        const FxAsk *a = &fx[i];
        FxHere *here;
        size_t moments;
        V3s on;
        // A splash is both: water, and what of it is torn so finely that it is white.
        if (fx_faced((FxKind)a->kind) && !(a->kind == FX_SPLASH && (a->sparks > 0.f || a->rings > 0))) continue;
        if (!draw_here(m, all, a, 1, c, round, open, &here, &moments, why) || !body(m, all, a, c, a->size / 8.f, &on, why)) return false;
        // How many there are in the air goes by all of the picture, whatever part of it is drawn.
        bool flies = fx_flies((FxKind)a->kind);
        FxNow now = {.ask = a, .time = clock_(all, c), .open = open, .here = here, .moments = moments, .body = on, .eye = flies ? whole : eye, .across = flies ? whole_across : across, .exposure = exposure, .film = film, .threads = threads};
        PUSH(m, made, fx_made(m, &now));
    }
    if (!made.n) return true;
    FxFlames flames = {0};
    *out = fx_glows(m, made.p, made.n, eye, across, lights->n, 30, threads, &flames);
    for (size_t i = 0; i < flames.n; i++) PUSH(m, *lights, light_fire(&(LampFire){flames.p[i], flames.p[i]->glow, fire_worth, fire_aim}));
    return true;
}
/// How long all of it takes to be as it was, for a film that is not told how long to be.
bool draw_lasts(const FxAsk *fx, size_t n, float *out) {
    for (size_t i = 0; i < n; i++) *out = i ? mostf(*out, fx[i].round) : fx[i].round;
    return n > 0;
}
