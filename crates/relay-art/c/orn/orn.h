// Ornament: engraving that fits what it is on (docs/ART.md, "Ornament"). A panel (an armour plate, one flat piece of a chest) is found
// flat with its edge; bands run along that edge, a medallion stands in its heart, filigree grows over what is left. The same lines
// are painted as gold in relief (c/tex) or made as openwork one can hold. The C of src/ornament, to the last bit.
//
// Numbers are metres on the flat panel. Words (`fill`, `border` ..) are those of the three lists below; NULL for none.
//
// Handed in: `thin`, which makes a mesh of so many triangles of a finer one (solid.rs's `fewer`, then a weld at 1e-7).
#pragma once
#include "mesh/mesh.h"

LIST(const char *, Words);
extern const char *const ORN_BANDS[13], *const ORN_ROUNDS[8], *const ORN_FILLS[9];
/// The layers of a mesh whose points know where on their panel they are: metres across, metres up, and the panel's number in its
/// part (ORN_SEWN more on one sewn to others), 0 for none; and the same three by corner.
extern const char *const ORN_LAID[3];
#define ORN_STRIP "strip"
#define ORN_SEWN 0.25f

// ---- ink.c: lines that grow thicker and thinner, and the picture they are drawn into
typedef struct { V2 p; float r; } Dab;           // a point of a line and half its width there
LIST(Dab, Dabs);
typedef struct { Dabs at; bool over; } Stroke;   // `over`: it passes over what was drawn before it, with a gap beside it
LIST(Stroke, Strokes);
typedef struct {
    V2 lo;
    float cell;
    size_t n[2];
    Floats off;        // metres outside the nearest line, below 0 inside it; no more than `reach`
    Floats crest;      // how high the line stands: 1 on the crest of a full one, 0 beside it
    Floats ground;     // metres inside of where the ground is cut down for it, below 0 outside
    float reach;
} Drawn;
Drawn ink_new(Mem *mem, V2 lo, V2 hi, float cell, float reach);
/// Strokes in their order. `full` is half the width of a line that stands to its full height.
void ink_draw(Drawn *d, const Strokes *s, float full, float gap, unsigned threads);
float ink_off(const Drawn *d, V2 p);
float ink_crest(const Drawn *d, V2 p);
float ink_ground(const Drawn *d, V2 p);
static inline size_t ink_bytes(const Drawn *d) { return d->off.n * 12; }
/// Random numbers, the same each time.
typedef struct { uint64_t at; } Dice;
Dice dice_new(uint32_t seed);
float dice_roll(Dice *d);                        // from 0 up to 1
float dice_from(Dice *d, float a, float b);

// ---- panel.c: which places are on it and how far in from its edge
typedef struct {
    V2 lo, hi;
    float cell;
    size_t n[2];
    Floats deep;       // metres in from the edge, below 0 outside
    bool ring;         // its left and right ends are one line: it goes all the way round something
    bool even;         // its left half is its right half turned over
} Panel;
typedef struct { V2 p[3]; } Flat3;
typedef struct { V2 a, b; } Side;
LIST(Flat3, Flat3s);
LIST(Side, Sides);
LIST(V2s, Loops);
/// From its triangles. Edges at `seams` go on in another panel: no border follows them. False: it has no size, or a point that is
/// no number.
bool panel_sewn(Mem *mem, Flat3s tris, bool ring, Sides seams, Panel *out);
bool panel_outline(Mem *mem, Loops loops, Panel *out);        // between outlines: one in another is a hole
Panel panel_rect(Mem *mem, float w, float h);
Panel panel_round(Mem *mem, float w, float h);
float panel_deep(const Panel *p, V2 at);
static inline float panel_mid(const Panel *p) { return (p->lo.c[0] + p->hi.c[0]) / 2.f; }
V2 panel_heart(const Panel *p, float *deep);                  // its deepest place; of several the one nearest its middle
typedef struct { V2s at; bool shut; } Line2;
LIST(Line2, Line2s);
Line2s panel_along(Mem *mem, const Panel *p, float d);        // the lines that run `d` in from its edge, the longest first
float line2_long(V2s l, bool shut);
V2s line2_walk(Mem *mem, V2s l, bool shut, size_t n);         // `n` places evenly along it

// ---- motif.c: bands, medallions, patterns
void motif_band(Mem *mem, const char *kind, V2s line, bool shut, float wide, float half, uint32_t seed, Strokes *out);
void motif_round(Mem *mem, const char *kind, V2 c, float r, float half, Strokes *out);
void motif_over(Mem *mem, const char *kind, const Panel *panel, float size, float half, V2 from, Strokes *out);

// ---- vine.c: filigree
typedef struct {
    float half, gap;   // half the main stem's width; the room between lines
    float most, rim;   // the largest curl's radius; how far in from the edge it stays
    bool leaves, kept; // leaves in the places the curls leave; `kept`: `free` and `round` are a place kept free
    V2 free;
    float round;
    uint32_t seed;
} Grow;
void vine_grow(Mem *mem, const Panel *panel, const Grow *g, Strokes *out);
/// Leaves and buds in what room is left between the lines, drawn, the largest first.
void vine_fill(Mem *mem, Drawn *d, const Panel *panel, const Grow *g, Strokes *out, unsigned threads);

// ---- draw.c: what to draw on a panel, and the drawing of it
typedef struct {
    const char *fill, *centre, *family;
    Words border;                           // from the edge in
    double line, size, wide, gap;           // a line's width, the largest curl or a repeat, a band's width, bare edge
    double round, high;                     // the medallion's radius, 0 for what fits; where it is up the panel, 0 to 1, below 0: its heart
    uint32_t seed;
    const char *field, *spine;              // the shape its fill and its middle are kept in; a band down its middle
    double field_w, field_h, spine_wide;
    bool every;                             // each lame of a piece has its border
} Design;
Design orn_usual(Mem *mem);
/// The picture, its places `cell` apart. `lines` (may be NULL): its strokes too; `whole` then says that none of them goes over the edge.
Drawn orn_draw(Mem *mem, const Design *d, const Panel *panel, float cell, Strokes *lines, bool *whole, unsigned threads);

// ---- rank.c: more on a great plate than on a small one
typedef struct { const char *name, *centre, *fill, *band, *quiet, *field; } Family;
extern const Family RANK_FAMILIES[8];
const Family *rank_family(const char *name);                  // NULL: there is none
typedef enum { RANK_MAIN = 0, RANK_EDGE = 1, RANK_LAME = 2 } Rank;
typedef struct { uint32_t lame; float size; } Lame;
LIST(Lame, Lames);
void rank_which(Lames all, Rank *out);                        // of the panels of one piece, what each is
/// What a panel gets that is `share` of the greatest of its stuff and as deep as `room` of the deepest; false: nothing.
bool rank_of(Mem *mem, const Design *d, const Panel *panel, float share, float room, Rank is, Design *out);
V2s rank_field(Mem *mem, const char *kind, V2 at, float w, float h);
bool rank_blade(Mem *mem, const Panel *panel, float gap, float share, V2s *out, V2 *tip, float *wide);

// ---- open.c: openwork
typedef struct { char why[200]; } OrnWrong;
typedef bool (*Thin)(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out, OrnWrong *w);
/// The ornament as something solid lying flat, `t` thick on its crests, of about so many triangles at most, in one piece.
bool openwork_made(Mem *mem, const Design *d, const Panel *panel, float t, size_t tris, Thin thin, void *of, unsigned threads, Mesh *out, OrnWrong *w);
