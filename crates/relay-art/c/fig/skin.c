// A figure's body with its pictures: `painted` and `muscled` of src/engine.rs. What lies on its skin is found on the finished body, then all is painted
// at once by c/paint (`FigNeeds.paint`).
#include "stuff/said.h"
#include "fig/skin.h"
#include "fig/taut.h"
#include "fig/people.h"
#include "fig/say.h"
#include "hide/coats.h"
#include "graft/graft.h"
#include "mats/mats.h"
#include "stuff/looks.h"
#include "call/figure.h"
#include "human/make.h"
#include "file/json.h"
#include "other/blake3/blake3.h"

#define KEPT(m, T, x) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof *new_); *new_ = (x); new_; })
static const Ids *u32s(const Mesh *mesh, const char *name) { const Layer *l = mesh_layer(mesh, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
static uint32_t at_or(const Ids *l, size_t i, uint32_t other) { return l && i < l->n ? l->p[i] : other; }
static bool named(const Words *all, const char *w) { for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i], w)) return true; return false; }
static size_t slot_of(const Words *all, const char *w) { for (size_t i = 0; i < all->n; i++) if (!strcmp(all->p[i], w)) return i; return SIZE_MAX; }
static void without(Mesh *mesh, const char *name) { size_t k = 0; for (size_t i = 0; i < mesh->layers.n; i++) if (strcmp(mesh->layers.p[i].name, name)) mesh->layers.p[k++] = mesh->layers.p[i]; mesh->layers.n = k; }

static const char *joined(Mem *m, const Words *all) { const char *o = ""; for (size_t i = 0; i < all->n; i++) o = rig_words(m, i ? "%s, %s" : "%s%s", o, all->p[i]); return o; }

// ---- a person, by plain numbers
typedef struct { const char *kind; HideOwn own[18]; } BruteHide;
static const BruteHide BRUTES[3] = {
    {"ogre", {{"blotches", "all", 0.12}, {"pale", "belly", 0.25}, {"warts", "back", 0.45}, {"warts", "shoulders", 0.5}, {"warts", "forearms", 0.35}, {"moles", "all", 0.6}, {"spots", "all", 0.5}, {"cords", "neck", 0.8}, {"sag", "belly", 0.5},
        {"sag", "elbows", 0.6}, {"sag", "knees", 0.6}, {"veins", "forearms", 0.7}, {"veins", "hands", 0.7}, {"veins", "scalp", 0.4}, {"pale", "knuckles", 0.8}, {"bruises", "all", 0.5}, {"scar", "chest", 0.8}, {"scar", "shoulders", 0.8}}},
    {"troll", {{"bumps", "back", 0.6}, {"bumps", "shoulders", 0.6}, {"warts", "all", 0.55}, {"pits", "back", 0.5}, {"spots", "all", 0.8}, {"blotches", "all", 0.2}, {"cords", "neck", 0.9}, {"sag", "belly", 0.7}, {"sag", "elbows", 0.8},
        {"sag", "knees", 0.8}, {"veins", "forearms", 0.9}, {"veins", "hands", 0.8}, {"pale", "knuckles", 0.7}, {"bruises", "all", 0.4}, {"scar", "back", 0.8}}},
    {"orc", {{"bumps", "shoulders", 0.45}, {"bumps", "back", 0.45}, {"blotches", "all", 0.2}, {"blotches", "joints", 0.7}, {"spots", "all", 0.5}, {"moles", "all", 0.4}, {"warts", "back", 0.25}, {"cords", "neck", 0.8}, {"veins", "forearms", 0.9},
        {"veins", "hands", 0.7}, {"veins", "scalp", 0.4}, {"pale", "knuckles", 0.7}, {"sag", "elbows", 0.5}, {"sag", "knees", 0.5}, {"scar", "cheeks", 0.9}, {"scar", "chest", 1.0}, {"scar", "shoulders", 0.9}, {"scar", "forearms", 0.8}}}};
static const HidePerson *person(Mem *m, const RHumanRecipe *who, unsigned threads) {
    HumanRecipe h = fig_told(m, who); HidePerson p = {.brute = brute_of(h.kind) != NULL, .age = h.age, .weight = h.weight, .muscle = h.muscle, .masc = h.masc}; SkelBones b = {0}; const char *why;
    for (size_t i = 0; i < 3; i++) if (!strcmp(BRUTES[i].kind, h.kind)) for (size_t k = 0; k < 18 && BRUTES[i].own[k].kind; k++) PUSH(m, p.own, BRUTES[i].own[k]);
    p.boned = human_bones(m, &h, &b, &why);
    if (p.boned) {
        FootFrame f = foot_frame(m, &h, b, body_scale(b), threads); Nails some[2] = {hand_nails(&h, b), foot_nails(m, &h, b, threads)};
        for (int i = 0; i < 5; i++) { HideToe t; for (int k = 0; k < 4; k++) t.c[k] = f.toes[i][k]; PUSH(m, p.toes, t); }
        for (int s = 0; s < 2; s++) for (int i = 0; i < 5; i++) { const Nail *x = &some[s].c[i]; PUSH(m, p.nails, ((HideNail){x->at, x->way, x->up, x->wide, x->long_})); }
    }
    return KEPT(m, HidePerson, p);
}

// ---- the coats that show a skin's marks, filled in (hide/coats.rs)
static bool waits_in(const RField *f) {
    switch (f->is) {
        case FIELD_HIDE: return !f->hide.of;
        case FIELD_OP: for (size_t i = 0; i < f->op.of.n; i++) if (waits_in(&f->op.of.p[i])) return true; return false;
        case FIELD_STEP: return waits_in(f->step.of);
        case FIELD_CURVE: return waits_in(f->curve.of);
        case FIELD_WAVE: return waits_in(f->wave.of);
        case FIELD_POW: return waits_in(f->pow.of);
        case FIELD_MARGIN: return waits_in(f->margin.of);
        case FIELD_RUNS: return f->runs.of && waits_in(f->runs.of);
        default: return false;
    }
}
static bool waits(const RLayer *l) {
    const RField *all[] = {l->rough, l->metal, l->height, l->mask, l->alpha, l->clear};
    for (int i = 0; i < 6; i++) if (all[i] && waits_in(all[i])) return true;
    if ((l->color && l->color->is == RPAINT_RAMP && waits_in(&l->color->ramp.a)) || (l->glow && l->glow->is == RPAINT_RAMP && waits_in(&l->glow->ramp.a))) return true;
    for (int i = 0; l->lean && i < 3; i++) if (waits_in(&l->lean->c[i])) return true;
    return false;
}
static RField put(Mem *m, const RField *f, RHideMarks *of) {
    RField o = *f;
    if (!waits_in(f)) return o;
#define INSIDE(is_, it) case is_: { RField in = put(m, f->it.of, of); o.it.of = KEPT(m, RField, in); break; }
    switch (f->is) {
        case FIELD_HIDE: o.hide.of = of; break;
        case FIELD_OP: o.op.of = (RFields){0}; for (size_t i = 0; i < f->op.of.n; i++) { RField in = put(m, &f->op.of.p[i], of); PUSH(m, o.op.of, in); } break;
        INSIDE(FIELD_STEP, step) INSIDE(FIELD_CURVE, curve) INSIDE(FIELD_WAVE, wave) INSIDE(FIELD_POW, pow) INSIDE(FIELD_MARGIN, margin) INSIDE(FIELD_RUNS, runs)
        default: break;
    }
#undef INSIDE
    return o;
}
static RTexture filled(Mem *m, const RTexture *t, RHideMarks *of, RTexts skins) {
    RTexture o = *t;
    o.mats = (RTextMats){0};
    for (size_t i = 0; i < t->mats.n; i++) {
        RTextMat x = t->mats.p[i]; RLayers all = {0}; bool any = false, skin = false;
        for (size_t k = 0; k < x.b.layers.n; k++) { any |= waits(&x.b.layers.p[k]); PUSH(m, all, x.b.layers.p[k]); }
        for (size_t k = 0; k < skins.n; k++) skin |= recipe_alike(skins.p[k], x.a);
        if (!any && skin) looks_marks(m, 1, 1., &all);
        for (size_t k = 0; k < all.n; k++) {
            RLayer *l = &all.p[k];
#define FILLED(it) if (l->it && waits_in(l->it)) { RField in = put(m, l->it, of); l->it = KEPT(m, RField, in); }
            FILLED(rough) FILLED(metal) FILLED(height) FILLED(mask) FILLED(alpha)
#undef FILLED
#define FILLED(it) if (l->it && l->it->is == RPAINT_RAMP && waits_in(&l->it->ramp.a)) { RPaint in = *l->it; in.ramp.a = put(m, &in.ramp.a, of); l->it = KEPT(m, RPaint, in); }
            FILLED(color) FILLED(glow)
#undef FILLED
        }
        x.b.layers = all;
        PUSH(m, o.mats, x);
    }
    return o;
}

// ---- the body its pictures are made from
typedef struct { Mesh mesh; Hangs hangs; Words mats; bool is; } High;
static Mesh picked(Mem *m, const Figure *f, const Ids *to, Hangs *held) {
    // `to`: what number each part has from there on, NO for one that goes.
    Mesh all = fig_lent(m, &f->mesh); const Ids *part = u32s(&f->mesh, "part"); Data was = {.kind = OF_U32}, own = {.kind = OF_U32}; Flags keep = {0};
    SIZED(m, was.u32, all.at.n);
    for (size_t v = 0; v < was.u32.n; v++) was.u32.p[v] = (uint32_t)v;
    SIZED(m, own.u32, faces_of(&all));
    SIZED(m, keep, faces_of(&all));
    for (size_t t = 0; t < keep.n; t++) { uint32_t p = at_or(part, t, 0), is = at_or(to, p, UINT32_MAX); keep.p[t] = is != UINT32_MAX; own.u32.p[t] = is == UINT32_MAX ? p : is; }
    if (!mesh_set(m, &all, "was", BY_POINT, &was) || !mesh_set(m, &all, "part", BY_FACE, &own)) give_up("a layer of another length");
    Mesh out = mesh_keep(m, &all, keep); const Ids *w = u32s(&out, "was");
    for (size_t v = 0; v < out.at.n; v++) PUSH(m, *held, AT(f->skin, AT(*w, v)));
    without(&out, "was");
    return out;
}
static void slotted(Mem *m, Mesh *mesh, const Words *from, const Words *to) {
    const Ids *s = u32s(mesh, "mat"); Data d = {.kind = OF_U32};
    if (!s) return;
    for (size_t i = 0; i < s->n; i++) { size_t k = slot_of(to, AT(*from, s->p[i])); PUSH(m, d.u32, k == SIZE_MAX ? 0 : (uint32_t)k); }
    if (!mesh_set(m, mesh, "mat", BY_FACE, &d)) give_up("a layer of another length");
}
/// Its parts but the skin, in order, that grew on it: their numbers and what they are of.
typedef struct { uint32_t part; const char *mat; } GrownPart;
LIST(GrownPart, GrownParts);
static GrownParts parts_of(Mem *m, const Figure *f, const RTexts *grown) {
    const Ids *part = u32s(&f->mesh, "part"), *slot = u32s(&f->mesh, "mat"); Ids mat = {0}; GrownParts o = {0};
    for (size_t t = 0; part && slot && t < part->n; t++) { while (mat.n <= part->p[t]) PUSH(m, mat, UINT32_MAX); mat.p[part->p[t]] = AT(*slot, t); }
    for (uint32_t p = 1; p < mat.n; p++) {
        if (mat.p[p] == UINT32_MAX) continue;
        bool is = false;
        for (size_t i = 0; i < grown->n; i++) is |= recipe_is(grown->p[i], AT(f->mats, mat.p[p]));
        if (is) PUSH(m, o, ((GrownPart){p, f->mats.p[mat.p[p]]}));
    }
    return o;
}
/// A person as fine as its muscles, with all that it wears as that is.
static bool muscled_in(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, High *out, RSpan *at, const char **why) {
    RFigureRecipe b = *r; RHumanRecipe h = *r->human; Figure fine; Ids from = {0}, rest = {0};
    b.done = NULL; b.texture = NULL; b.sim = (typeof(b.sim)){0};
    b.stuffs.n = b.parts.n = b.clothes.n = b.panels.n = b.plates.n = b.gloves.n = b.faces.n = b.holds.n = 0;
    // On high heels its feet are as its shoes stand them.
    if (f->pitch == 0.f) b.shoes.n = 0;
    if (h.tris < FIG_FINE) h.tris = FIG_FINE;
    b.human = &h;
    if (!fig_body_once(m, &b, n, &fine, at, why)) return false;
    // The skin is the first part of either; what grew on it comes in the same order in both, after what else is there.
    RTexts grown = graft_mats(m, &b.grafts); GrownParts a = parts_of(m, &fine, &grown), c = parts_of(m, f, &grown); bool same = a.n == c.n; uint32_t most_ = 0;
    for (size_t i = 0; same && i < a.n; i++) same = !strcmp(a.p[i].mat, c.p[i].mat);
    const Ids *own = u32s(&f->mesh, "part");
    for (size_t t = 0; own && t < own->n; t++) if (own->p[t] > most_) most_ = own->p[t];
    PUSH(m, from, 0);
    for (uint32_t p = 0; p <= most_; p++) PUSH(m, rest, p ? p : UINT32_MAX);
    for (size_t i = 0; same && i < a.n; i++) { while (from.n <= a.p[i].part) PUSH(m, from, UINT32_MAX); from.p[a.p[i].part] = c.p[i].part; rest.p[c.p[i].part] = UINT32_MAX; }
    *out = (High){.is = true, .mats = f->mats};
    out->mesh = picked(m, &fine, &from, &out->hangs);
    slotted(m, &out->mesh, &fine.mats, &f->mats);
    Mesh more = picked(m, f, &rest, &out->hangs);
    slotted(m, &more, &f->mats, &f->mats);
    mesh_add(m, &out->mesh, &more);
    return true;
}
static bool muscled(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const Figure *f, High *out, RSpan *at, const char **why) {
    Mem own;
    mem_open(&own);
    const bool ok = muscled_in(&own, r, n, f, out, at, why);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
/// The fine body a shape is made of (sculpt::fine).
static bool fine_of(Mem *m, const RShape *s, RShape *out) {
    if (recipe_is_fine(s)) { *out = *s; return true; }
    if (s->is != SHAPE_SOLID) return false;
    const RSolid *o = s->solid;
    if (o->is == SOLID_FEWER) { const bool is = o->fewer.tris > 0 && fine_of(m, &o->fewer.of, out); if (!is && o->fewer.rows) *out = o->fewer.of; return is || o->fewer.rows; }
    RShape of;
    if (o->is != SOLID_MOVED || !fine_of(m, &o->moved.of, &of)) return false;
    size_t cap = 0; RSolid *is = mem_grow(m, NULL, &cap, 1, sizeof *is);
    *is = *o;
    is->moved.of = of;
    *out = (RShape){.is = SHAPE_SOLID, .solid = is};
    return true;
}
/// The fine make of each part in place of the light one; its slots are of the light figure, which are the first of the other's.
static void finer(Mem *m, const Figure *f, High *high) {
    if (!high->is) *high = (High){f->mesh, f->skin, f->mats, true};
    const Ids *part = u32s(&high->mesh, "part"), *slot = u32s(&high->mesh, "mat"); Flags stay = {0}, met = {0}; Hangs held = {0};
    for (size_t t = 0; t < faces_of(&high->mesh); t++) {
        bool gone = false;
        for (size_t i = 0; part && slot && i < f->fine.n; i++) gone |= f->fine.p[i].part == AT(*part, t) && f->fine.p[i].slot == AT(*slot, t);
        PUSH(m, stay, !gone);
    }
    SIZED(m, met, high->mesh.at.n);
    FILL(met, 0);
    for (size_t t = 0; t < stay.n; t++) if (stay.p[t]) for (uint32_t c = high->mesh.from.p[t]; c < high->mesh.from.p[t + 1]; c++) {
        const uint32_t v = AT(high->mesh.corners, c);
        if (!AT(met, v) && v < high->hangs.n) PUSH(m, held, high->hangs.p[v]);
        met.p[v] = 1;
    }
    Mesh all = mesh_keep(m, &high->mesh, stay);
    for (size_t i = 0; i < f->fine.n; i++) mesh_add(m, &all, f->fine.p[i].mesh);
    high->mesh = all;
    high->hangs = held;
}
/// Bevels, lumps and the triangles a game would not have, in place of the light make of it.
static bool wholly_in(Mem *m, const RFigureRecipe *r, const FigNeeds *n, High *out, RSpan *at, const char **why) {
    RFigureRecipe w = *r; RHumanRecipe h; RGrowRecipe g; Figure f;
    w.texture = NULL;
    if (r->grow && r->texture->light) { g = *r->grow; g.tris = 0; w.grow = &g; }
    if (r->human) {
        h = *r->human;
        if (r->texture->light && h.tris < FIG_FINE) h.tris = FIG_FINE;
        w.human = &h;
        // Fine and plain triangles under a garment's edge do not end at the same place: of the fine one nothing is taken away.
#define SHOWN(list) do { typeof(w.list) l = {0}; for (size_t i = 0; i < r->list.n; i++) { PUSH(m, l, r->list.p[i]); l.p[i].hide = false; } w.list = l; } while (0)
        SHOWN(clothes); SHOWN(plates); SHOWN(parts); SHOWN(shoes); SHOWN(gloves);
#undef SHOWN
    }
    RWorns parts = {0};
    for (size_t i = 0; i < w.parts.n; i++) { RShape s; PUSH(m, parts, w.parts.p[i]); if (fine_of(m, &w.parts.p[i].part.shape, &s)) parts.p[i].part.shape = s; }
    w.parts = parts;
    if (!fig_body_once(m, &w, n, &f, at, why)) return false;
    *out = (High){f.mesh, f.skin, f.mats, true};
    return true;
}
static bool wholly(Mem *m, const RFigureRecipe *r, const FigNeeds *n, High *out, RSpan *at, const char **why) {
    Mem own;
    mem_open(&own);
    const bool ok = wholly_in(&own, r, n, out, at, why);
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}

// ---- outlines and letters
static HideLoops loops_of(Mem *m, const FigLoops *l) { HideLoops o = {0}; for (size_t i = 0; i < l->n; i++) PUSH(m, o, l->p[i]); return o; }
static bool regions(void *of, Mem *m, HideLoops loops, HideLoops *out) {
    const FigPaint *p = of; FigLoops in = {0}, got = {0};
    for (size_t i = 0; i < loops.n; i++) PUSH(m, in, loops.p[i]);
    if (!p->regions(p->of, m, in, &got)) return false;
    *out = loops_of(m, &got);
    return true;
}
static bool svg(void *of, Mem *m, const char *path, HideLoops *out, const char **why) { const FigPaint *p = of; FigLoops got = {0}; if (!p->svg(p->of, m, path, &got, why)) return false; *out = loops_of(m, &got); return true; }
static bool written(void *of, Mem *m, const char *words, const char *font, HideLoops *out, const char **why) { const FigPaint *p = of; FigLoops got = {0}; if (!p->text(p->of, m, words, font, &got, why)) return false; *out = loops_of(m, &got); return true; }

// ---- all of it
typedef struct { Mem *m; const FigNeeds *n; const HideOver *over; const Ids *slot, *part; const Words *mats; RTexts skins; } Laying;
static bool on_skin(const Laying *l, size_t t) { uint32_t s = at_or(l->slot, t, UINT32_MAX); if (at_or(l->part, t, 0) || s >= l->mats->n) return false; for (size_t i = 0; i < l->skins.n; i++) if (recipe_is(l->skins.p[i], l->mats->p[s])) return true; return false; }
/// What marks are of: the figure, and what was said of them, which is not in the figure's key. `fine`: whether they are found on its finer make.
static void key_of(const FigNeeds *n, const char *what, const Way *w, const void *of, RTexts skins, bool fine, uint8_t out[32]) {
    Mem own;
    mem_open(&own);
    blake3_hasher h; JsonOut o = json_out(&own, false);
    json_open(&o, '[');
    json_say(&o, what);
    recipe_json(&o, w, of);
    recipe_json(&o, recipe_way_RTexts(), &skins);
    json_word(&o, fine ? "true" : "false");
    json_close(&o, ']');
    blake3_hasher_init(&h); blake3_hasher_update(&h, n->key, 32); blake3_hasher_update(&h, o.to.p, o.to.n); blake3_hasher_finalize(&h, out, 32);
    mem_close(&own);
}
LIST(HideMarks, MarksList);
/// Marks made ready to be painted by.
static RHideMarks *ready(Mem *m, const HideMarks *is, const uint8_t key[32]) {
    const HideMarks *kept = KEPT(m, HideMarks, *is); Marked say = hide_marked(kept); RHideMarks o = {.made = KEPT(m, Marked, say)};
    memcpy(o.key, key, 32);
    return KEPT(m, RHideMarks, o);
}

/// What is found on a skin, or what an earlier run found of the very same: painted in another colour, or in another clip, none is another.
typedef struct { Mem *m; const RFigureRecipe *r; const FigNeeds *n; const HideOver *over; MarksList *all; } Finding;
static bool marks_once(const Finding *f, const char *kind, const void *of, const uint8_t key[32], HideMarks *out, RSpan *at, const char **why) {
    Mem *m = f->m; const FigShelf *l = f->n->ask ? f->n->ask->shelf : NULL; Mem own; Bytes there;
    if (l) {
        mem_open(&own);
        const bool had = l->had(f->n->ask->of, &own, f->r, kind, key, &there) && hide_marks_unpack(m, &there, f->over->mesh->at.n, f->n->threads, out);
        mem_close(&own);
        if (had) { PUSH(m, *f->all, *out); return true; }
    }
    const double begun = l ? l->now() : 0.;
    if (*kind == 'h' ? !hide_made(m, f->over, of, key, out, at, why) : *kind == 's' ? !hide_stained(m, f->over, of, key, out, at, why) : !hide_inked(m, f->over, of, key, out, at, why)) return false;
    PUSH(m, *f->all, *out);
    if (l) l->keep(f->n->ask->of, f->r, kind, key, begun, hide_marks_pack, out);
    return true;
}

bool fig_mouth_goes(Mem *m, const Mesh *mesh, const Words *mats, Flags *out, V3 *low, V3 *high) {
    const size_t teeth = slot_of(mats, "Teeth"), mouth = slot_of(mats, "Mouth"); const Ids *mat = u32s(mesh, "mat"); V3 lo = v3(1e9f, 1e9f, 1e9f), hi = mul(lo, -1.f); Flags is = {0};
    if (!mat || teeth >= mats->n) return false;
    SIZED(m, is, mesh->at.n);
    FILL(is, 0);
    for (int go = 0; go < 2; go++) {
        const float round = go ? 0.35f * (hi.c[0] - lo.c[0]) : 0.f;
        for (size_t t = 0; t < faces_of(mesh); t++) {
            if (mat->p[t] != (go ? mouth : teeth)) continue;
            for (uint32_t c = AT(mesh->from, t); c < AT(mesh->from, t + 1); c++) {
                const uint32_t v = AT(mesh->corners, c); const V3 p = AT(mesh->at, v);
                if (!go) { lo = lower(lo, p); hi = upper(hi, p); }
                AT(is, v) |= p.c[2] <= hi.c[2] + round;     // above that only the eyes have any
            }
        }
    }
    // A piece goes whole or not at all, and what hangs on the skin (the inside of the lips) stays with it: a triangle between what goes and what stays
    // would be drawn out from the lips to the chest, and leave its shadow where it comes through the throat.
    for (bool more = true; more;) {
        more = false;
        for (size_t t = 0; t < faces_of(mesh); t++) {
            size_t go = 0; const uint32_t from = AT(mesh->from, t), to = AT(mesh->from, t + 1);
            for (uint32_t c = from; c < to; c++) go += AT(is, AT(mesh->corners, c));
            if (!go || go == to - from) continue;
            for (uint32_t c = from; c < to; c++) AT(is, AT(mesh->corners, c)) = 0;
            more = true;
        }
    }
    *out = is; *low = lo; *high = hi;
    return true;
}
/// Teeth, gums and tongue of a face to be seen close, held in the middle of its chest while it is painted: at rest they lie in the dark behind shut
/// lips, and that dark would stay on them in an open mouth. There no skin is near them, and nothing of the skin looks at them (anywhere outside
/// something does). `by`: how far, found if it is nothing yet. `was`: where all lay.
static bool mouth_out(Mem *m, const RFigureRecipe *r, const Figure *f, Mesh *mesh, const Words *mats, V3 *by, V3s *was) {
    bool close = false; V3 lo, hi; Flags is = {0};
    for (size_t i = 0; r->human && i < r->human->shapes.n; i++) close |= recipe_is(r->human->shapes.p[i], "jawOpen");
    const size_t chest = rig_joint(f, "spine_03");
    if (!close || chest == NO_BONE || r->human->without.n || !fig_mouth_goes(m, mesh, mats, &is, &lo, &hi)) return false;
    // The finer one that is baked from goes the very same way.
    if (len(*by) == 0.f) {
        V3 mid = rig_stands(m, f).p[chest].t; float front = 1e9f, back = -1e9f; const float wide = hi.c[0] - lo.c[0];
        // As far from the breast as from the back: a joint lies near the skin of one of them.
        for (size_t v = 0; v < mesh->at.n; v++) {
            const V3 p = mesh->at.p[v];
            if (fabsf(p.c[0]) < wide && fabsf(p.c[2] - mid.c[2]) < wide) { front = leastf(front, p.c[1]); back = mostf(back, p.c[1]); }
        }
        if (front < back) mid.c[1] = 0.5f * (front + back);
        *by = sub(mid, mul(add(lo, hi), 0.5f)); by->c[0] = 0.f;
    }
    *was = mesh->at;
    V3s to = {0};
    SIZED(m, to, was->n);
    for (size_t v = 0; v < to.n; v++) AT(to, v) = AT(is, v) ? add(AT(*was, v), *by) : AT(*was, v);
    mesh->at = to;
    return true;
}
/// `rig_seen`, or what an earlier run found of the very same skin: a clip or a colour changes none of it, and a guard's took a second and a half.
static bool floats_fill(Mem *m, Bytes *to, const void *of) { const Floats *x = of; bytes_put(m, to, x->p, x->n * sizeof *x->p); return true; }
static void seen_once(Mem *m, const FigNeeds *n, const Figure *f, Mesh *mesh) {
    static const char *const by[] = {"plate", "part", "leaf"};
    const FigShelf *l = n->ask ? n->ask->shelf : NULL; const Words names = moved_plains(m, f); const Ids none = {0};
    if (!l || !u32s(mesh, by[0])) { rig_seen(m, f, mesh, n->threads); return; }
    HoardAsk ask = hoard_ask("seen");
    HOARD_LIST(&ask, mesh->at); HOARD_LIST(&ask, mesh->from); HOARD_LIST(&ask, mesh->corners);
    for (size_t i = 0; i < 3; i++) { const Ids *x = u32s(mesh, by[i]); HOARD_LIST(&ask, x ? *x : none); }
    hoard_skin(&ask, f->skin, none);
    for (size_t i = 0; i < names.n; i++) hoard_say(&ask, names.p[i], strlen(names.p[i]) + 1);
    const HoardKey key = hoard_key(&ask); Bytes there; Data d = {.kind = OF_F32};
    if (l->had_known(n->ask->of, m, "seen", key.b, &there) && there.n == faces_of(mesh) * sizeof *d.f32.p) {
        SIZED(m, d.f32, faces_of(mesh));
        memcpy(d.f32.p, there.p, there.n);
        mesh_set(m, mesh, "seen", BY_FACE, &d);
        return;
    }
    const double begun = l->now();
    rig_seen(m, f, mesh, n->threads);
    const Layer *is = mesh_layer(mesh, "seen");
    if (is && is->data.kind == OF_F32) l->keep_known(n->ask->of, "seen", key.b, begun, floats_fill, &is->data.f32);
}
static bool painted(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, uint32_t *px, MarksList *found, RSpan *at, const char **why) {
    RTexture small = *r->texture; const RTexture *t = &small; High high = {0}; uint32_t own = 1;
    if ((t->quick.is || t->shown.is) && n->paint) { FigNotes had = {0}; for (size_t i = 0; i < f->mats.n; i++) PUSH(m, had, f->mats.p[i]); n->paint->sized(n->paint->of, m, &small, &f->mesh, &had); }
    double shade = r->done && r->done->ao > 0. ? r->done->ao : 0.1;
    *px = t->size;
    bool is_person = !t->light && !t->plain && r->human && t->size >= 2048;
    *at = t->span;
    if (!n->paint) { *why = FIG_LATER "texture() on a figure"; return false; }
    bool sculpted = false;
    for (size_t i = 0; i < r->parts.n; i++) { RShape s; sculpted |= fine_of(m, &r->parts.p[i].part.shape, &s); }
    const Ids *part = u32s(&f->mesh, "part");
    for (size_t i = 0; part && i < part->n; i++) if (part->p[i] >= own) own = part->p[i] + 1;
    // What the fine one is put together from goes as soon as it stands.
    Mem step; bool stands = true;
    mem_open(&step);
    if (t->light) {
        RFigureRecipe less = *r;
        less.parts = (typeof(less.parts)){0};
        for (size_t i = 0; i < r->parts.n; i++) { PUSH(m, less.parts, r->parts.p[i]); less.parts.p[i].part.shape = mats_plainer(m, &r->parts.p[i].part.shape); }
        stands = fig_body_once(m, &less, n, f, at, why) && wholly(&step, r, n, &high, at, why);
    } else if (is_person) stands = muscled(&step, r, n, f, &high, at, why);
    else if (sculpted) stands = wholly(&step, r, n, &high, at, why);
    if (n->kept) flesh_stand_drop(n->kept);        // no more bodies are made of it
    if (stands && f->fine.n) finer(&step, f, &high);
    MEM_KEEP(m, &step, MEM_ROOT(high), MEM_ROOT(*why));
    if (!stands) return false;
    if (t->high.n) {
        // Laid over the figure itself, where nothing finer is there to be laid over.
        if (!high.is) high = (High){f->mesh, f->skin, f->mats, true};
        Mesh more, all = mesh_copy(m, &high.mesh); FigNotes had = {0}, names = {0}; Words mats = {0}; Data d = {.kind = OF_U32};
        for (size_t i = 0; i < high.mats.n; i++) PUSH(m, had, high.mats.p[i]);
        if (!n->paint->high(n->paint->of, m, f->name, t, &had, r->done ? r->done->sharp : 60., &more, &names, at, why)) return false;
        const Ids *of = u32s(&more, "part");
        for (size_t i = 0; i < faces_of(&more); i++) PUSH(m, d.u32, at_or(of, i, 0) + own);
        if (!mesh_set(m, &more, "part", BY_FACE, &d)) give_up("a layer of another length");
        mesh_add(m, &all, &more);
        for (size_t i = 0; i < names.n; i++) PUSH(m, mats, names.p[i]);
        high.mesh = all;
        high.mats = mats;
    }
    *at = t->span;
    f->mesh = fig_lent(m, &f->mesh);
    // What a camera can look at by its name once all of it is one picture.
    const Ids *mat = u32s(&f->mesh, "mat");
    if (mat && !f->named.n) { Data d = {.kind = OF_U32}; d.u32 = *mat; if (!mesh_set(m, &f->mesh, "named", BY_FACE, &d)) give_up("a layer of another length"); f->named = f->mats; }

    // The paint with all that lies on the body, in its order.
    RBoneRecipes bones = fig_bones(m, f, rig_stands(m, f)); CallRead read = {m, n->near, NULL}; PlaceAsk places = call_line_ask(&read, &bones); HidePen pen = {(void *)n->paint, regions, svg, written};
    Words skin = hide_skins(m, &r->hides, &r->inks, r->human != NULL, f); const Mesh *mesh = high.is ? &high.mesh : &f->mesh; HideMarks marks; RTexture paint = *t; uint8_t key[32];
    HideOver over = {.f = f, .mesh = mesh, .hangs = high.is ? high.hangs : f->skin, .places = &places, .pen = &pen, .threads = n->threads};
    Laying lay = {m, n, &over, u32s(mesh, "mat"), u32s(mesh, "part"), high.is ? &high.mats : &f->mats, {0}};
    for (size_t i = 0; i < skin.n; i++) PUSH(m, lay.skins, recipe_words(skin.p[i]));
    for (size_t i = 0; i < r->inks.n; i++) {
        const RInkRecipe *h = &r->inks.p[i];
        *at = h->span;
        for (size_t k = 0; k < h->on.n; k++) {
            const char *is = fig_word(m, h->on.p[k]);
            if (named(&f->mats, is) || named(lay.mats, is)) continue;
            Text q = recipe_debug(m, recipe_way_Text(), &h->on.p[k]);
            *why = rig_words(m, "ink(on=%s): nothing of the figure is made of that; it has %s", fig_word(m, q), joined(m, lay.mats));
            return false;
        }
        if (!skin.n && !h->on.n) { *why = rig_words(m, "ink() does not know which of this body is skin: say on=\"...\", one of %s", joined(m, &f->mats)); return false; }
    }
    if (skin.n || r->inks.n || r->stains.n) { over.face = fig_seen(m, r, n, f); if (r->human) over.person = person(m, r->human, n->threads); }
#define FACES(says) do { over.is = (Flags){0}; SIZED(m, over.is, faces_of(mesh)); for (size_t t_ = 0; t_ < over.is.n; t_++) { uint32_t s = at_or(lay.slot, t_, UINT32_MAX); (void)s; over.is.p[t_] = (says); } } while (0)
    const Finding finding = {m, r, n, &over, found};
    if (skin.n) {
        key_of(n, "hide", recipe_way_RHideRecipes(), &r->hides, lay.skins, high.is, key);
        FACES(on_skin(&lay, t_));
        if (!marks_once(&finding, "hide", &r->hides, key, &marks, at, why)) return false;
        paint = filled(m, &paint, ready(m, &marks, key), lay.skins);
    }
    for (size_t i = 0; i < r->inks.n; i++) {
        const RInkRecipe *h = &r->inks.p[i];
        key_of(n, "ink", recipe_way_RInkRecipe(), h, lay.skins, high.is, key);
        FACES(s < lay.mats->n && hide_ink_on(h, recipe_words(lay.mats->p[s]), lay.skins));
        if (!marks_once(&finding, "ink", h, key, &marks, at, why)) return false;
        paint = hide_ink_filled(m, &paint, h, ready(m, &marks, key), lay.skins);
    }
    // What grew on it or was cut into it has paint of its own, if the recipe gives it none.
    RTextMats mats = {0};
    for (size_t i = 0; i < paint.mats.n; i++) PUSH(m, mats, paint.mats.p[i]);
    graft_painted(m, &r->grafts, &mats);
    graft_boned(m, &r->grafts, f, skin, &mats);
    paint.mats = mats;
    for (size_t i = 0; i < r->stains.n; i++) {
        const RStainRecipe *h = &r->stains.p[i];
        key_of(n, "stain", recipe_way_RStainRecipe(), h, lay.skins, high.is, key);
        FACES(s < lay.mats->n && hide_stain_on(h, recipe_words(lay.mats->p[s]), lay.skins));
        if (!marks_once(&finding, "stain", h, key, &marks, at, why)) return false;
        paint = hide_stain_filled(m, &paint, h, ready(m, &marks, key), lay.skins);
    }

    *at = t->span;
    fig_closest(m, r, f);
    seen_once(m, n, f, &f->mesh);
    FigNotes names = {0}, fine = {0}; FigHigh from = {&high.mesh, &fine, own}; Words was = f->mats; Jsons said = f->look.materials;
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, names, f->mats.p[i]);
    for (size_t i = 0; i < high.mats.n; i++) PUSH(m, fine, high.mats.p[i]);
    V3s lay_ = {0}, fine_ = {0}; V3 by = {{0}};
    // Where it is pulled, for a paint that asks.
    const Text all = recipe_texture_text(m, t);
    const bool pulled = memmem(all.p, all.n, "\"taut\"", 6) || memmem(all.p, all.n, "\"pull\"", 6);
    bool sunk = false; V3s stood = {0};
    if (pulled) {
        taut_marks(m, f, &f->mesh);
        if (high.is) { high.mesh = fig_lent(m, &high.mesh); taut_marks(m, f, &high.mesh); }
        Flags sheet = {0}, finer_ = {0};
        SIZED(m, sheet, f->mats.n);
        SIZED(m, finer_, high.mats.n);
        FILL(sheet, 0);
        FILL(finer_, 0);
        for (size_t i = 0; i < r->clothes.n; i++) { const char *is = fig_word(m, r->clothes.p[i].mat); size_t a = slot_of(&f->mats, is), b = slot_of(&high.mats, is); if (a < sheet.n) sheet.p[a] = 1; if (b < finer_.n) finer_.p[b] = 1; }
        const Bvh over_ = taut_sheet(m, &f->mesh, &sheet, n->threads); V3s high_ = {0};
        sunk = r->clothes.n && taut_sunk(m, &f->mesh, &over_, &sheet, &stood);
        if (sunk && high.is) (void)taut_sunk(m, &high.mesh, &over_, &finer_, &high_);
    }
    const bool out = mouth_out(m, r, f, &f->mesh, &f->mats, &by, &lay_);
    if (out && high.is) (void)mouth_out(m, r, f, &high.mesh, &high.mats, &by, &fine_);
    if (!n->paint->paint(n->paint->of, m, f->name, &f->mesh, &names, &paint, high.is ? &from : NULL, shade, maps, why)) return false;
    if (out) { if (f->mesh.at.n != lay_.n) give_up("a painted mesh of other points"); f->mesh.at = lay_; }
    if (sunk) { if (f->mesh.at.n != stood.n) give_up("a painted mesh of other points"); f->mesh.at = stood; }
    without(&f->mesh, "close");
    without(&f->mesh, "seen");
    if (pulled) { without(&f->mesh, "mark:taut"); without(&f->mesh, "mark:pull"); }
    f->mats = (Words){0};
    f->look.materials = (Jsons){0};
    for (size_t i = 0; i < names.n; i++) {
        size_t k = slot_of(&was, names.p[i]);
        PUSH(m, f->mats, names.p[i]);
        PUSH(m, f->look.materials, k < said.n ? said.p[k] : fig_plain(m, names.p[i]));
    }
    return true;
}
bool fig_painted(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, uint32_t *px, RSpan *at, const char **why) {
    MarksList found = {0};
    const bool ok = painted(m, r, n, f, maps, px, &found, at, why);
    for (size_t i = 0; i < found.n; i++) hide_marks_done(&found.p[i]);
    return ok;
}
/// A sparser version is white: what shaded it is in the pictures.
void fig_untinted(Mem *m, Mesh *mesh) {
    Data d = {.kind = OF_RGBA8};
    d.rgba = (Rgbas){0};
    SIZED(m, d.rgba, mesh->corners.n);
    memset(d.rgba.p, 255, d.rgba.n * sizeof *d.rgba.p);
    if (!mesh_set(m, mesh, "color", BY_CORNER, &d)) give_up("a colour for each corner that is not");
}
