// Cloth sewn in folds: src/cloth/sew.rs in C. Pleats, gathers, ruffles, flounces, tiers and puffs, along a line of a body or an edge of a
// garment. Nothing falls here: first comes the smooth sheet the folds stand on, then each row of the cloth is folded across it.
#pragma once
#include "cloth/cut.h"

/// Rows of a sheet's few points: from which on, how many steps round it and down, and whether it closes.
typedef struct { uint32_t from, n[2]; bool closed; } RideGrid;
/// A point of the cloth: on which of them, how far round and how far down, in their steps.
typedef struct { uint32_t grid; float at[2]; } RideSpot;
LIST(RideGrid, RideGrids);
LIST(RideSpot, RideSpots);
/// What folded cloth goes along with as it moves: the smooth sheet its folds stand on, of few points; `held` along its line.
typedef struct ClothRide { V3s at; Tris tris; Ids held; bool arm, round; RideGrids grids; RideSpots on; } ClothRide;
typedef struct { size_t n; struct { uint32_t v; float by; } c[9]; } RideShares;
LIST(RideShares, RideWith);
/// Which of its points each point of the cloth goes along with, and by what share.
RideWith cloth_ride_with(Mem *m, const ClothRide *r, unsigned threads);

/// A place of a line on a body and the way it looks out of that.
typedef struct { D3 at, out; } SeamLook;
LIST(SeamLook, SeamLooks);
typedef struct { SeamLooks l; bool closed; } SeamLine;
LIST(SeamLine, SeamLines);
typedef struct {
    const RClothFall *f;
    const Figure *body;          // who wears it: the figure of the first thing it is on; NULL: that is none
    const ClothPattern *edge;    // for a frill: the garment of `edge` as it fell (cloth_fallen's); NULL: there is none
    SeamLines along, to;         // else the lines of its `along` and `to`, as src/cloth/sew.rs's `lines` finds them by star_lines.rs and star_panel.rs
    unsigned threads;
} ClothSewing;
extern const char *const cloth_FOLDS[8][2];             // what cloth may do along its line, and what each is
extern const char *const cloth_HEMS[3];
/// Its pattern has a ride, and says of the fall only its points and where it goes through itself.
Why cloth_sewn(Mem *m, const ClothSewing *o, ClothFallen *out);

// ---- sheet.c: the sheet, for sew.c alone
enum { SEW_ROUND = 160 };                               // points round it
typedef enum { ON_TRUNK, ON_NECK, ON_ARM, ON_LEG } SewOn;
typedef struct { SewOn on; double side; } SewPart;      // side: above 0 for the left
typedef struct { const Figure *f; Words names; D3s at; Mesh tris; unsigned threads; } SewBody;
typedef struct { D3s at, out; Reals long_, v; size_t n; bool closed, turned; } SewSheet;      // rows of `n` points
bool sew_bone(const SewBody *b, const char *name, D3 *out);
D3s sew_line(Mem *m, const SewBody *b, SewPart p);
SewPart sew_part(Mem *m, const SewBody *b, D3 p);
Bvh sew_throat(Mem *m, const SewBody *b, double far);
Bvh sew_skin(Mem *m, const SewBody *b, SewPart p, bool arms);
D3s sew_drawn(Mem *m, SeamLooks l, bool closed, const Bvh *skin, double reach);
double sew_longer(const RSewing *s, double u, bool closed);
double sew_spare(const RSewing *s);
double sew_long(const SewSheet *s, double v);
D3 sew_at(const SewSheet *s, double u, double v, D3 *out);
Why sew_sheet(Mem *m, const RSewing *s, D3s line, bool closed, SewPart part, const SewBody *b, const Bvh *skin, double gap, const double *floor_, SewSheet *out);
Why sew_puffed(Mem *m, const RSewing *s, D3s a, D3s b, SewPart part, const SewBody *body, const Bvh *skin, const Bvh *other, double gap, SewSheet *out, double *long_);
static inline double sew_smooth(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }
