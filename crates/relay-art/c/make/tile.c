// A tile of a recipe painted, or its sheet of marks: what `tex.tile` and `tex.decal` come to, for whoever builds, looks at or exports one.
#include "make/in.h"
#include "decal/decal.h"

bool make_tile(MakeTool *t, Mem *m, Mem *own, const RTile *x, const char *name, uint32_t most_, Maps *out) {
    const TileAsk a = {.name = name, .size = most_ && most_ < x->size ? most_ : x->size, .metres = x->metres, .coats = stuff_coats(own, &x->layers, &t->kit), .green = x->green == RGREEN_GODOT ? GREEN_GODOT : GREEN_UNREAL, .out = (OutTo)x->out};
    const SheetWith with = {.stuffs = &t->stuffs, .kept = t->kept, .threads = t->threads};
    const RDecal *d = x->decal;
    if (!d) return sheet_tile(m, &a, &with, out);
    const DecalKind *k = decal_kind(make_word(own, d->kind));
    if (!k) give_up("a sheet of marks of a kind there is not");
    DecalAsk ask = {.name = name, .kind = k, .like = d->like.is ? make_word(own, d->like.v) : NULL, .n = d->n, .size = a.size, .seed = d->seed, .wide = d->wide, .tall = d->tall, .age = d->age, .wet = d->wet.is ? d->wet.v : -1., .colored = d->color.is, .color = d->color.v,
        .mat = x->layers.n ? &a : NULL, .green = a.green, .out = a.out, .serif = {make_fonts.serif.p, make_fonts.serif.n}, .sans = {make_fonts.sans.p, make_fonts.sans.n}};
    for (size_t i = 0; i < d->text.n; i++) PUSH(own, ask.text, make_word(own, d->text.p[i]));
    const bool ok = decal_sheet(m, &ask, &with, out);
    out->over = true;
    return ok;
}
