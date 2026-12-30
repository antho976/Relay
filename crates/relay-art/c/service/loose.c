// What stands on a command line is as often written the way Python prints it as the way JSON has it: .22, True, None, (1, 2), 'text', a comma too many.
// Each of those can mean one thing only, so it is read as that. What is no JSON then either stays refused, with the place in what was written.
#include "service/in.h"

static bool digit(char c) { return c >= '0' && c <= '9'; }
static bool in_word(char c) { return digit(c) || c == '_' || ((c | 32) >= 'a' && (c | 32) <= 'z') || (c & 0x80); }
static void put(Mem *m, Bytes *b, const char *s) { bytes_put(m, b, s, strlen(s)); }
/// A text in either kind of mark, as JSON has it; where it goes on, or the end where nothing closes it.
static size_t quoted(Mem *m, Bytes *b, Text t, size_t i) {
    const char mark = t.p[i++];
    put(m, b, "\"");
    while (i < t.n && t.p[i] != mark) {
        if (t.p[i] == '\\' && i + 1 < t.n) {
            // `\'` is Python's own; all others are JSON's too.
            if (t.p[i + 1] != '\'') bytes_put(m, b, t.p + i, 1);
            bytes_put(m, b, t.p + i + 1, 1);
            i += 2;
            continue;
        }
        if (t.p[i] == '"') put(m, b, "\\");
        bytes_put(m, b, t.p + i++, 1);
    }
    if (i >= t.n) return t.n;
    put(m, b, "\"");
    return i + 1;
}
static void marked(Mem *m, Ids *from, size_t to, size_t at) { while (from->n < to) PUSH(m, *from, (uint32_t)at); }
Tree *service_loose(Mem *m, Text t, JsonWrong *w) {
    static const char *const SAID[][2] = {{"True", "true"}, {"False", "false"}, {"None", "null"}};
    Tree *is = jot_read(m, t, w);
    if (is) return is;
    Bytes b = {0};
    Ids from = {0};                                      // of each byte that is read: where it stood in what was written
    for (size_t i = 0, was = 0; i < t.n; marked(m, &from, b.n, was), was = i) {
        const char c = t.p[i], last = i ? t.p[i - 1] : ' ', next = i + 1 < t.n ? t.p[i + 1] : ' ';
        if (c == '"' || c == '\'') { i = quoted(m, &b, t, i); continue; }
        if (c == '(' || c == ')') { put(m, &b, c == '(' ? "[" : "]"); i++; continue; }
        if (c == '.' && digit(next) && !digit(last)) { put(m, &b, "0."); i++; continue; }
        if (c == '.' && digit(last) && !digit(next)) { put(m, &b, ".0"); i++; continue; }
        if (c == '+' && (digit(next) || next == '.') && last != 'e' && last != 'E') { i++; continue; }
        if (c == ',') {
            size_t k = i + 1;
            while (k < t.n && (t.p[k] == ' ' || t.p[k] == '\n')) k++;
            if (k < t.n && (t.p[k] == ']' || t.p[k] == '}' || t.p[k] == ')')) { i++; continue; }
        }
        bool word = false;
        for (size_t k = 0; k < sizeof SAID / sizeof *SAID && !word && !in_word(last); k++) {
            const size_t n = strlen(SAID[k][0]);
            word = i + n <= t.n && !memcmp(t.p + i, SAID[k][0], n) && (i + n == t.n || !in_word(t.p[i + n]));
            if (word) { put(m, &b, SAID[k][1]); i += n; }
        }
        if (word) continue;
        bytes_put(m, &b, &c, 1);
        i++;
    }
    JsonWrong again = {0};
    is = jot_read(m, (Text){(const char *)b.p, b.n}, &again);
    if (is) return is;
    // What is wrong once all that is read, at its place in what was written.
    size_t at = 0, line = 1;
    while (at < b.n && line < again.line) line += b.p[at++] == '\n';
    at += again.column ? again.column - 1 : 0;
    const size_t to = at < from.n ? from.p[at] : t.n;
    *w = again;
    w->line = w->column = 1;
    for (size_t i = 0; i < to && i < t.n; i++) { if (t.p[i] == '\n') { w->line++; w->column = 1; } else w->column++; }
    return NULL;
}
