// One thing in several states: whole, hurt, broken, ruined; built step by step; under snow, under fallen leaves; open; half full, empty. Each state is
// made of the whole one as it was finished and painted, so all of them stand in one place, turn about one point and wear the same pictures.
//
//   StagesOf of = {.whole = &finished, .mats = .., .parts = .., .inner = ..}; StagesHow how = {.kind = STAGES_DAMAGE, .step = 2, ..};
//   StagesBits bits; StagesMoves moves;
//   if (!stages_bits(&mem, &of, &how, &bits)) { stages_falls(&mem, &of, &how, &bits, &moves); Mesh m = stages_seen(&mem, &of, &how, &bits, &moves); }
//
// The same bits, moved in the same way, are the clip in which it happens (fall.c, clip.c), so its last picture is the last state.
#pragma once
#include "mesh/mesh.h"

typedef enum { STAGES_DAMAGE, STAGES_BUILD, STAGES_AGE, STAGES_FIRE, STAGES_SEASON, STAGES_OPEN, STAGES_FILL, STAGES_KINDS } StagesKind;
enum { STAGES_MOST = 8, STAGES_STAYS = 255 };
/// What a kind is called, the states it goes through after the whole one, and which of them wears the whole one's pictures.
typedef struct { const char *name, *words[4]; bool own[4]; bool moves; } StagesWord;
extern const StagesWord stages_words[STAGES_KINDS];

typedef struct { const char *const *p; size_t n; } StagesNames;
typedef struct {
    StagesKind kind;
    uint32_t step, steps;           // 1 is the first after the whole one (of what is built: the first there is), `steps` the last
    uint64_t seed;
    double much, rubble;            // times the usual
    D3 at, axis, slide; double turn;        // what opens: about a line, or along
} StagesHow;
typedef struct {
    const Mesh *whole;              // triangles, with corner "uv" and "normal", face "mat" and "part"
    StagesNames mats, parts;        // its slots; and what the recipe calls the material of each part
    Ids inner;                      // of each part the slot of what a break of it shows
    Flags what;                     // of each part whether it is the one that opens, or what is in the thing
    uint32_t more;                  // the slot of what is laid on it or put round it: snow, moss, poles and boards; UINT32_MAX: none
    unsigned threads;
} StagesOf;

/// One piece of it, where it is in the whole. `when`: the step it goes at (or comes at, of what is built); STAGES_STAYS: never.
typedef enum { STAGES_MASS, STAGES_WOOD, STAGES_PANE, STAGES_METAL, STAGES_SOFT } StagesStuff;
typedef struct { Mesh mesh; V3 lo, hi; uint32_t when, until; StagesStuff is; bool dust; } StagesBit;       // until: the step it is taken away again at, 0 never; dust: too small to follow
LIST(StagesBit, StagesBitList);
/// `still`: after each step what stands as it did, one closed body where it was one; [0] all of it (of what is built: nothing).
/// `metal`: the same of what is metal, which bends: each step's own shape of it, and none of it in `still`.
typedef struct { StagesBitList all; Mesh still[STAGES_MOST + 2], metal[STAGES_MOST + 2]; V3 lo, hi; double size; } StagesBits;
/// Where a piece is, as how far it went and turned about the middle of its box; `size` 0: not there.
typedef struct { D3 x; double q[4], size; } StagesPose;
LIST(StagesPose, StagesPoses);
/// `poses`: of each frame each bit's; `ends`: the frame each step has come to rest at, [0] the first.
typedef struct { double fps; size_t bits, frames; StagesPoses poses; size_t ends[STAGES_MOST + 2]; } StagesMoves;

typedef const char *StagesWhy;                  // NULL: nothing is wrong; words that never go: stages_kept hands them on when the work they came of may be gone
// ---- kept.c
/// What `make` makes for the last step, made once for all who ask with the same thing and the same words. The moves of an earlier step end at its `ends`.
StagesWhy stages_kept(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits, StagesMoves *moves, StagesWhy (*make)(Mem *, const StagesOf *, const StagesHow *, StagesBits *, StagesMoves *));
// ---- cut.c
StagesWhy stages_bits(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *out);
// ---- shells.c
StagesStuff stages_stuff(const char *mat);
typedef struct { uint32_t from, n; V3 lo, hi; uint32_t part, slot; } StagesShell;      // its faces: `n` in `faces` from `from` on
LIST(StagesShell, StagesShells);
typedef struct { StagesShells all; Ids faces; } StagesLot;
StagesLot stages_shells(Mem *m, const Mesh *of);
/// These faces as a mesh of their own. `used`: as long as the whole has points, all UINT32_MAX, and so again afterwards.
Mesh stages_shell(Mem *m, const Mesh *of, const uint32_t *faces, size_t n, Ids *used);
/// Which of some boxes stand on the ground, or on or against one that does. Those that hung free in `was` do so still (NULL: nothing did).
Flags stages_held(Mem *m, const Box3 *of, size_t n, const Flags *there, float ground, float near);
// ---- dust.c
/// Adds what is strewn about at each step, already where it lies.
void stages_dust(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits);
// ---- site.c
/// Adds what stands round a building until it is done.
void stages_site(Mem *m, const StagesOf *of, const StagesHow *how, StagesBits *bits);
// ---- lying.c
/// Snow, fallen leaves or moss on `of->whole`, added to `to`.
void stages_lying(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, Mesh *to);
// ---- fall.c
void stages_falls(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, StagesMoves *out);
// ---- bent.c
/// `metal` as it is after `step`, dented and crushed; its places in the space of the whole one, whose box is `lo` to `hi`.
Mesh stages_bent(Mem *m, const Mesh *metal, const StagesHow *how, uint32_t step, const V3 *lo, const V3 *hi);
// ---- seen.c
Mesh stages_posed(Mem *m, const StagesBit *b, const StagesPose *at);
/// The state as one mesh, not finished: "uv", "mat", "part", "wear", "rand".
Mesh stages_seen(Mem *m, const StagesOf *of, const StagesHow *how, const StagesBits *bits, const StagesMoves *moves);
