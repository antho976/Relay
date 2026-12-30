// src/tex/field.rs in C: what a recipe says of a surface, as a number at every place of it. Fields are written down when a
// recipe runs and worked out here for a few hundred pixels at a time. What needs the parts above (bodies, ornament, seams,
// scans, how a carpenter or a mason would lay a part, lines laid on the shape) is handed in: `Above`.
#pragma once
#include "tex/noise.h"
#include "tex/row.h"

/// What each is: src/tex/field.rs, `Kind`.
typedef enum {
    P_SMOOTH, P_FBM, P_RIDGE, P_CELLS, P_CRACKS, P_SPOTS, P_FIBRES, P_WOOD, P_SCRATCHES, P_STROKES, P_WEAVE, P_WARP, P_KNIT, P_BRICKS, P_BRICK, P_HEADS,
    P_LEAVES, P_LEAF, P_GRIT, P_CRYSTALS, P_FACETS, P_RINGS, P_KNOTS, P_END, P_JOINT, P_BOARD, P_VEINS, P_PLATES, P_FRACTURES, P_PITS, P_KINDS
} PatternKind;
/// Which way a pattern runs: through the model's own ways, along the piece's grain, or along the part's grain through the solid. The last three
/// are for what `pattern_led` says yes of: one way for all of the model (`Pattern.way`), along each part, or round it.
typedef enum { LIE_MODEL, LIE_PIECE, LIE_COMBED, LIE_WAY, LIE_LONG, LIE_ROUND } Lie;

/// A pattern. `size` is always its largest feature's; what each other number does is the kind's own.
typedef struct {
    PatternKind kind;
    double size, stretch[3];
    uint32_t octaves;              // 0 for as many as the pixels can show
    double rough, warp;
    uint32_t seed;
    double share, wide, shift;
    bool fine;                     // drawn by a fine tile, so here only its middle
    double boards;                 // how wide the boards are that wood is joined of; 0 for what is not wood
    Lie laid;
    D3 way;                        // of LIE_WAY; how long it is says nothing
} Pattern;

typedef enum {
    F_NUM,                                              // a
    F_NOISE,                                            // noise
    F_AO, F_EDGE, F_CAVITY, F_THIN, F_PROUD,            // a: how far the rays go
    F_BESIDE,                                           // a: how near; mats
    F_RAISED, F_SUNK,                                   // a: how wide; b: 1 at that
    F_AXIS, F_FLAT,                                     // k: which
    F_FACING,                                           // p
    F_TOWARD,                                           // 0 at p, 1 at q
    F_BALL,                                             // p the middle, q its radii
    F_ROOM,                                             // p and q its corners
    F_LINE,                                             // line; k: a LineIs
    F_STITCH,                                           // line; stitch
    F_NEAR,                                             // points; a
    F_STAMP,                                            // stamp
    F_PART, F_TALL,
    F_MARK,                                             // name
    F_OP,                                               // k: a How; of
    F_STEP,                                             // of one; 0 at a, 1 at b; k: what it is of is metres, and it is never steeper than the pixels show
    F_CURVE,                                            // of one; curve
    F_WAVE, F_POW,                                      // of one; a
    F_PIXEL,                                            // a: so many times as wide as a pixel, in metres
    F_ABOVE,                                            // what; k: how much work it is (`dear` in the Rust)
    F_THERE,                                            // k: x, y, z, off z, round z; p where, q turned
    F_KINDS
} FieldIs;
typedef enum { LINE_OFF, LINE_SIDE, LINE_ALONG } LineIs;

LIST(D2s, Loops);
/// Thread sewn beside a line.
typedef struct { double length, gap, wide, off; } Stitch;
/// A flat shape laid on the surface at a point; a disc for no loops. `dir` only where it `has`.
/// `rayed`: `at` lies inside, and it is laid where the way `out` from there leaves the shape.
typedef struct { D3 at, up, dir; bool has; D2 size; Loops loops; double ring, soft, deep; D3 out; bool rayed; } Stamp;

typedef struct Field Field;
typedef struct { Field *p; size_t n, cap; } Fields;
struct Field {
    FieldIs is;
    uint32_t k;
    double a, b;
    D3 p, q;
    Pattern noise;
    Stitch stitch;
    const Stamp *stamp;            // always there for a stamp
    const void *line, *what;       // things of the parts above, known by where they are
    Numbers mats;
    D3s points;
    D2s curve;
    const char *name;              // ends with a 0; always there for a mark
    Fields of;
};

// ---- to write fields down; what they need of memory is `m`'s
Pattern pattern_new(PatternKind kind, double size);
Field field_num(double x);
Field field_of(PatternKind kind, double size, uint32_t seed);
Field field_mark(const char *name);
Field field_op(Mem *m, How how, Field a, Field b);
Field field_times(Mem *m, Field a, double k);
Field field_step(Mem *m, Field of, double a, double b);
Field field_curve(Mem *m, Field of, D2s points);
Field field_pow(Mem *m, Field of, double by);
Field field_max(Mem *m, Field a, Field b);
Field field_at_most(Mem *m, Field a, double x);
Field field_turned(Mem *m, Field a);
/// Every field in it, itself first.
void field_each(Field *f, void (*see)(void *of, Field *f), void *of);
/// The same where hands, feet and straps rub as `by` says, over what the shape itself is marked with.
void field_used(Mem *m, Field *f, const Field *by);
/// Which of the model's materials are metal, told to every F_BESIDE in it.
void field_beside(Field *f, Numbers metal);
bool pattern_same(const Pattern *a, const Pattern *b);
bool field_same(const Field *a, const Field *b);
/// The finest thing in a pattern, in metres: finer than two pixels and it cannot be painted.
double pattern_finest(const Pattern *p);
/// Whether a kind can be told which way to run: those that fill the room, not what is laid flat or grown.
bool pattern_led(PatternKind kind);

// ---- where they are worked out
/// How a part lies: where it is, its longest way first, and how high its foot and its top are. `axle`: what it is turned about where it is `turned`
/// (as thick one way as the other); straight up where it is not.
typedef struct { V3 at, axes[3]; uint32_t seed; float ends[2]; V3 axle; bool turned; } Frame;
LIST(Frame, Frames);

/// A picture smaller than the one painted, for what changes slowly.
typedef struct { size_t side; Floats v; } Small;
/// Between its four nearest pixels, at a place of the picture (0 to 1, down).
float small_at(const Small *s, float u, float v);
void small_row(const Small *s, V2s at, Floats out);
/// What was found out by rays: the field it answers, and its picture.
typedef struct { Field f; Small small; } Probe;
LIST(Probe, Probes);

/// A pattern's numbers kept from one painting of a layout to the next, batch by batch; asked and told by many threads at once.
/// It lies in `m`, which goes when nobody paints on that layout any more, after `worked_done`.
typedef struct Worked Worked;
Worked *worked_new(Mem *m, size_t side);
void worked_done(Worked *w);
size_t worked_bytes(Worked *w);
typedef struct { Pattern p; Worked *w; } Kept;
LIST(Kept, Kepts);

/// Heights over what is round them, in steps of a 32,767th of the largest.
LIST(int16_t, Shorts);
typedef struct { float by; Shorts v; } Relief;
Relief relief_new(Mem *m, Floats over, unsigned threads);
typedef struct { double wide; Relief r; } Over;
LIST(Over, Overs);

/// A stamp put on the surface: the field, its middle, and its ways across, up and out.
typedef struct { Field f; V3 at, ways[3]; } Put;
LIST(Put, Puts);
/// Which of the scene's stamps a field's `stamp` is, known by where it lies: of hundreds each would be looked for among all, for every lot of places.
typedef struct { const Stamp *of; uint32_t is; } StampAt;
LIST(StampAt, StampAts);
/// A mark of the shape: each point's number.
typedef struct { const char *name; Floats v; } Mark;
LIST(Mark, Marks);

/// Where a place is in its board: along the grain, across it from its middle, and out of it; which board; how far from the next.
typedef struct { V3 p; uint32_t seed; float off; } Board;
LIST(Board, Boards);
/// Off a line, along it, and its side.
typedef struct { float off, along, side; } Off;
LIST(Off, Offs);

typedef struct Batch Batch;
typedef struct Scene Scene;
/// What the parts above answer, each for every place of a batch. Any may be left out: there is none of it then.
typedef struct {
    void *of;
    void (*run)(void *of, const void *what, Batch *b, const Scene *s, Floats out);
    size_t (*line)(void *of, const void *line);                                       // which of the scene's lines it is; SIZE_MAX for none
    void (*off)(void *of, size_t line, const Batch *b, Offs out);
    bool (*boards)(void *of, const Batch *b, double wide, Boards out);                // false: nothing here is joined of boards
    bool (*ends)(void *of, const Batch *b, Floats out);                               // where the grain comes out; false as above
    bool (*course)(void *of, const Batch *b, float length, float high, V2s out);      // `out` holds `flat`; false: no mason laid it
    void (*ready)(void *of, const void *what, unsigned threads);                      // asked before a painting, while no other thread waits for what it makes
} Above;

/// What every place painted shares.
struct Scene {
    Kepts worked;
    Probes probes;
    Frames frames;
    Puts stamps;
    Marks marks, sharp;            // sharp: by face, for one that ends at an edge (c/edit)
    Overs relief;
    bool tiled;                    // the picture is to repeat, every `tile` metres
    float tile;
    Above above;
    StampAts known;                // by field_known; what is not in it is looked for among all
};

/// The three points round a place and its share of each.
typedef struct { uint32_t v[3]; float w[3]; } Round;
LIST(Round, Rounds);
/// Some places of the surface next to each other, of one material. A list nothing asks for may be left empty. One thread's at
/// a time; opened once and cleared from one lot to the next, it asks for no memory after the first few.
struct Batch {
    Mem mem;
    float px;                      // metres a pixel
    uint32_t mat;
    bool turned;                   // whether `turn` is known: how the grain of the piece lies (c, s, x, y)
    float turn[4];
    V3s p, n;
    V2s flat, uv;                  // in the picture, 0 to 1, down
    Numbers part, at;              // of which part; which pixel
    Rounds of;
    Numbers face;                  // which of the mesh it lies on, where the scene has sharp marks
    struct Had *had;               // what was worked out here already
};
void batch_open(Batch *b);
void batch_clear(Batch *b);
void batch_close(Batch *b);

/// Why a field cannot be worked out for these places, or NULL: to be asked where the field, the scene or the places come from
/// outside. `field_run` stops the program at what this would have told.
const char *field_wrong(const Field *f, const Batch *b, const Scene *s);
/// Which of the scene's stamps are those of `f` and of all that is in it: told of each field that will be asked for, then put in order once.
void field_known(Mem *m, Scene *s, const Field *f);
void field_knows(Scene *s);
/// Its number at every place of a batch; `out` as long as that.
void field_run(const Field *f, Batch *b, const Scene *s, Floats out);

// ---- pattern.c, and between it and field.c
void pattern_run(const Pattern *p, Batch *b, const Scene *s, Floats out);
/// The same, or what was worked out before: here, or at the last painting of this layout.
void batch_pattern(Batch *b, const Scene *s, const Pattern *p, Floats out);
bool worked_get(Worked *w, uint32_t first, Floats out);
void worked_put(Worked *w, uint32_t first, Floats v);
/// A number for each part, 0 to 1.
void field_part(const Batch *b, const Scene *s, Floats out);
/// Rows of numbers and of places, `wide` times as long as the batch, and of flat places. `batch_rows` says how many are out, and
/// told that again `batch_give` takes back those had since.
size_t batch_rows(const Batch *b);
void batch_give(Batch *b, size_t rows);
Floats batch_row(Batch *b, size_t wide);
V3s batch_places(Batch *b, size_t wide);
V2s batch_flats(Batch *b);
/// Where each place is in boards so wide; false where nothing is joined of any.
bool batch_boards(Batch *b, const Scene *s, double wide, Boards *out);
/// `each` bytes a place that a part above keeps for this lot, known by `who` (an address of its own): what several of its fields all want,
/// such as how far the nearest seam is. `fresh`: nobody has filled it for these places yet, and the one who asks does.
void *batch_kept(Batch *b, const void *who, size_t each, bool *fresh);
/// Off a line, along it and its side at each place; false when there is no such line.
bool batch_line(Batch *b, const Scene *s, const void *line, Offs *out);
