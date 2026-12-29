// A head with nothing on its front: human(without=["face"]).
#pragma once
#include "rig/rig.h"

/// The front of a head, from under the jaw to over the brow and from ear to ear, as one even curve, sunk into the skin along its edge. What
/// of `skin` lies under it is taken away. `held`: the points of `skin` that go with the head's bone, `at`:
/// where that is; `tall`: how tall the body is, of a man of 1.8 m. False: there is no head to lay it on.
bool fig_blank(Mem *m, Mesh *skin, Flags held, V3 at, float tall, uint32_t mat, unsigned threads, Mesh *out);
