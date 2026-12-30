// What the program is told in words, before the service: by a shell (service/words.c) and by an agent's tools over MCP (service/mcp.c). First byte even: the
// words of a command line, one to a line; odd: a line of JSON-RPC each. The daemon is not another program here but fuzz_work.h's service, which stands in for
// client.c. Every answer that is printed is JSON, or a text of `spec`.
#include "fuzz/fuzz_tame.h"
#include "service/daemon.h"
#include <stdlib.h>
const char *client_open(Client *c, Mem *m) { *c = (Client){.m = m, .fd = -1}; return NULL; }
void client_close(Client *c) { *c = (Client){.fd = -1}; }
bool client_any(const char *socket) { return socket && !*socket; }
bool client_ended(Client *c) { return c != NULL; }
static size_t asked;
Tree *client_call(Client *c, Mem *m, Tree *q, ClientTold *each, void *of, const char **why, bool *ended) {
    *why = NULL;
    *ended = false;
    if (!c->m) give_up("a line that nobody opened");
    if (each && asked % 5 == 0) each(of, "at work", 4);
    const Tree *op = jot_there(q, "op"), *root = jot_there(q, "root");
    if (!root || !jot_is(root, work_root)) give_up("another folder than it was started for");
    jot_set(m, q, "root", jot_words(m, jot_t(".")));
    // The daemon is gone, was ended under it, or has nothing to say of it: each now and then.
    if (asked % 41 == 40) { *why = "the daemon was ended"; *ended = asked % 2; return NULL; }
    if (!tame(q, 0)) return service_fail(m, "not here");
    // What the calls do is fuzz_service.c's: most that make a picture are answered at once, with one that is there.
    static const char *const REAL[] = {"build", "check", "query", "where", "spec", "stats", "brief", "snap", "ping", "now", "shutdown"};
    bool real = asked % 64 == 0;
    for (size_t i = 0; op && i < sizeof REAL / sizeof *REAL; i++) real |= jot_is(op, REAL[i]);
    if (!real) {
        Tree *a = jot_object(m);
        jot_set(m, a, "ok", jot_bool(m, true));
        jot_set(m, a, asked % 2 ? "path" : "preview", jot_words(m, jot_t(asked % 7 ? "ref.png" : asked % 3 ? "crate.star" : "none.png")));
        return a;
    }
    smaller(m, q);
    if (op && jot_is(op, "render")) { if (!jot_there(q, "size")) jot_set(m, q, "size", jot_whole(m, 48)); if (!jot_there(q, "samples")) jot_set(m, q, "samples", jot_whole(m, 2)); }
    if (op && jot_is(op, "shutdown")) { Tree *a = jot_object(m); jot_set(m, a, "ok", jot_bool(m, true)); jot_set(m, a, "stopping", jot_bool(m, true)); return a; }
    jot_set(m, q, "root", jot_words(m, jot_t(work_root)));
    return jot_copy(m, service_handle(work(), m, q, -1));
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static FILE *none;
    work();
    if (!none) { if (!(none = fopen("/dev/null", "w"))) give_up("no /dev/null"); stdout = none; }
    if (!n) return 0;
    const bool shell = !(*p & 1);
    asked = n + *p;
    p++;
    n--;
    Mem m;
    mem_open(&m);
    if (shell) {
        char *argv[16] = {(char *)(uintptr_t)"relay-art", (char *)(uintptr_t)"--root", (char *)(uintptr_t)work_root};
        int argc = 3;
        bool good = true;
        for (size_t i = 0; i < n && argc < 15;) {
            const uint8_t *e = memchr(p + i, '\n', n - i);
            const size_t k = e ? (size_t)(e - p) - i : n - i;
            char *w = (char *)(uintptr_t)jot_word_of(&m, (Text){(const char *)p + i, k});
            // What serves goes on for ever, and a call of its own starts another program.
            good = good && strcmp(w, "serve") && strcmp(w, "mcp") && strcmp(w, "--local") && strcmp(w, "--root");
            argv[argc++] = w;
            i += k + 1;
        }
        argv[argc] = NULL;
        FILE *said = stderr;
        stderr = none;
        const int end = good ? serve_words(argc, argv) : 0;
        stderr = said;
        if (end < 0 || end > 2) give_up("it ends with another number");
    } else {
        Mem all;
        McpLine *held = NULL;
        JsonWrong w;
        mem_open(&all);
        for (size_t i = 0; i < n;) {
            const uint8_t *e = memchr(p + i, '\n', n - i);
            const size_t k = e ? (size_t)(e - p) - i : n - i;
            Text of, id;
            const Tree *msg = mcp_read(&m, (Text){(const char *)p + i, k}, &of, &id);
            i += k + 1;
            if (!msg) continue;
            fuzz_look(of.p, of.n);
            const Tree *a = mcp_answer(&all, &held, &m, msg, work_root), *no = service_fail(&m, "ended");
            if (a) work_told(&m, a);
            const Text t = mcp_failed(&m, no, jot_word_of(&m, of), id);
            if (t.n && !jot_read(&m, t, &w)) give_up("a line that is no JSON");
            if (t.n && memchr(t.p, '\n', t.n) != t.p + t.n - 1) give_up("one answer on two lines");
        }
        mem_close(&all);
    }
    mem_close(&m);
    return 0;
}
