// What a row of bones does. A snake's whole body goes the way its head went, a tentacle is solved as a line from where it hangs to where its
// tip is to be, a worm draws itself together and out; slime has no row and is squashed. Each act is worked out for a time by itself and laid
// over what the clip was before, more or less of it.
#include "motion/move.h"
#include "serpent/work.h"

const char *const serpent_ACTS[] = {"slide", "idle", "coil", "strike", "rear", "dead", "crawl", "rise", "breach", "bite", "sway", "reach", "wrap", "curl", "slam", "hop", "lunge", "melt", NULL};
typedef enum { SLIDE, IDLE, COIL, STRIKE, REAR, DEAD, CRAWL, RISE, BREACH, BITE, SWAY, REACH, WRAP, CURL, SLAM, HOP, LUNGE, MELT, NO_ACT } Doing;
static Doing doing(Text t) { int i = 0; while (serpent_ACTS[i] && !recipe_is(t, serpent_ACTS[i])) i++; return (Doing)i; }
/// Those that go round and round by themselves.
bool serpent_rounds(Text what, bool path) { const Doing d = doing(what); return !path && (d == SLIDE || d == IDLE || d == COIL || d == REAR || d == CRAWL || d == SWAY || d == HOP); }

typedef struct {
    Mem *m; const Figure *f; const RSerpentAct *a; Doing is; Ats row; bool slime;
    Pose rest; V3s at; Floats len_, far, under, wide; Quats turn;        // the row as it was made: where each begins, how long it is, how far along; how far its skin is under it and round it; its frame along the row
    size_t up, head, jaw, fang[2], tongue[3], lip[6], side[6], hood;
    float long_, thick, high, seconds, fps; V3 to; bool has_to, round;
    Quat *had;                                              // what each was turned to in the frame before; its last number 2: none was
} Row;

static size_t part(const Row *w, const char *what) { const char *row = rig_words(w->m, "%.*s", (int)w->a->row.n, w->a->row.p); return rig_joint(w->f, !strcmp(row, "body") ? what : rig_words(w->m, "%s_%s", row, what)); }
static V3 ground(V3 v) { v.c[2] = 0.f; return v; }
static bool read_(Mem *m, const Figure *f, const RSerpentAct *a, Pose now, NearAsk near, Row *w, const char **why) {
    *w = (Row){.m = m, .f = f, .a = a, .is = doing(a->what)};
    const char *row = rig_words(m, "%.*s", (int)a->row.n, a->row.p);
    if (w->is == NO_ACT) { *why = rig_words(m, "serpent(): no act \"%.*s\"", (int)a->what.n, a->what.p); return false; }
    w->rest = rig_stands(m, f);
    w->row = serpent_row(m, &f->joints, row);
    for (int i = 0; i < 6; i++) { w->side[i] = part(w, rig_words(m, "side_%d", i + 1)); w->lip[i] = part(w, rig_words(m, "lip_%d", i + 1)); }
    w->slime = w->side[0] != NO_BONE;
    if (w->slime) { w->row = (Ats){0}; for (int i = 1; i <= 3; i++) { const size_t j = rig_joint(f, rig_words(m, "%s_%02d", row, i)); if (j == NO_BONE) { *why = "a slime without its bones"; return false; } PUSH(m, w->row, j); } }
    const size_t n = w->row.n;
    if (n < 2) { *why = rig_words(m, "serpent(): %s has no row of bones %s_01, %s_02 ..", f->name, row, row); return false; }
    if (w->slime && w->is != IDLE && w->is != HOP && w->is != LUNGE && w->is != MELT && w->is != SWAY) { *why = rig_words(m, "serpent(): a slime does idle, hop, lunge, melt, not %.*s", (int)a->what.n, a->what.p); return false; }
    if (!w->slime && (w->is == HOP || w->is == LUNGE || w->is == MELT)) { *why = rig_words(m, "serpent(): \"%.*s\" is a slime's; a row of bones has slide, coil, strike, sway, reach, wrap, curl, slam and more", (int)a->what.n, a->what.p); return false; }
    w->up = f->joints.p[w->row.p[0]].parent;
    w->head = part(w, "head"); w->jaw = part(w, "jaw"); w->fang[0] = part(w, "fang_l"); w->fang[1] = part(w, "fang_r");
    for (int i = 0; i < 3; i++) w->tongue[i] = part(w, rig_words(m, "tongue_%02d", i + 1));
    w->hood = NO_BONE;
    { const char *hood = !strcmp(row, "body") ? "hood" : rig_words(m, "%s_hood", row); for (size_t i = 0; i < f->morphs.n; i++) if (!strcmp(f->morphs.p[i].name, hood)) w->hood = i; }
    float far = 0.f;
    for (size_t i = 0; i < n; i++) PUSH(m, w->at, AT(w->rest, w->row.p[i]).t);
    for (size_t i = 0; i < n; i++) {
        // The last goes on to what hangs on it, or as far as the one before it does.
        V3 to = i + 1 < n ? w->at.p[i + 1] : sub(mul(w->at.p[i], 2.f), w->at.p[i - 1]);
        if (i + 1 == n && w->head != NO_BONE) to = AT(w->rest, w->head).t;
        const float l = mostf(len(sub(to, w->at.p[i])), 1e-5f);
        PUSH(m, w->len_, l); PUSH(m, w->far, far); far += l;
    }
    w->long_ = far;
    // Its own frame at each bone: along the row, and up as its bones have it, or as little turned about it as may be.
    V3 up = quat_turn(AT(w->rest, w->row.p[0]).r, v3(0.f, 0.f, 1.f));
    for (size_t i = 0; i < n; i++) {
        const V3 way = unit(sub(i + 1 < n ? w->at.p[i + 1] : w->head != NO_BONE ? AT(w->rest, w->head).t : sub(mul(w->at.p[i], 2.f), w->at.p[i - 1]), w->at.p[i])); const Quat r = AT(w->rest, w->row.p[i]).r; const V3 own = quat_turn(r, v3(0.f, 0.f, 1.f));
        if (dot(quat_turn(r, v3(1.f, 0.f, 0.f)), way) > .9f) up = own;
        up = sub(up, mul(way, dot(up, way)));
        if (len(up) < 1e-3f) up = sub(v3(0.f, 1.f, 0.f), mul(way, way.c[1]));
        if (len(up) < 1e-3f) up = v3(1.f, 0.f, 0.f);
        up = unit(up);
        PUSH(m, w->turn, serpent_framed(way, up));
        PUSH(m, w->under, 0.f); PUSH(m, w->wide, 0.f);
    }
    // How thick its skin is there. With none to be seen, a tenth of a bone and more, thinner to the tip.
    Ats of = {0}; bool any = false; Floats many = {0};
    SIZED(m, of, f->joints.n); FILL(of, NO_BONE); SIZED(m, many, n); FILL(many, 0.f);
    for (size_t i = 0; i < n; i++) of.p[w->row.p[i]] = i;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        const Hang *h = &f->skin.p[v]; size_t i = NO_BONE; float by = 0.f;
        for (int c = 0; c < HANGS; c++) if (h->c[c].by > by) { by = h->c[c].by; i = AT(of, h->c[c].bone); }
        if (i == NO_BONE) continue;
        const V3 d = sub(f->mesh.at.p[v], w->at.p[i]), l = quat_turn(quat_inv(w->turn.p[i]), d);
        if (l.c[0] < -.1f * w->len_.p[i] || l.c[0] > .45f * w->len_.p[i]) continue;
        w->under.p[i] = mostf(w->under.p[i], -l.c[2]); w->wide.p[i] += sqrtf(l.c[1] * l.c[1] + l.c[2] * l.c[2]); many.p[i] += 1.f; any = true;
    }
    for (size_t i = 0; i < n; i++) {
        const float t = (float)i / (float)n;
        if (many.p[i] > 0.f) w->wide.p[i] /= many.p[i];
        else if (any && i) { w->wide.p[i] = w->wide.p[i - 1]; w->under.p[i] = w->under.p[i - 1]; }
        else w->wide.p[i] = w->under.p[i] = w->long_ * .02f * (1.2f - t);
        w->thick = mostf(w->thick, w->wide.p[i] * 2.f);
    }
    if (w->slime) { const V3 top = AT(w->rest, w->row.p[2]).t; w->high = mostf((top.c[2] - w->at.p[0].c[2]) / .8f, 1e-3f); w->thick = len(ground(sub(AT(w->rest, w->side[0]).t, w->at.p[0]))) * 3.2f; }
    if (a->to) {
        w->has_to = true;
        if (a->to->is == SPOT_AT) w->to = v3((float)a->to->at.c[0], (float)a->to->at.c[1], (float)a->to->at.c[2]);
        else if (!member_place(m, f, now, w->rest, member_text(m, a->to->on), near, &w->to, why)) { *why = rig_words(m, "serpent() `to`: %s", *why); return false; }
    }
    return true;
}

// ---- how fast, how far
static float wave_long(const Row *w) { return w->a->far.is ? (float)w->a->far.v : w->long_ * .42f; }
static float wave_wide(const Row *w) { return .150f * wave_long(w) * (float)w->a->much; }
#define STRETCH .34f                                                    // a worm's: so much longer at its thinnest, and shorter at its thickest
static float pace(const Row *w) {
    const float size = sqrtf(mostf(w->long_, .01f));
    switch (w->is) {
        case SLIDE: return w->a->speed.is ? (float)w->a->speed.v : .62f * size;
        case CRAWL: return w->a->speed.is ? (float)w->a->speed.v : w->long_ * .16f;
        case HOP: return w->a->speed.is ? (float)w->a->speed.v : .95f * w->thick;
        default: return w->a->speed.is ? (float)w->a->speed.v : size;
    }
}
static float crawl_long(const Row *w) { return w->a->far.is ? (float)w->a->far.v : w->long_ * .52f; }
static float hop_time(const Row *w) { return .80f + .42f * sqrtf(w->high); }
static V3s waypoints(const Row *w) { V3s p = {0}; for (size_t i = 0; i < w->a->path.n; i++) { const D3 q = w->a->path.p[i]; PUSH(w->m, p, v3((float)q.c[0], (float)q.c[1], (float)q.c[2])); } return p; }
static float along_all(V3s p) { float o = 0.f; for (size_t i = 0; i + 1 < p.n; i++) o += len(sub(p.p[i + 1], p.p[i])); return o; }
static float usual(const Row *w) {
    const float size = sqrtf(mostf(w->long_, .02f));
    if (w->a->path.n && (w->is == SLIDE || w->is == CRAWL)) return along_all(waypoints(w)) * (w->is == SLIDE ? 1.f : 1.f) / pace(w);
    switch (w->is) {
        case SLIDE: return wave_long(w) / pace(w);
        case CRAWL: return STRETCH * (float)w->a->much * crawl_long(w) / pace(w);
        case HOP: return hop_time(w);
        case STRIKE: return .95f + .35f * size + (float)w->a->hold;
        case RISE: return 3.f + (float)w->a->hold; case BREACH: return 1.6f + .55f * size; case BITE: return .9f;
        case DEAD: return 2.4f; case REACH: return 1.6f + .5f * size + (float)w->a->hold; case WRAP: return 1.8f + .6f * size + (float)w->a->hold;
        case CURL: return 1.6f + (float)w->a->hold; case SLAM: return 1.5f + .35f * size + (float)w->a->hold; case LUNGE: return 1.5f + (float)w->a->hold; case MELT: return 2.2f;
        case COIL: case REAR: case IDLE: case SWAY: case NO_ACT: default: return 4.f;
    }
}
double serpent_takes(Mem *m, const Figure *f, const RSerpentAct *a, NearAsk near, const char **why) {
    Mem own; Row w; const char *bad = NULL; double out = -1.;
    mem_open(&own);
    if (read_(&own, f, a, rig_rest(&own, f), near, &w, &bad)) out = a->seconds.is ? a->seconds.v : (double)usual(&w); else *why = rig_words(m, "%s", bad);
    mem_close(&own);
    return out;
}

// ---- lines a row is laid on
/// Each bone from one place of the line to the next that is as far off as the bone is long: none is drawn out. `more`: how much longer each is meant to be.
typedef struct { V3s at; Quats turn; V3 end, way, up; } Laid;
static SerpentAt past(const SerpentLine *l, float far) {
    SerpentAt a = serpent_on(l, far);
    if (far > l->long_) a.at = add(a.at, mul(a.way, far - l->long_)); else if (far < 0.f) a.at = add(a.at, mul(a.way, far));
    return a;
}
static Laid lay(const Row *w, const SerpentLine *l, float from, const Floats *more) {
    Laid o = {0}; float u = from; SerpentAt a = past(l, u);
    for (size_t i = 0; i < w->row.n; i++) {
        const float want = w->len_.p[i] * (more ? more->p[i] : 1.f); float lo = want * .5f, hi = want; int k = 0;
        while (len(sub(past(l, u + hi).at, a.at)) < want && k++ < 12) { lo = hi; hi *= 1.25f; }
        for (k = 0; k < 14; k++) { const float mid = (lo + hi) * .5f; if (len(sub(past(l, u + mid).at, a.at)) < want) lo = mid; else hi = mid; }
        u += (lo + hi) * .5f;
        const SerpentAt b = past(l, u); const V3 way = unit(sub(b.at, a.at)); V3 up = lerp(a.up, b.up, .5f);
        up = unit(sub(up, mul(way, dot(up, way))));
        PUSH(w->m, o.at, a.at); PUSH(w->m, o.turn, serpent_framed(way, up));
        a = b;
    }
    o.end = a.at; o.way = a.way; o.up = a.up;
    return o;
}
static SerpentLine through(const Row *w, V3s p, V3 up, size_t fine) { D3s d = {0}; for (size_t i = 0; i < p.n; i++) PUSH(w->m, d, wide(p.p[i])); return serpent_line(w->m, d, up, fine); }
/// The row on a line drawn on the floor: each as high as its own belly is under it.
static Laid lay_flat(const Row *w, const SerpentLine *l, float from, const Floats *more) {
    Laid o = lay(w, l, from, more); const size_t n = w->row.n;
    for (size_t i = 0; i < n; i++) o.at.p[i].c[2] += w->under.p[i];
    o.end.c[2] += w->under.p[n - 1];
    for (size_t i = 0; i < n; i++) o.turn.p[i] = serpent_framed(unit(sub(i + 1 < n ? o.at.p[i + 1] : o.end, o.at.p[i])), v3(0.f, 0.f, 1.f));
    return o;
}
static float eased(float t) { return serpent_eased(t); }
static float bump(float a, float b, float c, float d, float t) { return serpent_step(a, b, t) * (1.f - serpent_step(c, d, t)); }
static V3 bent(V3 a, V3 ta, V3 b, V3 tb, float u) {                           // the curve from a along ta to b along tb
    const float v = u * u, x = v * u;
    return add(add(mul(a, 2.f * x - 3.f * v + 1.f), mul(ta, x - 2.f * v + u)), add(mul(b, 3.f * v - 2.f * x), mul(tb, x - v)));
}
/// From one place to another in so much length: what is too much of it lies in waves to the side of it. `why` it cannot: false, and as near as it goes.
static bool slung(const Row *w, V3 a, V3 ta, V3 b, V3 tb, float long_, V3 side, float waves, V3s *out) {
    enum { N = 40 };
    const V3 d = sub(b, a); bool near = true;
    if (len(d) > long_ * .985f) { b = add(a, mul(unit(d), long_ * .985f)); near = false; }
    const float far = mostf(len(sub(b, a)), long_ * .05f); float bow = 0.f, lo = 0.f, hi = long_ * .5f, pull = far;
    V3 p[N + 1];
#define DRAW(bow_, pull_) ({ float all_ = 0.f; for (int i_ = 0; i_ <= N; i_++) { const float u_ = (float)i_ / (float)N; p[i_] = add(bent(a, mul(ta, pull_), b, mul(tb, pull_), u_), mul(side, (bow_) * sinf(PIf * 2.f * waves * u_) * sinf(PIf * u_))); if (i_) all_ += len(sub(p[i_], p[i_ - 1])); } all_; })
    // Stretched, it leaves less room for how it sets out and comes in.
    for (int k = 0; k < 24 && DRAW(0.f, pull) > long_; k++) pull *= .82f;
    if (DRAW(0.f, pull) < long_) for (int k = 0; k < 22; k++) { bow = (lo + hi) * .5f; if (DRAW(bow, pull) < long_) lo = bow; else hi = bow; }
    (void)DRAW(bow, pull);
#undef DRAW
    out->n = 0;
    for (int i = 0; i <= N; i++) PUSH(w->m, *out, p[i]);
    return near;
}

// ---- one time of an act
typedef struct { bool is; Laid laid; float open, fangs, lick, hood, lips, breath, roll; Floats thin; V3 root; bool rooted; Quat look; bool has_look; } Now;
static float turnsf(const Row *w, float every) { return mostf(roundf(w->seconds / every), 1.f) / w->seconds; }        // how often a second, whole times in all of it
static float rnd(const Row *w, uint32_t k) { return hashed(k, 7u, w->a->seed); }
/// Which way it goes over the floor: as its head lay, or to the front.
static V3 ahead(const Row *w) { const V3 d = ground(sub(w->at.p[w->row.n - 1], w->at.p[0])); return len(d) > w->long_ * .3f ? unit(d) : v3(0.f, -1.f, 0.f); }
static V3 leftward(V3 way) { return v3(-way.c[1], way.c[0], 0.f); }
static V3 floor_mid(const Row *w) { V3 o = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < w->row.n; i++) o = add(o, w->at.p[i]); return ground(mul(o, 1.f / (float)w->row.n)); }

/// The way a snake goes: along the points, from side to side over them; the same to all of its body.
static SerpentLine track(const Row *w, float from, float to, V3 at, float wave, float width) {
    V3s p = {0}; const V3 way = ahead(w), side = leftward(way);
    const size_t n = (size_t)withinf((to - from) / wave * 22.f, 8.f, 900.f);
    if (!w->a->path.n) { for (size_t i = 0; i <= n; i++) { const float y = from + (to - from) * (float)i / (float)n; PUSH(w->m, p, add(at, add(mul(way, y), mul(side, width * sinf(2.f * PIf * y / wave))))); } return through(w, p, v3(0.f, 0.f, 1.f), 2); }
    const SerpentLine l = through(w, waypoints(w), v3(0.f, 0.f, 1.f), 400);
    for (size_t i = 0; i <= n; i++) { const float y = from + (to - from) * (float)i / (float)n; const SerpentAt a = past(&l, y); PUSH(w->m, p, add(a.at, mul(leftward(unit(ground(a.way))), width * sinf(2.f * PIf * y / wave)))); }
    return through(w, p, v3(0.f, 0.f, 1.f), 2);
}
static float lick(const Row *w, float t, float every) {                    // a tongue out and in again, flickered while it is out
    const float o = turnsf(w, every), x = t * o + .18f + .5f * rnd(w, 3), u = (x - floorf(x)) / (o * .75f) - .2f;
    return u > 0.f && u < 1.f ? bump(0.f, .18f, .80f, 1.f, u) : 0.f;
}
static void slide(const Row *w, float t, Now *o) {
    const float wave = wave_long(w), width = wave_wide(w), v = pace(w), breadth = 2.f * PIf * width / wave;
    // So much farther along its way than over the ground.
    const float longer = 1.f + breadth * breadth * .25f - 3.f * breadth * breadth * breadth * breadth / 64.f, body = w->long_ / longer;
    if (w->a->path.n) {
        const float all = along_all(waypoints(w)), y = all * (w->seconds > 0.f ? t / w->seconds : 0.f); const SerpentLine l = track(w, -body * 1.35f, all + body * .4f, v3(0.f, 0.f, 0.f), wave, width);
        // Where on the drawn way the head is: that far over the points.
        const float share = (y + body * 1.35f) / (all + body * 1.75f);
        o->laid = lay_flat(w, &l, l.long_ * share - w->long_, NULL);
    } else {
        // On its spot: the way itself goes by under it.
        const float gone = v * t, nose = body * .5f; const V3 way = ahead(w); const SerpentLine l = track(w, gone - body * .85f, gone + body * .85f, sub(floor_mid(w), mul(way, gone)), wave, width);
        o->laid = lay_flat(w, &l, l.long_ * (body * .85f + nose) / (body * 1.7f) - w->long_, NULL);
        if (w->a->travel) { o->root = mul(way, gone); o->rooted = true; }
    }
    // Its head looks where it goes, not where its neck does.
    const V3 way = w->a->path.n ? unit(ground(sub(o->laid.end, o->laid.at.p[w->row.n / 2]))) : ahead(w);
    o->look = serpent_framed(unit(lerp(unit(o->laid.way), way, .72f)), v3(0.f, 0.f, 1.f)); o->has_look = w->head != NO_BONE;
    o->lick = lick(w, t, 1.9f); o->is = true;
}
static void crawl(const Row *w, float t, Now *o) {
    const float a = withinf(STRETCH * (float)w->a->much, 0.f, .7f), wave = crawl_long(w), v = pace(w), every = a * wave / v; const V3 way = ahead(w); Floats more = {0}; float all = 0.f;
    for (size_t i = 0; i < w->row.n; i++) { const float s = w->far.p[i] + w->len_.p[i] * .5f, k = 1.f + a * cosf(2.f * PIf * (s / wave + t / every)); PUSH(w->m, more, k); PUSH(w->m, o->thin, k); }
    // Where its tail is: gone on by its pace, and by what lies between it and the middle of its waves.
    const float tail = a * wave / (2.f * PIf) * sinf(2.f * PIf * t / every);
    for (size_t i = 0; i < w->row.n; i++) all += w->len_.p[i];
    if (w->a->path.n) {
        const V3s p = waypoints(w); const SerpentLine l = through(w, p, v3(0.f, 0.f, 1.f), 400); const float gone = along_all(p) * t / w->seconds;
        o->laid = lay_flat(w, &l, gone + tail - all, &more);
    } else {
        V3s p = {0}; const V3 mid = floor_mid(w);
        for (int i = 0; i <= 24; i++) { const float y = all * (-1.f + 2.f * (float)i / 24.f); PUSH(w->m, p, add(mid, add(mul(way, y), mul(leftward(way), .035f * w->long_ * sinf(y / w->long_ * 5.f))))); }
        const SerpentLine l = through(w, p, v3(0.f, 0.f, 1.f), 200);
        o->laid = lay_flat(w, &l, l.long_ * .5f - all * .5f + tail, &more);
        if (w->a->travel) { o->root = mul(way, v * t); o->rooted = true; }
    }
    o->is = true;
}
/// Bowed to and fro on the floor, its neck a little raised: how one lies that is awake.
static V3s lying(const Row *w, float raise, float sway) {
    V3s p = {0}; const V3 way = ahead(w), side = leftward(way), mid = floor_mid(w); const float l = w->long_, wave = l * .44f, width = wave * .20f, body = l * .72f;
    for (int i = 0; i <= 60; i++) {
        const float y = (float)i / 60.f, damp = 1.f - .75f * serpent_step(.74f, 1.f, y), up = serpent_step(.78f, .96f, y);
        PUSH(w->m, p, add(add(mid, mul(way, body * (y - .5f))), add(mul(side, width * damp * sinf(2.f * PIf * (y * body / wave * 1.f + .1f)) + sway * up * l), v3(0.f, 0.f, raise * up * l))));
    }
    return p;
}
static void idle(const Row *w, float t, Now *o) {
    const float a = 2.f * PIf * t * turnsf(w, 4.f), b = 2.f * PIf * t * turnsf(w, 2.6f); const V3s p = lying(w, .045f + .012f * sinf(a), .012f * sinf(a + 1.f)); const SerpentLine l = through(w, p, v3(0.f, 0.f, 1.f), 180);
    o->laid = lay_flat(w, &l, l.long_ - w->long_, NULL);
    const V3 way = ahead(w); o->look = serpent_framed(unit(add(way, add(mul(leftward(way), .14f * sinf(a + 1.6f)), v3(0.f, 0.f, -.04f)))), v3(0.f, 0.f, 1.f)); o->has_look = w->head != NO_BONE;
    o->breath = .030f * (float)w->a->much * (.5f + .5f * sinf(b)); o->lick = lick(w, t, 2.6f); o->is = true;
}
/// A heap of rings, each on the one below and a little within it; out of its middle the neck in an S, its head to the front.
static V3s heap(const Row *w, float sway, float raise, V3 *out) {
    V3s p = {0}; const float d = w->thick * 1.02f, l = w->long_, coiled = l * .64f, neck = l - coiled; const V3 way = ahead(w), side = leftward(way), mid = floor_mid(w);
    float turns = w->a->turns != 0. ? fabsf((float)w->a->turns) : withinf(floorf(sqrtf(coiled / (2.f * PIf * d)) * 1.05f * 2.f) / 2.f, 1.f, 5.f); const float step = d * .62f; float r = 0.f;
    // As many rings as leave a hole its neck comes up through.
    for (int k = 0; k < 12; k++) { r = coiled / (2.f * PIf * turns) + step * turns * .5f; if (r - step * turns > d * .55f || turns <= 1.f) break; turns -= .5f; }
    const int n = (int)(turns * 26.f); const float ends = PIf * .5f, begins = ends - 2.f * PIf * turns;     // it ends at the back, going to the left
    V3 last = mid, before = mid;
    for (int i = 0; i <= n; i++) {
        const float u = (float)i / (float)n, a = begins + 2.f * PIf * turns * u, rr = r - step * turns * u; before = last;
        last = add(mid, add(add(mul(side, cosf(a) * rr), mul(way, -sinf(a) * rr)), v3(0.f, 0.f, d * .74f * turns * mostf(u - .5f / turns, 0.f)))); PUSH(w->m, p, last);
    }
    const V3 on = unit(sub(last, before)), head = add(add(mid, mul(way, r * .30f + neck * .16f)), add(mul(side, sway * l), v3(0.f, 0.f, last.c[2] + neck * (.36f + raise)))), aim = unit(add(way, v3(0.f, 0.f, -.12f)));
    V3s s = {0}; const V3 hold_ = p.p[p.n - 1];
    (void)slung(w, hold_, mul(on, 1.1f), head, mul(aim, 1.3f), neck, unit(add(mul(way, .55f), mul(side, .65f))), 1.f, &s);
    for (size_t i = 1; i < s.n; i++) PUSH(w->m, p, s.p[i]);
    *out = aim;
    return p;
}
static Laid heaped(const Row *w, V3s p) {
    const SerpentLine l = through(w, p, v3(0.f, 0.f, 1.f), 300); Laid o = lay(w, &l, l.long_ - w->long_, NULL);
    for (size_t i = 0; i < w->row.n; i++) o.at.p[i].c[2] += w->under.p[i];
    o.end.c[2] += w->under.p[w->row.n - 1];
    return o;
}
static void shake(const Row *w, float t, float much, Now *o) {               // the tip of its tail up and shaken faster than is seen
    const size_t n = w->row.n; const int many = (int)mostf((float)n * .10f, 2.f);
    for (int i = many; i-- > 0;) {
        const float u = 1.f - (float)i / (float)many; const V3 next = o->laid.at.p[i + 1], was = o->laid.at.p[i]; const float l = len(sub(next, was)), a = much * u * 1.25f; V3 way = unit(sub(was, next)); const V3 side = unit(cross(v3(0.f, 0.f, 1.f), way));
        way = unit(add(add(mul(way, cosf(a)), v3(0.f, 0.f, sinf(a))), mul(side, .16f * u * much * sinf(t * 2.f * PIf * 14.f + u))));
        o->laid.at.p[i] = add(next, mul(way, l)); o->laid.turn.p[i] = serpent_framed(mul(way, -1.f), unit(add(v3(0.f, 0.f, 1.f), mul(way, .01f))));
    }
}
static void coil(const Row *w, float t, Now *o) {
    const float a = 2.f * PIf * t * turnsf(w, 4.f), b = 2.f * PIf * t * turnsf(w, 2.6f); V3 aim;
    o->laid = heaped(w, heap(w, .010f * sinf(a), .02f * sinf(b), &aim));
    if (w->a->much > 1.) shake(w, t, withinf((float)w->a->much - 1.f, 0.f, 1.f), o);
    o->look = serpent_framed(unit(add(aim, mul(leftward(ahead(w)), .10f * sinf(a + 1.f)))), v3(0.f, 0.f, 1.f)); o->has_look = w->head != NO_BONE;
    o->breath = .035f * (.5f + .5f * sinf(b)); o->lick = lick(w, t, 2.2f); o->is = true;
}
static Laid copied(const Row *w, const Laid *l) { Laid o = *l; o.at = (V3s){0}; o.turn = (Quats){0}; for (size_t i = 0; i < l->at.n; i++) { PUSH(w->m, o.at, l->at.p[i]); PUSH(w->m, o.turn, l->turn.p[i]); } return o; }
/// A way turned to another, by no more than so much.
static V3 no_more(V3 on, V3 to, float most_) {
    const float c = withinf(dot(on, to), -1.f, 1.f); if (acosf(c) <= most_) return to;
    const V3 out = sub(to, mul(on, c)); return len(out) < 1e-5f ? on : unit(add(mul(on, cosf(most_)), mul(unit(out), sinf(most_))));
}
/// All of a strike from the heap to where it hits, in so many steps: how it lies at each. It goes back the same way.
enum { STRIDES = 48 };
typedef struct { Laid at[STRIDES + 1]; float far[STRIDES + 1]; size_t neck; bool near; } Struck;          // far: how far on its way that is, 1 in all
/// How its neck is rolled: by itself not at all from bone to bone, and by as much more at each as brings its back up at its head. `own`: what the heap had beside that.
typedef struct { float all; Floats own; bool is; } Rolls;
static float round_to(float a, float near) { return a + 2.f * PIf * roundf((near - a) / (2.f * PIf)); }      // the same turn, told as whole rounds away from it as `near` is
static void rolled(const Row *w, Laid *l, V3s p, size_t k, Rolls *r, float keep) {
    const size_t last = p.n - 1; const V3 x = v3(1.f, 0.f, 0.f), z = v3(0.f, 0.f, 1.f); Quat q = l->turn.p[k - 1]; Quats still = {0};
    for (size_t i = 0; i < last; i++) { q = quat_norm(quat_mul(quat_between(quat_turn(q, x), unit(sub(p.p[i + 1], p.p[i]))), q)); PUSH(w->m, still, q); }
    const V3 d = quat_turn(q, x), is = quat_turn(q, z), up = sub(z, mul(d, d.c[2])); const float a = fabsf(d.c[2]) < .97f ? atan2f(dot(cross(is, up), d), dot(is, up)) : r->all;
    if (!r->is) {
        float had = 0.f; r->is = true;
        for (size_t i = 0; i < last; i++) { const Quat more = quat_mul(quat_inv(still.p[i]), l->turn.p[k + i]); had = round_to(2.f * atan2f(more.c[0], more.c[3]), had); PUSH(w->m, r->own, had); }
        r->all = round_to(a, had); for (size_t i = 0; i < last; i++) r->own.p[i] -= r->all * (float)(i + 1) / (float)last;
    } else r->all = round_to(a, r->all);
    for (size_t i = 0; i < last; i++) l->turn.p[k + i] = quat_norm(quat_mul(still.p[i], quat_axis(x, r->all * (float)(i + 1) / (float)last + r->own.p[i] * keep)));
}
/// Its neck drawn on a little, from `l` on: its head to `end`, coming there about along `way`, each bone its own length and none under the floor. As a rope
/// that is pulled does, it goes on from how it lay: so it unwinds, and neither folds nor rolls over.
static void pulled(const Row *w, Laid *l, size_t k, V3 end, V3 way, float most_, Rolls *r, float keep) {
    const size_t n = w->row.n, last = n - k; V3s p = {0}, even = {0}; for (size_t i = k; i < n; i++) PUSH(w->m, p, l->at.p[i]);
    PUSH(w->m, p, l->end); SIZED(w->m, even, p.n);
    const V3 from = p.p[0], off = sub(end, l->end), before = quat_turn(l->turn.p[k - 1], v3(1.f, 0.f, 0.f));
    for (size_t i = 0; i <= last; i++) p.p[i] = add(p.p[i], mul(off, eased((float)i / (float)last)));
    for (int pass = 0; pass < 24; pass++) {
        for (size_t i = 0; i < p.n; i++) even.p[i] = i && i < last ? lerp(p.p[i], mul(add(p.p[i - 1], p.p[i + 1]), .5f), pass < 4 ? .05f : 0.f) : p.p[i];
        for (size_t i = 0; i < p.n; i++) p.p[i] = even.p[i];
        p.p[last] = end; for (size_t i = last; i-- > 0;) { const float by = pass < 8 ? .35f * expf(-.6f * (float)(last - 1 - i)) : 0.f; p.p[i] = add(p.p[i + 1], mul(unit(lerp(unit(sub(p.p[i], p.p[i + 1])), mul(way, -1.f), by)), w->len_.p[k + i])); }
        p.p[0] = from;
        for (size_t i = 0; i < last; i++) {
            const V3 d = no_more(i ? unit(sub(p.p[i], p.p[i - 1])) : before, unit(sub(p.p[i + 1], p.p[i])), most_); V3 to = add(p.p[i], mul(d, w->len_.p[k + i])); const float low = w->under.p[k + i + 1 < n ? k + i + 1 : n - 1];
            if (to.c[2] < low) { to.c[2] = low; to = add(p.p[i], mul(unit(sub(to, p.p[i])), w->len_.p[k + i])); }
            p.p[i + 1] = to;
        }
    }
    for (size_t i = 0; i < last; i++) { l->at.p[k + i] = p.p[i]; l->way = unit(sub(p.p[i + 1], p.p[i])); }
    rolled(w, l, p, k, r, keep);
    l->end = p.p[last];
}
static Struck *struck(const Row *w, const Laid *ready) {
    size_t cap = 0; Struck *o = mem_grow(w->m, NULL, &cap, 1, sizeof *o); const V3 head = ready->end, x = v3(1.f, 0.f, 0.f); V3 aim = w->has_to ? w->to : add(add(ground(head), mul(ahead(w), w->long_ * .34f * (float)w->a->much)), v3(0.f, 0.f, w->long_ * .10f + w->thick));
    // No more of it than its neck leaves the heap, which is the ground it strikes from: what lies farther off than that is not reached.
    const size_t k = w->row.n * 31 / 50; o->neck = k; const V3 stands = ready->at.p[k]; const float most_ = (w->long_ - w->far.p[k]) * .93f, off = len(sub(aim, stands)); o->near = off <= most_ * 1.03f || !w->has_to;
    if (off > most_) aim = add(stands, mul(sub(aim, stands), most_ / off));
    const V3 d = unit(sub(aim, head)), to = sub(aim, mul(d, w->head != NO_BONE ? w->thick * .85f : 0.f)), back = add(head, add(mul(d, -.03f * w->long_), v3(0.f, 0.f, .02f * w->long_))), was = quat_turn(ready->turn.p[w->row.n - 1], x);
    float bend = .35f; for (size_t i = k; i < w->row.n; i++) bend = mostf(bend, 1.15f * acosf(withinf(dot(quat_turn(ready->turn.p[i], x), quat_turn(ready->turn.p[i - 1], x)), -1.f, 1.f)));
    o->at[0] = copied(w, ready); Rolls r = {0}; { V3s p = {0}; for (size_t i = k; i < w->row.n; i++) PUSH(w->m, p, ready->at.p[i]); PUSH(w->m, p, ready->end); rolled(w, &o->at[0], p, k, &r, 1.f); }
    for (int i = 1; i <= STRIDES; i++) {
        const float u = (float)i / (float)STRIDES, b = eased(u / .2f), g = withinf((u - .2f) / .8f, 0.f, 1.f); o->at[i] = copied(w, &o->at[i - 1]);
        pulled(w, &o->at[i], k, add(lerp(lerp(head, back, b), to, g), v3(0.f, 0.f, .03f * w->long_ * sinf(PIf * g))), unit(lerp(was, d, eased(u * 2.f))), bend + (leastf(bend, .42f) - bend) * eased(u / .8f), &r, 1.f - eased(u / .7f));
    }
    // A bend that runs along it takes each bone in its turn, and at once: every bone's own turn is evened out over the steps, but for the first and the last.
    const size_t n = w->row.n; Quats own[STRIDES + 1] = {{0}}, next = {0};
    for (int i = 0; i <= STRIDES; i++) for (size_t q = k; q < n; q++) { Quat a = quat_mul(quat_inv(o->at[i].turn.p[q - 1]), o->at[i].turn.p[q]); if (i && quat_dot(a, own[i - 1].p[q - k]) < 0.f) for (int c = 0; c < 4; c++) a.c[c] = -a.c[c]; PUSH(w->m, own[i], a); }
    SIZED(w->m, next, STRIDES + 1);
    for (size_t q = 0; q < n - k; q++) for (int pass = 0; pass < 40; pass++) {
        for (int i = 1; i < STRIDES; i++) for (int c = 0; c < 4; c++) next.p[i].c[c] = .25f * own[i - 1].p[q].c[c] + .5f * own[i].p[q].c[c] + .25f * own[i + 1].p[q].c[c];
        for (int i = 1; i < STRIDES; i++) own[i].p[q] = quat_norm(next.p[i]);
    }
    for (int i = 1; i < STRIDES; i++) {
        Laid *l = &o->at[i]; V3 here = l->at.p[k];
        for (size_t q = k; q < n; q++) { l->at.p[q] = here; l->turn.p[q] = quat_norm(quat_mul(l->turn.p[q - 1], own[i].p[q - k])); l->way = quat_turn(l->turn.p[q], x); here = add(here, mul(l->way, w->len_.p[q])); }
        l->end = here;
    }
    // As far on as its head has come and its bones have turned, half and half: it goes evenly, and none of them all at once.
    float gone[2][STRIDES + 1] = {{0.f}};
    for (int i = 1; i <= STRIDES; i++) {
        float most_turn = 0.f; for (size_t q = k; q < w->row.n; q++) most_turn = mostf(most_turn, quat_degrees(quat_mul(quat_inv(quat_mul(quat_inv(o->at[i - 1].turn.p[q - 1]), o->at[i - 1].turn.p[q])), quat_mul(quat_inv(o->at[i].turn.p[q - 1]), o->at[i].turn.p[q]))));
        gone[0][i] = gone[0][i - 1] + len(sub(o->at[i].end, o->at[i - 1].end)); gone[1][i] = gone[1][i - 1] + most_turn;
    }
    for (int i = 0; i <= STRIDES; i++) o->far[i] = .3f * gone[0][i] / mostf(gone[0][STRIDES], 1e-6f) + .7f * gone[1][i] / mostf(gone[1][STRIDES], 1e-6f);
    return o;
}
static bool strike(const Row *w, const Laid *ready, const Struck *all, float t, Now *o, V3 *hit) {
    const float s = w->seconds - (float)w->a->hold, h = (float)w->a->hold;
    // Drawn back and still; there in a tenth of a second; a moment's hold; drawn back slower.
    const float u = .45f * serpent_step(.03f * s, .37f * s, t) + .55f * serpent_step(.26f * s, .50f * s, t), back = 1.f - serpent_step(.54f * s + h, .98f * s + h, t), out = u * back; int i = 0; while (i + 2 <= STRIDES && all->far[i + 1] < out) i++;
    const float on = withinf((out - all->far[i]) / mostf(all->far[i + 1] - all->far[i], 1e-6f), 0.f, 1.f);
    const Laid *a = &all->at[i], *b = &all->at[i + 1]; const V3 x = v3(1.f, 0.f, 0.f); o->laid = copied(w, a); V3 here = a->at.p[all->neck];
    for (size_t q = all->neck; q < w->row.n; q++) { o->laid.at.p[q] = here; o->laid.turn.p[q] = quat_slerp(a->turn.p[q], b->turn.p[q], on); o->laid.way = quat_turn(o->laid.turn.p[q], x); here = add(here, mul(o->laid.way, w->len_.p[q])); }
    o->laid.end = here;
    const V3 d = unit(sub(all->at[STRIDES].end, ready->end));
    o->open = bump(.33f * s, .44f * s, .52f * s, .62f * s + h * .3f, t); o->fangs = o->open; o->has_look = w->head != NO_BONE;
    if (o->has_look) o->look = quat_slerp(ready->turn.p[w->row.n - 1], serpent_framed(unit(add(d, v3(0.f, 0.f, .55f * o->open))), v3(0.f, 0.f, 1.f)), serpent_step(0.f, .3f, out));
    *hit = v3(.49f * s, 0.f, 0.f); o->is = true;
    return all->near;
}
static void rear(const Row *w, float t, Now *o) {
    const float a = 2.f * PIf * t * turnsf(w, 4.f), b = 2.f * PIf * t * turnsf(w, 2.f), l = w->long_, high = w->a->high.is ? (float)w->a->high.v : l * .30f, up = leastf(high * 1.32f, l * .62f), low = l - up * .92f; const V3 way = ahead(w), side = leftward(way), mid = floor_mid(w); V3s p = {0};
    // What lies on the floor lies in an S behind it, and turns up over a hand's breadth.
    const float wave = low * .62f, width = wave * .24f, span = low * .72f;
    for (int i = 0; i <= 40; i++) { const float y = (float)i / 40.f, still = 1.f - serpent_step(.78f, 1.f, y); PUSH(w->m, p, add(mid, add(mul(way, span * (y - .75f)), mul(side, width * still * sinf(2.f * PIf * y * span / wave))))); }
    const V3 foot = p.p[p.n - 1], head = add(add(foot, mul(way, up * .10f)), add(mul(side, .10f * up * sinf(a) * (float)w->a->much), v3(0.f, 0.f, high)));
    const V3 set = mul(unit(add(way, v3(0.f, 0.f, .55f))), high * .75f), come = mul(unit(add(way, v3(0.f, 0.f, .05f))), high * 1.05f);
    for (int i = 1; i <= 30; i++) PUSH(w->m, p, bent(foot, set, head, come, (float)i / 30.f));
    o->laid = heaped(w, p);
    const V3 look = unit(add(w->has_to ? unit(sub(w->to, o->laid.end)) : way, add(mul(side, -.10f * sinf(a)), v3(0.f, 0.f, -.10f)))); o->look = serpent_framed(look, v3(0.f, 0.f, 1.f)); o->has_look = w->head != NO_BONE;
    o->hood = withinf((float)w->a->much, 0.f, 1.f) * (.94f + .06f * sinf(b)); o->breath = .02f * (.5f + .5f * sinf(b)); o->lick = lick(w, t, 2.f); o->is = true;
}
static void dead(const Row *w, float t, Now *o) {
    const float s = w->seconds, fit = 1.f - serpent_step(.30f * s, .72f * s, t); const V3 way = ahead(w), side = leftward(way), mid = floor_mid(w); const float l = w->long_; V3s p = {0};
    // It throws itself about, more slowly each time, and lies as it falls, belly up from the neck back.
    for (int i = 0; i <= 60; i++) { const float y = (float)i / 60.f, a = 2.f * PIf * (y * 1.25f + .055f * sinf(t * 6.2f + y * 3.f) * fit); PUSH(w->m, p, add(mid, add(mul(way, l * .76f * (y - .5f) + .022f * l * sinf(a * 1.7f)), mul(side, l * (.085f + .03f * fit * sinf(t * 5.f)) * sinf(a + .6f))))); }
    const SerpentLine ln = through(w, p, v3(0.f, 0.f, 1.f), 200);
    o->laid = lay_flat(w, &ln, ln.long_ - w->long_, NULL);
    o->roll = PIf * serpent_step(.24f * s, .86f * s, t); o->open = .30f * serpent_step(.5f * s, .9f * s, t); o->is = true;
}
/// Out of the ground and up, bent over at its top; swaying, its mouth open.
static void rise(const Row *w, float t, Now *o) {
    const float l = w->long_, high = w->a->high.is ? (float)w->a->high.v : l * .55f, s = w->seconds, up = serpent_step(0.f, leastf(.42f * s, 1.8f), t), a = 2.f * PIf * t * turnsf(w, 3.4f), come = up * high; const V3 way = ahead(w), side = leftward(way), mid = w->has_to ? ground(w->to) : floor_mid(w); V3s p = {0};
    const float lean = .10f * high * sinf(a) * up, over = serpent_step(.35f, 1.f, up);
    for (int i = 0; i <= 12; i++) PUSH(w->m, p, add(mid, v3(0.f, 0.f, -l * (1.f - (float)i / 12.f))));
    for (int i = 1; i <= 24; i++) { const float y = (float)i / 24.f; PUSH(w->m, p, add(mid, add(add(mul(way, high * .52f * over * y * y * y), mul(side, lean * y * y)), v3(0.f, 0.f, high * (y - .16f * over * y * y * y * y))))); }
    const SerpentLine ln = through(w, p, mul(way, -1.f), 300); const float out = come / high * (ln.long_ - l) + l;
    o->laid = lay(w, &ln, out - w->long_, NULL);
    o->lips = bump(.18f * s, .40f * s, .78f * s, .97f * s, t) * (.85f + .15f * sinf(a * 2.f)) * (float)w->a->much; o->open = o->lips; o->is = true;
}
/// Up out of the ground, over and in again, head first.
static void breach(const Row *w, float t, Now *o) {
    const float l = w->long_, high = w->a->high.is ? (float)w->a->high.v : l * .34f, far = w->a->far.is ? (float)w->a->far.v : l * .80f, s = w->seconds; const V3 way = ahead(w), from = w->a->path.n ? waypoints(w).p[0] : add(floor_mid(w), mul(way, -far * .5f)); V3s p = {0};
    // Under the ground it goes straight on as it goes in.
    const float under = l * 1.15f / sqrtf(far * far + 16.f * high * high);
    for (int i = -20; i <= 50; i++) {
        const float x = (float)i / 30.f, y = x < 0.f ? x * 1.5f * under : x > 1.f ? 1.f + (x - 1.f) * 1.5f * under : x;
        PUSH(w->m, p, add(from, add(mul(way, far * y), v3(0.f, 0.f, x < 0.f ? 4.f * high * y : x > 1.f ? 4.f * high * (1.f - y) : 4.f * high * y * (1.f - y)))));
    }
    const SerpentLine ln = through(w, p, v3(0.f, 0.f, 1.f), 180); const float u = t / s;
    o->laid = lay(w, &ln, (ln.long_ - l) * (u + .08f * sinf(2.f * PIf * u)), NULL);
    o->lips = bump(.05f, .30f, .48f, .62f, u) * (float)w->a->much; o->open = o->lips; o->is = true;
}

// ---- what hangs by one end
static void begun(const Row *w, const Laid *was, V3 *a, V3 *on, V3 *up) { *a = was->at.p[0]; *on = quat_turn(was->turn.p[0], v3(1.f, 0.f, 0.f)); *up = quat_turn(was->turn.p[0], v3(0.f, 0.f, 1.f)); (void)w; }
/// Each bone turned from the one before it: `bend` round its own side and up, in radians for all of the row.
typedef struct { float up, side; } Bend;
static void curved_(const Row *w, const Laid *was, const Bend *b, Now *o) {
    V3 a, on, up; begun(w, was, &a, &on, &up); o->laid = copied(w, was); Quat q = was->turn.p[0];
    for (size_t i = 0; i < w->row.n; i++) {
        q = quat_norm(quat_mul(q, quat_mul(quat_axis(v3(0.f, 0.f, 1.f), b[i].side), quat_axis(v3(0.f, 1.f, 0.f), -b[i].up))));
        o->laid.at.p[i] = a; o->laid.turn.p[i] = q; on = quat_turn(q, v3(1.f, 0.f, 0.f)); a = add(a, mul(on, w->len_.p[i]));
    }
    o->laid.end = a; o->laid.way = on; o->laid.up = quat_turn(q, v3(0.f, 0.f, 1.f)); o->is = true;
}
static Bend *bends(const Row *w) { Bend *b = NULL; size_t cap = 0; b = mem_grow(w->m, NULL, &cap, w->row.n, sizeof *b); memset(b, 0, w->row.n * sizeof *b); return b; }
static void sway(const Row *w, const Laid *was, float t, Now *o) {
    Bend *b = bends(w); const float n = (float)w->row.n, f1 = turnsf(w, 4.f), f2 = turnsf(w, 2.7f), f3 = turnsf(w, 5.5f), m = (float)w->a->much, p1 = 6.3f * rnd(w, 1), p2 = 6.3f * rnd(w, 2), p3 = 6.3f * rnd(w, 4);
    // Waves that run out along it, the tip the last and the most; it never hangs quite straight.
    for (size_t i = 0; i < w->row.n; i++) {
        const float u = ((float)i + .5f) / n, k = (.35f + 1.5f * u * u) / n * m;
        b[i].side = k * (1.05f * sinf(2.f * PIf * t * f1 - 3.6f * u + p1) + .45f * sinf(2.f * PIf * t * f2 - 6.f * u + p2)); b[i].up = k * (.80f * sinf(2.f * PIf * t * f3 - 3.1f * u + p3) + .40f * sinf(2.f * PIf * t * f2 - 5.f * u + p1) + 1.5f * u * (rnd(w, 5) - .35f));
    }
    curved_(w, was, b, o);
}
static void curl(const Row *w, const Laid *was, float t, Now *o) {
    Bend *b = bends(w); const float n = (float)w->row.n, turns = w->a->turns != 0. ? (float)w->a->turns : 1.6f * (float)w->a->much, s = w->seconds, on = serpent_step(0.f, .55f * (s - (float)w->a->hold), t);
    for (size_t i = 0; i < w->row.n; i++) { const float u = ((float)i + .5f) / n, mine = serpent_step(1.f - u, 1.45f - .6f * u, on * 1.45f); b[i].up = -2.f * PIf * turns * u * u * 3.f / n * mine; b[i].side = .35f * u / n * mine; }      // to its own underside, the tip first
    curved_(w, was, b, o);
}
static void slam(const Row *w, const Laid *was, float t, Now *o, V3 *hit) {
    Bend *b = bends(w); V3 a, on, up; begun(w, was, &a, &on, &up); const float n = (float)w->row.n, s = w->seconds - (float)w->a->hold, back = bump(0.f, .38f * s, .44f * s, .56f * s, t), down = serpent_step(.43f * s, .60f * s, t), m = (float)w->a->much;
    // Which way it comes down: to `to`, or to its underside.
    const Quat inv = quat_inv(was->turn.p[0]); const V3 d = w->has_to ? quat_turn(inv, unit(sub(w->to, a))) : quat_turn(inv, unit(add(mul(up, -1.f), v3(0.f, 0.f, -.12f)))); const float round_ = atan2f(d.c[1], -d.c[2]), lean = acosf(withinf(d.c[0], -1.f, 1.f)), let = 1.f - serpent_step(.72f * s + (float)w->a->hold, s + (float)w->a->hold, t);
    for (size_t i = 0; i < w->row.n; i++) {
        // The whip runs out along it: what is near the root has come down before the tip begins.
        const float u = ((float)i + .5f) / n, late = serpent_step(u * .45f, .55f + u * .45f, down), k = (-1.15f * back * (.6f + .8f * u) + lean * late * (u < .5f ? 2.50f : -.72f) - 2.4f * u * sinf(PIf * late) * .9f + .12f * late * u) / n * m * let;
        b[i].up = -k * cosf(round_); b[i].side = k * sinf(round_);
    }
    curved_(w, was, b, o);
    *hit = v3(.60f * s, 0.f, 0.f);
}
/// From one place to another round where it hangs, not through that: what lies on its other side is swung to.
static V3 swung(V3 round, V3 from, V3 to, float t) {
    const V3 p = sub(from, round), q = sub(to, round); const float a = len(p), b = len(q);
    if (a < 1e-4f || b < 1e-4f) return lerp(from, to, t);
    return add(round, mul(quat_turn(quat_slerp(STILL, quat_between(unit(p), unit(q)), t), unit(p)), a + (b - a) * t));
}
static bool reach(const Row *w, const Laid *was, float t, Now *o) {
    const float s = w->seconds - (float)w->a->hold, h = (float)w->a->hold, out = serpent_step(.06f * s, .52f * s, t) * (1.f - serpent_step(.60f * s + h, s + h, t)); V3 a, on, up; begun(w, was, &a, &on, &up);
    const V3 tip = was->end, d = sub(w->to, a), mid = add(swung(a, tip, w->to, out), mul(up, .10f * w->long_ * sinf(PIf * out))); const V3 way = unit(add(unit(d), mul(up, -.35f))); V3s p = {0};
    (void)slung(w, a, mul(on, 1.f), mid, mul(unit(lerp(was->way, way, out)), 1.f), w->long_, unit(add(mul(up, .8f), mul(cross(up, on), .6f))), 1.f, &p); const SerpentLine l = through(w, p, up, 200);
    o->laid = lay(w, &l, 0.f, NULL); o->is = true;
    return len(d) < w->long_;
}
/// Its end wound round something: a post along `axis` through `to`, `r` thick; the tip goes round first.
static bool wrap(const Row *w, const Laid *was, float t, Now *o) {
    const float s = w->seconds - (float)w->a->hold, go = serpent_step(.05f * s, .45f * s, t), wind = serpent_step(.36f * s, 1.f * s, t), r0 = w->a->r.is ? (float)w->a->r.v : w->thick * .6f; V3 a, on, up; begun(w, was, &a, &on, &up);
    V3 ax = unit(v3((float)w->a->axis.c[0], (float)w->a->axis.c[1], (float)w->a->axis.c[2])); ax = len(ax) > .5f ? ax : v3(0.f, 0.f, 1.f);
    const V3 rel = sub(a, w->to); V3 out = sub(rel, mul(ax, dot(rel, ax))); const float off = len(out); if (off < 1e-4f) out = cross(ax, fabsf(ax.c[0]) < .8f ? v3(1.f, 0.f, 0.f) : v3(0.f, 1.f, 0.f)); out = unit(out); const V3 side = cross(ax, out);
    // Where it first touches, and how thick it is there: from its root on, so much is wanted to come there.
    const float hand = w->a->turns < 0. ? -1.f : 1.f; float come = len(sub(w->to, a)); size_t k = 0;
    while (k + 1 < w->row.n && w->far.p[k] < come) k++;
    const float thick = w->wide.p[k], r = r0 + thick * .92f, rest = w->long_ - come; bool near = come + r * 1.5f < w->long_;
    float turns = w->a->turns != 0. ? fabsf((float)w->a->turns) : withinf(rest / (2.f * PIf * (r0 + thick * .6f)) * .92f, .4f, 6.f);
    V3s p = {0}, ups = {0}; const float pitch = thick * 2.25f, all = 2.f * PIf * turns * wind, climbs = dot(rel, ax) > 0.f ? -1.f : 1.f;
    // It comes to the post at its side and lays itself round.
    const float a0 = off > r ? acosf(r / off) : 0.f; const V3 touch = add(w->to, add(mul(out, cosf(a0) * r), mul(side, hand * sinf(a0) * r))), tang = unit(add(mul(out, -sinf(a0)), mul(side, hand * cosf(a0)))); V3s q = {0};
    const V3 tip_was = was->at.p[k], to = swung(a, tip_was, touch, go);
    (void)slung(w, a, on, to, unit(lerp(was->way, tang, go)), mostf(len(sub(to, a)) * 1.06f, w->far.p[k] * .98f), up, .5f, &q);
    for (size_t i = 0; i < q.n; i++) { PUSH(w->m, p, q.p[i]); PUSH(w->m, ups, unit(lerp(up, sub(q.p[i], w->to), (float)i / (float)q.n))); }
    const int n = (int)mostf(all * 5.f, 1.f); float turned = a0, far = len(sub(to, a)); size_t j0 = k; while (j0 + 1 < w->row.n && w->far.p[j0] < far) j0++;
    for (int i = 1; i <= n && all > .002f; i++) {
        turned = a0 + all * (float)i / (float)n; size_t j = k; while (j + 1 < w->row.n && w->far.p[j] < far) j++;
        const float rr = r - (w->wide.p[j0] - w->wide.p[j]) * .92f; const V3 ray = add(mul(out, cosf(turned)), mul(side, hand * sinf(turned)));
        PUSH(w->m, p, add(add(w->to, sub(to, touch)), add(mul(ray, rr), mul(ax, climbs * pitch * (turned - a0 - 1.f + expf(a0 - turned)) / (2.f * PIf))))); PUSH(w->m, ups, ray); far += all / (float)n * rr;
    }
    // What is not yet round it goes on from there, its tip bowed in.
    const V3 end = p.p[p.n - 1]; V3 dir = unit(lerp(was->way, unit(add(mul(out, -sinf(turned)), mul(side, hand * cosf(turned)))), go)); const V3 in = unit(sub(sub(w->to, end), mul(ax, dot(sub(w->to, end), ax)))); V3 here = end;
    for (int i = 1; i <= 14; i++) { const float l = w->long_ * .08f; dir = unit(add(dir, mul(in, .10f + .25f * wind))); here = add(here, mul(dir, l)); PUSH(w->m, p, here); PUSH(w->m, ups, mul(in, -1.f)); }
    // Its points stand as close as they came: evenly now, and as many in every frame, or a turn that only begins would kink it.
    enum { EVEN = 72 };
    V3s even = {0}, over = {0}; Floats gone = {0}; float whole = 0.f; size_t on_ = 0;
    for (size_t i = 0; i < p.n; i++) { whole += i ? len(sub(p.p[i], p.p[i - 1])) : 0.f; PUSH(w->m, gone, whole); }
    for (int i = 0; i <= EVEN; i++) {
        const float at = whole * (float)i / (float)EVEN; while (on_ + 2 < p.n && gone.p[on_ + 1] < at) on_++;
        const float u = withinf((at - gone.p[on_]) / mostf(gone.p[on_ + 1] - gone.p[on_], 1e-6f), 0.f, 1.f); PUSH(w->m, even, lerp(p.p[on_], p.p[on_ + 1], u)); PUSH(w->m, over, lerp(ups.p[on_], ups.p[on_ + 1], u));
    }
    SerpentLine l = through(w, even, up, even.n * 4); ups = over;
    for (size_t i = 0; i < l.p.n; i++) { const V3 u = ups.p[(size_t)((float)i / (float)l.p.n * (float)(ups.n - 1))]; SerpentAt *f = &l.p.p[i]; const V3 v = sub(lerp(f->up, u, go), mul(f->way, dot(lerp(f->up, u, go), f->way))); if (len(v) > 1e-3f) { f->up = unit(v); f->side = cross(f->up, f->way); } }
    o->laid = lay(w, &l, 0.f, NULL); o->is = true;
    return near;
}

// ---- slime
typedef struct { V3 at; float tall, lean, lag; V3 way; float bow; } Blob;
static float ring_down(float t, float every, float soft) { return t < 0.f ? 0.f : expf(-t / soft) * sinf(2.f * PIf * t / every); }
static void squash(const Row *w, const Blob *b, Pose p, float by) {
    const float tall = mostf(b->tall, .06f), out = powf(tall, -.5f); const float tilt = .9f * (b->lean + b->lag); const V3 foot = w->at.p[0]; const V3 low = v3(foot.c[0], foot.c[1], 0.f);
#define SET(j_, at_, s_, tip_) do { const size_t bone = (j_); const Trs *own = &AT(w->rest, bone); Trs g = {at_, quat_norm(quat_mul(quat_axis(unit(cross(v3(0.f, 0.f, 1.f), b->way)), tip_), own->r)), s_}, up_ = w->up == NO_BONE ? TRS_HERE : AT(w->rest, w->up), l_ = trs_from(&g, &up_); AT(p, bone) = by < 1.f ? trs_mix(&AT(p, bone), &l_, by) : l_; } while (0)
    for (size_t i = 0; i < 3; i++) {
        // Along each of these x is up.
        const float up = (w->at.p[i].c[2] - low.c[2]) * tall, u = (float)i / 2.f; const V3 push_ = add(mul(b->way, b->lean * u * u * w->high + b->lag * u * w->high), v3(0.f, 0.f, 0.f));
        SET(w->row.p[i], add(add(add(low, b->at), v3(0.f, 0.f, up)), push_), v3(tall, out, out), tilt * u);
    }
    for (int i = 0; i < 6; i++) {
        const V3 d = sub(AT(w->rest, w->side[i]).t, low), way = unit(ground(d)); const float swell = 1.f + b->bow * (.6f + .5f * dot(way, b->way) + .25f * sinf((float)i * 2.1f));
        SET(w->side[i], add(add(low, b->at), add(mul(ground(d), out * swell), add(v3(0.f, 0.f, d.c[2] * tall), mul(b->way, (b->lean * .16f + b->lag * .4f) * w->high)))), v3(tall, out, out), tilt * .3f);
    }
#undef SET
}
static void slime(const Row *w, float t, Pose p, float by, V3 *root, bool *rooted, V3 *hit) {
    const float s = w->seconds, m = (float)w->a->much; const V3 front = v3(0.f, -1.f, 0.f), way = w->has_to ? (len(ground(sub(w->to, w->at.p[0]))) > 1e-3f ? unit(ground(sub(w->to, w->at.p[0]))) : front) : front; Blob b = {.tall = 1.f, .way = way};
    switch (w->is) {
        case HOP: {
            // Down, up and off, over, and down again flat; what is left of it rings into the next.
            const float every = s / mostf(roundf(s / hop_time(w)), 1.f), n = floorf(t / every), x = t / every - n, off = .30f, down_ = .72f, far = w->a->far.is ? (float)w->a->far.v : pace(w) * every, high = w->a->high.is ? (float)w->a->high.v : .42f * w->high, u = withinf((x - off) / (down_ - off), 0.f, 1.f), after = x >= down_ ? x - down_ : x + 1.f - down_;
            const float gone = far * u; b.at = v3(0.f, 0.f, 4.f * high * u * (1.f - u));
            b.tall = 1.f - .34f * m * bump(.02f, .22f, .24f, .32f, x) + .30f * m * bump(.26f, .36f, .42f, .60f, x) - .44f * m * ring_down(after, .34f, .16f);
            b.lean = .10f * m * bump(.20f, .32f, .40f, .60f, x) - .10f * m * bump(.55f, .70f, .74f, .86f, x); b.lag = -.14f * m * sinf(PIf * u) + .10f * m * ring_down(after, .30f, .14f); b.bow = .16f * m * ring_down(after, .30f, .12f);
            const float all = n * far + gone;
            if (w->a->travel) { *root = mul(way, all); *rooted = true; } else if (w->round) { b.at = add(b.at, mul(way, all - far / every * t)); } else b.at = add(b.at, mul(way, all));
            break;
        }
        case LUNGE: {
            const float q = s - (float)w->a->hold, u = withinf((t - .34f * q) / (.20f * q), 0.f, 1.f), far = w->has_to ? mostf(len(ground(sub(w->to, w->at.p[0]))) - w->thick * .35f, 0.f) : w->thick * 1.2f, after = t - .54f * q;
            b.at = add(mul(way, far * u), v3(0.f, 0.f, 4.f * .5f * w->high * u * (1.f - u)));
            b.tall = 1.f - .42f * m * bump(.02f * q, .24f * q, .30f * q, .38f * q, t) + .45f * m * bump(.34f * q, .42f * q, .46f * q, .55f * q, t) - .50f * m * ring_down(after, .36f, .22f); b.lean = -.22f * m * bump(.05f * q, .28f * q, .32f * q, .38f * q, t) + .45f * m * bump(.35f * q, .42f * q, .50f * q, .60f * q, t); b.bow = .22f * m * ring_down(after, .32f, .2f);
            *hit = v3(.54f * q, 0.f, 0.f);
            break;
        }
        case MELT: { const float u = serpent_step(0.f, .92f, t / s); b.tall = 1.f + (.24f - 1.f) * u + .05f * sinf(t * 9.f) * (1.f - u) * u * 4.f; b.bow = .16f * u + .10f * sinf(t * 5.f) * (1.f - u); b.lean = .05f * sinf(t * 7.f) * (1.f - u); break; }
        default: {
            const float a = 2.f * PIf * t * turnsf(w, 2.f), c = 2.f * PIf * t * turnsf(w, 4.f);
            b.tall = 1.f + .050f * m * sinf(a) + .018f * m * sinf(a * 2.f + 1.f); b.way = v3(cosf(c), sinf(c), 0.f); b.lean = .045f * m; b.lag = .02f * m * sinf(a - .8f); b.bow = .025f * m * sinf(a - 1.3f);
        }
    }
    squash(w, &b, p, by);
}

// ---- onto the clip
static Laid as_it_is(const Row *w, Pose g) {
    Laid o = {0}; const size_t n = w->row.n;
    for (size_t i = 0; i < n; i++) {
        const Trs *now = &AT(g, w->row.p[i]), *rest = &AT(w->rest, w->row.p[i]);
        PUSH(w->m, o.at, now->t); PUSH(w->m, o.turn, quat_norm(quat_mul(quat_mul(now->r, quat_inv(rest->r)), w->turn.p[i])));
    }
    o.way = quat_turn(o.turn.p[n - 1], v3(1.f, 0.f, 0.f)); o.up = quat_turn(o.turn.p[n - 1], v3(0.f, 0.f, 1.f)); o.end = add(o.at.p[n - 1], mul(o.way, w->len_.p[n - 1]));
    return o;
}
static void bend_(Pose p, size_t j, Quat by, float much) { if (j != NO_BONE && much > 1e-4f) { Trs *t = &AT(p, j); t->r = quat_norm(quat_mul(t->r, quat_slerp(STILL, by, much))); } }
/// Between two turns the way it was begun, though the other way about has become the shorter: what is turned to goes on by itself meanwhile.
static Quat onward(Quat a, Quat b, float t) {
    const float d = withinf(quat_dot(a, b), -1.f, 1.f), all = acosf(d), s = sinf(all);
    if (s < 1e-3f) return t < .5f && d < 0.f ? a : quat_norm(d < 0.f ? b : (Quat){{a.c[0] + (b.c[0] - a.c[0]) * t, a.c[1] + (b.c[1] - a.c[1]) * t, a.c[2] + (b.c[2] - a.c[2]) * t, a.c[3] + (b.c[3] - a.c[3]) * t}});
    const float x = sinf((1.f - t) * all) / s, y = sinf(t * all) / s; Quat o;
    for (int k = 0; k < 4; k++) o.c[k] = a.c[k] * x + b.c[k] * y;
    return quat_norm(o);
}
static void put(const Row *w, const Now *o, float by, Pose p) {
    const size_t n = w->row.n; const Pose g = rig_where(w->m, w->f, p); Trs up = w->up == NO_BONE ? TRS_HERE : AT(g, w->up), meant = up; V3 was = v3(1.f, 1.f, 1.f);
    for (size_t i = 0; i < n; i++) {
        const size_t j = w->row.p[i]; const float u = (float)i / (float)n; Quat q = o->laid.turn.p[i];
        if (o->roll > 0.f) q = quat_mul(q, quat_axis(v3(1.f, 0.f, 0.f), o->roll * serpent_step(0.f, .35f, u + .1f)));
        // From its frame along the row to its own, which another skeleton may have any way.
        Trs now = {o->laid.at.p[i], quat_norm(quat_mul(quat_mul(q, quat_inv(w->turn.p[i])), AT(w->rest, j).r)), v3(1.f, 1.f, 1.f)};
        const float swell = 1.f + o->breath * bump(.30f, .45f, .60f, .78f, u);
        now.s = o->thin.n ? v3(o->thin.p[i], powf(o->thin.p[i], -.5f), powf(o->thin.p[i], -.5f)) : v3(1.f, swell, swell);
        Trs l = trs_from(&now, &meant), *to = &AT(p, j);
        if (quat_dot(l.r, w->had[i].c[3] > 1.5f ? to->r : w->had[i]) < 0.f) for (int k = 0; k < 4; k++) l.r.c[k] = -l.r.c[k];
        w->had[i] = l.r;
        if (by < 1.f) { const Quat r = onward(to->r, l.r, by); *to = trs_mix(to, &l, by); to->r = r; } else *to = l;
        up = trs_then(&up, to); meant = now; was = up.s;
    }
    // What hangs on its last bone is not swollen with it.
    for (size_t j = 0; j < p.n; j++) if (w->f->joints.p[j].parent == w->row.p[n - 1] && (o->thin.n || o->breath > 0.f)) for (int c = 0; c < 3; c++) AT(p, j).s.c[c] = w->f->joints.p[j].rest.s.c[c] / mostf(was.c[c], 1e-3f);
    if (o->has_look && w->head != NO_BONE) {
        const Quat rest = AT(w->rest, w->head).r, own = quat_mul(quat_inv(w->turn.p[n - 1]), rest); Trs *h = &AT(p, w->head); const Quat local = quat_norm(quat_mul(quat_inv(meant.r), quat_mul(o->look, own)));       // by where its neck is meant to be: on the way there it goes along
        // No neck turns its head farther than a right angle.
        const Quat still = w->f->joints.p[w->head].rest.r; const float a = quat_degrees(quat_mul(quat_inv(still), local));
        const Quat to = a > 80.f ? quat_slerp(still, local, 80.f / a * (1.f - serpent_step(110.f, 165.f, a))) : local; h->r = by < 1.f ? quat_slerp(h->r, to, by) : to;
    }
    // Pitch is round its left: down for the jaw, up for what is over it.
    const V3 left = v3(0.f, 1.f, 0.f);
    bend_(p, w->jaw, quat_axis(left, .95f), o->open * by); bend_(p, w->head, quat_axis(left, -.42f), o->open * by);
    // A viper's fangs come down from along its palate; a cobra's stand always.
    for (int i = 0; i < 2; i++) if (w->fang[i] != NO_BONE && w->head != NO_BONE) { bend_(p, w->fang[i], quat_axis(left, -1.35f), o->fangs * by); }
    for (int i = 0; i < 6; i++) if (w->lip[i] != NO_BONE) {
        // Each lobe turns out about its own side.
        bend_(p, w->lip[i], quat_axis(left, -.95f), withinf(o->lips, -.3f, 1.4f) * by);
    }
    if (w->tongue[0] != NO_BONE && o->lick > 0.f) { AT(p, w->tongue[0]).t = add(AT(p, w->tongue[0]).t, v3(w->thick * .62f * o->lick * by, 0.f, 0.f)); }
}
static void licked(const Row *w, const Now *o, float t, float by, Pose p) {
    if (!(o->lick > 0.f)) return;
    for (int i = 1; i < 3; i++) bend_(p, w->tongue[i], quat_axis(v3(0.f, 1.f, 0.f), .55f * sinf(t * 2.f * PIf * turnsf(w, .17f) - (float)i * .7f)), o->lick * by);
    bend_(p, w->jaw, quat_axis(v3(0.f, 1.f, 0.f), .10f), o->lick * by);
}

bool serpent_act(Mem *m, const Figure *f, Clip *c, const RSerpentAct *a, size_t first, NearAsk near, const char **why) {
    Mem own; Row w; const char *bad = NULL; const size_t n = c->frames.n; bool far = false; const float fps = c->fps;
    mem_open(&own);
    const size_t begin = first ? first : (size_t)withinf(roundf((float)a->from * fps), 0.f, (float)(n ? n - 1 : 0)), stop = a->end.is ? (size_t)withinf(roundf((float)a->end.v * fps), (float)begin, (float)(n ? n - 1 : 0)) : n - 1; const bool over = !first && (a->from > 0. || a->end.is);
    if (!n || !read_(&own, f, a, AT(c->frames, begin), near, &w, &bad)) { if (bad) *why = rig_words(m, "%s", bad); mem_close(&own); return !n; }
    w.fps = fps; w.seconds = mostf((float)(stop - begin) / fps, 1.f / fps); w.round = c->looped && !first && !over;
    if ((w.is == REACH || w.is == WRAP) && !w.has_to) { *why = rig_words(m, "serpent(\"%.*s\") needs to=, where it goes", (int)a->what.n, a->what.p); mem_close(&own); return false; }
    { size_t cap = 0; w.had = mem_grow(&own, NULL, &cap, w.row.n, sizeof *w.had); for (size_t i = 0; i < w.row.n; i++) w.had[i] = (Quat){{0.f, 0.f, 0.f, 2.f}}; }
    const Pose before = member_copy(&own, AT(c->frames, begin)); const Laid was = as_it_is(&w, rig_where(&own, f, before)); Laid ready = was; V3 hit = v3(-1.f, 0.f, 0.f);
    // What strikes from lying straight draws itself up first.
    if (w.is == STRIKE && !first && begin == 0) { V3 aim; ready = heaped(&w, heap(&w, 0.f, 0.f, &aim)); }
    const Struck *all = w.is == STRIKE ? struck(&w, &ready) : NULL;
    const float fade = first ? mostf((float)a->fade, w.is == COIL || w.is == REAR || w.is == IDLE || w.is == SLIDE || w.is == CRAWL ? leastf(.9f, w.seconds * .5f) : w.is == DEAD ? leastf(.45f, w.seconds * .3f) : .08f) : (float)a->fade;
    for (size_t i = begin; i <= stop; i++) {
        Mem one; mem_open(&one);
        Row q = w; q.m = &one; const float t = (float)(i - begin) / fps; Pose p = AT(c->frames, i); Now o = {0}; float by = 1.f;
        if (first || over) by = fade > 0.f ? eased(t / fade) : 1.f;
        if (over && stop + 1 < n) by *= fade > 0.f ? eased((w.seconds - t) / fade) : 1.f;
        // From how it hangs into the line it is drawn on, and out again.
        if (w.is == REACH || w.is == WRAP) by *= eased(t / (.32f * (w.seconds - (float)a->hold)));
        if (w.is == REACH) by *= eased((w.seconds - t) / (.32f * (w.seconds - (float)a->hold)));
        // It hangs on what may itself be moved: from where that is now.
        const bool hangs = w.up != NO_BONE && w.up != 0; const Laid now = hangs || over ? as_it_is(&q, rig_where(&one, f, p)) : was;
        if (w.slime) { V3 root = {{0.f, 0.f, 0.f}}; bool rooted = false; slime(&q, t, p, by, &root, &rooted, &hit); if (rooted) AT(p, 0).t = add(AT(p, 0).t, root); mem_close(&one); continue; }
        switch (w.is) {
            case SLIDE: slide(&q, t, &o); break; case IDLE: idle(&q, t, &o); break; case COIL: coil(&q, t, &o); break; case STRIKE: far |= !strike(&q, &ready, all, t, &o, &hit); break;
            case REAR: rear(&q, t, &o); break; case DEAD: dead(&q, t, &o); break; case CRAWL: crawl(&q, t, &o); break; case RISE: rise(&q, t, &o); break; case BREACH: breach(&q, t, &o); break;
            case BITE: { const float s = w.seconds; o.laid = copied(&q, &now); o.open = o.lips = bump(.05f * s, .42f * s, .50f * s, .62f * s, t) * (float)a->much; o.fangs = o.open; o.is = true; hit = v3(.62f * s, 0.f, 0.f); break; }
            case SWAY: sway(&q, &now, t, &o); break; case REACH: far |= !reach(&q, &now, t, &o); break; case WRAP: far |= !wrap(&q, &now, t, &o); break; case CURL: curl(&q, &now, t, &o); break; case SLAM: slam(&q, &now, t, &o, &hit); break;
            case HOP: case LUNGE: case MELT: case NO_ACT: default: break;
        }
        if (o.is) { put(&q, &o, by, p); licked(&q, &o, t, by, p); }
        if (o.rooted) AT(p, 0).t = add(AT(p, 0).t, o.root);
        if (o.is && w.hood != NO_BONE && (o.hood > 0.f || c->morphs.n)) {
            if (!c->morphs.n) for (size_t k = 0; k < n; k++) { Floats none = {0}; SIZED(m, none, f->morphs.n); FILL(none, 0.f); PUSH(m, c->morphs, none); }
            float *h = &AT(AT(c->morphs, i), w.hood); *h += (o.hood - *h) * by;
        }
        mem_close(&one);
    }
    // A tongue is put out and a worm draws itself out: no bone of theirs is pulled off its length.
    if (w.tongue[0] != NO_BONE) PUSH(m, c->roam.away, w.tongue[0]);
    if (w.is == CRAWL) for (size_t i = 0; i < w.row.n; i++) PUSH(m, c->roam.away, w.row.p[i]);
    // One that stays on its spot tells the game how far that has gone.
    if (!first && !over && !a->travel && !a->path.n && (w.is == SLIDE || w.is == CRAWL || (w.is == HOP && c->looped))) c->roam.goes = mul(w.slime ? v3(0.f, -1.f, 0.f) : ahead(&w), pace(&w) * w.seconds);
    if (hit.c[0] >= 0.f) PUSH(m, c->events, ((Event){.name = w.is == LUNGE ? "land" : "hit", .t = (float)begin / fps + hit.c[0]}));
    if (far && w.is == STRIKE) PUSH(m, c->notes, rig_words(m, "serpent(\"strike\"): to= is farther than it strikes, with its neck, %.2f m from its heap: it goes as near as it can", (double)w.long_ * .35));
    else if (far) PUSH(m, c->notes, rig_words(m, "serpent(\"%.*s\"): %s is farther than %s is long, %.2f m: it goes as near as it can", (int)a->what.n, a->what.p, "to=", rig_words(m, "%.*s", (int)a->row.n, a->row.p), (double)w.long_));
    mem_close(&own);
    return true;
}
