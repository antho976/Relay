// Poles, ropes, branches: what is thin that a cloth is hung over. By the nearest way out cloth that lies a little past the middle of one goes out at its far side, and the next
// point at the near one: then the pole goes through it and it is torn there. So each of them is known by itself, cloth begins all on one side of it, and no side of its faces ever
// goes through the cloth after that (cloth.h, `post`).
#pragma once
#include "drape/in.h"

/// One of them: of which body, its own faces, how thick and how long, which way from end to end. `through`: it goes through the cloth as that lies now. `with`: the first of those it
/// lies against, one against the next: no cloth goes over one and under another of them. `side`: on which side of the cloth they are, for good once it is known: 1 behind its faces, 2 before, 3 past its edge; the second of cloth that
/// faces against `ref` there, as the other layer of one laid double does.
typedef struct { size_t body; D3s at; Tris tris; Edges sides; ClothWall *wall; D3 lo, hi, mid, along; double thick, long_; bool through; uint32_t with; uint8_t side[2]; D3 ref; } DrapePost;
LIST(DrapePost, DrapePosts);
/// Those of a closed body that are in reach of the box `lo`, `hi`, and what is left of it: all of it where there are none, or where there are too many.
void drape_posts(Mem *m, const Mesh *body, size_t which, D3 lo, D3 hi, unsigned threads, DrapePosts *to, Mesh *rest);
/// Which of them lie against each other, nearer than `near`.
void drape_posts_met(DrapePosts posts, double near);
/// Walls of them, no two that go into each other in one: what is inside two would be told the way out into the other.
void drape_post_walls(Mem *m, DrapePosts posts, unsigned threads, ClothWall *walls[4], size_t *many);
/// "mesh 1, the piece of it 1.9 m long and 40 mm thick about (x, y, z)".
const char *drape_post_said(Mem *m, const DrapePost *p, const char *body);

/// What else it may not be moved into.
/// `laid`: the cloth is as it was given, so a post at its edge may be passed there; once it fell it stays where it is.
typedef struct { ClothWalls rest; bool floored, laid; double floor, gap; unsigned threads; } DrapeRoom;
/// What was done: how many points were moved, the one that lay deepest in what, how far it went; and the post, if any, that has no side near enough to go to.
typedef struct { size_t points; uint32_t point, stuck_at; double far, stuck_far; size_t post, stuck; D3 where, stuck_where; } DrapeCleared;
/// The sheet moved off every post that goes through it, all of it to one side of each: to that on which it lies already for the most part. What is round it goes along. No further than
/// `most_`. `held`: those stay, but for the ones whose own triangles a post goes through, which go where the cloth there goes if `pins` says so. Sets `through` of each post.
DrapeCleared drape_cleared(D3s at, Tris tris, Flags held, bool pins, DrapePosts posts, const DrapeRoom *room, double most_);
/// Whether one goes through the cloth, and where that is: the point of it nearest to there.
bool drape_through(D3s at, Tris tris, const DrapePost *p, unsigned threads, uint32_t *point, D3 *where);
/// A place to tie cloth to that comes `from` there: `to`, or where it lies within a post the side of it that is turned that way. Whether it was within one, and which.
bool drape_tied(DrapePosts posts, double gap, D3 from, D3 *to, size_t *post);
