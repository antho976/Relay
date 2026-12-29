// A model that no recipe made (a generator's, a sculptor's, a scan, one that was bought) taken in: read whole with all its meshes, materials and
// pictures, its form mended and stood up, and its own look read again at any place of what became of it.
//
// How a place finds its look: each point of the body has four marks, `own<file>` (1) and its place in the file (`own<file>x`, y, z: 0 to 1 over the
// file's box). Marks go along with whatever a recipe does to a solid, moved, bent, cut, joined or sculpted, so a painter asks them where in the file a
// pixel was, and looks there. New skin has less of the first mark, or none.
//
//   const AdoptFile *f = adopt_read(m, bytes, n, "dog", threads, &why);
//   adopt_body(m, f, &ask, threads, &mesh, &told);         // a closed body, on the ground
//   adopt_spot(f, raw, own, &spot); V3 c = adopt_color(f, &spot, foot, true);
#pragma once
#include "mesh/mesh.h"

typedef const char *Why;
typedef struct AdoptFile AdoptFile;

/// A picture alone (PNG, JPEG, WebP) is a card one metre high, its width as the picture's, standing on x and looking at -y; it shines as it looks.
/// `file` need not last. NULL: why not. All lies in `m`.
const AdoptFile *adopt_read(Mem *m, const void *file, size_t n, const char *name, unsigned threads, Why *why);
/// The names of its marks, `mark:` left out: is, x, y, z. The same for the same file.
typedef struct { char is[4][24]; } AdoptMarks;
AdoptMarks adopt_marks(const char *path);

typedef struct {
    const char *path;                    // by which its marks are named
    double height, size;                 // metres; 0 for as it is
    const char *up, *front;              // which of the file's ways (as read, z up) is up, and which is the front then: "z", "-y"
    const char *only;                    // one material's faces alone; NULL for all
    double loose;                        // pieces smaller than this share of the largest go
    int skin;                            // made one skin anew: 1 yes, 0 no, -1 where it cannot be closed otherwise
    double cell;                         // how fine that is, metres; 0 for as fine as the file
    bool own;                            // a sculpt of the maker's own: it stays where and as large as it is, and what is open like a sheet stays open
    bool whole;                          // refused where it cannot be closed
} AdoptAsk;
/// What was found and what was done about it.
typedef struct {
    size_t mats, tris;                   // of the file
    size_t open, crowded, crumbs, hidden, turned;     // open edges and edges of three faces and more as it came; pieces left out, small and unseen; faces turned over
    size_t left;                         // edges that are open or crowded still
    bool skinned;
    V3 was, now;                         // how large
} AdoptTold;
Why adopt_body(Mem *m, const AdoptFile *f, const AdoptAsk *a, unsigned threads, Mesh *out, AdoptTold *told);
/// Takes the hollows shut in a closed body away: thinned, one that had a narrow way out has none. How many.
size_t adopt_hollows(Mem *m, Mesh *mesh, unsigned threads);

/// Where in the file a place is. `is`: how much it is the file's own skin, 0 to 1.
typedef struct { uint32_t tri; float w[3], is; } AdoptSpot;
/// `raw`: 0 to 1 over the file's box; `out`: which way it faces there in the file, so that a thin wall is not taken for its other side; none will do.
void adopt_spot(const AdoptFile *f, V3 raw, float own, V3 out, AdoptSpot *to);
/// The file's box, for places in it.
Box3 adopt_box(const AdoptFile *f);
/// Linear light. `foot`: how wide a pixel is, in the file's metres. `flat`: how much of the light painted into it is taken out, 0 to 1.
V3 adopt_color(const AdoptFile *f, const AdoptSpot *s, float foot, float flat);
V3 adopt_glow(const AdoptFile *f, const AdoptSpot *s, float foot);
/// Roughness, metal and what its occlusion picture has.
V3 adopt_orm(const AdoptFile *f, const AdoptSpot *s, float foot);
/// How its normal picture leans there, against its own smooth skin: a slope, in the file's ways.
V3 adopt_lean(const AdoptFile *f, const AdoptSpot *s, float foot);
/// How much of it is there: a picture's own fourth number, 1 where it has none.
float adopt_there(const AdoptFile *f, const AdoptSpot *s, float foot);
/// Which way its own skin faces there.
V3 adopt_out(const AdoptFile *f, const AdoptSpot *s);

/// How much of what its brightness does from place to place goes by which way a face looks and how deep it lies: light that was painted in. Found
/// at the first asking, by neighbours of one hue, and held against places it was not found on; 0 where it is nothing to speak of.
float adopt_lit(const AdoptFile *f, unsigned threads);
/// Its mean colour, linear, and roughness and metal; whether it has a colour picture, a normal picture, one of roughness, anything that glows.
typedef struct { V3 color; float rough, metal; bool pictured, bumped, rough_pictured, glows, holes, boned; } AdoptLook;
AdoptLook adopt_look(const AdoptFile *f);
/// Its main colours, the most of it first, each and what is like it: linear, and how much of its skin has it. `flat` as for adopt_color. How many.
enum { ADOPT_COLOURS = 5 };
size_t adopt_colours(const AdoptFile *f, float flat, V3 out[ADOPT_COLOURS], float shares[ADOPT_COLOURS]);

// ---- several, by their paths, each read when it is first asked for
typedef struct Adopts Adopts;
typedef bool (*AdoptBytes)(void *of, const char *path, const void **p, size_t *n, uint8_t key[32]);
Adopts *adopt_open(Mem *m, AdoptBytes bytes, void *of, unsigned threads);
void adopt_close(Adopts *a);
/// NULL: why not, or nothing is said and there is no such file here.
const AdoptFile *adopt_find(Adopts *a, const char *path, Why *why);
/// The file's sum, for whoever keeps what was made of it.
bool adopt_key(Adopts *a, const char *path, char hex[17]);
