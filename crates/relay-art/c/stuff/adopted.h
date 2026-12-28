// What a paint asks of a model from outside, on the body made of it.
#pragma once
#include "stuff/asks.h"

/// `body`: the mesh the pictures are made from; NULL where there is none, and then all has the file's mean.
void adopted_run(const Mesh *body, const AdoptedAsk *a, Batch *b, const Scene *s, Floats out);
void adopted_color(const Mesh *body, const AdoptedAsk *a, Batch *b, const Scene *s, V3s out);
/// Before the first pixel, by all threads together.
void adopted_ready(const AdoptedAsk *a, unsigned threads);
