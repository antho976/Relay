// What the stuffs of a style look like: one tile each, laid over every piece by its own metres, so that a whole level has five pictures and not five hundred.
#include "kit/in.h"
#undef IS
#include "room/coats.h"

typedef struct { const char *style, *stuff, *like, *kind; const char *color, *other; double metres, wear, dirt, age; float rough; } Said;
static const Said SAID[] = {
    {"castle", "Stone", "stone", "limestone", "#978e7c", "#857b69", 1., 0.35, 0.45, 0.50, 0.f}, {"castle", "Mortar", "plaster", NULL, "#8d8574", NULL, 0.5, 0.3, 0.7, 0.8, 0.94f}, {"castle", "Slate", "slate", NULL, "#55585a", "#66635e", 1., 0.3, 0.35, 0.6, 0.f},
    {"castle", "Wood", "wood", "oak", "#5d4630", "#7a6348", 1., 0.4, 0.45, 0.7, 0.f}, {"castle", "Iron", "iron", NULL, "#35332f", NULL, 0.5, 0.35, 0.4, 0.55, 0.f},
    {"station", "Hull", "paint", NULL, "#c3c6c4", "#b4b8b8", 1., 0.22, 0.30, 0.25, 0.f}, {"station", "Frame", "steel", "brushed", "#50555b", "#5d6268", 1., 0.45, 0.35, 0.2, 0.42f}, {"station", "Deck", "steel", "plate", "#5b5f62", "#6b6e6f", 1., 0.6, 0.5, 0.3, 0.52f},
    {"station", "Accent", "paint", NULL, "#d0701c", NULL, 1., 0.45, 0.35, 0.3, 0.f}, {"station", "Steel", "steel", "plate", "#8b8f92", NULL, 0.5, 0.4, 0.2, 0.2, 0.34f},
    {"townhouse", "Plaster", "plaster", NULL, "#d6c6a3", NULL, 1., 0.35, 0.40, 0.6, 0.f}, {"townhouse", "Beam", "wood", "oak", "#4a3525", "#65492f", 1., 0.35, 0.4, 0.75, 0.f}, {"townhouse", "Stone", "stone", "sandstone", "#998869", "#897f6c", 1., 0.3, 0.45, 0.7, 0.f},
    {"townhouse", "Mortar", "plaster", NULL, "#847a66", NULL, 0.5, 0.3, 0.7, 0.8, 0.94f}, {"townhouse", "Tile", "clay", NULL, "#8f4a32", "#7a4230", 1., 0.3, 0.45, 0.7, 0.f}, {"townhouse", "Wood", "wood", "oak", "#7d5a3a", "#94714c", 1., 0.45, 0.35, 0.5, 0.f},
    {"townhouse", "Paint", "paint", NULL, "#3f5a4d", NULL, 0.5, 0.4, 0.35, 0.6, 0.f}, {"townhouse", "Iron", "iron", NULL, "#2f2d2b", NULL, 0.5, 0.3, 0.3, 0.4, 0.f}};

bool snap_look(Mem *m, const RSnap *s, const char *stuff, const RD3Opt *color, SnapLook *out) {
    *out = (SnapLook){.metres = s->size.c[0] / most(round(s->size.c[0] / 2.), 1.)};
    out->stuff.name = recipe_words(stuff);
    if (!strcmp(stuff, "Glass")) {
        bool lit = IS(s->style, "station");
        out->stuff.color = color && color->is ? *color : (RD3Opt){true, lit ? d3(0.86, 0.94, 0.97) : d3(0.86, 0.90, 0.84)};
        out->stuff.rough = FLOAT_OF(lit ? 0.03 : 0.09); out->stuff.glass = 1.; out->stuff.ior = FLOAT_OF(1.5); out->stuff.depth = FLOAT_OF(0.);
        return true;
    }
    if (!strcmp(stuff, "Light")) {
        out->stuff.color = (RD3Opt){true, d3(0.8, 0.8, 0.8)}; out->stuff.rough = FLOAT_OF(0.4);
        out->stuff.glow = color && color->is ? *color : (RD3Opt){true, d3(0.72, 0.90, 1.)}; out->stuff.power = FLOAT_OF(5.);
        return true;
    }
    size_t i = 0;
    while (i < sizeof SAID / sizeof *SAID && !(IS(s->style, SAID[i].style) && !strcmp(stuff, SAID[i].stuff))) i++;
    if (i == sizeof SAID / sizeof *SAID) return false;
    const Said *a = &SAID[i]; MatsLook k = mats_usual(); D3 c = color && color->is ? color->v : C(a->color); double years = (s->age + 0.15) / 0.5;
    k.color = (RD3Opt){true, c}; k.wear = least(a->wear * years, 1.); k.dirt = least(a->dirt * years, 1.); k.age = least(a->age * years, 1.); k.seed = (uint32_t)(s->seed % 1000) * 7 + (uint32_t)i;
    if (a->kind) k.kind = (RTextOpt){true, recipe_words(a->kind)};
    if (a->rough > 0.f) k.rough = FLOAT_OF((double)a->rough);
    if (!strcmp(a->like, "wood")) k.boards = FLOAT_OF(0.);
    if (!strcmp(a->like, "stone")) k.moss = FLOAT_OF(0.12 * s->age);
    if (!mats_made(m, recipe_words(a->like), &k, &out->coats)) return false;
    out->tiled = true; out->metres *= a->metres;
    // From one stone, tile or board to the next.
    if (a->other) { D3 o = C(a->other), was = C(a->color); for (int x = 0; x < 3; x++) o.c[x] = within(o.c[x] * c.c[x] / most(was.c[x], 1e-3), 0., 1.); out->stuff.other = (RD3Opt){true, o}; }
    return true;
}
