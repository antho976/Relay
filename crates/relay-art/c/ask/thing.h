// A thing out of its .glb as a picture has it. The C of src/rig/glb.rs `read` for what does not move by itself, and of `named_as` of
// src/render/calls.rs.
#pragma once
#include "ask/draw.h"

/// `file` has to live as long as `out`: the pictures of `look` lie in it. False: why it cannot be read. For
/// the file of an asset that c/make made: one with bones, clips or shapes is a body, which shown_file (c/shown) reads, and is refused here.
bool viewed_read(Mem *m, const void *file, size_t n, const char *name, DrawModel *out, Look *look, Notes *notes, const char **why);
/// The same on so many threads.
bool viewed_read_by(Mem *m, const void *file, size_t n, const char *name, unsigned threads, DrawModel *out, Look *look, Notes *notes, const char **why);
/// Gives a painted asset's faces the names of what the recipe made them of, found by where they are in `own`: `of` has a face's number in `names`.
void viewed_named(Mem *m, DrawModel *a, const Mesh *own, Ids of, DrawNames names);
/// Its triangles are gone, by whoever held the memory they lay in.
void viewed_bare(DrawModel *a);
