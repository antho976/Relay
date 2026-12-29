// What of c/serpent needs no skeleton: the kinds, the line one lies along, its skin and all else of it as meshes, its scales. For who has bones
// of its own name, as c/make does.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

// ---- kinds.c
typedef enum { SERPENT_SNAKE, SERPENT_WORM, SERPENT_MAW, SERPENT_TENTACLE, SERPENT_SLIME, SERPENT_ROW } SerpentForm;
enum { SERPENT_STOPS = 14 };
typedef struct { float at, r; } SerpentStop;                // how far along, and what of it there is there
typedef struct { float at, half, top, under, box; } SerpentRing;      // of a head, in its lengths: from the neck to the nose; box: how square it is over the lips
typedef struct {
    const char *name; SerpentForm form;
    double long_, thick;                                    // metres
    uint32_t bones, tris;
    SerpentStop body[SERPENT_STOPS];                        // half as thick, of the thickest
    float flat;                                             // how far its belly is from its middle, of its half thickness
    // A snake's: its head's length beside its thickness; the rings; the corner of its lips; its eye (along, how far round from the lips up, half its size); fangs, 0 for rows of small teeth
    float head, corner, eye[3], fang, hood, rattle;
    SerpentRing skull[SERPENT_STOPS];
    uint32_t columns; float keel; bool plated, slit;       // scales round its back; how sharp their keels; large plates on its crown; a cat's pupil
    const char *coats[8];
} SerpentKind;
enum { SERPENT_KINDS = 10 };
extern const SerpentKind serpent_KINDS[SERPENT_KINDS];
const SerpentKind *serpent_kind(Text name);                 // NULL for none
float serpent_stops(const SerpentStop *p, float t);
bool serpent_usual(Text kind, RSerpent *out);               // all but its line
/// A line for one that was told none: straight, its belly on the floor, or up from there for what stands.
void serpent_laid(Mem *m, RSerpent *r, double long_);

// ---- line.c: its middle line at rest, finely, each place with its frame
typedef struct { V3 at, way, up, side; } SerpentAt;         // side: to its left
LIST(SerpentAt, SerpentAts);
typedef struct { SerpentAts p; Floats far; float long_; } SerpentLine;
SerpentLine serpent_line(Mem *m, D3s through, V3 up, size_t fine);
SerpentAt serpent_on(const SerpentLine *l, float far);      // held past either end
/// The nearest place of the line, how far along.
float serpent_nearest(const SerpentLine *l, V3 p, float *off);
static inline float serpent_eased(float t) { t = withinf(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
static inline float serpent_step(float a, float b, float x) { return serpent_eased((x - a) / (b - a)); }
static inline V3 serpent_across(const SerpentAt *f, float side, float up) { return add(f->at, add(mul(f->side, side), mul(f->up, up))); }

// ---- body.c
typedef enum { SERPENT_SKIN, SERPENT_EYE, SERPENT_MOUTH, SERPENT_TEETH, SERPENT_JAW_TEETH, SERPENT_FANG_L, SERPENT_FANG_R, SERPENT_TONGUE, SERPENT_SUCKERS, SERPENT_RATTLE, SERPENT_CORE, SERPENT_PIECES } SerpentPart;
const char *serpent_stuff(const RSerpent *r, uint32_t piece);           // the name of its material; NULL: there is none of it
/// `own`: the bone all of it hangs on, NULL where its points hang on several (serpent_hold).
const char *serpent_rides(Mem *m, const RSerpent *r, uint32_t piece);
const char *serpent_mesh(Mem *m, const RSerpent *r, uint32_t piece, Mesh *out);     // what is wrong, or NULL
/// All about one that is asked again and again: its line, its kind, its head.
typedef struct SerpentMade {
    const RSerpent *of; const SerpentKind *kind; SerpentLine line;
    float thick, trunk;                                     // half as thick at its thickest; how far along its head begins, or its whole length
    float head;                                             // how long its head is, 0 for none
    SerpentAt neck;                                         // where that begins: its frame holds for the whole head
    V3 eye[2], looks[2]; float ball;                        // in the figure's space
} SerpentMade;
SerpentMade serpent_made(Mem *m, const RSerpent *r);
float serpent_thick(const SerpentMade *s, float far);       // half as thick there
typedef struct { V3 at; float r; V3 out; } SerpentCup;      // a sucker: the middle of its rim, how wide, and which way it opens
LIST(SerpentCup, SerpentCups);
SerpentCups serpent_cups(Mem *m, const SerpentMade *s);
/// Where on a head a place is: t along it, 0 at the neck and 1 at the nose; x to its left and z over its lips' line, in its lengths.
typedef struct { float t, x, z, half, top, under, lip; } SerpentFace;
SerpentFace serpent_face(const SerpentMade *s, V3 p);
extern const float serpent_NOSTRIL[3];                      // along, how far round from the lips up, half its size

const RSerpentPiece *serpent_of(const RShape *s);           // NULL for any other shape

// ---- paint.c
typedef struct { Text coat; RD3Opt color, belly, eyes; RTextOpt drawn; double wear, wet; uint32_t seed; } SerpentLooks;
extern const char *const serpent_DRAWN[];                   // NULL after the last
/// Coats for each of its stuffs, beside what is in `out`. False: no such coat.
bool serpent_colour(const RSerpent *r, const SerpentLooks *k, D3 *out);         // false: it has no such coat
bool serpent_painted(Mem *m, const RSerpent *of, size_t n, const SerpentLooks *k, RTextMats *out);

// ---- scales.c: what a field reads. All about one place is found out once, and each number of it told from that.
typedef struct SerpentLore SerpentLore;
const SerpentLore *serpent_lore(Mem *m, const RSerpents *of);
typedef struct {
    const SerpentMade *on;                                  // NULL: there are none
    float far, round, r, t;                                 // metres along; radians from its back, to its left; how thick there; far of its trunk, 1 at its neck
    float scale, each, keel, seam, belly, head, eye, nostril, lip, sucker, iris, pupil;
    float mid[2];                                           // the middle of the scale it is on: metres along, and radians round
    SerpentFace face;
} SerpentSeen;
void serpent_see(const SerpentLore *l, V3 p, float px, SerpentSeen *out);
float serpent_tell(const SerpentSeen *s, RSerpentIs is, Text drawn);
