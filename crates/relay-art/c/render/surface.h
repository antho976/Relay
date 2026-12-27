// What light does where it meets a surface: a clear coat over metal, plastic, matte or glass, with microfacets (GGX) sampled by what
// is seen of them. Ways are in the surface's own space, z out of it on the side the light left it by. The C of src/render/surface.rs.
#pragma once
#include "render/sample.h"

/// Below this a surface is a mirror (or clear glass), and light leaves it one way only.
#define MIRROR .0009f
enum { SHINE_SIDE = 32 };

/// What a white surface gives back in one bounce, by the angle seen from and the roughness: the share that is so at any angle, and the
/// share only at a glancing one. The Rust has it once for the program; here whoever draws makes it, and hands it in.
typedef struct { V2 t[SHINE_SIDE * SHINE_SIDE]; } Shine;
void surface_shine(Shine *out);
/// What rough glass keeps of the light in one bounce, going in and coming out, for one `ior`.
typedef struct { float ior; V2 t[SHINE_SIDE * SHINE_SIDE]; } GlassTable;
void surface_glass(GlassTable *out, float ior, unsigned threads);

/// A surface at one point: src/render/surface.rs, Surface.
typedef struct {
    V3 color;
    float metal, alpha, shine, coat, coat_alpha, glass, ior;
    bool thin, bare;
    float over;
    V3 sheen;
} Surface;
/// Where light goes on, and what of it. `pdf`: the chance of this way; 0 for a mirror, which has no other.
typedef struct { V3 way, keep; float pdf, alpha; bool glass; } Bounce;

Surface surface_matte(V3 color);
float surface_fresnel(float cos, float ior);
void surface_halves(const Surface *s, const Shine *t, float cos, V3 *matte, float *rest);
/// How a facet of the glass splits light: how much is thrown back.
float surface_split(const Surface *s, float cos);
static inline bool surface_mirror(const Surface *s) { return s->alpha < MIRROR && (s->metal >= 1.f || s->glass >= 1.f) && (s->coat <= 0.f || s->coat_alpha < MIRROR); }
/// What of the light from `l` is sent to `v` (with the slant of `l`), and the chance of a bounce taking `l`. `glass` may be null.
V3 surface_answer(const Surface *s, const Shine *t, V3 v, V3 l, const GlassTable *glass, float *pdf);
bool surface_bounce(const Surface *s, const Shine *t, V3 v, float pick, V2 u, float side, const GlassTable *glass, Bounce *out);

/// Two ways across `n`, all three square to each other.
static inline void frame(V3 n, V3 out[2]) {
    float s = copysignf(1.f, n.c[2]), a = -1.f / (s + n.c[2]), b = n.c[0] * n.c[1] * a;
    out[0] = v3(1.f + s * n.c[0] * n.c[0] * a, s * b, -s * n.c[0]);
    out[1] = v3(b, s + n.c[1] * n.c[1] * a, -n.c[1]);
}
/// A way in a cone round z whose edge is at `cos`.
V3 surface_cone(float cos, V2 u);
