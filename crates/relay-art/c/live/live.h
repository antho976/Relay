// Light that changes as time goes: a tube that flickers, a lamp that blinks, a warning that flashes twice, a core that swells and falls, or by steps
// of one's own. One rule for all who show it: the pictures and films here, and the few lines for a game that are written from it (godot/).
#pragma once
#include "base/vec.h"

typedef enum { LIVE_NONE, LIVE_BLINK, LIVE_STROBE, LIVE_PULSE, LIVE_FLICKER, LIVE_STEPS, LIVE_HOWS } LiveHow;
enum { LIVE_MOST = 8 };
/// `every`: seconds a round; `late`: how far on it is at the start, so that two take turns; LIVE_STEPS: from `at` seconds into the round it is `much` as bright.
typedef struct { LiveHow how; float every, late; uint32_t n; float at[LIVE_MOST], much[LIVE_MOST]; } Live;

extern const char *const live_WORDS[LIVE_HOWS];
LiveHow live_how(const char *p, size_t n);
/// Seconds a round takes where nobody says.
float live_every(LiveHow how);
/// How bright it is then, 0 to 1 and by steps what they say; 1 for what does not change. At its start it is on.
float live_now(const Live *l, double t);
