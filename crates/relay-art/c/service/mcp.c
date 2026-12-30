// `relay-art mcp`: src/mcp.rs. The art_* tools over MCP's JSON-RPC on stdin and stdout, each one call to the daemon with the server's worktree as
// root. The picture of a call that makes one goes with its answer, a smaller copy where it is larger than a model takes.
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/guard.h"
#include "service/in.h"
#include "view/view.h"
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char *const PROTOCOLS[] = {"2026-07-28", "2025-11-25", "2025-06-18"};

static Tree *with(Mem *m, Tree *o, const char *key, const char *word) { jot_set(m, o, key, jot_words(m, jot_t(word))); return o; }
/// Whether all of it went.
static bool put(Mem *m, const Tree *t) {
    Text x = jot_text(m, t, false);
    return fwrite(x.p, 1, x.n, stdout) == x.n && putchar('\n') != EOF && !fflush(stdout);
}
Tree *mcp_request(Mem *m, Text name, const Tree *args, const char *root) {
    if (!jot_starts(name, "art_")) return NULL;
    Tree *req = args->kind == JSON_OBJECT ? jot_copy(m, args) : jot_object(m), *roots = service_write_roots(m);
    jot_set(m, req, "op", jot_words(m, (Text){name.p + 4, name.n - 4}));
    jot_set(m, req, "root", jot_words(m, jot_t(root)));
    if (roots) jot_set(m, req, "write_roots", roots);
    return req;
}
/// Word of a long one goes to whoever asked for it.
static void progress(void *of, const char *now, uint64_t secs) {
    const Tree *token = of;
    if (!token) return;
    Mem m;
    mem_open(&m);
    Tree *v = with(&m, with(&m, jot_object(&m), "jsonrpc", "2.0"), "method", "notifications/progress"), *p = jot_object(&m);
    jot_set(&m, p, "progressToken", jot_copy(&m, token));
    jot_set(&m, p, "progress", jot_whole(&m, (int64_t)secs));
    jot_set(&m, p, "message", jot_say(&m, "%llu s: %s", (unsigned long long)secs, now));
    jot_set(&m, v, "params", p);
    put(&m, v);
    mem_close(&m);
}
struct McpLine { Client c; Mem m; bool is; };
typedef McpLine Held;
static bool held(Held *h) {
    if (h->is) return true;
    mem_open(&h->m);
    h->is = !client_open(&h->c, &h->m);
    if (!h->is) mem_close(&h->m);
    return h->is;
}
static void let_go(Held *h) { if (h->is) { client_close(&h->c); mem_close(&h->m); } h->is = false; }

/// What its picture shows, of a call that made one; whether there is any.
static bool shown(Mem *m, Text name, const Tree *a, const char *root, Tree *content) {
    static const char *const OF[] = {"art_view", "art_film", "art_render", "art_effect", "art_match", "art_trace", "art_review", "art_eye", "art_snap"};
    enum { SIDE = 2048 };                   // MCP_SIDE
    bool is = false;
    Bytes b, small;
    Text p;
    uint32_t size[2];
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) is |= recipe_is(name, OF[i]);
    if (!is || !jot_yes(jot_get(a, "ok")) || (!jot_word(jot_get(a, "preview"), &p) && !jot_word(jot_get(a, "path"), &p))) return false;
    if (service_read(m, p.n && p.p[0] == '/' ? jot_word_of(m, p) : jot_fmt(m, "%s/%.*s", root, TREE_T(p)), false, &b)) return false;
    if (view_fit(m, b.p, b.n, SIDE, 1, &small, size)) {
        Tree *line = with(m, jot_object(m), "type", "text");
        jot_set(m, line, "text", jot_say(m, "The picture is shown here at %u x %u; %.*s has it at full size.", size[0], size[1], TREE_T(p)));
        jot_push(m, content, line);
        b = small;
    }
    Tree *is_ = with(m, with(m, jot_object(m), "type", "image"), "mimeType", "image/png");
    jot_set(m, is_, "data", jot_words(m, service_base64(m, b.p, b.n)));
    jot_push(m, content, is_);
    return true;
}
/// The first topic without its list of calls: whoever reads it here has them from tools/list, and there with all they take.
static Text unlisted(Mem *m, Text t) {
    const size_t from = jot_find(t, "\nTools (MCP and "), to = jot_find(t, "\nLoop: ");
    return from == SIZE_MAX || to == SIZE_MAX || to < from ? t : jot_t(jot_fmt(m, "%.*s%.*s", (int)from, t.p, (int)(t.n - to), t.p + to));
}
/// The words of an answer: a topic as it is, all else as JSON an agent reads (lean.c).
static Text worded(Mem *m, const Tree *req, const Tree *a, bool seen) {
    Text t;
    if (service_in_full()) return jot_text(m, a, false);
    if (jot_is(jot_get(req, "op"), "spec") && jot_word(jot_get(a, "text"), &t)) return unlisted(m, t);
    return jot_text(m, service_lean(m, req, a, seen, true), false);
}
static Tree *call(Held *h, Mem *m, const Tree *msg, const char *root) {
    const Tree *params = jot_get(msg, "params"), *args = jot_get(params, "arguments"), *token = jot_get(jot_get(params, "_meta"), "progressToken");
    Text name = {"", 0};
    jot_word(jot_get(params, "name"), &name);
    Tree *out = jot_object(m), *content = jot_list(m), *req = mcp_request(m, name, args, root), *a = NULL;
    if (!req) {
        Tree *line = with(m, jot_object(m), "type", "text");
        jot_set(m, line, "text", jot_say(m, "no tool named %.*s", TREE_T(name)));
        jot_push(m, content, line);
        jot_set(m, out, "content", content);
        jot_set(m, out, "isError", jot_bool(m, true));
        return out;
    }
    const char *why = NULL;
    bool ended = false;
    void *of = jot_none(token) ? NULL : (void *)(uintptr_t)token;
    // One that has gone when idle is started again, once; ended in the middle of its work, it would be again.
    for (int i = 0; i < 2 && !a && !ended; i++) if (held(h) && !(a = client_call(&h->c, m, jot_copy(m, req), progress, of, &why, &ended))) let_go(h);
    if (!a) a = service_fail(m, "%s", ended ? why : "relay-art daemon not reachable");
    Tree *line = with(m, jot_object(m), "type", "text"), *pictures = jot_list(m);
    const bool seen = shown(m, name, a, root, pictures);
    jot_set(m, line, "text", jot_words(m, worded(m, req, a, seen)));
    jot_push(m, content, line);
    for (size_t i = 0; i < pictures->n; i++) jot_push(m, content, pictures->p[i].is);
    jot_set(m, out, "content", content);
    jot_set(m, out, "isError", jot_bool(m, !jot_yes(jot_get(a, "ok"))));
    return out;
}
static Tree *hello(Mem *m, const Tree *msg) {
    const Tree *asked = jot_get(jot_get(msg, "params"), "protocolVersion");
    const char *v = PROTOCOLS[2];
    for (size_t i = 0; i < 3; i++) if (jot_is(asked, PROTOCOLS[i])) v = PROTOCOLS[i];
    Tree *o = with(m, jot_object(m), "protocolVersion", v), *can = jot_object(m), *me = jot_object(m);
    jot_set(m, can, "tools", jot_object(m));
    jot_set(m, o, "capabilities", can);
    jot_set(m, o, "serverInfo", with(m, with(m, with(m, me, "name", "relay-art"), "title", "Relay art"), "version", TOLD_VERSION));
    return with(m, o, "instructions", "Read art_spec once (topics solids, figures and clips before that work), then build, query and check before you look. Every path is inside the worktree.");
}
const Tree *mcp_read(Mem *m, Text line, Text *of, Text *id) {
    JsonWrong w;
    const Tree *msg = jot_read(m, line, &w), *name = jot_get(jot_get(msg ? msg : jot_null(m), "params"), "name");
    Text t = {"", 0};
    *id = t;
    if (!msg) return NULL;
    for (size_t i = 0; msg->kind == JSON_OBJECT && i < msg->n; i++) if (jot_alike(msg->p[i].key, jot_t("id"))) *id = jot_text(m, msg->p[i].is, false);
    // What it is called by whoever tells that it was never answered.
    jot_word(jot_is(jot_get(msg, "method"), "tools/call") ? name : jot_get(msg, "method"), &t);
    const char *file = service_file_of(jot_get(jot_get(msg, "params"), "arguments"));
    *of = jot_t(jot_fmt(m, "%.*s%s%s", TREE_T(t), file ? " " : "", file ? file : ""));
    if (id->n > GUARD_ID_LONG) *id = jot_t("null");
    return msg;
}
const Tree *mcp_answer(Mem *all, McpLine **held_, Mem *m, const Tree *msg, const char *root) {
    if (!*held_) *held_ = NEW(all, McpLine, {.is = false});
    JsonWrong w;
    const Tree *id = NULL, *method = jot_get(msg, "method");
    for (size_t i = 0; msg->kind == JSON_OBJECT && i < msg->n; i++) if (jot_alike(msg->p[i].key, jot_t("id"))) id = msg->p[i].is;
    Tree *result = NULL;
    if (jot_is(method, "initialize")) result = hello(m, msg);
    else if (jot_is(method, "tools/list")) { result = jot_object(m); jot_set(m, result, "tools", jot_read(m, told_tools(), &w)); }
    else if (jot_is(method, "ping")) result = jot_object(m);
    else if (jot_is(method, "tools/call")) result = call(*held_, m, msg, root);
    if (!id) return NULL;
    Tree *v = with(m, jot_object(m), "jsonrpc", "2.0");
    jot_set(m, v, "id", jot_copy(m, id));
    if (result) jot_set(m, v, "result", result);
    else { Tree *e = jot_object(m); jot_set(m, e, "code", jot_whole(m, -32601)); jot_set(m, v, "error", with(m, e, "message", "Method not found")); }
    return v;
}
Text mcp_failed(Mem *m, const Tree *answer, const char *of, Text id) {
    if (!id.n) return (Text){"", 0};        // nobody asked for an answer
    Tree *v = with(m, jot_object(m), "jsonrpc", "2.0"), *o = jot_object(m);
    if (jot_starts(jot_t(of), "art_")) {
        Tree *content = jot_list(m), *line = with(m, jot_object(m), "type", "text");
        jot_set(m, line, "text", jot_words(m, worded(m, jot_object(m), answer, false)));
        jot_push(m, content, line);
        jot_set(m, o, "content", content);
        jot_set(m, o, "isError", jot_bool(m, true));
        jot_set(m, v, "result", o);
    } else {
        jot_set(m, o, "code", jot_whole(m, -32603));
        jot_set(m, o, "message", jot_copy(m, jot_get(jot_get(answer, "error"), "message")));
        jot_set(m, v, "error", o);
    }
    return guard_text(m, v, id);
}
/// This side only hands on: each line is read, asked and answered by a process of its own (guard.h).
int mcp_serve(const char *root) {
    char *top = realpath(root, NULL);
    if (!top) return 1;
    // Whoever does not read any more is seen when it is written to.
    signal(SIGPIPE, SIG_IGN);
    Mem m;
    mem_open(&m);
    const char *at = jot_word_of(&m, jot_t(top));
    free(top);
    Guard *g = guard_open(&(GuardSet){.shelf = serve_shelf(&m), .most = 1, .mcp = at});
    GuardLines *in = NEW(&m, GuardLines, {.fd = 0});
    int line, more, out = 0;
    bool whole;
    while (!out && (more = guard_line(in, &line, &whole))) {
        if (more < 0) { out = 1; break; }
        Mem own;
        GuardSaid said;
        mem_open(&own);
        guard_ask(g, &own, line, whole, -1, &said);
        if (said.close || !guard_say(1, &said)) out = 1;
        if (said.fd >= 0) close(said.fd);
        close(line);
        mem_close(&own);
    }
    guard_close(g);
    mem_close(&m);
    return out;
}
