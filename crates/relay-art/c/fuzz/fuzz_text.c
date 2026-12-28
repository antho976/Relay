// Texts from outside that no other target has. The first byte says which: a project's art.toml by itself, a line an MCP server is sent (all but a
// call, which would start a daemon), JSON written and read again, numbers written and read again.
#include <math.h>
#include "fuzz/fuzz_text.h"
#include "service/daemon.h"
#include "check/toml.h"
static void look(Text t) { fuzz_look(t.p, t.n); }
static void toml(Mem *m, Text t) {
    TomlWrong w = {0};
    const Toml *o = toml_read(m, t, &w);
    if (!o) give_up("no TOML and no word of it");
    if (w.is && (w.a > w.b || w.b > t.n)) give_up("a place that is not in the text");
    if (w.is) { const char *s = toml_said(m, t, &w); fuzz_look(s, strlen(s)); if (!*s) give_up("refused without a reason"); }
}
static void mcp(Mem *m, Text t) {
    static Mem all;
    static McpLine *held;
    if (!held) mem_open(&all);
    Text of, id;
    const Tree *msg = mcp_read(m, t, &of, &id);
    if (!msg) return;                       // no JSON, and then it says nothing more of it
    look(of);
    look(id);
    const Text said = mcp_failed(m, service_fail(m, "%.*s", TREE_T(of)), jot_word_of(m, of), id);
    look(said);
    JsonWrong w;
    if (said.n && !jot_read(m, said, &w)) give_up("an answer that is no JSON");
    if (jot_is(jot_get(msg, "method"), "tools/call")) return;
    const Tree *a = mcp_answer(&all, &held, m, msg, "/tmp");
    if (a) look(jot_text(m, a, false));
}
/// Written and read again it is the same.
static void json(Mem *m, Text t) {
    JsonWrong w;
    const Tree *a = jot_read(m, t, &w);
    if (!a) { if (!*w.why) give_up("refused without a reason"); return; }
    for (int pretty = 0; pretty < 2; pretty++) {
        const Tree *b = jot_read(m, jot_text(m, jot_copy(m, a), pretty), &w);
        if (!b || !jot_same(a, b)) give_up("written and read again it is another");
    }
    const char *q = jot_quoted(m, t);
    fuzz_look(q, strlen(q));
    look(jot_trim(t));
}
static void numbers(Mem *m, Text t) {
    for (size_t i = 0; i + 8 <= t.n; i += 8) {
        double x, y;
        float f;
        char to[REAL_ROOM];
        memcpy(&x, t.p + i, 8);
        memcpy(&f, t.p + i, 4);
        const char *all[] = {jot_r64(m, x), jot_d64(m, x), jot_f32(m, f), jot_d32(m, f), jot_fix(m, x, (int)((uint8_t)t.p[i] % 20))};
        for (size_t k = 0; k < sizeof all / sizeof *all; k++) fuzz_look(all[k], strlen(all[k]));
        if (isfinite(x)) { to[real_text(x, to)] = 0; if (strtod(to, NULL) != x || strtod(all[0], NULL) != x || strtod(all[1], NULL) != x) give_up("a number that reads back as another"); }
        if (isfinite(f)) { to[real32_text(f, to)] = 0; if (strtof(to, NULL) != f || strtof(all[2], NULL) != f || strtof(all[3], NULL) != f) give_up("a float that reads back as another"); }
        const Json j = {.kind = JSON_NUMBER, .n = strlen(all[0]), .text = all[0]};
        if (isfinite(x) && (!json_f64(&j, &y) || y != x)) give_up("a number that JSON reads as another");
    }
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    Mem m;
    mem_open(&m);
    const Text t = {(const char *)p + 1, n - 1};
    const bool good = utf8_good(p + 1, n - 1) == n - 1;
    switch (p[0] % 4) {
        case 0: if (good) toml(&m, t); break;
        case 1: mcp(&m, t); break;
        case 2: json(&m, t); break;
        default: numbers(&m, t);
    }
    mem_close(&m);
    return 0;
}
