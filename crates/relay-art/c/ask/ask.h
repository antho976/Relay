// What a picture is asked for with: the options of `render(..)` in a recipe and of the `render` call, one object both; and the lamps and
// the world that a light named in it stands for. The C of src/render/ask.rs, and of the reading in mood.rs and sky.rs.
//
//   Ask a;  if (!ask_read(star, json, &a)) .. star_wrong(star)->why
//
// Texts and lists of an ask are the run's, or point into the JSON: both have to live as long as it.
#pragma once
#include "fx/fx.h"
#include "render/opts.h"
#include "render/shoot.h"
#include "render/sky.h"

typedef struct { bool is, on; } MaybeOn;

// ---- the parts of an ask
/// What an ask says of a material, laid over what it is. Texts are NULL where nothing is said.
typedef struct {
    const char *like;
    MaybeV3 color;
    MaybeF rough, metal, coat, coat_rough, glass, ior, depth;
    MaybeOn thin;
    MaybeV3 emit;
    MaybeF power, soft, sheer, sheen, shine, alpha;      // sheer: how much is seen through it: cloth
    MaybeV3 wear, dirt;
    const char *maps[4];       // pictures of the worktree: colour, normal, roughness-and-metal, light
    const char *tile;          // a picture of the recipe's own that repeats
    MaybeF uvscale;            // how often a metre
} MatAsk;
typedef struct { const char *name; MatAsk mat; } NamedMat;
LIST(NamedMat, NamedMats);

typedef struct { bool is; Notes names; } Without;
typedef struct {
    const char *of;            // an asset or a figure of the recipe, or a file
    V3 at, rot;
    float scale;
    const char *clip;
    float time;
    NamedMats mats;
    bool seen, rest;           // rest: put down where it is, on the side it lies still on
    MaybeOn cards;             // its hair as a game has it, strips with pictures on them, or never so
    const char *figure;
    V3 speed, spin;            // metres a second, and degrees a second about its own X, Y and Z
    bool scene;                // what `scene()` has round it in its clip is drawn too
    Without without;           // what a figure wears and is left off, by its names; said, with none in it too, its skin is whole under all of it
} ThingAsk;
LIST(ThingAsk, ThingAsks);
ThingAsk ask_plain(const char *of);          // it alone, as it is

typedef enum { ASK_AREA, ASK_BALL, ASK_SPOT, ASK_SUN } LightAskKind;
/// `at` is the way of a sun. `to`: the middle of the picture where it is not said.
typedef struct { LightAskKind kind; V3 at; MaybeV3 to; float size[2]; bool round; float r, angle, soft; Gobo gobo; V3 watts; bool seen; } LightAsk;
LIST(LightAsk, LightAsks);
Light ask_light(const LightAsk *l, V3 mid);
typedef struct { const char *preset; float power, turn; } RigAsk;
/// The lamps and the world of a set, for a subject `r` from its middle to its corners. They stand round the camera, which looks along
/// `-back`: a set lights what is seen, from wherever.
void ask_lights(Mem *m, const RigAsk *rig, V3 mid, float r, V3 back, Lamps *lamps, World *world);

typedef enum { ENV_EVEN, ENV_SKY, ENV_FILE } EnvKind;
/// A colour; a sky (`turn`, `power`) with windows of light in it; or a photograph of all that is round a place.
typedef struct { EnvKind kind; V3 even; Sky sky; const char *path; float turn, power; } EnvAsk;
World ask_world(Mem *m, const EnvAsk *e);     // not of ENV_FILE

typedef enum { FLOOR_NONE, FLOOR_SHADOW, FLOOR_SOLID } FloorKind;
/// `dark`: how dark its shadows are; `curve`: it curves up behind as a studio's paper does.
typedef struct { FloorKind kind; float dark; MatAsk mat; bool curve; } FloorAsk;
typedef enum { BACK_CLEAR, BACK_COLOR, BACK_WORLD } BackKind;
typedef struct { const char *name; View view; bool on_said; MoodSpot on; MaybeF near; bool named[2]; MoodSpot to[2]; } EyeAsk;     // `named`: `to` and `focus` are names
LIST(EyeAsk, EyeAsks);

typedef enum { TIMES_EVEN, TIMES_MOMENTS, TIMES_THESE } TimesKind;
typedef struct { Floats turns; uint32_t frames; TimesKind times; Floats these; const char *clip; uint32_t cols, gap; } SheetAsk;      // cols: 0 when not said
typedef struct { MaybeF seconds; float fps; MaybeF turn; const char *clip; bool webm; } VideoAsk;
LIST(SmokeAsk, SmokeAsks);
LIST(MotesAsk, MotesAsks);
/// What makes a picture of a thing a picture of a place.
typedef struct {
    bool has_haze, has_fog, has_halo, has_rays, has_behind, has_grade;
    HazeAsk haze, fog;
    SmokeAsks smoke;
    MotesAsks motes;
    HaloAsk halo;
    RaysAsk rays;
    Behind behind;
    float vignette;
    Grade grade;
} Mood;
typedef struct { V3 at; float r, much; } SprayAsk;
LIST(SprayAsk, SprayAsks);
typedef enum { RELIEF_NONE, RELIEF_GODOT, RELIEF_UNREAL } ReliefAsk;

typedef struct {
    ThingAsks of;
    NamedMats mats;
    RigAsk light;
    LightAsks lights;
    bool has_env, has_sky;
    EnvAsk env;
    SkyAsk sky;                // with weather, in place of all three
    SprayAsks spray;           // spray and mist that hang in the place looked at: where, how far round, how much
    EyeAsk camera;
    EyeAsks cameras;           // several of one scene, each with its name: a picture of each
    uint32_t size[2];
    float whole[2], part[4];   // the picture that is asked for a part of, in pixels, and where the part is in it
    const char *beside;
    Ids sizes;
    FloorAsk floor;
    MaybeF floor_z;
    BackKind back;
    V3 back_color;
    float exposure, meter;
    Tone tone;
    bool own_tone;             // no tone was said
    float bloom;
    uint32_t samples;
    float noise;
    MaybeF seconds;
    uint32_t seed;
    bool denoise, caustics;
    uint32_t depth;
    bool exact, gpu, glow;
    ReliefAsk relief;
    bool deep, has_sheet, has_video;
    SheetAsk sheet;
    VideoAsk video;
    const char *out;
    Mood mood;
    FxSaids effects;
    bool draft;
    MaybeF cut;                // a height above which nothing is there: a house looked into from above
    V3 cut_color;
    float shutter;
} Ask;
/// False: what is wrong was told to `s`.
bool ask_read(Star *s, const Json *v, Ask *out);
static inline bool ask_whole(const Ask *a) { return a->part[0] == 0.f && a->part[1] == 0.f && a->part[2] == 1.f && a->part[3] == 1.f; }
bool ask_film(const char *out);              // whether a name ends as a film's does
bool ask_view(Star *s, const Json *v, Text what, EyeAsk *out);
MatAsk ask_mat(Star *s, const Json *v, Text what);
/// `background`, when it is one that is drawn; false: it is none, or what is wrong was told.
bool ask_behind(Star *s, const Json *v, Behind *out);
bool ask_sky(Star *s, const Json *v, SkyAsk *out);
extern const char *const ask_moods[], *const ask_skies[], *const ask_airs[], *const ask_presets[];
enum { ASK_MOODS = 6, ASK_SKIES = 10, ASK_AIRS = 5, ASK_PRESETS = 13 };
