// Two pictures of one thing on one ground, told apart in numbers and words: where the outline is not the reference's and by how many
// centimetres, what is there in only one, and region by region the colours, how fine the detail is, and where the light comes from. The C
// of src/review/compare.rs.
#pragma once
#include "review/cut.h"

/// One side: its pixels, and where its subject is.
typedef struct { Rgbas px; Flags on; V3s lab; } ApartSide;
ApartSide sides_side(Mem *m, Rgbas px, Flags on, unsigned threads);
/// What is known of the model at each pixel: its part and region (`UINT32_MAX` where nothing is), and the metres a pixel is there.
typedef struct { Ids part, region; Floats metre; } ApartKnown;
/// `want`: the reference.
typedef struct { size_t w, h; ApartSide want, mine; unsigned threads; } ApartGround;
typedef enum { WAY_LEFT, WAY_RIGHT, WAY_UP, WAY_DOWN } ApartWay;
/// A stretch of a part's outline that is off by about as much all along. `by`: metres the reference goes further out here; below nothing
/// it goes less far. `none`: the part is not in the reference's outline at all here. `len`: how many pixels of outline.
typedef struct { uint32_t part, region; ApartWay way; float by; bool none; size_t len; V2 at; } ApartOff;
LIST(ApartOff, ApartOffs);
/// Something only one of the two has: of the reference (`want`), else of mine. `part_of`: its pixels, over the reference's.
typedef struct { bool want; V2 size; float part_of; V2 at; size_t b[4]; uint32_t region, part; const char *colour; } ApartOnly;
LIST(ApartOnly, ApartOnlys);
/// How wide each is, in pixels, at a height.
typedef struct { float at, want, mine; } ApartWide;
LIST(ApartWide, ApartWides);
/// A colour, and how much of what was asked about it is.
typedef struct { V3 lab; float part; } ApartColour;
LIST(ApartColour, ApartColours);

float sides_high(const ApartGround *g);
/// How much of both outlines is shared.
float sides_meets(const ApartGround *g);
/// Along each part's outline, how far the reference's is from it. `whole` says which parts are one along their length, and not told apart
/// by region; `apart`: what of the reference is another thing.
ApartOffs sides_outline(Mem *m, const ApartGround *g, const ApartKnown *k, const Flags *apart, bool (*whole)(const void *of, uint32_t part, ApartWay way), const void *of);
/// Things in one picture where the other has nothing near, and the pixels of those of the reference (`apart`).
ApartOnlys sides_only(Mem *m, const ApartGround *g, const ApartKnown *k, float metre, Flags *apart);
/// Puts right the reference's cut, patch by patch between the two outlines, and only where the reference's own colours say it.
void sides_mend(ApartGround *g);
ApartWides sides_widths(Mem *m, const ApartGround *g, size_t rows);
/// The region each pixel is in: mine's own, and the nearest of mine's where only the reference is.
Ids sides_spread(Mem *m, const ApartGround *g, const Ids *region);

V3 sides_blend(const V3 *c, size_t n);
const char *sides_called(V3 c);                    // a colour in a word or two
bool sides_like(V3 a, V3 b);                       // the same paint, lighter or deeper
/// What `b` is beside `a`, when they are one paint: "darker and stronger". NULL when as good as the same.
const char *sides_shade(Mem *m, V3 a, V3 b);
/// The few colours a set of pixels is mostly of.
ApartColours sides_colours(Mem *m, const V3s *px, size_t n);
float sides_share(const V3s *px, V3 c);            // how much of `px` is about a colour
float sides_moved(const V3s *a, const V3s *b);     // how far one set of colours has to be moved to be the other: 0 the same, .1 plainly another
/// Smoothed within a mask: nothing from outside it comes in.
Floats sides_blur(Mem *m, const Floats *v, const Flags *on, size_t w, size_t h, float s, unsigned threads);
/// How much goes on at three sizes of detail (about 1, 2 and 4 pixels), at each pixel; NaN near the outline.
void sides_detail(Mem *m, const ApartSide *s, size_t w, size_t h, unsigned threads, Floats out[3]);
/// Where the light comes from: degrees to the camera's right and up, and how much of the light and dark that explains.
bool sides_lit(const Floats *l, const V3s *n, const Flags *on, float out[3]);
/// How two maps of light run together, from -1 to 1.
float sides_together(const Floats *a, const Floats *b, const Flags *on);
