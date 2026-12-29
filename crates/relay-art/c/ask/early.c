// What can be told of a picture from its recipe's text alone. src/render/early.rs.
#include "ask/call.h"

typedef struct { Mem *m; Star *s; const char **why; } Told;
static Text text(const char *s) { return (Text){s, strlen(s)}; }
static const char *word(Mem *m, Text t) { return ask_say(m, "%.*s", (int)t.n, t.p); }
static bool no(const Told *t, const char *name, const char *what, const DrawNames *all) {
    const char *near = star_nearest(t->s, text(name), all->p, all->n);
    Text q = opts_quoted(t->s, text(name));
    if (near) { Text n = opts_quoted(t->s, text(near)); *t->why = ask_say(t->m, "%s %.*s; did you mean %.*s?", what, (int)q.n, q.p, (int)n.n, n.p); return false; }
    Text l = all->n ? opts_listed(t->s, all->p, all->n) : text("none");
    *t->why = ask_say(t->m, "%s %.*s; there %s %.*s", what, (int)q.n, q.p, all->n == 1 ? "is" : "are", (int)l.n, l.p);
    return false;
}
static bool has(const DrawNames *l, const char *n) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], n)) return true; return false; }
static void once(Mem *m, DrawNames *l, const char *n) { if (!has(l, n)) PUSH(m, *l, n); }
static const RFigureRecipe *figure_of(const RRecipe *r, const char *name) { for (size_t i = 0; i < r->figures.n; i++) if (recipe_is(r->figures.p[i].name, name)) return &r->figures.p[i]; return NULL; }
static bool ends(const char *s, const char *end) { size_t n = strlen(s), k = strlen(end); return n >= k && !memcmp(s + n - k, end, k); }
/// Whether no file brings clips of its own, and it is none of a crowd (c/folk), who all walk and stand.
static bool told(const RFigureRecipe *f) { return !f->base && !f->sim && !f->stage && !f->folk; }

bool ask_early(Mem *m, Star *s, const RRecipe *r, const char *rel, const ThingAsk *const *things, size_t n, const Ask *ask, const char **why) {
    Told t = {m, s, why};
    DrawNames all = {0};
    LIST(const ThingAsk *, Own);
    Own own = {0};
    for (size_t i = 0; i < r->assets.n; i++) if (r->assets.p[i].done) PUSH(m, all, word(m, r->assets.p[i].name));
    for (size_t i = 0; i < r->figures.n; i++) PUSH(m, all, word(m, r->figures.p[i].name));
    for (size_t i = 0; i < n; i++) if (!strchr(things[i]->of, '.')) PUSH(m, own, things[i]);
    for (size_t i = 0; i < own.n; i++) {
        const char *of = own.p[i]->of;
        bool is = has(&all, of);
        for (size_t k = 0; k < r->assets.n && !is; k++) { Text a = r->assets.p[k].name; is = !strncmp(of, a.p, a.n) && !strncmp(of + a.n, "_S", 2); }
        if (!is) return no(&t, of, ask_say(m, "%s makes no", rel), &all);
    }
    // ---- clips, where no file brings its own
    bool plain = true;
    DrawNames clips = {0};
    for (size_t i = 0; i < own.n; i++) {
        const RFigureRecipe *f = figure_of(r, own.p[i]->of);
        if (!f) continue;
        DrawNames have = {0};
        for (size_t k = 0; k < f->clips.n; k++) { const char *c = word(m, f->clips.p[k].name); PUSH(m, have, c); PUSH(m, clips, c); }
        plain &= told(f);
        if (own.p[i]->clip && told(f) && !has(&have, own.p[i]->clip)) return no(&t, own.p[i]->clip, ask_say(m, "%.*s has no clip", (int)f->name.n, f->name.p), &have);
    }
    const char *whole = ask->has_sheet && ask->sheet.clip ? ask->sheet.clip : ask->has_video ? ask->video.clip : NULL;
    if (whole && own.n == n && plain && !has(&clips, whole)) return no(&t, whole, "nothing in the picture has a clip", &clips);
    // ---- what the camera looks at, where there is no body with bones and pieces of its own
    DrawNames names = {0}, sets = {0};
    size_t made = 0;
    for (size_t i = 0; i < own.n; i++) for (size_t k = 0; k < r->assets.n; k++) {
        const RAssetRecipe *a = &r->assets.p[k];
        if (!recipe_is(a->name, own.p[i]->of)) continue;
        const char *name = word(m, a->name);
        made++;
        once(m, &names, name);
        once(m, &names, ask_say(m, "M_%s", strncmp(name, "SM_", 3) ? name : name + 3));
        for (size_t p = 0; p < a->parts.n; p++) { once(m, &names, word(m, a->parts.p[p].mat)); if (a->parts.p[p].inside.is) once(m, &names, word(m, a->parts.p[p].inside.v)); }
        for (size_t p = 0; a->texture && p < a->texture->sets.n; p++) PUSH(m, sets, word(m, a->texture->sets.p[p].name));
        break;
    }
    if (made < n) return true;
    for (size_t i = 0; i < sets.n; i++) once(m, &names, sets.p[i]);
    for (size_t i = 0; i <= ask->cameras.n; i++) {
        const EyeAsk *e = i ? &ask->cameras.p[i - 1] : &ask->camera;
        const char *looks[3] = {e->on_said ? e->on.of : NULL, e->named[0] ? e->to[0].of : NULL, e->named[1] ? e->to[1].of : NULL};
        for (int k = 0; k < 3; k++) {
            bool is = !looks[k];
            for (size_t j = 0; j < names.n && !is; j++) is = ends(names.p[j], looks[k]);
            if (!is) return no(&t, looks[k], "nothing in the picture is named", &names);
        }
    }
    return true;
}
