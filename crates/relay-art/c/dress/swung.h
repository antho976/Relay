// What a figure keeps of what swung on it, as rig.h carries it: bones in a row, and what came of each thing. Of src/rig/swing.rs.
#pragma once
#include "rig/rig.h"

/// Bones in a row, for an engine's own spring bones: of what they are, the bone they hang on, and how thick what hangs on them is.
struct Chain { const char *of, *parent; float radius; };
/// What came of something that swings (rig/swing.rs Said). `line`: how long it is, and how far it swings in each clip.
struct Swung { const char *of; size_t bones; float off_mm[2]; bool limbs; float on_limbs_mm[2]; float swings_mm, loop_mm; bool lined; float line; Floats in_clips; float ms; };
