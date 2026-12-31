// Every ask in a process of its own: whatever stops the work, a place outside a list, memory that ran out, a fault nobody foresaw, costs that ask
// and nothing of anybody else's. New here: the Rust answers all in one process (c/PLAN.md, "When there is no Rust to hold it against", 4).
//
// The one that waits (guard.c) holds the sockets and the list of calls. It looks at nothing it is sent: a line goes into a file in memory, and a
// process reads it there, says what it is, and answers it into another; that is passed on only when it is whole. A process has one ask at a time, so
// when it ends it is known whose doing it was, and nobody else had anything in it. It stays for the next one with all it has kept (guard_in.c).
//
//   Guard *g = guard_open(&(GuardSet){.shelf = dir, .most = 8});
//   GuardLines in = {.fd = 0}; int line; bool whole;
//   while (guard_line(&in, &line, &whole) > 0) { GuardSaid said; guard_ask(g, &m, line, whole, -1, &said); ..; close(line); }
//   guard_close(g);
#pragma once
#include "service/service.h"

typedef struct Guard Guard;
typedef struct {
    const char *const *program;             // what is started, its name first; NULL: this program, or with RELAY_ART_CHECKED the one beside it with -checked behind its name, built with the checkers
    const char *shelf;                      // where what took long is kept, and what is known of one that stopped; NULL for nowhere
    size_t keep;                            // how many bytes of finished assets a process keeps
    unsigned most;                          // how many asks are at work at once
    const char *mcp;                        // the folder of an MCP server: the lines are its, and what they are answered is printed by the asker; else NULL
    size_t (*left)(void);                   // as ServiceSet has it
    double idle;                            // so many seconds unused and `guard_tend` ends a process; 0: a minute
} GuardSet;
Guard *guard_open(const GuardSet *set);
void guard_close(Guard *g);                 // ends every process and waits until each is gone; no ask is being answered any more
void guard_end(Guard *g);                   // the same while some are: before the program itself ends
void guard_tend(Guard *g);                  // lets go of processes nobody used for a while: to be called now and then
Service *guard_calls(Guard *g);             // the calls that are being answered (jobs.c)

/// The answer: `fd` is a file in memory with a line in it, to be closed; or `text` is one, when `fd` is -1. Neither: `close` the line, or say nothing.
/// `stop`: the daemon is to end, which is for whoever holds the guard.
typedef struct { int fd; Text text; bool close, stop, force; const char *root; Text id; } GuardSaid;
/// `line`: a file in memory that holds the ask; `whole`: it had an end. `client`: who is gone when it is closed; -1 for nobody.
void guard_ask(Guard *g, Mem *m, int line, bool whole, int client, GuardSaid *out);
/// All of an answer to a socket, or to `out` with write. Whether all of it went.
bool guard_say(int out, const GuardSaid *s);
/// An answer as a line, with the id that was asked under behind it.
Text guard_text(Mem *m, const Tree *a, Text id);

/// Lines of a socket or a pipe, each into a file in memory. 1: there is one; 0: there are no more; -1: it was longer than one may be.
typedef struct { int fd; size_t at, n; uint8_t b[1 << 16]; } GuardLines;
#define GUARD_LONGEST ((size_t)256 << 20)
int guard_line(GuardLines *l, int *line, bool *whole);
int guard_file(const void *p, size_t n);    // a file in memory with this in it; -1

/// The program's side: what `main` does when its first word is `asks`, with the words after it.
int guard_work(int argc, char **argv);

/// Only in a program built to try all this (service/trial.h): stops it at a place, as a mistake would. Not there: NULL.
void guard_trial(const char *where, Tree *req) __attribute__((weak, visibility("hidden")));

// ---- between the two (guard.c, guard_in.c): a message over a socket that keeps them apart, some with a file
enum { GUARD_READ = 1, GUARD_WORK, GUARD_LEAVE,                 // to it: what is this; answer it; nobody waits any more
       GUARD_HAS, GUARD_IS, GUARD_DOING, GUARD_DONE, GUARD_ANSWER, GUARD_CARD };     // from it: it has the ask; what it is; what it makes; the answer; it has the graphics card
enum { GUARD_ENDED = 1, GUARD_HELD };         // of an answer: that it was ended; that it has the graphics card
enum { GUARD_NOTHING, GUARD_CLOSE, GUARD_PING, GUARD_STATS, GUARD_NOW, GUARD_STOP, GUARD_FORCE, GUARD_CALL };        // what an ask is
enum { GUARD_OF, GUARD_FILE, GUARD_ROOT, GUARD_ID, GUARD_TEXTS, GUARD_LONG = 4000, GUARD_ID_LONG = 65536, GUARD_ROOM = 90000 };
typedef struct { uint32_t kind, what; uint64_t n[4]; uint32_t len[GUARD_TEXTS]; } GuardHead;
bool guard_send(int to, const GuardHead *h, const Text t[GUARD_TEXTS], int file);
/// Its texts are of `m`. 1: there is one; 0: the other side is gone; -1: it is none that can be.
int guard_hear(int from, Mem *m, GuardHead *h, Text t[GUARD_TEXTS], int *file);
