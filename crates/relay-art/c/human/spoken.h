// The names of those shapes (speak.h) for who moves a face and makes none.
#pragma once
#include <stdbool.h>

enum { SPEAK_SHAPES = 53, SPEAK_RECORDED = 52 };
extern const char *const speak_NAMES[SPEAK_SHAPES];                 // in the order of a Live Link Face file
int speak_shape(const char *name);                                  // which one a name is, -1 for none
int speak_twin(int shape);                                          // the same of the other side; itself for one of both
/// Those that together are one of the nine old shapes (blink, smile_l ..), by their place: NULL after the last, and for what is none of them.
const char *speak_also(const char *old, int k);
/// How far a shape turns the ball of an eye when it is whole, in degrees: to the body's left, and up. The lids alone would follow nothing where
/// a game plays a recorded face by its shapes. False: it is no shape of a look, or of the other eye.
bool speak_look(int shape, bool left, float *yaw, float *up);
