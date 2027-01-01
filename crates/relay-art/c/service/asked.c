// What a call takes: an option that nothing reads is an error which names the right one, not an answer to another question. src/asked.rs.
#include "service/in.h"

/// What each call reads beside what its tool says of it.
static const struct { const char *op, *more[5]; } MORE[] = {
    {"build", {NULL}}, {"check", {"recipe", "assets"}}, {"query", {NULL}}, {"where", {"max"}}, {"view", {"inline", "fresh", "clip", "time", "hair"}}, {"export", {"force"}},
    {"diff", {"size"}}, {"rig", {"at", "hard", "drop", "root_at", "only"}}, {"film", {"fresh"}}, {"convert", {NULL}}, {"adopt", {NULL}}, {"ready", {NULL}}, {"fine", {NULL}}, {"settle", {NULL}}, {"taut", {NULL}}, {"rays", {NULL}}, {"match", {"figure", "inline", "recipe", "mine_says"}}, {"review", {"figure", "inline", "recipe"}}, {"eye", {"figure", "inline", "recipe"}}, {"look", {"inline", "stages", "hair"}},
};
/// What another call has, or another word for it: what to do instead.
static const char *const INSTEAD[][3] = {
    {"film", "camera", "film draws clay from views=[..]; the painted figure from a camera is render, with of={\"of\", \"clip\", \"time\"}"},
    {"film", "light", "film draws clay; lit and painted is render, with of={\"of\", \"clip\"} and sheet= or video="},
    {"film", "time", "times=[..] is when, a picture each"},
    {"film", "at", "times=[..] is when; near=\"hand_r\" is where"},
    {"film", "strip", "film is a strip as it is: frames= how many, times= which"},
    {"film", "asset", "figure= is which of the recipe's figures"},
    {"rig", "time", "times=[..], with bones=[..]"},
    {"settle", "slack", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, slack=[.05]), one number for all or one a point"},
    {"settle", "stiff", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, stiff=[2]), one number for all or one a point"},
    {"settle", "crease", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, crease=[1]), one number for all or one a point"},
    {"settle", "weight", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, weight=[2]), one number for all or one a point"},
    {"settle", "press", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, press=[15]), one number for all or one a point"},
    {"settle", "packed", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, packed=[.01]), one number for all or one a point"},
    {"settle", "pin", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, pin=[0, 9]), numbers of points"},
    {"settle", "haul", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, haul=[9], haul_to=[[x, y, z]]), numbers of points and where each is pulled"},
    {"settle", "ties", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, ties=[[*at, *way, r, wide, reach]]), metres"},
    {"settle", "seams", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, seams=[[0, 9]]), numbers of points"},
    {"settle", "cords", "it is an array in the cloth's own .npz: np.savez(path, v=v, f=f, cords=[0, 1, 2]), numbers of points"},
    {"look", "camera", "from= is the side, near= the place: a part's name, [x, y, z], or a pixel of the last sheet"},
    {"look", "overlay", "show= is what is shown: lit, clay, color, normals, texels"},
    {"look", "asset", "look takes a model's file; an asset of a recipe is seen with view"},
    {"look", "crop", "piece= is the part of the photo"},
    {"render", "from", "camera={\"from\": [x, y, z], \"to\": [x, y, z]}"}, {"render", "to", "camera={\"from\": [x, y, z], \"to\": [x, y, z]}"},
    {"view", "look", "overlay= is what is shown: lit, clay, color, normal, uv, stretch, .."},
};
/// The same thing by another name, where it can mean nothing else: `is` takes its place, unless that is said too.
static const char *const SAME[][3] = {
    {"view", "yaw", "turn"}, {"view", "azimuth", "turn"}, {"view", "pitch", "tilt"}, {"view", "elevation", "tilt"}, {"view", "name", "asset"},
    {"look", "name", "near"}, {"look", "part", "near"}, {"look", "views", "from"}, {"look", "at", "near"}, {"look", "reference", "photo"},
    {"render", "recipe", "path"}, {"render", "asset", "of"}, {"render", "figure", "of"}, {"film", "recipe", "path"}, {"film", "asset", "figure"}, {"rig", "recipe", "path"}, {"rig", "asset", "figure"}, {"convert", "recipe", "path"}, {"ready", "one_material", "one"}, {"ready", "collide", "collision"}, {"ready", "lightmap", "light"},
    {"review", "recipe", "path"}, {"build", "path", "recipe"}, {"query", "path", "recipe"}, {"where", "path", "recipe"}, {"export", "path", "recipe"},
};
const Tree *duty_meant(Mem *m, const Tree *req, const char *op) {
    Tree *o = NULL;
    double x;
    if (req->kind != JSON_OBJECT) return req;
#define OWN (o ? o : (o = jot_copy(m, req)))
    for (size_t k = 0; k < sizeof SAME / sizeof *SAME; k++) {
        const Tree *now = o ? o : req;
        if (strcmp(SAME[k][0], op) || jot_none(jot_get(now, SAME[k][1])) || !jot_none(jot_get(now, SAME[k][2]))) continue;
        Tree *to = OWN;
        jot_drop(to, SAME[k][2]);
        for (size_t i = 0; i < to->n; i++) if (jot_alike(to->p[i].key, jot_t(SAME[k][1]))) to->p[i].key = jot_t(SAME[k][2]);
    }
    // One moment is a list of one; so is one asset.
    static const char *const WHEN[] = {"time", "t", "at"};
    for (size_t k = 0; k < 3 && (!strcmp(op, "film") || !strcmp(op, "rig")); k++) {
        if (!jot_f64(jot_get(o ? o : req, WHEN[k]), &x) || !jot_none(jot_get(o ? o : req, "times"))) continue;
        Tree *l = jot_list(m), *to = OWN;
        jot_push(m, l, jot_real(m, x));
        jot_drop(to, WHEN[k]);
        jot_drop(to, "times");
        jot_set(m, to, "times", l);
    }
    if (!strcmp(op, "build") && jot_none(jot_get(o ? o : req, "assets")) && jot_get(o ? o : req, "asset")->kind == JSON_TEXT) {
        Tree *l = jot_list(m), *to = OWN;
        jot_push(m, l, jot_copy(m, jot_get(to, "asset")));
        jot_drop(to, "asset");
        jot_drop(to, "assets");
        jot_set(m, to, "assets", l);
    }
    // A film is seen from a list of sides, and a turn is one of them.
    static const char *const TURN[] = {"turn", "yaw", "azimuth"};
    for (size_t k = 0; k < 3 && !strcmp(op, "film"); k++) {
        if (!jot_f64(jot_get(o ? o : req, TURN[k]), &x) || !jot_none(jot_get(o ? o : req, "views"))) continue;
        Tree *l = jot_list(m), *to = OWN;
        jot_push(m, l, jot_say(m, "%g", x));
        jot_drop(to, TURN[k]);
        jot_drop(to, "views");
        jot_set(m, to, "views", l);
    }
    // A moment of a clip belongs to what is drawn, and a file says by itself what that is.
    if (!strcmp(op, "render") && (!jot_none(jot_get(o ? o : req, "clip")) || !jot_none(jot_get(o ? o : req, "time")))) {
        const Tree *now = o ? o : req, *of = jot_get(now, "of"), *path = jot_get(now, "path");
        const char *rel = path->kind == JSON_TEXT ? jot_word_of(m, path->text) : "";
        if (of->kind == JSON_LIST && of->n == 1) of = of->p[0].is;
        const bool one = of->kind == JSON_TEXT || (of->kind == JSON_OBJECT && jot_none(jot_get(of, "clip")) && jot_none(jot_get(of, "time")));
        if (one || (jot_none(of) && duty_figure_file(rel))) {
            Tree *to = OWN, *is = of->kind == JSON_OBJECT ? jot_copy(m, of) : jot_object(m);
            static const char *const MOVES[] = {"clip", "time"};
            if (of->kind != JSON_OBJECT) jot_set(m, is, "of", jot_words(m, of->kind == JSON_TEXT ? of->text : jot_t(rel)));
            for (size_t k = 0; k < 2; k++) if (!jot_none(jot_get(to, MOVES[k]))) { jot_set(m, is, MOVES[k], jot_copy(m, jot_get(to, MOVES[k]))); jot_drop(to, MOVES[k]); }
            jot_drop(to, "of");
            jot_set(m, to, "of", is);
        }
    }
    // Pixels in words, or wide and high of a picture that is as high as it is wide.
    const Tree *size = jot_get(o ? o : req, "size");
    if ((!strcmp(op, "view") || !strcmp(op, "diff") || !strcmp(op, "film") || !strcmp(op, "effect")) && (size->kind == JSON_TEXT || (size->kind == JSON_LIST && size->n == 2))) {
        const char *word = size->kind == JSON_TEXT ? jot_word_of(m, size->text) : "";
        unsigned a = 0, b = 0;
        int end = -1;
        double y = 0.;
        bool is = false;
        x = 0.;
        if (size->kind == JSON_LIST) is = jot_f64(size->p[0].is, &x) && jot_f64(size->p[1].is, &y);
        else if (sscanf(word, "%5u%n", &a, &end) == 1 && end >= 0) {
            is = !word[end] || (sscanf(word, "%5ux%5u%n", &a, &b, &end) == 2 && !word[end]);
            x = a; y = b;
        }
        if (is) { Tree *to = OWN; jot_drop(to, "size"); jot_set(m, to, "size", jot_whole(m, (int64_t)most(least(x > y ? x : y, 1e6), 0.))); }
    }
    // A side by its name is one `from` has.
    static const char *const SIDES[] = {"left", "right", "back", "bottom", "below"};
    const Tree *views = jot_get(o ? o : req, "views");
    bool sides = !strcmp(op, "view") && jot_none(jot_get(o ? o : req, "from"));
    if (sides && views->kind == JSON_TEXT) { sides = false; for (size_t i = 0; i < sizeof SIDES / sizeof *SIDES; i++) sides |= jot_is(views, SIDES[i]); }
    else sides &= views->kind == JSON_LIST;
    if (sides) for (size_t i = 0; i < (o ? o : req)->n; i++) if (jot_alike((o ? o : req)->p[i].key, jot_t("views"))) { Tree *to = OWN; to->p[i].key = jot_t("from"); }
#undef OWN
    return o ? o : req;
}
/// A value of another kind than its option takes would be passed over in silence: "3" is the number, "true" is yes, 64.5 of whole ones is 65, and "3x" is refused.
static Tree *kinds(Duty *a, const Tree *props) {
    Mem *m = a->m;
    for (size_t i = 0; i < a->req->n; i++) {
        const Tree *is = a->req->p[i].is, *type = jot_get(jot_get(props, jot_word_of(m, a->req->p[i].key)), "type");
        const bool whole = jot_is(type, "integer"), number = whole || jot_is(type, "number"), yes = jot_is(type, "boolean");
        const char *key = jot_word_of(m, a->req->p[i].key);
        Tree *to = NULL;
        double x = 0.;
        uint64_t n = 0;
        if (is->kind == JSON_NULL || !(number || yes)) continue;
        if (number) {
            const char *word = is->kind == JSON_TEXT ? jot_word_of(m, is->text) : "";
            char *end = NULL;
            bool good = jot_f64(is, &x);
            if (!good && *word) { x = strtod(word, &end); good = end != word && !*end; }
            if (!good || !isfinite(x)) return service_fail(m, "`%s` is a number, not %s", key, jot_fmt(m, "%.*s", TREE_T(jot_text(m, is, false))));
            if (is->kind == JSON_NUMBER && (!whole || jot_u64(is, &n))) continue;
            to = whole ? jot_whole(m, (int64_t)most(least(round(x), 1e15), -1e15)) : jot_real(m, x);
        } else {
            if (is->kind == JSON_TRUE || is->kind == JSON_FALSE) continue;
            const bool on = jot_is(is, "true") || jot_is(is, "yes") || (jot_f64(is, &x) && x == 1.), off = jot_is(is, "false") || jot_is(is, "no") || (jot_f64(is, &x) && x == 0.);
            if (!on && !off) return service_fail(m, "`%s` is true or false, not %s", key, jot_fmt(m, "%.*s", TREE_T(jot_text(m, is, false))));
            to = jot_bool(m, on);
        }
        Tree *all = jot_copy(m, a->req);
        all->p[i].is = to;
        a->req = all;
    }
    return NULL;
}
Tree *duty_wrong(Duty *a, const char *op) {
    static const char *const EVERY[] = {"op", "root", "id", "write_roots"};
    Mem *m = a->m;
    for (size_t i = 0; i < a->req->n; i++) for (size_t k = 0; k < sizeof INSTEAD / sizeof *INSTEAD; k++) {
        const char *odd = jot_word_of(m, a->req->p[i].key);
        if (strcmp(INSTEAD[k][0], op) || strcmp(INSTEAD[k][1], odd)) continue;
        Tree *v = service_fail(m, "%s has no option `%s`", op, odd);
        jot_set(m, jot_there(v, "error"), "fix", jot_words(m, jot_t(INSTEAD[k][2])));
        return v;
    }
    size_t at = 0;
    while (at < sizeof MORE / sizeof *MORE && strcmp(MORE[at].op, op)) at++;
    if (at == sizeof MORE / sizeof *MORE) return NULL;
    JsonWrong w;
    const Tree *tools = jot_read(m, told_tools(), &w), *props = NULL;
    for (size_t i = 0; tools && i < tools->n; i++) if (jot_is(jot_get(tools->p[i].is, "name"), jot_fmt(m, "art_%s", op))) props = jot_get(jot_get(tools->p[i].is, "inputSchema"), "properties");
    if (!props) return NULL;
    Words takes = {0};
    for (size_t i = 0; i < props->n; i++) PUSH(m, takes, jot_word_of(m, props->p[i].key));
    for (size_t i = 0; i < 5 && MORE[at].more[i]; i++) PUSH(m, takes, MORE[at].more[i]);
    for (size_t i = 0; i < a->req->n; i++) {
        const char *odd = jot_word_of(m, a->req->p[i].key), *all = "";
        bool is = duty_among(&takes, odd);
        for (size_t k = 0; k < 4; k++) is |= !strcmp(EVERY[k], odd);
        if (is) continue;
        const char *near = service_nearest(m, jot_t(odd), takes.p, takes.n);
        if (near) return service_fail(m, "%s has no option `%s`; did you mean `%s`?", op, odd, near);
        for (size_t k = 0; k < takes.n; k++) all = jot_fmt(m, "%s%s%s", all, k ? ", " : "", takes.p[k]);
        return service_fail(m, "%s has no option `%s`; it takes %s", op, odd, all);
    }
    return kinds(a, props);
}
