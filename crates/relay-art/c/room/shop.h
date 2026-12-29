// The workbench of c/room, for its own files: boards, limbs, turned legs, plates with round rims and upholstery, each put in as one piece of its
// stuff, in the piece of furniture or on one of its doors and drawers. The C of src/world/room/shop.rs.
//
// What the Rust makes "on" a place, or "with" a door, is a block here: ON(s, where) { .. } and MOVES(s, mover) { .. }. Neither may be left by a
// return, a break or a goto.
#pragma once
#include "room/room.h"
#include "world/in.h"

/// Something of it that opens, turns or comes out: a part of its own in the game, its origin on its pivot. `axis`: the way its hinge points, or the
/// way it slides; `most`: how far it goes, in degrees or metres.
typedef RoomMover ShopMover;
typedef struct { const char *mat; int mover; size_t at; } ShopGroup;           // mover -1: it stands still
LIST(ShopGroup, ShopGroups);
typedef struct {
    Works w;
    ShopGroups groups, held;                // `held`: the group that goes on, when several pieces are one stuff of no grain
    RoomMovers movers;
    int now;
    size_t one;                             // what is put in goes to this group, less one: a thing of several pieces that is one part. 0: each to its own
    RShopOnly only;
    double open;
    Xf xf;                                  // where what is put in next stands
    size_t turn;
    Cut cut;
    bool lit;                               // whether `lights` is asked for
    RoomLights lights;
} Shop;
enum { SHOP_MOST = 255 };

LIST(D2s, D2Rows);
LIST(D3s, D3Rows);
LIST(size_t, Counts);
typedef struct { double c[4]; } Rect;
LIST(Rect, Rects);
typedef const char *Word;
LIST(Word, Words);
static inline Rect rect(double a, double b, double c, double d) { return (Rect){{a, b, c, d}}; }
#define ALL3(...) ((D3s){(D3[]){__VA_ARGS__}, sizeof((D3[]){__VA_ARGS__}) / sizeof(D3), 0})
#define ROWS3(...) ((D3Rows){(D3s[]){__VA_ARGS__}, sizeof((D3s[]){__VA_ARGS__}) / sizeof(D3s), 0})
#define OWN2(m, ...) D2s_of(m, (const D2[]){__VA_ARGS__}, sizeof((const D2[]){__VA_ARGS__}) / sizeof(D2))
#define OWN3(m, ...) D3s_of(m, (const D3[]){__VA_ARGS__}, sizeof((const D3[]){__VA_ARGS__}) / sizeof(D3))
static inline double degrees_of(double a) { return a * (180. / PI64); }
#define OWN1(m, ...) Reals_of(m, (const double[]){__VA_ARGS__}, sizeof((const double[]){__VA_ARGS__}) / sizeof(double))
static inline Reals Reals_of(Mem *m, const double *p, size_t n) { Reals l = {0}; SIZED(m, l, n); copy(l.p, p, n * sizeof *p); return l; }
#define OWN_D3s(m, ...) D3Rows_of(m, (const D3s[]){__VA_ARGS__}, sizeof((const D3s[]){__VA_ARGS__}) / sizeof(D3s))
static inline D3Rows D3Rows_of(Mem *m, const D3s *p, size_t n) { D3Rows l = {0}; SIZED(m, l, n); copy(l.p, p, n * sizeof *p); return l; }
#define TEXT(t) ((Text){t, sizeof(t) - 1})
#define SAYS(a, word) (!strcmp(a, word))
static inline bool same_D3(D3 a, D3 b) { return a.c[0] == b.c[0] && a.c[1] == b.c[1] && a.c[2] == b.c[2]; }
/// A line, a height over a floor or a wall, and one over a place: a function and what it holds.
typedef struct { double (*f)(const void *of, double t); const void *of; } Curve;
typedef struct { double (*f)(const void *of, double x, double z); const void *of; } Field;
typedef struct { double (*f)(const void *of, D2 p); const void *of; } Height;

Shop joiner_new(Mem *m, uint64_t seed, uint8_t level, RShopOnly only, double open, double apart);
#define ON(s, x) for (struct { Xf was; bool in; } on_ = {joiner_on(s, x), true}; on_.in; (s)->xf = on_.was, on_.in = false)
Xf joiner_on(Shop *s, Xf x);
#define MOVES(s, mover) for (struct { int was; bool in; } mv_ = {joiner_moves(s, mover), true}; mv_.in; (s)->now = mv_.was, mv_.in = false)
int joiner_moves(Shop *s, ShopMover m);
Text joiner_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));
/// The word at `i` of what it is told, or that one.
Text joiner_with(RTexts with, size_t i, const char *usual);
static inline size_t shop_seg(const Shop *s, size_t n) { return upper_n(n >> s->w.level, n >= 16 ? 6 : 3); }     // fewer steps of something round from afar
Xf joiner_about(D3 at, D3 axis, double degrees);
/// Outlines, counter-clockwise about the origin: with round corners, round, and with its corners cut off, as machines are made.
D2s joiner_rr(Mem *m, double w, double d, double r, size_t seg);
D2s joiner_disc(Mem *m, double r, size_t seg);
D2s joiner_cut8(Mem *m, double w, double d, double c);

size_t joiner_part(Shop *s, const char *mat);                                  // the group that the next piece of that stuff is of, for `one`
/// The skin of a stuff while something is laid on it: `sheet_at` puts a place where it stands.
typedef struct { Skin *k; size_t part, from; Xf x; } Sheet;
Sheet cloths_new(Shop *s, const char *mat);
static inline V3 sheet_at(const Sheet *h, D3 p) {
    const double (*m)[4] = h->x.m; V3 o;
    for (int k = 0; k < 3; k++) o.c[k] = (float)(m[k][0] * p.c[0] + m[k][1] * p.c[1] + m[k][2] * p.c[2] + m[k][3]);
    return o;
}
void cloths_end(Shop *s, const Sheet *h, bool turn);                            // `turn`: turned right side out, if it is not

/// How a cushion is stuffed: how round its edges are, how far its top and its sides stand out in their middle, how far it has been sat in, how deep
/// the folds are that run from its corners and seams, the buttons that pull it in (where on its top, from its middle) and how deep, and the stuff
/// of the cord along its seams.
typedef struct { double r, crown, bulge, sag, folds; D2s tufts; double deep; const char *pipe; } Pad;

void joiner_board(Shop *s, const char *mat, D3 lo, D3 hi);
void joiner_block(Shop *s, const char *mat, D3 lo, D3 hi, Cut c);
void joiner_boards(Shop *s, const char *mat, D3 lo, D3 hi, size_t across, size_t n, double gap, double off);      // side by side along `across`
void joiner_plate(Shop *s, const char *mat, D2s o, double z0, double z1, double r, double under);                  // rims rounded by `r` above and `under` below
void joiner_soft_box(Shop *s, const char *mat, D3 lo, D3 hi, double corner, double r);
void joiner_front(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t, double corner, double r);            // it stands, its front at `y`
void joiner_framed(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t, double w);
void joiner_turned(Shop *s, const char *mat, D2s prof, size_t seg);
void joiner_bar(Shop *s, const char *mat, D3s pts, double r, size_t seg);
void joiner_taper(Shop *s, const char *mat, D3s pts, Curve r, size_t seg);
void joiner_hoop(Shop *s, const char *mat, D3s pts, double r, size_t seg);
void joiner_limb(Shop *s, const char *mat, D3s pts, D2s size, double round, D3 up);
void joiner_shell(Shop *s, const char *mat, D3Rows lines);
D3 joiner_go(const void *xf, D3 p);                                                   // where a place comes to
void joiner_shines(Shop *s, D3 p, double watts, bool flame);
void joiner_tube_of(Shop *s, const char *mat, D3Rows lines);
void joiner_ring_of(Shop *s, const char *mat, double r0, double r1, double z0, double z1);
void joiner_holed(Shop *s, const char *mat, D2s outer, D2Rows holes, double z0, double z1);
void joiner_basin(Shop *s, const char *mat, double w, double d, double z0, double z1, double t, double deep, double r);
void joiner_chain(Shop *s, const char *mat, D3 a, D3 b, double r, double long_);
// ---- soft things and small ones: stuffed.c
void joiner_cloth_of(Shop *s, const char *mat, D2s pts, Tris faces, size_t rim, double t, Height wave);
void joiner_stud(Shop *s, const char *mat, D3 p, D3 way, double r, double high);
void joiner_studs(Shop *s, const char *mat, D3s line, double every, D3 way, double r);
void joiner_pad(Shop *s, const char *mat, D3 lo, D3 hi, Pad o);
void joiner_pillow(Shop *s, const char *mat, double a, double b, double t);
void joiner_books(Shop *s, double x0, double x1, double y, double z, double most_, double deep, double full);
void joiner_book(Shop *s, double t, double d, double h);
// ---- sheets and mouldings: flat.c
/// Plaster over x and z (left, right, bottom, top): as flat as `y` says at each place, and gone where `on` (it may be none) is under 0, with an
/// edge `t` thick.
void joiner_sheet(Shop *s, const char *mat, Rect r, double step, double t, Field y, Field on);
void joiner_sheet_of(Shop *s, const char *mat, D3Rows lines);                    // through lines, seen from where the second is over the first and they run right
void joiner_cut_front(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t, double c, double r);
void joiner_mould(Shop *s, const char *mat, double x0, double x1, double z, D2s prof);        // along x at a wall: (out, up) from its foot
void joiner_sheet_flat(Shop *s, const char *mat, double w, double d, double step, Field z);  // a floor that is not quite even
void joiner_sheet_under(Shop *s, const char *mat, double w, double d, double step, Field z, double t, Field on);
void joiner_tube_flat(Shop *s, const char *mat, D2s o, D2s i, double z0, double z1);          // between two outlines of as many points
double lay_none(const void *of, double x, double z);                          // 0
#define EVEN ((Field){lay_none, NULL})
D2s lay_once(D2s o);                                                         // no point twice over
void lay_back(Shop *s, Rects of, double t);                                   // the side of a wall nobody lives on
// ---- what of it there is
bool joiner_has(const Shop *s, size_t part);                                     // whether it is there and wanted
typedef struct { bool is; Rect it; } MaybeRect;
static inline void reversed_D2s(D2s l) { for (size_t i = 0; i < l.n / 2; i++) { D2 a = l.p[i]; l.p[i] = l.p[l.n - 1 - i]; l.p[l.n - 1 - i] = a; } }
#define SHELL_THICK 0.24                                                       // of a wall
