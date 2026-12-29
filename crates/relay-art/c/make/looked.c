// An asset given the look its recipe or its game has (c/look), once it is made and painted as it always is. Here the words of c/make and c/paint
// become those of c/look, and back.
#include "make/in.h"
#include "look/guise.h"

static void tint(void *of, const RStuffs *worn, const char *mat, V3 *color, float *rough, float *metal, V3 *glow) {
    (void)of;
    const Text name = recipe_words(mat);
    const StuffGuess g = make_guess(NULL, name);
    *color = v3(g.color[0], g.color[1], g.color[2]);
    *rough = g.rough; *metal = g.metal;
    for (size_t i = 0; i < worn->n; i++) {
        const RStuff *s = &worn->p[i];
        if (!recipe_is(s->name, mat)) continue;
        if (s->color.is) *color = v3((float)s->color.v.c[0], (float)s->color.v.c[1], (float)s->color.v.c[2]);
        if (s->rough.is) *rough = (float)s->rough.v;
        if (s->metal.is) *metal = (float)s->metal.v;
        if (s->glow.is) { const float p = (float)within(s->power.is ? s->power.v : 1., 0., 1.); *glow = v3((float)s->glow.v.c[0] * p, (float)s->glow.v.c[1] * p, (float)s->glow.v.c[2] * p); if (!s->color.is) *color = *glow; }
    }
}
static const PicIs IS[GUISE_PICS] = {[GUISE_COLOR] = PIC_COLOR, [GUISE_NORMAL] = PIC_NORMAL, [GUISE_ORM] = PIC_ORM, [GUISE_GLOW] = PIC_GLOW};
void make_guise_sheet(const Maps *x, GuiseSheet *to) {
    *to = (GuiseSheet){.material = x->material, .size = x->size};
    for (int k = 0; k < GUISE_PICS; k++) { const Bytes *b = sheet_pic(x, IS[k]); if (b) to->pic[k] = *b; }
}
/// A set of pictures in the place of `was`, with what was said of that one where there is one.
static Maps map_of(Mem *m, const GuiseSheet *s, const Maps *was, Green green, OutTo out) {
    Maps o = was ? *was : (Maps){.green = green, .out = out};
    o.others = (MapsList){0};
    o.files = (Pics){0};
    o.material = s->material;
    o.size = s->size;
    o.said.size = s->size;
    // Fine tiles are of what is real.
    o.grained = false; o.metres = o.strength = 0.f;
    if (!was) o.said.coverage = 1.f;
    float mb = 0.f;
    for (int k = 0; k < GUISE_PICS; k++) if (s->pic[k].n) { PUSH(m, o.files, ((Pic){SPOT(IS, k), s->pic[k]})); mb += (float)s->size * (float)s->size * 4.f / 3.f / 1048576.f; }
    o.said.memory_mb = mb;
    return o;
}
static Maps maps_of(Mem *m, const GuiseSheets *s, const Maps *was, Green green, OutTo out) {
    Maps o = {0};
    for (size_t i = 0; i < s->n; i++) {
        const Maps one = map_of(m, &s->p[i], was ? sheet_of(was, s->p[i].material) : NULL, green, out);
        if (i) PUSH(m, o.others, one); else o = one;
    }
    return o;
}

static void guised(Mem *m, const char *name, const Mesh *mesh, const Words *mats, const Maps *maps, const RStuffs *worn, Guised *g) {
    *g = (Guised){.name = name, .mesh = *mesh};
    for (size_t i = 0; i < mats->n; i++) PUSH(m, g->mats, mats->p[i]);
    for (size_t i = 0; i < worn->n; i++) PUSH(m, g->worn, worn->p[i]);
    if (maps && maps->material) for (size_t i = 0; i <= maps->others.n; i++) { GuiseSheet s; make_guise_sheet(i ? &maps->others.p[i - 1] : maps, &s); PUSH(m, g->sheets, s); }
}
static void back(Mem *m, const Guised *g, MakeLooked *out) {
    out->mesh = g->mesh;
    out->mats = (Words){0};
    out->worn = (RStuffs){0};
    for (size_t i = 0; i < g->mats.n; i++) PUSH(m, out->mats, g->mats.p[i]);
    for (size_t i = 0; i < g->worn.n; i++) PUSH(m, out->worn, g->worn.p[i]);
    // Finishing's marks say nothing where pictures say all; and an engine would show them.
    Data d = {.kind = OF_RGBA8};
    d.rgba = (Rgbas){0};
    SIZED(m, d.rgba, out->mesh.corners.n);
    memset(d.rgba.p, 255, d.rgba.n * sizeof *d.rgba.p);
    if (!mesh_set(m, &out->mesh, "color", BY_CORNER, &d)) give_up("a colour for each corner that is not");
}
Why make_guised(Mem *m, const RAssetRecipe *a, const char *name, const Mesh *mesh, const Words *mats, const Maps *maps, const RStuffs *worn, unsigned threads, MakeLooked *out) {
    const GuiseHelp help = {NULL, tint};
    const GuiseIs is = guise_is(a->look);
    Guised g, o;
    *out = (MakeLooked){0};
    guised(m, name, mesh, mats, maps, worn, &g);
    const char *why = guise_onto(m, a->look, &g, 1.f, &help, threads, &o);
    if (why) return make_say(m, "look(%.*s): %s", (int)a->look->kind.n, a->look->kind.p, why);
    const RTexture *t = a->texture;
    const Green green = t && t->green == RGREEN_GODOT ? GREEN_GODOT : GREEN_UNREAL;
    out->painted = o.sheets.n > 0;
    if (out->painted) out->maps = maps_of(m, &o.sheets, maps && maps->material ? maps : NULL, green, OUT_BOTH);
    // Farther away: made anew where that is a form of its own, else thinned; and past the first without the line round it.
    float share_[4]; bool again;
    const size_t n = guise_shares(is, faces_of(&o.mesh), share_, &again);
    size_t last = faces_of(&o.mesh);
    for (size_t i = 0; i < n; i++) {
        Guised far = o;
        if (again) { if (guise_onto(m, a->look, &g, SPOT(share_, i), &help, threads, &far)) break; }
        else {
            const size_t many = (size_t)((float)faces_of(&o.mesh) * SPOT(share_, i));
            Mesh less;
            if (solid_fewer(m, &o.mesh, many > 4 ? many : 4, 0.f, &less)) break;
            far.mesh = less;
        }
        if (last * 4 < faces_of(&far.mesh) * 5) continue;
        last = faces_of(&far.mesh);
        guise_dressed(m, a->look, &far);
        if (!i) guise_inked(m, a->look, &far, threads);
        MakeLooked one = {0};
        back(m, &far, &one);
        PUSH(m, out->far, ((MakeFar){one.mesh, one.mats, one.worn}));
    }
    out->bare = o.mesh;
    guise_dressed(m, a->look, &o);
    guise_inked(m, a->look, &o, threads);
    back(m, &o, out);
    return NULL;
}
