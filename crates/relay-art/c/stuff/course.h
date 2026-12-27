// src/tex/courses.rs in C: how a mason would lay a part: rows level all round it, and along each row metres that meet again.
#pragma once
#include "mesh/mesh.h"

enum { COURSE_STEPS = 256 };       // how finely the side of a round part is followed
typedef struct {
    bool round;                    // about an upright axis; if not, a box
    float ways[2][2], from[2], all[2];                        // a box's two level ways, where it begins and how long it is along each
    float at[2], low, step, widest;                           // a round one's middle, foot, and how far apart the heights below are
    const float *up, *wide;                                   // how far up the side every height is, and how wide it is there
} Course;
LIST(Course, Courses);
/// Every part's own, there being `count` of them.
Courses courses_of(Mem *m, const Mesh *mesh, size_t count);
/// Metres along a row and up the rows, for bricks `length` by `high`; the first stretched a little so that a whole number go round, or half
/// ones between two corners.
V2 course_at(const Course *c, V3 p, V3 n, float length, float high);
