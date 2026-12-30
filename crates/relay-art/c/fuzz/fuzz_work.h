// A folder of a target's own with a recipe and what an agent has beside it, and the calls the daemon answers (service/service.h) over it: for
// what the calls are told and for the files they find. One folder and one service for all the runs of a target, as a daemon has them.
#pragma once
#include "fuzz/fuzz_bodies.h"
#include "fuzz/fuzz.h"
#include "service/service.h"
#include "tree/tree.h"
#include "file/bytes.h"
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static char work_dir[] = "/tmp/art-fuzz-XXXXXX";
static const char *work_root;
static Mem work_mem;
static void work_gone(const char *dir) {
    DIR *d = opendir(dir);
    char at[4096];
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", dir, e->d_name) >= (int)sizeof at || lstat(at, &s)) continue;
        if (S_ISDIR(s.st_mode)) work_gone(at); else unlink(at);
    }
    closedir(d);
    rmdir(dir);
}
static void work_end(void) { work_gone(work_dir); }
static void work_put(const char *rel, const void *p, size_t n) {
    Mem m;
    mem_open(&m);
    const char *why = service_write(&m, jot_fmt(&m, "%s/%s", work_root, rel), p, n);
    if (why) give_up(why);
    mem_close(&m);
}
static Service *work(void) {
    static Service *s;
    static const char RECIPE[] = "a = Asset(\"SM_Crate\")\na.box((.6, .4, .04), (0, 0, .02), \"Oak\")\na.done()\nb = Asset(\"SM_Pole\")\nb.lathe([(0, 0), (.02, 0), (.02, .3), (0, .3)], \"Steel\")\nb.done()\nput(\"SM_Crate\", (1, 0, 0))\nput(\"SM_Pole\", (1, 0, .04), 30)\n";
    if (s) return s;
    Bytes b = {0};
    Wrong w;
    setenv("RELAY_ART_GPU", "0", 1);
    if (!mkdtemp(work_dir)) give_up("no folder");
    mem_open(&work_mem);
    work_root = jot_fmt(&work_mem, "%s/work", work_dir);
    if (mkdir(work_root, 0777)) give_up("no folder");
    // The one who made it lets it go, not a program it starts.
    atexit(work_end);
    work_put("crate.star", RECIPE, sizeof RECIPE - 1);
    // Clay through a photograph's camera, which it finds in art.photos.json if that is there.
    static const char SEEN[] = "a = Asset(\"SM_Seen\")\nc = solid.clay(seen=\"photo:ref\", fine=.02)\na.add(c.ball((16, 20, \"mid\"), 6).limb([(16, 28, 4), (\"top\", 2)]).ball((14, 16, \"top\"), 3, both=True), \"Clay\")\na.done()\n";
    work_put("photo.star", SEEN, sizeof SEEN - 1);
    // And in the pixels of one itself, looked at on it (view photo=).
    static const char EGG[] = "c = solid.clay(seen=\"right\", unit=.01, at=(16, 26)).ball((16, 16), 8).ball((22, 16), 3, mark=\"nose\")\na = Asset(\"SM_Egg\")\na.add(c, \"Clay\")\na.done()\n";
    work_put("egg.star", EGG, sizeof EGG - 1);
    // A form as that photograph has it; only a place of it is asked for, its skin takes long.
    static const char FITS[] = "a = Asset(\"SM_Fits\")\nf = solid.form(\"hound\", seen=\"photo:ref\", pose=\"stand\")\na.add(solid.box((.1, .1, .1), at=f.place(\"nose\")), \"Clay\")\na.done()\n";
    work_put("fits.star", FITS, sizeof FITS - 1);
    // A body of sticks with a walk of its own, for films, rigs and exports of what moves.
    const char *stick = jot_fmt(&work_mem, "%sf.texture({\"Skin\": tex.like(\"leather\")}, size=64)\nc = f.clip(\"Walk\", 1, loop=True, fps=8)\nc.key(0, \"thigh_l\", (20, 0, 0))\nc.key(.5, \"thigh_l\", (-20, 0, 0))\nc.key(1, \"thigh_l\", (20, 0, 0))\nf.done()\n", BODIES[0]);
    work_put("stick.star", stick, strlen(stick));
    if (!file_load(&work_mem, "../tests/whole/crate.glb", 1 << 24, &b, &w)) give_up(w.why);
    work_put("crate.glb", b.p, b.n);
    if (!file_load(&work_mem, "../tests/c_fig/body.fbx", 1 << 24, &b, &w)) give_up(w.why);
    work_put("body.fbx", b.p, b.n);
    s = service_open(&(ServiceSet){.threads = 2, .shelf = jot_fmt(&work_mem, "%s/shelf", work_dir), .keep = 1 << 24});
    const char *ref = jot_fmt(&work_mem, "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":32,\"samples\":1,\"out\":\"ref.png\",\"root\":\"%s\"}", work_root);
    JsonWrong bad;
    if (!jot_yes(jot_get(service_handle(s, &work_mem, jot_read(&work_mem, (Text){ref, strlen(ref)}, &bad), -1), "ok"))) give_up("no picture to begin with");
    return s;
}
/// What goes to who asked must be JSON for them too.
static void work_told(Mem *m, const Tree *a) {
    JsonWrong w;
    Text t = jot_text(m, a, false);
    fuzz_look(t.p, t.n);
    // To see what a seed comes to: FUZZ_SAY=1 fuzz/run.sh's program and the file.
    if (getenv("FUZZ_SAY")) printf("%.*s\n", t.n < 400 ? (int)t.n : 400, t.p);
    if (!jot_read(m, t, &w)) give_up("an answer that is no JSON");
}
/// An answer, whatever it is; `ask` is of `m`.
__attribute__((unused)) static void work_ask(Mem *m, const Tree *ask) {
    const Tree *a = service_handle(work(), m, ask, -1);
    if (a->kind != JSON_OBJECT || !(jot_yes(jot_get(a, "ok")) || jot_get(jot_get(a, "error"), "message")->kind == JSON_TEXT || jot_get(a, "findings")->n)) give_up("no answer");
    work_told(m, a);
    work_told(m, service_lean(m, ask, a, false, false));
}
