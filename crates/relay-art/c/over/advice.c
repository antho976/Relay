// What to write instead, by what the thing is that a finding is about: the word that gives a shirt more room is none a plate has, and a skirt
// that hangs on the legs' bones wants neither. src/rig/advice.rs in C.
#include "over/in.h"

/// A point down there: its part and where it is, to the bit, and which corner it is.
typedef struct { uint32_t part, at[3], corner; } Spot;
LIST(Spot, Spots);
static int spot_cmp(const Spot *a, const Spot *b) {
    if (a->part != b->part) return a->part < b->part ? -1 : 1;
    for (int k = 0; k < 3; k++) if (a->at[k] != b->at[k]) return a->at[k] < b->at[k] ? -1 : 1;
    return 0;
}
static int by_spot(const void *a, const void *b) { int o = spot_cmp(a, b); const Spot *x = a, *y = b; return o ? o : (x->corner > y->corner) - (x->corner < y->corner); }
static uint32_t top(Ids up, uint32_t i) { while (AT(up, i) != i) { up.p[i] = AT(up, up.p[i]); i = up.p[i]; } return i; }
AdviceHows advice_hows(Mem *m, const Figure *f) {
    AdviceHows out = {0};
    Ids part = dress_layer(&f->mesh, "part"), plate = dress_layer(&f->mesh, "plate"), worn = dress_layer(&f->mesh, "worn"), swing = dress_layer(&f->mesh, "swing");
    if (!part.n) return out;
    size_t n = 0;
    for (size_t t = 0; t < part.n; t++) n = n > (size_t)part.p[t] + 1 ? n : (size_t)part.p[t] + 1;
    SIZED(m, out, n);
    FILL(out, ON_OTHER);
    // Lower than half way down the thighs trousers are two: a leg of them may lie over the middle there, and is one piece with no other.
    Pose g = rig_stands(m, f);
    size_t thigh = rig_joint(f, "thigh_l"), calf = rig_joint(f, "calf_l");
    float low = -FLT_MAX, wide = 0.f;
    if (thigh != NO_BONE && calf != NO_BONE) { V3 a = AT(g, thigh).t, b = AT(g, calf).t; low = (a.c[2] + b.c[2]) / 2.f; wide = fabsf(a.c[0] + b.c[0]) / 4.f; }
    // The points down there by where they are, a seam's as one, and which hang together.
    Spots spots = {0};
    Tris tris = dress_tris(m, &f->mesh);
    for (size_t t = 0; t < tris.n; t++) {
        uint32_t p = AT(part, t);
        AdviceHow *o = &AT(out, p);
        if (plate.n && AT(plate, t) > 0) { *o = ON_PLATE; continue; }
        if (*o == ON_PLATE) continue;
        if (p >= f->dress && p - f->dress < f->cut) { *o = ON_SKIN; continue; }
        if (swing.n && AT(swing, t) > 0) { *o = ON_SWINGS; continue; }
        if (!worn.n || AT(worn, t) == 0) continue;
        *o = ON_CLOTH;
        Tri3 at = tri_at(f->mesh.at, tris.p[t]);
        if (at.p[0].c[2] >= low || at.p[1].c[2] >= low || at.p[2].c[2] >= low) continue;
        for (int k = 0; k < 3; k++) { Spot s = {.part = p, .corner = (uint32_t)spots.n}; memcpy(s.at, at.p[k].c, sizeof s.at); PUSH(m, spots, s); }
    }
    if (!spots.n) return out;
    Ids up = {0};
    Floats x = {0}, lo = {0}, hi = {0};
    SIZED(m, up, spots.n); SIZED(m, x, spots.n); ZEROES(m, lo, spots.n); ZEROES(m, hi, spots.n);
    for (size_t i = 0; i < up.n; i++) { up.p[i] = (uint32_t)(i - i % 3); memcpy(&x.p[i], &spots.p[i].at[0], 4); }
    qsort(spots.p, spots.n, sizeof *spots.p, by_spot);
    for (size_t i = 1; i < spots.n; i++) if (!spot_cmp(&spots.p[i - 1], &spots.p[i])) { uint32_t a = top(up, spots.p[i - 1].corner), b = top(up, spots.p[i].corner); up.p[a] = b; }
    // A skirt goes across before both legs or behind them: one piece of it is half as far out as the middle of a thigh to either side.
    for (uint32_t i = 0; i < up.n; i++) { uint32_t r = top(up, i); lo.p[r] = leastf(lo.p[r], x.p[i]); hi.p[r] = mostf(hi.p[r], x.p[i]); }
    for (size_t i = 0; i < spots.n; i++) { uint32_t r = spots.p[i].corner; if (up.p[r] == r && AT(out, spots.p[i].part) == ON_CLOTH && lo.p[r] < -wide && hi.p[r] > wide) out.p[spots.p[i].part] = ON_SKIRT; }
    return out;
}
AdviceHow advice_how(Mem *m, const Figure *f, const char *name) {
    Ids part = dress_layer(&f->mesh, "part"), mats = dress_layer(&f->mesh, "mat"), named = f->named.n ? dress_layer(&f->mesh, "named") : (Ids){0};
    for (size_t t = 0; t < part.n; t++) {
        const char *is = NULL;
        if (part.p[t] < f->parts.n && f->parts.p[part.p[t]][0]) is = f->parts.p[part.p[t]];
        else if (named.n && AT(named, t) < f->named.n) is = f->named.p[named.p[t]];
        else if (mats.n && AT(mats, t) < f->mats.n) is = f->mats.p[mats.p[t]];
        if (is && !strcmp(is, name)) return ({ AdviceHows all = advice_hows(m, f); AT(all, part.p[t]); });
    }
    return ON_OTHER;
}

static const char HANGS_ON[] = "it goes round both legs and hangs on the legs' own bones: f.add(it, mat, swing=True) hangs it from the hips on bones of its own";
/// More room for what something came through.
const char *advice_room(Mem *m, AdviceHow h, const char *name) {
    switch (h) {
        case ON_PLATE: {
            const char *q = rig_quoted(m, name);
            return rig_words(m, "it is stiff, and what is under it bends: more out= (f.armor(.., out=.014) for all; for this one without=[%s] there, then f.plate(%s, mat, out=..)), a thinner thing under it, or a clip that bends the body less there", q, q);
        }
        case ON_SKIN: return "more out= on what is over it, less on what is under, or a clip that bends the body less there";
        case ON_SKIRT: return HANGS_ON;
        case ON_SWINGS: return "a wider cut (skirt=, ease=) or a heavier fabric= (\"wool\"): less swing= holds it to where the legs come through";
        case ON_CLOTH: case ON_OTHER: default: return "give the outer one more room (ease=), or a clip that bends the body less there";
    }
}
/// What was drawn out until it came apart. `twisted`: the figure has `twist()` already.
const char *advice_torn(Mem *m, AdviceHow h, bool twisted) {
    const char *twist = twisted ? "" : "f.twist() before it is made, ";
    switch (h) {
        case ON_SKIRT: return HANGS_ON;
        case ON_PLATE: return "a strap or a lame of it goes from one plate to another that moves away: straps=False on that piece, or bend that joint less";
        case ON_SKIN: return rig_words(m, "it is cut from the skin and goes as that does: %ssoft= higher, or bend that joint less", twist);
        case ON_SWINGS: return "it swings through itself, or what is under it comes through: a thicker fabric= (\"felt\", \"wool\"), less swing= (.3) or another skirt=, one of them at a time";
        case ON_CLOTH: case ON_OTHER: default: return rig_words(m, "it is held by bones that part there: %smore room (ease=), a finer one (tris=), or swing= for what hangs below the hips", twist);
    }
}
/// A joint that turns further than its skin follows.
const char *advice_skin(Mem *m, bool twisted, const char *more) {
    return twisted ? rig_words(m, "a joint is bent further than the skin follows: %sbend it less in that clip", more) : rig_words(m, "a joint is bent further than the skin follows: f.twist() before done(), %sor bend it less", more);
}
