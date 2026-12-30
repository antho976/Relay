// What one call of the command line takes, asked with --help: its lines of told/usage.txt, and what the tool of that name says of each option (told/tools.json).
#include "service/in.h"

static bool ends(char c) { return !((c >= 'a' && c <= 'z') || c == '_'); }
/// The lines of the usage that are of this call. Several calls may share a line; two spaces or more part them.
static Bytes usage_of(Mem *m, const char *cmd) {
    static const char WHO[] = "relay-art ";
    const Text all = told_usage();
    const size_t who = strlen(WHO), n = strlen(cmd);
    Bytes b = {0};
    if (!n) return b;
    for (size_t i = 0; i + who + n < all.n; i++) {
        const bool first = !i || all.p[i - 1] == '\n' || (i > 1 && all.p[i - 1] == ' ' && all.p[i - 2] == ' ');
        if (!first || memcmp(all.p + i, WHO, who) || memcmp(all.p + i + who, cmd, n) || !ends(all.p[i + who + n])) continue;
        size_t to = i + who;
        // To the next call, or to the end of the line and of those that go on with it.
        while (to < all.n) {
            if (all.p[to] == '\n' && (to + 1 >= all.n || all.p[to + 1] != ' ')) break;
            if (to + who + 2 < all.n && all.p[to] == ' ' && all.p[to + 1] == ' ' && !memcmp(all.p + to + 2, WHO, who)) break;
            to++;
        }
        while (to > i && all.p[to - 1] == ' ') to--;
        bytes_put(m, &b, all.p + i, to - i);
        bytes_put(m, &b, "\n", 1);
        i = to;
    }
    // `stats | stop [force=true] | serve`: those that share one line and one name before it.
    for (size_t i = 2; !b.n && i + n < all.n; i++) {
        if (memcmp(all.p + i - 2, "| ", 2) || memcmp(all.p + i, cmd, n) || !ends(all.p[i + n])) continue;
        size_t to = i + n;
        while (to < all.n && all.p[to] != '|' && all.p[to] != '\n') to++;
        while (all.p[to - 1] == ' ') to--;
        bytes_put(m, &b, WHO, who);
        bytes_put(m, &b, all.p + i, to - i);
        bytes_put(m, &b, "\n", 1);
    }
    return b;
}
static void put(Mem *m, Bytes *b, const char *s) { bytes_put(m, b, s, strlen(s)); }
/// The tools are art_view and so on to who has them as tools, and here they are words behind the program's name.
static Text spoken(Mem *m, Text t) {
    Bytes b = {0};
    for (size_t i = 0; i < t.n; i++) {
        const bool tool = i + 4 < t.n && !memcmp(t.p + i, "art_", 4) && (!i || t.p[i - 1] == ' ' || t.p[i - 1] == '(');
        if (tool) { put(m, &b, "relay-art "); i += 3; }
        else bytes_put(m, &b, t.p + i, 1);
    }
    return (Text){(const char *)b.p, b.n};
}
/// What kind of thing an option is, in a word or two.
static const char *kind_of(const Tree *is) {
    const Tree *type = jot_get(is, "type");
    if (jot_is(type, "number") || jot_is(type, "integer")) return "number";
    if (jot_is(type, "boolean")) return "true or false";
    if (jot_is(type, "string")) return "text";
    if (jot_is(type, "object")) return "{..}";
    if (jot_is(type, "array")) return "[..]";
    return "of several kinds";
}
Text service_help(Mem *m, const char *cmd) {
    JsonWrong w;
    Bytes b = usage_of(m, cmd);
    const Tree *all = jot_read(m, told_tools(), &w), *tool = NULL;
    for (size_t i = 0; all && i < all->n; i++) if (jot_is(jot_get(all->p[i].is, "name"), jot_fmt(m, "art_%s", cmd))) tool = all->p[i].is;
    if (!tool) return (Text){(const char *)b.p, b.n};
    Text t = {0};
    if (jot_word(jot_get(tool, "description"), &t)) put(m, &b, jot_fmt(m, "\n%.*s\n\nIts options, as name=value:\n", TREE_T(spoken(m, t))));
    const Tree *props = jot_get(jot_get(tool, "inputSchema"), "properties");
    static const char *const KINDS[] = {"number", "true or false", "text", "[..]", "{..}", "of several kinds"};
    const char *bare[sizeof KINDS / sizeof *KINDS] = {0};
    for (size_t i = 0; i < props->n; i++) {
        const Tree *is = props->p[i].is, *some = jot_get(is, "enum");
        const char *name = jot_word_of(m, props->p[i].key), *kind = kind_of(is), *of = "";
        for (size_t k = 0; k < some->n; k++) if (jot_word(some->p[k].is, &t)) of = jot_fmt(m, "%s%s%.*s", of, k ? ", " : "", TREE_T(t));
        if (jot_word(jot_get(is, "description"), &t)) { of = jot_fmt(m, "%s%s%.*s", of, *of ? ". " : "", TREE_T(t)); }
        const char *before = strcmp(kind, "of several kinds") ? jot_fmt(m, "%s: ", kind) : "";
        if (*of) { put(m, &b, jot_fmt(m, "  %-11s %s%s\n", name, before, of)); continue; }
        for (size_t k = 0; k < sizeof KINDS / sizeof *KINDS; k++) if (!strcmp(kind, KINDS[k])) bare[k] = bare[k] ? jot_fmt(m, "%s, %s", bare[k], name) : name;
    }
    for (size_t k = 0; k < sizeof KINDS / sizeof *KINDS; k++) if (bare[k]) put(m, &b, jot_fmt(m, "  %s: %s\n", KINDS[k], bare[k]));
    return (Text){(const char *)b.p, b.n};
}
