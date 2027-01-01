// From what is asked for to a picture and what is to be said of it. See draw.h; the C of `draw` of src/render/draw.rs.
#include "ask/card.h"
#include "far/see.h"
#include "base/sort.h"
#include "render/far.h"
#include "render/pool.h"
#include "render/volume.h"
#include <float.h>
#include <stdlib.h>

static Text text(const char *s) { return (Text){s, strlen(s)}; }
static uint32_t whole_(float x) { return (uint32_t)place((double)withinf(roundf(x), 0.f, 1e9f)); }
static const DrawClip *clip_of(const Given *g, int i) { return i < 0 ? NULL : &AT(g->model->clips, (size_t)i); }
/// A number as Rust writes it, with no `.0`.
static const char *plain(Mem *m, double x) {
    char t[REAL_ROOM + 1] = {0};
    size_t n = real_text(x, t);
    if (n > 2 && !memcmp(t + n - 2, ".0", 2)) n -= 2;
    return ask_say(m, "%.*s", (int)n, t);
}

// ---- which clip
static const char *clips_told(Mem *m, const DrawModel *a) {
    Bytes o = {0};
    for (size_t i = 0; i < a->clips.n; i++) { bytes_put(m, &o, ", ", i ? 2 : 0); bytes_put(m, &o, a->clips.p[i].name, strlen(a->clips.p[i].name)); }
    PUSH(m, o, 0);
    return (const char *)o.p;
}
/// The clip a thing goes by in this picture, or -1.
bool draw_clip(Mem *m, const DrawKit *kit, const Given *g, const Ask *ask, int *clip, const char **why) {
    (void)kit;
    const DrawModel *a = g->model;
    const SheetAsk *s = ask->has_sheet ? &ask->sheet : NULL;
    const char *all = s && s->clip ? s->clip : ask->has_video ? ask->video.clip : NULL, *name = g->ask.clip ? g->ask.clip : all;
    *clip = -1;
    if (name) {
        for (size_t i = 0; i < a->clips.n && *clip < 0; i++) if (!strcmp(a->clips.p[i].name, name)) *clip = (int)i;
        // A sheet's clip moves all that have it; what has none stands still.
        if (*clip >= 0 || !g->ask.clip) return true;
        *why = a->clips.n ? ask_say(m, "%s: no clip named %s; it has %s", a->name, name, clips_told(m, a)) : ask_say(m, "%s has no clips, and so no %s", a->name, name);
        return false;
    }
    // A film of one that moves shows it moving, unless it is only turned round.
    if (!a->clips.n || !((s && (s->frames > 1 || s->times != TIMES_EVEN)) || (ask->has_video && !ask->video.turn.is))) return true;
    if (a->clips.n == 1) { *clip = 0; return true; }
    *why = ask_say(m, "%s: name a clip: %s", a->name, clips_told(m, a));
    return false;
}

// ---- its hair
/// Metres of a pixel from which on the strips of a game show all there is to see of hair; the same for a coat all over a body, which is
/// nearly all there is to see of a beast; and how much of a pixel a strand is to be half as thick as, at least.
#define HAIR_SHOWS .0012f
#define COAT_SHOWS .006f
#define FINEST .2f

static DrawPose pose(const Given *g, int clip, const DrawCell *c) { return (DrawPose){clip, g->ask.time + c->time, c->off}; }
static size_t grooms(const DrawModel *a) { return a->body ? a->body->grooms : 0; }
static float size_of(const Xf *a) { return (float)cbrt(fabs(xf_size(a))); }
/// Whether a picture is so near that it shows its hair by the strand: a pixel of it is no wider than a small lock.
static bool shows_hair(const Given *g, int clip, const DrawCell *c, const Eye *eye, uint32_t across) {
    if (!g->combed) return false;
    const DrawModel *a = g->combed;
    Xf xf = draw_place(g, c);
    float size = size_of(&xf);
    bool shows = false;
    for (size_t i = 0; i < grooms(a) && !shows; i++) {
        Mem own;
        mem_open(&own);
        DrawGroom o = a->body->groom(a->of, i);
        V3s p = a->body->guides(a->of, &own, pose(g, clip, c), i);
        for (size_t k = 0; k < p.n && !shows; k += 23) shows = eye_pixel(eye, xf_point(&xf, p.p[k]), across) < (o.varied ? COAT_SHOWS : HAIR_SHOWS) * size * o.cm / .01f;
        mem_close(&own);
    }
    return shows;
}
/// A number by which floats sort as they are, and back.
static uint64_t in_order(float x) { return (uint64_t)((int64_t)rank(x) + INT64_C(2147483648)); }
static float of_order(uint64_t k) { int32_t b = (int32_t)((int64_t)k - INT64_C(2147483648)); float x; b ^= (int32_t)((uint32_t)(b >> 31) >> 1); memcpy(&x, &b, 4); return x; }
/// All the hair of a picture with no tree over its `parts` yet, as fine as a pixel shows: where strands are far thinner than that, fewer and thicker ones that cover as much, so
/// that they do not glitter and cost less. And what strips there are for it, which are among the `things`.
static bool hair(Mem *m, const DrawSet *all, const Things *things, const DrawCell *c, const Eye *eye, uint32_t across, bool exact, unsigned threads, Hair *out, HairParts *parts) {
    LIST(Tress, Tresses);
    LIST(Sheaf, Sheaves);
    Tresses made = {0};
    Sheaves sheaves = {0};
    // A picture has numbers for a million hairs: of more, in several coats, every so many are drawn and thicker.
    size_t crowd = 0;
    for (size_t i = 0; i < all->n; i++) if (all->given[i].ask.seen) for (size_t k = 0; k < grooms(all->given[i].model); k++) crowd += all->given[i].model->body->groom(all->given[i].model->of, k).roots;
    crowd = crowd / 1000000 + 1;
    for (size_t i = 0; i < all->n; i++) {
        const Given *g = &all->given[i];
        if (!g->ask.seen) continue;
        const DrawModel *a = g->model;
        Xf xf = draw_place(g, c);
        for (size_t k = 0; k < grooms(a); k++) {
            DrawPose at = pose(g, all->clips[i], c);
            DrawGroom o = a->body->groom(a->of, k);
            V3s p = a->body->guides(a->of, m, at, k);
            LIST(uint64_t, Ranks);
            Ranks pixels = {0};
            for (size_t j = 0; j < p.n; j += 7) PUSH(m, pixels, in_order(eye_pixel(eye, xf_point(&xf, p.p[j]), across)));
            if (!pixels.n) continue;
            sort_numbers(pixels.p, pixels.n);
            float scale = size_of(&xf), own = o.wide * 1e-6f * scale, pixel = of_order(AT(pixels, pixels.n / 10));
            // As many as hold the look of a lock at least.
            float of = mostf(leastf(FINEST * pixel / own, (float)o.roots / 2500.f), 1.f);
            size_t fewer = exact ? 1 : place((double)floorf(of));
            if (fewer < crowd) fewer = crowd;
            Tress t;
            a->body->strands(a->of, m, at, k, fewer, &t);
            for (size_t j = 0; j < t.at.n; j++) t.at.p[j] = xf_point(&xf, t.at.p[j]);
            for (size_t j = 0; j < t.wide.n; j++) t.wide.p[j] *= (float)fewer * scale;
            PUSH(m, made, t);
        }
    }
    for (size_t i = 0; i < things->n; i++) {
        const Thing *t = &things->p[i];
        bool strips = false;
        for (size_t k = 0; k < t->mats.n; k++) strips |= t->mats.p[k].hair;
        if (strips && !t->many.n) PUSH(m, sheaves, (Sheaf){t->mesh, t->xf, t->mats});
    }
    return hair_combs(m, all->kit->tables, made.p, made.n, sheaves.p, sheaves.n, threads, out, parts);
}

// ---- what fills the picture
/// Points that reach as far as many copies of a thing do, whichever way one looks: the corners of their boxes that lie farthest each of
/// many ways.
static void spread(Mem *m, const Mesh *a, const Xf *xf, const Twins *many, V3s *out) {
    enum { WAYS = 96 };
    Box3 b = draw_box(a->at.p, a->at.n);
    V3 ways[WAYS], best[WAYS] = {0};
    float far[WAYS];
    for (int i = 0; i < WAYS; i++) {
        float z = 1.f - ((float)i + .5f) / (float)WAYS * 2.f, turn = (float)i * 2.399963f, r = sqrtf(1.f - z * z);
        ways[i] = v3(r * cosf(turn), r * sinf(turn), z);
        far[i] = -FLT_MAX;
    }
    for (size_t k = 0; k < many->n; k++) {
        Xf t;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) t.m[r][c] = (double)many->p[k].xf.m[r][c];
        Xf to = xf_after(xf, &t);
        for (int c = 0; c < 8; c++) {
            V3 p = xf_point(&to, v3(c & 1 ? b.hi.c[0] : b.lo.c[0], c & 2 ? b.hi.c[1] : b.lo.c[1], c & 4 ? b.hi.c[2] : b.lo.c[2]));
            for (int i = 0; i < WAYS; i++) { float d = dot(p, ways[i]); if (d > far[i]) { far[i] = d; best[i] = p; } }
        }
    }
    for (int i = 0; i < WAYS; i++) PUSH(m, *out, best[i]);
}
static void points_in(Mem *m, const DrawSet *all, const DrawCell *c, V3s *out) {
    for (size_t i = 0; i < all->n; i++) {
        const Given *g = &all->given[i];
        if (!g->ask.seen || g->beside) continue;
        Mem own;
        mem_open(&own);
        bool made;
        Mesh a = draw_mesh(&own, g, all->clips[i], c, &made);
        Xf xf = draw_place(g, c);
        if (g->many.n) spread(m, &a, &xf, &g->many, out);
        else {
            // Only what faces are made of: a stray point is not seen.
            Flags used = {0};
            SIZED(&own, used, a.at.n);
            FILL(used, false);
            for (size_t k = 0; k < a.corners.n; k++) AT(used, a.corners.p[k]) = true;
            for (size_t k = 0; k < a.at.n; k++) if (used.p[k]) PUSH(m, *out, xf_point(&xf, a.at.p[k]));
            for (size_t k = 0; k < grooms(g->model); k++) {
                V3s p = g->model->body->guides(g->model->of, &own, pose(g, all->clips[i], c), k);
                for (size_t j = 0; j < p.n; j += 3) PUSH(m, *out, xf_point(&xf, p.p[j]));
            }
        }
        mem_close(&own);
    }
}
typedef struct { V3 mid; float r; V3 lo, hi; } Ball;
static Ball ball_of(const V3s *p) {
    Box3 b = draw_box(p->p, p->n);
    Ball o = {mul(add(b.lo, b.hi), .5f), 0.f, b.lo, b.hi};
    for (size_t i = 0; i < p->n; i++) o.r = mostf(o.r, len(sub(p->p[i], o.mid)));
    o.r = mostf(o.r, 1e-5f);
    return o;
}
/// Turned round the upright.
static V3 gone_round(float radians, V3 v) {
    V3 u = v3(0.f * sinf(radians / 2.f), 0.f * sinf(radians / 2.f), 1.f * sinf(radians / 2.f)), t = mul(cross(u, v), 2.f);
    return add(add(v, mul(t, cosf(radians / 2.f))), cross(u, t));
}

// ---- the times of its pictures
typedef struct { DrawCell *p; size_t n, cap; } Cells;
/// `frame`: how long a picture is there for; `frames`: how many a way round has; `long_`: how long its film is, or 0.
typedef struct { Cells cells; float frame, long_; uint32_t frames; } Times;
static bool cells_of(Mem *m, const DrawSet *all, const FxAsk *fx, size_t fxs, const Ask *ask, const DrawClip *lead, const Given *leads, Times *out, const char **why) {
    float round = 0.f;
    bool rounds = draw_lasts(fx, fxs, &round), alive = false;
    // Light that changes lasts as long as its slowest round.
    for (size_t i = 0; i < all->n; i++) for (size_t k = 0; k < all->given[i].mats.n; k++) {
        const Live *l = &all->given[i].mats.p[k].live;
        if (l->how != LIVE_NONE) { alive = rounds = true; round = mostf(round, l->every); }
    }
    // How long a picture is there for: between two of a film or a clip, else as in the cinema.
    *out = (Times){.frame = ask->has_video ? 1.f / ask->video.fps : 1.f / 24.f, .frames = 1};
    if (ask->has_video) {
        const VideoAsk *v = &ask->video;
        if (v->clip && !lead) { Text q = opts_quoted(all->kit->star, text(v->clip)); *why = ask_say(m, "video has clip %.*s, and nothing in the picture has one of that name", (int)q.n, q.p); return false; }
        bool lasts = lead && lead->length > 0.f;
        // What moves is shown as long as it lasts, twice when it goes round; what does not is turned round.
        float seconds = v->seconds.is ? v->seconds.x : lasts ? lead->length * (lead->round && lead->length < 3.f ? 2.f : 1.f) : rounds ? round : 4.f;
        size_t n = place((double)mostf(roundf(seconds * v->fps), 1.f));
        if (n > 1800) { *why = ask_say(m, "video is %zu pictures; 1800 are the most: fewer seconds, or a lower fps", n); return false; }
        EyeGoes none;
        bool still = !lasts && !alive && !ask->mood.smoke.n && !fxs && !eye_goes(&ask->camera.view, v3(0.f, 0.f, 0.f), &none);
        for (size_t i = 0; i < all->n; i++) still &= !draw_goes(&all->given[i]);
        float turn = v->turn.is ? v->turn.x : still ? 360.f : 0.f;
        for (size_t i = 0; i < n; i++) PUSH(m, out->cells, (DrawCell){turn * (float)i / (float)n, (uint32_t)i, (float)i / v->fps, turn / (float)n * v->fps, 0.f});
        out->long_ = (float)n / v->fps;
        return true;
    }
    if (!ask->has_sheet) { PUSH(m, out->cells, (DrawCell){0}); return true; }
    const SheetAsk *s = &ask->sheet;
    if (s->clip && !lead) {
        const char *has = NULL;
        for (size_t i = 0; i < all->n; i++) if (all->given[i].model->clips.n) { const char *t = clips_told(m, all->given[i].model); has = has ? ask_say(m, "%s, %s", has, t) : t; }
        Text q = opts_quoted(all->kit->star, text(s->clip));
        *why = has ? ask_say(m, "no clip named %s; there are %s", s->clip, has) : ask_say(m, "sheet has clip %.*s, and nothing in the picture has clips", (int)q.n, q.p);
        return false;
    }
    if (((s->frames > 1 && !fxs && !alive) || (s->times != TIMES_EVEN && !((alive || fxs) && s->times == TIMES_THESE))) && !lead) { *why = "sheet has frames, and nothing in the picture has a clip or is an effect"; return false; }
    Floats some = {0};
    if (s->times == TIMES_THESE) some = s->these;
    if (s->times == TIMES_MOMENTS && lead && leads->model->body && leads->model->body->moments) some = leads->model->body->moments(leads->model->of, m, (int)(lead - leads->model->clips.p), s->frames);
    // The last frame of one that goes round is its first: it is not drawn twice.
    float long_ = lead ? lead->length : rounds ? round : 0.f, parts = (float)(!lead || lead->round ? s->frames : s->frames > 2 ? s->frames - 1 : 1);
    if (s->frames > 1 && long_ > 0.f && !some.n) out->frame = long_ / parts;
    out->frames = some.n ? (uint32_t)some.n : s->frames;
    for (size_t i = 0; i < some.n; i++) if (some.p[i] > long_ + 1e-3f) { *why = ask_say(m, "sheet has a picture at %s s, and %s is %.2f s long", plain(m, opts_short(some.p[i])), lead ? lead->name : "a round of it", (double)long_); return false; }
    for (size_t t = 0; t < s->turns.n; t++) for (uint32_t f = 0; f < out->frames; f++) PUSH(m, out->cells, (DrawCell){s->turns.p[t], f, some.n ? some.p[f] : long_ * (float)f / parts, 0.f, 0.f});
    return true;
}

// ---- one picture of them
typedef struct { Print print, glow; RenderRelief relief; DrawSaid said; Notes notes; float blur; MeterLook look; const char *why, *by_hand; } Made;     // by_hand: why the card did not draw it, or NULL
/// All that is the same in every picture.
typedef struct {
    Mem *m;
    const DrawKit *kit;
    DrawSet all;
    const Ask *ask;
    const FxAsk *fx;
    size_t fxs;
    const DrawCell *cells;
    const SmokeAsk *smokes;      // the ask's own first
    const Clouds *clouds;
    size_t smokes_n;
    DrawRound around;
    Eye eye;
    bool goes, has_paper, has_weather;
    EyeGoes go;
    V3 mid;
    float r, tall, open, lowest, ground, span[2], fine;
    Lamps lights;
    const World *world;
    const Weather *weather;
    Catch catch_;
    Mesh paper;
    Material paper_mats[2];
    size_t room;
    uint32_t whole[2];
    bool metered;
    MeterLook look;
    double until;
    unsigned threads;
    size_t first;
    bool only;                   // there is no other picture
    Made *made;                  // of the pictures from `first` on
    Took *took;
} All;


// ---- what effects are to a scene
typedef struct { const FxGlows *of; FxChars chars; uint64_t tiles[4]; } Glowing;
static uint8_t of_tile(const void *of, uint8_t n) { const Glowing *g = of; return (uint8_t)fx_of_tile(g->tiles, n); }
static bool chars_on(const void *of, size_t which, V3 at, V3 n, uint8_t stuff, V3 color, float rough, float metal, bool whole, Charred *out) {
    const Glowing *g = of;
    FxCharred c;
    if (!fx_char_on(&AT(g->chars, which), at, n, (FxStuff)stuff, color, rough, metal, whole, &c)) return false;
    *out = (Charred){c.color, c.rough, c.metal, c.glow, c.n, c.dull};
    return true;
}
typedef struct { float (*dim)(const void *with, float t); const void *with; } Dimmed;
static float dims(void *of, float far) { const Dimmed *d = of; return d->dim(d->with, far); }
static V3 glow_along(const void *of, V3 o, V3 d, float far, float when, const V3 pin[2], float (*dim)(const void *with, float t), const void *with, float *lets) {
    Dimmed by = {dim, with};
    FxPin p = {{{0.f, 0.f, 0.f}}, {{0.f, 0.f, 0.f}}};
    if (pin) p = (FxPin){pin[0], pin[1]};
    return fx_along(((const Glowing *)of)->of, o, d, far, when, pin ? &p : NULL, dim ? dims : NULL, &by, lets);
}
static V3 glow_share(const void *of, V3 o, V3 d, float far, const float *odds, float pdf, float (*dim)(const void *with, float t), const void *with) {
    Dimmed by = {dim, with};
    return fx_share(((const Glowing *)of)->of, o, d, far, odds, pdf, dim ? dims : NULL, &by);
}
typedef struct { const RenderScene *scene; V3 eye; uint32_t seed; } Lit_;
static V3 lit_by(void *of, V3 p) { const Lit_ *l = of; return volume_float(l->scene, p, unit(sub(l->eye, p)), .4f, l->seed, 24); }
static bool plate_see(const void *of, V3 d, V3 *out) { return sky_plate_see(of, d, out); }
static bool sees(const void *of, const Hangs *h, Mote *out) { return mood_mote(of, h, volume_float, of, out); }

// ---- one picture
static void note(Mem *m, Made *o, const char *what) { PUSH(m, o->notes, what); }
static float wide_at(const float at[2]) { return mostf(at[0], at[1]); }
/// Pixels of a picture that goes with its Mem, for one that stays.
static Print print_kept(Mem *m, const Print *p) { Print o = {0}; o.size[0] = p->size[0]; o.size[1] = p->size[1]; SIZED(m, o.px, p->px.n); copy(o.px.p, p->px.p, p->px.n * sizeof *o.px.p); return o; }
static size_t bytes_of(const RenderScene *s, const Air *air) { return s->tree.nodes.n * sizeof *s->tree.nodes.p + s->nooks.n * sizeof *s->nooks.p + s->faces.n * sizeof *s->faces.p + s->crowd.put.n * sizeof *s->crowd.put.p + (s->pool ? s->pool->table.n * sizeof(PoolPatch) : 0) + (air ? volume_bytes(air) : 0) + (s->plate ? ((const Plate *)s->plate->of)->px.n * sizeof(V3) : 0); }
static Rules rules_of(const Ask *a, float exposure) { return (Rules){.depth = a->depth, .caustics = a->caustics, .clamp = 6.f / exposure, .world = a->back == BACK_WORLD, .behind = a->back == BACK_COLOR ? a->back_color : v3(.4f, .4f, .4f)}; }
Shot draw_shot(const Ask *a, MeterLook more, double until) {
    float e = exp2f(a->exposure + more.stops);
    return (Shot){.size = {a->size[0], a->size[1]}, .samples = a->samples, .noise = a->noise, .until = until, .seed = a->seed, .rules = rules_of(a, e), .exposure = e, .clean = a->denoise, .quick = a->draft};
}
static double lap(Took *t, Lap what, double *from) { double now = shoot_now(); took_add(t, what, now - *from); *from = now; return now; }
/// A thing's materials as their light is at that second; its own list where none of it changes.
static Materials draw_alive(Mem *m, const Materials *of, double t) {
    bool any = false;
    for (size_t i = 0; i < of->n; i++) any |= of->p[i].live.how != LIVE_NONE;
    if (!any) return *of;
    Materials o = {0};
    for (size_t i = 0; i < of->n; i++) { Material x = of->p[i]; x.emit = mul(x.emit, live_now(&x.live, t)); PUSH(m, o, x); }
    return o;
}
static Things things_at(Mem *m, const All *a, size_t which, const DrawMoveds *there, const Mesh *halo, const Material *halo_mat, const FxSolids *solids, size_t k) {
    Things o = {0};
    for (size_t i = 0; i < a->all.n; i++) {
        const Given *g = &a->all.given[i];
        const DrawMoved *w = &there->p[i];
        PUSH(m, o, (Thing){&w->meshes[k < w->n ? k : w->n - 1], draw_alive(m, &g->mats, (double)g->ask.time + (double)a->cells[which].time), w->places[k < w->many ? k : w->many - 1], g->ask.seen, !g->beside, g->many});
    }
    Materials paper = {(Material *)a->paper_mats, 2, 2}, ring = {(Material *)halo_mat, 1, 1};
    if (a->has_paper) PUSH(m, o, (Thing){.mesh = &a->paper, .mats = paper, .xf = xf_none(), .seen = true});
    if (halo) PUSH(m, o, (Thing){.mesh = halo, .mats = ring, .xf = xf_none(), .seen = true});
    for (size_t i = 0; i < solids->n; i++) {
        const FxSolid *s = &solids->p[i];
        Materials own = {0};
        Material x = material_plain();
        x.name = "an effect";
        x.color = v3(1.f, 1.f, 1.f);
        x.rough = s->rough;
        x.over = s->over;
        x.sheen = v3(s->sheen, s->sheen, s->sheen);
        x.tint = s->tint;
        x.glass = s->glass;
        if (s->glass > 0.f) x.ior = s->ior;   // told of water alone
        x.absorb = s->absorb;
        PUSH(m, own, x);
        PUSH(m, o, (Thing){.mesh = &AT(s->meshes, k), .mats = own, .xf = xf_none(), .seen = true, .subject = !a->all.n});
    }
    return o;
}
/// What stands for something far away is a picture of it from where this eye is.
static const Given *given_far(Mem *m, const DrawSet *all, const DrawCell *c, const Eye *eye, uint32_t across, unsigned threads) {
    Givens o = {0};
    bool any = false;
    for (size_t i = 0; i < all->n; i++) {
        Given g = all->given[i];
        if (g.model->stand && g.mats.n) {
            const Xf xf = draw_place(&g, c);
            double way[3][3];
            xf_ways(&xf, way);
            const float size = size_of(&xf);
            LIST(Put34, Puts);
            Puts puts = {0};
            for (size_t k = 0; k < g.many.n; k++) PUSH(m, puts, g.many.p[k].xf);
            // Into its own space: `way` is the turned-over inverse, so its columns' turn is the way back.
            V3 from = v3(0.f, 0.f, 0.f), back = from;
            const V3 off = sub(eye->at, v3((float)xf.m[0][3], (float)xf.m[1][3], (float)xf.m[2][3]));
            for (int k = 0; k < 3; k++) for (int r = 0; r < 3; r++) { from.c[k] += (float)way[r][k] * off.c[r]; back.c[k] += (float)way[r][k] * eye->back.c[r]; }
            const AfarEye at = {.from = from, .back = back, .flat = eye->flat, .pixel = 2.f * eye->half[0] / (float)across / (eye->flat ? size : 1.f), .time = g.ask.time + cell_now(c), .puts = puts.p, .n = puts.n};
            size_t cap = 0;
            DrawModel *shown = mem_grow(m, NULL, &cap, 1, sizeof *shown);
            *shown = *g.model;
            if (afar_shown(m, g.model->stand, &g.mats.p[0], &at, threads, &shown->mesh, &g.mats)) { g.model = shown; g.many = (Twins){0}; any = true; }
        }
        PUSH(m, o, g);
    }
    return any ? o.p : all->given;
}
/// Everything of it but what it is given back lives in `m`, which goes when it is done; that is of `a->m`.
static bool drawn(Mem *m, const All *a, size_t which, unsigned threads, Made *out, const char **why) {
    const Ask *ask = a->ask;
    const DrawCell *c = &a->cells[which];
    const SceneTables *tables = a->kit->tables;
    double from = shoot_now();
    Eye whole = a->goes ? eye_gone(&a->eye, &a->go, c->time) : a->eye;
    if (a->goes && a->open > 0.f) { whole.goes = true; whole.go = (EyeGoes){add(a->go.about, mul(a->go.shift, c->time)), a->go.spin * a->open, {a->go.pan[0] * a->open, a->go.pan[1] * a->open}, mul(a->go.shift, a->open)}; }
    // What is drawn may be a part of what it sees.
    const Eye eye = ask_whole(ask) ? whole : eye_part(&whole, ask->part);
    All faced = *a;
    faced.all.given = given_far(m, &a->all, c, &eye, ask->size[0], threads);
    a = &faced;
    size_t many, strands = 0;
    DrawMoveds there = draw_moments(m, &a->all, c, a->open, &eye, ask->size[0], a->room, threads, &out->blur, &many);
    for (size_t i = 0; i < a->fxs && a->open > 0.f; i++) if (fx_faced((FxKind)a->fx[i].kind) && many < 3) many = 3;
    for (size_t i = 0; i < a->all.n; i++) for (size_t k = 0; k < grooms(a->all.given[i].model); k++) strands += a->all.given[i].model->body->groom(a->all.given[i].model->of, k).roots;
    FxSolids solids;
    if (!draw_solids(m, &a->all, a->fx, a->fxs, c, &a->around, a->open, many, &whole, a->whole[0], threads, &solids, why)) return false;
    // A halo goes where the head goes.
    LIST(Mesh, Meshes);
    Meshes rings = {0};
    LIST(Material, RingMats);
    RingMats ring_mats = {0};
    V3 ring_at = v3(0.f, 0.f, 0.f);
    SIZED(m, rings, many);
    SIZED(m, ring_mats, many);
    for (size_t k = 0; k < many && ask->mood.has_halo; k++) {
        DrawCell x = k * 2 + 1 == many ? *c : cell_at(c, a->open * ((float)k / (float)(many - 1) - .5f));
        V3 at;
        float r;
        if (!draw_halo(m, &a->all, &ask->mood.halo, &x, a->tall, &at, &r, why)) return false;
        rings.p[k] = mood_halo(m, &ask->mood.halo, at, r, &ring_mats.p[k]);
        if (k == many / 2) ring_at = at;
    }
    Moments moments = {0};
    for (size_t k = 0; k < many; k++) PUSH(m, moments, things_at(m, a, which, &there, ask->mood.has_halo ? &rings.p[k] : NULL, &ring_mats.p[k], &solids, k));
    for (size_t k = 0; ask->cut.is && k < many; k++) moments.p[k] = draw_cut(m, &moments.p[k], ask->cut.x, ask->cut_color);
    const Things *middle = &AT(moments, many / 2);
    Lamps lights = {0};
    for (size_t i = 0; i < a->lights.n; i++) PUSH(m, lights, a->lights.p[i]);
    MoodFires burn = {0};
    if (ask->mood.motes.n) {
        DrawFires f;
        if (!draw_fires(m, &a->all, a->fx, a->fxs, c, &a->around, &f, why)) return false;
        for (size_t i = 0; i < f.n; i++) PUSH(m, burn, (MoodFire){f.p[i].foot, f.p[i].tall});
    }
    // How light it will be printed, as far as that is known before the light is measured.
    float bright = exp2f(ask->exposure + (a->metered ? a->look.stops : 0.f));
    LIST(Puff, Puffs);
    Puffs puffs = {0};
    Notes unseen = {0};
    for (size_t k = 0; k < a->smokes_n; k++) {
        const SmokeAsk *s = &a->smokes[k];
        V3 at;
        DrawReach own;
        if (!draw_placed(m, &a->all, &s->from, c, &at, &own, why)) return false;
        Puff p = mood_puff(s, &AT(a->clouds[k], which), at, own.is ? leastf(own.r, a->r) : a->r);
        // An effect is as bright in any light.
        if (k >= ask->mood.smoke.n) { size_t step = 0; mood_step(s, c->time, &step); p.glow /= bright; p.color = fx_blast_smoke(step); }
        else {
            bool out_ = true;
            for (int e = 0; e < 3; e++) { float q[2]; eye_see(&eye, add(p.at, v3(0.f, 0.f, p.size * ((float)e * .5f))), q); out_ &= !(q[0] >= 0.f && q[0] <= 1.f) || !(q[1] >= 0.f && q[1] <= 1.f); }
            if (out_) PUSH(m, unseen, ask_say(a->m, "smoke[%zu] is outside the picture: it starts at [%.2f, %.2f, %.2f] and goes up %.2f m; `from` a place in view, or `off`", k, (double)p.at.c[0], (double)p.at.c[1], (double)p.at.c[2], (double)p.size));
        }
        PUSH(m, puffs, p);
    }
    Haze haze;
    bool hazy = mood_thin(m, ask->mood.has_haze ? &ask->mood.haze : NULL, ask->mood.has_fog ? &ask->mood.fog : NULL, a->mid, a->r, a->ground, &eye, &haze);
    Air *air = volume_air(m, hazy ? &haze : NULL, puffs.p, puffs.n, a->fine, threads);
    volume_lamps(air, &lights, 26);
    Lamps cast = scene_cast(m, tables, *middle, lights.n < 24 ? 24 - lights.n : 0);
    for (size_t i = 0; i < cast.n; i++) PUSH(m, lights, cast.p[i]);
    FxGlows *glows;
    if (!draw_glows(m, &a->all, a->fx, a->fxs, c, &a->around, a->open, &eye, ask->size[0], &whole, a->whole[0], bright, ask->tone == TONE_AGX, threads, &lights, &glows, why)) return false;
    float least = .05f * eye_pixel(&eye, add(eye.at, mul(eye.back, -mostf(a->span[0], 1e-6f))), ask->size[0]);
    // The whole view, small, to see how light it is.
    uint32_t glance[2];
    meter_small(a->whole, glance);
    float plain_ = exp2f(ask->exposure);
    Hair combed;
    HairParts parts;
    bool hairy = hair(m, &a->all, middle, c, &eye, ask->size[0], ask->exact, threads, &combed, &parts);
    Plate plate = {0};
    if (a->has_weather) { uint32_t size[2] = {ask->draft ? (ask->size[0] + 1) / 2 : ask->size[0], ask->draft ? (ask->size[1] + 1) / 2 : ask->size[1]}; plate = sky_plate(m, a->weather, &eye, size, threads); }
    Sprays sprays = {0};
    for (size_t i = 0; i < ask->spray.n; i++) PUSH(m, sprays, (Spray){ask->spray.p[i].at, ask->spray.p[i].r, ask->spray.p[i].much});
    Shot quick = draw_shot(ask, (MeterLook){0}, 0.);
    quick.size[0] = glance[0];
    quick.size[1] = glance[1];
    quick.samples = METER_SAMPLES;
    quick.noise = 0.f;
    quick.seed = 0;
    quick.clean = false;
    const Stop *stop = a->kit->stop.stop ? &a->kit->stop : NULL;
    lap(a->took, TOOK_SET_UP, &from);
    // The card draws it where it can; where not, the processor all of it.
    const CardAsk card = {.kit = a->kit, .ask = ask, .moments = &moments, .least = least, .strands = strands > 0, .air = air, .hair = hairy ? &combed : NULL, .parts = parts, .glows = glows, .lights = &lights, .world = a->world, .catch_ = a->catch_,
        .weather = a->has_weather ? a->weather : NULL, .plate = &plate, .sprays = &sprays, .eye = &eye, .whole = &whole, .quick = &quick, .look = a->metered ? &a->look : NULL, .until = a->until, .lowest = a->lowest, .span = {a->span[0], a->span[1]},
        .time = c->time, .open = a->open, .mid = a->mid, .r = a->r, .burn = &burn};
    CardDrawn by;
    const char *no;
    const bool by_card = draw_by_card(m, &card, &by, &no);
    if (stop && stop->stop(stop->of)) { *why = "stopped"; return false; }
    // Where the effects are is asked while what they lie on is still there.
    FxHere *here = NULL;
    size_t of_one = 0;
    if (a->all.n && a->fxs && !draw_here(m, &a->all, a->fx, a->fxs, c, &a->around, 0.f, &here, &of_one, why)) return false;
    MeterLook more = a->look;
    Film film;
    size_t bytes;
    bool moves;
    Notes notes;
    // What a scene looks at, which is asked of it once more when it is drawn.
    RenderScene scene;
    Glowing glowing;
    SceneGlows of_glows;
    SceneHair of_hair;
    FarAir far;
    SceneWide of_far = {&far, far_along};
    Plate small;
    ScenePlate of_small = {&small, plate_see}, of_plate = {&plate, plate_see};
    if (by_card) {
        more = by.look;
        film = by.done.film;
        bytes = by.done.bytes;
        moves = by.done.moves;
        notes = by.done.notes;
        if (ask->relief) out->relief = (RenderRelief){print_kept(a->m, &by.done.relief.normal), print_kept(a->m, &by.done.relief.depth)};
        lap(a->took, TOOK_CARD, &from);
    } else {
        out->by_hand = ask_say(a->m, "%s", no);
        const SceneOver over = a->only && a->kit->over ? (SceneOver){a->kit->over, a->kit->of} : (SceneOver){0};
        scene = scene_over(m, tables, moments, least, lights, a->world, a->catch_, threads, over);
        glowing = (Glowing){.of = glows};
        of_glows = (SceneGlows){.of = &glowing, .of_tile = of_tile, .on = chars_on, .along = glow_along, .share = glow_share};
        if (glows) {
            fx_tiles(glowing.tiles);
            glowing.chars = fx_glows_chars(glows);
            of_glows.moves = fx_glows_move(glows);
            of_glows.chars = glowing.chars.n;
            scene.glows = &of_glows;
        }
        if (over.over) over.over(over.of, NULL);
        if (hairy) { hair_grown(m, &combed, parts, ask->exact, threads); hair_name(&combed, scene.mats.p, scene.mats.n); of_hair = hair_hooks(&combed); scene.hair = &of_hair; }
        if (!volume_empty(air)) {
            Rules rules = rules_of(ask, plain_);
            scene.air = volume_told(air);
            volume_light(air, &scene, &eye, ask->size, &rules, ask->seed);
        }
        if (glows) {
            Lit_ by = {&scene, eye.at, ask->seed};
            scene.glows = NULL;
            fx_lit(glows, lit_by, &by, threads);
            scene.glows = &of_glows;
        }
        lap(a->took, TOOK_SET_UP, &from);
        // How much air a wide view has, and what is seen past all of it.
        const AirAsk *aired = a->has_weather && a->weather->ask.aired ? &a->weather->ask.air : NULL;
        if (!a->metered) {
            eye_pixels(&whole, glance[0], scene.pixel);
            if (a->has_weather) {
                small = sky_plate(m, a->weather, &whole, glance, threads);
                scene.plate = &of_small;
                if (aired) { far_new(m, &scene, a->weather, aired, &whole, glance, a->lowest, a->span, .5f, sprays.p, sprays.n, threads, &far); scene.wide = &of_far; }
            }
            Film f = shoot_develop(m, &scene, &whole, &quick, false, stop, threads);
            more = meter_look(m, &f, plain_, ask->meter);
            scene.wide = NULL;
        }
        lap(a->took, TOOK_METER, &from);
        Shot shot = draw_shot(ask, more, a->until);
        eye_pixels(&eye, ask->size[0], scene.pixel);
        if (a->has_weather) {
            scene.plate = &of_plate;
            if (aired) { far_new(m, &scene, a->weather, aired, &eye, ask->size, a->lowest, a->span, ask->draft ? .5f : 1.f, sprays.p, sprays.n, threads, &far); scene.wide = &of_far; }
        }
        if (!ask->exact) pool_fill(m, &scene, &eye, &shot, a->mid, a->r, threads);
        lap(a->took, TOOK_LIGHT, &from);
        film = shoot_develop(m, &scene, &eye, &shot, ask->glow, stop, threads);
        if (stop && stop->stop(stop->of)) { *why = "stopped"; return false; }
        lap(a->took, TOOK_FINISH, &from);
        took_add(a->took, TOOK_FINISH, -film.took[0] - film.took[1]);
        took_add(a->took, TOOK_RAYS, film.took[0]);
        took_add(a->took, TOOK_CLEAN, film.took[1]);
        LIST(Text, Texts);
        Texts names = {0};
        for (size_t i = 0; i < scene.whose.n; i++) { size_t g = scene.whose.p[i]; const ThingAsk *t = g < a->all.n ? &a->all.given[g].ask : NULL; PUSH(m, names, text(!t ? "the floor" : t->figure ? t->figure : t->of)); }
        took_met(a->took, film.spent.p, names.p, film.spent.n < names.n + 1 ? film.spent.n : names.n + 1);
        if (ask->relief) out->relief = sprite_of(a->m, &scene, &eye, ask->size, ask->seed, a->span, threads);
        bytes = bytes_of(&scene, air);
        moves = scene_moves(&scene);
        notes = scene.notes;
    }
    for (size_t i = 0; i < notes.n; i++) note(a->m, out, ask_say(a->m, "%s", notes.p[i]));
    if (a->open > 0.f && moves && strands) note(a->m, out, "shutter: hair as strands is not blurred, it is drawn as it is half way through");
    if (a->open > 0.f && !moves && !eye.goes && !a->smokes_n && !ask->mood.motes.n) note(a->m, out, "shutter: nothing goes about in the picture, so nothing is blurred: say a clip and its time, a thing's `speed` or `spin`, or the camera's");
    for (size_t i = 0; i < unseen.n; i++) note(a->m, out, unseen.p[i]);
    if (ask->mood.has_behind) {
        float on[2];
        eye_see(&whole, ask->mood.has_halo ? ring_at : add(a->mid, mul(eye.up, a->r * .3f)), on);
        mood_under(&ask->mood.behind, &film, on, ask->whole, ask->part, threads);
    }
    for (size_t i = 0; i < ask->mood.motes.n; i++) {
        MotesAsk x = ask->mood.motes.p[i];
        x.fires = burn;
        mood_over(&x, &film, by_card ? draw_card_sees : sees, by_card ? (const void *)&by.motes : &scene, &whole, ask->part, a->r, c->time, a->open, threads);
    }
    float exposure = exp2f(ask->exposure + more.stops), long_ = wide_at(ask->whole);
    if (ask->bloom > 0.f) shoot_bloom(&film, ask->bloom, exposure, long_, threads);
    const Grade *grade = ask->mood.has_grade ? &ask->mood.grade : NULL;
    if (grade && grade->local > 0.f) meter_even(&film, grade->local == GRADE_OPEN.local ? grade->local + more.hold : grade->local, exposure, long_, threads);
    out->print = print_of(a->m, &film, ask->tone, exposure, ask->back == BACK_COLOR ? &ask->back_color : NULL, ask->floor.kind == FLOOR_SHADOW ? ask->floor.dark : 0.f, threads);
    if (grade || ask->mood.vignette > 0.f) mood_finish(&out->print, grade, ask->mood.vignette, ask->whole, ask->part, threads);
    out->said = said_of(&film, &out->print, exposure, bytes, !a->all.n);
    if (a->all.n && a->fxs) {
        for (size_t i = 0; i < a->fxs; i++) out->said.effect |= draw_in_view(&a->fx[i], &here[i], &eye);
    }
    if (ask->glow) out->glow = print_glow(a->m, &film);
    out->look = more;
    lap(a->took, TOOK_FINISH, &from);
    return true;
}
static void some_drawn(void *of, size_t from, size_t to) {
    const All *a = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        const char *why = NULL;
        mem_open(&own);
        if (!drawn(&own, a, a->first + i, a->threads, &a->made[i], &why)) a->made[i].why = ask_say(a->m, "%s", why);
        mem_close(&own);
    }
}

// ---- all of them
static int by_words(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }
static Doc *pair(Mem *m, Doc *a, Doc *b) { Doc *l = stuff_doc_list(m); stuff_doc_add(m, l, a); stuff_doc_add(m, l, b); return l; }
static bool number_all(const V3s *p) { for (size_t i = 0; i < p->n; i++) for (int k = 0; k < 3; k++) if (!isfinite(p->p[i].c[k])) return false; return true; }
/// The floor is under all of it, unless one goes into the ground where the others stand on it: a tree by its roots, a post.
static float ground_of(Mem *m, const DrawSet *all, const Ask *ask, const DrawCell *c, float low, Notes *notes) {
    if (ask->floor_z.is) return ask->floor_z.x;
    if (ask->floor.kind == FLOOR_NONE || all->n < 2 || low > -.02f) return low;
    bool stands = false;
    size_t sunk = all->n;
    float least_ = 0.f;
    for (size_t i = 0; i < all->n; i++) {
        const Given *g = &all->given[i];
        if (g->many.n || g->beside) continue;
        Mem own;
        mem_open(&own);
        bool made;
        Mesh a = draw_mesh(&own, g, all->clips[i], c, &made);
        Xf xf = draw_place(g, c);
        float z = FLT_MAX;
        for (size_t k = 0; k < a.corners.n; k++) z = leastf(z, xf_point(&xf, AT(a.at, a.corners.p[k])).c[2]);
        mem_close(&own);
        stands |= fabsf(z) < .01f;
        if (z < -.02f && (sunk == all->n || rank(z) < rank(least_))) { sunk = i; least_ = z; }
    }
    if (!stands || sunk == all->n) return low;
    PUSH(m, *notes, ask_say(m, "the floor is at z 0, where the others stand; %s goes %.2f m under it. floor={\"z\": %.2f} lies under all of it", all->given[sunk].model->name, (double)-least_, (double)(floorf(least_ * 100.f) / 100.f)));
    return 0.f;
}
/// Smoke over a fire begins in its flame, however high up a recipe said: it goes as high as it did.
static bool on_fires(Mem *m, const DrawSet *all, const DrawFires *burns, const DrawCell *c, float r, SmokeAsk *s, const char **why) {
    Plume p;
    V3 at;
    DrawReach own;
    if (!plume_named(text(s->kind), &p) || p.burns) return true;
    if (!draw_placed(m, all, &s->from, c, &at, &own, why)) return false;
    for (size_t i = 0; i < burns->n; i++) {
        const DrawFire *f = &burns->p[i];
        if (!(hypotf(at.c[0] - f->foot.c[0], at.c[1] - f->foot.c[1]) < f->wide * 1.3f + .1f && at.c[2] > f->foot.c[2] - .3f * f->tall && at.c[2] < f->foot.c[2] + 2.2f * f->tall)) continue;
        float down = at.c[2] - (f->foot.c[2] + f->tall * .5f), size = mostf(mood_high(s, own.is ? leastf(own.r, r) : r) + down, f->tall * 1.5f);
        s->from.at.c[2] -= down;
        s->size = (MaybeF){true, size};
        s->comes = leastf(f->tall * .75f / size, .5f);
        break;
    }
    return true;
}
static Doc *report_of(Mem *m, const All *a, const DrawSaid *said, size_t n, const Times *t, double start, size_t tris, size_t strands, Notes *notes, float blur, const DrawClip *lead, const char *who) {
    const Ask *ask = a->ask;
    DrawSaid all = said_all(said, n);
    const V3 there[2] = {a->around.lo, a->around.hi};
    if (a->around.things) all.there = there;
    Doc *o = said_told(m, &all, ask);
    stuff_doc_set(m, o, "render_ms", stuff_doc_real(m, draw_round((float)(shoot_now() - start) * 1e3f, 10.f)));
    stuff_doc_set(m, o, "tris", stuff_doc_whole(m, tris));
    if (ask->meter > 0.f) stuff_doc_set(m, o, "metered", stuff_doc_real(m, opts_short(a->look.stops)));
    stuff_doc_set(m, o, "drawn_by", stuff_doc_text(m, who));
    if (strands) {
        stuff_doc_set(m, o, "strands", stuff_doc_whole(m, strands));
        // A game does not get this everywhere, and nobody is to learn that from the game.
        stuff_doc_set(m, o, "hair", stuff_doc_text(m, "drawn by the strand. Unreal draws it so too, near by, with its plugin Groom; any other game has the coarser strips of the .glb: cards=True in `of` shows those"));
    }
    if (notes->n) {
        Doc *l = stuff_doc_list(m);
        qsort(notes->p, notes->n, sizeof *notes->p, by_words);
        for (size_t i = 0; i < notes->n; i++) if (!i || strcmp(notes->p[i], notes->p[i - 1])) stuff_doc_add(m, l, stuff_doc_text(m, notes->p[i]));
        stuff_doc_set(m, o, "notes", l);
    }
    // How far what goes farthest does while the lens is open.
    if (a->open > 0.f) stuff_doc_set(m, o, "blur_px", stuff_doc_real(m, draw_round(blur, 10.f)));
    if (ask->relief) stuff_doc_set(m, o, "depth_span", pair(m, stuff_doc_real(m, draw_round(a->span[0], 1e4f)), stuff_doc_real(m, draw_round(a->span[1], 1e4f))));
    if (ask->has_video) {
        stuff_doc_set(m, o, "frames", stuff_doc_whole(m, t->cells.n));
        stuff_doc_set(m, o, "seconds", stuff_doc_real(m, draw_round((float)t->cells.n / ask->video.fps, 100.f)));
        if (lead) stuff_doc_set(m, o, "clip", stuff_doc_text(m, lead->name));
    }
    return o;
}
/// A row a way round, its frames along it; ways alone in rows about as many as they are long.
static bool sheet_of(Mem *m, const All *a, const Times *t, const DrawClip *lead, DrawOut *out, const char **why) {
    const Ask *ask = a->ask;
    const SheetAsk *s = &ask->sheet;
    size_t n = t->cells.n, w = ask->size[0], h = ask->size[1], gap = s->gap;
    size_t cols = s->cols ? s->cols : t->frames > 1 ? t->frames : n <= 16 && n * w <= 4096 ? n : place((double)ceilf(sqrtf((float)n)));
    cols = cols < n ? cols : n;
    size_t wide_ = cols * (w + gap) - gap, high = ((n - 1) / cols + 1) * (h + gap) - gap;
    if (wide_ > 16384 || high > 16384 || wide_ * high > 80000000) { *why = ask_say(m, "the sheet would be %zu by %zu pixels; 16384 a side and 80 million in all is the most: a smaller size, fewer frames or other cols", wide_, high); return false; }
    out->print = print_empty(m, wide_, high);
    if (ask->glow) out->glow = print_empty(m, wide_, high);
    if (ask->relief) out->relief = (RenderRelief){print_empty(m, wide_, high), print_empty(m, wide_, high)};
    Doc *told = stuff_doc_list(m), *v = stuff_doc_object(m);
    for (size_t i = 0; i < n; i++) {
        const DrawCell *c = &t->cells.p[i];
        size_t x = i % cols * (w + gap), y = i / cols * (h + gap);
        Doc *o = stuff_doc_object(m);
        print_put(&out->print, &a->made[i].print, x, y);
        if (ask->glow) print_put(&out->glow, &a->made[i].glow, x, y);
        if (ask->relief) { print_put(&out->relief.normal, &a->made[i].relief.normal, x, y); print_put(&out->relief.depth, &a->made[i].relief.depth, x, y); }
        stuff_doc_set(m, o, "x", stuff_doc_whole(m, x));
        stuff_doc_set(m, o, "y", stuff_doc_whole(m, y));
        stuff_doc_set(m, o, "turn", stuff_doc_real(m, draw_round(c->turn, 100.f)));
        stuff_doc_set(m, o, "frame", stuff_doc_whole(m, c->frame));
        if (lead) stuff_doc_set(m, o, "time", stuff_doc_real(m, draw_round(c->time, 1000.f)));
        stuff_doc_add(m, told, o);
    }
    float pivot[2], long_;
    eye_see(&a->eye, v3(0.f, 0.f, 0.f), pivot);
    stuff_doc_set(m, v, "size", pair(m, stuff_doc_whole(m, wide_), stuff_doc_whole(m, high)));
    stuff_doc_set(m, v, "cell", pair(m, stuff_doc_whole(m, w), stuff_doc_whole(m, h)));
    stuff_doc_set(m, v, "pivot", pair(m, stuff_doc_real(m, draw_round(pivot[0] * (float)w, 10.f)), stuff_doc_real(m, draw_round(pivot[1] * (float)h, 10.f))));
    stuff_doc_set(m, v, "turns", stuff_doc_whole(m, s->turns.n));
    stuff_doc_set(m, v, "frames", stuff_doc_whole(m, t->frames));
    stuff_doc_set(m, v, "cells", told);
    if (a->eye.flat) stuff_doc_set(m, v, "pixels_per_metre", stuff_doc_real(m, draw_round((float)w / (2.f * a->eye.half[0]), 100.f)));
    if (lead) {
        uint32_t parts = lead->round || !s->frames ? s->frames : s->frames - 1;
        stuff_doc_set(m, v, "clip", stuff_doc_text(m, lead->name));
        stuff_doc_set(m, v, "loop", stuff_doc_true(m, lead->round));
        if (lead->length > 0.f && parts && s->times == TIMES_EVEN) stuff_doc_set(m, v, "fps", stuff_doc_real(m, draw_round((float)parts / lead->length, 100.f)));
    } else if (s->frames > 1 && draw_lasts(a->fx, a->fxs, &long_)) {
        stuff_doc_set(m, v, "loop", stuff_doc_true(m, true));
        stuff_doc_set(m, v, "fps", stuff_doc_real(m, draw_round((float)s->frames / long_, 100.f)));
    } else if (t->frames > 1 && s->times == TIMES_EVEN) {
        // Its light goes round.
        stuff_doc_set(m, v, "loop", stuff_doc_true(m, true));
        stuff_doc_set(m, v, "fps", stuff_doc_real(m, draw_round(1.f / t->frame, 100.f)));
    }
    out->sheet = v;
    return true;
}
/// Where a clip that goes round is met by what goes with it, or jumps.
static void jumps(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, float long_, Notes *notes) {
    for (size_t i = 0; i < n; i++) {
        const FxAsk *a = &fx[i];
        float times = mostf(roundf(long_ / a->round), 1.f);
        if (!(fabsf(long_ / a->round - times) > .02f)) continue;
        Text name = a->name.n ? opts_quoted(all->kit->star, a->name) : text(fx_kinds[a->kind]);
        PUSH(m, *notes, ask_say(m, "effect %.*s comes round every %s s and the clip every %s s, so it jumps where the clip starts again: loop=%s", (int)name.n, name.p, plain(m, draw_round(a->round, 100.f)), plain(m, draw_round(long_, 100.f)), plain(m, draw_round(long_ / times, 1000.f))));
    }
}
/// `pts`: every point of what is seen, by which the eye is set; gone before anything is drawn.
static bool draw_in(Mem *m, Mem *pts, const DrawKit *kit, const Given *given, size_t n, const FxAsk *fx, size_t fxs, const Ask *ask, const World *world, const Material *floor, DrawOut *out, const char **why) {
    double start = shoot_now();
    LIST(int, Clips);
    Clips clips = {0};
    Times t;
    Notes notes = {0};
    *out = (DrawOut){.has_glow = ask->glow, .has_relief = ask->relief != RELIEF_NONE};
    took_open(&out->took, m);
    SIZED(m, clips, n);
    const DrawClip *lead = NULL;
    const Given *leads = NULL;
    for (size_t i = 0; i < n; i++) {
        if (!draw_clip(m, kit, &given[i], ask, &clips.p[i], why)) return false;
        if (!lead && clips.p[i] >= 0) { leads = &given[i]; lead = clip_of(leads, clips.p[i]); }
    }
    All a = {.m = m, .kit = kit, .all = {kit, given, clips.p, n}, .ask = ask, .took = &out->took};
    if (!cells_of(m, &a.all, fx, fxs, ask, lead, leads, &t, why)) return false;
    a.cells = t.cells.p;
    a.only = t.cells.n == 1;
    const DrawCell *cells = t.cells.p, *last = &AT(t.cells, t.cells.n - 1);
    if (lead && lead->round && lead->length > 0.f && t.cells.n > 1 && !(ask->has_video && ask->video.seconds.is)) jumps(m, &a.all, fx, fxs, t.long_ > 0.f ? t.long_ : lead->length, &notes);

    // Everything that is ever in the picture fits it, and all of a sheet is drawn at one scale.
    V3s points = {0}, shapes = {0}, fits = {0};
    for (size_t i = 0; i < t.cells.n; i++) points_in(pts, &a.all, &cells[i], &points);
    // What there is but effects, for those that are not told where to be; and what they reach.
    Box3 there = draw_box(points.p, points.n);
    a.around = (DrawRound){there.lo, there.hi, points.n > 0};
    FxAsks rooted = draw_rooted(m, &a.all, fx, fxs, &cells[0]);
    a.fx = rooted.p;
    a.fxs = rooted.n;
    for (size_t i = 0; i < t.cells.n && fxs; i++) {
        FxHere *here;
        size_t one;
        if (!draw_here(m, &a.all, a.fx, a.fxs, &cells[i], &a.around, 0.f, &here, &one, why)) return false;
        for (size_t k = 0; k < a.fxs; k++) draw_reach(pts, &a.fx[k], &here[k], !n, &shapes);
    }
    if (!points.n) { points = shapes; shapes = (V3s){0}; }
    if (!points.n) { *why = "nothing in the picture is seen: every part of `of` is empty or has seen=False"; return false; }
    if (!number_all(&points)) { *why = "a point of what is drawn is not a number"; return false; }
    if (kit->measure) { kit->measure->told(kit->measure->of, points.p, points.n, t.cells.n, given, n); *why = "measured, not drawn"; return false; }
    Ball ball = ball_of(&points);
    a.mid = ball.mid;
    a.r = ball.r;
    a.tall = ball.hi.c[2] - ball.lo.c[2];
    a.lowest = ball.lo.c[2];
    View view = ask->camera.view;
    for (int k = 0; k < 2; k++) if (ask->camera.named[k]) { MaybeV3 *to = k ? &view.focus : &view.to; V3 at; if (!draw_placed(m, &a.all, &ask->camera.to[k], &cells[0], &at, NULL, why)) return false; if (!to->is) *to = (MaybeV3){true, at}; }
    // What a film goes round fits its picture from every side it is seen from.
    a.goes = eye_goes(&view, a.mid, &a.go);
    bool orbit = a.goes && a.go.spin != 0.f && t.cells.n > 1;
    a.whole[0] = whole_(ask->whole[0]);
    a.whole[1] = whole_(ask->whole[1]);
    if (ask->camera.on_said) {
        V3s some;
        if (!draw_close(pts, &a.all, &ask->camera, a.tall, cells, t.cells.n, &points, &some, why)) return false;
        Ball b = ball_of(&some);
        a.eye = eye_fit(&view, a.whole, some.p, some.n, b.mid, b.r);
    } else {
        size_t each = points.n / t.cells.n;
        SIZED(pts, fits, points.n);
        for (size_t i = 0; i < points.n; i++) { size_t c = each ? i / each : 0; fits.p[i] = orbit ? add(a.go.about, gone_round(-a.go.spin * AT(t.cells, c < t.cells.n ? c : t.cells.n - 1).time, sub(points.p[i], a.go.about))) : points.p[i]; }
        for (size_t i = 0; i < shapes.n; i++) PUSH(pts, fits, shapes.p[i]);
        a.eye = eye_fit(&view, a.whole, fits.p, fits.n, a.mid, a.r);
    }
    if (kit->eye) a.eye = *kit->eye;
    a.ground = ground_of(m, &a.all, ask, &cells[0], a.lowest, &notes);
    if (ask->floor.kind != FLOOR_NONE) a.eye = eye_over(a.eye, a.ground, a.r * .02f);
    // Hair is drawn by the strand where that shows, and else as a game has it, which costs far less.
    Givens combed = {0};
    bool any = false;
    for (size_t i = 0; i < n; i++) {
        Given g = given[i];
        bool near = g.combed && ask->exact;
        for (size_t k = 0; k < t.cells.n && g.combed && !near; k++) { Eye e = a.goes ? eye_gone(&a.eye, &a.go, cells[k].time) : a.eye; near = shows_hair(&g, clips.p[i], &cells[k], &e, ask->size[0]); }
        if (near) { g.model = g.combed; g.combed = NULL; any = true; }
        PUSH(m, combed, g);
    }
    if (any) {
        a.all.given = given = combed.p;
        for (size_t i = 0; i < n; i++) if (!draw_clip(m, kit, &given[i], ask, &clips.p[i], why)) return false;
    }
    // With things in the air the lens is open enough for near ones to be soft, unless it is told how open.
    float lens = -1.f;
    for (size_t i = 0; i < a.fxs; i++) if (fx_flies((FxKind)a.fx[i].kind)) lens = mostf(lens, fx_lens(&a.fx[i], &a.eye, a.whole[0]));
    if (lens >= 0.f && !ask->camera.view.fstop.is && !a.eye.flat) a.eye.lens = lens;
    // How far off along the view it begins and ends, for its depth.
    a.span[0] = FLT_MAX;
    a.span[1] = -FLT_MAX;
    for (size_t i = 0; i < points.n; i++) { float z = dot(sub(a.eye.at, points.p[i]), a.eye.back); a.span[0] = leastf(a.span[0], z); a.span[1] = mostf(a.span[1], z); }
    mem_close(pts);
    mem_open(pts);
    // A quick look has its air found coarsely.
    a.fine = ask->draft ? .45f : 1.f;
    // Of each smoke, what it is like in each picture; and of what blows up, whose cloud is one.
    V3 under = a.around.things ? v3((a.around.lo.c[0] + a.around.hi.c[0]) / 2.f, (a.around.lo.c[1] + a.around.hi.c[1]) / 2.f, a.around.lo.c[2]) : v3(0.f, 0.f, 0.f);
    SmokeAsks smokes = {0};
    LIST(Clouds, CloudLists);
    CloudLists clouds = {0};
    DrawFires burns;
    a.open = ask->shutter * t.frame;
    if (!draw_fires(m, &a.all, a.fx, a.fxs, &cells[0], &a.around, &burns, why)) return false;
    for (size_t i = 0; i < ask->mood.smoke.n; i++) { SmokeAsk s = ask->mood.smoke.p[i]; if (!on_fires(m, &a.all, &burns, &cells[0], a.r, &s, why)) return false; PUSH(m, smokes, s); }
    for (size_t i = 0; i < a.fxs; i++) if (a.fx[i].kind == FX_EXPLOSION && a.fx[i].smoke > 0.f) PUSH(m, smokes, fx_blast_cloud(&a.fx[i], under));
    for (size_t i = 0; i < smokes.n; i++) {
        Clouds c;
        bool lost;
        if (!draw_risen(m, &a.all, &smokes.p[i], cells, t.cells.n, a.r, a.open, ask, &c, &lost, why)) return false;
        if (lost) PUSH(m, notes, ask_say(m, "smoke[%zu] starts inside something with no air above it, so it goes through all that is there: `from` or `off` a place in the open", i));
        PUSH(m, clouds, c);
    }
    a.smokes = smokes.p;
    a.smokes_n = smokes.n;
    a.clouds = clouds.p;

    // Light needs no more of the sky than its large shapes.
    World set;
    Weather weather;
    SkyGrain grain;
    if (ask->has_sky) {
        sky_grain(m, kit->threads, &grain);
        sky_weather(m, &ask->sky, &grain, kit->threads, &weather);
        set = sky_world(m, &weather, ask->draft ? 128 : 256, kit->threads);
        PUSH(m, a.lights, sky_light(&weather));
        a.has_weather = true;
        a.weather = &weather;
    } else ask_lights(m, &ask->light, a.mid, a.r, a.eye.back, &a.lights, &set);
    for (size_t i = 0; i < ask->lights.n; i++) PUSH(m, a.lights, ask_light(&ask->lights.p[i], a.mid));
    if (ask->mood.has_rays) PUSH(m, a.lights, mood_rays(&ask->mood.rays, a.mid, a.r, a.eye.back));
    a.world = world ? world : &set;
    if (ask->floor.kind == FLOOR_SHADOW) a.catch_ = (Catch){true, a.ground - a.r * 1e-4f, .3f};
    if (ask->floor.kind == FLOOR_SOLID && floor) {
        // One that is gone round has no back to curve up at.
        a.has_paper = true;
        a.paper = draw_paper(m, a.ground - a.r * 1e-4f, a.mid, a.r, a.eye.back, ask->floor.curve && (!orbit || fabsf(a.go.spin * last->time) < 1.f));
        a.paper_mats[0] = a.paper_mats[1] = *floor;
        if (floor->color_map.of) {
            // Boards and stones do not bend up a wall: where a floor with a picture ends, a plain sheet of its own tone goes on.
            V3 mean = material_mean(&kit->tables->linear, floor->color_map.of);
            Material w = material_plain();
            w.name = ask_say(m, "%s, behind it", floor->name);
            w.color = v3(floor->color.c[0] * mean.c[0], floor->color.c[1] * mean.c[1], floor->color.c[2] * mean.c[2]);
            w.rough = .95f;
            a.paper_mats[1] = w;
        }
    }
    // What a place is shown lighter by is found on the first of its pictures.
    a.metered = ask->meter <= 0.f;
    // The time is for drawing. What was made before it is kept: were a smoke's rise counted, the first picture on a slow
    // machine would have fewer samples than the next of the same ask, which finds it made.
    double end = shoot_now() + (double)(ask->seconds.is ? ask->seconds.x : 120.f);
    size_t tris = 0, strands = 0;
    for (size_t i = 0; i < n; i++) { tris += faces_of(&given[i].model->mesh); for (size_t k = 0; k < grooms(given[i].model); k++) strands += given[i].model->body->groom(given[i].model->of, k).roots; }
    // Small pictures are drawn many at once; as many as their triangles leave room for.
    size_t once = 256000000 / (strands * 1500 + tris * (a.open > 0.f ? 1300 : 260) + (size_t)ask->size[0] * ask->size[1] * 140 + 1), all = t.cells.n;
    once = once < 1 ? 1 : once > kit->threads ? kit->threads : once;
    a.room = 12000000 / once;
    size_t cap = 0;
    Made *made = mem_grow(m, NULL, &cap, all, sizeof *made);
    took_add(a.took, TOOK_SET_UP, shoot_now() - start);
    for (size_t done = 0; done < all;) {
        size_t some = a.metered ? (once < all - done ? once : all - done) : 1, left = (all - done - 1) / once + 1;
        double now = shoot_now();
        a.until = now + most(end - now, 0.) / (double)left;
        a.first = done;
        a.made = made + done;
        // A few at once would each have one thread, and the others nothing to do.
        bool apart = some * 2 > kit->threads;
        a.threads = apart ? 1 : kit->threads;
        share(some, 1, apart ? kit->threads : 1, some_drawn, &a);
        for (size_t i = done; i < done + some; i++) {
            if (made[i].why) { *why = made[i].why; return false; }
            if (!a.metered) { a.look = made[i].look; a.metered = true; }
        }
        done += some;
    }
    a.made = made;
    LIST(DrawSaid, SaidList);
    SaidList said = {0};
    DrawNames by_hand = {0};
    float blur = 0.f;
    for (size_t i = 0; i < all; i++) { PUSH(m, said, made[i].said); PUSH(m, by_hand, made[i].by_hand); blur = mostf(blur, made[i].blur); for (size_t k = 0; k < made[i].notes.n; k++) PUSH(m, notes, made[i].notes.p[k]); }
    out->report = report_of(m, &a, said.p, said.n, &t, start, tris, strands, &notes, blur, lead, draw_who(m, by_hand.p, by_hand.n));
    if (ask->has_video) {
        for (size_t i = 0; i < all; i++) PUSH(m, out->film, made[i].print);
        out->print = made[0].print;
        out->has_glow = out->has_relief = false;
        return true;
    }
    if (ask->has_sheet) return sheet_of(m, &a, &t, lead, out, why);
    out->print = made[0].print;
    out->glow = made[0].glow;
    out->relief = made[0].relief;
    return true;
}
bool draw_ask(Mem *m, const DrawKit *kit, const Given *given, size_t n, const FxAsk *fx, size_t fxs, const Ask *ask, const World *world, const Material *floor, DrawOut *out, const char **why) {
    Mem pts;
    mem_open(&pts);
    const bool ok = draw_in(m, &pts, kit, given, n, fx, fxs, ask, world, floor, out, why);
    // What is wrong may have been found, and said, among the points.
    if (ok) mem_close(&pts); else MEM_KEEP(m, &pts, MEM_ROOT(*why));
    return ok;
}
