// `show`: what an agent puts before the person, in the Viewport tab of Relay's window. The tab reads `.relay-art/viewport/state.json` in the
// chat's folder and draws the .glb files beside it, each named by what it was made of. src/show.rs, whose head says the rest.
#include "service/body.h"
#include "model/npz.h"
#include "paint/shot.h"
#include "service/facts.h"
#include "service/packed.h"
#include <dirent.h>
#include <errno.h>
#include <float.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define FOLDER ".relay-art/viewport"
/// How many shown things stay within reach, and the most their files may hold together.
enum { STEPS = 8, OVERLAYS_N = 10, TAKES_N = 14, PINS = 24 };
#define ROOM ((uint64_t)400 << 20)
/// Said to the name of a file, so that one another version wrote is written again.
#define WRITTEN_BY "show 1"
static const char *const TAKES[TAKES_N] = {"path", "of", "title", "note", "clip", "time", "overlay", "turn", "tilt", "zoom", "at", "pins", "reference", "before"};
static const char *const OVERLAYS[OVERLAYS_N] = {"lit", "clay", "wire", "normals", "checker", "parts", "colour", "rough", "metal", "bones"};

static const char *said(Duty *a, const char *key) { Text t; if (!jot_word(jot_get(a->req, key), &t)) return NULL; t = jot_trim(t); return t.n ? jot_word_of(a->m, t) : NULL; }
/// A name that is not there, and the one that was probably meant.
static void *no(Duty *a, const char *what, const char *name, const char *const *have, size_t n) {
    Mem *m = a->m;
    const char *near = service_nearest(m, jot_t(name), have, n), *q = jot_quoted(m, jot_t(name)), *all = "";
    if (near) return WRONG(a, "it has no %s %s; did you mean %s?", what, q, jot_quoted(m, jot_t(near)));
    if (!n) return WRONG(a, "it has no %ss, so none named %s", what, q);
    for (size_t i = 0; i < n && i < 40; i++) all = jot_fmt(m, "%s%s%s", all, i ? ", " : "", have[i]);
    return n <= 40 ? WRONG(a, "it has no %s %s; it has %s", what, q, all) : WRONG(a, "it has no %s %s; it has %zu, the first %s", what, q, n, all);
}
static bool point(Duty *a, const Tree *v, const char *what, V3 *out) {
    bool ok = v->kind == JSON_LIST && v->n == 3;
    for (size_t k = 0; ok && k < 3; k++) { double x; ok = jot_f64(jot_at(v, k), &x) && fabs(x) < 1e6; if (ok) out->c[k] = (float)x; }
    return ok || WRONG(a, "%s is a point in metres, Z up: [x, y, z]", what);
}
/// Each row of white space one space, and no longer than `most_` letters.
static const char *cut(Mem *m, Text t, size_t most_) {
    Bytes o = {0};
    size_t many = 0, k, last = 0;
    bool gap = false;
    t = jot_trim(t);
    for (size_t at = 0; at < t.n; at += k) {
        if (jot_white(jot_letter(t, at, &k))) { gap = true; continue; }
        if (gap) { if (++many == most_) last = o.n; PUSH(m, o, ' '); }
        gap = false;
        if (++many == most_) last = o.n;
        bytes_put(m, &o, t.p + at, k);
    }
    return many <= most_ ? jot_word_of(m, (Text){(const char *)o.p, o.n}) : jot_fmt(m, "%.*s…", (int)last, (const char *)o.p);
}
/// A path as it is kept, so that `./art/x.star` is `art/x.star`.
static const char *plain(Mem *m, const char *rel) { Text t = jot_trim(jot_t(rel)); while (jot_starts(t, "./")) { t.p += 2; t.n -= 2; } return jot_word_of(m, t); }
static V3 y_up(V3 p) { return v3(p.c[0], p.c[2], -p.c[1]); }

// ---- what a step is of
typedef struct { const char *path; Words of; } From;
static const char *stem_of(Mem *m, const char *path) {
    size_t n = strlen(path);
    while (n && path[n - 1] == '/') n--;
    size_t from = n;
    while (from && path[from - 1] != '/') from--;
    if (n == from || (n - from == 2 && !memcmp(path + from, "..", 2))) return path;
    size_t dot = n;
    while (dot > from && path[dot - 1] != '.') dot--;
    return jot_word_of(m, (Text){path + from, dot > from + 1 ? dot - 1 - from : n - from});
}
static const char *name_of(Mem *m, const From *f) {
    const char *o = "";
    if (!f->of.n) return stem_of(m, f->path);
    for (size_t i = 0; i < f->of.n; i++) o = jot_fmt(m, "%s%s%s", o, i ? ", " : "", f->of.p[i]);
    return o;
}
static Tree *from_said(Mem *m, const From *f) {
    Tree *v = jot_object(m), *l = jot_list(m);
    for (size_t i = 0; i < f->of.n; i++) jot_push(m, l, jot_words(m, jot_t(f->of.p[i])));
    jot_set(m, v, "path", jot_words(m, jot_t(f->path)));
    if (l->n) jot_set(m, v, "of", l);
    return v;
}

// ---- the state, as the window reads it. A step is an object with its keys in one order; what is not said is left out.
typedef enum { S_WHOLE, S_TEXT, S_TEXT_IF, S_REAL_IF, S_YES_IF, S_FROM, S_CAMERA_IF, S_PINS_IF } StepKind;
static const struct { const char *key; StepKind kind; } STEP[] = {{"id", S_WHOLE}, {"title", S_TEXT}, {"note", S_TEXT_IF}, {"file", S_TEXT}, {"at", S_WHOLE}, {"from", S_FROM}, {"clip", S_TEXT_IF}, {"time", S_REAL_IF},
    {"overlay", S_TEXT_IF}, {"camera", S_CAMERA_IF}, {"pins", S_PINS_IF}, {"reference", S_TEXT_IF}, {"before", S_TEXT_IF}, {"compare", S_YES_IF}};
static bool place_said(Mem *m, const Tree *v, Tree *to, const char *key) {
    double x;
    float p[3];
    if (jot_none(v)) return true;
    if (v->kind != JSON_LIST || v->n != 3) return false;
    for (size_t k = 0; k < 3; k++) { if (!jot_f64(jot_at(v, k), &x)) return false; p[k] = (float)x; }
    jot_set(m, to, key, jot_reals32(m, p, 3));
    return true;
}
/// One of ours, read back; NULL: it is none.
static Tree *step_of(Mem *m, const Tree *v) {
    if (v->kind != JSON_OBJECT) return NULL;
    Tree *o = jot_object(m);
    for (size_t i = 0; i < sizeof STEP / sizeof *STEP; i++) {
        const char *key = STEP[i].key;
        const Tree *x = NULL;
        for (size_t k = 0; k < v->n; k++) if (recipe_is(v->p[k].key, key)) x = v->p[k].is;
        Text t;
        uint64_t n = 0;
        double d;
        switch (STEP[i].kind) {
        case S_WHOLE: if (x && !jot_u64(x, &n)) return NULL; jot_set(m, o, key, jot_whole(m, (int64_t)n)); break;
        case S_TEXT: if (x && !jot_word(x, &t)) return NULL; jot_set(m, o, key, jot_words(m, x ? t : jot_t(""))); break;
        case S_TEXT_IF: if (!x || jot_none(x)) break; if (!jot_word(x, &t)) return NULL; jot_set(m, o, key, jot_words(m, t)); break;
        case S_REAL_IF: if (!x || jot_none(x)) break; if (!jot_f64(x, &d)) return NULL; jot_set(m, o, key, jot_real(m, d)); break;
        case S_YES_IF: if (x && !jot_yes(x) && !jot_no(x)) return NULL; if (x && jot_yes(x)) jot_set(m, o, key, jot_bool(m, true)); break;
        case S_FROM: {
            From f = {"", {0}};
            if (x && x->kind != JSON_OBJECT) return NULL;
            for (size_t k = 0; x && k < x->n; k++) {
                const Tree *y = x->p[k].is;
                if (recipe_is(x->p[k].key, "path")) { if (!jot_word(y, &t)) return NULL; f.path = jot_word_of(m, t); }
                if (recipe_is(x->p[k].key, "of")) { if (y->kind != JSON_LIST) return NULL; for (size_t q = 0; q < y->n; q++) { if (!jot_word(y->p[q].is, &t)) return NULL; PUSH(m, f.of, jot_word_of(m, t)); } }
            }
            jot_set(m, o, key, from_said(m, &f));
            break;
        }
        case S_CAMERA_IF: {
            static const char *const OF[] = {"turn", "tilt", "zoom"};
            if (!x || jot_none(x)) break;
            if (x->kind != JSON_OBJECT) return NULL;
            Tree *c = jot_object(m);
            for (int k = 0; k < 3; k++) { const Tree *y = jot_get(x, OF[k]); if (jot_none(y)) continue; if (!jot_f64(y, &d)) return NULL; jot_set(m, c, OF[k], jot_real(m, d)); }
            if (!place_said(m, jot_get(x, "at"), c, "at")) return NULL;
            jot_set(m, o, key, c);
            break;
        }
        case S_PINS_IF: {
            if (!x) break;
            if (x->kind != JSON_LIST) return NULL;
            Tree *l = jot_list(m);
            for (size_t k = 0; k < x->n; k++) {
                const Tree *y = x->p[k].is, *text = jot_get(y, "text"), *part = jot_get(y, "part");
                Tree *pin = jot_object(m);
                if (y->kind != JSON_OBJECT || (!jot_none(text) && !jot_word(text, &t)) || (!jot_none(part) && !jot_word(part, &t))) return NULL;
                jot_set(m, pin, "text", jot_none(text) ? jot_words(m, jot_t("")) : jot_copy(m, text));
                if (!jot_none(part)) jot_set(m, pin, "part", jot_copy(m, part));
                if (!place_said(m, jot_get(y, "at"), pin, "at")) return NULL;
                jot_push(m, l, pin);
            }
            if (l->n) jot_set(m, o, key, l);
        }
        }
    }
    return o;
}
/// What is shown in the root; nothing when the file is missing or is not one of ours.
static Tree *state_read(Mem *m, const char *root) {
    Bytes b;
    JsonWrong w;
    Tree *none = jot_list(m), *l = jot_list(m);
    uint64_t v;
    if (service_read(m, jot_fmt(m, "%s/" FOLDER "/state.json", root), false, &b)) return none;
    const Tree *is = jot_read(m, (Text){(const char *)b.p, b.n}, &w);
    if (!is || !jot_u64(jot_get(is, "v"), &v) || v > UINT32_MAX || jot_get(is, "steps")->kind != JSON_LIST) return none;
    is = jot_get(is, "steps");
    for (size_t i = 0; i < is->n; i++) { Tree *s = step_of(m, is->p[i].is); if (!s) return none; jot_push(m, l, s); }
    return l;
}
static uint64_t size_at(const char *path) { struct stat s; return stat(path, &s) ? 0 : (uint64_t)s.st_size; }
/// Writes it whole, then takes away the files nothing in it names.
static bool state_write(Duty *a, Tree *steps) {
    Mem *m = a->m;
    const char *folder = service_inside(m, a->root, jot_t(FOLDER), &a->wrong), *why;
    if (!folder) return false;
    uint64_t room = 0;
    size_t keep = 0;
    Text t;
    for (size_t i = 0; i < steps->n && i < STEPS; i++) {
        if (jot_word(jot_get(steps->p[steps->n - 1 - i].is, "file"), &t)) room += size_at(jot_fmt(m, "%s/%.*s", folder, TREE_T(t)));
        if (i > 0 && room > ROOM) break;
        keep = i + 1;
    }
    Tree *left = jot_list(m), *v = jot_object(m);
    for (size_t i = steps->n - keep; i < steps->n; i++) jot_push(m, left, steps->p[i].is);
    jot_set(m, v, "v", jot_whole(m, 1));
    jot_set(m, v, "steps", left);
    t = jot_text(m, v, false);
    if ((why = service_write(m, jot_fmt(m, "%s/state.json", folder), t.p, t.n))) return WRONG(a, FOLDER "/state.json: %s", why);
    DIR *d = opendir(folder);
    for (struct dirent *e; d && (e = readdir(d));) {
        const char *n = e->d_name;
        size_t k = 0;
        while (k < 32 && ((n[k] >= '0' && n[k] <= '9') || ((n[k] | 32) >= 'a' && (n[k] | 32) <= 'f'))) k++;
        if (k < 32 || !n[32] || (!jot_ends(jot_t(n), ".glb") && !strstr(n, ".tmp"))) continue;
        bool named = false;
        for (size_t i = 0; i < left->n; i++) named |= jot_is(jot_get(left->p[i].is, "file"), n) || jot_is(jot_get(left->p[i].is, "before"), n);
        const char *path = jot_fmt(m, "%s/%s", folder, n);
        struct stat s;
        // One just written may be of a call that has yet to name it.
        if (!named && !lstat(path, &s) && time(NULL) - s.st_mtim.tv_sec > 60) unlink(path);
    }
    if (d) closedir(d);
    return true;
}

/// An asset's file with its pictures in it, wherever the recipe puts them for the game.
Maps duty_within(Mem *m, const Maps *x) {
    Maps o = *x;
    o.out = OUT_GLB;
    o.others = (MapsList){0};
    for (size_t i = 0; i < x->others.n; i++) PUSH(m, o.others, duty_within(m, &x->others.p[i]));
    return o;
}

// ---- the file that is drawn
typedef enum { SHOWN_ASSET, SHOWN_SCENE, SHOWN_TILE, SHOWN_FILE, SHOWN_BODY } ShownKind;
typedef struct { const char *name; V3 put; ShownKind kind; const BuiltOne *one; const RTile *tile; Mesh slab; const Maps *maps; Bytes file; const char *path; const DutyBody *body; const struct Figure *is; const FigMaps *worn; } Shown1;
LIST(Shown1, Things);
/// A part as the window names it, with the line that made it ("" for none).
typedef struct { const char *name, *from; } PartSaid;
LIST(PartSaid, PartsSaid);
typedef struct { const char *key; Things things; Made made; const RPlaceds *placed; const DecalLots *marks; } Shown;
static const char *file_of(Mem *m, const Shown *s) { return jot_fmt(m, "%s.glb", s->key); }

static void box_of(const Shown *s, const Shown1 *t, V3 *lo, V3 *hi) {
    Box3 b = {0};
    const Mesh *of = t->kind == SHOWN_ASSET ? &t->one->built->mesh : t->kind == SHOWN_TILE ? &t->slab : t->kind == SHOWN_BODY ? service_mesh(t->is).mesh : NULL;
    bool any = of && mesh_box(of, &b);
    for (size_t i = 0; t->kind == SHOWN_SCENE && i < s->placed->n; i++) {
        const RPlaced *p = &s->placed->p[i];
        const BuiltOne *o = NULL;
        for (size_t k = 0; k < s->made.ones.n && !o; k++) if (recipe_is(p->mesh, s->made.ones.p[k].name)) o = &s->made.ones.p[k];
        Box3 own;
        if (!o || !mesh_box(&o->built->mesh, &own)) continue;
        const Xf at = xf_at(d3(p->at.c[0], p->at.c[1], p->at.c[2]), d3(p->rot.c[0], p->rot.c[1], p->rot.c[2]));
        for (int c = 0; c < 8; c++) {
            const V3 q = xf_point(&at, v3(c & 1 ? own.hi.c[0] : own.lo.c[0], c & 2 ? own.hi.c[1] : own.lo.c[1], c & 4 ? own.hi.c[2] : own.lo.c[2]));
            if (!any) b = (Box3){q, q};
            any = true;
            for (int k = 0; k < 3; k++) { b.lo.c[k] = leastf(b.lo.c[k], q.c[k]); b.hi.c[k] = mostf(b.hi.c[k], q.c[k]); }
        }
    }
    *lo = any ? b.lo : v3(0.f, 0.f, 0.f);
    *hi = any ? b.hi : v3(0.f, 0.f, 0.f);
}
/// Rows of things that nothing places, a step between them, on one floor.
static void side_by_side(Mem *m, const Shown *s, Things *l) {
    size_t n = l->n, first = 0;
    if (n < 2) return;
    LIST(Box3, Rooms);
    Rooms r = {0};
    double mean = -0., all_ = -0.;
    float deep = 0.f, widest = 0.f, x = 0.f, y = 0.f, row = 0.f;
#define SIZE(i, k) (r.p[i].hi.c[k] - r.p[i].lo.c[k])
    for (size_t i = 0; i < n; i++) {
        Box3 b;
        box_of(s, &l->p[i], &b.lo, &b.hi);
        PUSH(m, r, b);
        mean += (double)mostf(SIZE(i, 0), SIZE(i, 1));
        all_ += (double)SIZE(i, 0);
        deep = mostf(deep, SIZE(i, 1));
        widest = mostf(widest, SIZE(i, 0));
    }
    float gap = mostf((float)mean / (float)n * 0.25f, 0.02f), all = (float)all_;
    // About twice as wide as it is deep; a handful stays one row.
    float wide_ = n <= 5 ? FLT_MAX : mostf(sqrtf((all + gap * (float)n) * (deep + gap) * 2.f), widest);
    for (size_t i = 0; i <= n; i++) {
        if (i == n || (x > 0.f && x + SIZE(i, 0) > wide_)) {
            for (size_t k = first; k < i; k++) l->p[k].put.c[0] -= (x - gap) / 2.f;
            if (i == n) return;
            y = y + row + gap;
            x = row = 0.f;
            first = i;
        }
        V3 low = r.p[i].lo;
        l->p[i].put = v3(x - low.c[0], y - low.c[1], -low.c[2]);
        x += SIZE(i, 0) + gap;
        row = mostf(row, SIZE(i, 1));
    }
}
/// Its parts as a person points at them, and which of these each number of the mesh's `part` layer is: what one line of a recipe made of one
/// material is one part.
static PartsSaid parts_said(Mem *m, const RRecipe *r, const Shown1 *t, Ids *of) {
    PartsSaid l = {0};
    if (t->kind != SHOWN_ASSET && !t->body) return l;
    const RAssetRecipe *a = t->body ? NULL : duty_asset(r, t->one->built->name);
    const RSpan *own = r->assets.n ? &r->assets.p[0].span : r->figures.n ? &r->figures.p[0].span : NULL;
    if (t->body) {
        const RWorns *worn = &t->body->recipe->parts;
        const FigureParts all = service_parts(m, t->is, worn->n);
        for (size_t i = 0; i < all.n; i++) {
            const RSpan *at = all.p[i].worn < worn->n ? &worn->p[all.p[i].worn].part.span : NULL;
            const PartSaid one = {all.p[i].name, !at ? "" : !own || recipe_alike(own->file, at->file) ? jot_fmt(m, "line %u", at->line) : jot_fmt(m, "%.*s:%u", TREE_T(at->file), at->line)};
            size_t k = 0;
            while (k < l.n && (strcmp(l.p[k].name, one.name) || strcmp(l.p[k].from, one.from))) k++;
            if (k == l.n) PUSH(m, l, one);
            PUSH(m, *of, (uint32_t)k);
        }
    }
    for (size_t i = 0; a && i < a->parts.n; i++) {
        const RPart *p = &a->parts.p[i];
        const char *line = !own || recipe_alike(own->file, p->span.file) ? jot_fmt(m, "line %u", p->span.line) : jot_fmt(m, "%.*s:%u", TREE_T(p->span.file), p->span.line);
        if (p->span.by && p->span.by != p->span.line) line = jot_fmt(m, "%s, from line %u", line, p->span.by);
        PartSaid one = {jot_fmt(m, "%.*s %s", TREE_T(p->mat), recipe_shape_name(&p->shape)), line};
        size_t k = 0;
        while (k < l.n && (strcmp(l.p[k].name, one.name) || strcmp(l.p[k].from, one.from))) k++;
        if (k == l.n) PUSH(m, l, one);
        PUSH(m, *of, (uint32_t)k);
    }
    // Two of a name are told apart by a number.
    Words bare = {0};
    for (size_t i = 0; i < l.n; i++) {
        size_t n = 1;
        for (size_t k = 0; k < i; k++) n += !strcmp(bare.p[k], l.p[i].name);
        PUSH(m, bare, l.p[i].name);
        if (n > 1) l.p[i].name = jot_fmt(m, "%s %zu", l.p[i].name, n);
    }
    return l;
}
static Tree *part_tree(Mem *m, const char *name, const char *from) { Tree *v = jot_object(m); jot_set(m, v, "name", jot_words(m, jot_t(name))); if (*from) jot_set(m, v, "from", jot_words(m, jot_t(from))); return v; }

static size_t asked_at(const Words *of, const char *name) { for (size_t i = 0; i < of->n; i++) if (!strcmp(of->p[i], name)) return i; return SIZE_MAX; }
/// What `from` names, as the one file the window draws; its key without making the file.
static bool shown_file(Duty *a, const From *from, Shown *out) {
    Mem *m = a->m;
    const char *rel = from->path, *why;
    *out = (Shown){0};
    // What is told to a key goes into one text, and is hashed at the end.
    Bytes told = {0};
    bytes_put(m, &told, WRITTEN_BY TOLD_ENGINE, strlen(WRITTEN_BY TOLD_ENGINE));
    // What another build of the program wrote is not taken for what this one would.
    const uint64_t build = shelf_build();
    bytes_put(m, &told, &build, sizeof build);
    if (duty_figure_file(rel)) {
        Bytes b;
        if (from->of.n) return WRONG(a, "%s is one file: leave out of=%s, or show the recipe it came from", rel, jot_quoted(m, jot_t(from->of.p[0])));
        const char *p = service_inside(m, a->root, jot_t(rel), &a->wrong);
        if (!p) return false;
        if ((why = service_read(m, p, false, &b)) || (why = import_over(m, &b))) return WRONG(a, "%s: %s", rel, service_near(m, p, rel, why));
        bytes_put(m, &told, b.p, b.n);
        if (!strcasecmp(rel + strlen(rel) - 4, ".fbx")) {
            FigureCall *k = duty_figures(a);
            struct Figure *f = fig_room(k->own);
            FigMaps *worn = NEW(m, FigMaps, {0});
            static const FigWant ALL;
            if (!service_figure(k, rel, NULL, &ALL, f, worn, NULL)) { a->wrong = k->wrong; return false; }
            PUSH(m, out->things, ((Shown1){.name = name_of(m, from), .kind = SHOWN_BODY, .is = f, .worn = worn}));
        } else PUSH(m, out->things, (Shown1){.name = name_of(m, from), .kind = SHOWN_FILE, .file = b, .path = p});
    } else {
        if (!jot_ends(jot_t(rel), ".star")) return WRONG(a, "%s: show takes a recipe (.star) or a model (.glb, .gltf, .fbx, .obj, .ply, .stl)", rel);
        if (!duty_made(a, rel, &from->of, &out->made)) return false;
        const RRecipe *r = out->made.r.recipe;
        const BuiltOnes *ones = &out->made.ones;
        JsonOut j = json_out(m, false);
        // A recipe that places things is shown as it places them.
        if (!from->of.n && (r->placed.n || !level_plain(r))) {
            const LevelAll *level;
            if (!duty_level(a, rel, &out->made, &level, NULL)) return false;
            out->placed = &level->placed;
            out->marks = &level->marks;
            for (size_t i = 0; i < ones->n; i++) bytes_put(m, &told, ones->p[i].built->key, 32);
            recipe_json(&j, recipe_way_RPlaceds(), out->placed);
            bytes_put(m, &told, j.to.p, j.to.n);
            for (size_t i = 0; i < level->marks.n; i++) for (size_t k = 0; k < r->tiles.n; k++) {
                const DecalLot *l = &level->marks.p[i];
                if (!recipe_alike(r->tiles.p[k].name, l->sheet)) continue;
                j = json_out(m, false);
                recipe_json(&j, recipe_way_RTile(), &r->tiles.p[k]);
                bytes_put(m, &told, j.to.p, j.to.n);
                bytes_put(m, &told, l->at.p, l->at.n * sizeof *l->at.p);
                bytes_put(m, &told, l->uv.p, l->uv.n * sizeof *l->uv.p);
            }
            PUSH(m, out->things, (Shown1){.name = name_of(m, from), .kind = SHOWN_SCENE});
        } else for (size_t i = 0; i < ones->n; i++) {
            const BuiltOne *o = &ones->p[i];
            if (o->is_piece || (from->of.n && !duty_among(&from->of, o->name))) continue;
            bytes_put(m, &told, o->built->key, 32);
            PUSH(m, out->things, (Shown1){.name = o->name, .kind = SHOWN_ASSET, .one = o});
        }
        DutyBodies bodies;
        if (!duty_bodies(a, rel, &out->made, &from->of, false, &bodies)) return false;
        for (size_t i = 0; i < bodies.n; i++) {
            const DutyBody *b = NEW(m, DutyBody, bodies.p[i]);
            FigMaps *worn = NEW(m, FigMaps, {0});
            if (b->maps) { const Maps in = duty_within(m, b->maps); make_figure_maps(m, &in, worn, a->tool->threads); }
            bytes_put(m, &told, b->all.key, 32);
            PUSH(m, out->things, ((Shown1){.name = b->name, .kind = SHOWN_BODY, .body = b, .is = b->all.is, .worn = worn}));
        }
        // Tiles are for painting with: one is shown when it is asked for, or there is nothing else.
        for (size_t i = 0; i < r->tiles.n; i++) {
            const RTile *t = &r->tiles.p[i];
            const char *name = jot_word_of(m, t->name);
            bool cached;
            if (from->of.n ? !duty_among(&from->of, name) : ones->n > 0 || bodies.n) continue;
            j = json_out(m, false);
            recipe_json(&j, recipe_way_RTile(), t);
            bytes_put(m, &told, j.to.p, j.to.n);
            Maps *maps = NEW(m, Maps, {0});
            if (!duty_tile(a, t, maps, &cached)) return false;
            PUSH(m, out->things, (Shown1){.name = name, .kind = SHOWN_TILE, .tile = t, .slab = shot_slab(m, (float)t->metres), .maps = maps});
        }
        // In the order they were asked for.
        for (size_t i = 1; i < out->things.n; i++) for (size_t k = i; k && asked_at(&from->of, out->things.p[k - 1].name) > asked_at(&from->of, out->things.p[k].name); k--) {
            Shown1 t = out->things.p[k];
            out->things.p[k] = out->things.p[k - 1];
            out->things.p[k - 1] = t;
        }
        if (!out->things.n) return WRONG(a, "%s makes nothing to show: end an asset with .done()", rel);
        side_by_side(m, out, &out->things);
    }
    for (size_t i = 0; i < out->things.n && out->things.p[i].kind != SHOWN_FILE; i++) {
        // Which lines made it is said in the file, and an edit above moves them.
        const Shown1 *t = &out->things.p[i];
        Ids of = {0};
        PartsSaid l = parts_said(m, out->made.r.recipe, t, &of);
        Tree *two = jot_list(m), *names = jot_list(m), *at = jot_list(m);
        for (size_t k = 0; k < l.n; k++) jot_push(m, names, part_tree(m, l.p[k].name, l.p[k].from));
        for (size_t k = 0; k < of.n; k++) jot_push(m, at, jot_whole(m, of.p[k]));
        jot_push(m, two, names);
        jot_push(m, two, at);
        Text text = jot_text(m, two, false);
        bytes_put(m, &told, t->name, strlen(t->name));
        bytes_put(m, &told, text.p, text.n);
    }
    ShelfKey key = shelf_key(told.p, told.n);
    char hex[33];
    for (int i = 0; i < 16; i++) snprintf(hex + 2 * i, 3, "%02x", key.b[i]);
    out->key = jot_word_of(m, jot_t(hex));
    return true;
}

void service_guess(Text name, float color[3], float *metal, float *rough, float *glass) {
    StuffGuess g = make_guess(NULL, name);
    memcpy(color, g.color, sizeof g.color);
    *metal = g.metal;
    *rough = g.rough;
    *glass = g.glass;
}
bool duty_file(Duty *a, const Built *b, Bytes *out) {
    Mem *m = a->m;
    const char *why = NULL;
    *out = b->glb;
    if (!b->painted || b->maps.out == OUT_GLB || b->maps.out == OUT_BOTH) return true;
    Maps in = duty_within(m, &b->maps);
    *out = make_glb(m, b->name, &b->mesh, b->mats, &b->collision, &in, &b->stuffs, NULL, &why);
    return !why || WRONG(a, "%s", why);
}
/// Of each surface, how many triangles in a row are of which part.
static Tree *runs(Mem *m, const Mesh *of, size_t slots, const Ids *parts, uint32_t first) {
    const Layer *p = mesh_layer(of, "part"), *s = mesh_layer(of, "mat");
    if (p && p->data.kind != OF_U32) p = NULL;
    if (s && s->data.kind != OF_U32) s = NULL;
    Tree *l = jot_list(m);
    Ids last = {0}, many = {0};
    if (!slots) slots = 1;
    for (size_t i = 0; i < slots; i++) { jot_push(m, l, jot_list(m)); PUSH(m, last, 0); PUSH(m, many, 0); }
#define CLOSE(i) do { if (many.p[i]) { Tree *two = jot_list(m); jot_push(m, two, jot_whole(m, last.p[i])); jot_push(m, two, jot_whole(m, many.p[i])); jot_push(m, l->p[i].is, two); } } while (0)
    for (size_t t = 0; t < faces_of(of); t++) {
        uint32_t n = p ? AT(p->data.u32, t) : UINT32_MAX, q = first + (n < parts->n ? parts->p[n] : 0), at = s ? AT(s->data.u32, t) : 0;
        if (at >= slots) continue;
        if (many.p[at] && last.p[at] == q) { many.p[at]++; continue; }
        CLOSE(at);
        last.p[at] = q;
        many.p[at] = 1;
    }
    for (size_t i = 0; i < slots; i++) CLOSE(i);
    return l;
}
/// With others beside it a thing is one part: what is pointed at is the thing.
static uint32_t whole_part(Mem *m, Tree *table, const char *name, const char *from, V3 at) {
    Tree *v = part_tree(m, name, from);
    if (at.c[0] != 0.f || at.c[1] != 0.f || at.c[2] != 0.f) jot_set(m, v, "at", jot_reals32(m, at.c, 3));
    jot_push(m, table, v);
    return (uint32_t)table->n - 1;
}
/// All of it as one .glb.
static bool whole_file(Duty *a, const Shown *s, Bytes *out) {
    Mem *m = a->m;
    const RRecipe *r = s->made.r.recipe;
    bool many = s->things.n > 1;
    Tree *table = jot_list(m);
    Packed *into = packed_open(m);
    const char *why = NULL;
    for (size_t i = 0; i < s->things.n && !why; i++) {
        const Shown1 *t = &s->things.p[i];
        PackedPiece p = {.name = t->name, .many = many};
        V3 at = y_up(t->put);
        PUSH(m, p.stands, (PackedStand){.put = t->put});
        if (t->kind == SHOWN_ASSET) {
            const Built *b = t->one->built;
            if (!duty_file(a, b, &p.glb)) return false;
            if (many) { p.runs = PACKED_ALL; p.all = whole_part(m, table, t->name, "", at); }
            else {
                Ids of = {0};
                PartsSaid l = parts_said(m, r, t, &of);
                uint32_t first = (uint32_t)table->n;
                for (size_t k = 0; k < l.n; k++) jot_push(m, table, part_tree(m, l.p[k].name, l.p[k].from));
                if (of.n) { p.runs = PACKED_EACH; p.each = runs(m, &b->mesh, b->mats.n, &of, first); }
            }
            why = packed_add(into, &p);
        } else if (t->kind == SHOWN_BODY) {
            const FigureMesh is = service_mesh(t->is);
            p.glb = service_glb(m, t->is, t->worn);
            if (many) { p.runs = PACKED_ALL; p.all = whole_part(m, table, t->name, "", at); }
            else {
                Ids of = {0};
                PartsSaid l = parts_said(m, r, t, &of);
                uint32_t first = (uint32_t)table->n;
                for (size_t k = 0; k < l.n; k++) jot_push(m, table, part_tree(m, l.p[k].name, l.p[k].from));
                if (of.n) { p.runs = PACKED_EACH; p.each = runs(m, is.mesh, is.many, &of, first); }
            }
            why = packed_add(into, &p);
        } else if (t->kind == SHOWN_TILE) {
            Maps in = duty_within(m, t->maps);
            Words mats = {0};
            Meshes none = {0};
            static const RStuffs NOTHING;
            PUSH(m, mats, t->maps->material);
            p.glb = make_glb(m, t->maps->material, &t->slab, mats, &none, &in, &NOTHING, NULL, &why);
            if (!why) why = packed_add(into, &p);
        } else if (t->kind == SHOWN_FILE) {
            if ((why = packed_gathered(m, a->root, &t->file, t->path, &p.glb))) break;
            p.stands.p[0].put = v3(0.f, 0.f, 0.f);
            why = packed_add(into, &p);
        } else {
            // A scene's assets each once, however often they stand in it.
            LIST(PackedPiece, Pieces);
            Pieces by = {0};
            Ids count = {0};
            for (size_t k = 0; k < s->placed->n; k++) {
                const RPlaced *q = &s->placed->p[k];
                const char *name = jot_word_of(m, q->mesh);
                const BuiltOne *o = duty_one(&s->made.ones, name);
                if (!o) continue;
                size_t n = 0;
                while (n < by.n && strcmp(by.p[n].name, name)) n++;
                if (n == by.n) { PUSH(m, by, (PackedPiece){.name = name, .many = many}); PUSH(m, count, 0); if (!duty_file(a, o->built, &by.p[n].glb)) return false; }
                const char *called = ++count.p[n] > 1 ? jot_fmt(m, "%s %u", name, count.p[n]) : name;
                uint32_t part = whole_part(m, table, called, jot_fmt(m, "line %u", q->span.line), at);
                Xf by_ = xf_move(wide(t->put)), stands = xf_at(d3(q->at.c[0], q->at.c[1], q->at.c[2]), d3(q->rot.c[0], q->rot.c[1], q->rot.c[2]));
                PUSH(m, by.p[n].stands, (PackedStand){.placed = true, .by = xf_after(&by_, &stands), .part = part});
            }
            for (size_t n = 0; n < by.n && !why; n++) why = packed_add(into, &by.p[n]);
            for (size_t n = 0; s->marks && n < s->marks->n && !why; n++) {
                const DecalLot *l = &s->marks->p[n];
                const RTile *tile = NULL;
                for (size_t k = 0; k < r->tiles.n; k++) if (recipe_alike(r->tiles.p[k].name, l->sheet)) tile = &r->tiles.p[k];
                Maps made, in;
                bool cached;
                if (!tile || !l->at.n) continue;
                if (!duty_tile(a, tile, &made, &cached)) return false;
                in = duty_within(m, &made);
                PackedPiece q = {.name = jot_word_of(m, l->sheet), .many = many};
                Words mats = {0};
                Meshes none = {0};
                static const RStuffs NOTHING;
                const Mesh skin = decal_skin(m, l, tile->metres, .001f);
                in.material = decal_mat(m, l->sheet);
                PUSH(m, mats, in.material);
                if (!(q.glb = make_glb(m, q.name, &skin, mats, &none, &in, &NOTHING, NULL, &why)).n) break;
                PUSH(m, q.stands, ((PackedStand){.placed = true, .by = xf_move(wide(t->put)), .part = whole_part(m, table, q.name, "", at)}));
                why = packed_add(into, &q);
            }
        }
    }
    if (why) return WRONG(a, "%s", why);
    *out = packed_done(into, table);
    return true;
}
/// Writes its file, unless one of the same things is there already.
static bool shown_write(Duty *a, const Shown *s) {
    Mem *m = a->m;
    const char *folder = service_inside(m, a->root, jot_t(FOLDER), &a->wrong), *why;
    if (!folder) return false;
    const char *path = jot_fmt(m, "%s/%s", folder, file_of(m, s)), *own = jot_fmt(m, "%s/.gitignore", folder);
    struct stat st;
    if (!stat(path, &st)) {
        // Used again: the next call to tidy up is not to take it for one left behind.
        (void)!utimensat(AT_FDCWD, path, (const struct timespec[2]){{.tv_nsec = UTIME_OMIT}, {.tv_nsec = UTIME_NOW}}, 0);
        return true;
    }
    Bytes b;
    if (!whole_file(a, s, &b)) return false;
    if ((why = service_write(m, path, b.p, b.n))) return WRONG(a, FOLDER "/%s: %s", file_of(m, s), why);
    // Nothing here is for the project's history, whatever its own .gitignore says.
    if (stat(own, &st) && (why = service_write(m, own, "*\n", 2))) return WRONG(a, FOLDER "/%s: %s", file_of(m, s), why);
    return true;
}
static bool facts_of(Duty *a, const Shown *s, ShownFacts *out) {
    Mem *m = a->m;
    Bytes b;
    if (!shown_write(a, s)) return false;
    const char *folder = service_inside(m, a->root, jot_t(FOLDER), &a->wrong), *why;
    if (!folder) return false;
    const char *path = jot_fmt(m, "%s/%s", folder, file_of(m, s));
    if ((why = service_read(m, path, false, &b))) return WRONG(a, "%s", why);
    why = service_facts(m, b.p, b.n, out);
    // One that lay there spoilt or cut short was taken for good, and refused each time it was asked for: it is written once more.
    if (why && !unlink(path)) {
        if (!shown_write(a, s)) return false;
        if ((why = service_read(m, path, false, &b))) return WRONG(a, "%s", why);
        why = service_facts(m, b.p, b.n, out);
    }
    return !why || WRONG(a, "the window cannot draw it: %s%s", why, strstr(why, "many") ? "; show fewer things of it with `of`" : "");
}

/// A picture beside the model, by what its bytes are and not by its name.
static const char *picture(Duty *a, const char *rel) {
    Mem *m = a->m;
    Bytes b;
    const char *p = service_inside(m, a->root, jot_t(rel), &a->wrong), *why;
    Tree *no_ = NULL;
    if (!p) return NULL;
    if ((why = service_read(m, p, false, &b))) return WRONG(a, "reference %s: %s", rel, service_near(m, p, rel, why));
    if (b.n < 12) return WRONG(a, "reference %s: failed to fill whole buffer", rel);
    if (memcmp(b.p, "\x89PNG", 4) && memcmp(b.p, "\xFF\xD8\xFF", 3) && (memcmp(b.p, "RIFF", 4) || memcmp(b.p + 8, "WEBP", 4))) return WRONG(a, "reference %s is not a PNG, a JPEG or a WebP picture", rel);
    const char *root = service_inside(m, a->root, jot_t("."), &no_);
    size_t n = root ? strlen(root) : 0;
    return n && !strncmp(p, root, n) && p[n] == '/' ? p + n + 1 : p;
}
static Tree *pins(Duty *a, const ShownFacts *f) {
    Mem *m = a->m;
    const Tree *asked = jot_get(a->req, "pins");
    Tree *l = jot_list(m);
    Text t;
#define HOW "pins is a list of {\"on\": a part or a bone, \"text\": ...} or {\"at\": [x, y, z], \"text\": ...}"
    if (jot_none(asked)) return l;
    if (asked->kind != JSON_LIST) return WRONG(a, HOW);
    if (asked->n > PINS) return WRONG(a, "%zu pins; a picture holds 24", asked->n);
    for (size_t i = 0; i < asked->n; i++) {
        const Tree *p = asked->p[i].is;
        Tree *pin = jot_object(m);
        if (!jot_word(jot_get(p, "text"), &t)) return WRONG(a, HOW);
        jot_set(m, pin, "text", jot_words(m, jot_t(cut(m, t, 120))));
        if (jot_word(jot_get(p, "on"), &t) || jot_word(jot_get(p, "part"), &t) || jot_word(jot_get(p, "at"), &t)) {
            // The window finds where that is, on the model as it is by then.
            Words all = {0};
            for (size_t k = 0; k < f->parts.n; k++) PUSH(m, all, f->parts.p[k]);
            for (size_t k = 0; k < f->bones.n; k++) PUSH(m, all, f->bones.p[k]);
            const char *name = jot_word_of(m, t);
            if (!duty_among(&all, name)) return no(a, "part or bone", name, all.p, all.n);
            jot_set(m, pin, "part", jot_words(m, t));
        } else if (jot_none(jot_get(p, "at"))) return WRONG(a, HOW);
        else {
            V3 at;
            if (!point(a, jot_get(p, "at"), "a pin's at", &at)) return NULL;
            at = y_up(at);
            jot_set(m, pin, "at", jot_reals32(m, at.c, 3));
        }
        jot_push(m, l, pin);
    }
    return l;
}
static bool finite_of(const Tree *req, const char *key, double *out) { return jot_f64(jot_get(req, key), out) && isfinite(*out); }

Tree *duty_do_show(Duty *a) {
    Mem *m = a->m;
    Text t;
    double x;
    for (size_t i = 0; i < a->req->n; i++) {
        const char *k = jot_word_of(m, a->req->p[i].key), *all = "";
        bool is = !strcmp(k, "op") || !strcmp(k, "root") || !strcmp(k, "write_roots") || !strcmp(k, "id");
        for (int n = 0; n < TAKES_N; n++) is |= !strcmp(k, TAKES[n]);
        if (is) continue;
        const char *near = service_nearest(m, a->req->p[i].key, TAKES, TAKES_N);
        if (near) return WRONG(a, "show has no %s; did you mean %s?", jot_quoted(m, a->req->p[i].key), jot_quoted(m, jot_t(near)));
        for (int n = 0; n < TAKES_N; n++) all = jot_fmt(m, "%s%s%s", all, n ? ", " : "", TAKES[n]);
        return WRONG(a, "show has no %s; it takes %s", jot_quoted(m, a->req->p[i].key), all);
    }
    const char *rel = said(a, "path"), *w;
    if (!rel) return WRONG(a, "show needs path: a recipe, a .glb or an .fbx");
    From from = {plain(m, rel), {0}};
    const Tree *of = jot_get(a->req, "of");
    if (jot_word(of, &t)) { t = jot_trim(t); if (t.n) PUSH(m, from.of, jot_word_of(m, t)); }
    for (size_t i = 0; of->kind == JSON_LIST && i < of->n; i++) if (jot_word(of->p[i].is, &t)) PUSH(m, from.of, jot_word_of(m, t));
    // Its keys are put in the order the file has them, at the end.
    const char *title = cut(m, jot_t((w = said(a, "title")) ? w : name_of(m, &from)), 80);
    Tree *step = jot_object(m), *camera = jot_object(m), *was = NULL, *earlier = NULL;
    if ((w = said(a, "note"))) jot_set(m, step, "note", jot_words(m, jot_t(cut(m, jot_t(w), 280))));
    if ((w = said(a, "overlay"))) {
        bool is = false;
        for (int i = 0; i < OVERLAYS_N; i++) is |= !strcmp(OVERLAYS[i], w);
        if (!is) return no(a, "overlay", w, OVERLAYS, OVERLAYS_N);
        if (strcmp(w, "lit")) jot_set(m, step, "overlay", jot_words(m, jot_t(w)));
    }
    if (finite_of(a->req, "turn", &x)) jot_set(m, camera, "turn", jot_real(m, x));
    if (finite_of(a->req, "tilt", &x)) jot_set(m, camera, "tilt", jot_real(m, x < -89. ? -89. : x > 89. ? 89. : x));
    if (finite_of(a->req, "zoom", &x)) jot_set(m, camera, "zoom", jot_real(m, x < 0.1 ? 0.1 : x > 200. ? 200. : x));
    if (!jot_none(jot_get(a->req, "at"))) {
        V3 at;
        if (!point(a, jot_get(a->req, "at"), "at", &at)) return NULL;
        at = y_up(at);
        jot_set(m, camera, "at", jot_reals32(m, at.c, 3));
    }
    if (camera->n) jot_set(m, step, "camera", camera);
    if ((w = said(a, "reference"))) { const char *p = picture(a, w); if (!p) return NULL; jot_set(m, step, "reference", jot_words(m, jot_t(p))); }
    Shown made, against;
    ShownFacts facts;
    if (!shown_file(a, &from, &made) || !facts_of(a, &made, &facts)) return NULL;
    if ((w = said(a, "clip"))) {
        const char *is = NULL;
        for (size_t i = 0; i < facts.clips.n && !is; i++) if (!strcmp(facts.clips.p[i], w)) is = w;
        for (size_t i = 0; i < facts.clips.n && !is; i++) if (!strcasecmp(facts.clips.p[i], w)) is = facts.clips.p[i];
        if (!is) return no(a, "clip", w, facts.clips.p, facts.clips.n);
        jot_set(m, step, "clip", jot_words(m, jot_t(is)));
    }
    if (finite_of(a->req, "time", &x)) jot_set(m, step, "time", jot_real(m, most(x, 0.)));
    Tree *pinned = pins(a, &facts);
    if (!pinned) return NULL;
    if (pinned->n) jot_set(m, step, "pins", pinned);
    const Tree *before = jot_get(a->req, "before");
    bool held = jot_word(before, &t) && jot_trim(t).n, asked = held || jot_yes(before);
    if (held) {
        const char *p = jot_word_of(m, t);
        From other = {plain(m, p), {0}};
        if (!duty_figure_file(p)) other.of = from.of;
        if (!shown_file(a, &other, &against)) return NULL;
    }
    if (!shown_write(a, &made) || (held && !shown_write(a, &against))) return NULL;

    int alone;
    if (!duty_alone(a, SERVICE_SHOWS, FOLDER "/state.json", &alone)) return NULL;
    Tree *steps = state_read(m, a->root), *whose = from_said(m, &from);
    const char *file = file_of(m, &made), *then = NULL;
    if (steps->n) was = steps->p[steps->n - 1].is;
    bool same = was && jot_same(jot_get(was, "from"), whose) && jot_is(jot_get(was, "file"), file);
    uint64_t id = 0, at = (uint64_t)time(NULL);
    if (was) jot_u64(jot_get(was, "id"), &id);
    if (same) jot_u64(jot_get(was, "at"), &at);
    id = was ? id + !same : 1;
    for (size_t i = 0; i < steps->n; i++) if (jot_same(jot_get(steps->p[i].is, "from"), whose)) earlier = steps->p[i].is;
    if (held) then = file_of(m, &against);
    else if (earlier && jot_word(jot_get(earlier, jot_is(jot_get(earlier, "file"), file) ? "before" : "file"), &t)) then = jot_word_of(m, t);
    if (then && !strcmp(then, file)) then = NULL;
    if (then) jot_set(m, step, "before", jot_words(m, jot_t(then)));
    if (asked && then) jot_set(m, step, "compare", jot_bool(m, true));
    jot_set(m, step, "id", jot_whole(m, (int64_t)id));
    jot_set(m, step, "title", jot_words(m, jot_t(title)));
    jot_set(m, step, "file", jot_words(m, jot_t(file)));
    jot_set(m, step, "at", jot_whole(m, (int64_t)at));
    jot_set(m, step, "from", whose);
    step = step_of(m, step);
    if (!step) give_up("a step that is none");
    Tree *v = jot_object(m);
    jot_set(m, v, "shown", jot_words(m, jot_t(title)));
    jot_set(m, v, "step", jot_whole(m, (int64_t)id));
    jot_set(m, v, "tris", jot_whole(m, (int64_t)facts.tris));
    if (facts.clips.n && jot_none(jot_get(step, "clip"))) { Tree *l = jot_list(m); for (size_t i = 0; i < facts.clips.n; i++) jot_push(m, l, jot_words(m, jot_t(facts.clips.p[i]))); jot_set(m, v, "clips", l); }
    if (asked && !then) jot_set(m, v, "note", jot_words(m, jot_t("nothing else of it was shown before, so there is no before to hold it against")));
    if (was && jot_same(was, step)) jot_set(m, v, "unchanged", jot_bool(m, true));
    else {
        if (same) steps->n--;
        jot_push(m, steps, step);
        if (!state_write(a, steps)) v = NULL;
    }
    duty_alone_done(a, SERVICE_SHOWS, alone);
    return v;
}

/// After a call that may have changed what is shown: the newest step is made again, and says what it was before. Costs a file that is not there
/// when nothing is shown, and never fails the call it follows.
void duty_do_shown_again(Duty *a, Tree *answer) {
    Mem *m = a->m;
    Tree *steps = state_read(m, a->root), *kept = a->wrong;
    static const char *const OF[] = {"recipe", "path"};
    if (!steps->n) return;
    const Tree *last = steps->p[steps->n - 1].is, *whose = jot_get(last, "from");
    From from = {"", {0}};
    Text t;
    const char *p;
    if (jot_word(jot_get(whose, "path"), &t)) from.path = jot_word_of(m, t);
    const Tree *of = jot_get(whose, "of");
    for (size_t i = 0; of->kind == JSON_LIST && i < of->n; i++) if (jot_word(of->p[i].is, &t)) PUSH(m, from.of, jot_word_of(m, t));
    bool mine = duty_figure_file(from.path);
    for (int i = 0; i < 2; i++) if ((p = said(a, OF[i]))) mine |= !strcmp(plain(m, p), from.path);
    Shown made;
    int alone;
    if (mine && shown_file(a, &from, &made) && !jot_is(jot_get(last, "file"), file_of(m, &made)) && shown_write(a, &made) && duty_alone(a, SERVICE_SHOWS, FOLDER "/state.json", &alone)) {
        steps = state_read(m, a->root);
        // Another call may have shown something else while this one was made.
        Tree *now = steps->n ? steps->p[steps->n - 1].is : NULL;
        if (now && jot_same(jot_get(now, "id"), jot_get(last, "id")) && jot_same(jot_get(now, "file"), jot_get(last, "file"))) {
            jot_set(m, now, "before", jot_copy(m, jot_get(now, "file")));
            jot_set(m, now, "file", jot_words(m, jot_t(file_of(m, &made))));
            jot_set(m, now, "at", jot_whole(m, (int64_t)time(NULL)));
            steps->p[steps->n - 1].is = step_of(m, now);
            if (steps->p[steps->n - 1].is && state_write(a, steps)) jot_set(m, answer, "viewport", jot_words(m, jot_t("updated")));
        }
        duty_alone_done(a, SERVICE_SHOWS, alone);
    }
    a->wrong = kept;
}
