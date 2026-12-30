// meshoptimizer's simplifier (meshoptimizer/, as it is) taken in with names of its own, so it may stand beside another copy of it in
// one program, and asking for memory with malloc: it needs nothing of C++'s library and throws nothing. No memory ends the program.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MESHOPTIMIZER_NO_WRAPPERS
#define MESHOPTIMIZER_ALLOC_EXPORT                 // so that `storage` is ours, below
#define MESHOPTIMIZER_API
#define meshopt art_meshopt
#define meshopt_Allocator art_meshopt_Allocator
#define meshopt_simplify art_meshopt_simplify
#define meshopt_simplifyEdge art_meshopt_simplifyEdge
#define meshopt_simplifyWithAttributes art_meshopt_simplifyWithAttributes
#define meshopt_simplifyWithUpdate art_meshopt_simplifyWithUpdate
#define meshopt_simplifySloppy art_meshopt_simplifySloppy
#define meshopt_simplifyPrune art_meshopt_simplifyPrune
#define meshopt_simplifyPoints art_meshopt_simplifyPoints
#define meshopt_simplifyScale art_meshopt_simplifyScale
#ifndef NDEBUG
#define NDEBUG
#endif
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wextra"
#include "other/meshoptimizer/simplifier.cpp"
#pragma GCC diagnostic pop

#include "other/meshopt.h"

static void *some(size_t bytes) {
    void *p = malloc(bytes ? bytes : 1);
    if (!p) { fprintf(stderr, "no memory left (%zu bytes wanted to thin a mesh)\n", bytes); abort(); }
    return p;
}
art_meshopt_Allocator::Storage &art_meshopt_Allocator::storage() {
    static Storage s = {some, free};
    return s;
}

size_t meshopt_thin(uint32_t *to, const Thin *t) {
    // A place that is no number is like no other, not even itself: the search for places alike would look at every pair of them, for hours. There is
    // nothing to be measured on such a mesh either, so it is left as it is.
    for (size_t i = 0; i < t->points * 3; i++) if (!(t->at[i] - t->at[i] == 0.f)) { memcpy(to, t->index, t->corners * sizeof *to); return t->corners; }
    return art_meshopt_simplifyWithAttributes(to, t->index, t->corners, t->at, t->points, 3 * sizeof(float), t->wears, t->each * sizeof(float), t->weights, t->each, t->held, t->aim, t->error, t->options, NULL);
}
