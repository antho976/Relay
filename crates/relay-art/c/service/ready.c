// `ready`: a model from anywhere as a game's engine wants it (c/ready): what it lacks, and with `out` the same model with all of that done. Its form, its UVs and its look stay.
#include "service/in.h"
#include "model/npz.h"
#include "others/brought.h"
#include "probe/pack.h"
#include "ready/ready.h"
#include <errno.h>
#include <unistd.h>

static const char *stem_of(Mem *m, const char *rel) { const char *s = strrchr(rel, '/') ? strrchr(rel, '/') + 1 : rel, *dot = strrchr(s, '.'); return jot_word_of(m, (Text){s, dot && dot != s ? (size_t)(dot - s) : strlen(s)}); }
static bool three(const Tree *t, V3 *out) { double x; if (t->kind != JSON_LIST || t->n != 3) return false; for (size_t i = 0; i < 3; i++) { if (!jot_f64(t->p[i].is, &x) || !(fabs(x) < 1e6)) return false; out->c[i] = (float)x; } return true; }
/// -1 where nothing is said, else whether it is wanted.
static bool wanted(Duty *a, const char *key, int *out) {
    const Tree *t = jot_get(a->req, key);
    if (jot_none(t)) return true;
    if (!jot_yes(t) && !jot_no(t)) { a->wrong = service_fail(a->m, "ready's %s is true or false", key); return false; }
    *out = jot_yes(t);
    return true;
}
static bool sockets_of(Duty *a, ReadySpots *out) {
    const Tree *t = jot_get(a->req, "sockets");
    static const char *const HOW = "ready's sockets are places by their names, metres as the file lies now: {\"Muzzle\": [0, -.3, .1], \"Grip\": {\"at\": [0, 0, 0], \"rot\": [0, 0, 90]}}";
    if (jot_none(t)) return true;
    if (t->kind != JSON_OBJECT || t->n > 256) return WRONG(a, "%s", HOW);
    for (size_t i = 0; i < t->n; i++) {
        const Tree *x = t->p[i].is;
        V3 at, rot = v3(0.f, 0.f, 0.f);
        const char *name = ready_name(a->m, "", jot_word_of(a->m, t->p[i].key));
        if (!strncmp(name, "SOCKET_", 7)) name += 7;
        if (!three(x->kind == JSON_OBJECT ? jot_get(x, "at") : x, &at) || (!jot_none(jot_get(x, "rot")) && !three(jot_get(x, "rot"), &rot)) || !*name) return WRONG(a, "%s", HOW);
        // As it is written, but for what no name may have.
        if (t->p[i].key.n && (t->p[i].key.p[0] | 32) == (*name | 32)) name = jot_fmt(a->m, "%c%s", t->p[i].key.p[0], name + 1);
        PUSH(a->m, *out, ((ReadySpot){name, xf_at(wide(at), wide(rot)), true}));
    }
    return true;
}
static bool asked(Duty *a, const char *path, ReadyAsk *q) {
    Mem *m = a->m;
    double x;
    Text t;
    *q = (ReadyAsk){.stem = stem_of(m, path), .collision = -1, .light = -1, .names = -1, .pictures = -1, .one = -1, .only = SIZE_MAX, .threads = a->tool->threads};
    q->name = duty_said(a, a->req, "name"); q->up = duty_said(a, a->req, "up"); q->front = duty_said(a, a->req, "front");
    const Tree *kind = jot_get(a->req, "kind"), *pivot = jot_get(a->req, "pivot"), *hits = jot_get(a->req, "collision");
    if (!jot_none(kind)) {
        int k = 1;
        while (k < READY_KINDS && !jot_is(kind, ready_BUDGETS[k].name)) k++;
        if (k == READY_KINDS) return WRONG(a, "ready's kind is what it is for: \"hero\" (looked at close by), \"prop\" (one among many) or \"background\"");
        q->kind = (ReadyKind)k;
    }
    if (jot_word(pivot, &t)) q->pivot = jot_word_of(m, t); else if (!jot_none(pivot)) { if (!three(pivot, &q->pivot_at)) return WRONG(a, "ready's pivot is \"base\", \"top\", \"centre\", \"corner\", \"back\", \"keep\" or [x, y, z] in metres"); q->pivot_said = true; }
    if (duty_number(a->req, "height", &x)) { if (!(x > 0.)) return WRONG(a, "ready's height is metres, more than 0"); q->height = x; }
    if (duty_number(a->req, "size", &x)) { if (!(x > 0.)) return WRONG(a, "ready's size is its longest side in metres, more than 0"); q->size = x; }
    if (duty_number(a->req, "scale", &x)) { if (!(x > 0.)) return WRONG(a, "ready's scale is more than 0"); q->scale = x; }
    if (duty_number(a->req, "tris", &x)) { if (!(x >= 12. && x <= 1e7)) return WRONG(a, "ready's tris is how many triangles it may have, 12 to 10000000"); q->tris = (size_t)x; }
    if (jot_is(hits, "keep")) q->keep = true;
    else if (jot_f64(hits, &x)) { if (!(x >= 1. && x <= 64. && x == floor(x))) return WRONG(a, "ready's collision is how many convex pieces at most, 1 to 64, true, false or \"keep\""); q->pieces = (size_t)x; q->collision = 1; }
    else if (!wanted(a, "collision", &q->collision)) return false;
    return wanted(a, "light", &q->light) && wanted(a, "names", &q->names) && wanted(a, "pictures", &q->pictures) && wanted(a, "one", &q->one) && sockets_of(a, &q->sockets);
}
static void line(Mem *m, Tree *to, const ReadyFind *f, bool does) { jot_push(m, to, does && f->does ? jot_say(m, "%s: %s -> %s", f->check, f->says, f->does) : jot_say(m, "%s: %s", f->check, f->says)); }
/// What it is bumped into by beside the model itself, each piece in a colour of its own, as a model to be looked at.
static bool shown(Duty *a, const ReadyTold *t, const char **out) {
    static const char *const COLOR[8] = {"[0.8,0.12,0.08,1]", "[0.05,0.3,0.8,1]", "[0.1,0.55,0.12,1]", "[0.85,0.5,0.03,1]", "[0.4,0.08,0.6,1]", "[0.02,0.5,0.5,1]", "[0.8,0.2,0.45,1]", "[0.45,0.4,0.06,1]"};
    Mem *m = a->m;
    Bytes json = {0}, glb = {0};
    ReadyModel is = {0};
    JsonWrong w;
    V3s at = {0};
    Tris tris = {0};
    Ids mat = {0};
    Box3 b;
    if (!t->hulls.n || !mesh_box(&t->body, &b)) return false;
    const char *grey = "{\"materials\":[{\"name\":\"Model\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.5,0.5,0.5,1],\"metallicFactor\":0}}";
    bytes_put(m, &json, grey, strlen(grey));
    for (int i = 0; i < 8; i++) { const char *s = jot_fmt(m, ",{\"name\":\"Piece%d\",\"doubleSided\":true,\"pbrMetallicRoughness\":{\"baseColorFactor\":%s,\"metallicFactor\":0,\"roughnessFactor\":0.8}}", i, COLOR[i]); bytes_put(m, &json, s, strlen(s)); }
    bytes_put(m, &json, "]}", 2);
    is.doc = jot_read(m, (Text){(const char *)json.p, json.n}, &w);
    if (!is.doc) return false;
    // To the right of it as it is seen from the front and the side.
    const V3 by = v3((b.hi.c[0] - b.lo.c[0]) * 1.2f, 0.f, 0.f);
    for (size_t i = 0; i < t->body.at.n; i++) PUSH(m, at, t->body.at.p[i]);
    for (size_t i = 0; i + 2 < t->body.corners.n; i += 3) { PUSH(m, tris, ((Tri){{t->body.corners.p[i], t->body.corners.p[i + 1], t->body.corners.p[i + 2]}})); PUSH(m, mat, 0); }
    for (size_t h = 0; h < t->hulls.n; h++) {
        const ReadyHull *q = &t->hulls.p[h];
        const uint32_t first = (uint32_t)at.n;
        for (size_t i = 0; i < q->at.n; i++) PUSH(m, at, add(q->at.p[i], by));
        for (size_t i = 0; i < q->tris.n; i++) { PUSH(m, tris, ((Tri){{first + q->tris.p[i].v[0], first + q->tris.p[i].v[1], first + q->tris.p[i].v[2]}})); PUSH(m, mat, 1 + (uint32_t)h % 8); }
    }
    is.body = mesh_of_tris(m, at, tris);
    const Data d = {.kind = OF_U32, .u32 = mat};
    if (!mesh_give(m, &is.body, "mat", BY_FACE, &d) || ready_written(m, &is, "seen", &(ReadyHulls){0}, &(ReadySpots){0}, &(ReadyPics){0}, &glb)) return false;
    const char *rel = jot_fmt(m, ".relay-art/ready/%s.glb", t->name), *to = service_inside(m, a->root, jot_t(rel), &a->wrong);
    if (!to || service_write(m, to, glb.p, glb.n)) { a->wrong = NULL; return false; }
    Tree *q = jot_object(m), *from = jot_list(m);
    const Tree *was = a->req, *roots = jot_get(a->req, "write_roots");
    jot_set(m, q, "root", jot_words(m, jot_t(a->root)));
    if (!jot_none(roots)) jot_set(m, q, "write_roots", jot_copy(m, roots));
    jot_set(m, q, "path", jot_words(m, jot_t(rel)));
    jot_push(m, from, jot_words(m, jot_t("3/4")));
    jot_set(m, q, "from", from);
    jot_set(m, q, "overlay", jot_words(m, jot_t("lit")));
    jot_set(m, q, "size", jot_whole(m, 640));
    a->req = q;
    const Tree *v = duty_do_view(a);
    a->req = was;
    a->wrong = NULL;
    (void)unlink(to);
    Text p;
    if (!v || !jot_word(jot_get(v, "path"), &p)) return false;
    *out = jot_word_of(m, p);
    return true;
}
Tree *duty_do_ready(Duty *a) {
    Mem *m = a->m;
    const char *path = duty_said(a, a->req, "path"), *out = duty_said(a, a->req, "out"), *why;
    ReadyAsk q;
    int each = 0;
    if (!path) return WRONG(a, "ready needs path: a model from anywhere (.glb, .gltf, .obj, .ply, .stl, .npz)");
    if (jot_ends(jot_t(path), ".star")) return WRONG(a, "%s is a recipe: it says all of this itself, a.texture(.., lightmap=True).done(collide=\"mesh\"), and art_export writes it", path);
    if (jot_ends(jot_t(path), ".fbx")) return WRONG(a, "%s: art_convert(\"%s\", \"%s.glb\") first, then this", path, path, stem_of(m, path));
    if (!asked(a, path, &q) || !wanted(a, "each", &each)) return NULL;
    if (out && !each && !jot_ends(jot_t(out), ".glb")) return WRONG(a, "ready's out is a .glb inside the worktree (with each=true a folder)");
    if (out && each && jot_ends(jot_t(out), ".glb")) return WRONG(a, "with each=true out is a folder: each thing is a file of its own there");
    if (out && !strcmp(out, path)) return WRONG(a, "out is another file than path: what came from elsewhere stays as it was");
    if (each && (q.name || q.sockets.n)) return WRONG(a, "name and sockets are of one thing: with each=true all have their own names");
    const char *p = service_inside(m, a->root, jot_t(path), &a->wrong);
    if (!p) return NULL;
    Bytes b = {0};
    if ((why = brought_no(m, path)) || (why = service_read(m, p, false, &b))) return WRONG(a, "%s: %s", path, why);
    if (import_is_npz(b.p, b.n)) { Bytes glb = {0}; if ((why = import_npz(m, b.p, b.n, &q.screen, &glb))) return WRONG(a, "%s: it %s", path, why); b = glb; if ((why = probe_plain(m, &b, false))) return WRONG(a, "%s: %s", path, why); }
    if (b.n < 20 || memcmp(b.p, "glTF", 4)) return WRONG(a, "%s is no model that is read here: .glb, .gltf, .obj, .ply, .stl or .npz", path);
    q.write = out != NULL;
    const double begun = service_clock();
    Tree *v = jot_object(m), *did = jot_list(m), *left = jot_list(m), *is = jot_list(m), *made = jot_list(m);
    ReadyTold t = {0};
    size_t n = 1;
    if (each) {
        Mem own;
        ReadyModel all;
        mem_open(&own);
        why = ready_read(&own, b.p, b.n, SIZE_MAX, q.threads, &all);
        n = all.things.n;
        if (why) why = jot_fmt(m, "%s", why); else if (n < 2) why = "it holds one thing: leave each out"; else if (n > 1000) why = "it holds more than 1000 things";
        mem_close(&own);
        if (why) return WRONG(a, "%s: %s", path, why);
    }
    Words names = {0};
    for (size_t i = 0; i < n; i++) {
        Mem own;
        Bytes file = {0};
        ReadyTold one = {0}, again = {0};
        if (!duty_goes_on(a)) return WRONG(a, "it was stopped");
        mem_open(&own);
        if (each) q.only = i;
        why = ready_made(&own, b.p, b.n, &q, &file, &one);
        if (!why && out && !one.ours) {
            // What was written is looked at like any other: what it still lacks is told.
            ReadyAsk after = {.stem = q.stem, .kind = q.kind, .collision = q.collision == 0 ? 0 : -1, .light = q.light == 0 ? 0 : -1, .names = q.names, .pictures = q.pictures, .one = 0, .keep = true, .only = SIZE_MAX, .threads = q.threads};
            Bytes none = {0}, copy_ = {0};
            bytes_put(&own, &copy_, file.p, file.n);
            why = probe_plain(&own, &copy_, false);
            if (!why) why = ready_made(&own, copy_.p, copy_.n, &after, &none, &again);
            if (why) why = jot_fmt(&own, "what was made of it cannot be read again: %s", why);
        }
        if (why) { a->wrong = service_fail(m, "%s: %s", path, why); mem_close(&own); return NULL; }
        if (one.ours && out) { mem_close(&own); return WRONG(a, "%s was written by this tool: its recipe says all of this, a.texture(.., lightmap=True).done(collide=\"mesh\"), a.socket(..); without out= this says what it lacks", path); }
        const char *to = out;
        if (each && out) {
            // Two of one name are two files.
            const char *name = one.name;
            for (size_t k = 0, c = 2; k < names.n; k++) if (!strcasecmp(names.p[k], name)) { name = jot_fmt(&own, "%s_%zu", one.name, c++); k = SIZE_MAX; }
            PUSH(m, names, jot_fmt(m, "%s", name));
            to = jot_fmt(m, "%s%s%s.glb", out, jot_ends(jot_t(out), "/") ? "" : "/", name);
        }
        if (out) {
            const char *full = service_inside(m, a->root, jot_t(to), &a->wrong);
            if (!full) { mem_close(&own); return NULL; }
            if ((why = service_write(m, full, file.p, file.n))) { a->wrong = service_fail(m, "%s: %s", to, why); mem_close(&own); return NULL; }
        }
        for (size_t k = 0; k < one.finds.n && !each; k++) line(m, one.finds.p[k].does && !one.ours ? did : left, &one.finds.p[k], true);
        for (size_t k = 0; k < again.finds.n; k++) if (again.finds.p[k].does) jot_push(m, left, jot_say(m, "%s%sstill %s: %s", each ? one.name : "", each ? ": " : "", again.finds.p[k].check, again.finds.p[k].says));
        for (size_t k = 0; k < one.facts.n && !each; k++) jot_push(m, is, jot_words(m, jot_t(one.facts.p[k])));
        if (each) {
            const char *l = one.name;
            for (size_t k = 0; k < one.finds.n; k++) if (one.finds.p[k].does) l = jot_fmt(&own, "%s%s %s", l, l == one.name ? ":" : ",", one.finds.p[k].check);
            jot_push(m, made, jot_words(m, jot_t(l)));
            for (size_t k = 0; k < one.finds.n; k++) if (!one.finds.p[k].does) jot_push(m, left, jot_say(m, "%s: %s: %s", one.name, one.finds.p[k].check, one.finds.p[k].says));
        } else MEM_KEEP(m, &own, MEM_ROOT(one));
        if (!each) t = one;
        mem_close(&own);
    }
    if (!each) jot_set(m, v, "name", jot_words(m, jot_t(t.name)));
    if (out) jot_set(m, v, "written", jot_words(m, jot_t(out)));
    if (each) jot_set(m, v, out ? "made" : "would_do", made);
    if (did->n) jot_set(m, v, out ? "did" : "out_does", did);
    if (left->n) jot_set(m, v, each || !t.ours ? "yours" : "lacks", left);
    if (!did->n && !left->n && !each) jot_set(m, v, "lacks", jot_words(m, jot_t("nothing")));
    if (is->n) jot_set(m, v, "is", is);
    if (out && !each && t.light_set > 0) jot_set(m, v, "unreal", jot_say(m, "collision and sockets come in by their names. For baked light alone: Light Map Coordinate Index %d, Light Map Resolution %u", t.light_set, (unsigned)t.light_side));
    const char *picture = NULL;
    if (out && !each && t.hulls.n && shown(a, &t, &picture)) jot_set(m, v, "picture", jot_words(m, jot_t(picture)));
    jot_set(m, v, "s", jot_real(m, round((service_clock() - begun) * 10.) / 10.));
    return v;
}
