// What is told of a file at the first look at it. By itself, for it needs the file's pictures as they are unpacked for the look.
#pragma once
#include "probe/probe.h"
#include "render/material.h"

/// The part of probe_skin that costs little: pictures that are not there or cannot be read, parts without UVs under one, a normal picture that is none or is turned over, and what is all metal because
/// nobody said it is not; of stuffs that are `least_` of the surface and more. `pictures`: of each of the file's, unpacked, or NULL where it cannot be; or NULL for all.
void probe_worn(Mem *m, const ProbeFile *f, const ProbeForm *s, const Picture *const *pictures, double least_, unsigned threads, ProbeFinds *out);

/// The few faults that spoil the picture or that an engine will show, for who looks at it for the first time: `worth` is the share of it that is spoilt. The worst first; mostly none.
/// `pictures` NULL: nobody has unpacked them, and what only they tell is left out.
typedef struct { const char *check, *text; V3 at; bool placed; double worth; } ProbeGreat;     // text: what, by how much, and what mends it; `at`: where, if `placed`
LIST(ProbeGreat, ProbeGreats);
ProbeGreats probe_great(Mem *m, const ProbeFile *f, const Picture *const *pictures, unsigned threads);
