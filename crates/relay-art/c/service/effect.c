// What of an effect the service says: `findings` of src/fx/look.rs, and what an export writes of it. In a file of its own: c/fx has names that
// others here have too.
#include "call/call.h"
#include "fx/fx.h"
#include "tree/tree.h"
#include "service/effect.h"

/// More layers over each other than this, where it is thickest, is slow when it fills the screen; more particles at once than MANY are slow
/// whatever their size; the import makes FLAKES flakes of one effect.
#define LAYERS 6.f
#define MANY_AT_ONCE 5000.f
#define FLAKES 5000.f

static void say(Mem *m, Tree *to, const char *check, const char *message, const char *fix) {
    Tree *o = jot_object(m);
    jot_set(m, o, "check", jot_words(m, jot_t(check)));
    jot_set(m, o, "severity", jot_words(m, jot_t("warning")));
    jot_set(m, o, "message", jot_words(m, jot_t(message)));
    jot_set(m, o, "fix", jot_words(m, jot_t(fix)));
    jot_push(m, to, o);
}
static Tree *findings(Mem *m, const FxAsk *a) {
    float many, layers;
    Tree *l = jot_list(m);
    fx_cost(a, &many, &layers);
    if (fx_flies((FxKind)a->kind) && many > FLAKES) say(m, l, "fx_many", jot_fmt(m, "%s of them round the camera in a game; the import makes %s", jot_f32(m, many), jot_f32(m, FLAKES)), "a smaller many, or two effects with other sizes");
    else if (many > MANY_AT_ONCE) say(m, l, "fx_many", jot_fmt(m, "%s particles at once in a game", jot_f32(m, many)), "a smaller sparks");
    if (layers > LAYERS) say(m, l, "fx_overdraw", jot_fmt(m, "a pixel of it is drawn %.0f times over in a game: slow where it fills the screen", (double)layers), a->kind == FX_LIGHTNING ? "a smaller rate" : "a smaller wisps, or a higher speed, which has each gone sooner");
    return l;
}
static bool duty_of(Mem *m, const Json *said, Text name, FxAsk *a, const char **why) {
    StarRules rules = star_rules();
    Star *s = star_open(m, &rules);
    if (fx_read(s, said, name, a)) return true;
    *why = jot_word_of(m, star_wrong(s)->why);
    return false;
}
Tree *service_effect(Mem *m, const Json *said, Text name, const char **why) { FxAsk a; return duty_of(m, said, name, &a, why) ? findings(m, &a) : NULL; }
Tree *service_effect_out(Mem *m, const Json *said, Text name, const EffectThings *things, unsigned threads, EffectFiles *files, const char **why) {
    FxAsk a;
    if (!duty_of(m, said, name, &a, why)) return NULL;
    JsonOut j = json_out(m, false);
    FxPictures pics = {0};
    fx_written(m, &a, NULL, threads, &j, &pics);
    JsonWrong w;
    Tree *v = jot_read(m, (Text){(const char *)j.to.p, j.to.n}, &w);
    if (!v) { *why = "the facts of an effect are no JSON"; return NULL; }
    LIST(FxThing, FxThings);
    FxThings all = {0};
    for (size_t i = 0; i < things->n; i++) {
        const EffectThing *t = &things->p[i];
        LIST(Text, Texts);
        Texts names = {0};
        for (size_t k = 0; k < t->mats.n; k++) PUSH(m, names, jot_t(t->mats.p[k]));
        PUSH(m, all, (FxThing){jot_t(t->name), t->mesh, names.p, names.n, t->slot.p, t->slot.n});
    }
    FxSeats seats = fx_seats(m, &a, all.p, all.n);
    if (seats.n) {
        Tree *l = jot_list(m);
        for (size_t i = 0; i < seats.n; i++) {
            Tree *two = jot_list(m);
            for (int k = 0; k < 2; k++) { Tree *p = jot_list(m); for (int x = 0; x < 3; x++) jot_push(m, p, jot_real(m, round((double)seats.p[i].at[k].c[x] * 1e4) / 1e4)); jot_push(m, two, p); }
            jot_push(m, l, two);
        }
        jot_set(m, v, "seats", l);
    }
    for (size_t i = 0; i < pics.n; i++) PUSH(m, *files, (EffectFile){pics.p[i].name, pics.p[i].png});
    return v;
}
