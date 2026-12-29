// src/rig/names.rs in C (judge.h).
#include "judge/judge.h"
#include "other/blake3/blake3.h"
#include "over/over.h"

bool groom_hairy(const char *mat);                          // c/groom/in.h
bool call_garb_cord(const RShape *of);                      // c/call/garb.c
Json fig_plain(Mem *m, const char *name);                   // c/fig/say.h

/// One name of a material in a recipe, and the how manieth thing put on the body it is of.
typedef struct { size_t of; Text *is; } Name;
LIST(Name, Names);
static bool same_text(Text a, Text b) { return a.n == b.n && (!a.n || !memcmp(a.p, b.p, a.n)); }
static bool is_text(const char *a, Text b) { return strlen(a) == b.n && (!b.n || !memcmp(a, b.p, b.n)); }

/// The lists that names are in, of its own.
#define OWN(list) do { typeof(list) o_ = {0}; for (size_t i_ = 0; i_ < (list).n; i_++) PUSH(m, o_, (list).p[i_]); list = o_; } while (0)
static void own(Mem *m, RFigureRecipe *r) {
    OWN(r->clothes);
    OWN(r->panels);
    OWN(r->plates);
    OWN(r->parts);
    OWN(r->gloves);
    OWN(r->shoes);
    for (size_t i = 0; i < r->plates.n; i++) if (r->plates.p[i].straps) {
        size_t cap = 0;
        RStrapped *s = mem_grow(m, NULL, &cap, 1, sizeof *s);
        *s = *r->plates.p[i].straps;
        r->plates.p[i].straps = s;
    }
}
/// Each name of a material that a recipe gives to something put on the body, thing by thing. What melts into it is of the body: that stays as
/// it is named.
static Names each(Mem *m, RFigureRecipe *r) {
    Names out = {0};
    size_t n = 0;
    #define IS(t) PUSH(m, out, (Name){n, &(t)})
    #define MAY(t) do { if ((t).is) IS((t).v); } while (0)
    for (size_t i = 0; i < r->clothes.n; i++, n++) IS(r->clothes.p[i].mat);
    for (size_t i = 0; i < r->panels.n; i++, n++) { IS(r->panels.p[i].mat); MAY(r->panels.p[i].trim); }
    for (size_t i = 0; i < r->plates.n; i++, n++) {
        IS(r->plates.p[i].mat);
        MAY(r->plates.p[i].trim);
        if (r->plates.p[i].straps) PUSH(m, out, (Name){n, (Text *)&r->plates.p[i].straps->mat});       // (own() made it)
    }
    for (size_t i = 0; i < r->parts.n; i++, n++) { IS(r->parts.p[i].part.mat); MAY(r->parts.p[i].part.inside); }
    for (size_t i = 0; i < r->gloves.n; i++, n++) { RGlovesRecipe *g = &r->gloves.p[i]; IS(g->mat); MAY(g->trim); MAY(g->lining); MAY(g->metal); MAY(g->thread); }
    for (size_t i = 0; i < r->shoes.n; i++, n++) { RShoesRecipe *s = &r->shoes.p[i]; IS(s->mat); MAY(s->trim); MAY(s->under); MAY(s->lining); MAY(s->lace); MAY(s->metal); MAY(s->thread); MAY(s->post); }
    return out;
}
static bool within_(const char *p, size_t n, const char *q, size_t k) { return !k || (n && memmem(p, n, q, k)); }
/// Whether something else asks after it: its name stands in what is told, without the marks at its ends.
static bool asked(Mem *m, const JsonOut *said, Text name) {
    JsonOut o = json_out(m, false);
    json_say_n(&o, name.p, name.n);
    const char *q = (const char *)o.to.p;
    size_t a = 0, b = o.to.n;
    while (a < b && q[a] == '"') a++;
    while (b > a && q[b - 1] == '"') b--;
    return within_((const char *)said[0].to.p, said[0].to.n, q + a, b - a) || within_((const char *)said[1].to.p, said[1].to.n, q + a, b - a);
}

RFigureRecipe judge_without(Mem *m, const RFigureRecipe *r, const Words *files, size_t n, Words beside, JudgeNames *out) {
    RFigureRecipe o = *r;
    *out = (JudgeNames){0};
    o.stuffs = (RStuffs){0};
    // What is in a file has its own.
    if (r->base || r->sim || r->stage) return o;
    own(m, &o);
    // Mail ends in rings by its name, so that is settled while it has one.
    for (size_t i = 0; i < o.clothes.n; i++) o.clothes.p[i].rings = (RBoolOpt){true, over_mail(&o.clothes.p[i], r->plates.n)};
    RFigureRecipe rest = o;
    own(m, &rest);
    Names all = each(m, &rest);
    RTexts names = {0};
    for (size_t i = 0; i < all.n; i++) {
        bool had = false;
        for (size_t k = 0; k < names.n; k++) had |= same_text(names.p[k], *all.p[i].is);
        if (!had) PUSH(m, names, *all.p[i].is);
        *all.p[i].is = (Text){"", 0};
    }
    // Paint is laid when they are in again.
    rest.texture = NULL;
    // What a panel lies on is named by what that is of.
    for (size_t i = 0; i < rest.panels.n; i++) rest.panels.p[i].on = (RTextOpt){0};
    JsonOut said[2] = {json_out(m, false), json_out(m, false)};
    recipe_json(&said[0], recipe_way_RFigureRecipe(), &rest);
    json_open(&said[1], '[');
    recipe_json(&said[1], recipe_way_RClipRecipes(), &rest.clips);
    recipe_json(&said[1], recipe_way_RGroomRecipes(), &rest.grooms);
    recipe_json(&said[1], recipe_way_RHungs(), &rest.hung);
    json_close(&said[1], ']');
    size_t kept = 0;
    for (size_t i = 0; i < names.n; i++) {
        // Names that a body, its paint or a gait knows of itself.
        static const char *const KNOWN[3] = {"Skin", "Head", "Hoof"};
        Text t = names.p[i];
        bool stays = groom_hairy(member_text(m, t));
        // Bones are called after what swings, and hair keeps off what is hair.
        for (size_t k = 0; k < r->parts.n && !stays; k++) stays = (r->parts.p[k].swing || call_garb_cord(&r->parts.p[k].part.shape)) && same_text(r->parts.p[k].part.mat, t);
        for (int k = 0; k < 3; k++) stays |= is_text(KNOWN[k], t);
        for (size_t k = 0; k < beside.n; k++) stays |= is_text(beside.p[k], t);
        for (size_t q = 0; q < n; q++) for (size_t k = 0; k < files[q].n; k++) stays |= is_text(files[q].p[k], t);
        if (!stays && !asked(m, said, t)) names.p[kept++] = t;
    }
    names.n = kept;
    all = each(m, &o);
    Ats had = {0};                                           // of which thing each stand-in is
    for (size_t i = 0; i < all.n; i++) {
        Text *t = all.p[i].is;
        bool goes = false;
        for (size_t k = 0; k < names.n && !goes; k++) goes = same_text(names.p[k], *t);
        if (!goes) continue;
        size_t k = 0;
        while (k < out->n && !(had.p[k] == all.p[i].of && is_text(out->p[k].name, *t))) k++;
        if (k == out->n) { PUSH(m, *out, (JudgeName){rig_words(m, "\x01%zu\x01", k), member_text(m, *t)}); PUSH(m, had, all.p[i].of); }
        *t = (Text){out->p[k].stands, strlen(out->p[k].stands)};
    }
    // It lies on the first solid of that name.
    for (size_t p = 0; p < o.panels.n; p++) if (o.panels.p[p].on.is) for (size_t w = 0; w < r->parts.n; w++) if (same_text(r->parts.p[w].part.mat, o.panels.p[p].on.v)) { o.panels.p[p].on.v = o.parts.p[w].part.mat; break; }
    return o;
}
RecipeKey judge_names_key(Mem *m, const JudgeNames *n) {
    JsonOut o = json_out(m, false);
    json_open(&o, '[');
    for (size_t i = 0; i < n->n; i++) json_say(&o, n->p[i].name);
    json_close(&o, ']');
    blake3_hasher h;
    RecipeKey k;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, o.to.p, o.to.n);
    blake3_hasher_finalize(&h, k.c, sizeof k.c);
    return k;
}
static const char *name(const JudgeNames *n, const char *s) { for (size_t i = 0; i < n->n; i++) if (!strcmp(n->p[i].stands, s)) return n->p[i].name; return s; }
Ats judge_names_one(Mem *m, const JudgeNames *n, const Figure *f) {
    Ats of = {0};
    bool any = false;
    for (size_t i = 0; i < f->mats.n; i++) {
        size_t k = 0;
        while (strcmp(name(n, f->mats.p[k]), name(n, f->mats.p[i]))) k++;
        any |= k != i;
        PUSH(m, of, k);
    }
    if (!any) of.n = 0;
    return of;
}
static void slots(Mem *m, Mesh *mesh, Ids to) {
    const Ids *was = member_layer(mesh, "mat");
    if (!was) return;
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    for (size_t i = 0; i < was->n; i++) PUSH(m, d.u32, AT(to, was->p[i]));
    Layers own_ = {0};
    for (size_t i = 0; i < mesh->layers.n; i++) PUSH(m, own_, mesh->layers.p[i]);
    mesh->layers = own_;
    mesh_set(m, mesh, "mat", BY_FACE, &d);
}
Figure judge_names_merge(Mem *m, const Figure *f, Ats first) {
    Figure o = *f;
    bool known = f->look.materials.n == f->mats.n;
    Ats kept = {0};
    Ids to = {0};
    for (size_t i = 0; i < first.n; i++) if (first.p[i] == i) PUSH(m, kept, i);
    for (size_t i = 0; i < first.n; i++) { uint32_t k = 0; while (k < kept.n && kept.p[k] < first.p[i]) k++; PUSH(m, to, k); }
    slots(m, &o.mesh, to);
    o.fine = (FineParts){0};
    for (size_t i = 0; i < f->fine.n; i++) {
        FinePart p = f->fine.p[i];
        size_t cap = 0;
        Mesh *own_ = mem_grow(m, NULL, &cap, 1, sizeof *own_);
        *own_ = *p.mesh;
        p.slot = AT(to, p.slot);
        slots(m, own_, to);
        p.mesh = own_;
        PUSH(m, o.fine, p);
    }
    o.mats = (Words){0};
    for (size_t i = 0; i < kept.n; i++) PUSH(m, o.mats, AT(f->mats, kept.p[i]));
    if (known) { o.look.materials = (Jsons){0}; for (size_t i = 0; i < kept.n; i++) PUSH(m, o.look.materials, AT(f->look.materials, kept.p[i])); }
    return o;
}
static const char *put(Mem *m, const JudgeNames *n, const char *s) {
    if (!strchr(s, 1)) return s;
    for (size_t i = 0; i < n->n; i++) {
        const char *a = n->p[i].stands, *at;
        if (!strstr(s, a)) continue;
        const char *o = "";
        for (; (at = strstr(s, a)); s = at + strlen(a)) o = rig_words(m, "%s%.*s%s", o, (int)(at - s), s, n->p[i].name);
        s = rig_words(m, "%s%s", o, s);
    }
    return s;
}
static Words put_all(Mem *m, const JudgeNames *n, Words l) { Words o = {0}; for (size_t i = 0; i < l.n; i++) PUSH(m, o, put(m, n, l.p[i])); return o; }
/// Whether a material is as a plain one of that name is.
static bool as_plain(const Json *j, const Json *plain) {
    if (j->kind != JSON_OBJECT || j->n != plain->n) return false;
    const Json *t = json_get(j, "name"), *u = json_get(plain, "name");
    return t->kind == JSON_TEXT && t->n == u->n && (!t->n || !memcmp(t->text, u->text, t->n)) && (plain->n < 2 || json_get(j, "doubleSided")->kind == JSON_TRUE);
}
void judge_names_onto(Mem *m, const JudgeNames *n, Figure *f) {
    if (!n->n) return;
    Jsons look = {0};
    for (size_t i = 0; i < f->look.materials.n; i++) {
        Json j = f->look.materials.p[i];
        if (i < f->mats.n && strchr(f->mats.p[i], 1)) { Json was = fig_plain(m, f->mats.p[i]); if (as_plain(&j, &was)) j = fig_plain(m, put(m, n, f->mats.p[i])); }
        PUSH(m, look, j);
    }
    f->look.materials = look;
    f->mats = put_all(m, n, f->mats);
    f->parts = put_all(m, n, f->parts);
    f->named = put_all(m, n, f->named);
    f->notes = put_all(m, n, f->notes);
    f->hairy = put_all(m, n, f->hairy);
    OWN(f->clips);
    for (size_t i = 0; i < f->clips.n; i++) f->clips.p[i].notes = put_all(m, n, f->clips.p[i].notes);
    if (f->bare) {
        size_t cap = 0;
        Figure *b = mem_grow(m, NULL, &cap, 1, sizeof *b);
        *b = *f->bare;
        b->mats = put_all(m, n, b->mats);
        f->bare = b;
    }
}
Figure judge_names_told(Mem *m, const JudgeNames *n, const Figure *f, Ats first) {
    Figure o = n->n && first.n ? judge_names_merge(m, f, first) : *f;
    const Figure *bare = o.bare;
    o.bare = NULL;
    judge_names_onto(m, n, &o);
    o.bare = bare;
    return o;
}
