// Guns: what one sees of them and how that moves; there is nothing inside. The C of src/forge/gun*.rs.
//
// A gun is put together on a bench in millimetres, its muzzle along +X, its left side at +Y, up at +Z: `Bench` holds its pieces, each
// a Shape of c/solid. `gun_make` takes them to metres and turns them to look along -Y, as all this tool makes does. This header knows
// nothing of recipe.h, whose shapes have the names of c/solid's: forge.c hands over what a recipe says as a `Gun` (gun_said.h).
#pragma once
#include "forge/gun_said.h"
#include "solid/solid.h"

typedef struct { D2s outer; Flats holes; } GunLetter;
LIST(GunLetter, GunLetters);

/// How finely it is made: how far a round may stand off its circle, steps in a rounded edge, points round a loft.
typedef struct { double off; uint32_t seg; size_t loft; double turn; } Fine;
/// A solid of one stuff that goes with one moving part; `used`: how much hands and holsters rub it, 0 to 1.
typedef struct { const char *bone, *mat; Shape shape; float used; } GunPiece;
typedef struct { const char *name, *parent; D3 at; } GunJoint;
/// A place with a name: where a hand goes, or something is fixed.
typedef struct { const char *name, *bone; D3 at, rot; } GunPoint;
typedef struct { D3 at, size; double lean; } GunBox;                        // what a game bumps into; `lean`: about y, degrees
LIST(GunPiece, GunPieces);
LIST(GunJoint, GunJoints);
LIST(GunPoint, GunPoints);
LIST(GunBox, GunBoxes);
typedef struct { Mem *m; const GunWriter *by; Fine fine; GunPieces pieces; GunJoints joints; GunPoints points; GunBoxes boxes; } Bench;
/// All of it on the bench; `hold` is what stands at the model's origin: where the hand closes on the grip.
Bench gun_bench(Mem *m, const Gun *g, const GunWriter *by, D3 *hold);

// ---- what its files have among themselves
#define MM 0.001
#define P(x, y) ((D2){{x, y}})
#define Q(x, y, z) ((D3){{x, y, z}})
#define PS(...) KEPT(D2s, __VA_ARGS__)
#define QS(...) KEPT(D3s, __VA_ARGS__)
#define HOLES(...) KEPT(Rings, __VA_ARGS__)
#define SHAPES(...) KEPT(Shapes, __VA_ARGS__)
#define RINGS(...) KEPT(GunRings, __VA_ARGS__)
#define REALS(...) KEPT(Reals, __VA_ARGS__)
#define NONE ((Rings){0})
#define CHAINED(a, b) ({ __auto_type c_ = AGAIN(a); APPEND(c_, b); c_; })
/// A side one looks along: what a turned or a flat thing's own z becomes.
typedef enum { TO_AHEAD, TO_BACK, TO_LEFT, TO_RIGHT, TO_UP, TO_DOWN } To;
/// Both sides, 1 the left.
#define BOTH(s, to) for (int s##_i = 0; s##_i < 2; s##_i++) for (double s = s##_i ? -1. : 1., *s##_o = &s; s##_o; s##_o = NULL) for (To to = s##_i ? TO_RIGHT : TO_LEFT, *s##_t = &to; s##_t; s##_t = NULL)
static inline bool like(const char *a, const char *b) { return !strcmp(a, b); }
static inline double d2dot(D2 a, D2 b) { return a.c[0] * b.c[0] + a.c[1] * b.c[1]; }
static inline uint32_t gun_multiple(size_t n, size_t of) { return (uint32_t)((n + of - 1) / of * of); }

/// One ring of a loft: its middle, half its length along a way in the side view leaned by `lean` degrees from ahead (90: up), half its
/// breadth, how square it is (2 is round, 6 nearly a box), and how much broader its far end is.
typedef struct { D3 at; double length, broad, square, lean, egg; } Ring;
LIST(Ring, GunRings);
static inline Ring gun_ring(D2 at, double length, double broad, double square, double lean) { return (Ring){Q(at.c[0], 0., at.c[1]), length, broad, square, lean, 0.}; }
static inline Ring ring_egg(Ring r, double egg) { r.egg = egg; return r; }
/// The same stood out by so much all round.
static inline Ring ring_out(Ring r, double by) { r.length += by; r.broad += by; return r; }
GunRings gun_through(Mem *m, GunRings r, size_t per);                       // rings between those said, drawn smoothly through them

Shape gun_moved(Mem *m, Shape of, Xf xf);
Shape gun_shift(Mem *m, Shape of, D3 at);                                   // so many millimetres
Shape gun_swung(Mem *m, Shape of, D3 about, int axis, double by);           // degrees about 0 the barrel's axis, 1 across, 2 up
Shape gun_other(Mem *m, Shape of);                                          // the same on the other side
Shape gun_cut(Mem *m, Shape of, Shapes with), gun_join(Mem *m, Shape of, Shapes with), gun_keep(Mem *m, Shape of, Shape with);
/// Its outward edges eased by `r`, those between two corners of a box alone when there are any.
Shape gun_eased(Mem *m, Shape of, double r, uint32_t seg, D3s in);
D3s gun_rect(Mem *m, double x0, double z0, double x1, double z1, double r);
D3s gun_snub(Mem *m, D3s l, double c);                                      // its corners cut off straight by `c`
D3s gun_concat(Mem *m, Rings of);
D3 gun_place(D3 p, D3 from);                                                // a place of the bench in the model, metres
Xf gun_into(D3 from);

Fine bench_fine(const char *detail);
uint32_t bench_sides(const Bench *b, double r);
D2s bench_trace(const Bench *b, D3s l);                                     // an outline through corners (x, z, r), each turned with a radius r
Shape bench_mill(const Bench *b, D3s l, Rings holes, D2 y, double bev);     // from the side: corners (x, z, r)
Shape bench_drafted(const Bench *b, D2s l, D2 y, double slant);
Shape bench_drawn(const Bench *b, D3s l, Rings holes, D2 x, double bev);    // along the barrel: corners (y, z, r)
Shape bench_flat(const Bench *b, D3s l, Rings holes, D2 z, double bev);     // from above: corners (x, y, r)
Shape bench_block(const Bench *b, D3 a, D3 c, double bev);
Shape bench_turned(const Bench *b, D2s prof, D3 at, To to);                 // on a lathe: (r, how far along)
Shape bench_turned_by(const Bench *b, D2s prof, D3 at, To to, size_t seg);
Shape bench_rod(const Bench *b, D3 at, To to, double r, double length, double ease);
Shape bench_knurl(const Bench *b, D3 at, To to, double r, double length, size_t n, double deep);
Shape bench_prism(const Bench *b, D3 at, To to, double r, double length, size_t sides);
Shape bench_wire(const Bench *b, D3s pts, double r, bool closed);
Shape bench_loft(const Bench *b, GunRings rings, D2 ends);                  // skinned over rings, its two ends rounded over by `ends`
/// The same bench with so many points round a loft, for lofts alone.
static inline Bench bench_with(const Bench *b, size_t round) { Bench o = *b; o.fine.loft = round; return o; }
#define LOFTED_WITH(b, round, rings, ends) ({ Bench with_ = bench_with(b, round); bench_loft(&with_, rings, ends); })
void bench_rubbed(Bench *b, const char *bone, const char *mat, float used, Shape shape);
void bench_add(Bench *b, const char *bone, const char *mat, Shape shape);
void bench_joint(Bench *b, const char *name, const char *parent, D3 at);
void bench_point(Bench *b, const char *name, const char *bone, D3 at);
void bench_bump(Bench *b, D3 a, D3 c, double lean);

// ---- gun_parts.c
typedef struct { double from, to, r, bore, y, z; } Barrel;
D2s gun_dome(Mem *m, double r, double deep, double end);
void bench_barrel(Bench *b, const char *bone, Barrel of, const char *look);
void bench_rail(Bench *b, const char *bone, const char *mat, D2 x, D2 at, To to);
void bench_screw(Bench *b, const char *bone, D3 at, To to, double r, bool hex, double turn);
void bench_pins(Bench *b, const char *bone, double half, D3s at);
void bench_bosses(Bench *b, const char *bone, const char *mat, double half, double proud, D3s at);
void bench_stamp(Bench *b, const char *bone, const char *mat, const char *words, D2 at, double y, double size);
void bench_trigger(Bench *b, const char *parent, D2 at, double length, const char *look);
D3s bench_bow(const Bench *b, D3s l);
void bench_guard(Bench *b, const char *bone, const char *mat, D3s outer, D3s hole, double half);
GunRings bench_grip_rings(const Bench *b, D2 top, double lean, double length, D2 size, double square, size_t per);
void bench_inlet(Bench *b, const char *bone, const char *wood, const char *strap, float used, GunRings rings, D3s seam, double half);
void bench_scales(Bench *b, const char *bone, const Gun *g, GunRings rings, double out, D3s outline);
void bench_magazine(Bench *b, const char *parent, GunRings rings, D2 around, D3 foot, const char *mat, bool ribs);
void bench_sights(Bench *b, const char *bone, D3 back, D3 front, double broad, bool spots);
Shapes bench_ridges(const Bench *b, D2 x, D2 z, double y, double step, double slant, double deep);

// ---- gun_long.c, for gun_pump.c too: what goes to the shoulder, and a grip under a receiver
D3 bench_butt(Bench *b, Ring last);
D3 bench_stock(Bench *b, const Gun *g, double x, double z, double h, double length, double drop);
GunRings bench_handle(Bench *b, const Gun *g, D2 top, double lean, double length);

// ---- gun_fit.c: what goes on a gun, and where
typedef struct {
    D3 hold;                                                                // where the hand closes on the grip: the model's origin
    struct { bool is; const char *bone; D2 at[2]; } sight;                  // from where to where along the top there is room; how high and how far aside that is
    struct { const char *bone; D2 at; double r; } muzzle;                   // how far ahead, how high, how thick the barrel is
    struct { bool is; const char *bone; D2 at; } under;
    struct { bool is; const char *bone; D3 at; } side;
    struct { bool is; D3 at[2]; } sling;                                    // ahead and behind
} Mounts;
const char *gun_hand(const Gun *g);                                         // what the hand holds is of
bool gun_has(const Gun *g, const char *what);
size_t gun_takes(const char *kind, const char *const **out);                // what can be put on each kind
void gun_points(const Mounts *on, Bench *b);
void gun_fit(const Gun *g, const Mounts *on, Bench *b);
void bench_bipod(Bench *b, D3 at);

// ---- gun_short.c, gun_west.c, gun_long.c, gun_pump.c: each kind
Mounts gun_pistol(const Gun *g, Bench *b), gun_revolver(const Gun *g, Bench *b), gun_flintlock(const Gun *g, Bench *b), gun_western(const Gun *g, Bench *b), gun_rifle(const Gun *g, Bench *b),
    gun_shotgun(const Gun *g, Bench *b), gun_smg(const Gun *g, Bench *b), gun_sniper(const Gun *g, Bench *b), gun_scifi(const Gun *g, Bench *b), gun_pump(const Gun *g, Bench *b);
