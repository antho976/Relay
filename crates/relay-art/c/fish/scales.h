// A fish's scales as numbers for its paint (stuff/coats.c, FIELD_SCALES).
#pragma once
/// How high a place of a scale is (0 at its root, 1 before its free edge), a number of its own for each, and how near that edge.
typedef struct { float rise, each, edge; } FishScale;
/// Where along the fish and round it, in scales. wide: a pixel, in scales.
FishScale fish_scale(float along, float round_, float wide);
