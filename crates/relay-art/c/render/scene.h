// Everything a picture is of, as triangles in the world with what they are made of, in one tree; and a path of light through it. The C
// of src/render/scene.rs and (trace.c) trace.rs.
//
// Handed in, each null where there is none: the air (volume.rs), what glows with a shape and what a fire makes of a surface (src/fx),
// hair as strands (hair.rs), covers and water (cover.rs, water.rs), the air of a wide view (far.rs). They are function pointers, called
// from as many threads as draw.
#pragma once
#include "mesh/bvh.h"
#include "render/crowd.h"
#include "render/material.h"

/// A mesh put somewhere: `normal`, `uv` and `color` a corner where it has them, `mat` a face; all its faces are triangles. `seen`: by
/// the camera; when not, it still shades, mirrors and lights the rest. `subject`: what the picture is of, and not what it stands on.
/// `many`: where it is again and again in what `xf` places; none: once, at `xf`.
typedef struct { const Mesh *mesh; Materials mats; Xf xf; bool seen, subject; Twins many; } Thing;
LIST(Thing, Things);

/// A corner of a surface: where it is, the way it faces, and what is painted there. Triangles side by side that say the same of a point
/// have one between them: a scene of eight million is held in half of what it takes with all three written down for each.
typedef struct { V3 at, way; V2 uv; Rgba color; } Nook;
LIST(Nook, Nooks);
/// A triangle: which corners it has. `group`: where its light is aimed for, or LAMP_NONE. `flat`: its corners all face as it does.
typedef struct { uint32_t nook[3], group, mat : 29; bool seen : 1, subject : 1, flat : 1; } Face;
_Static_assert(sizeof(Face) == 20 && sizeof(Nook) == 36, "there are millions of them");
LIST(Face, Faces);

/// What goes about while the picture is taken: the last of the scene's own triangles, from `first` on. `normals`: the way of each corner
/// at each moment, a triangle's one after another.
typedef struct { bool is; uint32_t first; Moving tree; Tris normals; } SceneGoes;

/// A floor without end that only takes shadows, at a height, and how much light it throws back up.
typedef struct { bool is; float z, color; } Catch;

// ---- what is handed in
/// What a ray finds in the air on its way: how much gets through, what is added, and what of a fire's own light a path is to count.
typedef struct { float lets; V3 light, fire; } AirWay;
/// Who asks: the eye, a path that has met something, or the air itself while it is worked out; and what of the fire on its way a path
/// counts: none, all of it (none was aimed for), or its share by the odds where it comes from and the chance it had of going this way.
typedef enum { AIR_EYE, AIR_PATH, AIR_ALL, AIR_SHARE, AIR_SELF } AirWho;
typedef struct {
    const void *of;
    bool ready;
    float (*lets)(const void *of, V3 o, V3 d, float far);
    AirWay (*along)(const void *of, V3 o, V3 d, float far, AirWho who, const float *odds, float pdf, float u);
} SceneAir;

/// What a fire makes of a place on a surface.
typedef struct { V3 color; float rough, metal; V3 glow, n; float dull; } Charred;
typedef struct {
    const void *of;
    bool moves;
    size_t chars;
    uint8_t (*of_tile)(const void *of, uint8_t tile);
    bool (*on)(const void *of, size_t which, V3 at, V3 n, uint8_t stuff, V3 color, float rough, float metal, bool whole, Charred *out);
    /// The light a ray finds on its way, and how much of what is behind gets through. `pin`: the ray from the middle of the lens, or null.
    V3 (*along)(const void *of, V3 o, V3 d, float far, float when, const V3 pin[2], float (*dim)(const void *with, float t), const void *with, float *lets);
    V3 (*share)(const void *of, V3 o, V3 d, float far, const float *odds, float pdf, float (*dim)(const void *with, float t), const void *with);
} SceneGlows;

/// Hair as strands. Where a ray met one: how far off, which, how far along it, how far from its middle to the side, and its way.
typedef struct { float t; uint32_t strand; float along, h; V3 way; float wide; } HairMet;
/// The hair a strip shows where a ray met it.
typedef struct { uint32_t kind; V3 color, glow; } HairShown;
/// A strand where a ray met it; `own` is for whoever made it.
typedef struct { V3 color, glow, facing; _Alignas(16) unsigned char own[224]; } HairStrand;
typedef struct {
    const void *of;
    bool exact;
    bool (*first)(const void *of, V3 o, V3 d, float near, float far, HairMet *out);
    /// `on`: it is painted on a strip; or null.
    void (*met)(const void *of, const HairMet *m, const HairShown *on, V3 at, V3 d, HairStrand *out);
    float (*many)(const void *of, V3 o, V3 d, float far, float luck, float own);
    V3 (*shade)(const void *of, V3 o, V3 d, float far);
    V3 (*answer)(const void *of, const HairStrand *s, V3 way, float n, float u);
    void (*bounce)(const void *of, const HairStrand *s, float pick, V3 u, V3 *way, V3 *keep);
    V3 (*leaves)(const void *of, const HairStrand *s);
} SceneHair;

/// The air of a wide view, and the sky as the eye has it.
typedef struct { const void *of; float (*along)(const void *of, V3 o, V3 d, float far, V3 *light); } SceneWide;
typedef struct { const void *of; bool (*see)(const void *of, V3 d, V3 *out); } ScenePlate;
typedef struct { uint64_t key; V3 light; } PoolPatch;
LIST(PoolPatch, PoolPatches);
/// Light kept and shared between pixels (render/pool.h): a table with room, each patch where its key sends it or just after.
typedef struct { V3 mid; float reach; size_t mask; PoolPatches table; size_t patches; } LightPool;


/// What is worked out once for all pictures: what a white surface gives back, and how bright each step of a picture is.
typedef struct { Shine shine; Linear linear; } SceneTables;
void scene_tables(SceneTables *out);

LIST(const char *, Notes);
/// `nooks`: the corners of its triangles; of one that goes about, half way through the time the picture takes. `whose`: which of the things each
/// material is of. `asks`: some surface has holes, or glass, or is not for the camera: rays have to ask. `pixel`: how wide a pixel is at
/// the eye, and how much wider a metre on, in metres; 0 is not known.
typedef struct {
    const SceneTables *tables;
    Wide tree;
    SceneGoes goes;
    Crowd crowd;
    Nooks nooks;
    V2s seconds;               // of each corner its place on the mesh's second set of UVs, up to the last mesh that has one
    Faces faces;
    Materials mats;
    Ids whose;
    Lights lights;
    Catch catch_;
    uint8_t bands;            // in how many steps light falls on what is there; 0: as it falls
    bool asks;
    Notes notes;
    const LightPool *pool;     // or null; it is kept in the scene's memory
    const SceneAir *air;
    const ScenePlate *plate;
    const SceneWide *wide;
    const SceneHair *hair;
    const SceneGlows *glows;
    float pixel[2];
    uint64_t id;               // of its own among all that this process ever had
} RenderScene;
static inline const Nook *scene_nook(const RenderScene *s, const Face *f, int c) { return &AT(s->nooks, SPOT(f->nook, c)); }

LIST(Things, Moments);
/// The same things at each of an odd number of moments, evenly through the time the picture takes; between two of them all goes
/// straight. A point that never gets `least` metres from its middle place stands still.
RenderScene scene_new(Mem *m, const SceneTables *tables, Moments moments, float least, Lamps list, const World *world, Catch catch_, unsigned threads);
/// Told of each mesh as soon as the scene has all it wants of it, for whoever would let it go then: of a scene that stands still, and once for each;
/// and of none (NULL) when all are taken in, before the trees are made.
typedef struct { void (*over)(void *of, const Mesh *mesh); void *of; } SceneOver;
RenderScene scene_over(Mem *m, const SceneTables *tables, Moments moments, float least, Lamps list, const World *world, Catch catch_, unsigned threads, SceneOver over);
/// What flames drawn as things cast: no more than `room` lights.
Lamps scene_cast(Mem *m, const SceneTables *tables, Things things, size_t room);
static inline bool scene_moves(const RenderScene *s) { return s->goes.is || (s->glows && s->glows->moves); }
Tri3 scene_corners(const RenderScene *s, uint32_t tri, float when);
Tri3 scene_corners_of(const RenderScene *s, const CrowdMet *m, float when);
Tri3 scene_ways_of(const RenderScene *s, const CrowdMet *m, float when);
/// What the colours there are times, for a copy that has a tint of its own.
bool scene_tint(const RenderScene *s, const CrowdMet *m, V3 *out);
/// How large a triangle was in the middle over how large it is then; false where it does not go about.
bool scene_shrunk(const RenderScene *s, uint32_t tri, const Tri3 *now, float *out);
bool scene_first(const RenderScene *s, V3 o, V3 d, float far, float when, OnSees sees, void *of, CrowdMet *out);
/// What lies round a place, for many short rays there, and the same of one of them; nothing, and as `scene_first` has it, where more is about than one tree or too much lies there.
void scene_cove(const RenderScene *s, V3 mid, float reach, Cove *out);
bool scene_first_in(const RenderScene *s, const Cove *nook, V3 o, V3 d, float far, float when, OnSees sees, void *of, CrowdMet *out);
bool scene_passes(const RenderScene *s, V3 o, V3 d, float far, float when, OnSees lets, void *of);
/// Whether nothing at all is on the way.
bool scene_clear(const RenderScene *s, V3 o, V3 d, float far, float when);
uint32_t scene_packed(V3 n);
V3 scene_unpacked(uint32_t p);
/// All triangles of a thing, `own` of which are of a material: whether that closes round an inside.
bool scene_closes(Mem *m, const Tri3 *tris, const bool *own, size_t n, float reach, unsigned threads);
#define NOT_ALIKE(a) ((a).c[0] != 0.f || (a).c[1] != 0.f || (a).c[2] != 0.f)

// ---- trace.c: one path of light, from the eye back to what lit it
/// `depth`: most surfaces a path meets. `clamp`: the most light a path brings by way of another surface. `world`: the world itself is
/// behind the subject, not nothing. `behind`: what is behind clear glass, for its stain to show on. `every`: also what is sure to be empty has all its rays (blank.h),
/// to hold the picture against.
typedef struct { uint32_t depth; bool caustics; float clamp; bool world, every; V3 behind; } Rules;
/// What one path found: src/render/trace.rs, Seen.
typedef struct { V3 light; float clear, subject, shade[2]; V3 color, normal; float dull; V3 hair, glow, air; float veil; uint32_t of; } PathSeen;
/// The glass a path is in, innermost last.
typedef struct { uint32_t mats[4]; uint32_t n; } Inside;
/// A matte place a path came by at second hand: its light is worth keeping for others.
typedef struct { V3 at, n, lift; Inside inside; } Matte;
typedef struct { Matte p[4]; size_t n; } Mattes;

/// `pin`: through a lens, the ray of that place of the picture from the middle of it; or null.
PathSeen trace_path(const RenderScene *s, V3 o, V3 d, const V3 pin[2], const Rules *rules, Sampler *r);
void trace_scout(const RenderScene *s, V3 o, V3 d, const Rules *rules, Sampler *r, Mattes *places);
V3 trace_falls(const RenderScene *s, const Matte *p, const Rules *rules, Sampler *r);
/// What a place in the air sees one way: how far off it is, the light that comes from there, and whether that is the front of it.
float trace_around(const RenderScene *s, V3 p, V3 d, const Odds *odds, const Rules *rules, Sampler *r, V3 *light, bool *front);
/// What of a light gets from `o` along `d`, and whether glass was on the way that a path would not go straight through.
V3 trace_open(const RenderScene *s, V3 o, V3 d, float far, bool caustics, float when, bool *glass);
bool trace_aim(const RenderScene *s, V3 p, const Odds *odds, float pick, V2 u, float when, LampFound *out);
/// The first of the subject's surfaces a camera's ray meets: the way it faces, and how far off; and of all there is, how far off.
bool trace_front(const RenderScene *s, V3 o, V3 d, Sampler *r, V3 *way, float *far);
bool trace_nearest(const RenderScene *s, V3 o, V3 d, Sampler *r, float *far);
