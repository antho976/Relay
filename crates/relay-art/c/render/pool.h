// Light kept and shared between pixels: how much falls on each small patch of what is matte. The C of src/render/pool.rs.
#pragma once
#include "render/shoot.h"

/// How wide a patch at `p` is: wider far from the subject, where paper goes on for ever.
float pool_wide(const LightPool *a, V3 p);
/// The light that falls on what is matte at `p`, as bright as a white thing there looks.
bool pool_at(const LightPool *a, V3 p, V3 n, const V3 across[2], V2 u, V3 *out);
/// Fills the scene's pool with what the eye's paths come by; `mid` and `reach` are the subject's.
void pool_fill(Mem *m, RenderScene *s, const Eye *eye, const Shot *shot, V3 mid, float reach, unsigned threads);
