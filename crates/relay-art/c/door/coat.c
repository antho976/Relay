// A coat on a maker's own mesh by numbers at its points, as strips with pictures: what groom(skin=) of a recipe grows for a figure (c/groom), by itself.
// Its colours are in its pictures, for a maker's mesh has no colours of points that every viewer draws.
#include "door/door.h"
#include "file/png.h"
#include "groom/cards.h"
#include "groom/own.h"
#include "groom/strip.h"

static bool fewer(const void *of, Mem *m, const Figure *f, size_t tris, Figure *out) {
    (void)of;
    Mesh few;
    if (!door_sparser(m, &f->mesh, tris, &few)) return false;
    *out = *f;
    out->mesh = few;
    return true;
}
V3s door_above(Mem *m, Mesh *s, const Bvh *over, unsigned threads) {
    groom_above(s, over, threads);
    return groom_outward(m, s);
}
/// A picture as an array of the answer.
static const char *shown(Door *d, const char *name, const Bytes *png) {
    Png p;
    Wrong w = {{0}};
    if (!png_read(d->m, png->p, png->n, true, &p, &w)) return jot_fmt(d->m, "%s", w.why);
    door_give(d, name, p.px.p, p.high, p.wide, png_channels(p.kind), 'u', 1);
    return NULL;
}
const char *door_coat(Door *d) {
    Mem *m = d->m;
    const DoorIn *in = &d->in.p[0];
    Mesh skin = in->mesh;
    Text t;
    const char *mat = jot_word(jot_get(d->req, "mat"), &t) && t.n ? jot_word_of(m, t) : "Fur", *why = NULL;
    const double tris = door_real(d, "tris", 40000.), strands = door_real(d, "strands", 0.), seed = door_real(d, "seed", 0.);
    if (!(tris >= 200. && tris <= 2e6)) return jot_fmt(m, "tris is how many triangles its strips may have, 200 to 2000000, not %g", tris);
    if (!(strands >= 0. && strands <= 2e6)) return jot_fmt(m, "strands is how many hairs it is made of, 2000000 at most, not %g", strands);
    GroomOwn numbers;
    if (!groom_own_read(m, in->raw.p, in->raw.n, "the coat", &numbers, &why)) return why;
    skin.layers.n = 0;
    Ids one = {0};
    SIZED(m, one, faces_of(&skin));
    FILL(one, 0);
    (void)mesh_give(m, &skin, "mat", BY_FACE, &(Data){.kind = OF_U32, .u32 = one});
    Figure f = {.name = "SK_Door", .mesh = skin};
    PUSH(m, f.joints, ((Joint){"root", NO_BONE, TRS_HERE}));
    PUSH(m, f.mats, "Skin");
    for (size_t i = 0; i < skin.at.n; i++) PUSH(m, f.skin, rig_whole(0));
    f.bare = &f;
    RGroomRecipe r;
    if (!groom_usual(m, "fur", &r)) return "there is no fur";
    r.mat = (Text){mat, strlen(mat)};
    r.on = (RTextOpt){0};
    r.metres.c[0] = (RRealOpt){0};
    r.tris = (RU32Opt){true, (uint32_t)tris};
    if (strands > 0.) r.strands = (RU32Opt){true, (uint32_t)strands};
    r.seed = seed >= 0. && seed < 4e9 ? (uint32_t)seed : 0;
    const GroomWith with = {.own = &numbers, .threads = d->threads};
    Groom *g = NULL;
    if (!groom_grow(m, &r, &f, &f, NULL, &with, &g, &why)) return why;
    Grooms all = {0};
    PUSH(m, all, g);
    const GroomCards c = groom_cards(m, all, &f, mat, 1., (Reals){0}, &(GroomCardsWith){NULL, fewer, d->threads, true});
    const GroomPiece *p = &AT(c.lods, 0);
    if (!p->tris.n) return "nothing grows on it: length is 0 at every point";
    V2s uv = {0};
    V3s up = {0};
    for (size_t i = 0; i < p->tris.n; i++) for (int k = 0; k < 3; k++) { const uint32_t v = AT(p->tris, i).v[k]; PUSH(m, uv, AT(p->uv, v)); PUSH(m, up, AT(p->up, v)); }
    door_give(d, "v", p->at.p, p->at.n, 1, 3, 'f', 4);
    door_give(d, "f", p->tris.p, p->tris.n, 1, 3, 'u', 4);
    door_give(d, "uv", uv.p, p->tris.n, 3, 2, 'f', 4);
    door_give(d, "n", up.p, p->tris.n, 3, 3, 'f', 4);
    static const char *const OF[] = {"color", "normal", "orm"};
    for (size_t i = 0; i < c.files.n; i++) if (AT(c.files, i).is < 3 && (why = shown(d, OF[AT(c.files, i).is], &AT(c.files, i).png))) return why;
    for (size_t i = 0; i < c.notes.n; i++) door_note(d, "wrong", AT(c.notes, i));
    jot_set(m, d->say, "strands", jot_whole(m, (int64_t)g->roots.n));
    return NULL;
}
