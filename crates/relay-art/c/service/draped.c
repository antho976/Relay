// `settle`, `taut` and `rays`: a maker's own mesh as cloth, a line drawn tight over things, and where rays meet them. The answers are files beside theirs.
#include "service/in.h"
#include "drape/ask.h"
#include "probe/pack.h"

static const char *read_in(void *of, Mem *m, const char *path, Bytes *out) {
    Duty *a = of;
    Tree *wrong = NULL;
    const char *p = service_inside(m, a->root, jot_t(path), &wrong), *why = NULL;
    if (!p) { Text t = {"cannot be read", 14}; (void)(wrong && jot_word(jot_get(jot_get(wrong, "error"), "message"), &t)); return jot_fmt(m, "%s: %.*s", path, TREE_T(t)); }
    if ((why = service_read(m, p, false, out)) || (why = probe_whole(m, p, out))) return jot_fmt(m, "%s: %s", path, why);
    return NULL;
}
/// Where the answer goes: `out`, or beside what was asked of with `as` before its end. NULL with `wrong`.
static const char *goes_to(Duty *a, const char *path, const char *as, bool npz, const char **rel) {
    Mem *m = a->m;
    const char *out = duty_said(a, a->req, "out");
    if (!out && path) { const char *dot = strrchr(path, '.'); out = jot_fmt(m, "%.*s.%s%s", (int)(dot ? (size_t)(dot - path) : strlen(path)), path, as, npz || !dot ? ".npz" : !strcasecmp(dot, ".gltf") ? ".glb" : dot); }
    if (!out) return WRONG(a, "out is where its answer goes: \"w/line.npz\"");
    const size_t n = strlen(out);
    if (path && !npz && (strlen(path) < 5 || !strrchr(path, '.') || (strcasecmp(strrchr(path, '.'), ".glb") && strcasecmp(strrchr(path, '.'), ".gltf")))) return WRONG(a, "%s is no .npz and no .glb", path);
    if (n < 5 || strcasecmp(out + n - 4, npz ? ".npz" : ".glb")) return WRONG(a, "out=%s: the answer is %s", out, npz ? "an .npz" : "a .glb, as what came in");
    *rel = out;
    return service_inside(m, a->root, jot_t(out), &a->wrong);
}
static bool asked_of(Duty *a, Json *ask) {
    const Text t = jot_text(a->m, a->req, false);
    JsonWrong w;
    if (json_read(a->m, t.p, t.n, ask, &w)) return true;
    a->wrong = service_fail(a->m, "%s", w.why);
    return false;
}
static Tree *answered(Duty *a, const char *rel, const char *to, const Bytes *file, double begun) {
    Mem *m = a->m;
    const char *why = service_write(m, to, file->p, file->n);
    if (why) return WRONG(a, "%s: %s", rel, why);
    Tree *v = jot_object(m);
    jot_set(m, v, "ok", jot_bool(m, true));
    jot_set(m, v, "out", jot_words(m, jot_t(rel)));
    jot_set(m, v, "s", jot_real(m, duty_round2(service_clock() - begun)));
    return v;
}
#define ASKER {.read = read_in, .go_on = duty_goes_on, .of = a, .threads = a->tool->threads}
static Tree *spot(Mem *m, const double at[3]) { Tree *l = jot_list(m); for (int k = 0; k < 3; k++) jot_push(m, l, jot_real(m, round(at[k] * 1e4) / 1e4)); return l; }
Tree *duty_do_settle(Duty *a) {
    Mem *m = a->m;
    const double begun = service_clock();
    const char *path = duty_said(a, a->req, "path"), *rel, *to;
    const DrapeAsker by = ASKER;
    DrapeAnswer d;
    Json ask;
    if (!path) return WRONG(a, "settle needs path: your cloth, an .npz of v and f, or a .glb. art_spec(\"settle\") has an example");
    if (!(to = goes_to(a, path, "settled", strlen(path) > 4 && !strcasecmp(path + strlen(path) - 4, ".npz"), &rel)) || !asked_of(a, &ask)) return NULL;
    const uint64_t id = service_doing(a->s, a->job, a->job ? a->job->file : "", jot_fmt(m, "%s: it falls", path));
    const char *why = drape_asked(m, &ask, &by, &d);
    service_done(a->s, id);
    if (why) return WRONG(a, "%s", why);
    Tree *v = answered(a, rel, to, &d.file, begun);
    if (!v) return NULL;
    jot_set(m, v, "points", jot_whole(m, (int64_t)d.points));
    if (!d.wrong.n) return v;
    Tree *l = jot_list(m);
    for (size_t i = 0; i < d.wrong.n && i < 8; i++) {
        Tree *o = jot_object(m);
        jot_set(m, o, "what", jot_words(m, jot_t(AT(d.wrong, i).what)));
        jot_set(m, o, "point", jot_whole(m, AT(d.wrong, i).point));
        jot_set(m, o, "at", spot(m, AT(d.wrong, i).at));
        jot_push(m, l, o);
    }
    jot_set(m, v, "wrong", l);
    return v;
}
Tree *duty_do_taut(Duty *a) {
    Mem *m = a->m;
    const double begun = service_clock();
    const char *rel, *to = goes_to(a, NULL, "", true, &rel);
    const DrapeAsker by = ASKER;
    DrapeLine d;
    Json ask;
    if (!to || !asked_of(a, &ask)) return NULL;
    const char *why = drape_line_asked(m, &ask, &by, &d);
    if (why) return WRONG(a, "%s", why);
    Tree *v = answered(a, rel, to, &d.file, begun), *l = jot_list(m);
    if (!v) return NULL;
    jot_set(m, v, "points", jot_whole(m, (int64_t)d.n));
    jot_set(m, v, "long", jot_real(m, round((double)d.long_ * 1e4) / 1e4));
    // Stretches where it lies on nothing, from and to along it.
    double gone = 0., from = -1.;
    for (size_t i = 0; i < d.n; i++) {
        const float *p = d.at + i * 3;
        if (i) gone += sqrt(pow((double)(p[0] - p[-3]), 2.) + pow((double)(p[1] - p[-2]), 2.) + pow((double)(p[2] - p[-1]), 2.));
        const bool off = !(d.off[i] < 0.002f);
        if (off && from < 0.) from = gone;
        if (from >= 0. && (!off || i + 1 == d.n)) {
            Tree *o = jot_list(m);
            jot_push(m, o, jot_real(m, round(from * 1e4) / 1e4));
            jot_push(m, o, jot_real(m, round(gone * 1e4) / 1e4));
            if (gone - from > 0.004) jot_push(m, l, o);
            from = -1.;
        }
    }
    if (l->n) jot_set(m, v, "off", l);
    return v;
}
Tree *duty_do_rays(Duty *a) {
    Mem *m = a->m;
    const double begun = service_clock();
    const char *path = duty_said(a, a->req, "path"), *rel, *to;
    const DrapeAsker by = ASKER;
    DrapeSeen d;
    Json ask;
    if (!(to = goes_to(a, path ? path : "rays", "met", true, &rel)) || !asked_of(a, &ask)) return NULL;
    const char *why = drape_rays_asked(m, &ask, &by, &d);
    if (why) return WRONG(a, "%s", why);
    Tree *v = answered(a, rel, to, &d.file, begun);
    if (!v) return NULL;
    jot_set(m, v, "rays", jot_whole(m, (int64_t)d.n));
    jot_set(m, v, "met", jot_whole(m, (int64_t)d.hit));
    return v;
}
