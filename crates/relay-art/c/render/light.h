// What lights a picture: soft boxes, balls, spots and suns, surfaces that glow, and the world all round. A path aims for one of them at
// each surface, chosen by what each could give that place, and one that finds a light by itself is weighed against that chance. The C
// of src/render/light.rs, and (lamps.c) of lamps.rs: many lamps, looked at as branches of a tree.
//
// Handed in: what burns by its own shape (`Fire`), which is flame.rs's.
#pragma once
#include "file/bytes.h"
#include "render/aim.h"
#include "render/sample.h"

/// Most lights in a scene, the world and what glows counted.
enum { LIGHT_MOST = 32 };
typedef enum { GOBO_NONE, GOBO_WINDOW, GOBO_SLATS, GOBO_LEAVES, GOBO_RAYS } Gobo;
/// -1: none is called so.
int light_gobo(const char *name);

/// `n`: which way the surface faces that asks, or null.
typedef struct { const void *of; V3 glow; float (*worth)(const void *of, V3 p, const V3 *n); bool (*aim)(const void *of, V3 p, V2 u, Aim *out); } LampFire;

typedef enum { LIGHT_RECT, LIGHT_DISC, LIGHT_BALL, LIGHT_SPOT, LIGHT_SUN, LIGHT_FIRE } LightKind;
/// `a`, `b`: half its width and half its height from the middle; `n` the way it faces. A spot is full inside `inner` and nothing past
/// `outer` (cosines). Of a sun `at` is the way it is and `edge` the cosine of its radius. `seen`: by the camera, not only by mirrors.
/// `ghost`: it stands for light that something else gives; aimed for, and not met as a light.
typedef struct {
    LightKind kind;
    V3 a, b, n;
    float r, inner, outer, edge;
    Gobo gobo;
    LampFire fire;
    V3 at, glow;
    bool seen, ghost;
} Light;
LIST(Light, Lamps);

Light light_area(V3 at, V3 to, const float size[2], bool round, V3 watts);
Light light_ball(V3 at, float r, V3 watts);
Light light_fire(const LampFire *f);
Light light_spot(V3 at, V3 to, float r, float angle, float soft, V3 watts);
Light light_sun(V3 way, float degrees, V3 watts);
float light_worth(const Light *l, V3 p, const V3 *n);
bool light_aim(const Light *l, V3 p, V2 u, Aim *out);
bool light_meet(const Light *l, V3 p, V3 way, float *t);
float light_chance(const Light *l, V3 p, V3 way, float far);

// ---- the world
/// Light from every way, as a map: rows from straight up to straight down, columns round from -Y.
typedef struct { size_t wide, high; V3s px; Floats rows, cols; float mean, turn; bool even; V3 all; } World;
typedef struct { V3 way; float full, end; V3 glow; } Window;
LIST(Window, Windows);
typedef struct { V3 top, horizon, ground; float fall; Windows windows; } Sky;
V3 world_way(float u, float v);
World world_even(Mem *m, V3 c);
World world_sky(Mem *m, const Sky *s);
/// Keeps `px`, which is of `m`.
World world_of(Mem *m, size_t wide, size_t high, V3s px);
void world_turn(World *w, float degrees, float by);
V3 world_see(const World *w, V3 d);
Aim world_aim(const World *w, V2 u);
float world_chance(const World *w, V3 d);
/// A photograph of all that is round a place: `.hdr` or `.exr`.
bool world_read(Mem *m, const void *bytes, size_t n, World *out, Wrong *w);

// ---- what glows
/// A triangle that glows, in its group.
typedef struct { uint32_t tri; Tri3 corners; float area; } Lit;
LIST(Lit, Lits);
typedef struct { float m[3][4]; } Put34;
static inline V3 put_point(const Put34 *a, V3 p) { V3 o; for (int r = 0; r < 3; r++) o.c[r] = a->m[r][0] * p.c[0] + a->m[r][1] * p.c[1] + a->m[r][2] * p.c[2] + a->m[r][3]; return o; }
/// The glowing triangles of one material on one thing, aimed for together, each by its size.
typedef struct { V3 glow; Lits tris; Floats sums; float area; V3 mid; float reach, size; bool placed; Put34 at; } Group;
LIST(Group, Groups);
Group light_group(Mem *m, V3 glow, Lits tris);
/// The same on one of many that stands so.
Group light_put(const Group *g, const Put34 *at);
static inline float light_power(const Group *g) { return lum(g->glow) * g->area; }

typedef struct { V3 mid; float reach, power; uint32_t kids[2], up; } LampNode;
LIST(LampNode, LampNodes);
typedef struct { LampNodes all; uint32_t root; } LampTree;
/// The most lamps there may be; past them what is there many times is left to luck.
#define LAMP_ROOM ((size_t)1 << 17)
#define LAMP_NONE UINT32_MAX

/// `first`: of each of the copies where its lamps begin in `of`; `of` which of `groups` each is.
typedef struct { Lamps list; Groups groups; const World *world; LampTree tree; Ids first, of; } Lights;
/// The chance of each light being aimed for from one place: `list`, then what it looks at of the lamps, then the world.
typedef struct { float of[LIGHT_MOST]; uint32_t cut[LIGHT_MOST]; uint32_t cuts; bool faces; V3 n; uint32_t aims; } Odds;
/// A light aimed for: the triangle it is on, when it is a surface that glows (`lamp` is then no LAMP_NONE).
typedef struct { Aim aim; uint32_t lamp, tri; V2 at; } LampFound;

Lights light_all(Mem *m, Lamps list, Groups groups, const World *world, Ids first, Ids of);
uint32_t light_lamp(const Lights *l, uint32_t group, uint32_t copy);
static inline bool light_many(const Lights *l) { return l->groups.n + l->list.n + 1 > LIGHT_MOST; }
void light_odds(const Lights *l, V3 p, const V3 *n, Odds *out);
/// Where a glowing triangle is that goes about, and how large it was over how large it is; false for one that does not.
typedef bool (*LitNow)(const void *of, const Lit *t, Tri3 *at, float *less);
bool light_find(const Lights *l, V3 p, const Odds *odds, float pick, V2 u, LitNow now, const void *of, LampFound *out);
float light_group_chance(const Lights *l, const Odds *odds, V3 p, uint32_t g, float far, float cos);
float light_world_chance(const Lights *l, const Odds *odds, V3 way);
/// The lamps met on the way before `far`, one after another: from `*i` on the next one, its light, and the chance of having aimed for it.
bool light_met(const Lights *l, V3 p, V3 way, float far, bool camera, const Odds *odds, size_t *i, V3 *glow, float *chance);

// ---- lamps.c
typedef struct { V3 mid; float reach, power; } LampAt;
LIST(LampAt, LampAts);
LampTree lamp_tree(Mem *m, LampAts lamps);
float lamp_worth(const LampNode *n, V3 p, const V3 *faces);
void lamp_cut(const LampTree *t, V3 p, const V3 *n, float *worth, size_t room, Odds *out);
uint32_t lamp_down(const LampTree *t, uint32_t i, V3 p, const V3 *n, float u, float *by);
bool lamp_up(const LampTree *t, uint32_t lamp, const Odds *cut, V3 p, const V3 *n, size_t *k, float *by);
/// The flames in what burns, each by itself: `reach` how large a ball round it is, `power` as how much surface it is seen from a side.
LampAts lamp_flames(Mem *m, Lits lit);
LIST(Lits, LitLists);
/// What glows on one thing, apart where it lies apart.
LitLists lamp_apart(Mem *m, Lits tris, size_t most);
