// What the files of roam/ share, for nobody else: a body that is not on a floor, told by keys, holds and stands, and what a move is made of.
// roam/body.rs, roam/hold.rs and roam/mod.rs say what each number is.
#pragma once
#include "roam/roam.h"

#define FELL 9.81
#define SOON 0.28                                                           // how long before it takes hold a limb is on its way there, and after it lets go

/// Something a hand or a foot is on for a while (roam::body::Hold).
typedef struct {
    double from, to; Trs at; V3 out; float bent; V3 over;
    bool has_off, has_come, loose, has_fingers, has_bar;
    V3 off, come; float past; double near; Digits shut, open; float free; V3 bar; float bar_high;
} Cling;
LIST(Cling, Clings);
static inline Cling cling_new(double from, double to, Trs at, V3 out) { return (Cling){.from = from, .to = to, .at = at, .out = out, .near = SOON}; }
/// One stand of a foot that rolls over its sole (roam::body::Step).
typedef struct { double from, to; V3 at; float yaw, strike, push, hang; double heel; float lift, clear; bool has_free, has_edge; double free; float edge; } Foothold;
LIST(Foothold, Footholds);
static inline Foothold foothold_new(double from, double to, V3 at) { return (Foothold){.from = from, .to = to, .at = at, .strike = -12.f, .push = 34.f, .hang = 4.f, .heel = 0.6, .lift = 0.05f}; }
Trs foothold_flat(const Foothold *s, const Doll *d, int k);
/// A bone that beats, and how.
typedef struct { size_t bone; Keys by; } Beats1;
LIST(Beats1, Beats1s);
/// A whole performance: what each part does over time (roam::body::Part). Hips and holds are in the world.
typedef struct {
    double seconds; bool round; V3 goes;
    Keys hips, pelvis, chest, head, root, yaw, shoulder[2], arm[2], wrist[2], elbow[2], leg[2];
    Beats1s more;
    Clings holds[4];
    Footholds steps[2];
    bool has_open[2], has_shut[2];
    Digits open[2], shut[2], wide[2];                                       // shut and wide go together
    float most[2]; double calm; bool over;
} Feat;
#define FEAT(s) (Feat){.seconds = (s), .most = {0.985f, 0.985f}, .calm = 0.10}
void airborne_put(Mem *m, Keys *k, double t, const float *v, size_t wide, REase e);
#define KEY(list, t, ...) airborne_put(m, &(list), t, (const float[]){__VA_ARGS__}, sizeof((const float[]){__VA_ARGS__}) / sizeof(float), EASE_SMOOTH)
#define KEYV(list, t, v) airborne_put(m, &(list), t, (v), sizeof(v) / sizeof(float), EASE_SMOOTH)
/// A row of keys, each a time and so many numbers.
#define KEYS(list, wide, ...) do { const struct { double t; float v[wide]; } row_[] = {__VA_ARGS__}; for (size_t i_ = 0; i_ < sizeof row_ / sizeof *row_; i_++) airborne_put(m, &(list), row_[i_].t, row_[i_].v, wide, EASE_SMOOTH); } while (0)
#define HANGS 5.f, 9.f, 0.965f, 6.f                                         // an arm that hangs
double airborne_ease(double x);
Quat airborne_turned(const float v[3]);
Quat airborne_framed(V3 d0, V3 l0, V3 d, V3 l);
V3 airborne_across(V3 v, V3 along);
void airborne_fore(const Doll *d, int k, V3 along, float far, V3 out, V3 *fore, V3 *side);
Clings airborne_held(Mem *m, const Feat *p, int limb);
float airborne_busy(Mem *m, const Feat *p, int k, double t);
void airborne_cleared(Mem *m, Feat *p, const Doll *d, const Land *ground);
/// Puts what a performance says into a clip; `ends`: how it stood before and how it stands after, or empty.
void airborne_onto(Mem *m, const Doll *d, Clip *c, const Feat *p, const Hand *const hands[2], bool spot, const Pose ends[2], const Stage *solid, unsigned threads);

typedef struct { V3 at; float yaw; } Heel;                                  // where a foot stands, flat, from the middle, and how it is turned
/// What a move has to work with: the body, where it stands at its start and its end, its clip.
typedef struct { Mem *m; const Doll *d; const Hand *hands[2]; Heel feet[2][2]; bool looped, full[2]; } Perch;
typedef struct { const char *name; Mesh mesh; } Thing1;
LIST(Thing1, Thing1s);
/// A move worked out: what the body does, what it does it on, and what is to be told of it.
typedef struct {
    Feat part; Thing1s things; Events events; Roamed roam;
    bool has_edge; V3 edge;
    enum { FLOOR_KEPT, FLOOR_NONE, FLOOR_AT } floor; float floor_at;
    JsonPairs did;
} Made;

// ---- clasp.c: a hand worked out on what it holds (roam/hold.rs)
typedef enum { LAY_OVER, LAY_AWAY, LAY_UP } Lays;
typedef struct { bool is; V3 at; Quat q; Digits shut, open; } Clasp;
static inline Trs clasp_at(const Clasp *h, V3 p) { return (Trs){add(p, h->at), h->q, {{1.f, 1.f, 1.f}}}; }
static inline void clasp_by(const Clasp *h, Feat *p, int k) { if (h->is) { p->shut[k] = h->shut; p->wide[k] = h->open; p->has_shut[k] = true; } }
static inline void clasp_fingers(const Clasp *h, Cling *c) { c->has_fingers = h->is; if (h->is) { c->shut = h->shut; c->open = h->open; } }
Clasp clasp_round(const Perch *s, int k, V3 along, float r, Lays lay);
Clasp clasp_hooked(const Perch *s, int k);
Clasp clasp_flat(const Perch *s, int k, float inward);
Trs clasp_ball(const Perch *s, int k, V3 p, float tip, float out);
Trs clasp_wall(const Perch *s, int k, V3 at, float tip, float out);

// ---- the moves
bool climb_ladder(const Perch *s, const RRoam *r, Made *o, const char **why);
V3 climb_elbow(int k);
bool climb_rope(const Perch *s, const RRoam *r, Made *o, const char **why);
bool climb_cliff(const Perch *s, const RRoam *r, Made *o, const char **why);
bool climb_vault(const Perch *s, const RRoam *r, Made *o, const char **why);
bool ledge_go(const Perch *s, const RRoam *r, Made *o, const char **why);
void ledge_thrown(Mem *m, Feat *p, double t0, double seconds, V3 from, V3 to, double up);
void ledge_quiet(Mem *m, Feat *p, double t);
bool stairs_go(const Perch *s, const RRoam *r, Made *o, const char **why);
bool swim_go(const Perch *s, const RRoam *r, Made *o, const char **why);
bool glide_go(const Perch *s, const RRoam *r, Made *o, const char **why);
static inline void made_event(Mem *m, Events *to, const char *name, double t, const Doll *d, size_t bone) { PUSH(m, *to, (Event){name, (float)t, -1.f, bone == NO_BONE ? NULL : d->f->joints.p[bone].name}); }
static inline size_t made_hand(const Doll *d, int k) { return d->has_arm[k] ? d->arms[k][2] : NO_BONE; }
static inline void made_thing(Mem *m, Made *o, const char *name, Mesh mesh) { PUSH(m, o->things, (Thing1){name, mesh}); }
static inline double made_cents(double x) { return round(x * 100.) / 100.; }
static inline void made_borne(Mem *m, Made *o, double from, double to, Borne by) { PUSH(m, o->roam.borne, (BorneTime){(float)from, (float)to, by}); }

// ---- stow.c: what a hand has in it while it climbs, across the back (roam/stow.rs)
typedef struct { bool is; size_t bone, on; Trs at; V3 long_; float rear; V3 tip; bool has_head; size_t head; V3 mid; float room; } Stowed;
Stowed stow_of(Mem *m, const Doll *d, int k, Ats bones, const Stowed *on_it);
void stow_onto(Mem *m, const Stowed *s, const Doll *d, Pose p);
Pose stow_held(Mem *m, const Stowed *s, const Doll *d, int k, Pose p);
/// Put away in `n` frames; `gone`: how much the hand has let go of it in each.
Poses stow_goes(Mem *m, const Stowed *s, const Doll *d, int k, Pose held, Pose then, size_t n, Floats *gone);
// ---- soar.c: a beast on its own wings (beast/motion.rs)
bool soar_fly(Mem *m, const Figure *f, Clip *c, const RRoam *r, bool fresh, const char **why);
