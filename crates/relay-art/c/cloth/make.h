// What is made of a cloth that lies: its two sides and its rim, cords, and what a tailor puts on a garment. What this part's files share.
#pragma once
#include "cloth/in.h"
#include "cloth/rows.h"
static const float PIF = 3.14159265358979323846264338327950288f, TAUF = 6.28318530717958647692528676655900577f;

// ---- form.c: shapes of solid.h, whose names clash with recipe.h's
Why cloth_tube(Mem *m, D3s pts, double r, uint32_t seg, bool closed, unsigned threads, Mesh *out);
Why cloth_bar(Mem *m, D3s pts, double r, uint32_t seg, bool cap, bool closed, unsigned threads, Mesh *out);
Why cloth_lathe(Mem *m, D2s prof, uint32_t seg, Ids rim, unsigned threads, Mesh *out);
Why cloth_plate(Mem *m, D2s outer, const D2s *holes, size_t many, double t, unsigned threads, Mesh *out);
Why cloth_box(Mem *m, D3 size, double bev, uint32_t seg, unsigned threads, Mesh *out);
Why cloth_fewer(Mem *m, const Mesh *mesh, size_t tris, bool sewn, Mesh *out);

// ---- make.c
#define SEWN "sewn"
#define SHEET 1.f
#define PATCH 2.f
#define WHOLE 3.f
void cloth_by_face(Mem *m, Mesh *o, const char *name, Floats v);
void cloth_all_faces(Mem *m, Mesh *o, const char *name, float x);
void cloth_on_it(Mem *m, Mesh *o, uint32_t x);             // "worn": 0 the side that is seen, 1 all else
void cloth_uv(Mem *m, Mesh *o, V2s uv);
static inline V2s uv_of(const Mesh *m) { const Layer *l = mesh_layer(m, "uv"); V2s o = {0}; if (l && l->data.kind == OF_V2 && l->by == BY_CORNER) o = l->data.v2; return o; }
Mesh cloth_thick(Mem *m, const Mesh *sheet, float t, Floats border, bool sewn, float hem, unsigned threads);
void cloth_joined(Mem *m, Mesh *to, const Mesh *more);     // `to` with no points: it is `more` then

// ---- along.c
/// A cord `r` thick, or with `w` a tape so wide and `r` thick, over the folds of a cloth along `places` near its outer side. `half`: how far off
/// its middle the cloth's own side is at each point.
Why cloth_laid_along(Mem *m, const Mesh *sheet, Floats half, D3s places, double r, double w, unsigned threads, Mesh *out);

// ---- trim.c: a garment as it lies, and what trims are put on by
typedef struct { const RWear *wear; const ClothPattern *pattern; const Mesh *sheet; Floats half; float t; const Figure *body; NearAsk near; unsigned threads; } TrimOn;
typedef struct { Mem *m; Words names; V3s at; } TrimBones;
Why trim_bones(Mem *m, const TrimOn *l, TrimBones *out);
Why trim_bone(const TrimBones *b, const char *name, V3 *out);
Why trim_size(const TrimBones *b, float *out);
/// A place on the sheet: a triangle, where on it, and the cloth's own two ways there.
typedef struct { size_t tri; V3 at; V2 uv; } Spot;
LIST(Spot, Spots);
/// `piece`: the piece of the pattern each triangle is of. `edge`: how wide a rounded edge is.
typedef struct { Mem *m; const TrimOn *l; V3s n; Bvh tree; Tris tris; V2s uv; Ids piece; Flags rim; float edge, off; } TrimSheet;
TrimSheet trim_sheet(Mem *m, const TrimOn *l, float edge);
Spot trim_place(const TrimSheet *s, size_t tri, V3 p);
bool trim_hit(const TrimSheet *s, V3 o, V3 d, Spot *out);
bool trim_nearest(const TrimSheet *s, V3 p, Spot *out);
V2 trim_upright(const TrimSheet *s, const Spot *p);
bool trim_flat(const TrimSheet *s, uint32_t piece, V2 q, Spot *out);
V3 trim_out(const TrimSheet *s, const Spot *p, float *half);
Flags trim_round(const TrimSheet *s, const Spot *p, float r);
LIST(V3s, TrimLines);
TrimLines trim_lines(const TrimSheet *s, const char *name);
float trim_from_line(V3s l, V3 p);
/// Some of a garment's triangles, being cut to a shape and lifted off it.
typedef struct { V2 p[3]; } Uv3;
LIST(Uv3, Uv3s);
typedef struct { V3s at, n; Floats base, high; Flags rim; Tris tris; Uv3s uv; } TrimPatch;
/// How far within a line a place is, below 0 outside; or how far a place is to be lifted.
typedef float (*TrimAsk)(const void *of, V3 at, V2 u);
TrimPatch trim_patch(const TrimSheet *s, Flags keep);
/// Split where `ask` is `less`; what is below goes when `drop`.
void trim_cut(Mem *m, TrimPatch *p, TrimAsk ask, const void *of, float less, bool drop);
void trim_lift(TrimPatch *p, TrimAsk ask, const void *of);
Mesh trim_mesh(Mem *m, const TrimPatch *p, float t);
Flags trim_by(const TrimSheet *s, V3s line, float far);    // the triangles with a corner so near a line
float trim_rounded(float inside, float edge);
TrimLines trim_edges(const TrimSheet *s);
typedef struct { uint32_t piece; float u0, ends[2]; } TrimFront;
Why trim_front(const TrimSheet *s, TrimFront *out);
typedef struct { V3 at[3]; } Across3;
LIST(Across3, Rounds);
Why trim_waist(const TrimSheet *s, const TrimBones *b, float w, float off, Rounds *out);
Why trim_add_all(Mem *m, const RGarmentTrim *t, const TrimOn *l, Mesh *out);
typedef struct { V3 p, way; float w, h; } TrimPouch;
Why trim_pouch(const TrimSheet *s, const TrimBones *b, Text name, bool flaps, bool yoke, TrimPouch *out);
#define TRIM_EDGE 0.0016f

// ---- stuff.c, lapel.c, trousers.c, dress.c
typedef struct { V3 at, out; } TrimStud;
LIST(TrimStud, TrimStuds);
Why trim_buttons(const TrimSheet *s, const RGarmentTrim *t, size_t n, float r, Mesh *out);
Mesh trim_plainly(const TrimSheet *s, const Mesh *m);
Why trim_extra(Mem *m, const RExtra *e, const RGarmentTrim *t, const TrimOn *l, Mesh *out);
Why trim_holes(Mem *m, const RGarmentTrim *t, const TrimOn *l, size_t n, float r, Mesh *out);
Why trim_put(Mem *m, const Mesh *shape, V3 at, V3 x, V3 y, V3 z, Mesh *out);
Why trim_lapels(const TrimSheet *s, float w, float t, Mesh *out);
Why trim_studs(const TrimSheet *s, float w, float t, TrimStuds *out);
typedef struct { float way, z; } HipSpot;
LIST(HipSpot, HipSpots);
typedef struct { V3 mid; float size; HipSpots waist; } TrimHips;
Why trim_hips(const TrimSheet *s, const TrimBones *b, TrimHips *out);
Why trim_front_pockets(const TrimSheet *s, const TrimHips *h, float high, Mesh *out);
Why trim_fly(const TrimSheet *s, const TrimHips *h, float high, Mesh *out);
Why trim_yoke(const TrimSheet *s, const TrimHips *h, float high, Mesh *out);
Why trim_loops(const TrimSheet *s, const TrimBones *b, const TrimHips *h, float high, Mesh *out);
/// Meshes of one stuff side by side on their flat cloth.
typedef struct { Mem *m; Mesh mesh; float off; unsigned threads; } TrimMade;
void trim_grid(TrimMade *o, const TrimLines *g, float t, V3 out);          // places in rows as cloth `t` thick, `out` the way its good side is at its middle
Why trim_dress(const TrimSheet *s, Text what, float w, const RGarmentTrim *t, Mesh *out);

// ---- tie.c: what those that are tied on are tied by
Why cloth_neck_ends(Mem *m, const RWear *w, const ClothPattern *p, const Figure *f, double t, unsigned threads, Mesh *out);
Why cloth_tied(Mem *m, const RWear *w, const ClothPattern *p, const Figure *f, double t, unsigned threads, Mesh *out);

// ---- row.c: what is sewn on along an edge
typedef struct { const ClothPattern *pattern; const Mesh *sheet; Floats half; float t; } RowOn;
Why cloth_row(Mem *m, const ClothMake *a, const RowOn *on, Mesh *out);

/// The band an apron is tied round the waist by, as a strip, for what is under it to be drawn in by. False: there is none.
bool cloth_girt(Mem *m, const ClothPattern *p, const Figure *f, double t, V3s *at, Tris *tris);

#define PLACED(call) do { Why why_ = (call); if (why_) return why_; } while (0)
static inline bool trim_any(const Mesh *m) { return m->at.n > 0; }
