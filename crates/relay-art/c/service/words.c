// The command line of relay-art: src/main.rs. The same calls as the daemon answers, one line of JSON each.
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include "door/sums.h"
#include "paint/shelf.h"
#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <unistd.h>

static int usage(void) { Text t = told_usage(); fprintf(stderr, "%.*s\n", TREE_T(t)); return 2; }
/// A call that is known and was asked amiss, or a word that is none: of all there is to say, the one line it is about.
static int misused(Mem *m, const char *cmd) {
    static const char WHO[] = "relay-art ";
    const Text all = told_usage();
    const char *names[64], *end = all.p + all.n, *lines = "";
    size_t n = 0;
    for (const char *p = all.p; p < end && (p = memmem(p, (size_t)(end - p), WHO, sizeof WHO - 1));) {
        const char *name = p + sizeof WHO - 1, *to = name, *stop;
        if (p > all.p && p[-1] != '\n' && !(p - all.p > 1 && p[-1] == ' ' && p[-2] == ' ')) { p = name; continue; }      // within a sentence
        while (to < end && *to >= 'a' && *to <= 'z') to++;
        const char *own = jot_word_of(m, (Text){name, (size_t)(to - name)});
        if (n < 64) names[n++] = own;
        // Up to the next call on its line, or to the end of it and of the lines that go on with it.
        for (stop = to; stop < end && !(*stop == '\n' && !(stop + 1 < end && stop[1] == ' ')) && !(end - stop > 12 && !memcmp(stop, "  relay-art ", 12)); stop++) {}
        if (!strcmp(own, cmd)) { while (stop > to && stop[-1] == ' ') stop--; lines = jot_fmt(m, "%s%.*s\n", lines, (int)(stop - p), p); }
        p = to;
    }
    if (*lines) { fprintf(stderr, "relay-art %s is asked as\n%s", cmd, lines); return 2; }
    const char *others[] = {"stop", "serve", "mcp"}, *near;
    for (size_t i = 0; i < 3 && n < 64; i++) names[n++] = others[i];
    near = service_nearest(m, jot_t(cmd), names, n);
    if (near) { fprintf(stderr, "relay-art has no `%s`; did you mean `%s`? `relay-art` alone lists all it has\n", cmd, near); return 2; }
    fprintf(stderr, "relay-art has no `%s`; it has", cmd);
    for (size_t i = 0; i < n; i++) fprintf(stderr, " %s%s", names[i], i + 1 < n ? "," : "\n");
    return 2;
}
/// A number as Rust's `parse::<f64>` takes it: strtod takes more, such as 0x10.
static bool number(Mem *m, Text t, double *out) {
    size_t i = t.n && (t.p[0] == '+' || t.p[0] == '-'), from = i, digits = 0;
    static const char *const WORDS[] = {"inf", "infinity", "nan"};
    for (int k = 0; k < 3; k++) if (t.n - i == strlen(WORDS[k]) && !strncasecmp(t.p + i, WORDS[k], t.n - i)) { *out = k < 2 ? (t.p[0] == '-' ? -(double)INFINITY : (double)INFINITY) : (double)NAN; return true; }
    for (; i < t.n && t.p[i] >= '0' && t.p[i] <= '9'; i++) digits++;
    if (i < t.n && t.p[i] == '.') for (i++; i < t.n && t.p[i] >= '0' && t.p[i] <= '9'; i++) digits++;
    if (i < t.n && digits && (t.p[i] == 'e' || t.p[i] == 'E')) {
        i++;
        if (i < t.n && (t.p[i] == '+' || t.p[i] == '-')) i++;
        size_t at = i;
        while (i < t.n && t.p[i] >= '0' && t.p[i] <= '9') i++;
        if (i == at) return false;
    }
    if (!digits || i != t.n || from > t.n) return false;
    *out = strtod(jot_word_of(m, t), NULL);
    return true;
}
/// As `parse::<u64>` does.
static bool count(const char *s, uint64_t *out) {
    if (!s) return false;
    if (*s == '+') s++;
    if (!*s) return false;
    for (*out = 0; *s; s++) if (*s < '0' || *s > '9' || __builtin_mul_overflow(*out, 10, out) || __builtin_add_overflow(*out, (uint64_t)(*s - '0'), out)) return false;
    return true;
}
/// Where the reading of a JSON stopped, with what stands before it: whoever wrote it cannot see that in the midst of forty numbers.
static void amiss(const char *t, const JsonWrong *w) {
    const size_t column = w->column;
    for (size_t line = w->line; line > 1 && *t;) line -= *t++ == '\n';
    size_t n = strlen(t), at = column > 1 ? column - 1 : 0, from;
    if (at > n) at = n;
    for (from = at > 24 ? at - 24 : 0; from < at && ((unsigned char)t[from] & 0xC0) == 0x80; from++) {}
    fprintf(stderr, "that is no JSON: %s, line %zu column %zu, after `%.*s`\n", w->why, w->line, column, (int)(at - from), t + from);
}
/// What more a call is told: `{"clip": "Walk"}`, or `clip=Walk size=400 times=[0,.5]`. NULL: neither.
static Tree *more(Mem *m, const char *const *p, size_t n) {
    JsonWrong w;
    if (n == 1 && jot_starts(jot_trim(jot_t(p[0])), "{")) {
        Tree *v = service_loose(m, jot_t(p[0]), &w);
        if (!v) amiss(p[0], &w);
        return v && v->kind == JSON_OBJECT ? v : NULL;
    }
    Tree *o = jot_object(m);
    for (size_t i = 0; i < n; i++) {
        const char *cut = strchr(p[i], '=');
        if (!cut || cut == p[i]) { fprintf(stderr, "`%.60s` says no name=value\n", p[i]); return NULL; }
        Text k = {p[i], (size_t)(cut - p[i])}, v = jot_t(cut + 1);
        for (size_t at = 0, l; at < k.n; at += l) { uint32_t c = jot_letter(k, at, &l); if (c != '_' && !((c | 32) >= 'a' && (c | 32) <= 'z') && !(c >= '0' && c <= '9') && (c < 0x80 || c == 0xFFFD || jot_white(c))) return NULL; }
        // A number may begin with its point, as in a recipe.
        double x;
        Tree *t = service_loose(m, v, &w);
        // A list or an object that is none was taken for a word, and what it was asked of said that it wants a list.
        if (!t && (jot_starts(jot_trim(v), "{") || jot_starts(jot_trim(v), "["))) { amiss(cut + 1, &w); return NULL; }
        if (!t) t = number(m, v, &x) ? jot_real(m, x) : jot_words(m, v);
        jot_set_text(m, o, k, t);
    }
    return o;
}
typedef struct { const char **p; size_t n; } Args;
static void drop(Args *a, size_t i) { memmove(a->p + i, a->p + i + 1, (a->n - i - 1) * sizeof *a->p); a->n--; }
static bool flag(Args *a, const char *name) { for (size_t i = 0; i < a->n; i++) if (!strcmp(a->p[i], name)) { drop(a, i); return true; } return false; }
static const char *opt(Args *a, const char *name) {
    for (size_t i = 0; i < a->n; i++) {
        if (strcmp(a->p[i], name)) continue;
        drop(a, i);
        if (i >= a->n) return NULL;
        const char *v = a->p[i];
        drop(a, i);
        return v;
    }
    return NULL;
}
static bool among(const char *w, const char *const *l) { for (; *l; l++) if (!strcmp(w, *l)) return true; return false; }
static Tree *op(Mem *m, const char *name) { Tree *o = jot_object(m); jot_set(m, o, "op", jot_words(m, jot_t(name))); return o; }
static void say(Mem *m, Tree *o, const char *key, const char *v) { jot_set(m, o, key, jot_words(m, jot_t(v))); }
/// `door sums`: the library relay_art.py loads (sums/sums.h), written out where things are kept, and on how many threads it is to work. Its name is of what is in
/// it, so another program's is another file; one that somebody changed is written anew.
static int sums(Mem *m) {
    const char *shelf = serve_shelf(m), *why = !door_sums.n ? "this program was built without them" : !shelf ? "neither XDG_CACHE_HOME nor HOME says where to keep a file" : NULL;
    if (!why) {
        const ShelfKey k = shelf_key(door_sums.p, door_sums.n);
        const char *path = jot_fmt(m, "%s/sums-%02x%02x%02x%02x%02x%02x%02x%02x.so", shelf, k.b[0], k.b[1], k.b[2], k.b[3], k.b[4], k.b[5], k.b[6], k.b[7]);
        Bytes was = {0};
        bool is = false;
        if (service_read_if(m, path, false, &was, &is) || !is || was.n != door_sums.n || memcmp(was.p, door_sums.p, was.n)) why = service_write(m, path, door_sums.p, door_sums.n);
        if (why) why = jot_fmt(m, "%s: %s", path, why);
        else {
            char *full = realpath(path, NULL);
            Tree *o = jot_object(m);
            say(m, o, "path", full ? full : path);
            jot_set(m, o, "threads", jot_whole(m, service_threads_here()));
            printf("%.*s\n", TREE_T(jot_text(m, o, false)));
            free(full);
            return 0;
        }
    }
    fprintf(stderr, "relay-art: %s\n", why);
    return 1;
}
static Tree *said(Mem *m, const char *const *p, size_t n) { Tree *l = jot_list(m); for (size_t i = 0; i < n; i++) jot_push(m, l, jot_words(m, jot_t(p[i]))); return l; }
static void told(void *of, const char *now, uint64_t secs) { (void)of; fprintf(stderr, "relay-art: %llu s: %s\n", (unsigned long long)secs, now); }

static Tree *by_daemon(Mem *m, const Tree *req, const char **why) {
    Tree *a = NULL;
    bool ended = false;
    // A daemon that stopped between the connect and the call (idle, or replaced by a new build) is started again once; one that was ended in the
    // middle of its work would be again.
    for (int i = 0; i < 2 && !a && !ended; i++) {
        Client c;
        if ((*why = client_open(&c, m))) continue;
        a = client_call(&c, m, jot_copy(m, req), told, NULL, why, &ended);
        if (a && jot_yes(jot_get(a, "stopping"))) jot_set(m, a, "ended", jot_bool(m, client_ended(&c)));
        client_close(&c);
    }
    return a;
}
/// Answered with no daemon, by a process of this program's own: whatever ends that, this tells of it.
static Tree *here(Mem *m, const Tree *req, const char *root, const char **why) {
    const char *shelf = serve_shelf(m);
    Guard *g = guard_open(&(GuardSet){.shelf = shelf, .keep = (size_t)64 << 20, .most = 1});
    ClientLocal *l = client_local(m, guard_calls(g), root, req);
    const Text q = jot_text(m, req, false);
    const int line = guard_file(q.p, q.n);
    GuardSaid said;
    Bytes b = {0};
    JsonWrong w;
    Tree *a = NULL;
    if (line < 0) *why = service_os(m, errno);
    else {
        guard_ask(g, m, line, false, -1, &said);
        close(line);
        if (said.fd >= 0) { if ((*why = service_read(m, jot_fmt(m, "/proc/self/fd/%d", said.fd), false, &b))) b.n = 0; close(said.fd); }
        else bytes_put(m, &b, said.text.p, said.text.n);
        if (b.n && !(a = jot_read(m, jot_trim((Text){(const char *)b.p, b.n}), &w))) *why = jot_fmt(m, "%s at line %zu column %zu", w.why, w.line, w.column);
        else if (!b.n && !*why) *why = "nothing was answered";
    }
    client_local_done(l);
    guard_close(g);
    // A call with no daemon has no other time to.
    size_t gone;
    uint64_t freed;
    if (shelf && service_is_work(req)) serve_trim(shelf, serve_cap(shelf), &gone, &freed);
    return a;
}
/// `--help` anywhere, `-h`, or `help <call>`: what that call takes. To stdout and no failure, since it was asked for.
static int helped(Mem *m, const char *cmd) {
    const Text t = cmd ? service_help(m, cmd) : told_usage();
    if (!t.n) { fprintf(stderr, "relay-art has no call `%s`\n", cmd); return usage(); }
    printf("%.*s%s", TREE_T(t), cmd ? "" : "\n");
    return fflush(stdout) ? 1 : 0;
}
static int run(Mem *m, Args a) {
    static const char *const BY_PATH[] = {"rig", "film", "convert", "render", "effect", "match", "trace", "review", "eye", "look", "brief", "snap", "show", "adopt", "ready", "fine", "settle", "taut", "rays", NULL};
    const bool local = flag(&a, "--local"), pretty = flag(&a, "--pretty"), full = flag(&a, "--full"), picture = flag(&a, "--picture"), force = flag(&a, "--force"), pictures = flag(&a, "--pictures");
    bool godot = flag(&a, "--godot"), web = flag(&a, "--web"), any = flag(&a, "--any");
    const char *root = opt(&a, "--root"), *overlay = opt(&a, "--overlay"), *views = opt(&a, "--views"), *size = opt(&a, "--size"), *idle = opt(&a, "--idle-secs"), *acc = opt(&a, "--accept"), *eye[4];
    static const char *const EYE[] = {"turn", "tilt", "zoom", "at"};
    JsonWrong w;
    Tree *accept = acc ? jot_read(m, jot_t(acc), &w) : jot_null(m), *req;
    if (!accept) { fprintf(stderr, "--accept is JSON, such as '[{\"check\": \"poke\", \"of\": \"Robe\", \"why\": \"...\"}]': %s at line %zu column %zu\n", w.why, w.line, w.column); return 2; }
    for (int i = 0; i < 4; i++) eye[i] = opt(&a, jot_fmt(m, "--%s", EYE[i]));
    const bool help = flag(&a, "--help") || flag(&a, "-h"), asks = a.n && !strcmp(a.p[0], "help");
    if (help || asks) return helped(m, a.n > asks ? a.p[asks] : NULL);
    if (!a.n) return usage();
    if (!root) root = ".";
    const char *cmd = a.p[0], **rest = a.p + 1;
    const size_t n = a.n - 1;
    char *top = realpath(root, NULL);
    if (!top) { fprintf(stderr, "--root %s: %s\n", root, service_os(m, errno)); return 2; }
    root = jot_word_of(m, jot_t(top));
    free(top);
    uint64_t u;
    double x;
    if (!strcmp(cmd, "serve")) {
        const char *shelf = serve_shelf(m), *why = serve_start(m, &(ServeSet){.socket = serve_socket(m), .idle = count(idle, &u) ? (double)u : 600., .shelf = shelf, .keep = (size_t)1 << 30});
        fprintf(stderr, "relay-art serve: %s\n", why);
        return 1;
    }
    if (!strcmp(cmd, "mcp")) return mcp_serve(root);
    // All of it in one object, as the tool has it.
    static const char *const WHOLE[] = {"build", "check", "query", "where", "view", "diff", "export", "grain", NULL};
    if (n == 1 && jot_starts(jot_trim(jot_t(rest[0])), "{") && (among(cmd, BY_PATH) || among(cmd, WHOLE))) {
        if (!(req = service_loose(m, jot_t(rest[0]), &w)) || req->kind != JSON_OBJECT) { fprintf(stderr, "what %s is asked is no JSON object: %s at line %zu column %zu\n", cmd, req ? "it is something else" : w.why, req ? 1 : w.line, req ? 1 : w.column); return 2; }
        jot_drop(req, "op");
        say(m, req, "op", cmd);
    }
    else if (!strcmp(cmd, "spec")) { req = op(m, "spec"); const char *all = n ? rest[0] : ""; for (size_t i = 1; i < n; i++) all = jot_fmt(m, "%s %s", all, rest[i]); say(m, req, "topic", all); }
    else if (!strcmp(cmd, "stats")) req = op(m, "stats");
    else if (!strcmp(cmd, "door") && n == 1 && !strcmp(rest[0], "sums")) return sums(m);
    else if (!strcmp(cmd, "door") && n == 1) { req = op(m, cmd); say(m, req, "path", rest[0]); }
    else if (!strcmp(cmd, "door") && !n) {
        // Where relay_art.py finds the daemon, which is started here if it is not at work, and what each ask of it says besides.
        Client c;
        const char *why = client_open(&c, m), *shelf = serve_shelf(m);
        if (why) { fprintf(stderr, "relay-art: %s\n", why); return 1; }
        client_close(&c);
        Tree *o = jot_object(m), *with = jot_object(m), *may = service_write_roots(m);
        if (shelf) say(m, with, "cache", shelf);
        if (may) jot_set(m, with, "write_roots", may);
        say(m, o, "socket", serve_socket(m));
        jot_set(m, o, "with", with);
        printf("%.*s\n", TREE_T(jot_text(m, o, false)));
        return 0;
    }
    else if (!strcmp(cmd, "stop")) {
        req = more(m, rest, n);
        for (size_t i = 0; req && i < req->n; i++) if (!jot_alike(req->p[i].key, jot_t("force"))) req = NULL;
        if (!req) { fputs("stop takes force=true, which ends what is being made for other folders too\n", stderr); return 2; }
        if (force) jot_set(m, req, "force", jot_bool(m, true));
        say(m, req, "op", "shutdown");
    } else if ((!strcmp(cmd, "build") || !strcmp(cmd, "export") || !strcmp(cmd, "where")) && n == 2 && jot_starts(jot_trim(jot_t(rest[1])), "{")) {
        if (!(req = service_loose(m, jot_t(rest[1]), &w)) || req->kind != JSON_OBJECT) { fprintf(stderr, "what is asked of %s is no JSON object\n", rest[0]); return 2; }
        jot_drop(req, "op");
        say(m, req, "op", cmd);
        say(m, req, "recipe", rest[0]);
    } else if (!strcmp(cmd, "build") && n) { req = op(m, cmd); say(m, req, "recipe", rest[0]); jot_set(m, req, "assets", said(m, rest + 1, n - 1)); }
    else if (!strcmp(cmd, "check") && n) { if (!(req = more(m, rest + 1, n - 1))) { fputs("what follows the file is words such as size=[.6,.4,.3] beside=other.glb, or one JSON object\n", stderr); return 2; } jot_set(m, req, "op", jot_words(m, jot_t(cmd))); say(m, req, "path", rest[0]); }
    else if (!strcmp(cmd, "query") && n == 2) {
        Tree *q = service_loose(m, jot_t(rest[1]), &w);
        if (!q) { fprintf(stderr, "the query is JSON, such as '{\"bbox\": \"SM_Knob\"}': %s at line %zu column %zu\n", w.why, w.line, w.column); return 2; }
        req = op(m, cmd);
        say(m, req, "recipe", rest[0]);
        jot_set(m, req, "q", q);
    } else if (!strcmp(cmd, "where") && n == 4) {
        Tree *l = jot_list(m);
        for (size_t i = 1; i < 4; i++) {
            if (!number(m, jot_t(rest[i]), &x)) { fprintf(stderr, "where takes x, y and z in metres, such as 0.2 0 1.1, not `%s`\n", rest[i]); return 2; }
            jot_push(m, l, jot_real(m, x));
        }
        req = op(m, cmd);
        say(m, req, "recipe", rest[0]);
        jot_set(m, req, "point", l);
    } else if (!strcmp(cmd, "view") && n && (n == 1 || strpbrk(rest[1], "={"))) {
        // A file, or what more is asked as the tool has it.
        req = more(m, rest + 1, n - 1);
        if (!req) { fputs("what follows the file is words such as overlay=clay from=below, or one JSON object, such as '{\"near\": [0, 0, 1]}'\n", stderr); return 2; }
        say(m, req, "op", cmd);
        say(m, req, "path", rest[0]);
        if (overlay) say(m, req, "overlay", overlay);
        if (count(size, &u)) jot_set(m, req, "size", jot_whole(m, (int64_t)u));
    } else if (!strcmp(cmd, "view") && n >= 2) {
        // Words behind the asset are said, not left out: overlay=faults.
        req = n > 2 ? more(m, rest + 2, n - 2) : op(m, cmd);
        if (!req) { fputs("what follows the asset is words such as overlay=clay from=below\n", stderr); return 2; }
        say(m, req, "op", cmd);
        say(m, req, "recipe", rest[0]);
        say(m, req, "asset", rest[1]);
        if (overlay) say(m, req, "overlay", overlay);
        if (views) say(m, req, "views", views);
        if (count(size, &u)) jot_set(m, req, "size", jot_whole(m, (int64_t)u));
        for (int i = 0; i < 4; i++) {
            Tree *l = jot_list(m);
            for (const char *p = eye[i]; p;) {
                size_t k = strcspn(p, ",");
                if (number(m, jot_trim((Text){p, k}), &x)) jot_push(m, l, jot_real(m, x));
                p = p[k] ? p + k + 1 : NULL;
            }
            if (l->n) jot_set(m, req, EYE[i], l->n == 1 ? l->p[0].is : l);
        }
    } else if (among(cmd, BY_PATH) && n) {
        // What more a call takes is the tool's own arguments, as one object. A word alone is a picture's own name.
        // Match has no model yet where photographs and points are all there is.
        size_t at = !strcmp(cmd, "convert") || (!strcmp(cmd, "fine") && n > 1 && !strpbrk(rest[1], "={")) ? 2 : !strcmp(cmd, "ready") ? 1 + (n > 1 && !strpbrk(rest[1], "={")) : (!strcmp(cmd, "match") || !strcmp(cmd, "taut")) && (rest[0][0] == '{' || strchr(rest[0], '=')) ? 0 : 1;
        if (!strcmp(cmd, "render") && n > at && rest[at][0] && !strpbrk(rest[at], "={")) rest[at] = jot_fmt(m, "name=%s", rest[at]);
        // And after a recipe the asset or figure in it, as view and build have it.
        else if (at == 1 && n > at && (!strncmp(rest[at], "SM_", 3) || !strncmp(rest[at], "SK_", 3)) && !strpbrk(rest[at], "={")) rest[at] = jot_fmt(m, "asset=%s", rest[at]);
        req = more(m, n > at ? rest + at : rest, n > at ? n - at : 0);
        if (!req) { fputs("what follows is words such as clip=Walk size=400 times=[0,.5], or one JSON object, such as '{\"clip\": \"Walk\"}'\n", stderr); return 2; }
        say(m, req, "op", cmd);
        if (at) say(m, req, !strcmp(cmd, "effect") ? "kind" : "path", rest[0]);
        if (at == 2 && n > 1) say(m, req, "out", rest[1]);
    } else if (!strcmp(cmd, "grain") && n == 1) { req = op(m, cmd); say(m, req, "dir", rest[0]); jot_set(m, req, "pictures", jot_bool(m, pictures)); }
    else if (!strcmp(cmd, "diff") && n == 2) { req = op(m, cmd); say(m, req, "a", rest[0]); say(m, req, "b", rest[1]); jot_set(m, req, "picture", jot_bool(m, picture)); }
    else if (!strcmp(cmd, "export") && n) {
        req = op(m, cmd);
        say(m, req, "recipe", rest[0]);
        if (n > 1 && !strchr(rest[1], '=')) say(m, req, "dir", rest[1]);       // left out: export/<the recipe's name>
        // small=prop and the like may stand among the assets.
        static const char *const LIGHT[] = {"small=", "kb=", "tris=", "side=", "together="};
        const size_t first = n > 1 && !strchr(rest[1], '=') ? 2 : 1;
        size_t kept = first;
        for (size_t i = first; i < n; i++) {
            size_t k = 0;
            while (k < sizeof LIGHT / sizeof *LIGHT && strncmp(rest[i], LIGHT[k], strlen(LIGHT[k]))) k++;
            if (k == sizeof LIGHT / sizeof *LIGHT) {
                const char *eq = strchr(rest[i], '=');
                if (eq && !strncmp(rest[i], "engine=", 7)) {
                    if (!strcmp(eq + 1, "godot")) godot = true; else if (!strcmp(eq + 1, "web")) web = true; else if (!strcmp(eq + 1, "any")) any = true;
                    else if (strcmp(eq + 1, "unreal")) { fprintf(stderr, "engine is unreal, godot, web or any, not `%s`: any other engine reads the .glb of --any\n", eq + 1); return 2; }
                    continue;
                }
                if (eq) { fprintf(stderr, "export has no option `%.*s`; it takes engine=, small=, kb=, tris=, side=, together=, and the names of assets\n", (int)(eq - rest[i]), rest[i]); return 2; }
                rest[kept++] = rest[i];
                continue;
            }
            const char *is = strchr(rest[i], '=') + 1;
            char *end;
            const double x = strtod(is, &end);
            jot_set(m, req, jot_word_of(m, (Text){rest[i], strlen(LIGHT[k]) - 1}), *is && !*end && k ? jot_real(m, x) : jot_words(m, jot_t(is)));
        }
        jot_set(m, req, "assets", said(m, rest + first, kept - first));
        jot_set(m, req, "accept", accept);
        jot_set(m, req, "force", jot_bool(m, force));
        say(m, req, "engine", any ? "any" : web ? "web" : godot ? "godot" : "unreal");
    } else return misused(m, cmd);
    say(m, req, "root", root);
    Tree *roots = service_write_roots(m), *v;
    if (roots) jot_set(m, req, "write_roots", roots);
    const bool stop = jot_is(jot_get(req, "op"), "shutdown");
    if (local && stop) { v = jot_object(m); jot_set(m, v, "ok", jot_bool(m, true)); }
    else if (local) {
        const char *why = NULL;
        v = here(m, req, root, &why);
        if (!v) { fprintf(stderr, "relay-art: %s\n", why); return 1; }
    }
    else if (stop && !client_any(serve_socket(m))) {
        v = jot_object(m);
        jot_set(m, v, "ok", jot_bool(m, true));
        jot_set(m, v, "stopping", jot_bool(m, false));
        jot_set(m, v, "message", jot_say(m, "no daemon is at work at %s", serve_socket(m)));
    } else {
        const char *why = NULL;
        v = by_daemon(m, req, &why);
        if (!v) { fprintf(stderr, "relay-art: %s\n", why); return 1; }
    }
    Text t;
    if (pretty || !jot_word(jot_get(v, "text"), &t)) t = jot_text(m, pretty || full || service_in_full() ? v : service_lean(m, req, v, false, false), pretty);
    fwrite(t.p, 1, t.n, stdout);
    putchar('\n');
    if (fflush(stdout)) return 1;
    // A build in which a model failed its checks answers, and is still no build to go on with.
    return jot_yes(jot_get(v, "ok")) && (!jot_u64(jot_get(v, "failed"), &u) || !u) ? 0 : 1;
}
int serve_words(int argc, char **argv) {
#ifdef M_MMAP_THRESHOLD
    // What is larger than this has a place of its own, which goes back to the machine the moment it is freed (src/mem.rs, `tidy`).
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif
    Mem m;
    LIST(const char *, Given);
    Given g = {0};
    int out = 0;
    mem_open(&m);
    for (int i = 1; i < argc && !out; i++) {
        size_t n = strlen(argv[i]);
        if (utf8_good((const uint8_t *)argv[i], n) != n) { fputs("relay-art: what it is asked is no UTF-8\n", stderr); out = 2; }
        PUSH(&m, g, argv[i]);
    }
    if (!out) out = g.n ? run(&m, (Args){g.p, g.n}) : usage();
    mem_close(&m);
    return out;
}
