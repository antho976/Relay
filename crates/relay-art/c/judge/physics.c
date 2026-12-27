// What physics.h says of a clip, by itself: its names cannot stand beside all the others' that clip.c needs.
#include "physics/physics.h"

const struct PhSaid *judge_physics(const Clip *c, const Words **notes);
const struct PhSaid *judge_physics(const Clip *c, const Words **notes) {
    if (!c->physics || !c->physics->more) return NULL;
    const PhSaid *s = c->physics->more;
    *notes = &s->notes;
    return (const void *)s;
}
