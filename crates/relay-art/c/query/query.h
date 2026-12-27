// What is asked of a model instead of looking at it: src/query.rs. Sizes, the gap between two things and whether they cross, a slice at a height, a
// ray, what is at a point and which line of the recipe made it; and over a whole layout what floats, passes through another or stands outside.
#pragma once
#include "built/built.h"

/// An asset where it stands. `put`: line 0 where nothing put it.
typedef struct { const char *label, *asset; Mesh world; Bvh tree; Box3 box; Ids part; const RAssetRecipe *recipe; bool is_put; RSpan put; unsigned threads; } QueryItem;
LIST(QueryItem, QueryItems);
QueryItem query_item(Mem *m, const char *label, const Built *b, const RAssetRecipe *recipe, const Xf *at, const RSpan *put, unsigned threads);
QueryItem query_placed(Mem *m, const RPlaced *p, const Built *b, const RAssetRecipe *recipe, unsigned threads);

Tree *query_box(Mem *m, const QueryItem *i);
Tree *query_clearance(Mem *m, const QueryItem *a, const QueryItem *b, float near);
Tree *query_section(Mem *m, const QueryItem *i, float z);
/// NULL: it meets nothing.
Tree *query_ray(Mem *m, const QueryItems *items, V3 from, V3 dir, float far);
Tree *query_at(Mem *m, const QueryItems *items, V3 p, float far);
float query_across(const QueryItems *items, V3 from);           // as far as the farthest corner of all there is
/// Why nothing was found. `max` NULL: none was said.
const char *query_missed(Mem *m, const QueryItems *items, const RRecipe *r, const float *max);
/// What lies at a place under `name`, or how far off the nearest thing is.
Tree *query_nearest(Mem *m, const QueryItems *items, const RRecipe *r, const char *name, V3 p, const float *max);
/// `room` NULL: none. `embeds`: whether what has that name may stand in another.
Tree *query_layout(Mem *m, const QueryItems *items, const V3 *room, float gap, bool (*embeds)(const void *of, const char *name), const void *of);
