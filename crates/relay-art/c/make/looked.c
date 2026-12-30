// An asset given the look its recipe or its game has (c/look), once it is made and painted as it always is. Here the words of c/make and c/paint
// become those of c/look, and back.
#include "make/in.h"
#include "look/guise.h"
#include "make/figure.h"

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
    // What was said of how fine it is painted was of what is real; how light it is, is told anew.
    o.said.notes = (Words){0};
    guise_light(&s->pic[GUISE_COLOR], &o.said.mean, &o.said.dark, &o.said.light);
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
void make_untinted(Mem *m, Mesh *mesh, const Words *mats, const RStuffs *worn) {
    Data d = {.kind = OF_RGBA8};
    d.rgba = (Rgbas){0};
    SIZED(m, d.rgba, mesh->corners.n);
    memset(d.rgba.p, 255, d.rgba.n * sizeof *d.rgba.p);
    // Combed hair has its second colour there, painted or not.
    const Layer *was = mesh_layer(mesh, "color"), *slot = mesh_layer(mesh, "mat");
    const bool there = was && was->data.kind == OF_RGBA8 && was->data.rgba.n == d.rgba.n && slot && slot->data.kind == OF_U32 && slot->data.u32.n == faces_of(mesh);
    for (size_t k = 0; there && k < mats->n; k++) {
        bool hair = false;
        for (size_t i = 0; i < worn->n && !hair; i++) hair = worn->p[i].combed && worn->p[i].other.is && recipe_is(worn->p[i].name, mats->p[k]);
        for (size_t f = 0; hair && f < faces_of(mesh); f++) if (AT(slot->data.u32, f) == k) for (uint32_t c = AT(mesh->from, f); c < AT(mesh->from, f + 1); c++) AT(d.rgba, c) = AT(was->data.rgba, c);
    }
    if (!mesh_set(m, mesh, "color", BY_CORNER, &d)) give_up("a colour for each corner that is not");
}
static void back(Mem *m, const Guised *g, MakeLooked *out) {
    out->mesh = g->mesh;
    out->mats = (Words){0};
    out->worn = (RStuffs){0};
    for (size_t i = 0; i < g->mats.n; i++) PUSH(m, out->mats, g->mats.p[i]);
    for (size_t i = 0; i < g->worn.n; i++) PUSH(m, out->worn, g->worn.p[i]);
    // Finishing's marks say nothing where pictures say all; and an engine would show them.
    make_untinted(m, &out->mesh, &out->mats, &out->worn);
}
/// What a state wears by itself. States of one thing share its pictures; a look that draws each anew (all but those with one palette for a game) makes
/// others for each, and two sets under one name are one set to an engine.
static const char *own_name(Mem *m, const char *is, const char *whole, const char *own) {
    const size_t n = strlen(whole);
    return !strncmp(is, "M_", 2) && !strncmp(is + 2, whole, n) && (!is[2 + n] || is[2 + n] == '_') ? make_say(m, "M_%s%s", own, is + 2 + n) : is;
}
static void parted(Mem *m, const RAssetRecipe *a, const char *name, Guised *g, Maps *maps) {
    const char *whole = sheet_bare(make_word(m, make_dressed_as(a))), *own = sheet_bare(name);
    if (!strcmp(whole, own)) return;
    for (size_t i = 0; i < g->mats.n; i++) g->mats.p[i] = own_name(m, g->mats.p[i], whole, own);
    for (size_t i = 0; i < g->worn.n; i++) g->worn.p[i].name = recipe_words(own_name(m, make_word(m, g->worn.p[i].name), whole, own));
    for (size_t i = 0; i < g->sheets.n; i++) g->sheets.p[i].material = own_name(m, g->sheets.p[i].material, whole, own);
    MapsList others = {0};
    for (size_t i = 0; i < maps->others.n; i++) { Maps one = maps->others.p[i]; one.material = own_name(m, one.material, whole, own); PUSH(m, others, one); }
    maps->others = others;
    if (maps->material) maps->material = own_name(m, maps->material, whole, own);
}
/// Lists of its own for what is about to be dressed and inked: both put more onto them, and those of `was` stay as they are.
static Guised by_itself(Mem *m, const Guised *was) {
    Guised o = *was;
    o.mats = (GuiseWords){0}; o.worn = (RStuffs){0};
    for (size_t i = 0; i < was->mats.n; i++) PUSH(m, o.mats, was->mats.p[i]);
    for (size_t i = 0; i < was->worn.n; i++) PUSH(m, o.worn, was->worn.p[i]);
    return o;
}
static Why thin_plain(void *of, Mem *m, const Mesh *mesh, size_t tris, Mesh *out) { (void)of; return solid_fewer(m, mesh, tris, 0.f, out); }
Why make_guised(Mem *m, const RAssetRecipe *a, const char *name, const Mesh *mesh, const Words *mats, const Maps *painted, const RStuffs *worn, unsigned threads, MakeLooked *out) {
    const GuiseHelp help = {&make_stuffs, guise_tint};
    const GuiseIs is = guise_is(a->look);
    Guised g, o;
    *out = (MakeLooked){0};
    Maps of = painted ? *painted : (Maps){0};
    const Maps *maps = painted ? &of : NULL;
    guised(m, name, mesh, mats, maps, worn, &g);
    if (a->stage && !guise_swatched(is)) parted(m, a, name, &g, &of);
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
            if (!solid_sound(m, &o.mesh, many > 4 ? many : 4, last * 4 / 5, thin_plain, NULL, make_kinds(m, a, &o.mesh), threads, &less)) continue;
            far.mesh = less;
        }
        // One made anew has not been seen by `solid_sound`.
        if (again && make_lost_much(m, a, &o.mesh, &far.mesh, threads)) continue;
        if (last * 4 < faces_of(&far.mesh) * 5) continue;
        last = faces_of(&far.mesh);
        far = by_itself(m, &far);
        guise_dressed(m, a->look, &far);
        if (!i) guise_inked(m, a->look, &far, threads);
        MakeLooked one = {0};
        back(m, &far, &one);
        PUSH(m, out->far, ((MakeFar){one.mesh, one.mats, one.worn}));
    }
    out->bare = mesh_copy(m, &o.mesh);          // the ink's faces go onto the lists of `o`, which move as they grow
    guise_dressed(m, a->look, &o);
    guise_inked(m, a->look, &o, threads);
    back(m, &o, out);
    return NULL;
}
/// The pictures of a figure in a look, for FigAsk.
void make_guise_maps(void *of, Mem *m, const GuiseSheets *s, const FigMaps *was, bool godot, FigMaps *out) {
    (void)of;
    Maps had = {0};
    for (size_t i = 0; i < was->n; i++) if (was->p[i].made) { if (!had.material) had = *was->p[i].made; else PUSH(m, had.others, *was->p[i].made); }
    const Maps all = maps_of(m, s, had.material ? &had : NULL, godot ? GREEN_GODOT : GREEN_UNREAL, OUT_BOTH);
    make_figure_maps(m, &all, out, 1);
}
/// A picture that repeats, in its game's look; as it was where the look has nothing to say of it.
void make_guise_tile(Mem *m, const RTile *x, unsigned threads, Maps *io) {
    if (!x->look) return;
    GuiseSheet s;
    make_guise_sheet(io, &s);
    if (guise_tile(m, x->look, &s, x->metres, threads)) return;
    const bool painted = guise_is(x->look) == GUISE_PAINTED || guise_is(x->look) == GUISE_TOON || guise_is(x->look) == GUISE_RETRO;
    if (painted) *io = map_of(m, &s, io, io->green, io->out);
}
