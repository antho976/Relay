// What a paint asks of a model from outside, on the body made of it.
#pragma once
#include "stuff/asks.h"

/// Where a picture of one's own lies on the body, by paint/way.h; one that found no body to lie on is in no list.
typedef struct { RAdoptLaid of; V3 at, ways[3]; } AdoptCard;
LIST(AdoptCard, AdoptCards);
bool adopted_same(const RAdoptLaid *a, const RAdoptLaid *b);
/// `cards`: of those that lie somewhere, all there are. `body`: the mesh the pictures are made from; NULL where there is none, and then all has the file's mean.
void adopted_run(const Mesh *body, const AdoptedAsk *a, Batch *b, const Scene *s, const AdoptCards *cards, Floats out);
void adopted_color(const Mesh *body, const AdoptedAsk *a, Batch *b, const Scene *s, const AdoptCards *cards, V3s out);
/// Before the first pixel, by all threads together.
void adopted_ready(const AdoptedAsk *a, unsigned threads);
