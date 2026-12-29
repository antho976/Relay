// What layers.c and shapes.c share.
#pragma once
#include "over/in.h"
#include "flex/flex.h"

#define FLEX_NEAR 0.05f                                      // what is no further than this at rest may lie on it as it bends
#define FLEX_SWUNG 0.03f                                     // what swings is moved by no more than this, or it would be drawn out from one moment to the next
static const float APART[2] = {0.001f, 0.004f};              // two layers keep so far apart, or as they lay at rest

typedef struct { V3 at, way; uint32_t which; bool is; } Lain;                     // the nearest place on some faces, its way out and which of them
typedef struct { uint32_t v; Ids faces; float gap; } Lid;    // what a point has over it: the faces that may lie on it, and how far off they keep
LIST(Lid, Lids);
typedef struct { uint32_t a, b; float long_; } Side_;
LIST(Side_, Sides);
/// The corner of a thin face across from its longest side, that side, where along it that lies, and how far off.
typedef struct { uint32_t c, a, b; float s, off; } Thin;
LIST(Thin, Thins);
/// A point of a garment's other side: the face of the outer one it goes along with, where on it, and how far off it lies along that one's own
/// way out (`goes`: a button, which goes whole).
typedef struct { uint32_t point; Tri on; V3 part; float off; bool goes; } With;
LIST(With, Withs);
/// A garment, by the points of its outer side.
typedef struct {
    bool swings; Ids low; Flags ends; float free;            // where it hangs free: the faces that may be under it, its own ends, up to what height it does
    Ids points; Tris tris; IdsList round; Sides sides; Thins thin;
    IdsList on; Floats gap;                                  // the faces under each point it may lie on, and how far off it keeps
    Floats held, rest;                                       // how much of each point is held to what is under it (a waistband, a belt, what is belted), and how far off that it lay
    Lids under, tucked;                                      // `tucked`: what is tucked into it, which goes under it wherever it goes, by the points of all its sides
    Floats lid;                                              // how much of each point has something over it that swings: it goes in and not out
    Withs with; Sides seams;                                 // its lining and what is sewn on it, and the sides of those
} Garment;
LIST(Garment, Garments);

static inline V3 facing(Tri3 t) { return unit(side_out(&t)); }
static inline V3 part_of(V3 q, Tri3 t) { V3 p = corner_parts(&t, q); float all = mostf(-0.f + p.c[0] + p.c[1] + p.c[2], 1e-12f); return v3(p.c[0] / all, p.c[1] / all, p.c[2] / all); }
/// The way out at each point of a cloth.
V3s flex_outs(Mem *m, V3s x, Tris tris);
void flex_say_garments(HoardAsk *a, const Garments *all);     // told for a key (dress/hoard.h)
/// The garments that bend with the body, the innermost first: not a shoe.
Garments flex_garments(Mem *m, const Figure *f, float k, unsigned threads);
