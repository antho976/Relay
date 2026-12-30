// Pictures of a figure: standing, and a strip of a clip's frames at one scale, since a move cannot be judged from one still. The floor is
// drawn, and on asking the bones and the paths they take. The C of src/rig/film.rs, to the last bit of each pixel.
//
//   ReelSight v; if (!reel_sight("side", &v)) ..;
//   ViewSheet s = reel_strip(m, f, clip, &(ReelAsk){.views = {&v, 1, 1}, .cell = 480, .times = times}, threads);
//
// A film is `reel_strip` a frame each, its sheets put into c/view/film.h's; what starts ffmpeg is there (`film_words`, `film_run`).
#pragma once
#include "motion/move.h"
#include "view/view.h"

/// REEL_BONES: the body faint, its bones drawn over it. REEL_WEIGHTS: each point in the colours of the bones that hold it, mixed as they are.
typedef enum { REEL_MATERIALS, REEL_WEIGHTS, REEL_BONES } ReelPaint;
typedef enum { REEL_FRONT, REEL_SIDE, REEL_TOP, REEL_SOLID } ReelIs;
typedef struct { ReelIs is; float turn, tilt; } ReelSight;
LIST(ReelSight, ReelSights);
/// The far end of what a trail's bone holds, from the bone that carries it: its way is drawn as a band. `end`: the far end of a part of the body itself,
/// a toe or a tail's, whose own way is the trail instead of its joint's.
typedef struct { bool is; size_t bone; V3 at; bool end; } ReelTip;
LIST(ReelTip, ReelTips);
typedef struct {
    ReelPaint paint;
    ReelSights views;
    uint32_t cell;               // pixels of one picture's longer side
    Floats times;
    Ats trails;                  // bones whose way through the whole clip is drawn on the flat views, with a dot a frame: close together is slow
    bool follow;                 // keep the body in the middle where it travels
    const Ats *only;             // of the bones only these; NULL for all
    ReelTips tips;               // one for each trail, or fewer
    bool onion;                  // all the times in one picture, the last solid and those before it fainter the older they are
    bool close; size_t near; float reach;        // close up: only what is so near a bone, in metres; 0: as far as what it carries goes
    const V3 *spot;              // close up, round this place of the figure's space instead of a bone, `reach` to each side; no time is written on it
    float open;                  // how many seconds the lens is open: what moves meanwhile is blurred
} ReelAsk;

/// The view named, or three-quarter from so many degrees, or how far round and how high: "60/-30" from below.
bool reel_sight(const char *name, ReelSight *out);
/// The strip: a column a time, a row a view. `c` NULL, or of no frames: as it stands.
ViewSheet reel_strip(Mem *m, const Figure *f, const Clip *c, const ReelAsk *ask, unsigned threads);
/// Of each place two small pictures side by side, at rest and at a frame of the clip, a ring round it, numbered from 1. from: which way that skin looks.
typedef struct { size_t frame; V3 rest, now, from; float reach; } ReelShot;
ViewSheet reel_bent(Mem *m, const Figure *f, const Clip *c, const ReelShot *shots, size_t n, uint32_t cell, unsigned threads);
