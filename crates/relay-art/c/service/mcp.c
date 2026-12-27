// `relay-art mcp`: src/mcp.rs. The art_* tools over MCP's JSON-RPC on stdin and stdout, each one call to the daemon with the server's worktree as
// root. The picture of a call that makes one goes with its answer, a smaller copy where it is larger than a model takes.
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include "view/view.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char *const PROTOCOLS[] = {"2026-07-28", "2025-11-25", "2025-06-18"};
#define MOST_ASKED ((size_t)256 << 20)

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
typedef struct { Client c; Mem m; bool is; } Held;
static bool held(Held *h) {
    if (h->is) return true;
    mem_open(&h->m);
    h->is = !client_open(&h->c, &h->m);
    if (!h->is) mem_close(&h->m);
    return h->is;
}
static void let_go(Held *h) { if (h->is) { client_close(&h->c); mem_close(&h->m); } h->is = false; }

/// What its picture shows, of a call that made one.
static void shown(Mem *m, Text name, const Tree *a, const char *root, Tree *content) {
    static const char *const OF[] = {"art_view", "art_film", "art_render", "art_effect", "art_match", "art_trace", "art_review", "art_snap"};
    enum { SIDE = 2048 };                   // MCP_SIDE
    bool is = false;
    Bytes b, small;
    Text p;
    uint32_t size[2];
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) is |= recipe_is(name, OF[i]);
    if (!is || !jot_yes(jot_get(a, "ok")) || (!jot_word(jot_get(a, "preview"), &p) && !jot_word(jot_get(a, "path"), &p))) return;
    if (service_read(m, p.n && p.p[0] == '/' ? jot_word_of(m, p) : jot_fmt(m, "%s/%.*s", root, TREE_T(p)), false, &b)) return;
    if (view_fit(m, b.p, b.n, SIDE, 1, &small, size)) {
        Tree *line = with(m, jot_object(m), "type", "text");
        jot_set(m, line, "text", jot_say(m, "The picture is shown here at %u x %u; %.*s has it at full size.", size[0], size[1], TREE_T(p)));
        jot_push(m, content, line);
        b = small;
    }
    Tree *is_ = with(m, with(m, jot_object(m), "type", "image"), "mimeType", "image/png");
    jot_set(m, is_, "data", jot_words(m, service_base64(m, b.p, b.n)));
    jot_push(m, content, is_);
}
static Tree *call(Held *h, Mem *m, const Tree *msg, const char *root) {
    const Tree *params = jot_get(msg, "params"), *args = jot_get(params, "arguments"), *token = jot_get(jot_get(params, "_meta"), "progressToken");
    Text name = {"", 0}, t;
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
    t = jot_text(m, a, false);
    Tree *line = with(m, jot_object(m), "type", "text");
    jot_set(m, line, "text", jot_words(m, t));
    jot_push(m, content, line);
    shown(m, name, a, root, content);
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
    return with(m, o, "instructions", "Read art_spec once (topics solids, figures and clips before that work), then build, query and check before you look.");
}
/// One line of input. False: nobody reads what is answered.
static bool line_in(Held *h, Text line, const char *root) {
    Mem m;
    JsonWrong w;
    bool good = true;
    mem_open(&m);
    const Tree *msg = jot_read(&m, line, &w);
    const Tree *id = NULL;
    for (size_t i = 0; msg && msg->kind == JSON_OBJECT && i < msg->n; i++) if (jot_alike(msg->p[i].key, jot_t("id"))) id = msg->p[i].is;
    if (msg) {
        const Tree *method = jot_get(msg, "method");
        Tree *result = NULL;
        if (jot_is(method, "initialize")) result = hello(&m, msg);
        else if (jot_is(method, "tools/list")) { result = jot_object(&m); jot_set(&m, result, "tools", jot_read(&m, told_tools(), &w)); }
        else if (jot_is(method, "ping")) result = jot_object(&m);
        else if (jot_is(method, "tools/call")) result = call(h, &m, msg, root);
        if (id) {
            Tree *v = with(&m, jot_object(&m), "jsonrpc", "2.0");
            jot_set(&m, v, "id", jot_copy(&m, id));
            if (result) jot_set(&m, v, "result", result);
            else { Tree *e = jot_object(&m); jot_set(&m, e, "code", jot_whole(&m, -32601)); jot_set(&m, v, "error", with(&m, e, "message", "Method not found")); }
            good = put(&m, v);
        }
    }
    mem_close(&m);
    return good;
}
int mcp_serve(const char *root) {
    Mem m;
    Bytes in = {0};
    Held h = {.is = false};
    size_t looked = 0;
    int out = 0;
    // Whoever does not read any more is seen when it is written to.
    signal(SIGPIPE, SIG_IGN);
    char *top = realpath(root, NULL);
    if (!top) return 1;
    mem_open(&m);
    const char *at = jot_word_of(&m, jot_t(top));
    free(top);
    for (bool open = true; open && !out;) {
        enum { MORE = 1 << 16 };
        ssize_t k = read(0, bytes_more(&m, &in, MORE), MORE);
        int e = errno;
        in.n -= MORE - (size_t)(k > 0 ? k : 0);
        if (k < 0 && e == EINTR) continue;
        if (k < 0) out = 1;
        if (k <= 0) open = false;
        size_t from = 0;
        while (from < in.n && !out) {
            const uint8_t *end = memchr(in.p + looked, '\n', in.n - looked);
            if (!end && open) break;
            size_t to = end ? (size_t)(end - in.p) : in.n;
            looked = end ? to + 1 : to;
            Text t = {(const char *)in.p + from, to - from};
            from = looked;
            if (utf8_good((const uint8_t *)t.p, t.n) != t.n || !line_in(&h, t, at)) out = 1;
        }
        if (from) { memmove(in.p, in.p + from, in.n - from); in.n -= from; }
        looked = in.n;
        if (in.n > MOST_ASKED) out = 1;
    }
    let_go(&h);
    mem_close(&m);
    return out;
}
