// One resident relay-art per user: src/daemon.rs. A socket only its owner may open, one JSON object a line in and one out, each connection on a
// thread of its own, what was made kept for every call. Started by the first call that finds none; gone after ten idle minutes. Each call is
// answered in a process of its own (guard.h), so that what stops one costs that call alone.
#pragma once
#include "service/guard.h"
#include "service/service.h"

typedef struct {
    const char *socket;
    double idle;                            // so many seconds without a call end it
    const char *shelf;                      // where what took long is kept; NULL for nowhere
    const char *const *program;             // as GuardSet has it
    size_t keep;
    size_t (*left)(void);                   // as ServiceSet has it
} ServeSet;
/// `$RELAY_ART_SOCKET`, else one in `$XDG_RUNTIME_DIR`, else in the temporary folder; another for each folder things are kept in.
const char *serve_socket(Mem *m);
/// `$XDG_CACHE_HOME/relay-art` or `~/.cache/relay-art`; NULL when neither is said.
const char *serve_shelf(Mem *m);
/// Serves until idle, or until it is told to end, and then ends the program. It comes back only with why it does not serve.
const char *serve_start(Mem *m, const ServeSet *set);
/// Keeps a folder within `cap` bytes, those not used for longest gone first; the finished .glb files of long ago at its top go always.
void serve_trim(const char *dir, uint64_t cap, size_t *gone, uint64_t *freed);
uint64_t serve_cap(const char *dir);        // how much that folder may hold, in bytes: RELAY_ART_DISK_MB, or by what its disk has left

// ---- client.c: whoever asks it
typedef struct { Mem *m; int fd; uint64_t next; Bytes in; } Client;
/// NULL, or why there is none. Where nothing answers, this program is started as the daemon.
const char *client_open(Client *c, Mem *m);
void client_close(Client *c);
bool client_any(const char *socket);        // whether one answers there; none is started
bool client_started(pid_t pid);              // whether that is a daemon this program started, and goes on
/// `each` is told what is being made, first after four seconds. NULL: `*why`, and `*ended` when the daemon was ended in the middle of it.
typedef void ClientTold(void *of, const char *now, uint64_t secs);
Tree *client_call(Client *c, Mem *m, Tree *req, ClientTold *each, void *of, const char **why, bool *ended);
bool client_ended(Client *c);               // waits until the daemon is gone; whether it is

/// The same for a call answered in this very program: what it is at stands in a file, so that the next one can say how it ended.
typedef struct ClientLocal ClientLocal;
ClientLocal *client_local(Mem *m, Service *s, const char *root, const Tree *req);       // NULL: there is nothing to say of it
void client_local_done(ClientLocal *l);
/// How a call that never answered is told of.
const char *client_epitaph(Mem *m, const Tree *v);

int mcp_serve(const char *root);            // mcp.c: until its input ends; what the program ends with
/// Its process's side (guard_in.c): a line read, with what it is called and its id, "" for none; and answered, NULL for nothing. NULL: it is no JSON.
typedef struct McpLine McpLine;
const Tree *mcp_read(Mem *m, Text line, Text *of, Text *id);
const Tree *mcp_answer(Mem *all, McpLine **held, Mem *m, const Tree *msg, const char *root);
Text mcp_failed(Mem *m, const Tree *answer, const char *of, Text id);                   // a line that says why there is none
Tree *mcp_request(Mem *m, Text name, const Tree *args, const char *root);               // NULL: no such tool
int serve_words(int argc, char **argv);      // words.c: the command line of relay-art
