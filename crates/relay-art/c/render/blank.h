// Where in a picture there is nothing: the parts of it no ray of the eye can meet a triangle in, found once from the trees and not by every ray anew. An axe
// covers a twentieth of its picture, and every other pixel had its rays all the same.
#pragma once
#include "render/eye.h"
#include "render/scene.h"

/// `of`: of each square of BLANK_SIDE pixels whether nothing is there. None at all where that cannot be told, or where what a ray brings hangs on its way all the same: a
/// sky, a floor that takes shadows, air, hair, a lamp the eye sees, a lens, anything that goes about.
enum { BLANK_SIDE = 4 };
typedef struct { size_t wide, high; Flags of; } Blank;
Blank blank_new(Mem *m, const RenderScene *s, const Eye *eye, const uint32_t size[2], const Rules *rules);
static inline bool blank_at(const Blank *b, size_t x, size_t y) { return b->of.n && AT(b->of, y / BLANK_SIDE * b->wide + x / BLANK_SIDE); }
