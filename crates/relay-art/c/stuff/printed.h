// What is printed or written on a label: read by where a place is on its paper, which its points' own UVs say (solid.label).
#pragma once
#include "stuff/asks.h"

/// Finds where each point of the body is on its paper, where any coat has a print, and draws them all before the first pixel.
void printed_ready(const Painting *p, V2s *uv);
/// `uv` NULL: there is no paper, and all has the print's mean.
void printed_run(const V2s *uv, const PrintAsk *a, Batch *b, Floats out);
void printed_color(const V2s *uv, const PrintAsk *a, Batch *b, V3s out);
