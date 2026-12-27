// What hangs in the air of a picture: haze all round the subject, and smoke, dust or fire in a place. The C of src/render/volume.rs.
//
// Light is thrown about in it once and many times over. How much comes to each place from the lamps, shadows and all, is found before the
// picture is drawn (`volume_light`, volume_light.c): as it goes on towards the eye on a fine net of the picture's own and on each cloud's
// places, and what comes from everything else (the room, and the smoke's own light thrown on and on) on coarse ones, round after round until
// it settles. A ray of the eye then only reads along its way, so smoke costs a picture no noise at all and little time.
//
//   Air *a = volume_air(&mem, haze, puffs, n, fine, threads);
//   volume_lamps(a, &lights, most);                           what burns is a light too: before the scene is made of them
//   scene.air = volume_told(a);
//   volume_light(a, &scene, &eye, size, &rules, seed, threads);
#pragma once
#include "fluid/fluid.h"
#include "render/flame.h"
#include "render/mood.h"
#include "render/scene.h"

typedef struct Air Air;
/// `haze`: null for none. `fine`: how fine it is worked out, 1 as a picture wants it, less for a quick look. The puffs' clouds and the haze's
/// layers are not copied. All of it lives in `mem`.
Air *volume_air(Mem *mem, const Haze *haze, const Puff *puffs, size_t n, float fine, unsigned threads);
bool volume_empty(const Air *a);
size_t volume_bytes(const Air *a);
/// Fire lights what is round it: put among the lights, as long as there are fewer than `most`, for paths to aim at.
void volume_lamps(Air *a, Lamps *lights, size_t most);
/// Works out the light in the air, once for the whole picture. `s` has this air as its own.
void volume_light(Air *a, const RenderScene *s, const Eye *eye, const uint32_t size[2], const Rules *rules, uint32_t seed);
/// For a scene to be handed: the same one before and after there is light in it.
const SceneAir *volume_told(const Air *a);
/// How much of a lamp's light gets from one end to the other.
float volume_lets(const Air *a, V3 o, V3 d, float far);
/// Along a ray: what gets through, and the light the air sends along it. `u` shifts where it looks.
AirWay volume_along(const Air *a, V3 o, V3 d, float far, AirWho who, const float *odds, float pdf, float u);
/// The light of all lamps that gets to `p` in the air, as much of it as goes on toward `to`, `g` of it ahead: of a scene (`RenderScene`), as
/// `mood_mote` wants it.
V3 volume_float(const void *scene, V3 p, V3 to, float g, uint32_t seed, uint32_t many);
