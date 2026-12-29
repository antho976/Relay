// A recorded face: what an iPhone's Live Link Face writes for Unreal (one line a picture, one column a shape), or any table with the same names.
#pragma once
#include "talk/talk.h"
#include "human/spoken.h"

typedef struct { double t; float by[SPEAK_SHAPES], head[3]; } TakeLine;      // head: about up, its side axis and ahead, in degrees as ARKit has them
LIST(TakeLine, TakeLines);
typedef struct { TakeLines lines; uint64_t is; double fps; bool turns; } Take;   // is: a bit for each shape it has a column for; turns: it has the head's
/// Reads one; `fps`: 0 for what the file says, or 60. Refuses what holds no shape, or no line.
bool take_read(Mem *m, const uint8_t *p, size_t n, double fps, Take *out, const char **why);
/// Plays it on a face: on one of the 52 as it is, on one of the nine old shapes as near as they come, its head as far as `a->head` says.
bool take_play(Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const Take *take, const char **why);
bool talk_took(Mem *m, const Figure *f, Clip *c, const RFaceAct *a, const Take *take, const char **why);     // face.c: the same on shapes of the clip's own
