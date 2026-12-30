// What the files of forge/ have among themselves: `Loft`, the skins everything here is put together of, and short words for lists.
// The `Mem` of a call is called `m` wherever these words are used: LINE, KEPT, BAR and the like ask it for room.
//
// A closure of the Rust that is handed over (how wide a band is along its way, where a point goes) is an expression here: the caller
// works it out for every point and hands over the list.
#pragma once
#include "forge/lists.h"
#include "recipe/recipe.h"

/// The one of these the text is, from 0 on; -1 for none.
#define WHICH(text, ...) ({ static const char *const w_[] = {__VA_ARGS__}; int at_ = -1; Text t_ = (text); for (size_t i_ = 0; i_ < COUNT(w_); i_++) if (at_ < 0 && recipe_is(t_, w_[i_])) at_ = (int)i_; at_; })
#define W(word) ((Text){word, sizeof(word) - 1})
#define IS(text, word) recipe_is(text, word)

// ---- loft.c: skins drawn over rings of points, each corner laid out flat as it is made
#define LOFT_USED "mark:use"          // how much each point is held, dragged or rubbed
#define LOFT_HELD "mark:held"         // 1 where the first hand goes, a half on the rest of a handle
/// How it turns from face to face: by its angle, as everything is; at each an edge, as ground steel; at none.
typedef enum { PLAIN, HARD, SMOOTH } LoftEdge;
typedef struct { uint32_t from; float how; } LoftUse;
LIST(LoftUse, LoftUses);
/// Triangles of one stuff. `rub`: how worn what is made next is; `woven`: its bands have a round selvedge along each side.
typedef struct {
    Mem *m;
    V3s pts;
    Tris tris;
    V3s say;
    Floats soft, wear;
    float strip, panel, rub;
    bool woven, has_held;
    LoftUses used;
    Edges torn;
    V3 held[2];
} Loft;
LIST(Loft, Lofts);
static inline Loft loft_new(Mem *m) { return (Loft){.m = m}; }
static inline bool loft_none(const Loft *k) { return !k->tris.n; }
float loft_next(Loft *k, bool fits);
void loft_rings(Loft *k, Rows rings, bool shut, bool fits, LoftEdge edge);
void loft_cap(Loft *k, V3s ring, V3 out, LoftEdge edge);
void loft_flat(Loft *k, V3s pts, V2s on, Tris tris, V3 up, bool fits);
void loft_laid(Loft *k, V3s pts, V2s on, Tris tris, LoftEdge edge);
void loft_turned(Loft *k, V3 at, V3 up, V3 side, V2s prof, size_t n, float flat, LoftEdge edge);
void loft_bar(Loft *k, V3s line, Floats r, size_t n);                       // `r`: at each point; as BAR
void loft_hoop(Loft *k, V3s line, V3 up, V2s shape, LoftEdge edge);
void loft_band(Loft *k, V3s line, V3s up, Floats wide, float thick, bool ends);     // `wide`: at each point; as BAND
void loft_touched(Loft *k, float how);
void loft_broken(Loft *k, size_t from);
void loft_whole(Loft *k);
void loft_hold(Loft *k, V3 from, V3 to);
/// All of another's, its points at `at`: as many as it has, then the two ends of what is held. As ADD.
void loft_add(Loft *k, const Loft *o, V3s at);
V3s loft_places(const Loft *o);                                             // what `at` is made from
Loft loft_flipped(const Loft *k);                                           // its faces turned over, its points not yet
Loft loft_copy(const Loft *k);
Mesh loft_mesh(const Loft *k, unsigned threads);
Floats loft_far(Mem *m, V3s line);                                          // how far along each point is, 0 to 1
V3s loft_fair(Mem *m, V3s p, size_t per);
V3s loft_even(Mem *m, V3s p, size_t n);

/// A bar whose radius, a band whose width is what the expression says at `t` of its way, 0 to 1.
#define ALONG(line, t, ...) ({ Floats far_ = loft_far(m, line); for (size_t i_ = 0; i_ < far_.n; i_++) { float t = far_.p[i_]; (void)t; float at_ = (__VA_ARGS__); far_.p[i_] = at_; } far_; })
#define BAR(k, line, n, t, ...) do { V3s bar_ = (line); loft_bar(k, bar_, ALONG(bar_, t, __VA_ARGS__), n); } while (0)
#define BAND(k, line, up, thick, ends, t, ...) do { V3s bar_ = (line); loft_band(k, bar_, up, ALONG(bar_, t, __VA_ARGS__), thick, ends); } while (0)
/// All of `other`, each point `p` of it where the expression says.
#define ADD(k, other, p, ...) do { const Loft *of_ = (other); V3s at_ = loft_places(of_); for (size_t i_ = 0; i_ < at_.n; i_++) { V3 p = at_.p[i_]; V3 to_ = (__VA_ARGS__); at_.p[i_] = to_; } loft_add(k, of_, at_); } while (0)
/// Its mirror image, each point put where the expression says.
#define FLIPPED(other, p, ...) ({ Loft flip_ = loft_flipped(other); for (size_t i_ = 0; i_ < flip_.pts.n; i_++) { V3 p = flip_.pts.p[i_]; V3 to_ = (__VA_ARGS__); flip_.pts.p[i_] = to_; } flip_; })

// ---- fit.c: what lies on a wall, its back at y = 0, its face to -Y
/// Which way a flat thing is put: its x, its y, its way out, and where its middle is.
typedef struct { V3 at, x, y; } Lie;
#define WALL ((Lie){{{0.f, 0.f, 0.f}}, {{1.f, 0.f, 0.f}}, {{0.f, 0.f, 1.f}}})
static inline V3 lie_out(const Lie *w) { return cross(w->x, w->y); }
static inline V3 lie_put(const Lie *w, V2 p, float h) { return add(w->at, add(add(mul(w->x, p.c[0]), mul(w->y, p.c[1])), mul(lie_out(w), h))); }
/// How high a plate stands at a place of it; `f` NULL: nowhere.
typedef struct { float (*f)(const void *of, V2 p); const void *of; } High;
#define LEVEL ((High){0})
float fit_area(V2s l);
V2s fit_within(Mem *m, V2s l, float by);
void fit_plate(Loft *k, const Lie *w, V2s outline, Faces2 holes, float thick, float ease, High high);
V2s fit_round(Mem *m, V2 at, float r, size_t n);
size_t fit_steps(float r);
V2s fit_slab(Mem *m, float w, float h, float r);
V2s fit_both(Mem *m, V2s right);
void fit_head(Loft *k, V3 at, V3 up, V3 x, float r, Text kind);
void fit_staple(Loft *k, V3 at, V3 x, V3 out, float wide, float high, float r);
void fit_parts(const RFitting *f, Loft o[2]);                               // iron, and brass

// ---- join.c: straps, buckles, rings, rivets, stitches
typedef struct { V3 p, n; } Out;                                            // a place and the way out there
LIST(Out, Outs);
V2s join_wire(Mem *m, float r, size_t n);
void join_ring(Loft *k, V3 at, V3 up, float r, float thick);
void join_rivet(Loft *k, V3 at, V3 up, float r, bool washer);
void join_stitches(Loft *t, V3s line, V3s up, float every, float r);
/// The same for what is long and seen from a few steps off: each a short ridge of three sides, and no more of them on a line than `most`.
void join_dashes(Loft *t, V3s line, V3s up, float every, float r, size_t most);
void join_buckle(Loft *k, V3 at, V3 along, V3 up, float wide);
typedef struct {
    V3s line, up;                                                           // along the outer side of what it lies on, and the way out there
    float wide, thick;
    bool has_buckle, rivets, sewn;
    float buckle;                                                           // where along it a buckle is, 0 to 1
    float every;                                                            // how far apart its cuts are, if it is long: its seams are dashes then. 0: as fine as it is narrow
    Outs on[2];                                                             // where the same piece goes on past its two ends: the middle of its thickness
} Strap;
void join_strap(const Strap *s, Loft *hide, Loft *metal, Loft *thread);
void join_belt(Loft *hide, float x, float high, float deep, float wide, float thick);
#define NO_AXIS v3(0.f, 0.f, 0.f)
#define AXIS_X v3(1.f, 0.f, 0.f)
#define AXIS_Y v3(0.f, 1.f, 0.f)
#define AXIS_Z v3(0.f, 0.f, 1.f)
#define TO_US v3(0.f, -1.f, 0.f)                                            // the way a wall's face looks
static inline float eased(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
void loft_sort(Floats f);                                                   // as the Rust's `total_cmp`
V2s loft_flat_of(Mem *m, V3s l);                                            // a line's x, never left of the middle, and its y
Rows loft_dedup(Rows r);                                                    // without those that are as the one before

// ---- blade.c: swords and scabbards. A sword's origin is where its blade leaves the guard, its point up +Z
bool blade_sword(Text name, RSword *out);                                   // false: there is no such kind
float blade_bow(const RSword *s, float z);
V3 blade_oval(const RSword *s, float z);                                    // its section's halves across and through, evened to an oval, and where its middle is
void blade_parts(const RSword *s, Loft o[5]);                               // blade, guard and pommel, grip, wire, trim
void blade_scabbard(const RScabbard *s, Loft o[9]);                         // leather, metal, strap, thread, then the sword's five; how many are used is 4 or 9
// ---- what writing takes, handed in from above (forge.h)
typedef struct ForgeNeeds ForgeNeeds;

// ---- gauge.c, lamp.c
extern const char *const WICK_MATS[2];
size_t gauge_mats(const RGauge *g, const char *const **out);
void gauge_parts(const RGauge *g, const ForgeNeeds *by, Loft o[5]);
float gauge_rivet(float wide, float tall);
size_t gauge_many(const RScale *s);
void wick_parts(const RChimney *c, Loft o[2]);
void wick_lips(const RChimney *c, double out[2]);

// ---- wood.c: each board is a part of its own, then the iron and the brass
size_t wood_boards(const RWood *w, bool has[2]);
Loft wood_part(Mem *m, const RWood *w, size_t i);

// ---- lash.c, works.c, carry.c: straps, works of small parts, what hangs from a belt
V3s girth_ways(Mem *m, const RLash *s, V3s p);
void girth_parts(const RLash *s, Loft o[3]);                                 // hide, metal, thread
size_t works_mats(const RWorks *w, const char *const **out);
void works_parts(const RWorks *w, const ForgeNeeds *by, Loft o[3]);
size_t carry_mats(const RCarry *c, const char *const **out);
void carry_parts(const RCarry *c, Loft o[5]);

// ---- what c/solid has for words (solid/in.h, which cannot stand beside recipe.h): written as printf does; a number as the Rust's `{}`
const char *solid_why(Mem *mem, const char *how, ...) __attribute__((format(printf, 2, 3)));
const char *solid_real(Mem *mem, double x);
const char *solid_real32(Mem *mem, float x);

/// Sorts a list so that what is alike stays in its order: the expression says that `b` comes before `a`.
#define SORTED(list, a, b, ...) do { __auto_type s_ = &(list); __auto_type o_ = AGAIN(*s_); \
    for (size_t w_ = 1; w_ < s_->n; w_ *= 2) { \
        for (size_t f_ = 0; f_ < s_->n; f_ += 2 * w_) { \
            size_t x_ = f_, m_ = least_of(f_ + w_, s_->n), y_ = m_, e_ = least_of(m_ + w_, s_->n), t_ = f_; \
            while (x_ < m_ && y_ < e_) { const __typeof__(*s_->p) *a = &s_->p[x_], *b = &s_->p[y_]; if (__VA_ARGS__) o_.p[t_++] = s_->p[y_++]; else o_.p[t_++] = s_->p[x_++]; } \
            while (x_ < m_) o_.p[t_++] = s_->p[x_++]; \
            while (y_ < e_) o_.p[t_++] = s_->p[y_++]; } \
        __typeof__(*s_) z_ = *s_; *s_ = o_; o_ = z_; } } while (0)

// ---- tie.c, fasten.c
Why tie_make(Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh *out);
D3s tie_hung(Mem *m, D3s pts, double sag);
Why fasten_make(Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, unsigned threads, Mesh *out);

// ---- horned.c, charm.c, carve.c: metal that sweeps out of what it is on, what hangs from it, carving in wood
extern const char *const THORN_MATS[2];
RHornBlade thorn_new(Text kind, double length);
void thorn_onto(const RHornBlade *b, Loft *to);
void thorn_gem(Text kind, float r, V3 at, Loft *metal, Loft *stone, float fine);
void thorn_cluster(const RHornCluster *c, Loft o[2]);
void thorn_wing(const RHornWing *w, Loft *out);
size_t charm_mats(const RCharm *c, const char *const **out);
void charm_parts(const RCharm *c, Loft o[2]);
double carve_usual(Text kind, double size);
void carve_skin(const RCarving *c, unsigned threads, Loft *out);

// ---- arm.c: weapons with a haft, a string or a strap (arm.h)
#include "forge/forge.h"
Why arm_mats(Mem *m, const RArm *a, ForgeMats *out);                        // why: something it is told by is not there
Why arm_mesh(Mem *m, const RArm *a, uint8_t part, unsigned threads, Mesh *out);

// ---- strung.c: straps, ropes and cords that end in the air or go through things; `faces`: those of each part
void strung_looks(Mem *m, const Mesh *mesh, const RParts *parts, const Whichs *faces, unsigned threads, ForgeLooks *out);

// ---- gun.c
#include "forge/gun_said.h"
Gun gun_said(Mem *m, const RGun *g);                                        // forge.c: a recipe's gun as the guns' own files have it
/// One of the clips a gun has (GUN_CLIPS): what moves in it, by keys on its bones.
RClipRecipe gun_clip(Mem *m, const Gun *g, const GunFrame *frame, const char *which, RSpan span);

// ---- gun_paint.c: the coats of each material the pictures hold; glass and what is lit have none
RTextMats gun_paint(Mem *m, const Gun *g, const GunFrame *f, const char *const *has, size_t n);
/// The pictures of a gun, `size` pixels a side: 0 for what suits it.
RTexture gun_texture(Mem *m, const Gun *g, const GunFrame *f, const char *const *has, size_t n, uint32_t size, RSpan span);

// ---- hat.c, helm.c, sheet.c, light.c: what is worn on a head, and sheet metal (helm.h, sheet.h)
#include "forge/helm.h"
extern const char *const HAT_PARTS[4], *const HAT_KINDS[12];
bool hat_trimmed(const RHat *h);                                            // whether it has a band, a cord or a bound edge
bool hat_open(Text kind);                                                   // of metal round the brow, open above
bool hat_takes(Text kind, const char *word);                                // the words that say something of a kind
/// Handed in: the head (helm_skull) and its skin's points, and what `with` is, made; NULL when there is none.
Why hat_make(Mem *m, const RHat *h, const Skull *s, V3s pts, const Mesh *with, unsigned threads, Mesh *out);
