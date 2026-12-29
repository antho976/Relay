// `view` with overlay="faults": what `check` finds, on the model itself. A file is looked through as `check` does it; of a recipe's model its own checks say what
// is wrong, and its .glb which faces those are; of what moves the findings are read, for they are kept in words from one call to the next.
#include "service/faults.h"
#include "service/body.h"
#include "service/join.h"
#include "review/bones.h"

const char *duty_placeless(Mem *m, const char *said) {
    static const char *const AT_[] = {", at (", " at ("};
    V3 is;
    for (int k = 0; k < 2; k++) {
        const char *at = strstr(said, AT_[k]), *end = at ? strchr(at, ')') : NULL;
        if (end && check_place(at, &is) && !strstr(end, ", at (")) return jot_fmt(m, "%.*s%s", (int)(at - said), said, end + 1);
    }
    return said;
}
static bool letter(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
/// The bone its words name first, for what is said of a bone and not of a place.
static const char *bone_in(const BodyOf *b, const char *said) {
    const char *is = NULL, *first = NULL;
    for (size_t i = 0; i < review_joints(b); i++) {
        const char *name = review_joint(b, i), *at = *name ? strstr(said, name) : NULL;
        while (at && ((at > said && letter(at[-1])) || letter(at[strlen(name)]))) at = strstr(at + 1, name);
        if (at && (!first || at < first)) { first = at; is = name; }
    }
    return is;
}
/// `.. at 0.8 s`, `from 1.25 s`: the first time its words name, 0 for none.
static float time_in(const char *said) {
    for (const char *s = said; (s = strstr(s, " s")); s++) {
        const char *from = s;
        if (letter(s[2])) continue;
        while (from > said && ((from[-1] >= '0' && from[-1] <= '9') || from[-1] == '.')) from--;
        if (from == s || from - said < 4 || (strncmp(from - 3, "at ", 3) && (from - said < 5 || strncmp(from - 5, "from ", 5)))) continue;
        const float t = strtof(from, NULL);
        if (isfinite(t) && t >= 0.f && t < 1e5f) return t;
    }
    return 0.f;
}
/// `Shirt` of the same: what it comes through.
static const char *after(Mem *m, const char *said, const char *words) { const char *at = strstr(said, words); return at ? jot_word_of(m, (Text){at + strlen(words), strcspn(at + strlen(words), " ,;")}) : NULL; }
/// `.. seen from its back left`: from where that is.
static void looked_from(const char *said, SightFault *o) {
    static const struct { const char *name; float turn, tilt; } FROM[] = {{"the front", 0.f, 8.f}, {"its front left", 45.f, 25.f}, {"its left", 90.f, 8.f}, {"its back left", 135.f, 25.f}, {"behind", 180.f, 8.f},
        {"its back right", 225.f, 25.f}, {"its right", 270.f, 8.f}, {"its front right", 315.f, 25.f}, {"above", 20.f, 62.f}, {"below", 200.f, -20.f}};
    const char *at = strstr(said, "seen from ");
    for (size_t i = 0; at && i < sizeof FROM / sizeof *FROM; i++) if (!strncmp(at + 10, FROM[i].name, strlen(FROM[i].name))) { o->from = true; o->turn = FROM[i].turn; o->tilt = FROM[i].tilt; return; }
}
/// Of `Skin shows through Shirt, 12 cm2 of it` what it is that shows; NULL for other words.
static const char *before(Mem *m, const char *said, const char *words) { const char *at = strstr(said, words); return at && at > said ? jot_word_of(m, (Text){said, (size_t)(at - said)}) : NULL; }
/// Findings as `rig` says them. `clip`: whose, NULL at rest.
static void told(Duty *a, const BodyOf *b, const Tree *l, const char *clip, struct SightFaultsOf *out) {
    Mem *m = a->m;
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) {
        const Tree *f = l->p[i].is;
        const char *check = duty_said(a, f, "check"), *said = duty_said(a, f, "message");
        if (!check || !said || !faults_wanted(out, check)) continue;
        SightFault o = {.check = check, .clip = clip, .error = jot_is(jot_get(f, "severity"), "error"), .time = clip ? time_in(said) : 0.f};
        const char *near = strstr(said, ", near "), *part;
        if (!check_place(said, &o.at) && !(o.bone = bone_in(b, said))) { faults_beside(m, out, check); continue; }
        // Its place is said beside its number: not twice.
        o.says = near && !o.bone ? jot_word_of(m, (Text){said, (size_t)(near - said)}) : duty_placeless(m, said);
        looked_from(said, &o);
        if (strstr(said, "one sees into")) o.how = SIGHT_BACK;
        else if (!strncmp(said, "a fold of ", 10) && strstr(said, "inside seen")) { o.how = SIGHT_BACK; o.of = before(m, said + 10, " goes "); }
        else if ((part = before(m, said, " shows through ")) || (part = before(m, said, " comes through "))) { o.how = SIGHT_BARE; o.of = part; o.by = after(m, said, " through "); }
        else if (!strcmp(check, "held") && (part = before(m, said, " goes "))) { o.how = SIGHT_BARE; o.of = part; }
        else if (!strcmp(check, "torn")) o.how = SIGHT_DRAWN;
        else if (!strcmp(check, "loose") || !strcmp(check, "floats")) o.how = SIGHT_PIECE;
        for (size_t k = 0; k < out->l.n; k++) o.nth += !strcmp(out->l.p[k].check, check);
        // Its other places are pictures of their own: `; also 2 cm2 at (.., .., ..), seen from above`.
        const char *also = strstr(said, "; also ");
        if (also && !near) o.says = jot_word_of(m, (Text){said, (size_t)(also - said)});
        PUSH(m, out->l, o);
        for (; also; also = strstr(also + 7, "; also ")) {
            const char *at = strstr(also, " at (");
            if (!at || !check_place(at, &o.at)) break;
            o.nth++;
            o.from = false;
            o.says = jot_word_of(m, (Text){also + 7, (size_t)(at - also - 7)});
            looked_from(at, &o);
            PUSH(m, out->l, o);
        }
    }
}
static void told_all(Duty *a, const BodyOf *b, const Tree *v, struct SightFaultsOf *out) {
    const Tree *l = jot_get(v, "clips");
    told(a, b, jot_get(v, "findings"), NULL, out);
    told(a, b, jot_get(v, "texture_findings"), NULL, out);
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) told(a, b, jot_get(l->p[i].is, "findings"), duty_said(a, l->p[i].is, "clip"), out);
}
Tree *duty_do_faults(Duty *a) {
    Mem *m = a->m;
    const char *rel = duty_said(a, a->req, "path"), *name = duty_said(a, a->req, "asset");
    struct SightFaultsOf all = {.only = duty_names(a, "more")};
    if (!rel) rel = duty_said(a, a->req, "recipe");
    if (!rel) return WRONG(a, "view needs path: a .glb, an .fbx or a recipe");
    BodyOf body;
    if (!duty_body(a, rel, name, &body)) return NULL;
    if (duty_figure_file(rel)) {
        const size_t n = strlen(rel);
        FigureCall *k = duty_figures(a);
        const Tree *v = body.figure && (review_joints(&body) > 1 || review_clips(&body)) ? service_file_said(k, rel) : service_file_torn(k, rel);
        if (!v && k->wrong) { a->wrong = k->wrong; return NULL; }
        if (v) told_all(a, &body, v, &all);
        if ((n < 4 || strcasecmp(rel + n - 4, ".fbx")) && !duty_probe_places(a, rel, NULL, NULL, &all)) return NULL;
    } else {
        CheckConfig cfg;
        Made made;
        Words only = {0};
        DutyBodies bodies = {0};
        PUSH(m, only, body.name);
        if (!duty_config(a, &cfg) || !duty_made(a, rel, &only, &made)) return NULL;
        if (body.figure) {
            if (!duty_bodies(a, rel, &made, &only, false, &bodies)) return NULL;
            if (bodies.n) told_all(a, &body, duty_figure_said(a, &bodies.p[0], check_rules(&cfg, body.name)), &all);
        } else if (made.ones.n) {
            const CheckSaids said = duty_checked(a, &made, &cfg);
            Bytes glb;
            if (AT(said, 0).findings.n && (!duty_file(a, made.ones.p[0].built, &glb) || !duty_probe_places(a, rel, &glb, &said.p[0].findings, &all))) return NULL;
        }
    }
    const char *rest = NULL;
    for (size_t i = 0; i < all.rest.n; i++) rest = rest ? jot_fmt(m, "%s, %s", rest, all.rest.p[i]) : all.rest.p[i];
    return duty_answer(a, sight_faults(m, star_open(m, NULL), a->root, duty_json(m, a->req), &body, &all.l, rest ? jot_fmt(m, "%s: of the whole, no one place", rest) : NULL, a->tool->threads));
}
