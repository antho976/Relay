// Which forms there are, and who makes each.
#include "rough/in.h"

const char *const rough_KINDS[] = {"hound", "dog", "wolf", "fox", "cat", "panther", "lion", "bear", "boar", "pig", "rat", "horse", "cow", "goat", "deer", "dragon", "wyvern", "raptor",
    "bird", "eagle", "gull", "parrot", "fish", "shark", "human", "skull", "skeleton"};
const size_t rough_MANY = sizeof rough_KINDS / sizeof *rough_KINDS;
enum { BEASTS = 18, BIRDS = 4, FISHES = 2 };
static const RoughWay *way_of(const char *kind) {
    for (size_t i = 0; i < rough_MANY; i++) if (!strcmp(rough_KINDS[i], kind))
        return i < BEASTS ? &rough_BEAST : i < BEASTS + BIRDS ? &rough_BIRD : i < BEASTS + BIRDS + FISHES ? &rough_FISH : i + 2 < rough_MANY ? &rough_PERSON : i + 1 < rough_MANY ? &rough_SKULL : &rough_BONES;
    return NULL;
}
bool rough_is(const char *kind) { return way_of(kind) != NULL; }
RoughSliders rough_sliders(Mem *m, const char *kind) { const RoughWay *w = way_of(kind); return w ? w->sliders(m, kind) : (RoughSliders){0}; }
RoughSliders rough_sliders_of(Mem *m, const char *kind, const char *part) { return rough_set_in(kind, part) ? parts_sliders(m, kind, part) : rough_sliders(m, kind); }
static const RoughWay *way_to(const RoughAsk *a) { return rough_set_in(a->kind, a->part) ? &rough_PART : way_of(a->kind); }
RoughNames rough_poses(Mem *m, const char *kind) { const RoughWay *w = way_of(kind); return w ? w->poses(m, kind) : (RoughNames){0}; }
RoughNames rough_parts(Mem *m, const char *kind) {
    RoughNames o = {0};
    const RoughWay *w = way_of(kind);
    for (size_t i = 0; w && w->parts[i]; i++) PUSH(m, o, w->parts[i]);
    parts_named(m, kind, &o);
    return o;
}
RoughNames rough_bones(Mem *m, const char *kind) { const RoughWay *w = way_of(kind); return w && w->bones ? w->bones(m, kind) : (RoughNames){0}; }
static bool among(const RoughNames *w, const char *what) { for (size_t i = 0; i < w->n; i++) if (!strcmp(AT(*w, i), what)) return true; return false; }
/// What an ask may not say. The words of a recipe are looked at where it is read (call/form.c); this is for who asks otherwise.
static bool fits(Mem *m, const RoughAsk *a, const char **why) {
    if (!a->kind || !rough_is(a->kind)) { *why = "there is no form of that kind"; return false; }
    const RoughNames poses = rough_poses(m, a->kind), parts = rough_parts(m, a->kind);
    if (!among(&poses, a->pose) || (a->part[0] && !among(&parts, a->part))) { *why = "a form of that kind has no such pose or part"; return false; }
    if (!(a->height >= 0.f && a->height <= 100.f) || !(a->jaw >= 0.f && a->jaw <= 1.f)) { *why = "a form's height= is in metres, up to 100, and its jaw= from 0 to 1"; return false; }
    const RoughSliders all = rough_sliders_of(m, a->kind, a->part);
    for (size_t i = 0; i < a->sets.n; i++) {
        const RoughSet *s = &AT(a->sets, i);
        bool ok = false;
        for (size_t k = 0; k < all.n; k++) ok = ok || (!strcmp(AT(all, k).name, s->name) && s->v >= AT(all, k).least && s->v <= AT(all, k).most);
        if (!ok) { *why = rig_words(m, "%s= is no slider of a %s, or past what it may be", s->name, a->kind); return false; }
    }
    for (size_t i = 0; i < a->turns.n; i++) { V3 b = AT(a->turns, i).by; if (!(fabsf(b.c[0]) + fabsf(b.c[1]) + fabsf(b.c[2]) < 1e4f)) { *why = "turn= is in degrees"; return false; } }
    if (!(a->size >= 0.f && a->size < 1e3f) || !(len(a->up) < 1e6f)) { *why = "a part is of no size, or up is no way"; return false; }
    for (size_t i = 0; i < a->pts.n; i++) if (!(len(AT(a->pts, i)) < 1e4f)) { *why = "a part goes by a place that is none"; return false; }
    if (a->pulls.n && !(a->reach > 0.f && a->reach < 1e3f)) { *why = "a form's pulls reach nowhere"; return false; }
    for (size_t i = 0; i < a->pulls.n; i++) { const RoughPull *p = &AT(a->pulls, i); if (!(len(p->at) < 1e4f) || !(len(p->to) < 1e4f)) { *why = "a form is pulled to no place"; return false; } }
    return true;
}
bool rough_posed(Mem *m, const RoughAsk *a, RoughSpots *out, RoughPose *pose, const char **why) {
    if (!fits(m, a, why) || !way_to(a)->make(m, a, 1, NULL, out, pose, why)) return false;
    if (!a->pulls.n) return true;
    const KneadPull p = knead_pull(m, a);
    for (size_t i = 0; i < out->n; i++) AT(*out, i).at = knead_drawn(&p, AT(*out, i).at);
    return true;
}
bool rough_spots(Mem *m, const RoughAsk *a, RoughSpots *out, const char **why) { return rough_posed(m, a, out, NULL, why); }
bool rough_steps(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *out, const char **why) {
    if (!fits(m, a, why) || !way_to(a)->make(m, a, threads, out, NULL, NULL, why)) return false;
    if (!a->pulls.n) return true;
    const KneadPull p = knead_pull(m, a);
    knead_pulled(&p, out, threads);
    return true;
}
bool rough_like(Mem *m, const char *like, RoughNear near, const char **why) {
    HumanRecipe h;
    bool aged = false;
    return human_of("human", &h) && human_say(m, &h, like, (NearAsk){near.of, near.near}, &aged, why);
}
