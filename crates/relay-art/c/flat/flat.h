// Flat outlines joined, grown, made simpler, cut and taken apart, and a body cut by level planes: the `Flatwork` that model/model.h asks for.
// The C of the crates manifold-rust 0.19.10 (`CrossSection`, Apache 2.0) and clipper2-rust 2.0.4 (Boost licence 1.0), as far as these six
// reach them, in the crates' own steps: they are not everywhere what the C++ libraries of those names do.
//
// Outlines are loops of points; what is on the left of a loop is inside, so holes go the other way round. Points are rounded to a grid:
// 2^-27 for clean, plain, less, apart and slices, 1e-8 for grown. Loops may be anything: crossing themselves, laid on each other, of one
// point or none. A point that is no number is 0 on that side; with one so far off that the grid ends (2^61 steps: some 1.7e10) or endless,
// all of that list of loops counts as none. grown() by exactly 0 gives what it was given.
//
// Nothing is lost by telling an outline as its loops alone: the crate's own holds no more than these numbers once it was read (its waiting
// turn or move is used up by then), and every call reads it anew from them.
//
// Not the Rust, on purpose: where the crate would stop at a place that is not there, the answer is no outline.
#pragma once
#include "model/model.h"

/// No state is kept in it: one may serve any number of calls at once. `threads`: for what a body is made of before it is sliced.
Flatwork flat_work(unsigned threads);
