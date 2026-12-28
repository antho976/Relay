// Between the files of c/shown. No word of c/rig: a pose goes by as a pointer.
#pragma once
#include "shown/shown.h"

/// What a DrawModel's `of` is. `clips`: its poses are its figure's.
typedef struct { const struct Figure *f; unsigned threads; } ShownBody;
/// body.c: whose it is, or NULL where it is a thing that ask/thing.c read, whose `of` is another.
const ShownBody *shown_of(const DrawModel *a);
/// filed.c: `f` painted with `maps`, as it is once it was written and read. NULL: why not.
const struct Figure *shown_filed(Mem *m, const struct Figure *f, const struct Figure **bare, const FigMaps *maps, const char *name, unsigned threads, const char **why);
/// comb.c: a figure read back (or as it is) with no hair; and the same without strips, with the hair of `made`. NULL: it has none.
const struct Figure *shown_plain(Mem *m, const struct Figure *f);
const struct Figure *shown_combed(Mem *m, const struct Figure *made);
size_t shown_grooms(const struct Figure *f);
DrawGroom shown_groom(const void *of, size_t i);
V3s shown_guides(const void *of, Mem *m, DrawPose at, size_t i);
void shown_strands(const void *of, Mem *m, DrawPose at, size_t i, size_t fewer, Tress *out);
/// body.c: how each point goes by its bones in a pose, empty where it stands, and how much of each face shape it has.
void shown_moves(Mem *m, const ShownBody *b, DrawPose at, Xfs *moves, Floats *amounts);
