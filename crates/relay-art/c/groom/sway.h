// Hair that swings: what hangs of it goes by a few lines of bones, moved through every clip by what moves ropes. The guides hang on those bones, so
// strands and strips follow by the same weights. The C of src/groom/sway.rs, to the last bit.
//
//   GroomSwayed s;
//   if (groom_swayed(m, f, &(GroomFall){..}, threads, &s, &why)) groom_swayed_onto(m, &s, f);       // and onto its sparser versions
//
// What falls is not hair's own: rig/'s swing::wall, veil::guarded, swing::line_of and swing::swung are handed in as one call.
#pragma once
#include "groom/groom.h"

/// A line of bones: the middle of the guides that go by it, and how thick what goes by it is, at each of its ends. holder: the bone it hangs on.
typedef struct { V3s nodes; Floats thick; uint16_t holder; const char *kind; RSwing swing; } GroomRow;
LIST(GroomRow, GroomRows);
typedef struct { V3 at; float free_; } GroomFree;                 // a place of a line, and how far it may come from there
LIST(GroomFree, GroomFrees);
LIST(Poses, PosesList);
LIST(Hangs, HangsList);
/// What the clips of a figure make of its hair: bones after those it had, their poses clip by clip, and of each groom where its guides hang on other
/// bones than before, empty where they do not.
typedef struct { Joints joints; PosesList clips; ChainOfs chains; Swungs swung; HangsList hang; } GroomSwayed;
/// Lets the lines fall through the clips of `f`: `under` is what they may lie on, `all` where they can come. It gives joints, clips, chains and swung.
typedef struct { const void *of; bool (*fall)(const void *of, Mem *m, const Figure *f, const Figure *under, GroomFrees all, GroomRows rows, GroomSwayed *out, const char **why); } GroomFall;

/// The two lines a guide goes by, and how much by each; is: false where it lies on the head.
typedef struct { bool is; uint16_t line[2]; float much[2]; } GroomBy;
LIST(GroomBy, GroomBys);
/// Lines of bones through what hangs of it, and by which of them each guide goes.
GroomRows groom_rows(Mem *m, const Groom *g, GroomBys *by);
bool groom_swayed(Mem *m, const Figure *f, const GroomFall *fall, unsigned threads, GroomSwayed *out, const char **why);
/// Puts the bones in a figure or a sparser version of it, whose own lists lie in `m` and grow.
void groom_swayed_onto(Mem *m, const GroomSwayed *s, Figure *f);
