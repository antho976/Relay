// See match_in.h.
#include "review/match_in.h"
#include "review/measure.h"
#include <strings.h>

static const char *cm(Mem *m, float x) { return measure_text(m, measure_cm(x)); }
static const char *whole_cm(Mem *m, float x) { return measure_text(m, round(measure_cm(x))); }
/// One with few parts is not taken for whole along a part's length; of a figure a garment is by its hem, and its skin never.
typedef struct { const BodyOf *b; bool many; } Whole;
static bool parts_whole(const void *of, uint32_t part, ApartWay way) {
    const Whole *w = of;
    if (!w->b->figure) return w->many;
    const BodyKind k = AT(w->b->parts, part).kind;
    return k == BODY_SOLID || (k == BODY_CLOTH && (way == WAY_UP || way == WAY_DOWN));
}
static const char *named(Mem *m, const BodyOf *b, uint32_t part, uint32_t region) {
    const char *p = AT(b->parts, part).name;
    if (b->figure && region != UINT32_MAX && b->parts.p[part].kind == BODY_OWN && !strcasestr(p, "hair")) return AT(b->regions, region);
    return region == UINT32_MAX ? p : ask_say(m, "%s at %s", p, AT(b->regions, region));
}
/// Whose arm a place is of a figure's: 1 its left, 2 its right; 0 for none.
static int arm_of(const BodyOf *b, uint32_t region) {
    if (!b->figure || region >= b->regions.n) return 0;
    const char *n = b->regions.p[region];
    const size_t k = strlen(n);
    return strncmp(n, "upperarm", 8) && strncmp(n, "forearm", 7) && strncmp(n, "hand", 4) ? 0 : k > 1 && !strcmp(n + k - 2, "_l") ? 1 : 2;
}
static bool one_place(const ApartOff *a, const ApartOff *b) { return a->part == b->part && a->region == b->region; }
static bool before(const MatchFault *a, const MatchFault *b) { return rank(a->weight) != rank(b->weight) ? rank(a->weight) > rank(b->weight) : strcmp(a->key, b->key) < 0; }

MatchFaults match_faults(Mem *m, const ApartGround *g, const ApartKnown *k, const BodyOf *b, V3 right, float metre) {
    // What of the body the picture's left and right are.
    static const char *const SIDES[4][2] = {{"right", "left"}, {"left", "right"}, {"front", "back"}, {"back", "front"}};
    const char *const *sides = SIDES[fabsf(right.c[0]) >= fabsf(right.c[1]) ? (right.c[0] > 0.f ? 0 : 1) : right.c[1] > 0.f ? 2 : 3];
    size_t used = 0;
    for (size_t i = 0; i < b->parts.n; i++) used += b->parts.p[i].tris.n > 0;
    const Whole whole_ = {b, used >= 4};
    Flags apart = {0};
    ApartOnlys only = sides_only(m, g, k, metre, &apart);
    ApartOffs off = sides_outline(m, g, k, &apart, parts_whole, &whole_), by = {0};
    float high = sides_high(g);
    MatchFaults all = {0}, out = {0};
    // By part, then by region, each in the order it came.
    for (size_t i = 0; i < off.n; i++) {
        if (off.p[i].none) continue;
        size_t j = by.n;
        PUSH(m, by, off.p[i]);
        for (; j && (by.p[j - 1].part != off.p[i].part ? by.p[j - 1].part > off.p[i].part : by.p[j - 1].region > off.p[i].region); j--) by.p[j] = by.p[j - 1];
        by.p[j] = off.p[i];
    }
#define WEIGHT(o) (fabsf((o)->by) / metre * (float)(o)->len / (high * high) * 100.f)
#define NEW(what, w, at_, ...) PUSH(m, all, ((MatchFault){ask_say(m, "%s " what, name), w, ask_say(m, __VA_ARGS__), at_}))
    for (size_t i = 0, end; i < by.n; i = end) {
        const ApartOff *of[4] = {NULL}, *p = &by.p[i];
        for (end = i; end < by.n && one_place(p, &by.p[end]); end++) if (!of[by.p[end].way]) of[by.p[end].way] = &by.p[end];
        // How large it is in the picture, for a size to be known against.
        size_t lo[2] = {SIZE_MAX, SIZE_MAX}, hi[2] = {0, 0};
        for (size_t q = 0; q < g->w * g->h; q++) {
            if (AT(k->part, q) != p->part || (p->region != UINT32_MAX && AT(k->region, q) != p->region)) continue;
            size_t at[2] = {q % g->w, q / g->w};
            for (int c = 0; c < 2; c++) { if (at[c] < lo[c]) lo[c] = at[c]; if (at[c] + 1 > hi[c]) hi[c] = at[c] + 1; }
        }
        float size[2];
        for (int c = 0; c < 2; c++) size[c] = (float)(hi[c] > lo[c] ? hi[c] - lo[c] : 0) * metre;
        const char *name = named(m, b, p->part, p->region);
        const ApartOff *l = of[WAY_LEFT], *r = of[WAY_RIGHT], *u = of[WAY_UP], *d = of[WAY_DOWN];
        if (l && r) {
            if (l->by * r->by > 0.f) NEW("width", WEIGHT(l) + WEIGHT(r), l->len > r->len ? l->at : r->at, "%s is %s cm too %s (yours %s cm)", name, cm(m, fabsf(l->by + r->by)), l->by > 0.f ? "narrow" : "wide", cm(m, size[0]));
            else NEW("place", WEIGHT(l) + WEIGHT(r), r->at, "%s sits %s cm too far to its %s", name, cm(m, (fabsf(l->by) + fabsf(r->by)) / 2.f), sides[l->by > 0.f]);
        } else if (l || r) {
            const ApartOff *o = l ? l : r;
            NEW("side", WEIGHT(o), o->at, "%s: its %s side is %s cm too far %s", name, sides[!l], cm(m, fabsf(o->by)), o->by > 0.f ? "in" : "out");
        }
        if (u && d) {
            if (u->by * d->by > 0.f) NEW("height", WEIGHT(u) + WEIGHT(d), d->at, "%s is %s cm too %s (yours %s cm)", name, cm(m, fabsf(u->by + d->by)), u->by > 0.f ? "short" : "tall", cm(m, size[1]));
            else NEW("level", WEIGHT(u) + WEIGHT(d), d->at, "%s sits %s cm too %s", name, cm(m, (fabsf(u->by) + fabsf(d->by)) / 2.f), d->by > 0.f ? "high" : "low");
        } else if (u) NEW("top", WEIGHT(u), u->at, "%s: its top is %s cm too %s", name, cm(m, fabsf(u->by)), u->by > 0.f ? "low" : "high");
        else if (d) NEW("end", WEIGHT(d), d->at, "%s ends %s cm too %s", name, cm(m, fabsf(d->by)), d->by > 0.f ? "high" : "low");
    }
#undef NEW
#undef WEIGHT
    // An arm held another way is one thing, not the ten its outline would say.
    bool held[3] = {false};
    for (size_t i = 0; i < only.n; i++) {
        const ApartOnly *o = &only.p[i];
        const int arm = o->want ? 0 : arm_of(b, o->region);
        if (!arm || held[arm]) continue;
        held[arm] = true;
        size_t left = 0;
        for (size_t k_ = 0; k_ < all.n; k_++) {
            const size_t at = place((double)all.p[k_].at.c[1]) * g->w + place((double)all.p[k_].at.c[0]);
            if (at >= k->region.n || arm_of(b, k->region.p[at]) != arm) all.p[left++] = all.p[k_];
        }
        all.n = left;
        const char *side = arm == 1 ? "left" : "right";
        PUSH(m, all, ((MatchFault){ask_say(m, "arm %s", side), o->part_of * 60.f, ask_say(m, "its %s arm is not held as in the reference: clip and time of a nearer pose, or a clip that has it", side), o->at}));
    }
    for (size_t i = 0; i < only.n; i++) {
        const ApartOnly *o = &only.p[i];
        const char *part = o->part < b->parts.n ? b->parts.p[o->part].name : "", *at = o->region == UINT32_MAX ? "the model" : b->figure ? AT(b->regions, o->region) : o->part >= b->parts.n ? "the model" : part;
        const int arm = arm_of(b, o->region);
        if (arm && held[arm]) continue;
        const char *size = ask_say(m, "%s x %s cm", whole_cm(m, o->size.c[0]), whole_cm(m, o->size.c[1]));
        // A part's end that is long past the reference's is said as that, once.
        PUSH(m, all, ((MatchFault){o->want ? ask_say(m, "missing %s %s", at, o->colour) : ask_say(m, "extra %s %s", part, at), o->part_of * 100.f * 1.2f,
            o->want ? ask_say(m, "the reference has something %s, mostly %s, by %s, and you have nothing there", size, o->colour, at) : ask_say(m, "%s stands %s out of the reference's outline by %s", part, size, at), o->at}));
    }
    for (size_t i = 1; i < all.n; i++) { MatchFault x = all.p[i]; size_t j = i; for (; j && before(&x, &all.p[j - 1]); j--) all.p[j] = all.p[j - 1]; all.p[j] = x; }
    for (size_t i = 0; i < all.n; i++) {
        size_t j = 0;
        if (!(all.p[i].weight > 0.02f)) continue;
        while (j < out.n && strcmp(out.p[j].key, all.p[i].key)) j++;
        if (j == out.n) PUSH(m, out, all.p[i]);
    }
    return out;
}
MatchFaults match_only(Mem *m, const ApartGround *g, const ApartKnown *k, const char *const names[5]) {
    Flags apart = {0};
    MatchFaults out = {0};
    ApartOnlys only = sides_only(m, g, k, 1.f / sides_high(g), &apart);
    for (size_t i = 0; i < only.n && i < 6; i++) {
        const ApartOnly *o = &only.p[i];
        const char *size = ask_say(m, "%.0f%% x %.0f%% of its height", (double)roundf(o->size.c[0] * 100.f), (double)roundf(o->size.c[1] * 100.f)), *at = o->region < 5 ? names[o->region] : "top";
        PUSH(m, out, ((MatchFault){o->want ? ask_say(m, "missing %s %s", at, o->colour) : ask_say(m, "extra %s", at), o->part_of,
            o->want ? ask_say(m, "the reference has something %s, mostly %s, at the %s, and yours nothing there", size, o->colour, at) : ask_say(m, "yours stands %s out of the reference's outline at the %s", size, at), o->at}));
    }
    return out;
}
