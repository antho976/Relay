// What makes a picture of a thing a picture of a place: haze and smoke, embers, a halo, what is far behind, and the last touch of
// colour. Here is what is asked for, as it is once read; the C of src/render/mood.rs, but for the reading of it, which is `ask`'s.
//
// Handed in: the light that floats in the air (`MoodFloat`), which is volume.rs's; and to the motes, what each of them hangs in.
#pragma once
#include "effect/effect.h"
#include "mesh/mesh.h"
#include "render/shoot.h"

/// A place: three numbers, or the name of a thing, a material or a bone in the picture and how far off it.
typedef struct { const char *of; V3 at; } MoodSpot;

typedef struct {
    float much;
    V3 color;
    MaybeV3 far;               // its colour far behind the subject, when that is another
    float ahead;
    MaybeF low;                // how high it lies, in metres; everywhere when none
    float uneven;
    MaybeF billows, reach;
} HazeAsk;

typedef struct {
    MoodSpot from;
    const char *kind;
    MaybeF size;
    float much;
    MaybeV3 color;
    bool burns;                // whether `fire` is said: hot, cool
    V3 fire[2];
    float glow, wind[2];
    MaybeF time;
    uint32_t seed;
    bool solid;                // it goes round what stands in its way
    MaybeF round;              // seconds after which it begins again, of one that goes off once
    float pace, comes;         // how fast its time goes, times the usual; how high up it comes in, a share of its height
} SmokeAsk;

typedef struct { V3 foot; float tall; } MoodFire;
LIST(MoodFire, MoodFires);
typedef struct { const char *kind; uint32_t many; float size; MaybeV3 color; float glow, blur; uint32_t seed; MoodFires fires; } MotesAsk;      // fires: where embers rise from
typedef struct { bool placed; MoodSpot at; MaybeF r; float width; V3 color; float power; const char *style; } HaloAsk;                             // placed: `at` is said
typedef struct { MaybeV3 from, to; float angle; Gobo gobo; V3 color; float power; } RaysAsk;
typedef struct { const char *mood; V3 color, dark; float power; bool placed; float at[2]; uint32_t seed; } Behind;
typedef struct { float warm, contrast, colour; V3 shadows, lights; float local; } Grade;
#define GRADE_OPEN ((Grade){.14f, -.36f, 1.14f, {{1.f, 1.f, 1.f}}, {{1.f, 1.f, 1.f}}, .42f})

// ---- the air, as volume.rs takes it
/// How much of the light a metre of it stops at its thickest, what it leaves of the light it throws on, and the same of what is far off.
/// `lies`: it lies low, from height low[0] half as thick each low[1] metres up. How uneven it is, and how wide its billows are.
typedef struct { float thick; V3 color; MaybeV3 far; bool lies; float low[2], uneven, billows; uint32_t seed; } HazeLayer;
LIST(HazeLayer, HazeLayers);
/// It begins to turn to its colour far off at `sharp`, that way, and `turned` metres on it has.
typedef struct { V3 mid; float reach, ahead; HazeLayers layers; V3 sharp, turns; float turned; } Haze;
/// Smoke where its source is, and how high it goes in metres; what burns: its middle, its edge, and how bright it is.
typedef struct { const Cloud *cloud; V3 at; float size, thick; V3 color; float ahead; V3 fire[2]; float glow; } Puff;

/// The haze and the fog (either may be null) of a picture whose subject reaches `r` about `mid` and stands at `ground`. false: none.
bool mood_thin(Mem *m, const HazeAsk *haze, const HazeAsk *fog, V3 mid, float r, float ground, const Eye *eye, Haze *out);
/// A smoke's kind is one of plume_kinds, or "blast": false where it is neither.
bool mood_plume(const SmokeAsk *s, float fine, Plume *out);
bool mood_step(const SmokeAsk *s, float on, size_t *out);      // the step of the air this is at, `on` seconds into the picture's clip
int32_t mood_lap(const SmokeAsk *s, float on);                 // which time round it is in: each is a smoke of its own
float mood_high(const SmokeAsk *s, float r);
Puff mood_puff(const SmokeAsk *s, const Cloud *cloud, V3 at, float r);
Light mood_rays(const RaysAsk *a, V3 mid, float r, V3 back);
/// A thin ring of light about `at`, facing -Y.
Mesh mood_halo(Mem *m, const HaloAsk *h, V3 at, float r, Material *mat);
/// Laid under all that is clear. `on` is where the subject's head is in the picture, 0 to 1 across and down; `part` of a picture of `whole`
/// pixels is what is drawn.
void mood_under(const Behind *b, Film *f, const float on[2], const float whole[2], const float part[4], unsigned threads);

/// A mote as it is asked about: where it is and how far off, from where and which way it is looked for, the way on to the eye, which one of
/// them it is, and whether light falls on it. And one that the eye sees.
typedef struct { V3 at; float far; V3 from, way, to; uint32_t which, seed; bool lit; } Hangs;
LIST(Hangs, Hangings);
typedef struct { float lets; V3 light; } Mote;
/// The light of all lamps that gets to `p` in the air, as much of it as goes on toward `to`, `g` of it ahead.
typedef V3 (*MoodFloat)(const void *of, V3 p, V3 to, float g, uint32_t seed, uint32_t many);
bool mood_mote(const RenderScene *s, const Hangs *h, MoodFloat floats, const void *of, Mote *out);
/// What mood_over will ask, one after another.
Hangings mood_asks(Mem *m, const MotesAsk *a, const size_t size[2], const Eye *eye, const float part[4], float r, float t, float open);
typedef bool (*MoodSees)(const void *of, const Hangs *h, Mote *out);
/// Drawn over the finished light: each where it is in the air, hidden by what is before it, soft where the lens would have it so. `t` is
/// seconds into the clip; `eye` sees all of the picture, `part` of which is drawn; `open` is how many seconds the lens is.
void mood_over(const MotesAsk *a, Film *f, MoodSees sees, const void *of, const Eye *eye, const float part[4], float r, float t, float open, unsigned threads);
/// Colour turned and the corners darkened, on the picture as a screen shows it. `g` may be null.
void mood_finish(Print *p, const Grade *g, float vignette, const float whole[2], const float part[4], unsigned threads);
