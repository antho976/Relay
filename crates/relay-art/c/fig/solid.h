// What fig asks of c/solid and c/model, whose words are the recipe's own too: behind these no file has to know both.
#pragma once
#include "mesh/mesh.h"
enum { FIG_MOST_POSES = 10 };
bool fig_posed(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, Mesh *out, const char **why);      // solid::fewer_posed, seams kept
/// fig_posed and what goes over its number, by kinds of pieces where it took a whole one (solid/sparse.c). `fair`: points are where they were not before.
bool fig_sparser(Mem *m, const Mesh *of, size_t tris, const V3s *poses, size_t n, unsigned threads, bool *fair, Mesh *out, const char **why);
/// What a version of it lost most of, in words, or NULL. `names`: of its stuffs, by the number its faces have.
const char *fig_lost(Mem *m, const Mesh *was, const Mesh *is, const char *const *names, size_t many, size_t lod, unsigned threads);
