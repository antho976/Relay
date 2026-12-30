// What the files of c/graft share: the soup a skin is taken apart into (soup.c), and the place on it where something is put (site.c).
#pragma once
#include "graft/graft.h"
#include "stuff/orb.h"
#include "hide/in.h"
#include "mesh/bvh.h"

/// How a shape of the figure's moves a point.
typedef struct { uint16_t shape; V3 by; } Shift;
/// What a point hangs on, and how the shapes move it: never changed once made, so points that have the same share it.
typedef struct { const Share *p; size_t n; } HangsOn;
typedef struct { const Shift *p; size_t n; } Moved;
typedef struct {
    V3 at, up;
    HangsOn hang;
    Moved moves;
    float mark[2];                  // what its paint is told, 0 to 1 each: how far down a throat or up a tooth, how far round it; on an eye, where from its front
    float crust[2];                 // on skin: how much of it is crust, and a number of the plate it is of
    bool on_face; float face[6];    // on a person's head: where on the usual face it is
} Point;
LIST(Point, Points);
LIST(Points, PointRows);
/// A corner: its point, where on a picture, its colour.
typedef struct { uint32_t v; V2 uv; Rgba color; } Corner;
typedef struct { Corner c[3]; uint32_t mat, part; } Bit;
LIST(Bit, Bits);
/// touched: points whose place or neighbours changed: they face anew.
typedef struct { Mem *m; Points p; Bits t; Flags touched; unsigned threads; uint8_t *room; size_t left; } Soup;
LIST(Ids, IdsList);
typedef struct { void *of; float (*at)(void *of, V3 p); } SizeAsk;
typedef struct { void *of; bool (*is)(void *of, V3 p); } NearAt;
typedef struct { void *of; float (*in)(void *of, const Point *p); } InsideAsk;

HangsOn soup_hang(Soup *s, HangsOn a, HangsOn b, float t);          // `mixed`
Point soup_between(Soup *s, const Point *a, const Point *b, float t);
/// The faces `is` says, out of a figure; the rest stay in it.
Soup soup_of(Mem *m, Figure *f, Flags is, unsigned threads);
uint32_t soup_push(Soup *s, Point p);
void soup_finer(Soup *s, SizeAsk size);
void soup_flip(Soup *s, NearAt near);
/// Cut along where `inside` is 0 and what is over 0 left out. The edge of the hole, the longest first: its points in turn, the skin on their
/// left as one looks at it from outside.
IdsList soup_carve(Soup *s, InsideAsk inside);
/// Solid locks of fur that stand where `inside` is over 0 go, each of them whole.
void soup_shorn(Soup *s, Figure *f, InsideAsk inside);
void soup_band(Soup *s, Ids a, Ids b, uint32_t mat, uint32_t part);
void soup_face(Soup *s, uint32_t a, uint32_t b, uint32_t c, uint32_t mat, uint32_t part);
/// Back into the figure, after what is left of it. `box`: its skin has no UVs of its own to keep.
void soup_box(Mem *m, Mesh *g);                               // box.c: UVs by its faces, as shapes::lay_box_uv has them
void soup_onto(Soup *s, Figure *f, bool box);

// ---- site.c
/// A place on the skin with its ways: right, up and out.
typedef struct { V3 at, x, y, z; } Here;
Here site_new(V3 at, V3 z, float turn);                           // `turn`: degrees its up is turned from the body's, clockwise as one looks at it
static inline V3 site_of(const Here *f, V3 p) { V3 d = sub(p, f->at); return v3(dot(d, f->x), dot(d, f->y), dot(d, f->z)); }
static inline V3 site_way(const Here *f, V3 p) { return add(add(mul(f->x, p.c[0]), mul(f->y, p.c[1])), mul(f->z, p.c[2])); }
static inline V3 site_point(const Here *f, V3 p) { return add(f->at, site_way(f, p)); }

/// The names of a figure's materials, one more put to them when it is asked for.
typedef struct { Mem *m; Words *names; Jsons *look; } Slots;
uint32_t slot_of(Slots *s, Text name);
/// What every graft is put on with. fine: the skin as fine as it can be, for what is baked from it; part: the first number of parts not used
/// yet; size: how large the body is beside a man of 1.8 m.
/// rest: what of the figure is no skin, where its fur is.
typedef struct { Soup *s; Here frame; uint32_t seed; bool fine; Slots *mats; uint32_t part; float size; Figure *rest; } Site;
Bvh soup_tree(const Soup *s);                                       // of what is skin
Point site_held(const Site *w, V3 p);                               // the skin nearest a place: what it hangs on and how it moves
/// A tube of rings, each a list of as many points: its sides, and its last ring closed to a point.
void site_tube(Site *w, PointRows rings, uint32_t mat, uint32_t part, const Point *tip);
float ring_noise(uint32_t seed, uint32_t k, float n, float turn);   // smooth round a ring, -1 to 1: `n` waves or so in one turn

/// What is called when it is asked for with a name and made a part: each gives the names of the parts it made.
bool maw_cut(Site *w, const RMaw *m, RTexts *made, const char **why);
bool orb_set(Site *w, const RGraftEye *e, RTexts *made, const char **why);
bool horn_grow(Site *w, const RGraftHorn *h, bool mirrored, RTexts *made, const char **why);
/// Where each of a row stands, and its way out.
LIST(OnSkin, OnSkins);
bool horn_rows(Mem *m, const RGraftHorn *h, Text at, const Figure *f, Pose g, const PlaceAsk *bones, const Bvh *tree, const HideFace *face, OnSkins *out, const char **why);
bool horn_on_head(Text at);
bool crust_lay(Site *w, const RCrust *c, const HideGround *g, HideWheres of, size_t places, RTexts *made, const char **why);
