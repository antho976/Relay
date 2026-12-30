// src/rig/graft/mod.rs in C.
#include "graft/work.h"
#include "hide/work.h"

// ---- a place on the skin
Here site_new(V3 at, V3 z, float turn) {
    V3 up = fabsf(z.c[2]) > 0.96f ? v3(0.f, -copysignf(1.f, z.c[2]), 0.f) : v3(0.f, 0.f, 1.f);
    V3 x = unit(cross(up, z)), y = cross(z, x);
    float a = to_radians(turn), s = sinf(a), c = cosf(a);
    return (Here){at, sub(mul(x, c), mul(y, s)), add(mul(y, c), mul(x, s)), z};
}

/// What every material is that says nothing but its name; a leaf is one sheet, seen from both its sides (gltf::plain_material).
static Json plain_material(Mem *m, Text name) {
    static const char *const THIN[] = {"leaves", "leaf", "grass", "fern", "reed"};
    bool two = false;
    for (size_t w = 0; w < 5; w++) for (size_t i = 0, n = strlen(THIN[w]); i + n <= name.n; i++) {
        size_t k = 0;
        while (k < n && (name.p[i + k] >= 'A' && name.p[i + k] <= 'Z' ? name.p[i + k] + 32 : name.p[i + k]) == THIN[w][k]) k++;
        two = two || k == n;
    }
    LIST(JsonPair, Pairs);
    Pairs of = {0};
    PUSH(m, of, (JsonPair){"name", 4, {.kind = JSON_TEXT, .n = name.n, .text = hide_plain(m, name)}});
    if (two) PUSH(m, of, (JsonPair){"doubleSided", 11, {.kind = JSON_TRUE}});
    return (Json){.kind = JSON_OBJECT, .n = of.n, .pairs = of.p};
}
uint32_t slot_of(Slots *s, Text name) {
    for (size_t i = 0; i < s->names->n; i++) if (hide_says(name, AT(*s->names, i))) return (uint32_t)i;
    if (s->look->n == s->names->n) PUSH(s->m, *s->look, plain_material(s->m, name));
    PUSH(s->m, *s->names, hide_plain(s->m, name));
    return (uint32_t)(s->names->n - 1);
}

Bvh soup_tree(const Soup *s) {
    Tri3s of = {0};
    for (size_t i = 0; i < s->t.n; i++) {
        const Bit *t = &AT(s->t, i);
        if (!t->part) PUSH(s->m, of, (Tri3){{AT(s->p, t->c[0].v).at, AT(s->p, t->c[1].v).at, AT(s->p, t->c[2].v).at}});
    }
    return bvh_new(s->m, of, s->threads);
}

Point site_held(const Site *w, V3 p) {
    const Points *all = &w->s->p;
    size_t best = SIZE_MAX;
    int32_t least_ = 0;
    for (size_t i = 0; i < all->n; i++) {
        const Point *q = &all->p[i];
        if (q->up.c[0] == 0.f && q->up.c[1] == 0.f && q->up.c[2] == 0.f) continue;
        int32_t far = rank(len(sub(q->at, p)));
        if (best == SIZE_MAX || far < least_) { best = i; least_ = far; }
    }
    return best == SIZE_MAX ? (Point){0} : AT(*all, best);
}

void site_tube(Site *w, PointRows rings, uint32_t mat, uint32_t part, const Point *tip) {
    Soup *s = w->s;
    IdsList ids = {0};
    for (size_t k = 0; k < rings.n; k++) {
        Ids row = {0};
        for (size_t i = 0; i < AT(rings, k).n; i++) PUSH(s->m, row, soup_push(s, AT(AT(rings, k), i)));
        PUSH(s->m, ids, row);
    }
    for (size_t k = 1; k < ids.n; k++) soup_band(s, AT(ids, k - 1), AT(ids, k), mat, part);
    if (!tip || !ids.n) return;
    Ids l = AT(ids, ids.n - 1);
    uint32_t t = soup_push(s, *tip);
    for (size_t i = 0; i < l.n; i++) soup_face(s, AT(l, (i + 1) % l.n), AT(l, i), t, mat, part);
}

static float one_wave(uint32_t seed, uint32_t k, uint32_t i, float n, float turn) {
    return sinf(turn * TAU_F * mostf(roundf(n), 1.f) + chance(seed, k * 7 + i) * TAU_F);
}
float ring_noise(uint32_t seed, uint32_t k, float n, float turn) {
    return (one_wave(seed, k, 0, n * 1.f, turn) + 0.6f * one_wave(seed, k, 1, n * 1.7f, turn) + 0.4f * one_wave(seed, k, 2, n * 2.9f, turn)) / 2.f;
}

// ---- every graft of a recipe
/// What is worn over a place and left out the skin under it: its name, NULL for nothing within reach of there.
static const char *worn_over(Mem *m, const Figure *f, const PlaceAsk *places, const char *place, float size) {
    D3 from, way;
    const char *no, *name = NULL;
    if (!f->hid.n || !places->look(places->of, m, place, &from, &way, &no)) return NULL;
    // Along the way out of the bone: a thumb's width beside it at most.
    const V3 o = narrow(from), d = unit(narrow(way));
    float best = 0.06f * size;
    for (size_t i = 0; i < f->hid.n; i++) {
        const RigHid *h = &f->hid.p[i];
        const V3 to = sub(h->at, o);
        const float along = dot(to, d), off = len(sub(to, mul(d, along)));
        if (h->of || along < 0.f || along > 0.6f * size || off >= best || !h->by || h->by > f->parts.n) continue;
        best = off; name = f->parts.p[h->by - 1];
    }
    return name;
}
/// What a place that has no skin says, `cut` when something may have taken it, `worn` when that did.
static const char *gone(Mem *m, const char *e, bool cut, const char *worn) {
    if (worn && *worn) return rig_words(m, "%s covers the skin this grows out of, and what lies under it is left out: hide=False where %s is put on, or a place it leaves bare", worn, worn);
    return rig_words(m, "%s%s", hide_named(m, e, "nothing to mount it on", "no skin"),
        cut ? ". A maw before it may have cut that away: put this further off, or make that smaller" : "");
}

typedef struct { size_t places; uint32_t next; float size; Slots *slots; } Lay;
static bool crusted(Mem *m, const Figure *f, Soup *s, const GraftAsk *a, const RGraft *g, Lay l, RTexts *made, const char **why) {
    const RCrust *c = &g->what.crust;
    V3s at = {0};
    Tris tris = {0};
    Hangs hangs = {0};
    for (size_t i = 0; i < s->p.n; i++) {
        const Point *p = &AT(s->p, i);
        PUSH(m, at, p->at);
        Shares w = {0};
        SIZED(m, w, p->hang.n);
        copy(w.p, p->hang.p, p->hang.n * sizeof *w.p);
        PUSH(m, hangs, rig_hang_on(w, 4));
    }
    for (size_t i = 0; i < s->t.n; i++) {
        const Bit *t = &AT(s->t, i);
        if (!t->part) PUSH(m, tris, (Tri){{t->c[0].v, t->c[1].v, t->c[2].v}});
    }
    Mesh mesh = mesh_of_tris(m, at, tris);
    HideGround ground = hide_ground(m, f, &mesh, hangs, a->face, (Flags){0}, a->threads);
    HideWheres of = {0};
    const char *word = NULL, *place = hide_plain(m, g->at);
    for (size_t i = 0; i < HIDE_WORDS && !word; i++) if (hide_says(g->at, hide_WORDS[i])) word = hide_WORDS[i];
    if (word) {
        if (hide_of_face(word) && !a->face) { *why = hide_no_face(m, "crust()", word, hide_bone(&ground, "head") != NULL); return false; }
        PUSH(m, of, (HideWhere){.word = word});
    } else {
        D3 from, way;
        const char *no = NULL;
        if (!a->places->look(a->places->of, m, place, &from, &way, &no)) { *why = rig_words(m, "crust() `at`: %s", no); return false; }
        V3 o = narrow(from), d = narrow(way);
        for (int side = 0; side < 2; side++) {
            float x = side ? -1.f : 1.f;
            if (side && (!g->both || (fabsf(o.c[0]) < 1e-4f && fabsf(d.c[0]) < 1e-3f))) continue;
            V3 here = v3(o.c[0] * x, o.c[1], o.c[2]), out = v3(d.c[0] * x, d.c[1], d.c[2]);
            HideFoot foot;
            if (!hide_out(&ground, here, out, 0.8f * l.size, &foot) && !hide_near(&ground, here, 0.3f * l.size, &foot)) {
                *why = rig_words(m, "crust() at %s: there is no skin there", rig_quoted(m, place));
                return false;
            }
            PUSH(m, of, (HideWhere){.at = foot.at, .up = foot.up, .r = (float)c->reach});
        }
    }
    Site site = {s, site_new(v3(0.f, 0.f, 0.f), v3(0.f, -1.f, 0.f), 0.f), g->seed, a->fine, l.slots, l.next, l.size, NULL};
    return crust_lay(&site, c, &ground, of, l.places, made, why);
}

bool graft_faces(const RGrafts *of) {
    for (size_t i = 0; i < of->n; i++) if (AT(*of, i).what.is == GRAFT_WHAT_CRUST || horn_on_head(AT(*of, i).at)) return true;
    return false;
}

bool graft_add(Mem *m, Figure *f, const GraftAsk *a, RSpan *span, const char **why) {
    const RGrafts *all = a->of;
    if (!all->n) return true;
    *span = AT(*all, 0).span;
    if (!faces_of(&f->mesh)) {
        *why = rig_words(m, "%s has no skin yet: a maw, an eye or a horn grows out of one. Make the body first, with human() or cap() and egg()", f->name);
        return false;
    }
    const Layer *part = mesh_layer(&f->mesh, "part"), *slot = mesh_layer(&f->mesh, "mat");
    if (part && part->data.kind != OF_U32) part = NULL;
    if (slot && slot->data.kind != OF_U32) slot = NULL;
    // Eyes, teeth and hair of a human() are its own parts; what is inside its mouth stays as it is.
    Flags is = {0};
    SIZED(m, is, faces_of(&f->mesh));
    size_t places = 0;
    uint32_t next = 0;
    for (size_t i = 0; i < is.n; i++) {
        bool own = !part || i >= part->data.u32.n || !AT(part->data.u32, i);
        if (own && a->human && slot && i < slot->data.u32.n && AT(slot->data.u32, i) < f->mats.n) {
            const char *name = AT(f->mats, AT(slot->data.u32, i));
            own = strcmp(name, "Eye") && strcmp(name, "Teeth") && strcmp(name, "Mouth");
        }
        AT(is, i) = own;
    }
    for (size_t i = 0; part && i < part->data.u32.n; i++) if (AT(part->data.u32, i) >= next) next = AT(part->data.u32, i) + 1;
    for (size_t i = 0; i < all->n; i++) places += AT(*all, i).what.is == GRAFT_WHAT_CRUST;
    Soup s = soup_of(m, f, is, a->threads);
    if (!s.t.n) { *why = rig_words(m, "%s has no skin of its own for this to grow out of", f->name); return false; }
    Pose g = rig_stands(m, f);
    float lo = FLT_MAX, hi = -FLT_MAX;
    for (size_t i = 0; i < s.p.n; i++) { lo = leastf(lo, s.p.p[i].at.c[2]); hi = mostf(hi, s.p.p[i].at.c[2]); }
    size_t thigh = rig_joint(f, "thigh_l"), foot = rig_joint(f, "foot_l");
    float size = withinf(thigh != NO_BONE && foot != NO_BONE ? (AT(g, thigh).t.c[2] - AT(g, foot).t.c[2]) / 0.86f : (hi - lo) / 1.8f, 0.02f, 20.f);
    // Lists of its own: the figure's may be another's too.
    Words names = {0};
    Jsons look = {0};
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, names, AT(f->mats, i));
    for (size_t i = 0; i < f->look.materials.n; i++) PUSH(m, look, AT(f->look.materials, i));
    Slots slots = {m, &names, &look};
    RTexts made = {0};
    for (size_t i = 0; i < all->n; i++) {
        const RGraft *w = &AT(*all, i);
        *span = w->span;
        size_t before = made.n;
        if (w->what.is == GRAFT_WHAT_CRUST) {
            if (!crusted(m, f, &s, a, w, (Lay){places, next, size, &slots}, &made, why)) return false;
            next += (uint32_t)(made.n - before);
            continue;
        }
        OnSkins spots = {0};
        Bvh tree = soup_tree(&s);
        const char *no = NULL;
        if (w->what.is == GRAFT_WHAT_HORN) {
            if (!horn_rows(m, &w->what.horn, w->at, f, g, a->places, &tree, a->face, &spots, &no)) { *why = gone(m, no, made.n, graft_placed(w->at) ? worn_over(m, f, a->places, hide_plain(m, w->at), size) : NULL); return false; }
        } else {
            OnSkin one;
            if (!mount_point(m, a->places, &tree, hide_plain(m, w->at), NULL, &one, &no)) { *why = gone(m, no, made.n, worn_over(m, f, a->places, hide_plain(m, w->at), size)); return false; }
            PUSH(m, spots, one);
        }
        for (size_t k = 0, n = w->both ? spots.n : 0; k < n; k++) {
            OnSkin o = AT(spots, k);
            if (fabsf(o.at.c[0]) < 1e-3f && fabsf(o.out.c[0]) < 1e-2f) continue;
            // On the skin of that side: the two need not be alike.
            V3 at = v3(-o.at.c[0], o.at.c[1], o.at.c[2]);
            Near near;
            if (bvh_nearest(&tree, at, 0.2f * size, &near)) at = near.at;
            PUSH(m, spots, (OnSkin){at, v3(-o.out.c[0], o.out.c[1], o.out.c[2])});
        }
        for (size_t k = 0; k < spots.n; k++) {
            OnSkin o = AT(spots, k);
            Site site = {&s, site_new(o.at, o.out, 0.f), w->seed * 31 + (uint32_t)k * 7919 + (uint32_t)made.n, a->fine, &slots, next, size, f};
            size_t had = made.n;
            bool good = w->what.is == GRAFT_WHAT_MAW ? maw_cut(&site, &w->what.maw, &made, why) : w->what.is == GRAFT_WHAT_EYE ? orb_set(&site, &w->what.eye, &made, why)
                : horn_grow(&site, &w->what.horn, o.out.c[0] < 0.f, &made, why);
            if (!good) {
                const char *worn = graft_placed(w->at) ? worn_over(m, f, a->places, hide_plain(m, w->at), size) : NULL;
                if (worn) *why = gone(m, *why, false, worn);
                return false;
            }
            next += (uint32_t)(made.n - had);
        }
    }
    f->mats = names;
    f->look.materials = look;
    // Named like the others, if those are.
    if ((uint32_t)f->parts.n + (uint32_t)made.n == next) {
        Words parts = {0};
        for (size_t i = 0; i < f->parts.n; i++) PUSH(m, parts, AT(f->parts, i));
        for (size_t i = 0; i < made.n; i++) PUSH(m, parts, hide_plain(m, AT(made, i)));
        f->parts = parts;
    }
    soup_onto(&s, f, !a->base);
    return true;
}

// ---- what a recipe's grafts are made of
bool graft_placed(Text at) { return at.n && memchr(at.p, '@', at.n); }

/// The materials of one: up to two, with what each is painted as.
typedef struct { const char *kind; Text name; } Painted;
static int painted(const RGraft *g, Painted out[2]) {
    switch (g->what.is) {
    case GRAFT_WHAT_MAW: out[0] = (Painted){"flesh", g->what.maw.flesh}; out[1] = (Painted){"fang", g->what.maw.fang}; return 2;
    case GRAFT_WHAT_EYE: out[0] = (Painted){"flesh", g->what.eye.flesh}; out[1] = (Painted){"eyeball", g->what.eye.ball}; return 2;
    case GRAFT_WHAT_HORN: out[0] = (Painted){hide_says(g->what.horn.kind, "tusk") ? "fang" : "horn", g->what.horn.mat}; return 1;
    case GRAFT_WHAT_CRUST: out[0] = (Painted){"bone", g->what.crust.mat}; return 1;
    default: give_up("a graft of no kind");
    }
}

RTexts graft_mats(Mem *m, const RGrafts *of) {
    RTexts out = {0};
    for (size_t i = 0; i < of->n; i++) {
        Painted p[2];
        int n = painted(&AT(*of, i), p);
        // An eye's ball comes before its lids.
        if (AT(*of, i).what.is == GRAFT_WHAT_EYE) { PUSH(m, out, p[1].name); PUSH(m, out, stuff_grown_clear(m, &AT(*of, i).what.eye)); PUSH(m, out, p[0].name); }
        else for (int k = 0; k < n; k++) PUSH(m, out, p[k].name);
    }
    return out;
}

static void own_list(Mem *m, RTextMats *mats) {
    RTextMats own = {0};
    for (size_t i = 0; i < mats->n; i++) PUSH(m, own, AT(*mats, i));
    *mats = own;
}

bool graft_painted(Mem *m, const RGrafts *of, RTextMats *mats) {
    bool any = false;
    for (size_t i = 0; i < of->n; i++) {
        const RGraft *g = &AT(*of, i);
        Painted p[2];
        int n = painted(g, p);
        for (int k = 0; k < n; k++) {
            bool there = false;
            for (size_t j = 0; j < mats->n && !there; j++) there = recipe_alike(AT(*mats, j).a, p[k].name);
            if (there) continue;
            MatsLook look = mats_usual();
            if (g->what.is == GRAFT_WHAT_CRUST) look.color = g->what.crust.color;
            RTextMat one = {.a = p[k].name};
            if (g->what.is == GRAFT_WHAT_EYE && k == 1) { const GlobeEye e = stuff_grown_eye(&g->what.eye); const RGlobes said = stuff_globes(m, &e, NULL, 0); one.b.layers = stuff_globe_paint(m, &said); }
            else if (!mats_grown(m, recipe_words(p[k].kind), &look, &one.b.layers)) continue;
            if (!any) own_list(m, mats);
            any = true;
            PUSH(m, *mats, one);
        }
    }
    return any;
}

bool graft_boned(Mem *m, const RGrafts *of, const Figure *f, Words skins, RTextMats *mats) {
    const RGraft *first = NULL;
    RD3Opt color = {0};
    for (size_t i = 0; i < of->n; i++) {
        const RGraft *g = &AT(*of, i);
        if (g->what.is != GRAFT_WHAT_CRUST) continue;
        if (!first) first = g;
        // The first with a colour has it for all: they are one bone.
        if (!color.is) color = g->what.crust.color;
    }
    if (!first) return false;
    const Layer *part = mesh_layer(&f->mesh, "part"), *slot = mesh_layer(&f->mesh, "mat");
    own_list(m, mats);
    for (size_t j = 0; j < mats->n; j++) {
        RTextMat *t = &AT(*mats, j);
        bool mine = false;
        for (size_t i = 0; i < skins.n && !mine; i++) mine = hide_says(t->a, AT(skins, i));
        for (size_t i = 0; !skins.n && slot && slot->data.kind == OF_U32 && i < slot->data.u32.n && !mine; i++) {
            if (part && part->data.kind == OF_U32 && i < part->data.u32.n && AT(part->data.u32, i)) continue;
            uint32_t s = AT(slot->data.u32, i);
            mine = s < f->mats.n && hide_says(t->a, AT(f->mats, s));
        }
        if (!mine) continue;
        RLayers own = {0};
        for (size_t i = 0; i < t->b.layers.n; i++) PUSH(m, own, AT(t->b.layers, i));
        mats_crusted(m, color, first->seed, &own);
        t->b.layers = own;
    }
    return true;
}
