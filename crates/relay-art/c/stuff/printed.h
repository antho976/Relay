// What is printed or written on a label: read by where a place is on its paper, which its points' own UVs say (solid.label).
#pragma once
#include "stuff/asks.h"

/// Where each point of a body is on its paper. A point where two sides of a box meet is in two places of it: `edge` has the faces round such a one,
/// from `first` of it on, and their three points and places.
typedef struct { uint32_t v[3]; V2 at[3]; } PaperFace;
LIST(PaperFace, PaperFaces);
typedef struct { V2s uv; Ids first; PaperFaces edge; } Paper;
/// Finds that, where any coat has a print, and draws them all before the first pixel.
void printed_ready(const Painting *p, Paper *paper);
/// `paper` NULL: there is none, and all has the print's mean.
void printed_run(const Paper *paper, const PrintAsk *a, Batch *b, Floats out);
void printed_color(const Paper *paper, const PrintAsk *a, Batch *b, V3s out);
