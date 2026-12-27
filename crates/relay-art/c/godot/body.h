// What Godot is told of a figure beyond its file: src/godot.rs, `body` and `blend`. By itself, for the words of c/rig do not stand beside godot.h's.
#pragma once
#include "fig/ask.h"
#include "tree/tree.h"

struct Figure;
/// What the script makes on a figure's bones, in Godot's own axes, metres and degrees; `sockets`: which of its bones are there to hang things on.
/// `spaces`: its blend spaces, each a file. `loops`: the clips that go round. `fps`: the most of any clip, 0 where there is none.
typedef struct { Tree *said; FigFiles spaces; FigNotes loops; double fps; } GodotBody;
GodotBody godot_body(Mem *m, const struct Figure *f, const FigNotes *sockets);
