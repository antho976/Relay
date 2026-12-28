// The air of a wide view: what is far off fades into the sky behind it, and mist lies in the low places with its billows, its shadows and
// the sun in it. It has no end and one sun, so it is worked out once, on a net of the eye's own whose depths lie farther apart the
// farther off they are, and is then only read. The C of src/render/far.rs.
#pragma once
#include "fluid/four.h"
#include "gpu/gpu.h"
#include "render/scene.h"
#include "render/sky.h"

/// Spray and mist that hang at a place: where, how far round, how much.
typedef struct { V3 at; float r, much; } Spray;
LIST(Spray, Sprays);
/// From the eye to each depth: the light sent on to it, and how much of what is there gets through. `all`: of all the air; `mist`: of the
/// mist alone, for what is seen past the end of everything is the sky, which has the air before it already.
typedef struct { Eye eye; size_t n[3]; float near, far, grows; Cell4s all, mist; } FarAir;
/// `low`: the lowest ground there is; `span`: how far off the first and the last thing is; `fine`: how fine the net is, times the usual.
void far_new(Mem *m, const RenderScene *s, const Weather *w, const AirAsk *ask, const Eye *eye, const uint32_t size[2], float low, const float span[2], float fine, const Spray *spray, size_t sprays, unsigned threads, FarAir *out);
/// The same, for the graphics card to work out: what `far_new` is given but the scene, as it is told of it (gpu/gpu.h).
GpuFar *far_told(Mem *m, const Weather *w, const AirAsk *ask, const Eye *eye, const uint32_t size[2], float low, const float span[2], float fine, const Spray *spray, size_t sprays, unsigned threads);
/// Along the eye's ray to what it met `far` on (or to the end of all things): how much gets through, and the light the air adds. As
/// SceneWide wants it.
float far_along(const void *of, V3 o, V3 d, float far, V3 *light);
