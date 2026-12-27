// What fig asks of c/solid and c/model, whose words are the recipe's own too: behind these no file has to know both.
#pragma once
#include "mesh/mesh.h"
enum { FIG_MOST_POSES = 10 };
bool fig_posed(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, Mesh *out, const char **why);      // solid::fewer_posed, seams kept
