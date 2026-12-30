// Hair handed to a picture (render/hair.h).
#include "groom/tress.h"

static MaybeV3 maybe(RV3Opt v) { return (MaybeV3){v.is, v.v}; }
HairLook groom_hair_look(const RLook *l) {
    return (HairLook){.color = l->color, .root = maybe(l->root), .tip = maybe(l->tip), .streak = {l->streak.is, l->streak.v.a}, .streaks = l->streak.v.b, .gray = l->gray,
        .glow = {l->glow.is, l->glow.v.a}, .glows = l->glow.v.b, .wet = l->wet, .shine = l->shine, .vary = l->vary, .banded = l->banded};
}
Tress groom_tress(const GroomLines *l) {
    return (Tress){.points = l->s.n, .at = l->s.at, .wide = l->s.wide, .which = l->s.which, .lock = l->lock, .look = groom_hair_look(l->look), .tones = l->tones, .tips = l->tips, .seed = l->seed, .thin = l->thin};
}
