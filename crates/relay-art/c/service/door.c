// The call `door`: its files read, the job (door.c), what comes of it written. See door.h.
#include "service/in.h"
#include "call/call.h"
#include "door/door.h"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

#define FOLDER ".relay-art/door"
static Tree *failed(Duty *a, const Door *d, const char *why) {
    Tree *v = service_fail(a->m, "%s", why);
    if (d->fix) { Tree *e = jot_there(v, "error"); if (e) jot_set(a->m, e, "fix", jot_words(a->m, jot_t(d->fix))); }
    a->wrong = v;
    return NULL;
}
/// The answer's arrays: read once, by who asked, and gone. So it is not waited for until they are on the drive, as for a file that is to stay.
static const char *handed(Mem *m, const char *path, const Bytes *b) {
    const int f = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0666);
    if (f < 0) return service_os(m, errno);
    for (size_t at = 0; at < b->n;) {
        const ssize_t k = write(f, b->p + at, b->n - at);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) { const char *why = service_os(m, k < 0 ? errno : ENOSPC); close(f); unlink(path); return why; }
        at += (size_t)k;
    }
    close(f);
    return NULL;
}
static bool written(Duty *a, const char *rel, const void *p, size_t n) {
    const char *to = service_inside(a->m, a->root, jot_t(rel), &a->wrong), *why;
    if (!to) return false;
    if ((why = service_write(a->m, to, p, n))) { a->wrong = service_fail(a->m, "%s: %s", rel, why); return false; }
    return true;
}
Tree *duty_do_door(Duty *a) {
    Mem *m = a->m;
    Door d = {.m = m, .req = a->req, .root = a->root, .tool = a->tool, .threads = a->tool->threads, .say = jot_object(m), .go_on = duty_goes_on, .of = a};
    const char *job = duty_said(a, a->req, "do"), *to = duty_said(a, a->req, "path"), *why, *path;
    if (!job) {
        // The maker's side of it, for his own folder.
        if (!to) return WRONG(a, "door needs path, where relay_art.py is to lie: relay-art door relay_art.py");
        if (!jot_ends(jot_t(to), ".py")) return WRONG(a, "door writes a Python module: %s is to end with .py", to);
        const Text py = door_module();
        // It is told where this program lies, so that it finds it whatever the PATH of who runs it.
        static const char NONE_SAID[] = "PROGRAM = \"\"";
        char exe[4096];
        const ssize_t long_ = readlink("/proc/self/exe", exe, sizeof exe);
        Text me = {exe, long_ > 0 ? (size_t)long_ : 0};
        while (jot_ends(me, " (deleted)")) me.n -= 10;
        const size_t at = jot_find(py, NONE_SAID);
        if (at == SIZE_MAX) give_up("relay_art.py has no place for the program's name");
        Bytes all = {0};
        bytes_put(m, &all, py.p, at + sizeof NONE_SAID - 3);
        const char *said = jot_quoted(m, me);
        bytes_put(m, &all, said, strlen(said));
        // And which calls there are, so that one that is not there is told at once.
        static const char NONE_KNOWN[] = "_CALLS, _MEANT = {}, {}";
        const size_t rest = at + sizeof NONE_SAID - 1, known = jot_find(py, NONE_KNOWN);
        if (known == SIZE_MAX || known < rest) give_up("relay_art.py has no place for the names of the calls");
        const Text names = call_for_python(m);
        bytes_put(m, &all, py.p + rest, known - rest);
        bytes_put(m, &all, names.p, names.n);
        bytes_put(m, &all, py.p + known + sizeof NONE_KNOWN - 1, py.n - known - (sizeof NONE_KNOWN - 1));
        if (!written(a, to, all.p, all.n)) return NULL;
        jot_set(m, d.say, "path", jot_words(m, jot_t(to)));
        return d.say;
    }
    const bool groom = !strcmp(job, "groom"), writes = groom || !strcmp(job, "write");
    const char *const END = groom ? ".abc" : ".glb";
    if (writes && (!to || !jot_ends(jot_t(to), END))) return WRONG(a, "%s needs path, a name that ends with %s", job, END);
    const DoorNames of = door_names(&d, "of");
    LIST(Bytes, Files);
    Files files = {0};
    for (size_t i = 0; i < of.n; i++) {
        Bytes b = {0};
        if (!(path = service_inside(m, a->root, jot_t(of.p[i]), &a->wrong))) return NULL;
        if ((why = service_read(m, path, false, &b))) return WRONG(a, "%s: %s", of.p[i], why);
        PUSH(m, files, b);
    }
    Bytes glb = {0};
    if ((why = door_do(&d, job, &of, files.p, &glb))) return failed(a, &d, why);
    if (writes) {
        if (!written(a, to, glb.p, glb.n)) return NULL;
        jot_set(m, d.say, "path", jot_words(m, jot_t(to)));
        jot_set(m, d.say, "bytes", jot_whole(m, (int64_t)glb.n));
        return d.say;
    }
    const Bytes b = d.glb.n ? d.glb : import_npz_of(m, d.out.p, d.out.n);
    if (!(path = service_inside(m, a->root, jot_t(FOLDER), &a->wrong))) return NULL;
    const char *name = jot_fmt(m, "out%s.%s", service_unlike(m), d.glb.n ? "glb" : "npz");
    if ((why = service_folder(m, path)) || (why = handed(m, jot_fmt(m, "%s/%s", path, name), &b))) return WRONG(a, FOLDER "/%s: %s", name, why);
    jot_set(m, d.say, "out", jot_words(m, jot_t(jot_fmt(m, FOLDER "/%s", name))));
    return d.say;
}
