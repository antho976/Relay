// Sprites of what moves: every clip from every side at one scale, its feet at one pixel; and a paper doll's layers (doll.c), which are the same of
// a figure with all it wears left off but one thing. See set.h.
#include "sheet2d/in.h"

enum { MOST_FRAMES = 64 };
typedef struct { const char *name; float length; bool round; uint32_t frames; float fps; bool still; } Take;      // name NULL: it stands; still: one moment of it, and no clip of the sheet
LIST(Take, Takes);
/// `high`: how far towards the eye its nearest point ever is, from each side.
typedef struct { size_t thing; Take is; float lo[2], hi[2], near; } Shot_;
LIST(Shot_, Shots);
/// How far off a whole number of `by` it is.
static float off(float x, float by) { return fabsf(x - roundf(x / by) * by); }
/// S looks at the eye, E to the right.
static const char *way_name(Mem *m, const Floats *ways, size_t i) {
    static const char *const EIGHT[] = {"S", "SE", "E", "NE", "N", "NW", "W", "SW"};
    float t = fmodf(ways->p[i], 360.f);
    if (t < 0.f) t += 360.f;
    if (ways->n == 1) return NULL;
    bool eighths = true;
    for (size_t k = 0; k < ways->n; k++) eighths &= off(ways->p[k], 45.f) < .01f;
    return eighths ? SPOT(EIGHT, (size_t)lroundf(t / 45.f) % 8) : ask_say(m, "%03ld", lroundf(t));
}
/// What it is as large as from every side, in metres of the picture.
static void bounds(const DeckSeen *s, const Floats *ways, const V3 w[3], Shot_ *out) {
    for (int k = 0; k < 2; k++) out->lo[k] = FLT_MAX, out->hi[k] = -FLT_MAX;
    out->near = -FLT_MAX;
    for (size_t i = 0; i < ways->n; i++) {
        const float t = ways->p[i] * 3.14159265f / 180.f, c = cosf(t), n = sinf(t);
        V3 q[3];
        // The eye turned the other way in place of every point.
        for (int k = 0; k < 3; k++) q[k] = v3(w[k].c[0] * c + w[k].c[1] * n, w[k].c[1] * c - w[k].c[0] * n, w[k].c[2]);
        for (size_t p = 0; p < s->points.n; p++) {
            for (int k = 0; k < 2; k++) { const float x = dot(s->points.p[p], q[k]); out->lo[k] = leastf(out->lo[k], x); out->hi[k] = mostf(out->hi[k], x); }
            out->near = mostf(out->near, dot(s->points.p[p], q[2]));
        }
    }
}
static void sheeted(Mem *m, Doc *ask, const Take *t, const Floats *ways) {
    Doc *s = stuff_doc_object(m);
    deck_set_nums(m, s, "turns", ways->p, ways->n);
    deck_set_num(m, s, "frames", (double)t->frames);
    deck_set_num(m, s, "cols", (double)t->frames);
    if (t->name) stuff_doc_set(m, s, "clip", stuff_doc_text(m, t->name));
    stuff_doc_set(m, ask, "sheet", s);
}
/// Every clip a thing has: what its recipe says, for only those that are asked for are made; of a file what is in it.
static bool named(DeckJob *j, Mem *m, const DeckThing *thing, DeckNames *out) {
    const Json *of = thing->is->kind == JSON_OBJECT ? json_get(thing->is, "of") : thing->is, *figure = json_get(thing->is, "figure");
    const bool other = of->kind == JSON_TEXT && of->n > 5 && !memcmp(of->text + of->n - 5, ".star", 5);
    const Json *name = other ? figure : of;
    const RRecipe *r = deck_set_recipe(j, other ? ask_say(m, "%.*s", (int)of->n, of->text) : j->rel);
    for (size_t i = 0; r && name->kind == JSON_TEXT && i < r->figures.n; i++) {
        const RFigureRecipe *f = &r->figures.p[i];
        if (f->name.n != name->n || memcmp(f->name.p, name->text, name->n)) continue;
        for (size_t k = 0; k < f->clips.n; k++) PUSH(m, *out, ask_say(m, "%.*s", (int)f->clips.p[k].name.n, f->clips.p[k].name.p));
        return true;
    }
    DeckSeen seen;
    if (!deck_set_seen(j, m, deck_set_ask(j, m, thing), &seen)) return false;
    for (size_t k = 0; k < seen.clips.n; k++) PUSH(m, *out, seen.clips.p[k].name);
    return true;
}
/// The clips that are wanted of a thing: those that were named, in their order, or all it has.
static bool takes_of(DeckJob *j, const DeckThing *thing, Takes *out) {
    const DeckAsk *a = j->a;
    Mem own;
    DeckNames has = {0};
    mem_open(&own);
    const Json *one = json_get(thing->is, "clip");                         // a thing may say for itself which
    DeckNames want = a->clips;
    if (one->kind == JSON_TEXT) { want = (DeckNames){0}; PUSH(&own, want, ask_say(&own, "%.*s", (int)one->n, one->text)); }
    bool good = named(j, &own, thing, &has);
    // What a doll wears is looked at standing, unless it is to move.
    if (!want.n && has.n && a->kind == DECK_DOLL) {
        const char *is = has.p[0];
        for (size_t i = has.n; i-- > 0;) if (!strcmp(has.p[i], "Idle")) is = has.p[i];
        PUSH(j->m, *out, ((Take){ask_say(j->m, "%s", is), 0.f, true, 1, 1.f, true}));
        mem_close(&own);
        return good;
    }
    if (!want.n) want = has;
    for (size_t i = 0; good && i < want.n; i++) {
        size_t k = 0;
        while (k < has.n && strcmp(has.p[k], want.p[i])) k++;
        if (k == has.n) {
            const char *all = "none";
            for (size_t q = 0; q < has.n; q++) all = q ? ask_say(&own, "%s, %s", all, has.p[q]) : has.p[q];
            good = deck_set_failed(j, ask_say(j->m, "%s has no clip %s; it has %s", thing->name, want.p[i], all));
            break;
        }
        // How long it is shows once it is made.
        DeckSeen seen;
        Doc *ask = deck_set_ask(j, &own, thing);
        stuff_doc_set(&own, AT(stuff_doc_get(ask, "of")->of, 0).is, "clip", stuff_doc_text(&own, want.p[i]));
        if (!(good = deck_set_seen(j, &own, ask, &seen))) break;
        const DrawClip *c = NULL;
        for (size_t q = 0; q < seen.clips.n; q++) if (!strcmp(seen.clips.p[q].name, want.p[i])) c = &seen.clips.p[q];
        if (!c || c->length <= 0.f) continue;
        const float n = roundf(c->length * a->fps);
        Take t = {ask_say(j->m, "%s", c->name), c->length, c->round, (uint32_t)withinf(c->round ? n : n + 1.f, 1.f, (float)MOST_FRAMES), 0.f, false};
        if (n + (c->round ? 0.f : 1.f) > (float)MOST_FRAMES) deck_set_note(j, &j->notes, ask_say(&own, "%s %s is %.1f s long: %d frames of it are drawn, slower than fps=%g", thing->name, c->name, (double)c->length, MOST_FRAMES, (double)a->fps));
        // As many whole frames as go into its length: it takes as long as it does in the clip.
        t.fps = (float)(c->round ? t.frames : t.frames > 1 ? t.frames - 1 : 1) / c->length;
        PUSH(j->m, *out, t);
    }
    if (good && !out->n) PUSH(j->m, *out, ((Take){NULL, 0.f, true, 1, 1.f, true}));
    mem_close(&own);
    return good;
}

// ---- a layer: what one thing is on a body
static inline float back_of(const Print *depth, size_t i, float deep, float near) { const RenderPixel *p = &AT(depth->px, i); return near - (1.f - p->c[0] / mostf(p->c[3], 1e-6f)) * deep; }
/// How much nearer to the eye than the skin cloth has to be to be told from it: both are drawn from one mesh in one pose, so hardly at all.
static const float NEARER = .0005f;
/// This far behind what is seen, metres, it is the other side of what goes round that.
static const float INSIDE = .015f;
/// Takes away what hangs together with fewer than `few` others: hair is thinner than a pixel, and how far off it is wavers from picture to picture.
/// So is what looks as the bare body does there.
static void islands(Mem *m, Flags *on, const Flags *sure, const Print *is, const Print *bare, size_t few) {
    const size_t w = is->size[0], h = is->size[1];
    Ids of = {0}, next = {0};
    SIZED(m, of, on->n);
    FILL(of, 0);
    for (size_t i = 0; i < on->n; i++) {
        if (!on->p[i] || of.p[i]) continue;
        next.n = 0;
        PUSH(m, next, (uint32_t)i);
        of.p[i] = 1;
        for (size_t k = 0; k < next.n; k++) {
            const size_t x = next.p[k] % w, y = next.p[k] / w;
            const struct { bool is; size_t at; } BY[4] = {{x > 0, next.p[k] - 1u}, {x + 1 < w, next.p[k] + 1u}, {y > 0, next.p[k] - w}, {y + 1 < h, next.p[k] + w}};
            for (int q = 0; q < 4; q++) if (BY[q].is && AT(*on, BY[q].at) && !AT(of, BY[q].at)) { AT(of, BY[q].at) = 1; PUSH(m, next, (uint32_t)BY[q].at); }
        }
        size_t told = 0;
        float other[4] = {0.f}, much = 0.f;
        for (size_t k = 0; k < next.n; k++) { told += AT(*sure, next.p[k]); for (int c = 0; c < 4; c++) other[c] += AT(is->px, next.p[k]).c[c] - AT(bare->px, next.p[k]).c[c]; }
        for (int c = 0; c < 4; c++) much = mostf(much, fabsf(other[c]) / (float)next.n);
        if (told < few || much < .02f) for (size_t k = 0; k < next.n; k++) AT(*on, next.p[k]) = false;
    }
}
/// Leaves of `d`, a body with a thing on, only the thing and the shade it throws, so that it laid over the body alone gives the same picture.
/// `out`: where the thing is. `not`: where it is not to be, though it is there.
static void lifted(Mem *m, DeckDrawn *d, float near, const DeckDrawn *body, float body_near, const DeckDrawn *whole, size_t by, const Flags *not, Mem *keep, DollSeen *out) {
    const size_t w = d->pic.size[0], h = d->pic.size[1];
    Flags on = {0}, sure = {0};              // before the body, or beside it
    SIZED(m, on, w * h);
    SIZED(m, sure, w * h);
    for (size_t i = 0; i < on.n; i++) {
        const float da = AT(d->depth.px, i).c[3], db = AT(body->depth.px, i).c[3];
        // Behind the bare body too: a toe that stands out of its boot is not there once the boot is on.
        const float before = back_of(&d->depth, i, d->deep, near) - back_of(&body->depth, i, body->deep, body_near);
        sure.p[i] = da >= .5f && (db < .5f || before > NEARER);
        on.p[i] = sure.p[i] || (da >= .5f && before < -2.f * NEARER);
    }
    // Where one alone is taken for the thing, or for the body among it, it is a step of the numbers.
    Flags was = {0};
    SIZED(m, was, on.n);
    copy(was.p, on.p, on.n);
    for (size_t y = 1; y + 1 < h; y++) for (size_t x = 1; x + 1 < w; x++) {
        const size_t i = y * w + x;
        int n = 0;
        for (int q = -1; q <= 1; q++) for (int p = -1; p <= 1; p++) n += (p || q) && AT(was, (size_t)((int64_t)i + q * (int64_t)w + p));
        if (was.p[i] ? n <= 1 : n >= 7) on.p[i] = !was.p[i];
    }
    islands(m, &on, &sure, &d->pic, &body->pic, 12 * by * by);
    for (size_t i = 0; i < not->n; i++) on.p[i] &= !not->p[i];
    SIZED(keep, *out, on.n);
    for (size_t i = 0; i < on.n; i++) out->p[i] = on.p[i];
    // Its shade on the body: as much black as makes the one the other, by the pixels about each, for what wavers in the light of both is none.
    enum { ABOUT = 2 };
    Floats dark = {0}, open_ = {0};
    SIZED(m, dark, on.n);
    FILL(dark, 0.f);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        float was_ = 0.f, is = 0.f;
        if (on.p[y * w + x] || AT(body->pic.px, y * w + x).c[3] <= .5f) continue;
        for (size_t q = y < ABOUT ? 0 : y - ABOUT; q <= y + ABOUT && q < h; q++) for (size_t p = x < ABOUT ? 0 : x - ABOUT; p <= x + ABOUT && p < w; p++) {
            const RenderPixel *a = &AT(d->pic.px, q * w + p), *b = &AT(body->pic.px, q * w + p);
            if (AT(on, q * w + p) || a->c[3] < .95f || b->c[3] < .95f) continue;
            for (int k = 0; k < 3; k++) was_ += b->c[k], is += a->c[k];
        }
        // What is laid there before it may stand far before the body: then this is the shade of another place.
        const float before = AT(whole->depth.px, y * w + x).c[3] < .5f ? 0.f : back_of(&whole->depth, y * w + x, whole->deep, near) - back_of(&body->depth, y * w + x, body->deep, body_near);
        if (was_ > 1e-4f) dark.p[y * w + x] = withinf(2.f - before / INSIDE, 0.f, 1.f) * withinf((1.f - is / was_ - .03f) / .97f, 0.f, .85f) * AT(body->pic.px, y * w + x).c[3];
    }
    // A shade is broad; what is a line along the body's own edge is its hair and its rim, which waver.
    for (int pass = 0; pass < 2; pass++) {
        const Floats *from = pass ? &open_ : &dark;
        Floats to = {0};
        SIZED(m, to, on.n);
        for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
            float v = pass ? 0.f : 1.f;
            for (size_t q = y < by ? 0 : y - by; q <= y + by && q < h; q++) for (size_t p = x < by ? 0 : x - by; p <= x + by && p < w; p++) if (!AT(on, q * w + p)) { const float is = AT(*from, q * w + p); v = pass ? mostf(v, is) : leastf(v, is); }
            to.p[y * w + x] = v;
        }
        open_ = to;
    }
    for (size_t i = 0; i < on.n; i++) dark.p[i] = i < not->n && not->p[i] ? 0.f : leastf(dark.p[i], open_.p[i]);
    // At its edge a pixel is part it and part the skin beside it: how much of each its colour tells, by that of the thing a little further in. Without
    // that a line of skin goes round what is worn over another thing.
    Flags in = {0}, rim = {0};
    Print was_all = print_empty(m, w, h);
    copy(was_all.px.p, d->pic.px.p, on.n * sizeof *was_all.px.p);
    SIZED(m, in, on.n);
    SIZED(m, rim, on.n);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        bool all = on.p[i], any = on.p[i];
        for (size_t q = y ? y - 1 : 0; q <= y + 1 && q < h; q++) for (size_t p = x ? x - 1 : 0; p <= x + 1 && p < w; p++) { const bool is = AT(on, q * w + p); all &= is || AT(body->pic.px, q * w + p).c[3] < .02f; any |= is; }
        in.p[i] = all;
        rim.p[i] = any && !all && body->pic.px.p[i].c[3] > .02f;
    }
    enum { INWARD = 3 };
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const size_t i = y * w + x;
        if (!rim.p[i]) continue;
        float c[4] = {0.f}, up = 0.f, down = 0.f;
        for (size_t q = y < INWARD ? 0 : y - INWARD; q <= y + INWARD && q < h; q++) for (size_t p = x < INWARD ? 0 : x - INWARD; p <= x + INWARD && p < w; p++) if (AT(in, q * w + p)) for (int k = 0; k < 4; k++) c[k] += AT(was_all.px, q * w + p).c[k];
        if (c[3] < .5f) continue;
        const RenderPixel *b = &body->pic.px.p[i], *is = &was_all.px.p[i];
        for (int k = 0; k < 3; k++) { c[k] /= c[3]; const float to = c[k] - b->c[k] / b->c[3]; up += (is->c[k] / mostf(is->c[3], 1e-4f) - b->c[k] / b->c[3]) * to; down += to * to; }
        const float much = down > 1e-5f ? withinf(up / down, 0.f, 1.f) : on.p[i] ? 1.f : 0.f;
        RenderPixel o = {{c[0] * much, c[1] * much, c[2] * much, much}};
        for (int k = 0; k < 4; k++) o.c[k] *= is->c[3];
        // What is left of it has the shade there is.
        if (!on.p[i]) o.c[3] += (1.f - o.c[3]) * dark.p[i];
        d->pic.px.p[i] = o;
    }
    for (size_t i = 0; i < on.n; i++) {
        if (on.p[i]) continue;
        if (!rim.p[i]) d->pic.px.p[i] = (RenderPixel){{0.f, 0.f, 0.f, dark.p[i]}};
        for (int q = 0; q < 2; q++) { Print *l = q ? &d->depth : &d->normal; AT(l->px, i) = (RenderPixel){{0.f}}; }
    }
}

bool deck_set_moves(DeckJob *j) {
    const DeckAsk *a = j->a;
    Mem *m = j->m;
    const bool doll = a->kind == DECK_DOLL;
    DeckThings all = deck_set_things(j);
    if (doll && all.n && !(all = deck_set_worn(j, &all)).n) return false;
    if (!all.n) return deck_set_failed(j, "say what moves: of=\"SK_Hero\"");
    // Where from: 8 ways round; one for what stands still in a doll.
    Floats ways = a->ways, drawn = {0};
    double x;
    if (!ways.n) for (int i = 0; i < (doll ? 1 : 8); i++) PUSH(m, ways, (float)i * 45.f);
    const Json *camera = json_get(j->said, "camera");
    const float tilt = json_f64(json_get(camera, "tilt"), &x) ? (float)x : doll ? 0.f : 30.f, turn = json_f64(json_get(camera, "turn"), &x) ? (float)x : 0.f;
    // One that is another's in a mirror is not drawn.
    LIST(int, Mirrors);
    Mirrors of = {0};
    for (size_t i = 0; i < ways.n; i++) {
        int is = -1;
        for (size_t k = 0; k < i && a->mirror; k++) if (off(ways.p[i] + ways.p[k], 360.f) < .01f && of.p[k] == -1) is = (int)k;
        PUSH(m, of, is);
        if (is < 0) PUSH(m, drawn, ways.p[i]);
    }
    View v = eye_view();
    V3 w[3];
    v.turn = turn;
    v.tilt = tilt;
    eye_ways(&v, v3(0.f, 0.f, 0.f), w);
    // How large each is in every moment, so that all have one scale and one place for their feet.
    Shots shots = {0};
    float lo[2] = {0.f, 0.f}, hi[2] = {0.f, 0.f};
    Takes first = {0};
    size_t begun = 0;
    for (size_t i = 0; i < all.n; i++) {
        Takes takes = {0};
        // What a body wears moves as the body does, and is as large.
        if (all.p[i].part > DOLL_BODY) {
            for (size_t k = 0; k < first.n; k++) { Shot_ s = AT(shots, begun + k); s.thing = i; PUSH(m, shots, s); }
            continue;
        }
        if (!takes_of(j, &all.p[i], &takes)) return false;
        begun = shots.n;
        first = takes;
        for (size_t k = 0; k < takes.n; k++) {
            Shot_ s = {.thing = i, .is = takes.p[k]};
            Mem own;
            DeckSeen seen;
            mem_open(&own);
            Doc *ask = deck_set_ask(j, &own, &all.p[i]);
            Floats front = {0};
            PUSH(&own, front, 0.f);
            sheeted(&own, ask, &s.is, &front);
            const bool good = deck_set_seen(j, &own, ask, &seen);
            if (good) bounds(&seen, &drawn, w, &s);
            mem_close(&own);
            if (!good) return false;
            for (int q = 0; q < 2; q++) lo[q] = leastf(lo[q], s.lo[q]), hi[q] = mostf(hi[q], s.hi[q]);
            PUSH(m, shots, s);
        }
    }
    // Room for a line, and for the half of a pixel an edge is soft over.
    const float edge = 1.f + (a->line.is ? a->pixel.is ? 1.f : ceilf(a->line.width) : 0.f), half = mostf(hi[0], -lo[0]);
    float metre = a->metre.x;
    if (!a->metre.is) {
        if (!j->size[0]) j->size[0] = j->size[1] = 128;
        metre = leastf(((float)j->size[0] - 2.f * edge) / mostf(2.f * half, 1e-6f), ((float)j->size[1] - 2.f * edge) / mostf(hi[1] - lo[1], 1e-6f));
    } else if (!j->size[0]) {
        j->size[0] = 2 * place(ceil((double)(half * metre + edge)));
        j->size[1] = 2 * place(ceil((double)(((hi[1] - lo[1]) * metre + 2.f * edge) / 2.f)));
        for (int q = 0; q < 2; q++) j->size[q] = j->size[q] < 8 ? 8 : j->size[q];
    } else if (2.f * half * metre + 2.f * edge > (float)j->size[0] || (hi[1] - lo[1]) * metre + 2.f * edge > (float)j->size[1])
        deck_set_note(j, &j->findings, ask_say(m, "at %g pixels a metre it is %.0f by %.0f pixels and cut off by a cell of %zu by %zu: leave out size, or metre", (double)metre, ceil((double)(2.f * half * metre + 2.f * edge)), ceil((double)((hi[1] - lo[1]) * metre + 2.f * edge)), j->size[0], j->size[1]));
    if (j->size[0] > 2048 || j->size[1] > 2048) return deck_set_failed(j, ask_say(m, "a cell would be %zu by %zu pixels: fewer pixels a metre", j->size[0], j->size[1]));
    const float free_ = (float)j->size[1] - (hi[1] - lo[1]) * metre;
    const float pivot[2] = {(float)(j->size[0] / 2), roundf((float)j->size[1] - free_ / 2.f + lo[1] * metre)};
    j->told.metre = metre;
    // As fine as a sheet may be.
    size_t by = deck_set_by(j, j->size[0] > j->size[1] ? j->size[0] : j->size[1]);
    for (size_t i = 0; i < shots.n; i++) while (by > 1 && (shots.p[i].is.frames * j->size[0] * by > 16000 || drawn.n * j->size[1] * by > 16000 || shots.p[i].is.frames * j->size[0] * by * drawn.n * j->size[1] * by > (doll ? 24000000 : 60000000))) by--;
    // Of a doll each clip of the body is needed until all it wears was laid over it: figure by figure, clip by clip, then layer by layer.
    DollOrder lie = deck_doll_order(m, &all);
    size_t layers = 0;                       // of the figures before
    for (size_t g = 0, from = 0, many = 1; g < all.n; g += many) {
        size_t takes = 0;
        many = 1;
        while (all.p[g].part == DOLL_BODY && g + many < all.n && all.p[g + many].part > DOLL_BODY) many++;
        while (from + takes < shots.n && shots.p[from + takes].thing == g) takes++;
        for (size_t n = 0; n < takes; n++) {
            Mem keep;
            DeckDrawn body = {0}, whole = {0};
            DollSeens on = {0};
            float body_near = 0.f;
            mem_open(&keep);
            // The layers twice: what is to be of one is known when all of them were seen. The second time each lies there as it was drawn.
            const bool fresh = j->fresh;
            for (size_t k = 0; k < many + (many > 2 ? many - 2 : 0); k++) {
                const bool again = k >= many;
                const size_t q = again ? k - many + 2 : k;
                j->fresh = fresh && !again;
                const Shot_ *s = &AT(shots, from + q * takes + n);
                const DeckThing *t = &all.p[s->thing];
                Mem own;
                DeckDrawn d;
                mem_open(&own);
                Mem *in = doll && q < 2 ? &keep : &own;
                Doc *ask = deck_set_ask(j, in, t);
                const size_t cell[2] = {j->size[0] * by, j->size[1] * by};
                const float at[2] = {pivot[0] * (float)by, pivot[1] * (float)by}, size[2] = {(float)cell[0], (float)cell[1]};
                sheeted(in, ask, &s->is, &drawn);
                deck_set_flat(in, ask, turn, tilt, cell, at, metre * (float)by);
                deck_set_sun(j, in, ask, turn);
                deck_set_nums(in, ask, "size", size, 2);
                const char *called = s->is.name ? ask_say(m, "%s.%s", t->name, s->is.name) : t->name;
                bool good = deck_set_drawn(j, in, ask, by, called, t->part == DOLL_BODY || t->part == DOLL_LAYER ? NULL : !s->is.still ? ask_say(m, "%s %s", t->name, s->is.name) : t->name, &d);
                if (good && t->part == DOLL_BODY) { body = d; body_near = s->near; d.pic = deck_set_part(&own, &body.pic, 0, 0, body.pic.size[0], body.pic.size[1]); }
                if (good && t->part == DOLL_ALL) whole = d;
                if (good && t->part == DOLL_LAYER) {
                    DollSeen there = {0};
                    Floats far = {0};
                    SIZED(&own, far, d.depth.px.n);
                    for (size_t i = 0; i < far.n; i++) far.p[i] = back_of(&d.depth, i, d.deep, s->near);
                    const Flags inside = again ? deck_doll_inside(&own, &on, q - 2) : (Flags){0};
                    lifted(&own, &d, s->near, &body, body_near, &whole, by, &inside, &keep, &there);
                    // Where it is what is seen of all that is worn.
                    for (size_t i = 0; i < there.n; i++) if (there.p[i]) { const float behind = far.p[i] - back_of(&whole.depth, i, whole.deep, s->near); there.p[i] = fabsf(behind) < NEARER ? 2 : -behind > INSIDE ? 3 : 1; }
                    if (!again) PUSH(&keep, on, there); else j->drawn--;
                }
                if (t->part == DOLL_ALL || (t->part == DOLL_LAYER && !again) || (t->part == DOLL_BODY && g)) { mem_close(&own); if (!good) { mem_close(&keep); return false; } continue; }
                for (size_t i = 0, row = 0; good && i < ways.n; i++) {
                    const bool mirrored = of.p[i] >= 0;
                    size_t from = row;
                    if (mirrored) { from = 0; for (int k = 0; k < of.p[i]; k++) from += of.p[k] < 0; } else row++;
                    const char *way = way_name(m, &ways, i), *clip = s->is.still ? NULL : s->is.name;
                    if (way) clip = clip ? ask_say(m, "%s_%s", clip, way) : way;
                    if (doll || all.n > 1) clip = clip ? ask_say(m, "%s-%s", t->name, clip) : t->name;
                    if (!clip) clip = t->name;
                    if (clip) PUSH(m, j->told.clips, ((DeckClip){clip, s->is.fps, s->is.round}));
                    for (uint32_t f = 0; f < s->is.frames; f++) {
                        Mem one;
                        mem_open(&one);
                        DeckDrawn c = {.pic = deck_set_part(&one, &d.pic, f * cell[0], from * cell[1], cell[0], cell[1]), .deep = d.deep};
                        if (d.normal.px.n) { c.normal = deck_set_part(&one, &d.normal, f * cell[0], from * cell[1], cell[0], cell[1]); c.depth = deck_set_part(&one, &d.depth, f * cell[0], from * cell[1], cell[0], cell[1]); }
                        if (mirrored) {
                            c.pic = deck_flipped(&one, &c.pic);
                            if (c.normal.px.n) { c.normal = deck_flipped(&one, &c.normal); c.depth = deck_flipped(&one, &c.depth); for (size_t k = 0; k < c.normal.px.n; k++) { RenderPixel *p = &c.normal.px.p[k]; p->c[0] = p->c[3] - p->c[0]; } }
                        }
                        deck_set_cell(j, &one, &c, by, t->own, s->is.frames > 1 ? ask_say(&one, "%s_%02u", clip, f) : clip, clip, f, pivot);
                        mem_close(&one);
                    }
                }
                mem_close(&own);
                if (!good) { mem_close(&keep); return false; }
            }
            j->fresh = fresh;
            if (on.n) deck_doll_counts(&lie, &on, layers);
            mem_close(&keep);
        }
        from += takes;
        layers += many > 1 ? many - 2 : 0;
    }
    if (doll) deck_doll_ordered(j, &lie);
    return true;
}
