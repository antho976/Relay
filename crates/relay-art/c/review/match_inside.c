// See match_in.h.
#include "review/match_in.h"

/// A colour one has more of: whose, its shares there and in the other, and what shade of it.
typedef struct { bool own; const char *word; float by, s, o; const char *shade; } Tint;
typedef struct { const char *name; float area, colour, detail; Tint says[2]; size_t n; bool fine; float times; size_t band; } Zone;
LIST(Zone, Zones);
/// What is off alike in several regions: how much it is worth, and each with its numbers.
typedef struct { const char *name; float s, o; } Share;
LIST(Share, Shares);
typedef struct { const char *want, *own; size_t key; float worth; Shares at; } Alike;
LIST(Alike, Alikes);
typedef struct { float worth; const char *text; } Line;
LIST(Line, Lines);

static float middle(Mem *m, const V3s *v, const Ids *at) {
    Floats l = {0};
    SIZED(m, l, at->n);
    for (size_t i = 0; i < at->n; i++) l.p[i] = AT(*v, at->p[i]).c[0];
    subject_sort(m, &l);
    return l.n ? l.p[l.n / 2] : 0.5f;
}
static bool mean(const Floats *v, const Ids *at, float *out) {
    float s = 0.f, n = 0.f;
    for (size_t i = 0; i < at->n; i++) { float x = AT(*v, at->p[i]); if (isfinite(x)) { s += x; n += 1.f; } }
    *out = s / n;
    return !(n < 40.f);
}
/// Whether a name is a side's, and there is the other side's: then `l/r` once for both.
static const char *other_side(Mem *m, const char *n) {
    size_t k = strlen(n);
    return k < 2 || n[k - 2] != '_' || (n[k - 1] != 'l' && n[k - 1] != 'r') ? NULL : ask_say(m, "%.*s%c", (int)(k - 1), n, n[k - 1] == 'l' ? 'r' : 'l');
}
/// Names of places, a pair of sides as one: "thighs, chest".
static const char *both_sides(Mem *m, const Shares *all) {
    BodyNames out = {0};
    const char *say = "";
    for (size_t i = 0; i < all->n; i++) {
        const char *n = all->p[i].name, *o = other_side(m, n);
        size_t j = 0;
        while (o && j < all->n && strcmp(all->p[j].name, o)) j++;
        if (!o || j == all->n) { PUSH(m, out, n); continue; }
        n = ask_say(m, "%.*s_l/r", (int)strlen(n) - 2, n);
        for (j = 0; j < out.n && strcmp(out.p[j], n); j++) {}
        if (j == out.n) PUSH(m, out, n);
    }
    for (size_t i = 0; i < out.n; i++) say = ask_say(m, "%s%s%s", say, i ? ", " : "", out.p[i]);
    return say;
}
static const char *plain_word(const char *w) { while (!strncmp(w, "dark ", 5)) w += 5; return w; }
/// The one of a key, put where the alphabet has it if there is none.
static Alike *alike_of(Mem *m, Alikes *all, const char *want, const char *own, size_t key) {
    size_t i = 0;
    for (; i < all->n; i++) {
        const Alike *a = &all->p[i];
        int c = strcmp(a->want, want);
        if (!c) c = strcmp(a->own, own);
        if (!c) c = a->key < key ? -1 : a->key > key;
        if (!c) return &all->p[i];
        if (c > 0) break;
    }
    PUSH(m, *all, ((Alike){0}));
    for (size_t j = all->n - 1; j > i; j--) all->p[j] = all->p[j - 1];
    all->p[i] = (Alike){.want = want, .own = own, .key = key};
    return &all->p[i];
}
static void tints(Mem *m, const V3s *want, const V3s *mine, Zone *z) {
    for (int own = 0; own < 2; own++) {
        const V3s *x = own ? mine : want, *y = own ? want : mine;
        ApartColours few = sides_colours(m, x, 4);
        bool is = false;
        V3 c = {{0.f}};
        float s = 0.f, o = 0.f;
        // Of two as far apart the last.
        for (size_t i = 0; i < few.n; i++) {
            float a = sides_share(x, few.p[i].lab), b = sides_share(y, few.p[i].lab);
            if (a > 0.1f && a - b > 0.16f && (!is || rank(a - b) >= rank(s - o))) { is = true; c = few.p[i].lab; s = a; o = b; }
        }
        if (!is) continue;
        Tint t = {.own = own, .word = sides_called(c), .by = s - o, .s = roundf(s * 100.f), .o = roundf(o * 100.f)};
        // The other has as much of a colour of that name: a shade of it is what differs.
        V3s kin = {0};
        for (size_t i = 0; i < y->n; i++) if (!strcmp(sides_called(y->p[i]), t.word) || sides_like(y->p[i], c)) PUSH(m, kin, y->p[i]);
        if ((float)kin.n > (float)y->n * t.s / 100.f * 0.6f) {
            t.by *= 0.5f;
            if (own || !(t.shade = sides_shade(m, sides_blend(kin.p, kin.n), c))) continue;
        }
        SPOT(z->says, z->n) = t;
        z->n++;
    }
}
static bool zone_of(Mem *m, const ApartGround *g, const Ids *zone, uint32_t is, const V3s *mine, const Floats dw[3], const Floats dm[3], float total, Zone *z) {
    static const float HEAVY[3] = {1.2f, 1.f, 0.8f};
    Ids a = {0}, b = {0};
    V3s pa = {0}, pb = {0};
    for (size_t i = 0; i < g->w * g->h; i++) if (AT(*zone, i) == is) { if (g->want.on.p[i]) { PUSH(m, a, (uint32_t)i); PUSH(m, pa, g->want.lab.p[i]); } if (g->mine.on.p[i]) { PUSH(m, b, (uint32_t)i); PUSH(m, pb, mine->p[i]); } }
    if ((float)a.n < mostf(total * 0.008f, 60.f) || b.n < 60) return false;
    tints(m, &pa, &pb, z);
    z->colour = expf(-mostf(sides_moved(&pa, &pb) - 0.008f, 0.f) / 0.075f);
    // How much goes on, size by size; what a flat paint has of it is taken as nothing.
    float fit[2] = {0.f, 0.f};
    for (size_t k = 0; k < 3; k++) {
        float x, y;
        if (!mean(&dw[k], &a, &x) || !mean(&dm[k], &b, &y)) continue;
        float r = (x + 0.0025f) / (y + 0.0025f);
        // A painting smooths what a model has: more of it is no fault as less is.
        float off = r > 1.f ? logf(r) : -logf(r) * 0.35f;
        fit[0] += HEAVY[k] * expf(-0.75f * mostf(off - 0.12f, 0.f));
        fit[1] += HEAVY[k];
        if (mostf(x, y) > 0.004f && (!z->fine || fabsf(logf(r)) > fabsf(logf(z->times)))) { z->fine = true; z->times = r; z->band = k; }
    }
    z->detail = fit[1] > 0.f ? fit[0] / fit[1] : 1.f;
    z->area = (float)a.n / total;
    return true;
}
static float spread(Mem *m, const Floats *v, const Ids *both) {
    Floats s = {0};
    SIZED(m, s, both->n);
    for (size_t i = 0; i < both->n; i++) s.p[i] = AT(*v, both->p[i]);
    subject_sort(m, &s);
    return s.n ? s.p[s.n * 95 / 100] - s.p[s.n * 5 / 100] : 0.1f;
}
static float warm(const V3s *v, const Ids *both) { float s = -0.f; for (size_t i = 0; i < both->n; i++) s += AT(*v, both->p[i]).c[2]; return s / (float)(both->n ? both->n : 1); }
static Floats lightness(Mem *m, const V3s *v) { Floats l = {0}; SIZED(m, l, v->n); for (size_t i = 0; i < v->n; i++) l.p[i] = v->p[i].c[0]; return l; }
static double points(float x) { return (double)roundf(withinf(x, 0.f, 1.f) * 100.f); }

MatchInside match_inside(Mem *m, const ApartGround *g, const Ids *region, const BodyNames *names) {
    MatchInside out = {.zones = stuff_doc_object(m)};
    size_t w = g->w, h = g->h, many = 0;
    Ids zone = sides_spread(m, g, region), both = {0};
    Flags on = {0};
    SIZED(m, on, w * h);
    for (size_t i = 0; i < w * h; i++) { on.p[i] = AT(g->want.on, i) && AT(g->mine.on, i); many += g->want.on.p[i]; if (on.p[i]) PUSH(m, both, (uint32_t)i); }
    float mw = middle(m, &g->want.lab, &both), mm = middle(m, &g->mine.lab, &both);
    // As bright on the whole: how a picture is exposed is one thing, what it is painted another.
    float k = withinf(mw / mostf(mm, 0.05f), 0.72f, 1.4f), total = (float)(many ? many : 1);
    V3s mine = {0};
    Floats dw[3], dm[3];
    SIZED(m, mine, g->mine.lab.n);
    for (size_t i = 0; i < mine.n; i++) mine.p[i] = mul(g->mine.lab.p[i], k);
    sides_detail(m, &g->want, w, h, g->threads, dw);
    sides_detail(m, &g->mine, w, h, g->threads, dm);
    Zones zones = {0};
    for (size_t i = 0; i < names->n; i++) { Zone z = {.name = names->p[i]}; if (zone_of(m, g, &zone, (uint32_t)i, &mine, dw, dm, total, &z)) PUSH(m, zones, z); }
    float area = -0.f;
    for (size_t i = 0; i < zones.n; i++) area += zones.p[i].area;
    area = mostf(area, 1e-6f);
    // One paint that is off in many places is one thing to change.
    Alikes sorts = {0}, fine = {0};
    Lines colour = {0}, detail = {0};
    for (size_t i = 0; i < zones.n; i++) {
        const Zone *z = &zones.p[i];
        const Tint *of[2] = {NULL, NULL};
        float worth = 0.f;
        for (size_t t = 0; t < z->n; t++) { const Tint *x = &SPOT(z->says, t); worth = mostf(worth, x->by); if (!of[x->own]) of[x->own] = x; }
        const char *want = of[0] ? plain_word(of[0]->word) : "", *own = of[0] && of[0]->shade ? ask_say(m, "=%s", of[0]->shade) : of[1] ? plain_word(of[1]->word) : "";
        if (!*want && !*own) continue;
        Alike *e = alike_of(m, &sorts, want, own, 0);
        const Tint *t = of[0] ? of[0] : of[1];
        e->worth += worth * z->area;
        // Of the reference's colour what mine has, or of mine what the reference has.
        PUSH(m, e->at, ((Share){z->name, t ? t->s : 0.f, t ? t->o : 0.f}));
    }
    for (size_t i = 0; i < sorts.n; i++) {
        Alike *a = &sorts.p[i];
        Shares *at = &a->at;
        for (size_t x = 1; x < at->n; x++) { Share s = at->p[x]; size_t j = x; for (; j && rank(s.s - s.o) > rank(at->p[j - 1].s - at->p[j - 1].o); j--) at->p[j] = at->p[j - 1]; at->p[j] = s; }
        const char *places = both_sides(m, at), *some = at->n > 1 ? "up to " : "";
        double s = (double)AT(*at, 0).s, o = (double)AT(*at, 0).o;
        PUSH(m, colour, ((Line){a->worth, *a->own == '=' ? ask_say(m, "%s: the reference's %s is %s than yours", places, a->want, a->own + 1)
            : !*a->want ? ask_say(m, "%s: yours %s%.0f%% %s, the reference %.0f%%", places, some, s, a->own, o)
            : !*a->own ? ask_say(m, "%s: the reference %s%.0f%% %s, yours %.0f%%", places, some, s, a->want, o)
            : ask_say(m, "%s: the reference %s%.0f%% %s, yours %.0f%%, and %s instead", places, some, s, a->want, o, a->own)}));
    }
    MATCH_SORT(colour, worth);
    for (size_t i = 0; i < zones.n; i++) {
        const Zone *z = &zones.p[i];
        if (!z->fine || !(z->times > 1.5f || z->times < 0.58f)) continue;
        Alike *e = alike_of(m, &fine, "", "", (z->times > 1.f ? 3 : 0) + z->band);
        e->worth += fabsf(logf(z->times)) * z->area;
        PUSH(m, e->at, ((Share){z->name, mostf(z->times, 1.f / z->times), 0.f}));
    }
    for (size_t i = 0; i < fine.n; i++) {
        static const char *const SIZE[3] = {"fine", "middling", "broad"};
        Alike *a = &fine.p[i];
        bool want = a->key >= 3;
        MATCH_SORT(a->at, s);
        PUSH(m, detail, ((Line){a->worth * (want ? 3.f : 1.f), ask_say(m, "%s: %s has %s%.1f times the %s detail", both_sides(m, &a->at), want ? "the reference" : "yours", a->at.n > 1 ? "up to " : "", (double)AT(a->at, 0).s, SIZE[a->key % 3])}));
    }
    MATCH_SORT(detail, worth);
    for (size_t i = 0; i < colour.n && i < 5; i++) PUSH(m, out.colour, colour.p[i].text);
    for (size_t i = 0; i < detail.n && i < 4; i++) PUSH(m, out.detail, detail.p[i].text);
    // ---- light: how the light and dark lie over all of it, whatever is painted there.
    float wide_ = (float)h / 45.f;
    Floats a = lightness(m, &g->want.lab), b = lightness(m, &g->mine.lab);
    a = sides_blur(m, &a, &on, w, h, wide_, g->threads);
    b = sides_blur(m, &b, &on, w, h, wide_, g->threads);
    float together = sides_together(&a, &b, &on), ca = mostf(spread(m, &a, &both), 0.02f), cb = mostf(spread(m, &b, &both), 0.02f), bright = mw / mostf(mm, 0.02f);
    float contrast = expf(-fabsf(logf(ca / cb)) * 0.8f), level = expf(-mostf(fabsf(logf(bright)) - 0.05f, 0.f) * 1.5f), wa = warm(&g->want.lab, &both), wb = warm(&g->mine.lab, &both);
    if (fabsf(bright - 1.f) > 0.14f) PUSH(m, out.light, ask_say(m, "yours is %.0f%% %s on the whole", (double)roundf(fabsf(mm / mostf(mw, 0.02f) - 1.f) * 100.f), mm < mw ? "darker" : "lighter"));
    if (fabsf(logf(ca / cb)) > 0.4f) PUSH(m, out.light, ask_say(m, "from dark to light the reference goes %.1f times as far as yours", (double)(ca / cb)));
    if (fabsf(wa - wb) > 0.025f) PUSH(m, out.light, ask_say(m, "the reference is %s than yours", wa > wb ? "warmer" : "cooler"));
    out.of[1] = out.of[2] = -0.f;
    for (size_t i = 0; i < zones.n; i++) {
        const Zone *z = &zones.p[i];
        Doc *two = stuff_doc_list(m);
        out.of[1] += z->colour * z->area;
        out.of[2] += z->detail * z->area;
        stuff_doc_add(m, two, stuff_doc_whole(m, place(points(z->colour))));
        stuff_doc_add(m, two, stuff_doc_whole(m, place(points(z->detail))));
        stuff_doc_set(m, out.zones, z->name, two);
    }
    out.of[1] /= area;
    out.of[2] /= area;
    out.of[3] = (0.25f + 0.75f * mostf(together, 0.f)) * (0.5f + 0.5f * contrast) * (0.6f + 0.4f * level);
    return out;
}
