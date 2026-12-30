// `eval` of src/lib.rs: runs a recipe's text into what it said, or into what is wrong with it.
#include "folk/folk.h"
#include "call/clothes.h"
#include "call/robot.h"
#include "call/fish.h"
#include "call/insect.h"
#include <ctype.h>
#include <stdatomic.h>

static Val later(Star *s, Val self, const Val *a, const Native *of) {
    (void)self; (void)a;
    return call_later(s, of->more ? call_say(s, "%s.%s", (const char *)of->more, of->name) : of->name);
}
typedef struct { const char *space; const Native *of; const size_t *n; } Filled;
static const Filled FILLED[] = {{"folk", folk_CALLS, &folk_N_CALLS}, {"solid", call_SOLIDS, &call_N_SOLIDS}, {"physics", call_PHYSICS, &call_N_PHYSICS}, {"tex", call_TEXS, &call_N_TEXS}, {"tex", call_BODIES, &call_N_BODIES}, {"solid", call_MODELS, &call_N_MODELS}, {"path", call_PATHS, &call_N_PATHS}, {"world", call_WORLDS, &call_N_WORLDS}, {"world", call_PLACES, &call_N_PLACES}, {"room", call_ROOMS, &call_N_ROOMS}, {"forge", call_FORGES, &call_N_FORGES}, {"forge", call_FORGED, &call_N_FORGED}, {"forge", forged_ARMS, &forged_N_ARMS}, {"forge", call_CARRIED, &call_N_CARRIED}, {"forge", call_ROBOTS, &call_N_ROBOTS}, {"forge", call_INSECTS, &call_N_INSECTS}, {"cloth", call_CLOTHS, &call_N_CLOTHS}, {"cloth", call_SEWS, &call_N_SEWS}, {"tex", call_SUITS, &call_N_SUITS}, {"far", call_FARS, &call_N_FARS}, {"world", call_FISHES, &call_N_FISHES}, {"cave", call_CAVES, &call_N_CAVES}, {"solid", comb_CALLS, &comb_N_CALLS}};

const char *call_unnamed(void) {
    for (size_t f = 0; f < COUNT(FILLED); f++) for (size_t j = 0; j < *FILLED[f].n; j++) {
        bool is = false;
        for (size_t i = 0; i < call_N_SPACES; i++) for (size_t k = 0; k < call_SPACES[i].n && !strcmp(call_SPACES[i].name, FILLED[f].space); k++) is |= !strcmp(call_SPACES[i].of[k], FILLED[f].of[j].name);
        if (!is) return FILLED[f].of[j].name;
    }
    return NULL;
}
/// These take radians. Whole numbers that go by fives are degrees: told once, and reckoned as it was asked.
static Val round_it(Star *s, Val self, const Val *a, const Native *of) {
    (void)self;
    double x = 0.;
    if (!star_a_num(s, a[0], "x", &x)) return (Val){.kind = V_WRONG};
    const char how = *(const char *)of->more;
    if (fabs(x) >= 15. && fabs(x) <= 3600. && fmod(x, 5.) == 0.) {
        RWarnings *w = &store(s)->recipe.warnings;
        bool had = false;
        for (size_t i = 0; i < w->n && !had; i++) had = memmem(w->p[i].message.p, w->p[i].message.n, " takes radians", 14) != NULL;
        if (!had) ADD(*w, (RWarning){here(s), recipe_words(call_say(s, "%s(%g) takes radians, and that looks like degrees", of->name, x)), recipe_words(call_say(s, "%s(radians(%g))", of->name, x))});
    }
    return star_num(how == 's' ? sin(x) : how == 'c' ? cos(x) : tan(x));
}
static const Param TURNED[] = {{"x", P_ANY}};
static const Native TURNS[] = {{"sin", round_it, PARAMS(TURNED), "s", NULL}, {"cos", round_it, PARAMS(TURNED), "c", NULL}, {"tan", round_it, PARAMS(TURNED), "t", NULL}};
static void give(Star *s) {
    for (size_t i = 0; i < call_ALONE.n; i++) {
        const Native *n = NULL;
        for (size_t k = 0; k < call_N_ALONES; k++) if (!strcmp(call_ALONES[k].name, call_ALONE.of[i])) n = &call_ALONES[k];
        if (!strcmp(call_START_FIGURE.name, call_ALONE.of[i])) n = &call_START_FIGURE;
        star_give(s, call_ALONE.of[i], star_native(s, n ? n : NEW(Native, (Native){call_ALONE.of[i], later, call_OPTIONS, 2, NULL, NULL})));
    }
    star_give(s, "pi", star_num(3.14159265358979323846264338327950288));
    star_math(s, TURNS, COUNT(TURNS));
    for (size_t i = 0; i < call_N_SPACES; i++) {
        const CallNames *of = &call_SPACES[i];
        if (!strcmp(of->name, "math") || !strcmp(of->name, "vec") || !strcmp(of->name, "json")) continue;
        Val space = star_space(s, of->name);
        star_give(s, of->name, space);
        for (size_t k = 0; k < of->n; k++) {
            const Native *n = NULL;
            for (size_t f = 0; f < COUNT(FILLED); f++) for (size_t j = 0; !strcmp(FILLED[f].space, of->name) && j < *FILLED[f].n; j++) if (!strcmp(FILLED[f].of[j].name, of->of[k])) n = &FILLED[f].of[j];
            star_give_in(s, space, of->of[k], star_native(s, n ? n : NEW(Native, (Native){of->of[k], later, call_OPTIONS, 2, of->name, NULL})));
        }
    }
}

// ---- what went wrong
static const char *seek(Text t, const char *what) { return memmem(t.p, t.n, what, strlen(what)); }
static bool space_(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
/// One letter more, less or another, or two that changed places.
static bool one_slip(Text a, Text b) {
    size_t i = 0, k = 0;
    if (a.n > b.n) { const Text t = a; a = b; b = t; }
    while (i < a.n && a.p[i] == b.p[i]) i++;
    while (k < a.n - i && a.p[a.n - 1 - k] == b.p[b.n - 1 - k]) k++;
    if (b.n == a.n + 1) return i + k == a.n;
    return b.n == a.n && (i + k + 1 >= a.n || (i + k + 2 == a.n && a.p[i] == b.p[i + 1] && a.p[i + 1] == b.p[i]));
}
/// Whether the text itself gives something that name: `name =`, `def name(`, `for name in`.
static bool gives_name(Text source, Text name) {
    const char *end = source.p + source.n;
    for (const char *p = source.p; name.n && p < end && (p = memmem(p, (size_t)(end - p), name.p, name.n)); p++) {
        const char *q = p + name.n, *b = p;
        const bool in = (p > source.p && (p[-1] == '_' || p[-1] == '.' || isalnum((unsigned char)p[-1]))) || (q < end && (*q == '_' || isalnum((unsigned char)*q)));
        if (in) continue;
        while (q < end && *q == ' ') q++;
        while (b > source.p && b[-1] == ' ') b--;
        if ((q + 1 < end && *q == '=' && q[1] != '=') || (b - source.p >= 3 && !memcmp(b - 3, "def", 3)) || (b - source.p >= 3 && !memcmp(b - 3, "for", 3))) return true;
    }
    return false;
}
static CallWrong told(Star *s, Text source, const StarWrong *w, bool reading) {
    CallWrong o = {.at = {.file = store(s)->file, .line = w->at ? w->line : 0, .col = w->at ? w->col : 0}, .message = w->why};
    const char *nl = o.message.n ? memchr(o.message.p, '\n', o.message.n) : NULL, *p;
    if (nl) o.message.n = (size_t)(nl - o.message.p);
    while (o.message.n && space_(*o.message.p)) { o.message.p++; o.message.n--; }
    while (o.message.n && space_(o.message.p[o.message.n - 1])) o.message.n--;
    // The language's own guess is of the nearest letters: `bolt` for `ball`.
    star_forgive(s);                       // it was told, and what looks for a nearer name works no more after a mistake
    if (call_advised(s, source, &o)) return o;
    // A name of the recipe's own is meant before any that a namespace has: `length` for lenght = 2 is no path.length.
    if ((p = seek(o.message, "` not found, did you mean `")) && !memcmp(o.message.p, "Variable `", 10)) {
        const char *is = p + 27, *end = memchr(is, '`', (size_t)(o.message.p + o.message.n - is));
        if (end && one_slip((Text){is, (size_t)(end - is)}, (Text){o.message.p + 10, (size_t)(p - o.message.p) - 10}) && gives_name(source, (Text){is, (size_t)(end - is)})) { o.fix = (RTextOpt){true, recipe_words(call_say(s, "use `%.*s`", (int)(end - is), is))}; return o; }
    }
    CallInstead i = call_instead(s, o.message);
    o.fix = i.fix;
    if (i.fix.is || i.there.n) {
        if ((p = seek(o.message, ", did you mean "))) o.message.n = (size_t)(p - o.message.p);
        o.message = recipe_words(call_say(s, "%.*s%.*s", (int)o.message.n, o.message.p, (int)i.there.n, i.there.p ? i.there.p : ""));
    }
    if (!o.fix.is && (p = seek(o.message, "did you mean "))) {
        Text t = {p + 13, (size_t)(o.message.p + o.message.n - p) - 13};
        if ((p = seek(t, "did you mean "))) t.n = (size_t)(p - t.p);
        if ((p = seek(t, "?"))) t.n = (size_t)(p - t.p);
        o.fix = (RTextOpt){true, recipe_words(call_say(s, "use %.*s", (int)t.n, t.p))};
    }
    // A number cannot be taught to give up a field; the other way round is the same.
    if (!o.fix.is && seek(o.message, "`-`") && o.message.n >= 11 && !memcmp(o.message.p + o.message.n - 11, "and `field`", 11)) o.fix = (RTextOpt){true, T("write -field + number (or field.invert() for 1 - field)")};
    if (!reading && !o.fix.is) call_shown(s, source, &o);
    if (reading) { RTextOpt better = call_python(s, source, o.at.line, o.at.col); if (better.is) o.fix = better; }
    return o;
}
/// Why an option has no say, and what to write for it.
static CallWrong unread(Star *s, Text source, const char *call, const char *option, uint32_t at) {
    static const char *const SAY[][4] = {
        {"solid.sweep", "size", "a section of your own points is in metres as it is, and `size` is for one by name", "scale=.01 makes your points a hundredth as large; or name one: solid.sweep(\"square\", path, size=.01)"},
        {"solid.sweep", "seg", "only a round section by its name has sides to count", "leave it out"},
        {"", "at", "m=xf(at, rot) already says where it stands", "leave out m=, or put it in xf(..)"},
        {"", "rot", "m=xf(at, rot) already says where it stands", "leave out m=, or put it in xf(..)"},
        {"", "", "with what else is said it has no say", "leave it out, or see what goes with it in art_spec"}};
    size_t i = 0; RSpan where = {.file = store(s)->file, .line = 1, .col = 1};
    while (i + 1 < COUNT(SAY) && ((*SAY[i][0] && strcmp(SAY[i][0], call)) || strcmp(SAY[i][1], option))) i++;
    for (size_t k = 0; k < at && k < source.n; k++) if (source.p[k] == '\n') { where.line++; where.col = 1; } else if (((uint8_t)source.p[k] & 0xc0) != 0x80) where.col++;
    return (CallWrong){where, recipe_words(call_say(s, "%s() `%s` does nothing here: %s", call, option, SAY[i][2])), {true, recipe_words(SAY[i][3])}};
}

/// `s.bevel(.02)` alone on its line: nothing else tells that it did nothing.
static void lost(Star *s, Text call, Val of) {
    static const struct { const char *type, *is, *by; } ALL[] = {{"solid", "solid", "s"}, {"edit", "edit", "e"}, {"field", "field", "mask"}, {"material", "material", "mat"}, {"xf", "xf", "m"}};
    const char *is = NULL, *by = NULL;
    for (size_t i = 0; of.kind == V_HOST && i < COUNT(ALL); i++) if (!strcmp(of.host->type->name, ALL[i].type)) { is = ALL[i].is; by = ALL[i].by; }
    const Text message = is ? recipe_words(call_say(s, "%.*s() gives a new %s and leaves the old one as it is, and nothing keeps it: this line does nothing", (int)call.n, call.p, is)) : recipe_words(call_say(s, "what %.*s() makes is kept by nothing: this line does nothing", (int)call.n, call.p));
    const char *fix = is ? call_say(s, "keep what it gives: %s = %s.%.*s(..)", by, by, (int)call.n, call.p) : "give it a name, x = .., and say that name where it belongs";
    const RSpan at = here(s);
    // Once, and not at each turn of a loop.
    for (size_t i = 0; i < store(s)->recipe.warnings.n; i++) { const RWarning *w = &store(s)->recipe.warnings.p[i]; if (w->at.line == at.line && w->at.col == at.col && recipe_alike(w->message, message)) return; }
    ADD(store(s)->recipe.warnings, (RWarning){at, message, recipe_words(fix)});
}

bool call_run(Mem *m, const StarRules *rules, const char *text, size_t n, const CallHelp *help, CallStore *said, CallWrong *wrong) {
    static const CallHelp NONE;
    static _Atomic uint64_t runs;
    StarRules r = rules ? *rules : star_rules();
    size_t cap = 0; CallStore *in = mem_grow(m, NULL, &cap, 1, sizeof *in);          // the run may outlive this call's own frame in what it keeps
    *in = (CallStore){.m = m, .file = recipe_words(r.file), .help = help ? help : &NONE, .id = atomic_fetch_add_explicit(&runs, 1, memory_order_relaxed) + 1};
    Star *s = star_open(m, &r);
    in->run = s;
    // The game's own look first: a recipe that says another has that one.
    if (in->help->look.n) {
        CallHelp bare = *in->help; CallStore game; StarRules own = r;
        bare.look = (Text){0}; own.file = "art.toml";
        if (!call_run(m, &own, in->help->look.p, in->help->look.n, &bare, &game, wrong)) { *said = *in; wrong->message = recipe_words(call_say(s, "[look] of art.toml: %.*s", (int)wrong->message.n, wrong->message.p)); wrong->at = (RSpan){.file = in->file, .line = 1, .col = 1}; return false; }
        in->recipe.look = game.recipe.look;
        if (in->recipe.look) in->recipe.look->span = (RSpan){.file = recipe_words("art.toml")};
    }
    star_keep(s, in);
    star_told_lost(s, lost);
    give(s);
    Text source = {text, n}; const char *call, *option; uint32_t at;
    bool ok = star_run(s, text, n); const StarWrong w = *star_wrong(s);
    *said = *in;
    if ((ok || (w.why.n >= sizeof STAR_STOPPED - 1 && !memcmp(w.why.p, STAR_STOPPED, sizeof STAR_STOPPED - 1))) && star_unread(s, &call, &option, &at)) { *wrong = unread(s, source, call, option, at); return false; }
    if (!ok) *wrong = told(s, source, &w, !star_steps(s));
    return ok;
}

bool call_settle(CallStore *said, CallWrong *wrong) {
    Star *s = said->run;
    *store(s) = *said;
    folk_lent(s);                          // the figures a crowd's pieces are made on are settled as the recipe's own are
    bool ok = call_settled(s, wrong);
    folk_taken(s);
    if (ok && BAD) { ok = false; *wrong = (CallWrong){{.file = said->file}, star_wrong(s)->why, {0}}; }
    *said = *store(s);
    return ok;
}

bool call_eval(Mem *m, const StarRules *rules, const char *text, size_t n, const CallHelp *help, CallStore *said, CallWrong *wrong) {
    return call_run(m, rules, text, n, help, said, wrong) && call_settle(said, wrong);
}

/// Any thing of a recipe as JSON, for who holds two against each other.
Text call_json_text(Mem *m, const Way *w, const void *of) { JsonOut o = json_out(m, false); recipe_json(&o, w, of); return (Text){(const char *)o.to.p, o.to.n}; }
