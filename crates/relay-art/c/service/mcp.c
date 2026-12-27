// `relay-art mcp`: src/mcp.rs. The art_* tools over MCP's JSON-RPC on stdin and stdout, each one call to the daemon with the server's worktree as
// root. The Rust also sends the picture of a call that makes one; none of those calls is in C yet (later.c), and whoever joins them adds it
// where `picture` stands below, a smaller copy of it with src/view.rs, `fit`.
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char *const PROTOCOLS[] = {"2026-07-28", "2025-11-25", "2025-06-18"};
#define MOST_ASKED ((size_t)256 << 20)

static Tree *with(Mem *m, Tree *o, const char *key, const char *word) { tree_set(m, o, key, tree_words(m, tree_t(word))); return o; }
/// Whether all of it went.
static bool put(Mem *m, const Tree *t) {
    Text x = tree_text(m, t, false);
    return fwrite(x.p, 1, x.n, stdout) == x.n && putchar('\n') != EOF && !fflush(stdout);
}
Tree *mcp_request(Mem *m, Text name, const Tree *args, const char *root) {
    if (!tree_starts(name, "art_")) return NULL;
    Tree *req = args->kind == JSON_OBJECT ? tree_copy(m, args) : tree_object(m), *roots = service_write_roots(m);
    tree_set(m, req, "op", tree_words(m, (Text){name.p + 4, name.n - 4}));
    tree_set(m, req, "root", tree_words(m, tree_t(root)));
    if (roots) tree_set(m, req, "write_roots", roots);
    return req;
}
/// Word of a long one goes to whoever asked for it.
static void progress(void *of, const char *now, uint64_t secs) {
    const Tree *token = of;
    if (!token) return;
    Mem m;
    mem_open(&m);
    Tree *v = with(&m, with(&m, tree_object(&m), "jsonrpc", "2.0"), "method", "notifications/progress"), *p = tree_object(&m);
    tree_set(&m, p, "progressToken", tree_copy(&m, token));
    tree_set(&m, p, "progress", tree_whole(&m, (int64_t)secs));
    tree_set(&m, p, "message", tree_say(&m, "%llu s: %s", (unsigned long long)secs, now));
    tree_set(&m, v, "params", p);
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

static Tree *call(Held *h, Mem *m, const Tree *msg, const char *root) {
    const Tree *params = tree_get(msg, "params"), *args = tree_get(params, "arguments"), *token = tree_get(tree_get(params, "_meta"), "progressToken");
    Text name = {"", 0}, t;
    tree_word(tree_get(params, "name"), &name);
    Tree *out = tree_object(m), *content = tree_list(m), *req = mcp_request(m, name, args, root), *a = NULL;
    if (!req) {
        Tree *line = with(m, tree_object(m), "type", "text");
        tree_set(m, line, "text", tree_say(m, "no tool named %.*s", TREE_T(name)));
        tree_push(m, content, line);
        tree_set(m, out, "content", content);
        tree_set(m, out, "isError", tree_bool(m, true));
        return out;
    }
    const char *why = NULL;
    bool ended = false;
    void *of = tree_none(token) ? NULL : (void *)(uintptr_t)token;
    // One that has gone when idle is started again, once; ended in the middle of its work, it would be again.
    for (int i = 0; i < 2 && !a && !ended; i++) if (held(h) && !(a = client_call(&h->c, m, tree_copy(m, req), progress, of, &why, &ended))) let_go(h);
    if (!a) a = service_fail(m, "%s", ended ? why : "relay-art daemon not reachable");
    t = tree_text(m, a, false);
    Tree *line = with(m, tree_object(m), "type", "text");
    tree_set(m, line, "text", tree_words(m, t));
    tree_push(m, content, line);
    // picture: {"type": "image", "mimeType": "image/png", "data": service_base64(..)} of `preview` or `path` goes here
    tree_set(m, out, "content", content);
    tree_set(m, out, "isError", tree_bool(m, !tree_yes(tree_get(a, "ok"))));
    return out;
}
static Tree *hello(Mem *m, const Tree *msg) {
    const Tree *asked = tree_get(tree_get(msg, "params"), "protocolVersion");
    const char *v = PROTOCOLS[2];
    for (size_t i = 0; i < 3; i++) if (tree_is(asked, PROTOCOLS[i])) v = PROTOCOLS[i];
    Tree *o = with(m, tree_object(m), "protocolVersion", v), *can = tree_object(m), *me = tree_object(m);
    tree_set(m, can, "tools", tree_object(m));
    tree_set(m, o, "capabilities", can);
    tree_set(m, o, "serverInfo", with(m, with(m, with(m, me, "name", "relay-art"), "title", "Relay art"), "version", TOLD_VERSION));
    return with(m, o, "instructions", "Read art_spec once (topics solids, figures and clips before that work), then build, query and check before you look.");
}
/// One line of input. False: nobody reads what is answered.
static bool line_in(Held *h, Text line, const char *root) {
    Mem m;
    JsonWrong w;
    bool good = true;
    mem_open(&m);
    const Tree *msg = tree_read(&m, line, &w);
    const Tree *id = NULL;
    for (size_t i = 0; msg && msg->kind == JSON_OBJECT && i < msg->n; i++) if (tree_alike(msg->p[i].key, tree_t("id"))) id = msg->p[i].is;
    if (msg) {
        const Tree *method = tree_get(msg, "method");
        Tree *result = NULL;
        if (tree_is(method, "initialize")) result = hello(&m, msg);
        else if (tree_is(method, "tools/list")) { result = tree_object(&m); tree_set(&m, result, "tools", tree_read(&m, told_tools(), &w)); }
        else if (tree_is(method, "ping")) result = tree_object(&m);
        else if (tree_is(method, "tools/call")) result = call(h, &m, msg, root);
        if (id) {
            Tree *v = with(&m, tree_object(&m), "jsonrpc", "2.0");
            tree_set(&m, v, "id", tree_copy(&m, id));
            if (result) tree_set(&m, v, "result", result);
            else { Tree *e = tree_object(&m); tree_set(&m, e, "code", tree_whole(&m, -32601)); tree_set(&m, v, "error", with(&m, e, "message", "Method not found")); }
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
    const char *at = tree_word_of(&m, tree_t(top));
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
