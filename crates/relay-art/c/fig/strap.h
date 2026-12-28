// What a strap along a cloth asks of c/forge, in words that go with both.
#pragma once
#include "mesh/mesh.h"
typedef struct { V3s line, up; float buckle; bool closed; } FigStrap;
/// Its `part`: 0 the hide, 1 its metal, 2 its thread; no points where there is none.
Mesh fig_strapped(Mem *m, const FigStrap *lines, size_t many, float wide, float thick, bool buckled, bool sewn, unsigned part, unsigned threads);
