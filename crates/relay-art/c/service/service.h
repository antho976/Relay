// The calls the daemon answers: one JSON object in, one out. src/service.rs with accept.rs, asked.rs, jobs.rs, now.rs, threads.rs, show.rs.
// Every request names a worktree `root`; every path in it is resolved inside that root, and one that leads out is refused. Nothing is written
// outside the root and the cache.
//
//   Service *s = service_open(&(ServiceSet){.shelf = dir});
//   Tree *answer = service_handle(s, &mem, request, -1);
//   service_close(s);
//
// Any number of calls at once, each from a thread of its own.
#pragma once
#include "check/check.h"
#include "query/query.h"

typedef struct {
    unsigned threads;                       // 0: what the machine, its cgroup and RELAY_ART_THREADS let a call have
    const char *shelf;                      // where what took long is kept; NULL for nowhere
    size_t keep;                            // how many bytes of finished assets stay in memory between calls; 0: 256 MB
    size_t (*left)(void);                   // how many bytes may still be taken (make_left); NULL: what the machine and its cgroups say
    // For what answers in a process of its own (guard.h), each 0 for none:
    void (*told)(void *of, uint64_t id, const char *what);     // what it begins to make; `what` NULL: that is over
    size_t (*down)(void *of, size_t bytes, bool all);          // lets go of so much that others keep, as kept_down does; what went
    const char *(*rest)(void *of);                             // others let go of the graphics card; how it was left
    void *of;
    unsigned most;                          // so many calls at work at once
    int locks, note;                        // a file whose first bytes are locked where only one process may write; one that gets the recipe at work
} ServiceSet;
typedef struct Service Service;
Service *service_open(const ServiceSet *set);
void service_close(Service *s);             // no call is at work any more
/// `line`: the connection it came over, whose end ends it; -1 for none. The answer is of `m`, and so may be the request.
Tree *service_handle(Service *s, Mem *m, const Tree *req, int line);
/// lean.c: an answer as an agent gets it, the same facts in fewer words. `seen`: its picture goes along; `mcp`: whether it went well is told beside it.
Tree *service_lean(Mem *m, const Tree *req, const Tree *answer, bool seen, bool mcp);
bool service_in_full(void);                 // RELAY_ART_FULL=1: not so, for programs that read answers
Tree *service_fail(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));

// ---- jobs.c: the calls that are being answered, and what is being made
typedef struct ServiceJob ServiceJob;
struct ServiceJob {
    const char *of, *file, *root;           // `build a.star`; the recipe it is of; the folder it was asked from
    double begun, gone;                     // gone: since when nobody waits for it; 0: somebody does
    const char *why;                        // why it is to end though somebody waits
    int line;
    bool in;                                // it has its turn (service_room)
    size_t need, had;                       // what it took at its most when it was asked before, 0 where nobody knows; what its process held when it began
    long pid;                               // that process; 0: none yet, or this one
    Text id;                                // what it was asked under, as it stood there; none where its text is NULL or empty
    Mem *m;
    ServiceJob *before, *after;
};
void service_begin(Service *s, ServiceJob *j, Mem *m, const Tree *req, int line);
void service_begin_of(Service *s, ServiceJob *j, Mem *m, const char *of, const char *file, const char *root, int line);        // the same, already read
const char *service_call_of(Mem *m, const Tree *req);                   // `build a.star`
void service_end(Service *s, ServiceJob *j);
/// Whether anybody waits for what `j` is at: to be asked wherever much is done bit by bit. NULL: it is no call of anyone's.
bool service_goes_on(Service *s, const ServiceJob *j);
void service_known_as(Service *s, ServiceJob *j, Text id);
void service_at_work(Service *s, ServiceJob *j, long pid);              // which process has it, from now on
/// Waits until there is memory for one more whole call beside those at work. False: nobody waits for it any more.
bool service_room(Service *s, ServiceJob *j);
bool service_is_work(const Tree *req);      // and not only a question to the daemon
/// `what` is being made for the recipe `file`, until service_done.
uint64_t service_doing(Service *s, const ServiceJob *j, const char *file, const char *what);
void service_done(Service *s, uint64_t id);
const char *service_now(Service *s, Mem *m, const char *file);          // of all when NULL; NULL: nothing is
Tree *service_calls(Service *s, Mem *m);                                // all that are being answered, the oldest first
Tree *service_others(Service *s, Mem *m, const char *root);             // those for other folders
Tree *service_end_of(Service *s, Mem *m, const char *root, const char *why);
void service_gone(Service *s, ServiceJob *j);                           // whoever waited for it went away
void service_nobody(Service *s, bool is);   // nobody waits for anything this answers; or somebody does again
const char *service_why(Service *s, Mem *m, const ServiceJob *j);       // why a call was ended, NULL when nobody waited for it
const char *service_at(Service *s, Mem *m, const ServiceJob *j);        // what a call is making: the two begun last; NULL
/// Why the program ends, the first heard; and that it does: every call ends where it next asks.
#define SERVICE_WANT "for want of memory"            // how such a reason begins: who asked may ask again where there is room (door/relay_art.py, `_asked`)
void service_because(Service *s, const char *why);
void service_fell(Service *s, size_t bytes);
size_t service_largest(Service *s);
/// The first thing of that end: no call goes on, the graphics card gets no more work, what it is at is waited for and it is let go of. How it was
/// left. Whoever comes second waits for the first.
const char *service_rest(Service *s);
void service_over(Service *s, void (*tell)(void *of, int line, Text id, const Tree *answer), void *of);
void service_leave_soon(Service *s);
bool service_leaving(Service *s);
void service_stale(Service *s, bool is);    // the program was replaced on the disk
bool service_is_stale(Service *s);
/// What a call that was ended is answered. `why` NULL: nobody waited for it any more.
Tree *service_ended(Mem *m, const char *why);
const char *service_file_of(const Tree *req);                           // which recipe a request is of; NULL
unsigned service_threads(Service *s);       // how many a call may have now
unsigned service_threads_here(void);         // of a program by itself: RELAY_ART_THREADS, the quota it runs under, or the machine's
/// Between two calls: gives back what is held for the next one, where that is more than HELD_MOST, or a quarter of it when the machine is short of room; `all`: whatever it is, for nobody has asked for long.
void service_light(Service *s, bool all);
void service_looks_down(Service *s);             // and the models that were looked at (c/onlook), after a longer while
#define HELD_MOST ((uint64_t)2 << 30)
uint64_t service_resident(void);            // what this program has in the machine's memory and what those it started have, in bytes
uint64_t service_resident_of(long pid);     // one process alone
/// One at a time in this process and in those beside it, for what is read, changed and written again.
enum { SERVICE_RECORDS, SERVICE_SHOWS, SERVICE_LOCKS };
void service_lock(Service *s, int which);
void service_unlock(Service *s, int which);
double service_clock(void);                 // seconds, from some time on

// ---- paths.c
/// `rel` inside `root`, whatever leads out of it refused (`..`, a link). NULL, and `*wrong` is the answer.
const char *service_inside(Mem *m, const char *root, Text rel, Tree **wrong);
/// The folders a Relay session may write in, RELAY_ART_WRITE_ROOTS, for each request to carry; NULL for none said.
Tree *service_write_roots(Mem *m);
/// A whole file. Why not, or NULL; `text`: it has to be one.
const char *service_read(Mem *m, const char *path, bool text, Bytes *out);
/// The same of a file that need not be there: then `*is` is false, and that is no fault. One that is there and cannot be read is.
const char *service_read_if(Mem *m, const char *path, bool text, Bytes *out, bool *is);
const char *service_folder(Mem *m, const char *path);                   // it and all it lies in; why not, or NULL
/// Written whole, then moved into place, its folder made first. Why not, or NULL.
const char *service_write(Mem *m, const char *path, const void *p, size_t n);
const char *service_unlike(Mem *m);         // no two are alike, of whatever program
/// Files that were being written when their program ended, by the names they get here and in file/save.c, are taken away: those of `pid`, or with 0
/// of every program that is no more; `deep` folders down.
size_t service_swept(Mem *m, const char *dir, int deep, long pid);
Text service_base64(Mem *m, const uint8_t *p, size_t n);
/// `why`, and where that is that there is no such file, the one that was meant (file/near.h): `path` where it was looked for, `rel` as it was asked.
const char *service_near(Mem *m, const char *path, const char *rel, const char *why);
const char *service_os(Mem *m, int e);      // `No such file or directory (os error 2)`
const char *service_nearest(Mem *m, Text name, const char *const *names, size_t n);
