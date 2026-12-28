// A picture given to the graphics card (gpu/gpu.h): what draw.c has set up for it, told as lists, metered and drawn there; and who drew it, in
// words. The C of `by_card` and `drawn_by` of src/render/draw.rs.
#pragma once
#include "ask/draw.h"
#include "gpu/gpu.h"
#include "render/far.h"
#include "render/volume.h"

/// All that lies in it has to stay until the picture is done. `strands`: whether hair is drawn by the strand; `parts`: of them (hair_combs).
typedef struct {
    const DrawKit *kit;
    const Ask *ask;
    const Moments *moments;
    float least;
    bool strands;
    const Air *air;                      // its lamps done, not lit
    const Hair *hair;                    // or NULL
    HairParts parts;
    const FxGlows *glows;                // or NULL; not lit
    const Lamps *lights;
    const World *world;
    Catch catch_;
    const Weather *weather;              // or NULL
    const Plate *plate;                  // the sky as `eye` has it, where there is weather
    const Sprays *sprays;
    const Eye *eye, *whole;              // that of the part that is drawn, and that of all of it
    const Shot *quick;                   // the small one that is metered
    const MeterLook *look;               // or NULL: not metered yet
    double until;
    float lowest, span[2], time, open;
    V3 mid;
    float r;
    const MoodFires *burn;
} CardAsk;
typedef struct { uint64_t key; bool is; Mote mote; } CardMote;
LIST(CardMote, CardMotes);
typedef struct { GpuDone done; MeterLook look; CardMotes motes; } CardDrawn;
/// False: `no` says what for, "" where it was not to be asked, and the processor's turn it is.
bool draw_by_card(Mem *m, const CardAsk *a, CardDrawn *out, const char **no);
/// What the card said of one that hangs in the air: `of` is a CardDrawn's `motes`. As mood_over wants it.
bool draw_card_sees(const void *of, const Hangs *h, Mote *out);
/// Who drew them: `by_hand` says of each picture why it was not the card, or NULL.
const char *draw_who(Mem *m, const char *const *by_hand, size_t n);
/// draw.c: how a picture is taken, `more` stops lighter than was asked.
Shot draw_shot(const Ask *a, MeterLook more, double until);
