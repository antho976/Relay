// Lines drawn on a picture, laid on a body: the camera the picture was seen from, found from where a few joints are in it, and a line
// through its places. The C of src/review/trace.rs, but for what a ray meets on the figure and how that is said, which is the figure's.
#pragma once
#include "base/vec.h"
#include "file/json.h"

/// A joint, or a place off it, and where it is in the picture: across in shares of its height, and down.
typedef struct { V3 at; double seen[2]; } LevelPin;
LIST(LevelPin, LevelPins);
/// Where the camera is, which way it looks (degrees round and up) and the natural log of its lens.
typedef struct { double c[6]; } LevelAim;
void level_aim_ways(const LevelAim *a, double right_up_back[3][3]);
/// Where a point is seen: as a pin's `seen`. `across`: the picture's width over its height.
void level_aim_seen(const LevelAim *a, double across, V3 p, double out[2]);
/// The camera that sees one pin or more where they are said to be, and how far off it is. lens, turn: NULL where none was said.
LevelAim level_aimed(const LevelPins *pins, double across, const double *lens, const double *turn, double *off);

/// The same as a picture's camera, and by how many of the picture's pixels each pin is off it. size: the picture's; root: where the
/// figure's first bone is. NULL, or why there is none.
typedef struct { V3 from, to; float lens; double (*off)[2]; } LevelFound;
const char *level_found(Mem *m, const LevelPins *pins, const float size[2], const double *lens, const double *turn, V3 root, LevelFound *out);

/// A place of a line on the picture; own: one that was said, not one between them.
typedef struct { float at[2]; bool own, corner; } LevelSpot;
LIST(LevelSpot, LevelSpots);
/// A line as it is said, [[x, y], [x, y, "!"], ..]; NULL, or what is wrong with it.
const char *level_line(Mem *m, const Json *said, const char *name, LevelSpots *out);
/// A line through its places, smooth from corner to corner, with one at least every `step`.
LevelSpots level_eased(Mem *m, const LevelSpots *line, float step);
/// Draws from a to b on a part `w` wide and `h` high, `left` in, of a picture `all` wide with four bytes a point.
void level_draw(uint8_t *px, size_t w, size_t h, size_t left, size_t all, const float a[2], const float b[2], const uint8_t color[3]);
