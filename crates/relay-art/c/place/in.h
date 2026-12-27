// What the files of c/place share.
#pragma once
#include "place/place.h"
#include "base/vec.h"
#include <math.h>

#define COUNT(list) (sizeof(list) / sizeof *(list))
#define PI_ 3.14159265358979323846264338327950288
static inline double degrees(double x) { return x * (180. / PI_); }
static inline double radians(double x) { return x * (PI_ / 180.); }
static inline const RAssetRecipe *place_asset(const RRecipe *r, Text n) { for (size_t i = 0; i < r->assets.n; i++) if (recipe_alike(r->assets.p[i].name, n)) return &r->assets.p[i]; return NULL; }
/// What a part was grown as, when it is of this kind; else NULL.
static inline const RGrownKind *place_kind(const RPart *p, int is) { const RGrown *g = recipe_grown(&p->shape); return g && (int)g->what.is == is ? &g->what : NULL; }
/// The first part of an asset that is of a kind.
static inline const RPart *place_part(const RAssetRecipe *a, int is) { if (a) for (size_t i = 0; i < a->parts.n; i++) if (place_kind(&a->parts.p[i], is)) return &a->parts.p[i]; return NULL; }
static inline const RLand *place_land(const RRecipe *r, Text n) { const RPart *p = place_part(place_asset(r, n), GROWN_KIND_LAND); return p ? &place_kind(p, GROWN_KIND_LAND)->land : NULL; }
static inline bool place_starts(Text t, const char *with) { size_t n = strlen(with); return t.n >= n && !memcmp(t.p, with, n); }
/// Every asset a place is made of, in order: its land, then those of its items.
RTexts place_asks(Mem *m, const RPlace *p);
double place_long(const RPlaceRow *r);                       // `Row::long`
