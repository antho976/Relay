// What the files of c/sight share.
#pragma once
#include "review/body.h"
#include "review/cut.h"
#include "review/see.h"
#include "sight/sight.h"

typedef enum { LOOK_LIT, LOOK_CLAY, LOOK_COLOR, LOOK_NORMAL, LOOK_ROUGH, LOOK_METAL, LOOK_AO, LOOK_EMIT, LOOK_UV, LOOK_STRETCH, LOOK_TEXELS, LOOK_FACES, LOOK_PARTS, LOOKS } SightLook;
extern const char *const sight_looks[LOOKS];

/// Of each triangle: how much longer one way of its picture is drawn than the other, texels a metre, the piece of the layout it is in (0 on), and what is
/// wrong with the way it faces: 1 it looks the other way than those beside it, 2 its whole closed shell is inside out.
typedef struct {
    Floats area, stretch, texels;
    Ids piece;
    Flags turned, slot, rim;                     // `slot`: its material, 255 for one that is none; `rim`: of each corner, whether a piece ends at the edge from it on
    size_t pieces, size[256][2];                 // of the pictures of each material, 0 for none
    float middle, low, high;                     // texels a metre: of the half, of 5 and 95 hundredths of its surface
    bool laid;                                   // it has a layout at all
} SightFacts;
SightFacts sight_facts(Mem *m, const BodyOf *b, const Mesh *s);
/// The worst places of a value by triangle, no two in one place: `bad` says how bad a triangle is, 0 for not at all.
typedef struct { V3 at; float worst, area; uint32_t tri; } SightSpot;
LIST(SightSpot, SightSpots);
SightSpots sight_spots(Mem *m, const Mesh *s, const SightFacts *f, const Floats *bad, size_t most_);

/// A body's pictures, each no larger than a look needs.
typedef struct { Rgbas px; size_t w, h; float by[2][3]; } SightMap;
typedef struct { const BodyOf *b; const Mesh *s; const SightFacts *f; SightMap (*maps)[LOOKS]; unsigned threads; } Sight;
Sight sight_open(Mem *m, const BodyOf *b, const Mesh *s, const SightFacts *f, const bool looks[LOOKS], unsigned threads);
/// One picture of a look; `seen` holds what is at each pixel of this camera from the first on (twice as fine), while its `w` is 0.
SeePhoto sight_draw(Mem *m, const Sight *k, SightLook look, const SeeCam *cam, const size_t size[2], SeeLight light, SeeSeen *seen);
/// A material's picture flat, with the edges of its layout's pieces over it; for LOOK_UV the pieces themselves, red where two lie on one place.
/// `used`: the share of the picture that has any, `over`: that has two; below 0 where the layout goes on over the picture's sides many times.
SeePhoto sight_flat(Mem *m, const Sight *k, SightLook look, size_t slot, const size_t size[2], float *used, float *over);
Rgba sight_hue(uint32_t i);

/// One picture of a sheet, its name over it.
enum { SIGHT_HEAD = 9 };
typedef struct { SeePhoto is; const char *head; size_t x, y; } SightPanel;
LIST(SightPanel, SightPanels);
SeePaper sight_sheet(Mem *m, SightPanels *all, bool laid);      // `laid`: they have their places
/// A camera on all of these points, whose picture is as large as `side` squared and no wider or higher than what it shows.
SeeCam sight_sized(Mem *m, const View *v, const V3 *p, size_t n, size_t side, size_t size[2]);
/// A place that has a name: what a mark of its clay covers (`of`: its points), or a point named in the photographs (art.photos.json), `of` empty. False: there is none; what there is goes
/// on to `why`.
bool sight_named(Mem *m, const char *root, const Mesh *s, const char *name, V3 *at, V3s *of, const char **why);
/// The way a word or two angles look from, as `from` has it; false: `why`.
bool sight_way(Mem *m, const char *root, const Json *j, V3 *toward, const char **why);
/// `camera` of a request, of a picture `aspect` times as wide as high: view.json, or what stands in one: {"from": [x, y, z], "to": [x, y, z], "lens": 85, "roll": 0}, places in the metres
/// of a .glb (Y up, the front to +Z), the lens in mm for a picture 36 mm wide, degrees round its own axis. False: `why`.
bool sight_camera(Mem *m, const char *root, const Json *req, float aspect, Eye *out, const char **why);
bool sight_light(const Json *j, SeeLight *out);                 // by its word
V3 sight_toward(float turn, float tilt);                       // where a camera at those angles is
