// The models a recipe reads: src/engine.rs, `files`, with `inside` of src/service.rs, by which nothing outside the worktree is read.
#include "make/in.h"
#include "file/near.h"
#include "fig/ask.h"
#include "model/npz.h"
#include "groom/own.h"
#include "stuff/own.h"
#include "probe/pack.h"
#include <errno.h>
#include <fcntl.h>
#include <strings.h>
#include <unistd.h>

static const char *os(Mem *m, int e) { return make_say(m, "%s (os error %d)", strerror(e), e); }
/// Where `rel` really is, once every link is followed: the nearest part of it that exists decides. NULL with why.
static const char *inside(Mem *m, const char *root, const char *rel, Why *why) {
    char *top = realpath(root, NULL);
    if (!top) { *why = make_say(m, "root %s: %s", root, os(m, errno)); return NULL; }
    const char *base = make_word(m, recipe_words(top)), *real = NULL;
    free(top);
    size_t cap = 0, n;
    const char *joined = rel[0] == '/' ? make_word(m, recipe_words(rel)) : make_say(m, "%s/%s", base, rel);
    char *probe = mem_grow(m, NULL, &cap, strlen(joined) + 1, 1);
    copy(probe, joined, strlen(joined));
    Words tail = {0};
    for (;;) {
        char *found = realpath(probe, NULL);
        if (found) { real = make_word(m, recipe_words(found)); free(found); break; }
        n = strlen(probe);
        while (n > 1 && probe[n - 1] == '/') probe[--n] = 0;
        char *cut = strrchr(probe, '/');
        if (!cut || !cut[1] || !strcmp(cut + 1, "..")) { *why = make_say(m, "%s is not inside the worktree", rel); return NULL; }
        PUSH(m, tail, make_word(m, recipe_words(cut + 1)));
        if (cut == probe) cut[1] = 0; else *cut = 0;
    }
    for (size_t i = tail.n; i-- > 0;) real = make_say(m, "%s/%s", strcmp(real, "/") ? real : "", tail.p[i]);
    n = strlen(base);
    if (strncmp(real, base, n) || (n > 1 && real[n] && real[n] != '/')) {
        *why = make_say(m, "%s is outside the worktree %s: use a folder inside it, or --root a folder that holds both", rel, root);
        return NULL;
    }
    return real;
}
static bool make_is_picture(Text path) {
    static const char *const ENDS[] = {".png", ".jpg", ".jpeg", ".webp"};
    for (size_t i = 0; i < sizeof ENDS / sizeof *ENDS; i++) { const size_t n = strlen(ENDS[i]); if (path.n >= n && !strncasecmp(path.p + path.n - n, ENDS[i], n)) return true; }
    return false;
}
bool make_read(Mem *m, const char *root, const char *path, Bytes *out, const char **why) {
    const char *p = NULL;
    Wrong w;
    *why = NULL;
    if (!root) *why = make_say(m, "%s cannot be read here: this build has no worktree", path);
    else if ((p = inside(m, root, path, why)) && !file_load(m, p, (size_t)1 << 28, out, &w)) {
        const char *more = access(p, F_OK) ? file_near(m, p, path) : "";
        *why = *more ? make_say(m, "%s: no such file%s", path, more) : make_say(m, "%s: %s", path, w.why);
    }
    return !*why;
}
Why make_files(Mem *m, const char *root, const RTextSpans *files, MakeReads *out, RSpan *at) {
    for (size_t i = 0; i < files->n; i++) {
        const char *path = make_word(m, files->p[i].a);
        *at = files->p[i].b;
        if (!root) return make_say(m, "%s cannot be read here: this build has no worktree", path);
        Why why = NULL;
        const char *p = inside(m, root, path, &why);
        if (!p) return why;
        int there = open(p, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
        if (there < 0) {
            const int e = errno;
            const char *more = e == ENOENT || e == ENOTDIR ? file_near(m, p, path) : "";
            return *more ? make_say(m, "%s: no such file%s", path, more) : make_say(m, "%s: %s", path, os(m, e));
        }
        close(there);
        Bytes b = {0};
        Wrong w;
        if (!file_load(m, p, (size_t)1 << 30, &b, &w)) return make_say(m, "%s: %s", path, w.why);
        // A table is no model: it is kept as it is, for the clip that plays it.
        if (files->p[i].a.n >= 4 && !strncasecmp(files->p[i].a.p + files->p[i].a.n - 4, ".csv", 4)) {
            const ShelfKey is = shelf_key(b.p, b.n);
            MakeRead r = {.path = files->p[i].a, .bytes = b, .name = path};
            memcpy(r.key.c, is.b, sizeof r.key.c);
            PUSH(m, *out, r);
            continue;
        }
        // What lies beside it put in, and said plainly, as all else that is read from outside.
        const char *no = probe_whole(m, p, &b);
        if (no) return make_say(m, "%s: %s", path, no);
        const char *stem = strrchr(p, '/') + 1, *dot = strrchr(stem, '.'), *name = make_word(m, (Text){stem, dot && dot != stem ? (size_t)(dot - stem) : strlen(stem)});
        const ShelfKey sum = shelf_key(b.p, b.n);
        // A picture is read where it is painted.
        if (make_is_picture(files->p[i].a)) {
            MakeRead r = {.path = files->p[i].a, .bytes = b, .name = name};
            memcpy(r.key.c, sum.b, sizeof r.key.c);
            PUSH(m, *out, r);
            continue;
        }
        Bytes as = b;
        bool colored = true;
        // Pictures of a maker's own are no model: stuff/own.c reads them.
        if ((b.n > 8 && !memcmp(b.p, "\x89PNG", 4)) || own_is(b.p, b.n) || groom_own_is(b.p, b.n)) {
            MakeRead r = {.path = files->p[i].a, .bytes = b, .name = name};
            memcpy(r.key.c, sum.b, sizeof r.key.c);
            PUSH(m, *out, r);
            continue;
        }
        if (import_is_npz(b.p, b.n) && (why = import_npz(m, b.p, b.n, &colored, &as))) return make_say(m, "%s: %s", path, why);
        if (as.n < 4 || memcmp(as.p, "glTF", 4)) {
            FigNotes of = {0};
            Mesh mesh;
            const char *bad = NULL;
            if (!fig_mesh_in(m, b.p, b.n, name, &mesh, &of, &bad)) return make_say(m, "%s: %s", path, bad);
            MakeRead r = {.path = files->p[i].a, .mesh = mesh, .mats = of.p, .n = of.n, .bytes = b, .name = name};
            memcpy(r.key.c, sum.b, sizeof r.key.c);
            PUSH(m, *out, r);
            continue;
        }
        if (as.n >= 12) {
            uint32_t whole_;
            memcpy(&whole_, as.p + 8, 4);
            if (whole_ > as.n) return make_say(m, "%s: it is cut short: %zu bytes of %u are there", path, as.n, whole_);
        }
        Imported im;
        why = import_glb(m, as.p, as.n, (Named){stem, dot && dot != stem ? (size_t)(dot - stem) : strlen(stem)}, &im);
        if (why) {
            // A file of clips alone, "without skin": bones and what they do, nothing of it for a solid but all a figure asks of it.
            if (!fig_clips_alone(as.p, as.n)) return make_say(m, "%s: %s", path, why);
            MakeRead r = {.path = files->p[i].a, .bytes = b, .name = name};
            memcpy(r.key.c, sum.b, sizeof r.key.c);
            PUSH(m, *out, r);
            continue;
        }
        MakeRead r = {.path = files->p[i].a, .mesh = im.mesh, .n = im.mats.n, .bytes = b, .name = name, .plain = !colored};
        memcpy(r.key.c, sum.b, sizeof r.key.c);
        Words mats = {0};
        for (size_t k = 0; k < im.mats.n; k++) PUSH(m, mats, make_word(m, (Text){im.mats.p[k].p, im.mats.p[k].n}));
        r.mats = mats.p;
        PUSH(m, *out, r);
    }
    return NULL;
}
