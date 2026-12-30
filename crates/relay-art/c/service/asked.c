// What a call takes: an option that nothing reads is an error which names the right one, not an answer to another question. src/asked.rs.
#include "service/in.h"

/// What each call reads beside what its tool says of it.
static const struct { const char *op, *more[5]; } MORE[] = {
    {"build", {NULL}}, {"check", {"recipe", "assets"}}, {"query", {NULL}}, {"where", {"max"}}, {"view", {"inline", "fresh"}}, {"export", {"force"}},
    {"diff", {"size"}}, {"rig", {NULL}}, {"film", {"fresh"}}, {"convert", {NULL}}, {"adopt", {NULL}}, {"match", {"figure", "inline", "recipe", "mine_says"}}, {"review", {"figure", "inline", "recipe"}}, {"eye", {"figure", "inline", "recipe"}},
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
    {"view", "camera", "from= is where it is seen from: \"front\", \"below\", [turn, tilt], \"photo:<name>\""},
    {"view", "look", "overlay= is what is shown: lit, clay, color, normal, uv, stretch, .."},
    {"view", "clip", "view shows it at rest; a clip is seen with film, or render with of={\"of\", \"clip\", \"time\"}"},
};
Tree *duty_wrong(Duty *a, const char *op) {
    static const char *const EVERY[] = {"op", "root", "id", "write_roots"};
    Mem *m = a->m;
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
        for (size_t k = 0; k < sizeof INSTEAD / sizeof *INSTEAD; k++) if (!strcmp(INSTEAD[k][0], op) && !strcmp(INSTEAD[k][1], odd)) {
            Tree *v = service_fail(m, "%s has no option `%s`", op, odd);
            jot_set(m, jot_there(v, "error"), "fix", jot_words(m, jot_t(INSTEAD[k][2])));
            return v;
        }
        const char *near = service_nearest(m, jot_t(odd), takes.p, takes.n);
        if (near) return service_fail(m, "%s has no option `%s`; did you mean `%s`?", op, odd, near);
        for (size_t k = 0; k < takes.n; k++) all = jot_fmt(m, "%s%s%s", all, k ? ", " : "", takes.p[k]);
        return service_fail(m, "%s has no option `%s`; it takes %s", op, odd, all);
    }
    return NULL;
}
