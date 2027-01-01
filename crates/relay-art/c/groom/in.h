// What the files of groom/ share.
#pragma once
#include <float.h>
#include <stdlib.h>
#include "groom/groom.h"
#include "stuff/luck.h"
#include "tex/vec.h"

#define TAU_ 6.28318530717958647692528676655900577f

static inline float ease(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
static inline float sq(float x) { return x * x; }
/// The same as luck round 0, most often near it.
static inline float chance(uint32_t seed, uint32_t i, uint32_t k) { return luck_of(seed, i, k) + luck_of(seed, i, k + 101) + luck_of(seed, i, k + 211) - 1.5f; }
/// Three smooth numbers from -1 to 1 over space, one turn of them about a unit long.
V3 groom_drift(V3 p, uint32_t seed);
static inline float over(float x, float least_) { return mostf(x, least_); }
static inline V3 flat_on(V3 v, V3 n) { return sub(v, mul(n, dot(v, n))); }
static inline size_t least_of(size_t a, size_t b) { return a < b ? a : b; }
static inline size_t most_of(size_t a, size_t b) { return a > b ? a : b; }
static inline size_t between(size_t x, size_t lo, size_t hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline V3 v4_way(const V4 *g) { return v3(g->c[0], g->c[1], g->c[2]); }
/// A part of `n` things' run a share `u` along: the piece it is on and how far along that.
typedef struct { size_t k; float t; } Along;
static inline Along along_of(float u, size_t n) { float x = u * (float)(n - 1); size_t k = least_of(place((double)x), n - 2); return (Along){k, x - (float)k}; }
float groom_long(const V3 *p, size_t n);                         // how long a line is
/// A line made rounder, its ends where they are; and `n` points evenly along it, `sum` being room for that.
void groom_smooth(V3 *p, size_t n, int times);
void groom_even(Mem *m, Floats *sum, const V3 *p, size_t many, V3 *out, size_t n);
/// Told of each strand's line, from as many threads as like to: its number and its points.
typedef void (*GroomEach)(void *of, uint32_t i, const V3 *line, size_t n);
/// All strands one by one, none kept: `each` may change how long that one is.
void groom_each(const Groom *g, const GroomPosed *p, unsigned threads, GroomEach each, void *of);

/// Places by where they are, to find those near one.
typedef struct { float cell; Map3 first; Ids head, last, next; V3s at; Ids own; } GroomNear;
typedef struct { float d; uint32_t i; } GroomFound;
static inline GroomNear near_new(float cell) { return (GroomNear){.cell = mostf(cell, 1e-6f)}; }
void groom_near_put(Mem *m, GroomNear *n, V3 p, uint32_t i);
/// Whether any that were put so near are.
bool groom_near_any(const GroomNear *n, V3 p, float r);
/// Whether one may be; `with` a number it goes by.
typedef bool (*GroomMay)(const void *of, uint32_t i, uint32_t with);
/// The nearest few (`most_`, as many as `out` has room for) that may be, nearest first, looking further and further round; how many.
size_t groom_near_few(const GroomNear *n, V3 p, size_t most_, GroomMay may, const void *of, uint32_t with, GroomFound *out);

// ---- head.c: a head's own frame, its hairline, and roots spread over skin
/// A place of a face as it is on the usual head, there in its centimetres, and how far it is over the lips, the lids and the ears.
typedef struct { V3 at; float lip, lid, ear; } HeadUsual;
typedef struct { float c[3][6]; } UsualTri;
LIST(UsualTri, UsualTris);
typedef struct { Bvh tree; UsualTris of; } Usually;
/// A head as hair sees it: places in its own centimetres, 0 in the middle of the skull. cm: the length of one across, along and up it; size: on the
/// whole. face: the face human() made, and `lift` how far it has been lifted since. rims: whether the skin hair grows from says itself where its
/// lids end. ears: the box round them, both as if on the left. brows: how much of a man's brows it has; full: how full they are beside another's.
/// Its measures are those of the head as the body was made. moved: how that went since; many: how many heads there are now; went: which part of it each is.
enum { GROOM_HEADS = 6 };
typedef struct {
    V3 at, cm; float size;
    bool has_face; RHumanFace face; V3 lift;
    bool has_usual; Usually usual;
    bool rims, has_ears; Box3 ears;
    float brows, full;
    const GrowthGround *ground;
    const GroomMoved *moved; uint32_t many, went[GROOM_HEADS];
} GroomHead;
static inline V3 groom_turned_way(const V3 from[3], const V3 to[3], V3 d) { return add(add(mul(to[0], dot(d, from[0])), mul(to[1], dot(d, from[1]))), mul(to[2], dot(d, from[2]))); }
static inline V3 was_way(const GroomWas *w, V3 d) { return w->is ? groom_turned_way(w->here, w->there, d) : d; }
static inline V3 now_way(const GroomWas *w, V3 d) { return w->is ? groom_turned_way(w->there, w->here, d) : d; }
static inline V3 was_at(const GroomWas *w, V3 p) { return w->is ? add(w->to, mul(was_way(w, sub(p, w->from)), w->large)) : p; }
static inline V3 now_at(const GroomWas *w, V3 p) { return w->is ? add(w->from, mul(now_way(w, sub(p, w->to)), 1.f / w->large)) : p; }
/// How the head a place is on went.
static inline GroomWas groom_was(const GroomHead *h, V3 p) { return h->moved ? h->moved->by(h->moved->of, h->moved->which(h->moved->of, p)) : (GroomWas){0}; }
bool groom_head_of(Mem *m, const Figure *f, const Figure *bare, const HumanRecipe *human, const GroomWith *with, GroomHead *out, const char **why);
GroomHead groom_head_none(V3 at, float size);
/// The same of one of its heads by number, and which of them a place is on.
static inline GroomWas groom_went(const GroomHead *h, uint32_t i) { return h->moved ? h->moved->by(h->moved->of, SPOT(h->went, i)) : (GroomWas){0}; }
static inline uint32_t groom_which(const GroomHead *h, V3 p) {
    if (!h->moved || h->many < 2) return 0;
    const uint32_t k = h->moved->which(h->moved->of, p);
    for (uint32_t i = 0; i < h->many; i++) if (SPOT(h->went, i) == k) return i;
    return 0;
}
static inline V3 head_as(const GroomHead *h, V3 p) { return v3((p.c[0] - h->at.c[0]) / h->cm.c[0], (p.c[1] - h->at.c[1]) / h->cm.c[1], (p.c[2] - h->at.c[2]) / h->cm.c[2]); }
static inline V3 head_l(const GroomHead *h, V3 p) { const GroomWas w = groom_was(h, p); return head_as(h, was_at(&w, p)); }
static inline V3 head_p(const GroomHead *h, V3 l) { return v3(h->at.c[0] + l.c[0] * h->cm.c[0], h->at.c[1] + l.c[1] * h->cm.c[1], h->at.c[2] + l.c[2] * h->cm.c[2]); }
bool groom_head_usual(const GroomHead *h, V3 p, HeadUsual *out);
float groom_head_scalp(const GroomHead *h, V3 p);                // 1 where the hair of a head grows, less at its edge, 0 beyond
float groom_head_above(const GroomHead *h, V3 p);                // how far above its hairline a place is, in centimetres
bool groom_head_by_brows(const GroomHead *h, V3 p);
float groom_head_grows(const GroomHead *h, const char *kind, V3 p);
V3s groom_head_rim(Mem *m, const GroomHead *h, uint32_t k, float side, bool low);
bool groom_head_over_lip(const GroomHead *h, V3 p, float *out);
float groom_head_place(const GroomHead *h, Text name, V3 p);

/// A place hair grows from: on which triangle, where, which way out, and how much grows there.
typedef struct { V3 at, up; float much; uint32_t tri; float on[3]; } GroomSeed;
LIST(GroomSeed, GroomSeeds);
/// Skin hair may grow on: its triangles, each with how much grows at its corners; `sum`: the area up to and with each, by how much grows on it.
typedef struct { const Figure *from; Tris tris; V3s much, up; Reals sum; } GroomSkin;
/// at: how much grows at each point, where that is known by its number and not by its place.
typedef struct { const void *of; bool (*may)(const void *of, size_t face); float (*much)(const void *of, V3 p); const Floats *at; } GroomGrows;
GroomSkin groom_skin_new(Mem *m, const Figure *from, const GroomGrows *how, unsigned threads);
GroomCap *groom_skin_cap(Mem *m, const GroomSkin *s, const GroomHead *head);
static inline double skin_area(const GroomSkin *s) { return s->sum.n ? AT(s->sum, s->sum.n - 1) : 0.; }
void groom_skin_scatter(Mem *m, const GroomSkin *s, size_t many, uint32_t seed, unsigned threads, GroomSeeds *out);   // evenly over it and thinner where less grows
GroomSeeds groom_skin_spread(Mem *m, const GroomSkin *s, float apart, uint32_t seed);                                 // no nearer to each other than `apart`
Hang groom_skin_hang(const GroomSkin *s, const GroomSeed *at);

// ---- land.c: what hair lies on and what presses on it
/// The room something was asked in, and whether it lies on what is worn. Each thread has its own; they are put together after.
typedef struct { V3 lo, hi; bool lies; } GroomRoom;
#define ROOM_NONE ((GroomRoom){{{FLT_MAX, FLT_MAX, FLT_MAX}}, {{-FLT_MAX, -FLT_MAX, -FLT_MAX}}, false})
static inline void room_add(GroomRoom *r, V3 p) { for (int k = 0; k < 3; k++) { if (p.c[k] < r->lo.c[k]) r->lo.c[k] = p.c[k]; if (p.c[k] > r->hi.c[k]) r->hi.c[k] = p.c[k]; } }
static inline void room_join(GroomRoom *r, const GroomRoom *o) { r->lo = lower(o->lo, r->lo); r->hi = upper(o->hi, r->hi); r->lies |= o->lies; }
typedef struct { Bvh skin; Tri3s up; bool has_over, has_hat; Bvh over, hat; float size; } GroomLand;
/// How far a place is out of what is under it, less than 0 in it; the way out; and how far it is up to a hat.
typedef struct { float d; V3 up; float roof; } GroomUnder;
bool groom_hairy(const char *mat);                               // names of what hair neither lies on nor is pressed by
/// on, out: places hair grows from and the way out there, by which a hat is told from a collar.
GroomLand groom_land_new(Mem *m, const Figure *f, const Figure *bare, V3s on, V3s out, float size, GroomRoom *room, unsigned threads);
bool groom_land_through(const GroomLand *l, V3 a, V3 b);
typedef struct { float d; V3 at, up; } GroomOnSkin;
bool groom_land_skin(const GroomLand *l, V3 p, float most_, GroomOnSkin *out);
GroomUnder groom_land_under(const GroomLand *l, V3 p, GroomRoom *room);

// ---- comb.c
/// One hair that others go by, its points where the groom keeps them. tie: the share of its length at which it is gathered; row: how far along
/// its row it starts, metres.
typedef struct { V3 *at; V4 *ground; float *roof; size_t n; uint32_t group; float tie, row; } GroomGuide;
LIST(GroomGuide, GroomGuides);
/// Where hair is drawn together, and the line it goes on by; a way across it at each of its points, turned with it.
typedef struct { V3 at, out; V3s line, up; } GroomTie;
/// All that is asked while hair is combed. fall: the way hair falls; gust: how hard the wind that moves it blows, 1 as strong as its weight.
typedef struct {
    const RGroomRecipe *r;
    RStyle s;
    const GroomHead *head;
    const GroomLand *land;
    float cm;
    GroomTie ties[2 * GROOM_HEADS]; size_t n_ties;                // those of one head after another's, `n_ties` of each
    V3 fall; float gust;
    V3s brow;                                                    // the brow's line in the head's centimetres
    bool beard;
} GroomCombing;
GroomCombing groom_combing_new(Mem *m, const RGroomRecipe *r, const RStyle *s, const GroomHead *head, const GroomLand *land, GroomRoom *room);
uint32_t groom_group(const GroomCombing *c, V3 l);
/// Room for the line of one guide after another.
typedef struct { Mem *m; V3s path, ups; Floats sum; GroomRoom room; } GroomPaper;
void groom_guide(const GroomCombing *c, const GroomSeed *seed, uint32_t i, GroomPaper *on, GroomGuide *g);
/// What lies under and over each point, the guide put out of it where it was smoothed into it.
void groom_stand(const GroomCombing *c, GroomGuide *g, GroomRoom *room);
// ---- skin.c: hair by a maker's own numbers
/// The skin those lie on, or where its lines begin, each point hanging on what it lies on of the figure. false: it lies elsewhere.
bool groom_own_stands(Mem *m, const GroomOwn *o, const Figure *f, unsigned threads, Figure *out, const char **why);
RStyle groom_own_style(const GroomOwn *o, RStyle s, uint32_t strands, float *cm);
float groom_own_much(const GroomOwn *o, size_t v, float usual);
float groom_own_lock(const GroomOwn *o, const Tri *t, const float *w);                // how wide the parts are its hair falls into there, metres
/// A number at a place of a triangle, `usual` where the file has none; the same of a way or a colour.
float groom_own_at(const Floats *of, const Tri *t, const float *w, float usual);
V3 groom_own_way(const V3s *of, const Tri *t, const float *w);
void groom_own_guide(const GroomOwn *o, const GroomCombing *by, const GroomSeed *seed, Tri t, uint32_t i, GroomPaper *on, GroomGuide *g);
float groom_parted(const RStyle *s, V3 l);                       // where the parting is at a place along the head
#define ROW_ 0.21f                                              /* rows of close braids lie this far round the head from each other, radians */
static inline float row_round(V3 l) { return atan2f(l.c[0], l.c[2] - -1.5f); }      // how far round the line from front to back a place is

// ---- coat.c: a beast's hair as strands
/// long_: the hair that hangs, not what lies; times: how long it was asked to be, times its own; tail: the bones of its tail, from its root on.
typedef struct { uint16_t bone; V3 at; } GroomBone;
LIST(GroomBone, GroomBones);
typedef struct { const GroomHide *hide; bool long_; float times; GroomBones tail; } GroomCoat;
/// 1: it is one; 0: it is not; -1: it cannot be.
int groom_coat_of(Mem *m, const RGroomRecipe *r, const GroomHide *hide, const Figure *f, GroomCoat *out, const char **why);
static inline float coat_cm(const GroomCoat *c) { return 0.0125f * c->hide->size; }
RStyle groom_coat_style(const GroomCoat *c, RStyle s);
float groom_coat_much(const GroomCoat *c, V3 p);
float groom_coat_about(const GroomCoat *c, V3 p);
bool groom_coat_stands(const GroomCoat *c, V3 p, float own);
float groom_coat_close(const GroomCoat *c, V3 p);
void groom_coat_guide(const GroomCoat *c, const GroomCombing *by, const GroomSeed *seed, uint32_t i, GroomPaper *on, GroomGuide *g);
Hang groom_coat_hang(const GroomCoat *c, V3 p, V3 root, const Hang *own);

static inline float fract(float x) { return x - truncf(x); }
/// No two hairs lie quite alike, and one bends a little on its way: each throws the light back from somewhere else, and that wanders when the light does. As round as hairs are
/// across, they are finer than a pixel and the mean of it is flat. `id`: the hair's own luck, `waves` how often it bends, `much` the slope between the two farthest.
static inline float tilt_of(float id, float u, float waves, float much) { return much * (0.8f * (fract(id * 57.f) - 0.5f) + 0.2f * sinf(TAU_ * (waves * u + fract(id * 311.f)))); }
