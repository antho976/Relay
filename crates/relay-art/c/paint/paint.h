// src/tex/paint.rs in C: the coats of a recipe worked out pixel by pixel. And what the special surfaces (wood, stone, seams, ornament,
// hide, faces, scans: the parts above this one) hand in to be asked: `Stuffs`.
#pragma once
#include "paint/sheet.h"

/// What each thing behind an F_ABOVE begins with. `is`: whose it is, a number of the part's own (WHAT_RIM and WHAT_CREASE are this
/// part's). `said`: all it is, in words: two that say the same are the same, and pictures are kept on disk by it.
typedef struct { uint32_t is; const char *said; } What;
enum { WHAT_RIM = 1, WHAT_CREASE = 2, WHAT_MARGIN = 3, WHAT_RUNS = 4, WHAT_ABOVE = 16 };   // the parts above begin at WHAT_ABOVE; 3 and 4: paint/shore.h
/// The edges of the shape: how far off one it is 0.
typedef struct { What what; double r; } RimAsk;
Field paint_above(const What *what, uint32_t dear);        // `dear`: as `Field::dear` has it, 12 or 1
Field rim_field(Mem *m, double r, bool low);               // Field::Rim, and (`low`) Field::Crease

LIST(const Field *, FieldRefs);
LIST(const Coat *, CoatRefs);
/// The coats of one material slot; `is` false for one that is not painted.
typedef struct { bool is; CoatRefs coats; } Slot;
LIST(Slot, Slots);

typedef struct Painted Painted;
/// What one picture is painted from.
typedef struct {
    const Model *model;
    const High *high;              // NULL without
    Ids faces;                     // the face each pixel is on, two pixels past the pieces' edges too
    Unders hits;                   // what each took from the detailed model; empty without one
    size_t side, margin;
    Words names;                   // of each material slot
    Slots layers;                  // of each slot of the detailed model (of the light one without)
    CoatRefs over;
    bool shaded;
    Field shade;                   // which field is the red of ORM
    bool tiled;
    float tile;                    // the side in metres of a picture that repeats
    Kepts worked;
    bool deep;                     // the normal map in 16 bits a channel
    bool grained;
    float grain;                   // the whole set's pixels a metre
    const Painted *last;           // the last painting of this layout, NULL for none
    const _Atomic bool *stop;      // when it says so the painting is given up; NULL for never
} PaintAsk;

/// What was found of the model before any pixel is painted, for the parts above to find theirs with. It is kept for all paintings that differ in
/// no more than colour, and so is what they find: of `ask`, and what that points at, they keep nothing but this whole thing, whose `ask` is
/// always the painting's at work. `named` and `coats` are there only while they find.
typedef struct {
    Mem *m;                        // lives as long as what is found
    const PaintAsk *ask;
    const Mesh *body;              // the mesh the pictures are made from: the detailed one, or the model's own
    FieldRefs named;               // every F_ABOVE, F_LINE, F_STITCH, F_STAMP, F_RAISED, F_SUNK and F_NOISE of all coats, each once, in the Rust's order
    CoatRefs coats;                // all of them, each slot's in turn, then `over`
    Frames frames;                 // of the body's parts
    const Scene *scene;            // what is known of it already: frames, marks, stamps; no rays
    Laids lines;                   // laid already, those the parts above asked for (`along`) too
    float px;                      // metres a pixel, the middle of all faces'
    Floats metres;                 // and on each face of the model
    unsigned threads;
    Bvh *tree;                     // the body's; ask for it with paint_tree
    bool bare;                     // there is no picture and no layout, `ask` is empty: only what has a place of its own on the shape is found
} Painting;
const Bvh *paint_tree(const Painting *p);
/// Which of `p->lines` it is; NULL for none.
const Laid *paint_line(const Painting *p, const PaintWay *way);
/// Says something of the painting, once.
void paint_say(Mem *m, Words *notes, const char *how, ...) __attribute__((format(printf, 3, 4)));

/// How the grain of the wood runs on a face: along, and its two other ways.
typedef struct { V3 axes[3]; bool cut; } Grain;

/// The fine tiles (Rust: grain.rs). How much of one is still to be seen at a pixel; the two that are most, and how much of it is the first's.
typedef struct { uint8_t tile; float much; } FineOf;
typedef struct { uint8_t tile[2], much; } FineMark;
LIST(FineMark, FineMarks);
/// What the small picture of them is made from. `marks`: of every other pixel of every other row, from the second on; `large`: of each slot,
/// how large its tile was asked to be. `found`: as for `grain`, NULL for no wood.
typedef struct {
    FineMarks marks;
    const PaintAsk *ask;
    Frames frames;                 // of the light mesh's parts
    const void *found;
    Floats metres, large;
    unsigned threads;
} FineAsk;

/// The parts above. Each call may be NULL: there is none of it then.
typedef struct {
    void *of;
    /// The line a thing is laid along, NULL for none.
    const PaintWay *(*along)(void *of, const What *what);
    /// Names the marks of the shape a thing reads (`mark:` left out), and whether it needs the points round each place (`Batch.of`).
    bool (*marks)(void *of, Mem *m, const What *what, Words *add);
    /// Finds all that the coats ask of the model; what it gives back is the `of` of `above`, `grain` and `patterned`. `notes`: what an agent is to be told.
    void *(*find)(void *of, const Painting *p, Words *notes);
    /// Asked by many threads at once. `line` and `off` are not used: lines are this part's.
    Above above;
    /// The wood of a face of the model (Planks::get): `axes` as `axes_at(at)` has them, those of a side whose grain runs along its second
    /// way (`along(n) == axes[1]`) turned to begin with that. False: it is none.
    bool (*grain)(const void *found, uint32_t face, V3 at, V3 n, Grain *out);
    Scans scans;                   // what a PAINT_SCAN points at begins with a What too
    FineMark (*mark)(const FineOf *all, size_t n);
    bool (*fine)(void *of, Mem *m, const FineAsk *ask, Bytes *png);
} Stuffs;

/// How the grain lies on each piece of a layout: the cosine and sine of its turn on the piece as it is unrolled, and which place of a pattern
/// the piece begins at. `stuffs` (or NULL) with what it `found` says how wood lies.
V4s paint_turns(Mem *m, const Mesh *mesh, const Layout *layout, Frames frames, const Stuffs *stuffs, const void *found);

/// `painted`: what the next one of this layout starts from; NULL where that is none. It has its own memory, until `paint_done`.
typedef struct { Pics files; Probes probes; float mean, dark, light; Words notes; Painted *painted; bool stopped; } Done;
void paint_done(Painted *p);
size_t paint_bytes(const Painted *p);
/// All a coat is, as bytes: two that are the same have the same. What the parts above say of theirs is in it.
void paint_words(Mem *m, Bytes *to, const Coat *c);
void paint_field_words(Mem *m, Bytes *to, const Field *f);
/// A coat for a flat picture, where no ray finds anything: near an edge is what stands out of the painted height, in shade what lies under it.
Coat paint_flat(Mem *m, const Coat *c);
/// What is painted is of `m`; the probes are the ones given.
Done paint_all(Mem *m, const PaintAsk *ask, Probes probes, const Stuffs *stuffs, unsigned threads);

// ---- what a colour is
float paint_seen(float x);
/// Linear light of a colour as it is written (0 to 1).
double paint_light(double x);
/// How each part of a mesh lies: its middle, and its three ways, the longest first.
Frames paint_frames(Mem *m, const Mesh *mesh);
/// The three ways of a symmetric matrix, the greatest first.
void paint_ways(double a[3][3], V3 out[3]);
/// A square picture as a file; `deep`: 16 bits a channel, the high byte first.
Bytes paint_png(Mem *m, const uint8_t *px, size_t wide, size_t high, uint8_t kind, bool deep);
/// A picture's colours, 0 to 255, finer than whole numbers where it has 16 bits; none when it is no picture.
V3s paint_fine(Mem *m, Bytes file);
/// The same normal map with green down, as DirectX and Unreal have it; what is no picture stays what it is.
Bytes paint_green_down(Mem *m, Bytes file);
/// For each pixel, the nearest that is painted within `margin`, or NONE.
/// Whether what `kind` marks of a colour picture (three bytes a pixel) reads as camouflage (camo.c): how many pixels wide its patches are, or 0.
size_t paint_camouflaged(const uint8_t *color, const uint8_t *kinds, uint8_t kind, size_t side, unsigned threads);
Ids paint_spread(Mem *m, Ids faces, size_t side, size_t margin, unsigned threads);

/// Fields worked out at the places of a mesh that is being shaped (src/sculpt/mod.rs, `numbers`), `n` the way each faces; `marks`: all that any
/// of them reads. Where rays are asked for, they are to be marks by now. `out[k]` as long as `n`.
void paint_numbers(Mem *m, const Mesh *body, Marks marks, V3s n, const Field *const *fields, size_t many, float cell, const Stuffs *stuffs, unsigned threads, Floats *out);
