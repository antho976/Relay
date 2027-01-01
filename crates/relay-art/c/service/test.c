// The calls, the daemon and what speaks to it, by themselves, for the tools that find memory errors and threads that clash (check.sh). Every
// folder and every socket is made with mkdtemp; no other daemon is spoken to.
//   test calls <n>       the calls as they are meant, then n of them spoilt: an answer each, and nothing written outside the folder
//   test typed 1         what is written amiss after the program's name is told in the line it is about
//   test side <n>        n calls at once in one process
//   test daemon <n>      a daemon, n spoilt lines over several connections, then it is told to end
//   test falls <n>       a daemon whose processes are stopped on purpose, in n ways and places, each with five others waiting: they are told, the others are
//                        answered, no file is half there, and nothing is left over; `ends` the same, and the daemon itself is ended in the middle
//   test sweep <n>       of n files the halves of programs that are no more go, and no other
//   test trim <n>        a folder of n files kept within a size
//   test turns <n>       n calls at once with little memory go one by one, with much side by side
//   test clay <n>        clay left too few triangles is told so, with a number that does; left enough, it is not
//   test glass 1         glass painted clear and not, a part's own hard edges, a drink too dark, parts summed
//   test eyes 1          an eye of a recipe in its file: its triangles, two stuffs, how deep its iris lies; and that file as arrays
//   test torn <n>        where one sees into a thing is the first place of its faults view
//   test own <n>         the surface under each pixel written out by n threads, a paint made on it taken in, seen when it is changed, refused on another shape
//   test photo 1         a clay without pictures looked at on its photograph, whole and close up
//   test states 1        a thing in its states: what may stay on the whole one may stay on them; the manifest and a scene for Godot name them
//   test twins 1         two things of a recipe whose files would have one name are refused by it, and nothing is written
//   test mixed <folder> <k>  every fourth from the k-th on of recipes of features that met each other nowhere before and broke something (pairs/things.py): each is exported for both engines
//                        by its own checks, twice; one that begins with `# refused: ` is refused in those words
//   test spoilt 1        files and asks that ended the whole daemon once: an answer each
//   test covers <n>     a draft with a small tile painted, from the shelf and without one
//   test marks <n>       marks on a wall handed to both engines three times, painted on n threads, from the disk and on one: the same files, soft-edged each time
//   test adopts 1        a model no recipe made taken in, its recipe worked on, its origin kept; and a generator that makes, fails and never ends
//   test alone <n>       who waits for a folder another has ends when it is told to; n calls at once that want one model of a picture have it made once; what is
//                        there and cannot be opened is not taken for none; a file's stuffs are counted as its model has them
//   test starts <n>      n daemons started at once, again and again: one serves, and the end of one takes nobody else's socket away
//   test settled <n>     a maker's cloth, a line and rays: written where it was told to, quiet when all is well, else what is wrong and where; refused, nothing is written
//   test follows <n>    a daemon whose program was replaced, or that is to stop once others are served, takes nobody new while it is asked on and on
//   test outlives 1      an agent whose MCP server had to start the daemon is killed: what another waits for goes on
//   test again 1         what takes seconds and is asked again is taken from the shelf by another process, and asked anew when what it is of was changed
//   test rests 1         what is held for the next call is given back, and the next has the same from the shelf
//   test kits <n>        a set of pieces: whether they meet is told, one's own that does not by name; an export's manifest has the grid and the sockets, beside another's
//   test lean 1          answers as an agent reads them: every fact there in fewer words
//   test elsewhere <n>   what goes to other people's programs is whole in itself and says no null; an .obj, a .ply and a .stl of theirs are read, a .dae is refused in words
//   test byhand <n>      a file somebody's own code wrote: words as a shell and Python carry them, help for a call, sheets, a camera that looks past
//   test asks ..         what the daemon starts for each
// run: meant 2
// run: typed 1
// run: honest 2
// run: calls 350
// run: more 350
// run: side 12
// run: daemon 300
// run: trim 60
// run: turns 5
// run: falls 22
// run: ends 6
// run: sweep 60
// run: left 1
// run: tally 60
// run: hunted 400
// run: spoilt 1
// run: states 1
// run: twins 1
// run: mixed ../tests/mixed 0
// run: mixed ../tests/mixed 1
// run: mixed ../tests/mixed 2
// run: mixed ../tests/mixed 3
// run: tiles 4
// run: covers 2
// run: marks 3
// run: small 2
// run: elsewhere 2
// run: one 2
// run: settled 2
// run: byhand 2
// run: adopts 1
// run: clay 2
// run: torn 2
// run: glass 1
// run: onto 2
// run: eyes 1
// run: both 2
// run: own 2
// run: own 5
// run: photo 1
// run: kits 3
// run: lean 1
// run: alone 4
// run: starts 16
// run: follows 2
// run: outlives 1
// run: again 1
// run: rests 1
// run: idles 1
// run: putin 1
// run: shared 300
// run: listed 3000
// threads: side 8
// threads: tally 60
// threads: falls 8
// threads: daemon 25
// threads: turns 5
// threads: tiles 4
// threads: marks 3
// threads: alone 4
// threads: follows 2
#define _GNU_SOURCE
#include "service/daemon.h"
#include "service/in.h"
#include "service/trial.h"
#include "paint/shelf.h"
#include "view/folder.h"
#include "file/png.h"
#include "model/npz.h"
#include <poll.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static const char CRATE_[] = "a = Asset(\"SM_Crate\")\na.box((.6, .4, .04), (0, 0, .02), \"Oak\")\na.done()\nb = Asset(\"SM_Pole\")\nb.lathe([(0, 0), (.02, 0), (.02, .3), (0, .3)], \"Steel\")\nb.texture({\"Steel\": tex.like(\"steel\")}, size=64)\nb.done(lods=[.5])\nput(\"SM_Crate\", (1, 0, 0))\nput(\"SM_Pole\", (1, 0, .04), 30)\n";
static const char *fmt3(Mem *m, const char *a, const char *b) { return jot_fmt(m, "%s/%s", a, b); }
static void put(const char *path, const void *p, size_t n) { Wrong w; if (!file_save(path, p, n, &w)) SAY("%s\n", w.why); }
/// The name of one for mkdtemp: where TMPDIR says, so that whoever runs this can clear up after a run that was ended. A socket lies in it, whose whole name has
/// 107 bytes at the most, so under a TMPDIR of a long name it is in /tmp after all.
enum { ROOM = 96 };
static void room_in(char to[ROOM], const char *name) {
    const char *in = getenv("TMPDIR");
    if (!in || in[0] != '/' || strlen(in) > 60) in = "/tmp";
    snprintf(to, ROOM, "%s/%s", in, name);
}
/// A folder of this program's own with what the calls are about in it.
static const char *work_in(Mem *m, char dir[]) {
    if (!mkdtemp(dir)) SAY("no folder\n");
    const char *root = fmt3(m, dir, "work");
    Bytes b = {0};
    Wrong w;
    if (mkdir(root, 0777) || mkdir(fmt3(m, dir, "else"), 0777)) SAY("no folder\n");
    put(fmt3(m, root, "crate.star"), CRATE_, sizeof CRATE_ - 1);
    put(fmt3(m, root, "bad.star"), "a = Asset(\n", 11);
    static const char EGG_[] = "c = solid.clay(seen=\"right\", unit=.01, at=(16, 26)).ball((16, 16), 8).ball((22, 16), 3, mark=\"nose\")\na = Asset(\"SM_Egg\")\na.add(c, \"Clay\")\na.done()\n";
    put(fmt3(m, root, "egg.star"), EGG_, sizeof EGG_ - 1);
    static const char MORE_[] = "b = Asset(\"SM_Pole\")\nb.lathe([(0, 0), (.03, 0), (.03, .3), (0, .3)], \"Steel\")\nb.done()\n";
    put(fmt3(m, root, "more.star"), MORE_, sizeof MORE_ - 1);
    if (!file_load(m, "../tests/whole/crate.glb", 1 << 24, &b, &w)) SAY("%s\n", w.why);
    put(fmt3(m, root, "crate.glb"), b.p, b.n);
    if (!file_load(m, "../tests/c_fig/body.fbx", 1 << 24, &b, &w)) SAY("%s\n", w.why);
    put(fmt3(m, root, "body.fbx"), b.p, b.n);
    if (symlink("../else", fmt3(m, root, "link"))) SAY("no link\n");
    return root;
}
/// How many files are in it; `gone`: none any more, and only ever one of mkdtemp's.
static size_t walk(const char *dir, bool gone) {
    size_t n = 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    Mem m;
    mem_open(&m);
    for (struct dirent *e; (e = readdir(d));) {
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *p = fmt3(&m, dir, e->d_name);
        if (lstat(p, &s)) continue;
        if (S_ISDIR(s.st_mode)) n += walk(p, gone); else { n++; if (gone) unlink(p); }
    }
    closedir(d);
    if (gone) rmdir(dir);
    mem_close(&m);
    return n;
}
static const char *const ASKED[] = {
    // What moves, of a file.
    "{\"op\":\"rig\",\"path\":\"body.fbx\",\"clip\":\"Walk\",\"bones\":[\"Hips\",\"Leg\"],\"timing\":true,\"contacts\":[{\"a\":\"Hips\",\"b\":\"Leg\",\"within\":1}],\"root\":\"@\"}",
    "{\"op\":\"rig\",\"path\":\"body.fbx\",\"out\":\"boned.glb\",\"bones\":{\"body\":3},\"hard\":[\"Skin\"],\"drop\":[\"leg\"],\"root\":\"@\"}",
    "{\"op\":\"rig\",\"path\":\"body.fbx\",\"out\":\"boned.glb\",\"joints\":[[\"hip\",null,[-3.5,0.3,2.3]],[\"leg\",\"hip\",[-5,-1,1.2]]],\"bend\":40,\"root\":\"@\"}",
    "{\"op\":\"film\",\"path\":\"body.fbx\",\"clip\":\"Walk\",\"frames\":2,\"size\":64,\"onion\":true,\"trails\":[\"Leg\"],\"near\":[\"Hips\",1],\"root\":\"@\"}",
    "{\"op\":\"convert\",\"path\":\"body.fbx\",\"out\":\"body.glb\",\"turn\":90,\"clips\":[\"Walk\"],\"root\":\"@\"}",
    "{\"op\":\"build\",\"recipe\":\"crate.star\",\"root\":\"@\",\"id\":7}", "{\"op\":\"check\",\"path\":\"crate.glb\",\"root\":\"@\"}", "{\"op\":\"check\",\"path\":\"crate.glb\",\"beside\":\"crate.glb\",\"size\":[0.6,0,1],\"more\":[\"all\"],\"root\":\"@\"}",
    "{\"op\":\"query\",\"recipe\":\"crate.glb\",\"q\":{\"section\":[\"all\",0.2]},\"root\":\"@\"}", "{\"op\":\"review\",\"path\":\"crate.glb\",\"root\":\"@\"}", "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"layout\":true},\"root\":\"@\"}",
    "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"clearance\":[\"SM_Crate\",\"SM_Pole\"]},\"root\":\"@\"}", "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"ray\":{\"from\":[1,0,9],\"dir\":[0,0,-1]}},\"root\":\"@\"}", "{\"op\":\"where\",\"recipe\":\"crate.star\",\"point\":[1,0,0.04],\"root\":\"@\"}",
    "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"@\"}", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"game\",\"engine\":\"godot\",\"root\":\"@\"}", "{\"op\":\"show\",\"path\":\"crate.star\",\"title\":\"A crate\",\"pins\":[{\"at\":[0,0,1],\"text\":\"x\"}],\"root\":\"@\"}", "{\"op\":\"show\",\"path\":\"crate.glb\",\"root\":\"@\"}",
    // What draws and what judges.
    "{\"op\":\"view\",\"recipe\":\"crate.star\",\"asset\":\"SM_Pole\",\"size\":64,\"root\":\"@\"}", "{\"op\":\"view\",\"recipe\":\"crate.star\",\"asset\":\"SM_Pole\",\"size\":64,\"overlay\":\"parts\",\"inline\":true,\"root\":\"@\"}",
    "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":32,\"samples\":1,\"out\":\"ref.png\",\"root\":\"@\"}", "{\"op\":\"effect\",\"kind\":\"smoke\",\"out\":\"fx/smoke.png\",\"frames\":4,\"size\":128,\"root\":\"@\"}",
    "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"parts\":\"SM_Pole\"},\"root\":\"@\"}", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"set\":{\"must\":[\"a round top\"],\"size\":[0.04,0.04,0.3]},\"root\":\"@\"}",
    "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"met\":{\"a round top\":{\"part\":\"Steel\"}},\"root\":\"@\"}", "{\"op\":\"review\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"platform\":\"mobile\",\"root\":\"@\"}",
    "{\"op\":\"snap\",\"path\":\"crate.star\",\"label\":\"one\",\"root\":\"@\"}", "{\"op\":\"diff\",\"a\":\"crate.star\",\"b\":\"snap\",\"root\":\"@\"}", "{\"op\":\"diff\",\"a\":\"crate.star\",\"b\":\"more.star\",\"picture\":true,\"size\":64,\"root\":\"@\"}",
    "{\"op\":\"diff\",\"a\":\"crate.star\",\"b\":\"bad.star\",\"root\":\"@\"}", "{\"op\":\"spec\",\"topic\":\"show\"}", "{\"op\":\"stats\"}", "{\"op\":\"now\",\"recipe\":\"crate.star\"}", "{\"op\":\"ping\",\"id\":[1]}", "{\"op\":\"rig\",\"path\":\"crate.glb\",\"root\":\"@\"}", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"reference\":\"ref.png\",\"root\":\"@\"}", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"again\",\"root\":\"@\"}", "{\"op\":\"adopt\",\"path\":\"crate.glb\",\"recipe\":\"got.star\",\"tris\":200,\"front\":\"x\",\"origin\":{\"by\":\"a\"},\"root\":\"@\"}", "{\"op\":\"diff\",\"a\":\"crate.star\",\"b\":\"HEAD\",\"root\":\"@\"}",
    // What the checks found, on the model itself.
    "{\"op\":\"view\",\"path\":\"crate.glb\",\"overlay\":\"faults\",\"more\":[\"all\"],\"size\":64,\"root\":\"@\"}", "{\"op\":\"view\",\"recipe\":\"crate.star\",\"asset\":\"SM_Pole\",\"overlay\":[\"faults\"],\"size\":64,\"root\":\"@\"}", "{\"op\":\"view\",\"path\":\"body.fbx\",\"overlay\":\"faults\",\"size\":64,\"root\":\"@\"}",
    // Any file looked at, and the photograph's camera by its name.
    "{\"op\":\"view\",\"path\":\"crate.glb\",\"overlay\":\"all\",\"size\":40,\"root\":\"@\"}", "{\"op\":\"view\",\"recipe\":\"crate.star\",\"asset\":\"SM_Pole\",\"near\":[[0,0,0.2],\"Steel\"],\"light\":\"grazing\",\"size\":40,\"root\":\"@\"}", "{\"op\":\"view\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"from\":\"photo:ref\",\"size\":40,\"root\":\"@\"}",
    "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"camera\":\"photo:ref\",\"size\":32,\"samples\":1,\"root\":\"@\"}",
    // On the photograph it is made after.
    "{\"op\":\"view\",\"path\":\"egg.star\",\"photo\":\"ref.png\",\"near\":[[16,16],\"nose\",[0,0,0.1]],\"across\":9,\"size\":64,\"root\":\"@\"}", "{\"op\":\"view\",\"path\":\"egg.star\",\"overlay\":\"clay\",\"size\":40,\"root\":\"@\"}",
};
enum { ALL = sizeof ASKED / sizeof *ASKED, WELL = 27 };
/// One of them with its folder in it, and spoilt `k` times.
static Text asked(Mem *m, uint32_t *s, size_t which, const char *root, uint32_t k) {
    static const char *const WORDS[] = {"../else", "link", "link/x.star", "/etc", ".", "..", "", "crate.star", "SM_Pole", "\\u0000", "\xC3\xBC", "1e99", "op", "root", "recipe", "path", "build", "rig", "film", "convert", "clip", "Walk", "body.fbx", "show", "a", "\"", "\":[\"", "\",\"id\":\"", "bad.star", "crate.glb/x"};
    const char *q = ASKED[which], *at = strchr(q, '@');
    q = at ? jot_fmt(m, "%.*s%s%s", (int)(at - q), q, root, at + 1) : q;
    Bytes b = {0};
    for (const char *p = q; *p; p++) PUSH(m, b, (uint8_t)*p);
    while (k--) {
        size_t n = b.n, to = next(s) % (n + 1), end = to;
        const char *w = WORDS[next(s) % (sizeof WORDS / sizeof *WORDS)];
        if (next(s) % 3) {
            // A text or a number for another: more is read of one that is still JSON.
            size_t quotes = 0;
            for (size_t i = 0; i < n; i++) quotes += b.p[i] == '"';
            for (size_t i = 0, k_ = quotes > 1 ? next(s) % (quotes / 2) * 2 + 1 : SIZE_MAX, at_ = 0; i < n; i++) if (b.p[i] == '"' && ++at_ == k_) { to = i + 1; end = to; while (end < n && b.p[end] != '"') end++; break; }
        }
        Bytes o = {0};
        for (size_t i = 0; i < to; i++) PUSH(m, o, b.p[i]);
        for (; *w; w++) PUSH(m, o, (uint8_t)*w);
        for (size_t i = end; i < n; i++) PUSH(m, o, b.p[i]);
        b = o;
    }
    return (Text){(const char *)b.p, b.n};
}
static bool good(const Tree *a) { return a->kind == JSON_OBJECT && (jot_yes(jot_get(a, "ok")) || jot_get(jot_get(a, "error"), "message")->kind == JSON_TEXT); }
/// Asked of a folder that is always called the same, and then of this one: what mkdtemp calls it is chance, and one in sixty names made two asks other ones.
static Text asked_here(Mem *m, uint32_t *s, size_t which, const char *dir, uint32_t k) {
    static const char SAME[] = "/tmp/art-service-______";
    const Text t = asked(m, s, which, jot_fmt(m, "%s/work", SAME), k);
    const size_t n = sizeof SAME - 1;
    Bytes o = {0};
    for (size_t i = 0; i < t.n;) {
        if (i + n <= t.n && !memcmp(t.p + i, SAME, n)) { bytes_put(m, &o, dir, strlen(dir)); i += n; }
        else PUSH(m, o, (uint8_t)t.p[i++]);
    }
    return (Text){(const char *)o.p, o.n};
}
static void calls(int many, uint32_t s) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    size_t told = 0, refused = 0, none = 0;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    for (int i = -ALL; i < many; i++) {
        Mem own;
        JsonWrong w;
        mem_open(&own);
        const size_t which = i < 0 ? (size_t)(i + ALL) : next(&s) % ALL;
        const Text t = asked_here(&own, &s, which, dir, i < 0 ? 0 : 1 + next(&s) % 3);
        const Tree *q = jot_read(&own, t, &w);
        // Roots of its own making are for the comparison (tests/c_service.rs); here nothing is to be touched but this folder.
        Text r;
        const bool here = q && (!jot_word(jot_get(q, "root"), &r) || jot_starts(r, dir) || !r.n || r.p[0] != '/');
        if (!q || !here) none++;
        else {
            const Tree *a = service_handle(v, &own, q, -1);
            if (!good(a)) SAY("%.*s: no answer\n", TREE_T(t));
            if (i < 0 && which < WELL && !jot_yes(jot_get(a, "ok"))) SAY("%.*s: %.*s\n", TREE_T(t), TREE_T(jot_text(&own, a, false)));
            if (jot_yes(jot_get(a, "ok"))) told++; else refused++;
        }
        mem_close(&own);
    }
    service_close(v);
    if (walk(fmt3(&m, dir, "else"), false)) SAY("a call wrote where it may not\n");
    if (walk(root, false) < 10) SAY("nothing was written\n");
    walk(dir, true);
    mem_close(&m);
    printf("%zu answered, %zu refused, %zu no JSON or of another folder\n", told, refused, none);
}
/// One call and its answer; `of`: a word its refusal has to have, NULL when it is to be well.
static const Tree *adopting(Service *v, Mem *m, const char *root, const char *said, const char *of) {
    JsonWrong w;
    const Tree *q = jot_read(m, jot_t(jot_fmt(m, "{\"root\":\"%s\",%s}", root, said)), &w), *a = q ? service_handle(v, m, q, -1) : NULL;
    if (!a) SAY("%s: no JSON\n", said);
    Text is = {0};
    const bool well = jot_yes(jot_get(a, "ok"));
    // `!` before it: made, and that is found wrong with it.
    if (of && *of == '!') { if (well || jot_find(jot_text(m, jot_get(a, "findings"), false), of + 1) == SIZE_MAX) SAY("%s: %s is not found: %.*s\n", said, of + 1, TREE_T(jot_text(m, a, false))); return a; }
    if (!of && !well) SAY("%s: %.*s\n", said, TREE_T(jot_text(m, a, false)));
    if (of && (well || !jot_word(jot_get(jot_get(a, "error"), "message"), &is) || jot_find(is, of) == SIZE_MAX)) SAY("%s: not refused for %s: %.*s\n", said, of, TREE_T(jot_text(m, a, false)));
    return a;
}
/// A file of single triangles strewn about, each by itself; `none`: each of them only a point.
static void strewn_glb(Mem *m, const char *to, int many, bool none) {
    Bytes data = {0}, out = {0};
    uint32_t s = 11;
    for (int i = 0; i < many; i++) {
        float at[3];
        for (int k = 0; k < 3; k++) at[k] = (float)(next(&s) % 1000) / 1000.f;
        for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) { const float x = at[k] + (none ? 0.f : (float)(next(&s) % 100) / 1000.f); bytes_put(m, &data, &x, 4); }
    }
    const char *js = jot_fmt(m, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0}}]}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":%d,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[2,2,2]}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":%zu}],\"buffers\":[{\"byteLength\":%zu}]}", many * 3, data.n, data.n);
    while (strlen(js) % 4) js = jot_fmt(m, "%s ", js);
    const uint32_t n = (uint32_t)strlen(js), head[] = {0x46546C67, 2, (uint32_t)(28 + n + data.n), n, 0x4E4F534A}, bin[] = {(uint32_t)data.n, 0x004E4942};
    bytes_put(m, &out, head, sizeof head); bytes_put(m, &out, js, n); bytes_put(m, &out, bin, sizeof bin); bytes_put(m, &out, data.p, data.n);
    put(to, out.p, out.n);
}
static void adopts(void) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Bytes b = {0};
    Wrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    // The recipe beside it is somebody's own: it is not written over. Under another name it is made, and made again until somebody works on it.
    static const char MADE_[] = "\"op\":\"adopt\",\"path\":\"crate.glb\",\"recipe\":\"got.star\",\"tris\":300,\"height\":0.5,\"unlit\":0,\"origin\":{\"by\":\"a smith\",\"licence\":\"CC0\"}";
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"crate.glb\"", "crate.star");
    for (int i = 0; i < 2; i++) {
        const Tree *a = adopting(v, &m, root, MADE_, NULL);
        double z = 0.;
        if (!jot_f64(jot_at(jot_get(a, "size_m"), 2), &z) || fabs(z - .5) > 1e-3 || jot_none(jot_get(a, "picture"))) SAY("not half a metre high: %.*s\n", TREE_T(jot_text(&m, a, false)));
    }
    if (!file_load(&m, fmt3(&m, root, "SM_Crate/manifest.json"), 1 << 20, &b, &w) || jot_find((Text){(const char *)b.p, b.n}, "a smith") == SIZE_MAX) SAY("the export does not say who made it\n");
    // Cut, joined to something else, finer in one place and painted by rules of its own look.
    static const char ON_[] = "d = solid.adopt(\"crate.glb\", height=.5)\na = Asset(\"SM_On\")\n"
        "a.add(d.cut(solid.box((.2, .2, 1), at=(.3, .2, .3))).join(solid.box((.7, .1, .1), at=(0, 0, .05))).mark(\"fine\", tex.ball((.3, 0, .1), .2).invert(), fine=.02), \"A\")\n"
        "a.texture({\"A\": tex.mat(tex.adopt(\"crate.glb\", swap={\"#808080\": \"#2040a0\"}), tex.layer(rough=.2, mask=tex.adopted(\"crate.glb\", \"own\").invert()))}, size=64)\na.done(tris=500)\n";
    put(fmt3(&m, root, "on.star"), ON_, sizeof ON_ - 1);
    adopting(v, &m, root, "\"op\":\"build\",\"recipe\":\"on.star\"", NULL);
    if (!file_load(&m, fmt3(&m, root, "got.star"), 1 << 20, &b, &w)) SAY("no recipe\n");
    bytes_put(&m, &b, "\n# mine\n", 8);
    put(fmt3(&m, root, "got.star"), b.p, b.n);
    adopting(v, &m, root, MADE_, "got.star");
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"../else/x.glb\"", "");
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"crate.glb\",\"only\":\"Cheese\"", "Cheese");
    // A picture, and a program that makes a model of one: seed 2 fails, seed 4 never ends.
    put(fmt3(&m, root, "a b.png"), "x", 1);
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"a b.png\"", "[generate]");
    const char *gen = jot_fmt(&m, "[ $3 = 2 ] && { echo no more room; exit 1; }\n[ $3 = 4 ] && { echo half > \"$2\"; sleep 50 & sleep 50; }\n[ $3 = 6 ] && { echo half > \"$2\"; exit 1; }\ncp '%s/crate.glb' \"$2\"\n", root);
    put(fmt3(&m, root, "gen.sh"), gen, strlen(gen));
    const char *toml = jot_fmt(&m, "[generate]\ncommand = \"/bin/sh '%s/gen.sh' {picture} {out} {seed}\"\nname = \"cp\"\nlicence = \"MIT\"\nseconds = 1\n", root);
    put(fmt3(&m, root, "art.toml"), toml, strlen(toml));
    const Tree *a = adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"a b.png\",\"tris\":300", NULL);
    Text of;
    if (!jot_word(jot_get(jot_get(a, "origin"), "licence"), &of) || !jot_alike(of, T("MIT"))) SAY("its licence is not kept: %.*s\n", TREE_T(jot_text(&m, a, false)));
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"a b.png\",\"seed\":2", "no more room");
    const double begun = service_clock();
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"a b.png\",\"seed\":4", "stopped after 1 s");
    if (service_clock() - begun > 20.) SAY("a generator that never ends was waited for\n");
    // What it had written of it by then is no model: it is not taken for one that is there already.
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"a b.png\",\"seed\":6", "made no model");
    static const char *const HALF[] = {"a b_4.glb", "a b_6.glb", "a b_4.part.glb", "a b_6.part.glb"};
    for (int i = 0; i < 4; i++) if (!access(fmt3(&m, root, HALF[i]), F_OK)) SAY("%s is left, half written\n", HALF[i]);
    // Beside one that has no surface nothing is told of how near it is.
    strewn_glb(&m, fmt3(&m, root, "points.glb"), 4, true);
    a = adopting(v, &m, root, "\"op\":\"check\",\"path\":\"crate.glb\",\"beside\":\"points.glb\"", "no surface");
    // Of several the best is taken, however torn all of them are and little like the picture.
    strewn_glb(&m, fmt3(&m, root, "torn.glb"), 400, false);
    Rgbas px = {0};
    Bytes png = {0};
    SIZED(&m, px, 64 * 64);
    for (int i = 0; i < 64 * 64; i++) { const uint8_t dark = abs(i / 64 - 32) < 16 && abs(i % 64 - 32) < 20 ? 20 : 255; px.p[i] = (Rgba){{dark, dark, dark, 255}}; }
    if (!png_write(&m, &(PngAsk){.wide = 64, .high = 64, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK}, (const uint8_t *)px.p, px.n * 4, &png, &w)) SAY("no picture\n");
    put(fmt3(&m, root, "bar.png"), png.p, png.n);
    const char *torn = jot_fmt(&m, "[generate]\ncommand = \"cp '%s/torn.glb' {out}\"\n", root);
    put(fmt3(&m, root, "art.toml"), torn, strlen(torn));
    a = adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"bar.png\",\"seeds\":2", NULL);
    printf("two torn ones: %.*s\n", TREE_T(jot_text(&m, jot_get(a, "seeds"), false)));
    static const char NONE_[] = "[generate]\ncommand = \"cp {picture}\"\n";
    put(fmt3(&m, root, "art.toml"), NONE_, sizeof NONE_ - 1);
    adopting(v, &m, root, "\"op\":\"adopt\",\"path\":\"a b.png\",\"seed\":5", "{out}");
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("taken in\n");
}
/// A file whose parts all have one list of points, as exporters write it: what is asked of it takes room for its points, not for parts times points.
static void shared(int parts) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    enum { POINTS = 2500 };
    Mem m;
    Bytes data = {0}, js = {0}, out = {0};
    mem_open(&m);
    const char *root = work_in(&m, dir), *between = "";
    for (int i = 0; i < POINTS; i++) for (int k = 0; k < 3; k++) { const float x = (float)(k ? k > 1 ? i / 50 : (i * 7 % 5) * .1 : i % 50); bytes_put(&m, &data, &x, 4); }
    for (int i = 0; i < parts; i++) { const uint32_t c = (uint32_t)(i * 7 % 2400), at[] = {c, c + 1, c + 50}; bytes_put(&m, &data, at, sizeof at); }
#define ADDS(...) do { const char *t_ = jot_fmt(&m, __VA_ARGS__); bytes_put(&m, &js, t_, strlen(t_)); } while (0)
    ADDS("{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[");
    for (int i = 0; i < parts; i++, between = ",") ADDS("%s{\"attributes\":{\"POSITION\":0},\"indices\":%d,\"material\":%d}", between, i + 1, i);
    ADDS("]}],\"materials\":[");
    for (int i = 0; i < parts; i++) ADDS("%s{\"name\":\"M%d\"}", i ? "," : "", i);
    ADDS("],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":%d,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[49,0.4,49]}", POINTS);
    for (int i = 0; i < parts; i++) ADDS(",{\"bufferView\":0,\"byteOffset\":%d,\"componentType\":5125,\"count\":3,\"type\":\"SCALAR\"}", POINTS * 12 + i * 12);
    ADDS("],\"bufferViews\":[{\"buffer\":0,\"byteLength\":%zu}],\"buffers\":[{\"byteLength\":%zu}]}", data.n, data.n);
#undef ADDS
    while (js.n % 4) bytes_put(&m, &js, " ", 1);
    const uint32_t n = (uint32_t)js.n, head[] = {0x46546C67, 2, (uint32_t)(28 + n + data.n), n, 0x4E4F534A}, bin[] = {(uint32_t)data.n, 0x004E4942};
    bytes_put(&m, &out, head, sizeof head); bytes_put(&m, &out, js.p, js.n); bytes_put(&m, &out, bin, sizeof bin); bytes_put(&m, &out, data.p, data.n);
    put(fmt3(&m, root, "shared.glb"), out.p, out.n);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    mem_most();
    const Tree *a = adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"shared.glb\",\"q\":{\"at\":[0.2,0,0.2]}", NULL);
    const size_t most = mem_most() >> 20;
    if (jot_none(jot_get(a, "at"))) SAY("nothing is there: %.*s\n", TREE_T(jot_text(&m, a, false)));
    // The pieces of a file, that has no recipe behind it.
    adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"shared.glb\",\"q\":{\"open\":\"all\"}", NULL);
    if (most > 400) SAY("%zu kB of a file took %zu MB\n", out.n >> 10, most);
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("%d parts of one list of points\n", parts);
}
/// Bones put into a mesh of the maker's own arrays, and into one that had some: written, read again with those bones, and what cannot be is told.
static void putin(void) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    // A post with an arm: boxes, a foot high each, as an .obj, whose way up is y.
    const char *o = ""; int n = 0;
    for (int i = 0; i < 15; i++) {
        const double lo[3] = {i < 10 ? -.1 : .1 + (i - 10) * .15, i < 10 ? i * .15 : 1.2, -.1}, hi[3] = {i < 10 ? .1 : .25 + (i - 10) * .15, i < 10 ? (i + 1) * .15 : 1.35, .1};
        for (int k = 0; k < 8; k++) o = jot_fmt(&m, "%sv %g %g %g\n", o, k & 1 ? hi[0] : lo[0], k & 2 ? hi[1] : lo[1], k & 4 ? hi[2] : lo[2]);
        static const int F[6][4] = {{1, 3, 4, 2}, {5, 6, 8, 7}, {1, 2, 6, 5}, {3, 7, 8, 4}, {1, 5, 7, 3}, {2, 4, 8, 6}};
        for (int f = 0; f < 6; f++) o = jot_fmt(&m, "%sf %d %d %d %d\n", o, n + F[f][0], n + F[f][1], n + F[f][2], n + F[f][3]);
        n += 8;
    }
    put(fmt3(&m, root, "post.obj"), o, strlen(o));
    static const char OWN[] = "\"op\":\"rig\",\"path\":\"post.obj\",\"out\":\"own.glb\",\"joints\":[[\"root\",null,[0,0,0]],[\"post\",\"root\",[0,0,0.1]],[\"arm\",\"post\",[0.1,0,1.27]],[\"hand\",\"arm\",[0.6,0,1.27]]]";
    for (int again = 0; again < 2; again++) {
        const Tree *a = adopting(v, &m, root, "\"op\":\"rig\",\"path\":\"post.obj\",\"out\":\"found.glb\"", NULL); uint64_t bones;
        if (!jot_u64(jot_get(a, "bones"), &bones) || bones < 3 || !jot_get(a, "limbs")->n) SAY("a post with an arm: %.*s\n", TREE_T(jot_text(&m, a, false)));
        adopting(v, &m, root, OWN, NULL);
        a = adopting(v, &m, root, "\"op\":\"rig\",\"path\":\"own.glb\",\"tree\":true", NULL);
        const Text t = jot_text(&m, jot_get(a, "tree"), false);
        if (jot_find(t, "arm < post") == SIZE_MAX || jot_find(t, "hand < arm") == SIZE_MAX || jot_find(t, "tip") != SIZE_MAX) SAY("the bones are not those that were given: %.*s\n", TREE_T(t));
    }
    // One that has bones gets the new ones.
    adopting(v, &m, root, "\"op\":\"rig\",\"path\":\"own.glb\",\"out\":\"new.glb\",\"bend\":0,\"only\":true,\"at\":{\"flag\":[[0.1,0,1.27],[0.8,0,1.27]]}", NULL);
    static const struct { const char *is, *why; } BAD[] = {{"\"out\":\"x.png\"", "out is"}, {"\"out\":\"x.glb\",\"hard\":[\"Wool\"]", "Wool"}, {"\"out\":\"x.glb\",\"joints\":[[\"a\",\"b\",[0,0,1]]]", "none of them"}, {"\"out\":\"x.glb\",\"joints\":[[\"a\",null,[0,1]]]", "the one at 0"},
        {"\"out\":\"x.glb\",\"joints\":\"person\"", "bones="}, {"\"out\":\"x.glb\",\"drop\":[\"wing\"]", "wing"}, {"\"out\":\"x.glb\",\"only\":true", "say the limbs"}, {"\"at\":{\"a\":[0,0,1]}", "out="}, {"\"out\":\"x.glb\",\"bend\":170", "5 to 150"}, {"\"out\":\"../x.glb\"", ""}};
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) adopting(v, &m, root, jot_fmt(&m, "\"op\":\"rig\",\"path\":\"post.obj\",%s", BAD[i].is), BAD[i].why);
    printf("bones put in, given and found, twice\n");
    service_close(v);
    walk(dir, true);
    mem_close(&m);
}
/// A figure's file with very many materials and clips: to find one of them, or to tell which there are, takes room for the names, not for their square.
static void listed(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Bytes b = {0};
    Wrong w;
    JsonWrong bad;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    if (!file_load(&m, "../tests/c_fig/body.fbx", 1 << 24, &b, &w)) SAY("%s\n", w.why);
    put(fmt3(&m, root, "body.fbx"), b.p, b.n);
    adopting(v, &m, root, "\"op\":\"convert\",\"path\":\"body.fbx\",\"out\":\"body.glb\"", NULL);
    b = (Bytes){0};
    if (!file_load(&m, fmt3(&m, root, "body.glb"), 1 << 24, &b, &w)) SAY("%s\n", w.why);
    uint32_t n, all[5];
    memcpy(&n, b.p + 12, 4);
    static const char *const OF[] = {"materials", "animations"}, *const ASKS[] = {"\"op\":\"rig\",\"path\":\"many0.glb\"", "\"op\":\"film\",\"path\":\"many1.glb\",\"clip\":\"none\""};
    for (int k = 0; k < 2; k++) {
        Tree *d = jot_read(&m, (Text){(const char *)b.p + 20, n}, &bad), *l = d ? jot_there(d, OF[k]) : NULL;
        if (!l) SAY("the file has no %s\n", OF[k]);
        const Tree *first = jot_at(l, 0);
        for (int i = 0; i < many * (k + 1); i++) {
            Tree *x = jot_object(&m);
            jot_set(&m, x, "name", jot_say(&m, "One of very many that this file has %d", i));
            for (int j = 0; k && j < 2; j++) { const char *key = j ? "samplers" : "channels"; Tree *one = jot_list(&m); jot_push(&m, one, jot_copy(&m, jot_at(jot_get(first, key), 0))); jot_set(&m, x, key, one); }
            jot_push(&m, l, x);
        }
        Bytes js = {0}, out = {0};
        const Text t = jot_text(&m, d, false);
        bytes_put(&m, &js, t.p, t.n);
        while (js.n % 4) bytes_put(&m, &js, " ", 1);
        const size_t rest = b.n - 20 - n;
        all[0] = 0x46546C67; all[1] = 2; all[2] = (uint32_t)(20 + js.n + rest); all[3] = (uint32_t)js.n; all[4] = 0x4E4F534A;
        bytes_put(&m, &out, all, 20); bytes_put(&m, &out, js.p, js.n); bytes_put(&m, &out, b.p + 20 + n, rest);
        put(jot_fmt(&m, "%s/many%d.glb", root, k), out.p, out.n);
        mem_most();
        adopting(v, &m, root, ASKS[k], k ? "no clip named none" : NULL);
        const size_t most = mem_most() >> 20;
        // The number is of the machine and the moment: check.sh wants the same words of gcc and clang.
        if (getenv("SAY_MB")) printf("%s: %zu MB\n", OF[k], most);
        else if (most <= 300) printf("%s: read in at most 300 MB\n", OF[k]);
        if (most > 300) SAY("%zu kB of a file took %zu MB\n", out.n >> 10, most);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
}
typedef struct { Service *v; const char *root; int which; bool ok; } One;
static void *one(void *of) {
    One *o = of;
    Mem m;
    JsonWrong w;
    uint32_t s = 1;
    mem_open(&m);
    const Tree *a = service_handle(o->v, &m, jot_read(&m, asked(&m, &s, (size_t)o->which % WELL, o->root, 0), &w), -1);
    o->ok = good(a) && jot_yes(jot_get(a, "ok"));
    mem_close(&m);
    return NULL;
}
static void side(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    LIST(One, Some);
    LIST(pthread_t, Threads);
    Some all = {0};
    Threads t = {0};
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2});
    SIZED(&m, all, (size_t)many);
    SIZED(&m, t, (size_t)many);
    for (int i = 0; i < many; i++) {
        AT(all, i) = (One){v, root, i, false};
        if (pthread_create(&AT(t, i), NULL, one, &AT(all, i))) SAY("no thread\n");
    }
    for (int i = 0; i < 20; i++) {
        Mem own;
        mem_open(&own);
        jot_text(&own, service_calls(v, &own), false);
        service_now(v, &own, i % 2 ? NULL : "crate.star");
        service_others(v, &own, "/nowhere");
        mem_close(&own);
        nanosleep(&(struct timespec){.tv_nsec = 3000000}, NULL);
    }
    for (int i = 0; i < many; i++) { pthread_join(AT(t, i), NULL); if (!AT(all, i).ok) SAY("call %d has no answer\n", i); }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("%d at once\n", many);
}

// ---- tiles, painted side by side and kept on the disk
/// Exported three times, each by a service of its own: painted, taken from the disk where the first took long, and painted on one thread with no disk.
static void tiles(unsigned threads) {
    static const char RECIPE[] = "tex.tile(\"T_Weave\", tex.like(\"cloth\", weave=\"plain\"), size=128, metres=.2)\n"
        "tex.tile(\"T_Steel\", tex.like(\"steel\"), size=1024, metres=1.)\ntex.tile(\"T_Wood\", tex.like(\"oak\"), size=256, metres=1.)\n"
        "tex.tile(\"T_Clay\", tex.like(\"terracotta\"), size=128, metres=1.)\ntex.tile(\"T_Brass\", tex.like(\"brass\"), size=128, metres=1.)\n"
        "a = Asset(\"SM_Lamp\")\na.box((.6, .4, .04), (0, 0, .02), \"Oak\")\na.done()\nb = Asset(\"SM_Crate\")\nb.box((.3, .4, .3), (0, 0, .15), \"Oak\")\nb.done()\n";
    static const char *const FILES[] = {"T_Weave_BC.png", "T_Weave_N.png", "T_Steel_BC.png", "T_Steel_N.png", "T_Steel_ORM.png", "T_Wood_BC.png", "T_Clay_ORM.png", "T_Brass_N.png", "SM_Crate.glb", "SM_Lamp.glb"};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    Wrong bad;
    mem_open(&m);
    const char *root = work_in(&m, dir), *shelf = fmt3(&m, dir, "shelf");
    put(fmt3(&m, root, "tiles.star"), RECIPE, sizeof RECIPE - 1);
    for (int k = 0; k < 3; k++) {
        Service *v = service_open(&(ServiceSet){.threads = k < 2 ? threads : 1, .shelf = k < 2 ? shelf : NULL, .keep = 64 << 20});
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"tiles.star\",\"dir\":\"out%d\",\"root\":\"%s\"}", k, root)), &w), -1);
        if (!jot_yes(jot_get(a, "ok"))) SAY("tiles are not exported: %s\n", jot_text(&m, a, false).p);
        service_close(v);
        for (size_t i = 0; k && i < sizeof FILES / sizeof *FILES; i++) {
            Bytes one = {0}, other = {0};
            if (!file_load(&m, jot_fmt(&m, "%s/out0/%s", root, FILES[i]), 1 << 28, &one, &bad) || !file_load(&m, jot_fmt(&m, "%s/out%d/%s", root, k, FILES[i]), 1 << 28, &other, &bad)) SAY("%s: %s\n", FILES[i], bad.why);
            if (one.n != other.n || memcmp(one.p, other.p, one.n)) SAY("%s is another %s\n", FILES[i], k == 1 ? "from the disk" : "on one thread");
        }
    }
    walk(dir, true);
    mem_close(&m);
    printf("tiles: the same painted side by side, from the disk and one by one\n");
}
/// A draft of what a cover lies on, by a service that paints its small tile, by one that has it from the shelf, and by one with no shelf.
static void covers(unsigned threads) {
    static const char RECIPE[] = "tex.cover(\"Rock\", tex.like(\"limestone\", color=\"#d8cfbf\"))\na = Asset(\"SM_Rock\")\na.box((2, 2, 1), (0, 0, .5), \"Rock\")\na.done()\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    Wrong bad;
    Bytes is[3] = {{0}};
    mem_open(&m);
    const char *root = work_in(&m, dir), *shelf = fmt3(&m, dir, "shelf");
    put(fmt3(&m, root, "rock.star"), RECIPE, sizeof RECIPE - 1);
    for (int k = 0; k < 3; k++) {
        Service *v = service_open(&(ServiceSet){.threads = k < 2 ? threads : 1, .shelf = k < 2 ? shelf : NULL, .keep = 64 << 20});
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"render\",\"path\":\"rock.star\",\"of\":\"SM_Rock\",\"draft\":true,\"size\":48,\"out\":\"rock%d.png\",\"root\":\"%s\"}", k, root)), &w), -1);
        if (!jot_yes(jot_get(a, "ok"))) SAY("no draft of a cover: %s\n", jot_text(&m, a, false).p);
        service_close(v);
        if (!file_load(&m, jot_fmt(&m, "%s/rock%d.png", root, k), 1 << 28, &is[k], &bad)) SAY("%s\n", bad.why);
        if (is[k].n != is[0].n || memcmp(is[k].p, is[0].p, is[0].n)) SAY("a draft of a cover is another %s\n", k == 1 ? "with its tile from the shelf" : "with no shelf");
    }
    size_t tiles_ = 0;
    DIR *d = opendir(shelf);
    for (struct dirent *e; d && (e = readdir(d));) tiles_ += strstr(e->d_name, "tile") != NULL;
    if (d) closedir(d);
    if (!tiles_) SAY("no small tile is on the shelf\n");
    walk(dir, true);
    mem_close(&m);
    printf("covers: a draft is the same with its tiles painted and kept\n");
}
static bool in_file(Mem *m, const char *path, const char *what) {
    Bytes b = {0};
    Wrong w;
    if (!file_load(m, path, 1 << 28, &b, &w)) SAY("%s\n", w.why);
    return memmem(b.p, b.n, what, strlen(what));
}
/// A sheet's edge is in its picture, and an engine is to be told that it is soft: also of one that was not painted this time.
static void marks(unsigned threads) {
    static const char RECIPE[] = "w = Asset('SM_Wall')\nw.box((6, .3, 3), at=(0, 3.15, 1.5), mat='Plaster')\nw.box((6, 6, .2), at=(0, 0, -.1), mat='Oak')\nw.done('mesh')\nput(w, (0, 0, 0))\n"
        "put(tex.decal('T_Mud', 'footprint', n=2, size=256), along=[(-2, -2), (2, -2)])\nput(tex.decal('T_Glow', 'sigil', like='glow', n=1, size=256), at=(0, 0))\n"
        "put(tex.decal('T_Rust', 'own', mat=tex.like('rust'), n=2, size=1024), at=(0, 3, 2.2))\n";
    static const char *const IS[] = {"Mud", "Glow", "Rust"};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    Wrong bad;
    size_t files = 0;
    mem_open(&m);
    const char *root = work_in(&m, dir), *shelf = fmt3(&m, dir, "shelf");
    put(fmt3(&m, root, "room.star"), RECIPE, sizeof RECIPE - 1);
    for (int e = 0; e < 2; e++) for (int k = 0; k < 3; k++) {
        const char *name = e ? "godot" : "unreal", *to = jot_fmt(&m, "%s/%s%d", root, name, k);
        Service *v = service_open(&(ServiceSet){.threads = k < 2 ? threads : 1, .shelf = k < 2 ? shelf : NULL, .keep = 64 << 20});
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"room.star\",\"engine\":\"%s\",\"dir\":\"%s%d\",\"root\":\"%s\"}", name, name, k, root)), &w), -1);
        if (!jot_yes(jot_get(a, "ok"))) SAY("marks are not exported: %s\n", jot_text(&m, a, false).p);
        service_close(v);
        DIR *d = opendir(to);
        if (!d) SAY("no %s\n", to);
        for (struct dirent *f; (f = readdir(d));) {
            struct stat s;
            Bytes one = {0}, first = {0};
            if (stat(fmt3(&m, to, f->d_name), &s) || !S_ISREG(s.st_mode)) continue;
            files++;
            if (!file_load(&m, fmt3(&m, to, f->d_name), 1 << 28, &one, &bad) || !file_load(&m, jot_fmt(&m, "%s/%s0/%s", root, name, f->d_name), 1 << 28, &first, &bad)) SAY("%s: %s\n", f->d_name, bad.why);
            if (one.n != first.n || memcmp(one.p, first.p, one.n)) SAY("%s for %s is another %s\n", f->d_name, name, k == 1 ? "from the disk" : "on one thread");
        }
        closedir(d);
        for (size_t i = 0; i < sizeof IS / sizeof *IS; i++) {
            const char *mat = jot_fmt(&m, "Marks_%s", IS[i]);
            // Unreal makes its materials from the manifest, below.
            if (e && !in_file(&m, jot_fmt(&m, "%s/%s.tres", to, mat), "transparency = 1")) SAY("%s has a hard edge, time %d\n", mat, k);
            if (!in_file(&m, jot_fmt(&m, "%s/SM_Room_%s.glb", to, mat), mat)) SAY("%s wears another material\n", mat);
        }
        if (!in_file(&m, fmt3(&m, to, "manifest.json"), "\"marks\"")) SAY("the manifest does not say which are marks\n");
    }
    // Made small for an engine its sheets go along; for the web only models do.
    for (int web = 0; web < 2; web++) {
        Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = shelf, .keep = 64 << 20});
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"room.star\",%s,\"dir\":\"small%d\",\"root\":\"%s\"}", web ? "\"engine\":\"web\"" : "\"small\":\"prop\"", web, root)), &w), -1);
        if (!jot_yes(jot_get(a, "ok"))) SAY("marks beside small models are not exported: %s\n", jot_text(&m, a, false).p);
        service_close(v);
        for (size_t i = 0; i < 2 * sizeof IS / sizeof *IS; i++) {
            const char *is = jot_fmt(&m, i % 2 ? "T_%s_BC.png" : "SM_Room_Marks_%s.glb", IS[i / 2]);
            if (access(jot_fmt(&m, "%s/unreal0/%s", root, is), F_OK)) SAY("no %s is written at all\n", is);
            if (!access(jot_fmt(&m, "%s/small%d/%s", root, web, is), F_OK) == (web > 0)) SAY("%s is %s\n", is, web ? "written for the web" : "left out beside small models");
        }
    }
    walk(dir, true);
    mem_close(&m);
    printf("marks: %zu files for two engines, the same each time and soft-edged\n", files);
}

// ---- turns
static size_t little(void) { return (size_t)3000 << 20; }
static size_t lots(void) { return SIZE_MAX; }
typedef struct { Service *v; atomic_int *in, *most, *left; size_t need; } Turn1;
static void *turn(void *of) {
    const Turn1 *o = of;
    Mem m;
    JsonWrong w;
    ServiceJob j;
    mem_open(&m);
    service_begin(o->v, &j, &m, jot_read(&m, jot_t("{\"op\":\"build\",\"recipe\":\"a.star\",\"root\":\"/r\"}"), &w), -1);
    j.need = o->need;
    if (service_room(o->v, &j)) {
        const int n = atomic_fetch_add(o->in, 1) + 1;
        for (int k = atomic_load(o->most); k < n && !atomic_compare_exchange_weak(o->most, &k, n);) { }
        nanosleep(&(struct timespec){.tv_nsec = 60000000}, NULL);
        atomic_fetch_sub(o->in, 1);
    } else atomic_fetch_add(o->left, 1);
    service_end(o->v, &j);
    mem_close(&m);
    return NULL;
}
/// `n` calls at once: at most how many were at work, and how many went away before their turn.
static int turns_of(int n, size_t (*left)(void), unsigned at_once, bool gone, size_t need, int *went) {
    enum { MANY = 16 };
    pthread_t t[MANY];
    atomic_int in = 0, most_ = 0, away = 0;
    Service *v = service_open(&(ServiceSet){.threads = 1, .left = left, .most = at_once});
    Mem m;
    bool waits = false;
    Turn1 of = {v, &in, &most_, &away, need};
    mem_open(&m);
    for (int i = 0; i < n; i++) if (pthread_create(&t[i], NULL, turn, &of)) SAY("no thread\n");
    for (int i = 0; i < 200 && ((left == little && !need) || at_once) && !waits; i++) { const char *now = service_now(v, &m, "a.star"); waits = now && strstr(now, "waits for its turn"); nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL); }
    if (waits != ((left == little && !need) || at_once)) SAY("who waits does not say so\n");
    if (gone) service_end_of(v, &m, "/r", "told to");
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    service_close(v);
    mem_close(&m);
    *went = atomic_load(&away);
    return atomic_load(&most_);
}
static void turns(int n) {
    int went;
    if (turns_of(n, little, 0, false, 0, &went) != 1 || went) SAY("with little memory they do not go one by one\n");
    if (turns_of(n, little, 0, false, (size_t)10 << 20, &went) < 2 || went) SAY("ones that are known to take little wait for room as large ones do\n");
    if (turns_of(n, lots, 0, false, 0, &went) < 2 || went) SAY("with much memory they wait\n");
    if (turns_of(n, lots, 2, false, 0, &went) != 2 || went) SAY("no more than two at once are more than two\n");
    if (turns_of(n, little, 0, true, 0, &went) != 1 || !went) SAY("who was told to end waits on\n");
    printf("%d calls, one by one with little memory and side by side with much\n", n);
}

// ---- the daemon
static int line_to(const char *path) {
    struct sockaddr_un at = {.sun_family = AF_UNIX};
    snprintf(at.sun_path, sizeof at.sun_path, "%s", path);
    for (int i = 0; i < 1000; i++) {
        int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
        if (!connect(fd, (struct sockaddr *)&at, sizeof at)) { setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &(struct timeval){.tv_sec = 1200}, sizeof(struct timeval)); return fd; }
        close(fd);
        nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
    }
    SAY("no daemon at %s\n", path);
}
/// Lines until one with `id` in it is there; how many. -1: the line was closed.
static int until(Mem *m, int fd, const char *id, Text *last) {
    Bytes b = {0};
    size_t from = 0;
    for (int n = 0;;) {
        const uint8_t *end = b.n > from ? memchr(b.p + from, '\n', b.n - from) : NULL;
        if (end) {
            const Text t = {(const char *)b.p + from, (size_t)(end - b.p) - from};
            from += t.n + 1;
            n++;
            *last = t;
            if (jot_find(t, id) != SIZE_MAX) return n;
            continue;
        }
        uint8_t *to = bytes_more(m, &b, 4096);
        ssize_t k = recv(fd, to, 4096, 0);
        b.n -= 4096 - (size_t)(k > 0 ? k : 0);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) SAY("no answer: %s\n", strerror(errno));
        if (!k) return -1;
    }
}
static void tell(int fd, Text t) { while (t.n) { ssize_t k = send(fd, t.p, t.n, MSG_NOSIGNAL); if (k <= 0) break; t.p += k; t.n -= (size_t)k; } }
static const char *const OURS[] = {"/proc/self/exe", NULL};
static pid_t daemon_of(Mem *m, const char *path, const char *shelf) {
    fflush(stdout);
    const pid_t pid = fork();
    if (pid) return pid;
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    // Side by side however little there is: one that goes on for ever would hold the only turn, and those beside it are waited for (under 5 GB `falls` never ended).
    printf("it does not serve: %s\n", serve_start(m, &(ServeSet){.socket = path, .idle = 60., .shelf = shelf, .program = OURS, .left = lots}));
    _exit(3);
}
static void daemon_(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    uint32_t s = 77;
    Text last;
    mem_open(&m);
    const char *root = work_in(&m, dir), *path = fmt3(&m, dir, "run/a.sock"), *shelf = fmt3(&m, dir, "shelf");
    const pid_t pid = daemon_of(&m, path, shelf);
    int fd = line_to(path), answers = 0, closed = 0;
    struct stat st;
    if (stat(path, &st) || (st.st_mode & 0777) != 0600) SAY("its socket is not its owner's alone\n");
    for (int i = 0; i < many; i++) {
        Mem own;
        mem_open(&own);
        Text t = asked(&own, &s, next(&s) % ALL, root, next(&s) % 4);
        if (i % 25 == 24) t = (Text){"\xFF\xFE", 2};
        // Another folder's root is asked about by the comparison, not here.
        if (jot_find(t, "\"root\":\"/") != SIZE_MAX && jot_find(t, dir) == SIZE_MAX) t = (Text){"[", 1};
        if (getenv("SAY")) fprintf(stderr, "%d %.*s\n", i, (int)(t.n < 300 ? t.n : 300), t.p);
        tell(fd, t);
        tell(fd, jot_t(jot_fmt(&own, "\n{\"op\":\"now\",\"recipe\":\"\",\"id\":\"n%d.\"}\n", i)));
        const int n = until(&own, fd, jot_fmt(&own, "\"n%d.\"", i), &last);
        if (n < 0) { closed++; close(fd); fd = line_to(path); } else answers += n;
        // One who goes away while it is made: a build (3) and a question (17).
        if (i % 9 == 8) { int more = line_to(path); tell(more, asked(&own, &s, i % 2 ? 3 : 17, root, 0)); if (i % 2) tell(more, jot_t("\n")); close(more); }
        // The last line may have no end.
        if (i % 9 == 4) { int more = line_to(path); tell(more, jot_t("{\"op\":\"ping\",\"id\":\"last\"}")); shutdown(more, SHUT_WR); if (until(&own, more, "\"last\"", &last) != 1) SAY("a line without its end has no answer\n"); close(more); }
        mem_close(&own);
    }
    tell(fd, jot_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"end\"}\n"));
    if (until(&m, fd, "\"end\"", &last) != 1) SAY("it does not say that it ends\n");
    int status = -1;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
    if (status || !access(path, F_OK)) SAY("it ended with %d\n", status);
    close(fd);
    if (walk(fmt3(&m, dir, "else"), false)) SAY("a call wrote where it may not\n");
    walk(dir, true);
    mem_close(&m);
    if (answers < many || !closed) SAY("%d answers, %d closed\n", answers, closed);
    printf("%d lines, each answered or its line closed; it ended when it was told to\n", many);
}
static void trim(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    if (!mkdtemp(dir)) SAY("no folder\n");
    Mem m;
    size_t gone;
    uint64_t freed;
    mem_open(&m);
    if (mkdir(fmt3(&m, dir, "a"), 0777)) SAY("no folder\n");
    for (int i = 0; i < many; i++) {
        const char *p = jot_fmt(&m, "%s/%s%d", dir, i % 2 ? "a/f" : "f", i);
        put(p, CRATE_, 100);
        if (utimes(p, (struct timeval[]){{.tv_sec = 1000 + i}, {.tv_sec = 1000 + i}})) SAY("no time\n");
    }
    put(fmt3(&m, dir, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef.glb"), CRATE_, 50);
    put(fmt3(&m, dir, ".being-written"), CRATE_, 50);
    serve_trim(dir, 1000, &gone, &freed);
    if (gone != (size_t)many - 10 + 1 || freed != ((uint64_t)many - 10) * 100 + 50 || walk(dir, false) != 11) SAY("%zu gone, %llu bytes\n", gone, (unsigned long long)freed);
    if (access(jot_fmt(&m, "%s/a/f%d", dir, many - 1), F_OK)) SAY("the newest is gone\n");
    serve_trim(fmt3(&m, dir, "none"), 0, &gone, &freed);
    if (gone) SAY("something of nothing\n");
    // How much may lie in a folder is asked before it is there.
    const uint64_t caps[] = {serve_cap(dir), serve_cap(fmt3(&m, dir, "none/of/these"))};
    if ((caps[0] > caps[1] ? caps[0] - caps[1] : caps[1] - caps[0]) > (uint64_t)256 << 20) SAY("%llu MB may lie in a folder, and %llu before it is there\n", (unsigned long long)caps[0] >> 20, (unsigned long long)caps[1] >> 20);
    // The clock was turned back an hour: what is written now stays, on the shelf and among pictures.
    const time_t ahead = time(NULL) + 3600;
    const char *shelf = fmt3(&m, dir, "shelf"), *views = fmt3(&m, dir, "views");
    Shelf s = {.dir = shelf, .cap = UINT64_MAX};
    Bytes b = {0}, there;
    SIZED(&m, b, 1000);
    if (mkdir(views, 0777)) SAY("no folder\n");
    for (int i = 0; i < 40; i++) {
        const ShelfKey k = shelf_key(&i, sizeof i);
        const char *p = jot_fmt(&m, "%s/SM_A.x-aa%c%c.png", views, 'a' + i / 8, 'a' + i % 8);
        shelf_put(&s, "whole", &k, &b);
        put(p, CRATE_, 100);
        if (utimes(p, (struct timeval[]){{.tv_sec = ahead + i}, {.tv_sec = ahead + i}})) SAY("no time\n");
    }
    DIR *d = opendir(fmt3(&m, shelf, "whole"));
    for (const struct dirent *e; d && (e = readdir(d));) if (e->d_name[0] != '.') utimes(jot_fmt(&m, "%s/whole/%s", shelf, e->d_name), (struct timeval[]){{.tv_sec = ahead}, {.tv_sec = ahead}});
    if (d) closedir(d);
    const ShelfKey k = shelf_key("new", 3);
    shelf_put(&s, "whole", &k, &b);
    shelf_trim(shelf, 20 * 1040, &freed);
    if (!shelf_get(&m, &s, "whole", &k, &there)) SAY("the clock was turned back, and what was just put on the shelf is gone\n");
    serve_trim(shelf, 5 * 1040, &gone, &freed);
    if (!shelf_get(&m, &s, "whole", &k, &there)) SAY("the clock was turned back, and the daemon threw the newest away\n");
    put(fmt3(&m, views, "SM_A.x-zzzz.png"), CRATE_, 100);
    folder_few(&m, dir, "views", "SM_A.x");
    if (access(fmt3(&m, views, "SM_A.x-zzzz.png"), F_OK)) SAY("the clock was turned back, and the picture just drawn is gone\n");
    walk(dir, true);
    mem_close(&m);
    printf("%d files, the ten newest left\n", many);
}

// ---- processes that are stopped
LIST(pid_t, Pids);
static Pids children(Mem *m, pid_t of) {
    Pids o = {0};
    DIR *d = opendir(jot_fmt(m, "/proc/%d/task", (int)of));
    for (const struct dirent *e; d && (e = readdir(d));) {
        FILE *f = e->d_name[0] == '.' ? NULL : fopen(jot_fmt(m, "/proc/%d/task/%s/children", (int)of, e->d_name), "rb");
        for (int p; f && fscanf(f, "%d", &p) == 1;) PUSH(m, o, p);
        if (f) fclose(f);
    }
    if (d) closedir(d);
    return o;
}
static size_t files_open(Mem *m, pid_t of) {
    size_t n = 0;
    DIR *d = opendir(jot_fmt(m, "/proc/%d/fd", (int)of));
    for (const struct dirent *e; d && (e = readdir(d));) n += e->d_name[0] != '.';
    if (d) closedir(d);
    return n;
}
/// How many files under it have a name of one being written.
static size_t halves(const char *dir) {
    size_t n = 0;
    Mem m;
    mem_open(&m);
    DIR *d = opendir(dir);
    for (const struct dirent *e; d && (e = readdir(d));) {
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        const char *p = fmt3(&m, dir, e->d_name);
        if (lstat(p, &s)) continue;
        if (S_ISDIR(s.st_mode)) { n += halves(p); continue; }
        if (!strstr(e->d_name, ".tmp") && !strstr(e->d_name, ".part-")) continue;
        n++;
        // Seen once under load and never again: which it is, and whether who writes it is still at it (the number in its name).
        const char *of = strstr(e->d_name, ".part-") ? strstr(e->d_name, ".part-") + 6 : strstr(e->d_name, ".tmp") + 4;
        printf("half a file: %s, %lld bytes; its writer %s\n", p, (long long)s.st_size, access(jot_fmt(&m, "/proc/%ld", strtol(of, NULL, 10)), F_OK) ? "is gone" : "is there");
    }
    if (d) closedir(d);
    mem_close(&m);
    return n;
}
static const char *const HOWS[] = {"crash", "abort", "place", "exit", "kill", "forever"};
static void falls(int many, bool ends) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    // Each writes a file: what is made of it once it was stopped is what there was before.
    static const struct { const char *ask, *at; } WHAT[] = {
        {"{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"assets\":[\"SM_Crate\"]", "write"}, {"{\"op\":\"export\",\"recipe\":\"more.star\",\"dir\":\"out\"", "move"},
        {"{\"op\":\"build\",\"recipe\":\"crate.star\"", "start"}, {"{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"bbox\":\"SM_Crate\"}", "read"},
    };
    enum { OTHERS = 5 };
    Mem m;
    Text last;
    mem_open(&m);
    const char *root = work_in(&m, dir), *path = fmt3(&m, dir, "run/a.sock"), *shelf = fmt3(&m, dir, "shelf"), *out = fmt3(&m, root, "out/manifest.json");
    pid_t pid = daemon_of(&m, path, shelf);
    int fd = line_to(path), others[OTHERS], fell = 0, left = 0;
    for (int i = 0; i < OTHERS; i++) others[i] = line_to(path);
    tell(fd, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"%s\",\"id\":\"first\"}\n", root)));
    if (until(&m, fd, "\"first\"", &last) != 1 || jot_find(last, "\"ok\":true") == SIZE_MAX) SAY("the export is not made: %.*s\n", TREE_T(last));
    Bytes before = {0}, after = {0};
    Wrong w;
    if (!file_load(&m, out, 1 << 24, &before, &w)) SAY("%s\n", w.why);
    size_t open_ = 0;
    for (int i = 0; i < many; i++) {
        const char *how = HOWS[i % 6], *ask = WHAT[(i / 6 + i) % 4].ask, *at = WHAT[(i / 6 + i) % 4].at;
        const bool forever = !strcmp(how, "forever");
        const int bad = line_to(path);
        for (int k = 0; k < OTHERS; k++) tell(others[k], jot_t(jot_fmt(&m, "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"bbox\":\"SM_Pole\"},\"root\":\"%s\",\"id\":\"o%d.\"}\n", root, k)));
        tell(bad, jot_t(jot_fmt(&m, "%s,\"root\":\"%s\",\"id\":\"bad\",\"trial\":\"%s@%s\"}\n", ask, root, how, at)));
        if (ends && i == many - 1) { nanosleep(&(struct timespec){.tv_nsec = 30000000}, NULL); close(bad); break; }
        // One that goes on for ever ends when whoever asked goes away; the others' answers come all the same.
        for (int k = 0; k < OTHERS; k++) if (until(&m, others[k], jot_fmt(&m, "\"o%d.\"", k), &last) != 1 || jot_find(last, "\"ok\":true") == SIZE_MAX) SAY("%s@%s: another call has it too: %.*s\n", how, at, TREE_T(last));
        if (!forever) {
            if (until(&m, bad, "\"ok\"", &last) != 1 || jot_find(last, "stopped the program that worked on it") == SIZE_MAX || jot_find(last, strcmp(at, "read") ? "\"id\":\"bad\"" : "a line that was to be read") == SIZE_MAX) SAY("%s@%s is not told: %.*s\n", how, at, TREE_T(last));
            fell++;
        }
        // The very same without the mistake, as if nothing had been.
        close(bad);
        for (int k = 0; forever && k < 1000 && !left; k++) {
            tell(fd, jot_t("{\"op\":\"stats\",\"id\":\"s\"}\n"));
            if (until(&m, fd, "\"s\"", &last) != 1) SAY("no stats\n");
            if (jot_find(last, "\"calls\":[]") != SIZE_MAX) { left = 1; break; }
            nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
        }
        if (forever && !left) SAY("one that goes on for ever is never ended: %.*s\n", TREE_T(last));
        left = 0;
        if (!file_load(&m, out, 1 << 24, &after, &w) || after.n != before.n || memcmp(after.p, before.p, after.n)) SAY("%s@%s: the manifest is not what it was\n", how, at);
        tell(fd, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"%s\",\"id\":\"again\"}\n", root)));
        if (until(&m, fd, "\"again\"", &last) != 1 || jot_find(last, "\"ok\":true") == SIZE_MAX) SAY("%s@%s: it does not go on: %.*s\n", how, at, TREE_T(last));
        if (halves(dir)) SAY("%s@%s: %zu half files are left\n", how, at, halves(dir));
        const size_t now = files_open(&m, pid);
        if (i == 5) open_ = now;
        // Four for each process that waits for more to do, of which there may be more or less.
        if (open_ && now > open_ + 4 * 12) SAY("%zu files open, %zu before\n", now, open_);
    }
    const Pids were = children(&m, pid);
    if (!were.n || were.n > 16) SAY("%zu processes\n", were.n);
    if (ends) kill(pid, SIGKILL);
    else { tell(fd, jot_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"end\"}\n")); if (until(&m, fd, "\"end\"", &last) != 1) SAY("it does not say that it ends\n"); }
    int status = -1;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
    if (ends ? !WIFSIGNALED(status) : status != 0) SAY("it ended with %d\n", status);
    // Those of one that was killed see that it is gone; those of one that ended are gone before it.
    for (size_t i = 0; i < were.n; i++) for (int k = 0; !access(jot_fmt(&m, "/proc/%d", (int)were.p[i]), F_OK); k++) { if (k == 1000) SAY("a process is left over\n"); nanosleep(&(struct timespec){.tv_nsec = 5000000}, NULL); }
    if (!ends && walk(fmt3(&m, shelf, "stopped"), false) < 3) SAY("nothing is kept of what stopped\n");
    if (!ends && walk(fmt3(&m, shelf, "stopped"), false) > 40) SAY("too much is kept of what stopped\n");
    close(fd);
    for (int i = 0; i < OTHERS; i++) close(others[i]);
    if (ends) {
        // The next one is started in its place, over the socket it left.
        pid = daemon_of(&m, path, shelf);
        nanosleep(&(struct timespec){.tv_nsec = 200000000}, NULL);
        fd = line_to(path);
        tell(fd, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"%s\",\"id\":\"next\"}\n", root)));
        if (until(&m, fd, "\"next\"", &last) != 1 || jot_find(last, "\"ok\":true") == SIZE_MAX) SAY("the next one does not go on: %.*s\n", TREE_T(last));
        if (halves(root)) SAY("half files are left\n");
        kill(pid, SIGTERM);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
        if (status) SAY("the next one ended with %d\n", status);
        close(fd);
    }
    walk(dir, true);
    mem_close(&m);
    printf("%d stopped, each told of; nobody else had it, and nothing is left%s\n", fell, ends ? " of a daemon that was killed" : "");
}
static void sweep(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    if (!mkdtemp(dir)) SAY("no folder\n");
    Mem m;
    size_t halves_ = 0;
    mem_open(&m);
    if (mkdir(fmt3(&m, dir, "a"), 0777)) SAY("no folder\n");
    const pid_t gone = fork();
    if (!gone) _exit(0);
    if (waitpid(gone, NULL, 0) != gone) SAY("no process\n");
    for (int i = 0; i < many; i++) {
        // Ours of a program that is gone, ours of one that is there, and what looks a little like it.
        const int k = i % 8, whose = i % 16 < 8 ? (int)gone : (int)getpid();
        const char *p = fmt3(&m, i % 3 ? dir : fmt3(&m, dir, "a"), jot_fmt(&m, k == 0 ? "x%d.png.tmp%d-3" : k == 1 ? ".x%d.png.%d-3.tmp" : k == 2 ? "x%d.star.part-%d-0" : k == 3 ? "x%d.tmp%d" : k == 4 ? "x%d.%d-3.tmp" : k == 5 ? ".x%d.png.%d-.tmp" : k == 6 ? "x%d.tmp%d-3.star" : "x%d.part-%d", i, whose));
        put(p, "x", 1);
        halves_ += k < 3 && whose == (int)gone;
    }
    const size_t swept = service_swept(&m, dir, 1, 0);
    if (swept != halves_ || walk(dir, false) != (size_t)many - halves_) SAY("%zu taken away of %zu, %zu left\n", swept, halves_, walk(dir, false));
    walk(dir, true);
    mem_close(&m);
    printf("%d files, %zu halves taken away\n", many, halves_);
}
/// Whoever reads what is asked is killed at it: the answer comes all the same, under its own id.
static void hunted(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Text last;
    uint32_t s = 5;
    size_t killed = 0;
    mem_open(&m);
    work_in(&m, dir);
    const char *path = fmt3(&m, dir, "run/a.sock");
    const pid_t pid = daemon_of(&m, path, fmt3(&m, dir, "shelf"));
    const int fd = line_to(path);
    for (int i = 0; i < many; i++) {
        Mem own;
        mem_open(&own);
        const char *id = jot_fmt(&own, "\"k%d.\"", i);
        if (i == 0) { tell(fd, jot_t("{\"op\":\"stats\",\"id\":\"first\"}\n")); until(&own, fd, "\"first\"", &last); }
        const Pids at = children(&own, pid);
        // A long line, so that it is read for a while.
        tell(fd, jot_t(jot_fmt(&own, "{\"op\":\"stats\",\"x\":\"%0400000d\",\"id\":%s}\n", 0, id)));
        nanosleep(&(struct timespec){.tv_nsec = (long)(next(&s) % 3000000)}, NULL);
        for (size_t k = 0; k < at.n; k++) killed += !kill(at.p[k], SIGKILL);
        // One answer for each: what comes first is it.
        const int n = until(&own, fd, "", &last);
        if (n != 1 || jot_find(last, id) == SIZE_MAX) SAY("answered without its id: %.*s\n", (int)(last.n < 300 ? last.n : 300), last.p);
        mem_close(&own);
    }
    tell(fd, jot_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"end\"}\n"));
    if (until(&m, fd, "\"end\"", &last) != 1) SAY("it does not say that it ends\n");
    int status = -1;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
    if (status) SAY("it ended with %d\n", status);
    close(fd);
    walk(dir, true);
    mem_close(&m);
    if (killed < (size_t)many / 4) SAY("%zu killed\n", killed);
    printf("%d lines answered under their own id, whoever was killed\n", many);
}
/// Many at once who ask how it stands: its numbers are put together by whoever asks.
typedef struct { const char *path; int many; } Tally;
static void *tallied(void *of) {
    const Tally *x = of;
    Mem m;
    Text last;
    mem_open(&m);
    const int fd = line_to(x->path);
    for (int i = 0; i < x->many; i++) {
        const char *id = jot_fmt(&m, "\"s%d.\"", i);
        tell(fd, jot_t(jot_fmt(&m, "{\"op\":\"stats\",\"id\":%s}\n", id)));
        if (until(&m, fd, id, &last) != 1) SAY("stats are not answered\n");
    }
    close(fd);
    mem_close(&m);
    return NULL;
}
static void tally(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Text last;
    mem_open(&m);
    work_in(&m, dir);
    const Tally x = {fmt3(&m, dir, "run/a.sock"), many};
    const pid_t pid = daemon_of(&m, x.path, fmt3(&m, dir, "shelf"));
    pthread_t t[6];
    for (int i = 0; i < 6; i++) if (pthread_create(&t[i], NULL, tallied, (void *)(uintptr_t)&x)) SAY("no thread\n");
    for (int i = 0; i < 6; i++) pthread_join(t[i], NULL);
    const int fd = line_to(x.path);
    tell(fd, jot_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"end\"}\n"));
    if (until(&m, fd, "\"end\"", &last) != 1) SAY("it does not say that it ends\n");
    int status = -1;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
    if (status) SAY("it ended with %d\n", status);
    close(fd);
    walk(dir, true);
    mem_close(&m);
    printf("%d times six asked at once\n", many);
}
/// What a call that was killed, or had no room left, leaves: nothing that the next one does not take away, and no folder half new.
static const Tree *left_ask(Service *v, Mem *m, const char *root, const char *ask) {
    JsonWrong w;
    return service_handle(v, m, jot_read(m, jot_t(jot_fmt(m, "{%s,\"root\":\"%s\"}", ask, root)), &w), -1);
}
static void left(void) {
    static const char ONE[] = "a = Asset(\"SM_One\")\na.box((.6, .4, .04), (0, 0, .02), \"Oak\")\na.done()\n", WIDE[] = "a = Asset(\"SM_One\")\na.box((.9, .4, .04), (0, 0, .02), \"Oak\")\na.done()\n";
    static const char EXPORT_[] = "\"op\":\"export\",\"recipe\":\"one.star\",\"dir\":\"out\"", BRIEF_[] = "\"op\":\"brief\",\"path\":\"one.star\",\"asset\":\"SM_One\",\"set\":{\"must\":[\"a flat top\"]}";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Wrong w;
    Bytes was = {0}, now = {0};
    mem_open(&m);
    const char *root = work_in(&m, dir), *recipe = fmt3(&m, root, "one.star"), *glb = fmt3(&m, root, "out/SM_One.glb"), *old = fmt3(&m, root, "out/SM_Old.glb"), *mine = fmt3(&m, root, "out/SM_Mine.glb");
    const pid_t gone = fork();
    if (!gone) _exit(0);
    if (waitpid(gone, NULL, 0) != gone) SAY("no process\n");
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    put(recipe, ONE, sizeof ONE - 1);
    const Tree *a = left_ask(v, &m, root, EXPORT_);
    if (!jot_yes(jot_get(a, "ok"))) SAY("%.*s\n", TREE_T(jot_text(&m, a, false)));
    // An export that ended with its manifest in place, before it took away what nobody makes any more. What it says nothing of stays.
    put(old, "old", 3);
    put(mine, "mine", 4);
    put(fmt3(&m, root, "out/.going.json"), "[\"SM_Old.glb\",\"SM_One.glb\",\"../crate.star\",7]", 45);
    a = left_ask(v, &m, root, EXPORT_);
    if (!jot_yes(jot_get(a, "ok"))) SAY("%.*s\n", TREE_T(jot_text(&m, a, false)));
    if (!access(old, F_OK) || !access(fmt3(&m, root, "out/.going.json"), F_OK)) SAY("what the last export had still to take away is there\n");
    if (access(mine, F_OK) || access(glb, F_OK) || access(fmt3(&m, root, "crate.star"), F_OK)) SAY("more was taken away than that\n");
    // Room for the model, none for the manifest: the folder stays that of the last export.
    a = NULL;
    JsonWrong jw;
    const char *place = fmt3(&m, root, "out/manifest.json");
    if (!file_load(&m, glb, 1 << 24, &was, &w) || !file_load(&m, place, 1 << 24, &now, &w)) SAY("%s\n", w.why);
    Tree *manifest = jot_read(&m, (Text){(const char *)now.p, now.n}, &jw), *other = jot_object(&m);
    jot_set(&m, other, "asset", jot_words(&m, jot_t("SM_Other")));
    jot_set(&m, other, "recipe", jot_words(&m, jot_t("other.star")));
    jot_set(&m, other, "note", jot_words(&m, jot_t(jot_fmt(&m, "%040000d", 0))));
    jot_push(&m, (Tree *)(uintptr_t)jot_get(manifest, "assets"), other);
    const Text big = jot_text(&m, manifest, true);
    put(place, big.p, big.n);
    put(recipe, WIDE, sizeof WIDE - 1);
    struct rlimit all, few;
    if (getrlimit(RLIMIT_FSIZE, &all)) SAY("no limits\n");
    few = all;
    few.rlim_cur = 30000;
    signal(SIGXFSZ, SIG_IGN);
    if (setrlimit(RLIMIT_FSIZE, &few)) SAY("no limits\n");
    a = left_ask(v, &m, root, EXPORT_);
    if (setrlimit(RLIMIT_FSIZE, &all)) SAY("no limits\n");
    now = (Bytes){0};
    if (jot_yes(jot_get(a, "ok"))) SAY("a manifest without room for it, and all is well\n");
    if (!file_load(&m, glb, 1 << 24, &now, &w)) SAY("%s\n", w.why);
    if (now.n != was.n || memcmp(now.p, was.p, was.n)) SAY("refused, and the model is a new one\n");
    a = left_ask(v, &m, root, EXPORT_);
    if (!jot_yes(jot_get(a, "ok"))) SAY("%.*s\n", TREE_T(jot_text(&m, a, false)));
    // A half of a program that is gone goes with the next write in its place; that of one that is there, and somebody else's file, stay.
    const char *half = jot_fmt(&m, "%s/art.brief.json.part-%d-0", root, (int)gone), *live = jot_fmt(&m, "%s/art.brief.json.part-%d-9999", root, (int)getpid()), *like = jot_fmt(&m, "%s/art.brief.json.part-%d", root, (int)gone);
    put(half, "x", 1);
    put(live, "x", 1);
    put(like, "x", 1);
    a = left_ask(v, &m, root, BRIEF_);
    if (!jot_yes(jot_get(a, "ok"))) SAY("%.*s\n", TREE_T(jot_text(&m, a, false)));
    if (!access(half, F_OK)) SAY("a dead program's half is there\n");
    if (access(live, F_OK) || access(like, F_OK)) SAY("another's file was taken away\n");
    // One that has ended and that nobody has waited for yet is as good as gone.
    const pid_t late = fork();
    if (!late) _exit(0);
    siginfo_t info;
    if (waitid(P_PID, (id_t)late, &info, WEXITED | WNOWAIT)) SAY("no process\n");
    half = jot_fmt(&m, "%s/art.brief.json.part-%d-0", root, (int)late);
    put(half, "x", 1);
    a = left_ask(v, &m, root, BRIEF_);
    if (!access(half, F_OK)) SAY("the half of one that nobody has waited for is there\n");
    waitpid(late, NULL, 0);
    // The film of a program that is gone.
    const char *film = jot_fmt(&m, "%s/.film-%d-abcdef.mp4", root, (int)gone), *ours = jot_fmt(&m, "%s/.film-%d-abcdef.mp4", root, (int)getpid());
    put(film, "x", 1);
    put(ours, "x", 1);
    if (service_swept(&m, root, 0, 0) != 1 || !access(film, F_OK) || access(ours, F_OK)) SAY("halves of films\n");
    // What one that made a call by itself says of it meanwhile, half written.
    const char *say = jot_fmt(&m, "%s/.relay-art/now.%d.json.tmp%d-3", root, (int)gone, (int)gone);
    put(say, "x", 1);
    ClientLocal *l = client_local(&m, v, root, jot_read(&m, jot_t("{\"op\":\"build\",\"path\":\"one.star\"}"), &jw));
    if (!l) SAY("no call to speak of\n");
    client_local_done(l);
    if (!access(say, F_OK)) SAY("what a dead program said of its call is there\n");
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("nothing left of what was ended");
}
/// Each is (what lies where, an ask): an answer comes, good or not, and none of them ends the program.
/// Two recipes put into one folder at once: its manifest holds what both did.
typedef struct { Service *s; const char *root; int which, round; } Into;
static void *into(void *of) {
    const Into *x = of;
    Mem m;
    JsonWrong w;
    mem_open(&m);
    const Tree *a = service_handle(x->s, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"into%d.star\",\"dir\":\"both%d\",\"root\":\"%s\"}", x->which, x->round, x->root)), &w), -1);
    if (!jot_yes(jot_get(a, "ok"))) SAY("%.*s\n", TREE_T(jot_text(&m, a, false)));
    mem_close(&m);
    return NULL;
}
static void together(Service *s, Mem *m, const char *root) {
    for (int i = 0; i < 2; i++) { const char *t = jot_fmt(m, "a = Asset(\"SM_Into%d\")\na.box((.6, .4, .04), (0, 0, .02), \"Oak\")\na.done()\n", i), *at = jot_fmt(m, "%s/into%d.star", root, i); put(at, t, strlen(t)); }
    // Whoever is at the folder is waited for.
    const char *why, *first = jot_fmt(m, "%s/both0/manifest.json", root);
    int held;
    pthread_t t[2];
    Into x[2] = {{s, root, 0, 0}, {s, root, 1, 0}};
    if (!folder_hold(m, root, "both0/manifest.json", &held, &why)) SAY("%s\n", why);
    for (int i = 0; i < 2; i++) if (pthread_create(&t[i], NULL, into, &x[i])) SAY("no thread\n");
    nanosleep(&(struct timespec){.tv_nsec = 700000000}, NULL);
    if (!access(first, F_OK)) SAY("an export into a folder that another is at\n");
    folder_let(held);
    for (int i = 0; i < 2; i++) pthread_join(t[i], NULL);
    Bytes b = {0}; Wrong no;
    if (!file_load(m, first, 1 << 20, &b, &no)) SAY("%s\n", no.why);
    for (int i = 0; i < 2; i++) if (jot_find((Text){(const char *)b.p, b.n}, jot_fmt(m, "SM_Into%d", i)) == SIZE_MAX) SAY("of two exports at once into a folder one is not in its manifest\n");
}
// ---- one at a time
typedef struct { Service *v; const char *said; bool ok; Text is; Mem m; } Asker;
static void *asker(void *of) {
    Asker *x = of;
    JsonWrong w;
    mem_open(&x->m);
    const Tree *a = service_handle(x->v, &x->m, jot_read(&x->m, jot_t(x->said), &w), -1);
    x->ok = jot_yes(jot_get(a, "ok"));
    x->is = jot_text(&x->m, a, false);
    return NULL;
}
/// Another has the folder and keeps it: `said` is told to end, and does so by itself.
static void waited(Service *v, Mem *m, const char *root, const char *folder, const char *said, const char *none) {
    const char *why;
    int held;
    pthread_t t;
    Asker x = {.v = v, .said = said};
    if (!folder_hold(m, root, jot_fmt(m, "%s/x", folder), &held, &why)) SAY("%s\n", why);
    if (pthread_create(&t, NULL, asker, &x)) SAY("no thread\n");
    nanosleep(&(struct timespec){.tv_nsec = 900000000}, NULL);
    const double begun = service_clock();
    service_end_of(v, m, root, "told to");
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += 20;
    if (pthread_timedjoin_np(t, NULL, &until)) SAY("%s: it waits for the folder, whoever tells it to end\n", said);
    folder_let(held);
    if (x.ok || jot_find(x.is, "told to") == SIZE_MAX) SAY("%s: it waited %.1f s and says %.*s\n", said, service_clock() - begun, TREE_T(x.is));
    if (!access(fmt3(m, root, none), F_OK)) SAY("%s is written, though another had the folder\n", none);
    mem_close(&x.m);
}
static void alone(int many) {
    enum { MANY = 16 };
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Wrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20, .left = lots});
    waited(v, &m, root, "one", jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"one\",\"root\":\"%s\"}", root), "one/manifest.json");
    waited(v, &m, root, ".relay-art/viewport", jot_fmt(&m, "{\"op\":\"show\",\"path\":\"crate.star\",\"root\":\"%s\"}", root), ".relay-art/viewport/state.json");
    // A program that makes a model of a picture, slowly, and writes down that it was asked.
    const char *gen = jot_fmt(&m, "echo x >> '%s/asked'\nhead -c 100 '%s/crate.glb' > \"$2\"\nsleep 1\ncp '%s/crate.glb' \"$2\"\n", root, root, root), *toml = jot_fmt(&m, "[generate]\ncommand = \"/bin/sh '%s/gen.sh' {picture} {out} {seed}\"\n", root);
    put(fmt3(&m, root, "gen.sh"), gen, strlen(gen));
    put(fmt3(&m, root, "art.toml"), toml, strlen(toml));
    put(fmt3(&m, root, "pot.png"), "x", 1);
    pthread_t t[MANY];
    Asker x[MANY];
    for (int i = 0; i < many; i++) {
        x[i] = (Asker){.v = v, .said = jot_fmt(&m, "{\"op\":\"adopt\",\"path\":\"pot.png\",\"tris\":300,\"recipe\":\"pot%d.star\",\"dir\":\"pot%d\",\"root\":\"%s\"}", i, i, root)};
        if (pthread_create(&t[i], NULL, asker, &x[i])) SAY("no thread\n");
    }
    for (int i = 0; i < many; i++) { pthread_join(t[i], NULL); if (!x[i].ok) SAY("of %d that want one model one has none: %.*s\n", many, TREE_T(x[i].is)); mem_close(&x[i].m); }
    Bytes b = {0}, whole_ = {0};
    if (!file_load(&m, fmt3(&m, root, "asked"), 1 << 20, &b, &w) || b.n != 2) SAY("%d at once want one model, and it is made %zu times\n", many, b.n / 2);
    if (!file_load(&m, fmt3(&m, root, "pot_1.glb"), 1 << 24, &b, &w) || !file_load(&m, fmt3(&m, root, "crate.glb"), 1 << 24, &whole_, &w) || b.n != whole_.n) SAY("the model is not whole\n");
    unlink(fmt3(&m, root, "art.toml"));
    // A name that leads round to itself: it is there, and nobody can open it. To take it for none is to write over it, or to pass by rules nobody asked for.
    static const struct { const char *file, *ask; } SHUT[] = {
        {"shut/manifest.json", "\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"shut\""}, {"art.brief.json", "\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"shut\""},
        {"art.toml", "\"op\":\"build\",\"recipe\":\"crate.star\""}, {".relay-art/accepted.json", "\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"shut\""},
    };
    if (mkdir(fmt3(&m, root, "shut"), 0777)) SAY("no folder\n");
    for (size_t i = 0; i < sizeof SHUT / sizeof *SHUT; i++) {
        const char *at = fmt3(&m, root, SHUT[i].file), *name = strrchr(at, '/') + 1;
        char to[64];
        if (symlink(name, at)) SAY("no link\n");
        Asker y = {.v = v, .said = jot_fmt(&m, "{%s,\"root\":\"%s\"}", SHUT[i].ask, root)};
        asker(&y);
        // The last is written after all else, whose files are there by then.
        if ((i < 3 && y.ok) || jot_find(y.is, name) == SIZE_MAX) SAY("%s cannot be opened, and that is not told: %.*s\n", SHUT[i].file, TREE_T(y.is));
        if (readlink(at, to, sizeof to) != (ssize_t)strlen(name)) SAY("%s was written over\n", SHUT[i].file);
        if (i < 3 && walk(fmt3(&m, root, "shut"), false) != (i == 0)) SAY("%s: something was written all the same\n", SHUT[i].file);
        mem_close(&y.m);
        unlink(at);
    }
    service_close(v);
    // Three stuffs, of which the last alone is worn, and a part with none.
    static const char JS[] = "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],\"materials\":[{\"name\":\"A\"},{\"name\":\"B\"},{\"name\":\"C\"}],\"meshes\":[{\"primitives\":[{\"material\":2,\"attributes\":{\"POSITION\":0}},{\"attributes\":{\"POSITION\":0}}]}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],\"buffers\":[{\"byteLength\":36}]}";
    const float at[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint32_t n = (uint32_t)(sizeof JS - 1), pad = (4 - n % 4) % 4, head[] = {0x46546C67, 2, 28 + n + pad + 36, n + pad, 0x4E4F534A}, bin[] = {36, 0x004E4942};
    Bytes out = {0};
    bytes_put(&m, &out, head, sizeof head); bytes_put(&m, &out, JS, n); bytes_put(&m, &out, "   ", pad); bytes_put(&m, &out, bin, sizeof bin); bytes_put(&m, &out, at, sizeof at);
    put(fmt3(&m, root, "stuffs.glb"), out.p, out.n);
    MakeTool *tool = make_open(&(MakeSet){.threads = 1});
    Duty a = {.m = &m, .root = root, .tool = tool, .req = jot_object(&m)};
    Made made;
    Words only = {0};
    PUSH(&m, only, "all");
    if (!duty_probe_made(&a, "stuffs.glb", &only, &made) || made.ones.n != 1) SAY("the file is not read\n");
    const Built *is = made.ones.p[0].built;
    const Layer *l = mesh_layer(&is->mesh, "mat");
    if (is->mats.n != 1 || strcmp(is->mats.p[0], "C") || !l || l->data.u32.n != 2 || l->data.u32.p[0] != 0 || l->data.u32.p[1] != 1) SAY("its stuffs are counted otherwise than they are named: %zu names, a face is of number %u, one with none %u\n", is->mats.n, l ? l->data.u32.p[0] : 0, l ? l->data.u32.p[1] : 0);
    make_close(tool);
    walk(dir, true);
    mem_close(&m);
    printf("%d at once, one after another where they must be\n", many);
}
static void starts(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Text last;
    mem_open(&m);
    if (!mkdtemp(dir)) SAY("no folder\n");
    const char *path = fmt3(&m, dir, "run/a.sock");
    for (int round_ = 0; round_ < 12; round_++) {
        LIST(pid_t, Ones);
        Ones all = {0};
        int go[2], status;
        if (pipe(go)) SAY("no pipe\n");
        // One that was killed left its socket there.
        for (int i = 0; i < many; i++) {
            fflush(stdout);
            const pid_t p = fork();
            if (!p) {
                char c;
                prctl(PR_SET_PDEATHSIG, SIGKILL);
                close(go[1]);
                (void)!read(go[0], &c, 1);
                nanosleep(&(struct timespec){.tv_nsec = i * 17 % 16 * 20000}, NULL);
                serve_start(&m, &(ServeSet){.socket = path, .idle = 60., .program = OURS, .left = lots});
                _exit(3);
            }
            PUSH(&m, all, p);
        }
        close(go[0]);
        close(go[1]);
        nanosleep(&(struct timespec){.tv_nsec = 300000000}, NULL);
        size_t left = 0;
        for (size_t i = 0; i < all.n; i++) if (!waitpid(all.p[i], &status, WNOHANG)) all.p[left++] = all.p[i];
        const int fd = line_to(path);
        tell(fd, jot_t("{\"op\":\"ping\",\"id\":\"p\"}\n"));
        if (until(&m, fd, "\"p\"", &last) != 1) SAY("nobody answers\n");
        if (left != 1) SAY("%d started at once, and %zu serve, all but one where nobody finds them\n", many, left);
        close(fd);
        kill(all.p[0], round_ % 2 ? SIGTERM : SIGKILL);
        while (waitpid(all.p[0], &status, 0) < 0 && errno == EINTR) { }
        if ((access(path, F_OK) == 0) == (round_ % 2 != 0)) SAY("its socket is %s\n", round_ % 2 ? "left there" : "gone, and it was killed");
    }
    walk(dir, true);
    mem_close(&m);
    printf("%d started at once, one of them serves\n", many);
}
/// This very program under another name, as the one a new build takes the place of.
static void copied(Mem *m, const char *to) {
    Bytes b = {0};
    Wrong w;
    const char *beside = jot_fmt(m, "%s.new", to);
    if (!file_load(m, "/proc/self/exe", (size_t)1 << 30, &b, &w)) SAY("%s\n", w.why);
    put(beside, b.p, b.n);
    if (chmod(beside, 0755) || rename(beside, to)) SAY("no program at %s\n", to);
}
static pid_t serving(const char *program, const char *path, const char *shelf) {
    fflush(stdout);
    const pid_t p = fork();
    if (!p) { prctl(PR_SET_PDEATHSIG, SIGKILL); execl(program, program, "serves", path, shelf, (char *)NULL); _exit(4); }
    return p;
}
/// Until the daemon is at the call of which `what` is a word (asked on the line `by`), or has answered it on `line`.
static void at_work(Mem *m, int by, int line, const char *what) {
    Text last;
    for (double since_ = service_clock(); !poll(&(struct pollfd){.fd = line, .events = POLLIN}, 1, 0);) {
        tell(by, jot_t("{\"op\":\"stats\",\"id\":\"q\"}\n"));
        if (until(m, by, "\"q\"", &last) != 1) SAY("nobody answers\n");
        if (jot_find(last, what) != SIZE_MAX) break;
        if (service_clock() - since_ > 60.) SAY("it never comes to it: %.*s\n", TREE_T(last));
        nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
    }
}
/// Who asks on and on keeps no daemon whose program was replaced: what it took it answers, who comes after finds the next one, and it ends.
static void follows(int many) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    int status;
    mem_open(&m);
    const char *root = work_in(&m, dir), *path = fmt3(&m, dir, "run/a.sock"), *shelf = fmt3(&m, dir, "shelf"), *program = fmt3(&m, dir, "program");
    size_t answered = 0;
    for (int round_ = 0; round_ < many; round_++) {
        copied(&m, program);
        const pid_t was = serving(program, path, shelf);
        const int idle = line_to(path);
        int fd = line_to(path);
        double begun = service_clock();
        bool new_ = false;
        for (int k = 0;; k++) {
            Mem own;
            Text last;
            mem_open(&own);
            if (k == 2 && round_ % 2) copied(&own, program);
            if (k == 2 && !(round_ % 2)) {
                // Told to stop by one folder while another waits: the same.
                const int busy = line_to(path), by = line_to(path);
                tell(busy, jot_t(jot_fmt(&own, "{\"op\":\"build\",\"recipe\":\"egg.star\",\"root\":\"%s\",\"id\":\"b\"}\n", root)));
                // Not before it is at that build, or is done with it: by the clock alone a slow machine had not heard of it yet.
                at_work(&own, by, busy, "egg");
                tell(by, jot_t("{\"op\":\"shutdown\",\"root\":\"/another\",\"id\":\"s\"}\n"));
                if (until(&own, by, "\"s\"", &last) != 1) SAY("stop is not answered\n");
                if (until(&own, busy, "\"b\"", &last) != 1) SAY("one that waited was let down\n");
                close(busy);
                close(by);
            }
            const Text q = jot_t(jot_fmt(&own, "{\"op\":\"build\",\"recipe\":\"crate.star\",\"root\":\"%s\",\"id\":\"n%d\"}\n", root, k));
            const bool taken = send(fd, q.p, q.n, MSG_NOSIGNAL) == (ssize_t)q.n;
            last = jot_t("nothing");
            const int which = taken ? until(&own, fd, jot_fmt(&own, "\"n%d\"", k), &last) : 1;
            if (which != 1) SAY("it took ask %d of round %d after %.1f s and did not answer it: %s, last came %.*s\n", k, round_, service_clock() - begun, which < 0 ? "the line was closed" : jot_fmt(&own, "%d answers", which), TREE_T(last));
            mem_close(&own);
            answered += taken;
            if (!taken) { new_ = true; break; }
            if (service_clock() - begun > 20.) break;
        }
        if (answered < 2) SAY("it answers nothing\n");
        if (!new_) SAY("asked on and on, the one whose program was %s stays\n", round_ % 2 ? "replaced" : "to stop");
        // Nor does one who only holds a line; and at the same place another serves.
        if (send(idle, "\n", 1, MSG_NOSIGNAL) == 1) SAY("a line on which nobody hears says nothing of it\n");
        const pid_t next_ = serving(program, path, shelf);
        close(fd);
        fd = line_to(path);
        Text last;
        tell(fd, jot_t("{\"op\":\"ping\",\"id\":\"p\"}\n"));
        if (until(&m, fd, "\"p\"", &last) != 1 || jot_find(last, jot_fmt(&m, "\"pid\":%ld,", (long)next_)) == SIZE_MAX) SAY("the next one does not serve: %.*s\n", TREE_T(last));
        begun = service_clock();
        while (!waitpid(was, &status, WNOHANG)) { if (service_clock() - begun > 20.) SAY("the one before does not end\n"); nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL); }
        if (access(path, F_OK)) SAY("it took the next one's socket away\n");
        // And who is ended with it is told so under the id he asked under: of several on one line he knows which.
        const int by = line_to(path);
        tell(fd, jot_t(jot_fmt(&m, "{\"op\":\"effect\",\"kind\":\"smoke\",\"out\":\"fx/s.png\",\"frames\":64,\"size\":2048,\"root\":\"%s\",\"id\":\"x\"}\n", root)));
        at_work(&m, by, fd, "effect");
        tell(by, jot_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"e\"}\n"));
        if (until(&m, fd, "\"ended\"", &last) != 1 || jot_find(last, "\"id\":\"x\"") == SIZE_MAX) SAY("who was ended is not told under which id: %.*s\n", TREE_T(last));
        close(by);
        kill(next_, SIGTERM);
        while (waitpid(next_, &status, 0) < 0 && errno == EINTR) { }
        close(fd);
        close(idle);
    }
    walk(dir, true);
    mem_close(&m);
    printf("the next one is found while the one before is asked on and on\n");
}
/// The daemon is everybody's, whoever happened to start it: one agent's end was every other's.
static void outlives(void) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    int in[2], out[2], status;
    Mem m;
    Text last;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    setenv("XDG_RUNTIME_DIR", fmt3(&m, dir, "run"), 1);
    setenv("XDG_CACHE_HOME", fmt3(&m, dir, "cache"), 1);
    if (pipe2(in, O_CLOEXEC) || pipe2(out, O_CLOEXEC)) SAY("no pipe\n");
    fflush(stdout);
    const pid_t agent = fork();
    if (!agent) { dup2(in[0], 0); dup2(out[1], 1); execl("/proc/self/exe", "relay-art", "session", root, (char *)NULL); _exit(4); }
    close(in[0]);
    close(out[1]);
    const char *q = jot_fmt(&m, "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-06-18\"}}\n{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"art_build\",\"arguments\":{\"recipe\":\"crate.star\"}}}\n");
    if (write(in[1], q, strlen(q)) != (ssize_t)strlen(q)) SAY("nobody hears the agent\n");
    char c;
    for (int lines = 0; lines < 2;) { const ssize_t k = read(out[0], &c, 1); if (k <= 0) SAY("the agent gets no answer\n"); lines += c == '\n'; }
    const int fd = line_to(serve_socket(&m));
    tell(fd, jot_t(jot_fmt(&m, "{\"op\":\"effect\",\"kind\":\"smoke\",\"out\":\"fx/s.png\",\"frames\":8,\"size\":512,\"root\":\"%s\",\"id\":\"x\"}\n", root)));
    nanosleep(&(struct timespec){.tv_nsec = 100000000}, NULL);
    kill(agent, SIGKILL);
    while (waitpid(agent, &status, 0) < 0 && errno == EINTR) { }
    if (until(&m, fd, "\"x\"", &last) != 1 || jot_find(last, "\"ok\":true") == SIZE_MAX) SAY("another's call went with the agent that had started the daemon\n");
    tell(fd, jot_t("{\"op\":\"shutdown\",\"force\":true,\"id\":\"e\"}\n"));
    if (until(&m, fd, "\"e\"", &last) != 1) SAY("it does not end\n");
    close(fd);
    close(in[1]);
    close(out[0]);
    walk(dir, true);
    mem_close(&m);
    printf("the daemon outlives who started it\n");
}
/// What takes seconds and is asked again by another process, under another name: the same to the byte, and from the shelf. What was changed is asked anew.
static void again(void) {
    static const char HEAP[] = "a = Asset(\"SM_Cube\")\na.box((.3, .3, .3), at=(0, 0, .15), mat=\"Oak\")\nb = a.done()\nfor i in range(60):\n    put(b, (i %% 6 * .5, i // 6 * .5, 0))\nput(b, (0, 0, %s))\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Bytes was[2] = {{0}};
    Text held[4];
    Wrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir), *shelf = fmt3(&m, dir, "shelf");
    for (int i = 0; i < 4; i++) {
        Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = shelf, .keep = 1 << 20});
        if (i < 2) {
            adopting(v, &m, root, jot_fmt(&m, "\"op\":\"effect\",\"kind\":\"smoke\",\"out\":\"fx/s%d.png\",\"frames\":8,\"size\":256", i), NULL);
            if (!file_load(&m, jot_fmt(&m, "%s/fx/s%d.png", root, i), 1 << 24, &was[i], &w)) SAY("%s\n", w.why);
        }
        const char *text = jot_fmt(&m, HEAP, i % 2 ? "3" : "0.3");
        put(fmt3(&m, root, "heap.star"), text, strlen(text));
        held[i] = jot_text(&m, jot_get(adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"heap.star\",\"q\":{\"physics\":true,\"seconds\":30}", NULL), "physics"), false);
        service_close(v);
    }
    if (walk(fmt3(&m, shelf, "sheet"), false) != 1) SAY("a sheet of smoke is not kept, or twice\n");
    if (was[0].n != was[1].n || memcmp(was[0].p, was[1].p, was[0].n)) SAY("smoke asked for again is another\n");
    if (!jot_alike(held[0], held[2]) || !jot_alike(held[1], held[3])) SAY("whether it holds is another the second time: %.*s\n%.*s\n", TREE_T(held[0]), TREE_T(held[2]));
    if (jot_alike(held[0], held[1])) SAY("one was put two metres up, and it is said to hold as before\n");
    // What the window draws and lies there cut short is written once more, and not refused each time from then on.
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = shelf, .keep = 1 << 20});
    Bytes b = {0};
    Text file;
    adopting(v, &m, root, "\"op\":\"show\",\"path\":\"crate.star\"", NULL);
    if (!file_load(&m, fmt3(&m, root, ".relay-art/viewport/state.json"), 1 << 20, &b, &w)) SAY("%s\n", w.why);
    JsonWrong bad;
    const Tree *steps = jot_get(jot_read(&m, (Text){(const char *)b.p, b.n}, &bad), "steps");
    if (!steps->n || !jot_word(jot_get(steps->p[steps->n - 1].is, "file"), &file)) SAY("nothing is shown\n");
    const char *path = jot_fmt(&m, "%s/.relay-art/viewport/%.*s", root, TREE_T(file));
    if (!file_load(&m, path, 1 << 24, &was[0], &w)) SAY("%s\n", w.why);
    put(path, was[0].p, was[0].n / 2);
    adopting(v, &m, root, "\"op\":\"show\",\"path\":\"crate.star\"", NULL);
    if (!file_load(&m, path, 1 << 24, &was[1], &w) || was[0].n != was[1].n || memcmp(was[0].p, was[1].p, was[0].n)) SAY("what is shown stays cut short\n");
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("asked again, the same\n");
}
static void rests(void) {
    static const char OF[] = "a = Asset(\"SM_Pot\")\na.add(solid.box((.4, .3, .3), bev=.02), \"Oak\")\na.texture({\"Oak\": tex.like(\"wood\", kind=\"oak\", wear=.4)}, size=1024)\na.done()\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 28});
    put(fmt3(&m, root, "pot.star"), OF, sizeof OF - 1);
    const Tree *ask = jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"build\",\"recipe\":\"pot.star\",\"root\":\"%s\"}", root)), &w);
    Text said[2];
    size_t held[2];
    for (int i = 0; i < 2; i++) {
        Mem own;
        mem_open(&own);
        Tree *a = service_handle(v, &own, ask, -1);
        if (!jot_yes(jot_get(a, "ok"))) SAY("not made: %.*s\n", TREE_T(jot_text(&m, a, false)));
        // How long it took is another each time.
        static const char *const TIMES[] = {"ms", "eval_ms", "took_s", "cached"};
        for (size_t k = 0; k < sizeof TIMES / sizeof *TIMES; k++) jot_drop(a, TIMES[k]);
        const Tree *assets = jot_get(a, "assets");
        for (size_t k = 0; assets->kind == JSON_LIST && k < assets->n; k++) for (size_t j = 0; j < sizeof TIMES / sizeof *TIMES; j++) jot_drop(assets->p[k].is, TIMES[j]);
        said[i] = jot_text(&m, a, false);
        mem_close(&own);
        mem_most();
        held[0] = mem_most();
        service_light(v, true);
        mem_most();
        held[1] = mem_most();
        if (held[1] > held[0] / 2) SAY("of %zu bytes that are held for the next call %zu are left\n", held[0], held[1]);
    }
    if (said[0].n != said[1].n || memcmp(said[0].p, said[1].p, said[0].n)) SAY("made again it is another:\n%.*s\n%.*s\n", TREE_T(said[0]), TREE_T(said[1]));
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("nothing is held, and the same is made\n");
}
/// A process nobody has asked for a while goes, the last one too, and whoever asks next gets the same answer of another.
static void idles(void) {
    char dir[] = "/tmp/art-service-XXXXXX";
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Guard *g = guard_open(&(GuardSet){.program = OURS, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20, .most = 1, .idle = .2});
    Text was = {"", 0};
    for (int i = 0; i < 3; i++) {
        const char *ask = jot_fmt(&m, "{\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"size\":\"SM_Crate\"},\"root\":\"%s\",\"id\":1}", root);
        const int line = guard_file(ask, strlen(ask));
        GuardSaid said;
        guard_ask(g, &m, line, true, -1, &said);
        close(line);
        Bytes b = {0};
        if (said.fd >= 0) { struct stat s; if (fstat(said.fd, &s)) SAY("no answer\n"); SIZED(&m, b, (size_t)s.st_size); if (pread(said.fd, b.p, b.n, 0) != (ssize_t)b.n) SAY("half an answer\n"); close(said.fd); }
        const Text is = said.fd >= 0 ? (Text){(const char *)b.p, b.n} : said.text;
        JsonWrong w;
        Tree *a = jot_read(&m, is, &w);
        jot_drop(a, "ms");
        jot_drop(a, "cached");
        const Text now = jot_text(&m, a, false);
        if (i && !jot_alike(was, now)) SAY("asked again it is another:\n%.*s\n%.*s\n", TREE_T(was), TREE_T(now));
        was = now;
        guard_tend(g);
        siginfo_t i_ = {0};
        if (waitid(P_ALL, 0, &i_, WEXITED | WNOHANG | WNOWAIT) < 0) SAY("it is gone at once\n");
        nanosleep(&(struct timespec){.tv_nsec = 400000000}, NULL);
        guard_tend(g);
        if (waitpid(-1, NULL, WNOHANG) >= 0 || errno != ECHILD) SAY("one that nobody asks stays\n");
    }
    guard_close(g);
    walk(dir, true);
    mem_close(&m);
    printf("nobody asks, and nothing is held\n");
}
static void own(unsigned threads) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    Bytes b = {0}, first = {0};
    Wrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    static const char *const SAID = "a = Asset(\"SM_Own\")\na.add(solid.box((.4, .3, .%d), at=(0, 0, .2)).bevel(.02), \"A\")\na.add(solid.ball(.05, at=(0, 0, .5)), \"B\")\na.texture({\"A\": tex.own(\"w/paint.npz\"), \"B\": tex.like(\"iron\")}, size=256)\na.done()\n";
    for (int i = 2; i < 4; i++) { const char *is = jot_fmt(&m, SAID, i); put(fmt3(&m, root, i > 2 ? "other.star" : "own.star"), is, strlen(is)); }
    // Before there is a paint: what it is to be painted on.
    adopting(v, &m, root, "\"op\":\"build\",\"recipe\":\"own.star\"", "w/paint.npz");
    adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"own.star\",\"q\":{\"texels\":\"SM_Own\",\"to\":\"../t.npz\"}", "outside");
    adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"own.star\",\"q\":{\"texels\":\"SM_Owl\"}", "SM_Own");
    adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"crate.star\",\"q\":{\"texels\":\"SM_Crate\"}", "no texture()");
    adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"own.star\",\"q\":{\"texels\":\"SM_Own\"}", NULL);
    if (!file_load(&m, fmt3(&m, root, "w/texels.npz"), 1 << 24, &b, &w)) SAY("no texels: %s\n", w.why);
    static const char *const NEED[] = {"tri", "uv", "position", "normal", "part", "material"};
    ImportArrays of = {0};
    Why why = import_arrays(&m, b.p, b.n, NEED, 6, &of);
    if (why || of.n != 6) SAY("the texels %s\n", why ? why : "are not six arrays");
    const ImportArray *p = &of.p[2], *n = &of.p[3], *part = &of.p[4], *mat = &of.p[5];
    if (strcmp(p->name, "position") || strcmp(mat->name, "material") || p->rows != 256 || p->deep != 256) SAY("other arrays than were asked for\n");
    // Hair by a maker's own numbers, combed on a prop.
    static const float FLAT[4][3] = {{-.2f, -.15f, .1f}, {.2f, -.15f, .1f}, {.2f, .15f, .1f}, {-.2f, .15f, .1f}}, LIE[4][3] = {{0.f, 1.f, .4f}, {0.f, 1.f, .4f}, {0.f, 1.f, .4f}, {1.f, 0.f, .4f}}, LONG[4] = {.02f, .02f, .04f, .04f},
        TIPS[4][3] = {{.8f, .5f, .2f}, {.9f, .9f, .9f}, {.9f, .9f, .9f}, {.8f, .5f, .2f}};
    static const uint32_t TWO[2][3] = {{0, 1, 2}, {0, 2, 3}};
    const ImportArray coat[] = {{.name = "v", .p = (const uint8_t *)FLAT, .rows = 4, .deep = 1, .each = 3, .kind = 'f', .size = 4}, {.name = "f", .p = (const uint8_t *)TWO, .rows = 2, .deep = 1, .each = 3, .kind = 'u', .size = 4},
        {.name = "length", .p = (const uint8_t *)LONG, .rows = 4, .deep = 1, .each = 1, .kind = 'f', .size = 4}, {.name = "lie", .p = (const uint8_t *)LIE, .rows = 4, .deep = 1, .each = 3, .kind = 'f', .size = 4}, {.name = "tip", .p = (const uint8_t *)TIPS, .rows = 4, .deep = 1, .each = 3, .kind = 'f', .size = 4}};
    const Bytes hair = import_npz_of(&m, coat, 5), plain = import_npz_of(&m, coat, 4), bald = import_npz_of(&m, coat, 2);
    static const char *const RUG = "b = solid.box((.4, .3, .01), at=(0, 0, .095))\na = Asset(\"SM_Rug\")\na.add(b, \"Hide\")\na.add(b.comb(\"fur\", skin=\"w/coat.npz\", tris=2000), \"Fur\")\na.done()\n";
    put(fmt3(&m, root, "w/coat.npz"), hair.p, hair.n);
    put(fmt3(&m, root, "rug.star"), RUG, strlen(RUG));
    adopting(v, &m, root, "\"op\":\"build\",\"recipe\":\"rug.star\"", NULL);
    // Its file has two colours, so its material has a second one; one without colours has none.
    for (int k = 0; k < 2; k++) {
        Bytes rug = {0};
        Wrong no;
        if (k) put(fmt3(&m, root, "w/coat.npz"), plain.p, plain.n);
        adopting(v, &m, root, "\"op\":\"export\",\"recipe\":\"rug.star\",\"dir\":\"rug\"", NULL);
        if (!file_load(&m, fmt3(&m, root, "rug/SM_Rug.glb"), 1 << 24, &rug, &no)) SAY("no rug came out: %s\n", no.why);
        if ((jot_find((Text){(const char *)rug.p, rug.n}, "\"other\":[") != SIZE_MAX) != !k) SAY("the colours of combed hair's file: %s\n", k ? "one that is not there" : "not worn");
    }
    put(fmt3(&m, root, "w/coat.npz"), bald.p, bald.n);
    adopting(v, &m, root, "\"op\":\"build\",\"recipe\":\"rug.star\"", "coat.npz");
    size_t on[3] = {0};
    static uint8_t color[256][256][3];
    for (size_t y = 0; y < 256; y++) for (size_t x = 0; x < 256; x++) {
        const double is = import_at(mat, y, x, 0), z = import_at(p, y, x, 2);
        color[y][x][1] = z > .2 ? 200 : 20;
        if (is < 0.) { on[2]++; continue; }
        const double l = hypot(hypot(import_at(n, y, x, 0), import_at(n, y, x, 1)), import_at(n, y, x, 2)), r = hypot(hypot(import_at(p, y, x, 0), import_at(p, y, x, 1)), z - .5);
        // A pixel that only touches a face lies a little beside it.
        if (is > 1. || import_at(part, y, x, 0) != is || fabs(l - 1.) > .01 || (is > 0. ? fabs(r - .05) > .006 : z > .306 || z < .094)) SAY("the surface at %zu, %zu is not where it is: material %g, part %g, normal %g long, %g from the ball, %g high\n", x, y, is, import_at(part, y, x, 0), l, r, z);
        on[(size_t)is]++;
    }
    if (on[0] < 5000 || on[1] < 500 || !on[2]) SAY("%zu, %zu and %zu pixels\n", on[0], on[1], on[2]);
    for (int k = 0; k < 2; k++) {
        const ImportArray to[] = {of.p[0], of.p[1], {.name = "color", .p = (const uint8_t *)color, .rows = 256, .deep = 256, .each = 3, .kind = 'u', .size = 1}};
        const Bytes npz = import_npz_of(&m, to, 3);
        put(fmt3(&m, root, "w/paint.npz"), npz.p, npz.n);
        adopting(v, &m, root, "\"op\":\"view\",\"recipe\":\"own.star\",\"asset\":\"SM_Own\",\"overlay\":\"color\",\"size\":64", NULL);
        const Tree *a = adopting(v, &m, root, "\"op\":\"export\",\"recipe\":\"own.star\",\"dir\":\"out\"", NULL);
        if (!a || !file_load(&m, fmt3(&m, root, "out/SM_Own.glb"), 1 << 24, k ? &b : &first, &w)) SAY("nothing came out\n");
        for (size_t i = 0; i < sizeof color; i += 3) (&color[0][0][0])[i] = 220;
    }
    if (b.n == first.n && !memcmp(b.p, first.p, b.n)) SAY("another paint by the same name is not seen\n");
    adopting(v, &m, root, "\"op\":\"build\",\"recipe\":\"other.star\"", "painted on another shape");
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("own paint: on %zu pixels\n", on[0]);
}
/// A light file held to its heavy one: nothing where it is right, by name where it is not, and refused with a reason where it cannot be.
static void onto(unsigned threads) {
    static const char IS[] = "def box(name, at, bev=0, deep=.4, high=[], size=0):\n"
        "    a = Asset(name)\n    a.add(solid.box((.4, deep, .2), at=at, bev=bev, seg=4), \"Body\")\n"
        "    if size: a.texture({\"Body\": tex.layer(color=\"grey\", rough=.6)}, size=size, grain=0, high=high)\n    a.done()\n"
        "box(\"SM_Low\", (0, 0, .1), high=[(solid.box((.4, .4, .2), at=(0, 0, .1), bev=.02, seg=4), \"Body\")], size=256)\n"
        "box(\"SM_Plain\", (0, 0, .1), size=64)\nbox(\"SM_High\", (0, 0, .1), bev=.02)\nbox(\"SM_Far\", (3, 0, .1), bev=.02)\nbox(\"SM_Part\", (0, .1, .1), bev=.02, deep=.2)\nbox(\"SM_Rest\", (0, -.1, .1), bev=.02, deep=.2)\n";
    static const struct { const char *path, *more, *says, *not_, *wrong; } ASK[] = {
        {"out/SM_Low.glb", "\"high\":\"out/SM_High.glb\"", "its normal picture of 256 held to", "bake_", NULL},
        {"out/SM_Low.glb", "\"high\":\"out/SM_High.glb\",\"px\":128", "as a picture of 128 would be", "bake_miss", NULL},
        {"out/SM_Plain.glb", "\"high\":\"out/SM_High.glb\"", "normal_flat", "bake_", NULL},
        {"out/SM_Low.glb", "\"high\":\"out/SM_Far.glb\"", "bake_apart", "held to", NULL},
        {"out/SM_Low.glb", "\"high\":[\"out/SM_Part.glb\"]", "not judged", "bake_apart", NULL},
        {"out/SM_Low.glb", "\"high\":[\"out/SM_Part.glb\",\"out/SM_Rest.glb\"]", "held to", "not judged", NULL},
        {"out/SM_High.glb", "\"high\":\"out/SM_High.glb\"", "so it is a tile", "bake_", NULL},
        {"out/SM_Low.glb", "\"high\":\"out/none.glb\"", NULL, NULL, "none.glb"},
        {"out/SM_Low.glb", "\"high\":\"two.star\"", NULL, NULL, "two.star"},
        {"out/SM_Low.glb", "\"high\":5", NULL, NULL, "a heavy model's file"},
        {"out/SM_Low.glb", "\"high\":[]", NULL, NULL, "no heavy model"},
        {"out/SM_Low.glb", "\"high\":\"out/SM_High.glb\",\"px\":9000", NULL, NULL, "16 to 8192"},
        {"two.star", "\"high\":\"out/SM_High.glb\"", NULL, NULL, "a model's file"}};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    put(fmt3(&m, root, "two.star"), IS, sizeof IS - 1);
    adopting(v, &m, root, "\"op\":\"export\",\"recipe\":\"two.star\",\"dir\":\"out\"", NULL);
    for (size_t i = 0; i < sizeof ASK / sizeof *ASK; i++) {
        const Tree *a = adopting(v, &m, root, jot_fmt(&m, "\"op\":\"check\",\"path\":\"%s\",%s", ASK[i].path, ASK[i].more), ASK[i].wrong);
        if (ASK[i].wrong) continue;
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (!strstr(said, ASK[i].says) || (ASK[i].not_ && strstr(said, ASK[i].not_))) SAY("%s: %s\n", ASK[i].more, said);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("a light file is held to its heavy one");
}
static void clay(unsigned threads) {
    static const struct { const char *tris; bool few; } OF[] = {{"tris=300", true}, {"tris=20000", false}};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        // An eye on it: a crease that is meant.
        const char *is = jot_fmt(&m, "a = Asset(\"SM_Clay\")\na.add(solid.clay(fine=.006).ball((0, 0, .2), .2).ball((0, -.19, .25), .04, join=0), \"Clay\")\na.done(%s)\n", OF[i].tris);
        JsonWrong w;
        put(fmt3(&m, root, "clay.star"), is, strlen(is));
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"build\",\"recipe\":\"clay.star\",\"root\":\"%s\"}", root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (!jot_yes(jot_get(a, "ok")) || !strstr(said, "are few for this clay") != !OF[i].few || !strstr(said, "done(tris=") != !OF[i].few || strstr(said, "seg=")) SAY("clay with %s: %s\n", OF[i].tris, said);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("clay: told of its triangles where they are few");
}
/// Glass whose clearness is painted, a part with its own hard edges, detail baked on beside another part, and what an asset is made of, summed.
static bool holds(const Bytes *b, const char *is) { const size_t n = strlen(is); for (size_t i = 0; i + n <= b->n; i++) if (!memcmp(b->p + i, is, n)) return true; return false; }
static void eyes(void) {
    static const char IS[] = "def eye(name, **more):\n    a = Asset(name)\n    a.eye(\"cat\", at=(.02, 0, 0), px=64, **more)\n    a.done(collide=\"none\")\neye(\"SM_Fine\")\neye(\"SM_Few\", round=16)\neye(\"SM_Two\", both=True)\n";
    static const struct { const char *name; uint64_t tris; } OF[] = {{"SM_Fine", 1720}, {"SM_Few", 464}, {"SM_Two", 3440}};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 24});
    put(fmt3(&m, root, "eyes.star"), IS, sizeof IS - 1);
    adopting(v, &m, root, "\"op\":\"export\",\"recipe\":\"eyes.star\",\"dir\":\"out\"", NULL);
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        Bytes b = {0};
        Wrong w;
        Glb g;
        if (!file_load(&m, jot_fmt(&m, "%s/out/%s.glb", root, OF[i].name), 1 << 24, &b, &w) || !glb_read(&m, b.p, b.n, true, DECODE_PNG, &g, &w)) SAY("%s: %s\n", OF[i].name, w.why);
        const Json *parts = json_get(json_at(json_get(&g.json, "meshes"), 0), "primitives");
        uint64_t corners = 0;
        for (size_t k = 0; k < parts->n; k++) { uint64_t at = 0, n = 0; (void)json_u64(json_get(json_at(parts, k), "indices"), &at); (void)json_u64(json_get(json_at(json_get(&g.json, "accessors"), (size_t)at), "count"), &n); corners += n; }
        if (parts->n != 2 || corners != OF[i].tris * 3) SAY("%s has %zu stuffs and %zu triangles\n", OF[i].name, parts->n, (size_t)(corners / 3));
        if (!holds(&b, "\"CorneaCat\"") || !holds(&b, "\"thicknessFactor\":0.00") || !holds(&b, "\"ior\":1.336")) SAY("%s: its clear skin does not say what it is\n", OF[i].name);
    }
    adopting(v, &m, root, "\"op\":\"convert\",\"path\":\"out/SM_Two.glb\",\"out\":\"eyes.npz\"", NULL);
    Bytes b = {0};
    Wrong w;
    static const char *const IN[] = {"positions.npy", "tris.npy", "uv.npy", "normals.npy", "material.npy", "color0.npy", "normal0.npy", "orm0.npy"};
    if (!file_load(&m, fmt3(&m, root, "eyes.npz"), 1 << 26, &b, &w)) SAY("eyes.npz: %s\n", w.why);
    for (size_t i = 0; i < sizeof IN / sizeof *IN; i++) if (!holds(&b, IN[i])) SAY("no %s among the arrays\n", IN[i]);
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("eyes: two stuffs, as many triangles as is told, and as arrays");
}
static void glass(void) {
    static const char IS[] =
        "a = Asset(\"SM_Jar\")\na.add(solid.lathe([(0, 0), (.03, 0), (.03, .06), (.027, .06), (.027, .003), (0, .003)], seg=24), \"Glass\")\n"
        "a.texture({\"Glass\": [tex.layer(color=\"#e8f4ee\", rough=.04), tex.layer(color=\"#8a7a5c\", rough=.9, clear=0, mask=tex.axis(\"z\").step(.03, .029))]}, size=64, grain=0)\na.done(collide=\"none\")\n"
        "p = Asset(\"SM_Plain\")\np.add(solid.ball(.03), \"Glass\")\np.texture({\"Glass\": [tex.layer(color=\"#e8f4ee\", rough=.04)]}, size=64, grain=0)\np.done(collide=\"none\")\n"
        "h = Asset(\"SM_High\")\nh.add(solid.box((.06, .06, .06)), \"White\")\nh.add(solid.box((.02, .02, .02), at=(.041, 0, 0)), \"Red\")\n"
        "h.texture({\"White\": [tex.layer(color=\"#ffffff\")], \"Red\": [tex.layer(color=\"#c00000\")]}, size=64, grain=0, cage=.02, high=[(solid.box((.061, .061, .061)), \"White\")])\nh.done(collide=\"none\")\n"
        "def gem(name, own):\n    g = Asset(name)\n    b = solid.lathe([(0, 0), (.02, .02), (0, .026)], seg=8)\n    if own: g.add(b, \"Gem\", sharp=10)\n    else: g.add(b, \"Gem\")\n    g.done(collide=\"none\", sharp=80)\n"
        "gem(\"SM_Soft\", False)\ngem(\"SM_Hard\", True)\n"
        "d = Asset(\"SM_Dark\")\nd.add(solid.cyl(r=.05, h=.1), \"Wine\")\nd.done(collide=\"none\")\nmaterial(\"Wine\", glass=1, color=\"#96101c\", depth=.02)\nmaterial(\"Glass\", glass=1)\nmaterial(\"Thin\", glass=.95, ior=1.34, color=\"#d060c0\", depth=.1)\n"
        "def cup(name, r):\n    c = Asset(name)\n    c.add(solid.lathe([(0, 0), (.03, 0), (.03, .06), (.027, .06), (.027, .003), (0, .003)], seg=48), \"Glass\")\n    c.add(solid.cyl(r=r, h=.03, at=(0, 0, .0178), seg=48), \"Thin\")\n    c.done(collide=\"none\")\n"
        "cup(\"SM_Apart\", .0264)\ncup(\"SM_Full\", .0272)\n"
        "o = Asset(\"SM_Stone\")\no.add(solid.ball(.03), \"Stone\")\no.texture({\"Stone\": [tex.layer(color=\"#808080\", clear=.5)]}, size=64, grain=0)\no.done(collide=\"none\")\n"
        "w = Asset(\"SM_Rope\")\nw.add(solid.rope(path.helix(.0135, .11, 2), r=.0012), \"Red\")\nw.done(collide=\"none\")\n"
        "m = Asset(\"SM_Many\")\nfor i in range(6): m.add(solid.ball(.01, at=(i * .02, 0, 0), seg=32), \"Red\")\nm.done(collide=\"none\", tris=1800)\n"
        "e = Asset(\"SM_Rim\")\ne.add(solid.sheet([(0, 0), (.05, 0), (.05, .02), (.042, .03), (0, .03)], [[(.035 + .004 * cos(k * pi / 12), .015 + .004 * sin(k * pi / 12)) for k in range(24)]], .002).bevel(.0004), \"Red\")\ne.done(collide=\"none\")\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 24});
    put(fmt3(&m, root, "jar.star"), IS, sizeof IS - 1);
    adopting(v, &m, root, "\"op\":\"export\",\"recipe\":\"jar.star\",\"dir\":\"out\"", NULL);
    static const char *const OF[] = {"out/SM_Jar.glb", "out/SM_Plain.glb", "out/SM_High.glb", "out/SM_Soft.glb", "out/SM_Hard.glb", "out/SM_Rope.glb"};
    size_t points[6] = {0};
    for (int i = 0; i < 6; i++) {
        Bytes b = {0};
        Wrong w;
        Glb g;
        if (!file_load(&m, fmt3(&m, root, OF[i]), 1 << 24, &b, &w) || !glb_read(&m, b.p, b.n, true, DECODE_PNG, &g, &w)) SAY("%s: %s\n", OF[i], w.why);
        const Json *see = json_get(json_get(json_get(json_at(json_get(&g.json, "materials"), 0), "extensions"), "KHR_materials_transmission"), "transmissionTexture");
        if ((see->kind == JSON_OBJECT) != !i) SAY("%s: a picture of its clearness: %s\n", OF[i], i ? "one" : "none");
        // How many ways its corners face: a gem with edges of its own has one for each side of it.
        uint64_t many = 0;
        (void)json_u64(json_get(json_at(json_get(&g.json, "accessors"), 0), "count"), &many);
        points[i] = (size_t)many;
    }
    if (!(points[4] > points[3])) SAY("a part's own hard edges are not: %zu points, %zu without\n", points[4], points[3]);
    if (points[5] > 6000) SAY("a rope nobody said sharp= of has facets: %zu points\n", points[5]);
    // The red one beside it stays red, however far out the rays of the finer white one begin.
    const Tree *a = adopting(v, &m, root, "\"op\":\"build\",\"recipe\":\"jar.star\"", NULL);
    const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
    if (!strstr(said, "Wine lets ")) SAY("a wine nobody sees through is not told: %s\n", said);
    const char *apart = strstr(said, "Thin stands off");
    if (!apart || strstr(apart + 1, "Thin stands off")) SAY("a gap round one drink and none round the other: %s\n", said);
    if (strstr(said, "no area") || strstr(said, "open edges")) SAY("a bevelled sheet with a hole has slivers or is open: %s\n", said);
    if (!strstr(said, "a layer of Stone says clear=") || strstr(said, "a layer of Glass says")) SAY("clear= on a stone is not told, or on glass it is: %s\n", said);
    const char *many_ = strstr(said, "\"SM_Many\"");
    const char *so = many_ ? strstr(many_, "\"tris\":") : NULL;
    if (!so || atoi(so + 7) > 1800 || atoi(so + 7) < 600) SAY("not thinned to 1800 as a whole: %s\n", said);
    a = adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"jar.star\",\"q\":{\"parts\":\"SM_Many\",\"limit\":2}", NULL);
    said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
    if (!strstr(said, "\"more\":4")) SAY("limit= is not kept: %s\n", said);
    a = adopting(v, &m, root, "\"op\":\"query\",\"recipe\":\"jar.star\",\"q\":{\"parts\":\"SM_High\",\"by\":\"material\"}", NULL);
    said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
    if (!strstr(said, "\"sums\"") || !strstr(said, "Red")) SAY("its parts are not summed: %s\n", said);
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("glass: painted clear, told and summed");
}
/// Where one sees into a thing is the first its faults view shows: every such place, the largest first.
static void torn(unsigned threads) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    static const char IS[] = "a = Asset(\"SM_Ball\")\na.add(solid.ball(.14).cut(solid.ball(.132)).cut(solid.cyl(.03, .1, at=(0, 0, -.14))).dense(.01).push(tex.noise(\"fbm\", .15, seed=2) * -.0065), \"Steel\")\na.done()\n";
    put(fmt3(&m, root, "torn.star"), IS, strlen(IS));
    const Tree *a = NULL;
    for (int i = 0; i < 2; i++) {
        JsonWrong w;
        a = service_handle(v, &m, jot_read(&m, jot_t(i ? jot_fmt(&m, "{\"op\":\"view\",\"path\":\"out/SM_Ball.glb\",\"overlay\":\"faults\",\"size\":64,\"root\":\"%s\"}", root) : jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"torn.star\",\"dir\":\"out\",\"root\":\"%s\"}", root)), &w), -1);
        if (!jot_yes(jot_get(a, "ok"))) SAY("torn: %.*s\n", TREE_T(jot_text(&m, a, false)));
    }
    const Tree *l = jot_get(a, "faults");
    for (size_t i = 0; i < 2; i++) {
        const char *is = l && l->kind == JSON_LIST && i < l->n ? jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, l->p[i].is, false))) : "nothing";
        if (!strstr(is, i ? "2 torn (" : "1 torn (")) SAY("its place %zu is %s\n", i + 1, is);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("torn: where one sees in comes first");
}
/// Both hands on a sword and on a halberd, on a body as wide as it is: neither the thing nor an arm goes through it, whatever the blow.
static void both(unsigned threads) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    static const char IS[] = "def armed(name, sword):\n    f = Figure(name)\n    f.human(height=1.8, masc=.9)\n    forge.hold(f, forge.sword(sword), both=True)\n    f.done(full=False)\n    return f\n"
        "f = armed(\"SK_Long\", \"longsword\")\nf.clip(\"Walk\", loop=True).walk(1.4)\nf.clip(\"Idle\", loop=True).idle(2)\nf.clip(\"Blow\").strike(\"backhand\")\n"
        "g = armed(\"SK_Great\", \"greatsword\")\ng.clip(\"Tread\", loop=True).walk(1.4)\ng.clip(\"Rest\", loop=True).idle(2)\n"
        "h = Figure(\"SK_Pole\")\nh.human(height=1.52, weight=.95, muscle=.45, masc=.6)\nforge.hold(h, forge.halberd(\"halberd\"), both=True)\nh.done(full=False)\n"
        "h.clip(\"Pace\", loop=True).walk(1.4)\nh.clip(\"Cut\").strike(\"slash\")\nh.clip(\"Back\").strike(\"backhand\")\nh.clip(\"Down\").strike(\"overhead\")\n";
    put(fmt3(&m, root, "both.star"), IS, strlen(IS));
    JsonWrong w;
    const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"check\",\"path\":\"both.star\",\"root\":\"%s\"}", root)), &w), 0);
    const char *is = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
    if (!jot_yes(jot_get(a, "ok"))) SAY("both: %s\n", is);
    static const char *const CLEAN[] = {"Walk: held", "Idle: held", "Tread: held", "Rest: held", "Idle: clip", "Rest: clip", "Blow: hinge", "Blow: jump", "Blow: held", "Pace: held", "Cut: held", "Cut: jump", "Cut: clip", "Back: held", "Back: jump", "Back: hinge", "Down: held", "Down: clip"};
    for (size_t i = 0; i < sizeof CLEAN / sizeof *CLEAN; i++) if (strstr(is, CLEAN[i])) SAY("both: %s of %s\n", CLEAN[i], is);
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("both: two swords and a halberd go round the body, blows too");
}
/// A clay without any picture on its photograph, whole and close up; what cannot be done is said with what can.
static void on_photo(void) {
    static const struct { const char *ask, *has; bool well; } OF[] = {
        {"\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Crate\"],\"size\":64,\"samples\":1,\"out\":\"ref.png\"", "", true},
        {"\"op\":\"view\",\"recipe\":\"clay.star\",\"asset\":\"SM_Clay\",\"photo\":\"ref.png\"", ", y 24 to 56 of", true},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"ref.png\",\"near\":[[32,40],\"nose\",[0,0,0.16]],\"across\":20", "nose: x ", true},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"ref.png\",\"near\":\"nose\",\"inline\":true", "png_base64", true},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"ref.png\",\"near\":\"tail\"", "marks nose", false},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"ref.png\",\"camera\":{\"from\":[0,0.1,1],\"to\":[0,0.1,0],\"lens\":50}", "the camera that is said", true},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"camera\":{\"from\":[0,0.1,1],\"to\":[0,0.1,0],\"lens\":50,\"roll\":20}", "views/", true},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"camera\":{\"from\":[0,0.1,1],\"to\":[0,0.1,2]}", "that camera does not show it", false},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"camera\":{\"from\":[0,1]}", "Y up", false},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"camera\":\"none.json\"", "there is no none.json", false},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"ref.png\",\"near\":[[900,40]]", "64 x 64", false},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"none.png\"", "none.png", false},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"photo\":\"photo:ref\"", "ref", false},
        {"\"op\":\"view\",\"recipe\":\"crate.star\",\"asset\":\"SM_Crate\",\"photo\":\"ref.png\"", "art_match", false},
        {"\"op\":\"view\",\"path\":\"crate.glb\",\"photo\":\"ref.png\"", "art_match", false},
        {"\"op\":\"view\",\"recipe\":\"clay.star\",\"asset\":\"SM_Clay\",\"overlay\":\"clay\",\"size\":48", "metres", true},
        {"\"op\":\"view\",\"path\":\"clay.star\",\"overlay\":\"clay\",\"near\":[\"nose\",[0,0,0.1]],\"size\":48", "metres", true},
        {"\"op\":\"build\",\"recipe\":\"clay.star\"", "on_photo", true},
    };
    static const char CLAY[] = "c = solid.clay(seen=\"right\", unit=.005, at=(32, 56)).ball((32, 40), 16).ball((44, 40), 5, mark=\"nose\").soften([(32, 30, 6)])\na = Asset(\"SM_Clay\")\na.add(c, \"Clay\")\na.done()\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    put(fmt3(&m, root, "clay.star"), CLAY, sizeof CLAY - 1);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        JsonWrong w;
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s,\"root\":\"%s\"}", OF[i].ask, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (jot_yes(jot_get(a, "ok")) != OF[i].well || !strstr(said, OF[i].has)) SAY("%s: %s\n", OF[i].ask, said);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("clay on its photograph, whole and close up");
}
/// A thing in its states, exported: what may stay on the whole one may stay on them, and the manifest and a scene for Godot name them in order.
static void states(void) {
    static const char IS[] = "a = Asset(\"SM_Post\")\na.box((.1, .1, 1), at=(0, 0, .5), mat=\"Oak\").box((.4, .1, .1), at=(0, 0, 1.05), mat=\"Oak\")\na.done(collide=\"mesh\")\na.stages(\"damage\", rubble=0)\na.stages(\"season\")\n";
    static const char RULE[] = "[[class]]\nname = \"few\"\nmatch = [\"SM_Post*\"]\nbudget = 1\n", WHY[] = ",\"accept\":[{\"check\":\"budget\",\"of\":\"SM_Post\",\"why\":\"it stands by itself in the middle of the yard\"}]";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    put(fmt3(&m, root, "states.star"), IS, sizeof IS - 1);
    put(fmt3(&m, root, "art.toml"), RULE, sizeof RULE - 1);
    for (int k = 0; k < 3; k++) {
        JsonWrong w;
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"states.star\",\"dir\":\"out%d\"%s%s,\"root\":\"%s\"}", k, k == 2 ? ",\"engine\":\"godot\"" : "", k ? WHY : "", root)), &w), -1);
        if (!good(a) || jot_yes(jot_get(a, "ok")) != !!k) SAY("states %d: %.*s\n", k, TREE_T(jot_text(&m, a, false)));
        if (!k) continue;
        Bytes b = {0};
        Wrong no;
        if (!file_load(&m, fmt3(&m, root, jot_fmt(&m, "out%d/manifest.json", k)), 1 << 24, &b, &no)) SAY("%s\n", no.why);
        const Tree *l = jot_get(jot_read(&m, (Text){(const char *)b.p, b.n}, &w), "stages");
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, l, false)));
        if (l->kind != JSON_LIST || l->n != 2 || !strstr(said, "[\"SM_Post\",\"SM_Post_Hurt\",\"SM_Post_Broken\",\"SM_Post_Ruined\"]") || !strstr(said, "[\"SM_Post\",\"SM_Post_Autumn\",\"SM_Post_Snow\"]")) SAY("states in the manifest: %s\n", said);
        if (!strstr(said, "SM_Post_damage.tscn") != (k == 1) || file_load(&m, fmt3(&m, root, jot_fmt(&m, "out%d/SM_Post_damage.tscn", k)), 1 << 20, &b, &no) != (k == 2)) SAY("states %d: a scene where there is no Godot, or none for it: %s\n", k, said);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("states: exported with their whole one, and told in order");
}
/// Two things whose files have one name: refused, and nothing is written.
static void twins(void) {
    static const char IS[] = "a = Asset(\"SM_Bale\")\na.add(solid.ball(.2, seg=24), \"Clay\")\na.done(lods=[.5])\nb = Asset(\"SM_Bale_LOD1\")\nb.box((.1, .1, .1), mat=\"Clay\")\nb.done()\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m; JsonWrong w; Text error;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    put(fmt3(&m, root, "twins.star"), IS, sizeof IS - 1);
    const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"twins.star\",\"dir\":\"out\",\"root\":\"%s\"}", root)), &w), -1);
    if (!good(a) || jot_yes(jot_get(a, "ok")) || !jot_word(jot_get(jot_get(a, "error"), "message"), &error) || jot_find(error, "SM_Bale_LOD1.glb") == SIZE_MAX) SAY("two things in one file: %.*s\n", TREE_T(jot_text(&m, a, false)));
    if (!access(fmt3(&m, root, "out/SM_Bale.glb"), F_OK) || !access(fmt3(&m, root, "out/SM_Bale_LOD1.glb"), F_OK)) SAY("refused, and written all the same\n");
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("twins: two things of one file's name are refused");
}
static void mixed(const char *folder, int share) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m; mem_open(&m);
    const char *root = work_in(&m, dir); Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    static const char RULE[] = "[defaults]\nbudget = 2000000\nclose = false\ntexels = [1, 1000000]\n"; put(fmt3(&m, root, "art.toml"), RULE, sizeof RULE - 1);
    struct dirent **all; const int n = scandir(folder, &all, NULL, alphasort); int had = 0;
    if (n < 0) SAY("%s: no such folder\n", folder);
    for (int i = 0; i < n; i++) {
        const char *name = jot_fmt(&m, "%s", all[i]->d_name);
        Bytes b = {0}; Wrong no; JsonWrong w; Text word = {0};
        free(all[i]);
        if (!jot_ends(jot_t(name), ".star") || i % 4 != share) continue;
        if (!file_load(&m, fmt3(&m, folder, name), 1 << 20, &b, &no)) SAY("%s: %s\n", name, no.why);
        put(fmt3(&m, root, name), b.p, b.n);
        static const char HEAD[] = "# refused: ";
        if (b.n > sizeof HEAD && !memcmp(b.p, HEAD, sizeof HEAD - 1)) { word.p = (const char *)b.p + sizeof HEAD - 1; while (word.p[word.n] != '\n') word.n++; }
        for (int k = 0; k < 3; k++) {
            const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"export\",\"recipe\":\"%s\",\"dir\":\"out%d_%d\"%s,\"root\":\"%s\"}", name, i, k % 2, k % 2 ? ",\"engine\":\"godot\"" : "", root)), &w), -1);
            const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
            if (word.n ? !strstr(said, jot_fmt(&m, "%.*s", TREE_T(word))) : !jot_yes(jot_get(a, "ok"))) SAY("%s, %d: %s\n", name, k, said);
        }
        had++;
    }
    free(all);
    service_close(v); walk(dir, true); mem_close(&m);
    printf("mixed: %d recipes\n", had);
}
static void spoilt(void) {
    static const struct { const char *file, *is, *ask; } OF[] = {
        // A key set on what is no object: a view of a .glb, what an export left, a must-have written by hand.
        {"view.glb", "{\"asset\":{\"version\":\"2.0\"},\"meshes\":[{\"primitives\":[{\"attributes\":{}}]}],\"nodes\":[{\"mesh\":0}],\"scenes\":[{\"nodes\":[0]}],\"buffers\":[{\"byteLength\":0}],\"bufferViews\":[1]}", "{\"op\":\"show\",\"path\":\"view.glb\",\"root\":\"@\"}"},
        {"out/manifest.json", "{\"assets\":[1],\"textures\":{\"T_x\":1}}", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"@\"}"},
        {"out/manifest.json", "{\"assets\":{\"SM_X\":1},\"textures\":[1]}", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"root\":\"@\"}"},
        {"art.brief.json", "{\"crate.star\":{\"SM_Pole\":{\"must\":[\"a round top\"]}}}", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"met\":{\"1\":{\"part\":\"Steel\"}},\"root\":\"@\"}"},
        {"art.brief.json", "{\"crate.star\":{\"SM_Pole\":{\"must\":[\"a round top\"]}}}", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"drop\":{\"1\":\"the owner cut the round top from the design\"},\"root\":\"@\"}"},
        // A key that means a number to who reads JSON, first in what `render` is handed.
        {"art.brief.json", "{}", "{\"cache\":null,\"$serde_json::private::Number\":2,\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1,\"root\":\"@\"}"},
        // More sparser versions than a number of 32 bits can be halved.
        {"lods.star", "a = Asset(\"SM_L\")\na.add(solid.ball(.5), \"Clay\")\na.done(lods=[.3 - i * .008 for i in range(34)])\n", "{\"op\":\"review\",\"path\":\"lods.star\",\"asset\":\"SM_L\",\"root\":\"@\"}"},
    };
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = 2, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 20});
    if (mkdir(fmt3(&m, root, "out"), 0777)) SAY("no folder\n");
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        const char *at = strchr(OF[i].ask, '@');
        JsonWrong w;
        Bytes b = {0};
        if (jot_ends(jot_t(OF[i].file), ".glb")) {
            // Its one chunk is the JSON.
            uint32_t n = (uint32_t)strlen(OF[i].is), pad = (4 - n % 4) % 4, head[5] = {0x46546c67, 2, 20 + n + pad, n + pad, 0x4e4f534a};
            bytes_put(&m, &b, head, sizeof head);
            bytes_put(&m, &b, OF[i].is, n);
            bytes_put(&m, &b, "   ", pad);
        } else bytes_put(&m, &b, OF[i].is, strlen(OF[i].is));
        put(fmt3(&m, root, OF[i].file), b.p, b.n);
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "%.*s%s%s", (int)(at - OF[i].ask), OF[i].ask, root, at + 1)), &w), -1);
        if (!good(a)) SAY("%s: no answer\n", OF[i].ask);
        printf("%zu: %s\n", i, jot_yes(jot_get(a, "ok")) ? "answered" : "refused");      // not what: in it stand its folder's name and how long it took
    }
    // What cannot be read any more is somebody's work: it is told of, and lies there afterwards as it did.
    static const struct { const char *file, *is, *ask; } HALF[] = {
        {"half/manifest.json", "{\"assets\": [{\"asset\": \"SM_Mine\"", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"half\",\"root\":\"@\"}"},
        {".relay-art/accepted.json", "{\"accepted\": [{\"name\": \"SM_Mine\"", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"judged\",\"accept\":[{\"check\":\"budget\",\"of\":\"SM_Pole\",\"why\":\"it is seen from afar, over a wall\"}],\"root\":\"@\"}"},
        {".relay-art/snap/crate/snaps.json", "[{\"id\": 1, ", "{\"op\":\"snap\",\"path\":\"crate.star\",\"root\":\"@\"}"},
        {"mine/smoke.json", "{\"level\": 3}", "{\"op\":\"effect\",\"kind\":\"smoke\",\"out\":\"mine/smoke.png\",\"frames\":4,\"size\":128,\"root\":\"@\"}"},
        {"mine/sheet.json", "{\"level\": 3}", "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1,\"sheet\":{\"turns\":2},\"out\":\"mine/sheet.png\",\"root\":\"@\"}"},
    };
    static const char *const FOLDERS[] = {"half", "mine", ".relay-art", ".relay-art/snap", ".relay-art/snap/crate"};
    for (size_t i = 0; i < sizeof FOLDERS / sizeof *FOLDERS; i++) if (mkdir(fmt3(&m, root, FOLDERS[i]), 0777) && errno != EEXIST) SAY("no folder\n");
    for (size_t i = 0; i < sizeof HALF / sizeof *HALF; i++) {
        const char *at = strchr(HALF[i].ask, '@'), *path = fmt3(&m, root, HALF[i].file);
        JsonWrong w;
        Wrong no;
        Bytes b = {0};
        put(path, HALF[i].is, strlen(HALF[i].is));
        // The second is for a model that fails a check, and has a reason why it may.
        static const char RULE[] = "[[class]]\nname = \"few\"\nmatch = [\"SM_Pole\"]\nbudget = 1\n";
        if (i == 1) put(fmt3(&m, root, "art.toml"), RULE, sizeof RULE - 1); else unlink(fmt3(&m, root, "art.toml"));
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "%.*s%s%s", (int)(at - HALF[i].ask), HALF[i].ask, root, at + 1)), &w), -1);
        if (!good(a) || (i != 1 && jot_yes(jot_get(a, "ok"))) || jot_find(jot_text(&m, a, false), strrchr(HALF[i].file, '/') + 1) == SIZE_MAX) SAY("%s: %.*s\n", HALF[i].ask, TREE_T(jot_text(&m, a, false)));
        if (!file_load(&m, path, 1 << 20, &b, &no) || b.n != strlen(HALF[i].is) || memcmp(b.p, HALF[i].is, b.n)) SAY("%s was written over\n", HALF[i].file);
    }
    together(v, &m, root);
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("%zu that ended it once, each answered\n", sizeof OF / sizeof *OF);
}
/// Answers as they are made and as an agent reads them.
static void lean(void) {
    static const struct { const char *req, *is, *said; } OF[] = {
        // What is well goes in one line, what fails is said first, whole and once, a long fix once.
        {"{\"op\":\"build\",\"recipe\":\"a.star\"}", "{\"recipe\":\"a.star\",\"eval_ms\":0.3,\"failed\":1,\"fails\":[\"Lamp: inside_out: faces inward\"],\"assets\":[{\"asset\":\"SM_A\",\"ok\":true,\"tris\":216,\"cached\":true,\"ms\":7200.4,\"lods\":[108,54]},"
            "{\"asset\":\"Lamp\",\"ok\":false,\"tris\":160,\"cached\":false,\"ms\":1.5,\"findings\":[{\"check\":\"inside_out\",\"severity\":\"error\",\"message\":\"faces inward\",\"fix\":\"turn the part over (inside=False on a lathe)\",\"at\":{\"file\":\"a.star\",\"line\":5,\"col\":1}},"
            "{\"check\":\"coarse\",\"severity\":\"warning\",\"message\":\"a corner shows\",\"fix\":\"turn the part over (inside=False on a lathe)\",\"at\":{\"file\":\"kit.star\",\"line\":7,\"col\":1}}]}],\"ok\":true,\"ms\":9.5,\"id\":3}",
            "{\"failed\":1,\"fails\":[\"Lamp: inside_out, line 5: faces inward. Fix: turn the part over (inside=False on a lathe)\"],\"assets\":[\"SM_A 216 tris, LODs 108 54, took 7 s\",{\"asset\":\"Lamp\",\"ok\":false,\"tris\":160,\"findings\":[\"coarse, kit.star:7: a corner shows. Fix: as above\"]}]}"},
        // Where: how to see it is said when something that fails has a place, or anything of a file does.
        {"{\"op\":\"check\",\"path\":\"a.star\"}", "{\"assets\":[{\"asset\":\"SM_A\",\"ok\":true,\"tris\":2},{\"asset\":\"SM_B\",\"ok\":false,\"tris\":3,\"findings\":[{\"check\":\"open\",\"severity\":\"error\",\"message\":\"a hole at (1, 0, 2)\"}]}],\"ok\":false}",
            "{\"ok\":false,\"assets\":[\"SM_A 2 tris\",{\"asset\":\"SM_B\",\"ok\":false,\"tris\":3,\"findings\":[\"ERROR open: a hole at (1, 0, 2)\"]}],\"see_where\":\"art_view asset=\\\"SM_B\\\" overlay=\\\"faults\\\"\"}"},
        {"{\"op\":\"check\",\"path\":\"a.glb\"}", "{\"findings\":[\"thin: walls: (1, 0, 2)\"],\"ok\":true}", "{\"findings\":[\"thin: walls: (1, 0, 2)\"],\"see_where\":\"art_view overlay=\\\"faults\\\"\"}"},
        {"{\"op\":\"check\",\"path\":\"a.glb\"}", "{\"findings\":[\"dark: too dark\"],\"ok\":true}", "{\"findings\":[\"dark: too dark\"]}"},
        // A mistake: where, what, what to write, and not twice.
        {"{\"op\":\"build\",\"recipe\":\"b.star\"}", "{\"ok\":false,\"error\":{\"at\":{\"file\":\"b.star\",\"line\":2,\"col\":4},\"message\":\"no option `bevel`; did you mean `bev`?\",\"fix\":\"use `bev`\"},\"ms\":0.4}", "{\"ok\":false,\"error\":\"b.star:2:4: no option `bevel`; did you mean `bev`?\"}"},
        {"{\"op\":\"build\"}", "{\"ok\":false,\"error\":{\"message\":\"c.star: No such file or directory (os error 2)\",\"fix\":\"write it\"}}", "{\"ok\":false,\"error\":\"c.star: No such file or directory. Fix: write it\"}"},
        // Another failure keeps what it says beside its words.
        {"{\"op\":\"build\"}", "{\"ok\":false,\"error\":{\"message\":\"stopped\",\"log\":\"x.txt\"}}", "{\"ok\":false,\"error\":{\"message\":\"stopped\",\"log\":\"x.txt\"}}"},
        // Numbers: a tenth of a millimetre, and of small ones three digits. Nothing found is an answer, and so is an empty list that was asked for.
        {"{\"op\":\"query\",\"recipe\":\"a.star\"}", "{\"where\":{\"asset\":\"SM_A\",\"item\":\"SM_A@0,0,1\",\"point\":[1.23456,-0.0,123.456789,2.2e-10,0.00479732,12345678,98765.4321],\"line\":{\"file\":\"a.star\",\"line\":3,\"col\":1}},\"hits\":[],\"why\":null,\"ok\":true,\"ms\":0.7}",
            "{\"where\":{\"item\":\"SM_A@0,0,1\",\"point\":[1.235,0,123.46,0,0.0048,12345678,98765],\"line\":3},\"hits\":[],\"why\":null}"},
        // A review: which stops, of what, where else; a finding's own words that no other has.
        {"{\"op\":\"review\",\"path\":\"a.star\"}", "{\"done\":false,\"findings\":[{\"n\":1,\"check\":\"buried\",\"of\":\"SM_A\",\"part\":\"plate\",\"sees\":\"it is under the robe\",\"fix\":\"out\",\"stops\":true,\"also\":\"SM_B\",\"cm\":2.0}],\"path\":\".relay-art/review/a.png\",\"tokens\":496,\"ok\":true}",
            "{\"done\":false,\"findings\":[\"1. stops: buried SM_A plate: it is under the robe; cm 2.0. Fix: out. Also: SM_B\"],\"path\":\".relay-art/review/a.png\"}"},
        // Bones: a line for both sides only where they are each other's mirror.
        {"{\"op\":\"rig\",\"path\":\"a.glb\"}", "{\"rig_ok\":false,\"findings\":[],\"clips\":[{\"clip\":\"Walk\",\"seconds\":1.2,\"fps\":24.0,\"ok\":false,\"looped\":true,\"ground_speed\":1.4}],\"tree\":[\"root < - [0.00 0.00 0.00]\",\"hand_l < arm_l [0.57 -0.00 1.00]\",\"hand_r < arm_r [-0.57 0.00 1.00]\",\"foot_l < root [0.10 0.00 0.00]\",\"foot_r < root [-0.20 0.00 0.00]\"],\"ok\":true}",
            "{\"rig_ok\":false,\"clips\":[\"Walk 1.2 s, 24 fps, loop, 1.4 m/s, FAILS\"],\"tree\":[\"root < - [0 0 0]\",\"hand_l|_r < arm [+-0.57 0 1]\",\"foot_l < root [0.1 0 0]\",\"foot_r < root [-0.2 0 0]\"],\"findings\":[]}"},
        // What the daemon says of itself is for programs.
        {"{\"op\":\"stats\"}", "{\"memory_mb\":3,\"ok\":true,\"ms\":0.1}", "{\"memory_mb\":3,\"ok\":true,\"ms\":0.1}"},
        // Every file that was written is named.
        {"{\"op\":\"export\",\"recipe\":\"a.star\",\"dir\":\"out\"}", "{\"strands\":{\"file\":\"SK_A_Groom.abc\",\"guides\":{\"file\":\"SK_A_Guides.glb\"}},\"hair\":{\"strands\":9000,\"guides\":300},\"ok\":true}", "{\"strands\":{\"file\":\"SK_A_Groom.abc\",\"guides\":{\"file\":\"SK_A_Guides.glb\"}},\"hair\":{\"strands\":9000}}"},
        {"{\"op\":\"snap\",\"path\":\"a.star\"}", "{\"ok\":true,\"ms\":1.5,\"id\":2}", "{\"ok\":true}"},
    };
    Mem m;
    JsonWrong w;
    mem_open(&m);
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        const Tree *req = jot_read(&m, jot_t(OF[i].req), &w), *is = jot_read(&m, jot_t(OF[i].is), &w);
        if (!req || !is) SAY("answer %zu is no JSON\n", i);
        const Text said = jot_text(&m, service_lean(&m, req, is, false, true), false);
        if (!jot_alike(said, jot_t(OF[i].said))) SAY("answer %zu is\n%.*s\nnot\n%s\n", i, TREE_T(said), OF[i].said);
    }
    printf("%zu answers\n", sizeof OF / sizeof *OF);
    mem_close(&m);
}

/// A maker's own cloth let fall, a line drawn over it and rays at it.
static void settled(unsigned threads) {
    static const struct { const char *req, *want, *file, *has; } ASK[] = {
        {"\"op\":\"settle\",\"path\":\"rag.npz\",\"floor\":0,\"rough\":true", NULL, "rag.settled.npz", "\"points\":81"},
        {"\"op\":\"settle\",\"path\":\"rag.npz\",\"on\":[\"box.npz\"],\"floor\":0,\"out\":\"w/on.npz\"", NULL, "w/on.npz", "\"points\":81"},
        {"\"op\":\"taut\",\"through\":[[-0.5,0,0],[0,0,0.3],[0.5,0,0]],\"on\":[\"box.npz\"],\"out\":\"l.npz\"", NULL, "l.npz", "\"long\""},
        {"\"op\":\"rays\",\"path\":\"rays.npz\",\"on\":[\"box.npz\"]", NULL, "rays.met.npz", "\"met\":1"},
        {"\"op\":\"settle\",\"path\":\"rag.npz\",\"out\":\"no.npz\"", "nothing holds", "no.npz", NULL},
        {"\"op\":\"settle\",\"path\":\"rag.npz\",\"floor\":0,\"out\":\"../no.npz\"", "no.npz", "../no.npz", NULL},
        {"\"op\":\"settle\",\"path\":\"rag.npz\",\"flor\":0,\"out\":\"no.npz\"", "floor", "no.npz", NULL},
        {"\"op\":\"settle\",\"path\":\"rag.npz\",\"floor\":0,\"on\":[\"../../box.npz\"],\"out\":\"no.npz\"", "box.npz", "no.npz", NULL},
        {"\"op\":\"taut\",\"through\":[[0,0,1],[0,1,1]],\"on\":[\"box.npz\"]", "out", "no.npz", NULL},
        {"\"op\":\"rays\",\"path\":\"rag.npz\",\"on\":[\"box.npz\"],\"out\":\"no.npz\"", "no array o", "no.npz", NULL},
    };
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 26});
    float at[81][3];
    uint32_t f[128][3];
    size_t n = 0;
    for (uint32_t i = 0; i < 81; i++) {
        at[i][0] = (float)(i % 9) * 0.05f - 0.2f; at[i][1] = (float)(i / 9) * 0.05f - 0.2f; at[i][2] = 0.2f;
        if (i % 9 < 8 && i / 9 < 8) { const uint32_t q[2][3] = {{i, i + 1, i + 10}, {i, i + 10, i + 9}}; memcpy(f[n], q, sizeof q); n += 2; }
    }
    // A box with its faces the wrong way.
    float box[8][3];
    for (int i = 0; i < 8; i++) { box[i][0] = i & 1 ? 0.1f : -0.1f; box[i][1] = i & 2 ? 0.1f : -0.1f; box[i][2] = i & 4 ? 0.15f : 0.01f; }
    static const uint32_t IN[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 7, 5}, {4, 6, 7}, {0, 5, 1}, {0, 4, 5}, {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 7, 3}, {1, 5, 7}};
    const float o[2][3] = {{0.f, 0.f, 1.f}, {1.f, 0.f, 1.f}}, d[2][3] = {{0.f, 0.f, -1.f}, {0.f, 0.f, -1.f}};
#define ROWS(name_, a, rows_, kind_) {.name = name_, .p = (const uint8_t *)(a), .rows = rows_, .deep = 1, .each = 3, .kind = kind_, .size = 4}
    const ImportArray rag[] = {ROWS("v", at, 81, 'f'), ROWS("f", f, n, 'u')}, boxed[] = {ROWS("v", box, 8, 'f'), ROWS("f", IN, 12, 'u')}, rays[] = {ROWS("o", o, 2, 'f'), ROWS("d", d, 2, 'f')};
    const ImportArray *const SETS[] = {rag, boxed, rays};
    static const char *const NAMES[] = {"rag.npz", "box.npz", "rays.npz"};
    for (int i = 0; i < 3; i++) { const Bytes b = import_npz_of(&m, SETS[i], 2); put(fmt3(&m, root, NAMES[i]), b.p, b.n); }
    for (size_t i = 0; i < sizeof ASK / sizeof *ASK; i++) {
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s,\"root\":\"%s\"}", ASK[i].req, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        const bool ok = jot_yes(jot_get(a, "ok")), is = !access(fmt3(&m, root, ASK[i].file), F_OK);
        if (ASK[i].want ? ok || is || !strstr(said, ASK[i].want) : !ok || !is || !strstr(said, ASK[i].has) || (i == 0 && strstr(said, "wrong"))) SAY("%s\n%s\n", ASK[i].req, said);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("settled: a cloth, a line and rays, and what is no such ask");
}
/// Small files for phones and the web: by itself, together, for an engine, from a file and of a picture; and what is no such ask is refused in words.
static void smalls(unsigned threads) {
    static const char OF[] = "a = Asset(\"SM_Pot\")\na.add(solid.box((.4, .3, .3), bev=.02), \"Oak\")\na.texture({\"Oak\": tex.like(\"wood\", kind=\"oak\", wear=.4)}, size=512)\na.done()\n"
        "b = Asset(\"SM_Pole\")\nb.lathe([(0, 0), (.02, 0), (.02, .5), (0, .5)], \"Steel\")\nb.done()\n";
    static const struct { const char *req, *want, *file; size_t most_; } ASK[] = {
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"web\",\"engine\":\"web\"", NULL, "web/SM_Pot.glb", 256000},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"all\",\"engine\":\"web\",\"together\":\"Set\",\"side\":256,\"kb\":60", NULL, "all/Set.glb", 61440},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"ue\",\"small\":\"far\"", NULL, "ue/SM_Pot.glb", 1 << 20},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"gd\",\"engine\":\"godot\",\"small\":\"prop\",\"side\":128", NULL, "gd/SM_Pole.glb", 1 << 20},
        {"\"op\":\"convert\",\"path\":\"gd/SM_Pot.glb\",\"out\":\"b.glb\",\"small\":\"far\"", NULL, "b.glb", 61440},
        {"\"op\":\"convert\",\"path\":\"gd/SM_Pot.glb\",\"out\":\"b.obj\"", NULL, "b.obj", 1 << 20},
        {"\"op\":\"convert\",\"path\":\"T_A_N.png\",\"out\":\"T_A_N.ktx2\"", NULL, "T_A_N.ktx2", 2000},
        {"\"op\":\"convert\",\"path\":\"T_A_N.png\",\"out\":\"T_A.ktx2\",\"pictures\":\"astc6\",\"fine\":20", NULL, "T_A.ktx2", 1500},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"no\",\"engine\":\"phone\"", "\"unreal\", \"godot\", \"web\" or \"any\"", "no/SM_Pot.glb", 0},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"no\",\"kb\":100", "say small=", "no/SM_Pot.glb", 0},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"no\",\"small\":\"tiny\"", "\"far\", \"prop\", \"hero\" or \"figure\"", "no/SM_Pot.glb", 0},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"no\",\"small\":\"prop\",\"together\":\"Set\"", "a file for each", "no/SM_Pot.glb", 0},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"no\",\"engine\":\"web\",\"together\":\"../Set\"", "together", "no/SM_Pot.glb", 0},
        {"\"op\":\"export\",\"recipe\":\"pot.star\",\"dir\":\"no\",\"engine\":\"web\",\"side\":100", "128, 256", "no/SM_Pot.glb", 0},
        {"\"op\":\"convert\",\"path\":\"T_A_N.png\",\"out\":\"no.ktx2\",\"pictures\":\"bc7\"", "etc1s", "no.ktx2", 0},
        {"\"op\":\"convert\",\"path\":\"T_A_N.png\",\"out\":\"no.obj\"", "an .obj for a .glb's faces", "no.obj", 0},
        {"\"op\":\"convert\",\"path\":\"T_A_N.png\",\"out\":\"no.ktx2\",\"fine\":0", "1 to 100", "no.ktx2", 0},
        {"\"op\":\"ready\",\"path\":\"box.obj\",\"out\":\"r/SM_Box.glb\",\"height\":2,\"sockets\":{\"Top\":[0,0,1]}", NULL, "r/SM_Box.glb", 20000},
        {"\"op\":\"ready\",\"path\":\"box.obj\",\"out\":\"no.glb\",\"kind\":\"tiny\"", "\"hero\"", "no.glb", 0},
        {"\"op\":\"ready\",\"path\":\"box.obj\",\"out\":\"box.obj.glb\",\"each\":true", "a folder", "box.obj.glb", 0},
        {"\"op\":\"ready\",\"path\":\"pot.star\"", "is a recipe", "no.glb", 0},
    };
    static const char BOX[] = "o Box\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nv 0 0 1\nv 1 0 1\nv 1 1 1\nv 0 1 1\nf 4 3 2 1\nf 5 6 7 8\nf 1 2 6 5\nf 2 3 7 6\nf 3 4 8 7\nf 4 1 5 8\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 28});
    put(fmt3(&m, root, "pot.star"), OF, sizeof OF - 1);
    uint8_t px[32 * 32 * 3];
    for (size_t i = 0; i < sizeof px; i++) px[i] = i % 3 == 2 ? 240 : (uint8_t)(128 + (int)(i / 3 % 32) % 9 * 4 - 16);
    Bytes png = {0};
    Wrong no;
    if (!png_write(&m, &(PngAsk){.wide = 32, .high = 32, .kind = PNG_RGB, .bits = 8}, px, sizeof px, &png, &no)) SAY("%s\n", no.why);
    put(fmt3(&m, root, "T_A_N.png"), png.p, png.n);
    put(fmt3(&m, root, "box.obj"), BOX, sizeof BOX - 1);
    for (size_t i = 0; i < sizeof ASK / sizeof *ASK; i++) {
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s,\"root\":\"%s\"}", ASK[i].req, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        Bytes b = {0};
        const bool ok = jot_yes(jot_get(a, "ok")), is = file_load(&m, fmt3(&m, root, ASK[i].file), 1 << 24, &b, &no);
        if (ASK[i].want) {
            const Tree *why = jot_get(jot_get(a, "error"), "message");
            if (ok || is || why->kind != JSON_TEXT || !strstr(jot_word_of(&m, why->text), ASK[i].want)) SAY("not refused as it should be: %s\n%s\n", ASK[i].req, said);
        } else if (!ok || !is || !b.n || b.n > ASK[i].most_) SAY("%s: %zu bytes, %zu at most\n%s\n", ASK[i].req, b.n, ASK[i].most_, said);
    }
    // What a manifest says of them is told by the same words as the answer.
    const char *const OFS[] = {"web/manifest.json", "all/manifest.json", "ue/manifest.json"}, *const HAS[] = {"\"small\"", "\"node\": \"SM_Pole\"", "SM_Pot_LOD1.glb"};
    for (int i = 0; i < 3; i++) {
        Bytes b = {0};
        if (!file_load(&m, fmt3(&m, root, OFS[i]), 1 << 24, &b, &no)) { SAY("%s\n", no.why); continue; }
        PUSH(&m, b, 0);
        if (i < 2 && !strstr((const char *)b.p, HAS[i])) SAY("%s does not say %s:\n%s\n", OFS[i], HAS[i], (const char *)b.p);
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("small: %zu asked\n", sizeof ASK / sizeof *ASK);
}

/// All a recipe puts, as one file: each where it stands and by a name of its own, a mesh once however often it stands there, no hull, a light where one lamp shines.
static void in_one(unsigned threads) {
    static const char OF[] = "a = Asset(\"SM_Pot\")\na.add(solid.box((.4, .3, .3), bev=.02), \"Oak\")\na.texture({\"Oak\": tex.like(\"wood\", kind=\"oak\", wear=.4)}, size=256)\na.done()\n"
        "b = Asset(\"SM_Lamp\")\nb.lathe([(0, 0), (.02, 0), (.02, .5), (0, .5)], \"Steel\")\nb.add(solid.ball(.1, at=(0, 0, .6)), \"Bulb\")\nmaterial(\"Bulb\", glow=\"#ffffff\", power=9)\nb.done()\n", PUT[] = "put(\"SM_Pot\", (1, 2, 3))\nput(a, (4, 0, 0), yaw=90)\nput(b, (0, 0, 1))\n";
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir), *both = jot_fmt(&m, "%s%s", OF, PUT);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 28});
    put(fmt3(&m, root, "bare.star"), OF, sizeof OF - 1);
    put(fmt3(&m, root, "all.star"), both, strlen(both));
    for (int i = 0; i < 3; i++) {
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"convert\",\"path\":\"%s.star\",\"out\":\"%d.glb\"%s,\"root\":\"%s\"}", i ? "all" : "bare", i, i == 2 ? ",\"small\":\"hero\"" : "", root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        Bytes b = {0};
        Wrong no;
        const bool is = file_load(&m, jot_fmt(&m, "%s/%d.glb", root, i), 1 << 24, &b, &no);
        if (!i) { if (is || !strstr(said, "puts nothing anywhere")) SAY("nothing is put and it is written: %s\n", said); continue; }
        if (!is) { SAY("not written: %s\n", said); continue; }
        const Tree *d = jot_read(&m, (Text){(const char *)b.p + 20, (size_t)b.p[12] | (size_t)b.p[13] << 8 | (size_t)b.p[14] << 16}, &w);
        if (!d) { SAY("a file that says nothing\n"); continue; }
        if (i == 2) { if (jot_get(jot_at(jot_get(d, "scenes"), 0), "nodes")->n != 1 || jot_get(d, "meshes")->n > 3) SAY("small, it is %zu meshes\n", jot_get(d, "meshes")->n); continue; }
        const char *text = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, d, false)));
        static const char *const HAS[] = {"\"name\":\"SM_Pot\",\"translation\":[1.0,3.0,-2.0]", "\"name\":\"SM_Pot_2\",\"translation\":[4.0,0.0,-0.0],\"rotation\":[0.0,0.70710677,-0.0,0.70710677]", "\"name\":\"SM_Lamp\"", "KHR_lights_punctual", "\"name\":\"SM_Lamp_Light\""};
        for (size_t k = 0; k < sizeof HAS / sizeof *HAS; k++) if (!strstr(text, HAS[k])) SAY("one file does not say %s\n%.3000s\n", HAS[k], text);
        if (jot_get(d, "meshes")->n != 2 || strstr(text, "UCX_") || jot_get(jot_at(jot_get(d, "scenes"), 0), "nodes")->n != 3) SAY("%zu meshes, %zu things, or a hull\n", jot_get(d, "meshes")->n, jot_get(jot_at(jot_get(d, "scenes"), 0), "nodes")->n);
        const Tree *seen = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"view\",\"path\":\"1.glb\",\"root\":\"%s\"}", root)), &w), -1);
        if (!jot_is(jot_get(seen, "metres"), "4.25 wide, 2.35 deep, 3.3 high")) SAY("read again it is not what was put: %.*s\n", TREE_T(jot_text(&m, seen, false)));
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("one file: 3 things in 3 places");
}
static void kits(unsigned threads) {
    #define SET_ "k = world.pieces(\"Hab\", \"station\", texel=256, pieces=\"used\")\n"
    #define TWO_ "k = world.kit({\"Wood\": solid.box((.2, .2, .2)).join(solid.box((.1, .1, .1), at=(1, 0, 0)))})\na = Asset(\"SM_Two\")\n"
    static const char *const RECIPE[] = {
        SET_ "g = Asset(\"SM_Hab_Locker\")\ng.add(k.shape(\"Wall\"))\ng.box((.5, .3, .9), at=(2, -.2, 1.5), mat=\"HabSteel\")\ng.socket(\"Lamp\", (2, -.4, 2), rot=(0, 0, 90))\ng.done()\nk.own(\"Locker\", g)\nk.build([\"##\"], own={\"Locker\": [(0, 0, \"s\")]})\n",
        SET_ "g = Asset(\"SM_Hab_Slab\")\ng.box((3.9, .44, 4), at=(1.95, .22, 2), mat=\"HabHull\")\ng.done()\nk.own(\"Slab\", g, like=\"Wall\")\nk.build([\"##\"], own={\"Slab\": [(0, 0, \"s\")]})\n",
        "a = Asset(\"SM_Box\")\na.box((1, 1, 1), mat=\"Steel\")\na.done()\n",
        // One piece named twice is one piece, and all of a stuff is all of it with one of its pieces named beside.
        TWO_ "k.take([\"Wood_1\", \"Wood_1\"])\na.add(k)\na.done()\n", TWO_ "a.add(k.take([\"Wood\", \"Wood_1\"]), \"Wood\")\na.done()\n"};
    static const struct { int recipe; const char *ask, *has, *hasnt; } OF[] = {
        {0, "\"op\":\"query\",\"q\":{\"kit\":\"Hab\"}", "\"ok\":true", "\"wrong\""}, {1, "\"op\":\"query\",\"q\":{\"kit\":true}", "Slab", "\"placed\":{\"ok\":true"},
        {0, "\"op\":\"query\",\"q\":{\"kit\":\"Hub\"}", "is the name of one of its sets: Hab", NULL}, {2, "\"op\":\"query\",\"q\":{\"kit\":\"Hab\"}", "makes no set of pieces", NULL},
        {0, "\"op\":\"export\",\"dir\":\"game\"", "\"ok\":true", NULL}, {2, "\"op\":\"export\",\"dir\":\"game\"", "\"ok\":true", NULL}, {0, "\"op\":\"export\",\"dir\":\"game\",\"assets\":[\"SM_Hab_Door\"]", "\"ok\":false", NULL},
        {3, "\"op\":\"query\",\"q\":{\"bbox\":\"SM_Two\"}", "\"size\":[0.1,0.1,0.1]", NULL}, {4, "\"op\":\"query\",\"q\":{\"bbox\":\"SM_Two\"}", "\"size\":[1.15,0.2,0.2]", NULL}};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    for (int i = 0; i < (int)(sizeof RECIPE / sizeof *RECIPE); i++) put(jot_fmt(&m, "%s/kit%d.star", root, i), RECIPE[i], strlen(RECIPE[i]));
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 64 << 20});
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) {
        JsonWrong w;
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s,\"recipe\":\"kit%d.star\",\"root\":\"%s\"}", OF[i].ask, OF[i].recipe, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (!strstr(said, OF[i].has) || (OF[i].hasnt && strstr(said, OF[i].hasnt))) SAY("%s of kit%d: %s\n", OF[i].ask, OF[i].recipe, said);
    }
    service_close(v);
    // The box came into the same folder later: the set is still told there, with one's own piece and the grid.
    Bytes b = {0}; Wrong bad; JsonWrong w;
    if (!file_load(&m, jot_fmt(&m, "%s/game/manifest.json", root), 1 << 28, &b, &bad)) SAY("no manifest: %s\n", bad.why);
    const Tree *t = jot_read(&m, (Text){(const char *)b.p, b.n}, &w), *all = t ? jot_get(t, "kits") : NULL;
    if (!all || all->kind != JSON_LIST || all->n != 1 || !jot_is(jot_get(all->p[0].is, "kit"), "Hab") || jot_get(all->p[0].is, "pieces")->n < 8) SAY("the manifest does not tell the set: %.*s\n", (int)b.n, (const char *)b.p);
    const char *text = jot_fmt(&m, "%.*s", (int)b.n, (const char *)b.p);
    if (!strstr(text, "SM_Hab_Locker") || !strstr(text, "SM_Box") || !strstr(text, "CornerRight")) SAY("the manifest has forgotten some: %s\n", text);
    walk(dir, true);
    mem_close(&m);
    puts("kits: told whether they fit, and in the manifest");
}
typedef struct { const char *text, *ask, *has, *hasnt; } Meant;
static void meant_all(const Meant *OF, size_t many, unsigned threads) {
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    mem_open(&m);
    const char *root = work_in(&m, dir), *last = "";
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 64 << 20});
    for (size_t i = 0; i < many; i++) {
        JsonWrong w;
        if (OF[i].text) put(jot_fmt(&m, "%s/m.star", root), OF[i].text, strlen(OF[i].text));
        const char *recipe = strstr(OF[i].ask, "m.star") || strstr(OF[i].ask, "\"recipe\"") || strstr(OF[i].ask, "diff") ? "" : ",\"recipe\":\"m.star\"";
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s%s,\"root\":\"%s\"}", OF[i].ask, recipe, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (!strstr(said, OF[i].has) || (OF[i].hasnt && strstr(said, OF[i].hasnt))) SAY("%s of\n%s  %s\n", OF[i].ask, OF[i].text ? OF[i].text : "the last", said);
        // Two pictures one after the other are two files.
        const char *path = jot_fmt(&m, "%.*s", TREE_T(jot_get(a, "path")->text));
        if (*path && !strcmp(path, last)) SAY("%s: drawn over the one before, %s\n", OF[i].ask, path);
        last = path;
    }
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    printf("%zu asks as an agent says them\n", many);
}
/// What is asked in other words is done, and what does nothing is told: `has` stands in the answer, `hasnt` does not.
/// What is written amiss after the program's own name is told with the one line it is about, not with all there is.
static void typed(void) {
    static const struct { const char *is[6]; const char *says, *not_; } ALL[] = {
        {{"where", "x.star", "0", "0"}, "relay-art where <recipe> <x> <y> <z>", "relay-art build"}, {{"where", "x.star", "a", "0", "1"}, "where takes x, y and z in metres", "usage"}, {{"diff", "x.star"}, "relay-art diff <a> <b>", "relay-art build"},
        {{"export"}, "relay-art export <recipe> [dir", "relay-art build"}, {{"query", "x.star"}, "{\"height\": [x,y]}", "relay-art build"}, {{"viwe", "x.star"}, "did you mean `view`?", "relay-art build"}, {{"xyzzy"}, "it has spec, view, look, check", "did you mean"},
        {{"export", "x.star", "out", "engine=unity"}, "engine is unreal, godot, web or any, not `unity`", "relay-art build"}, {{"export", "x.star", "out", "sise=3"}, "export has no option `sise`", "relay-art build"}, {{"check", "x.star", "tall"}, "what follows the file is words", "relay-art build"},
    };
    char path[ROOM], said[4096]; room_in(path, "art-typed-XXXXXX");
    const int to = mkstemp(path), was = dup(2);
    if (to < 0 || was < 0) SAY("no file %s\n", path);
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) {
        char *words[8] = {strdup("relay-art")};
        int n = 1;
        for (int k = 0; k < 6 && ALL[i].is[k]; k++) words[n++] = strdup(ALL[i].is[k]);
        if (ftruncate(to, 0) || lseek(to, 0, SEEK_SET)) SAY("%s\n", path);
        fflush(stderr);
        dup2(to, 2);
        const int ended = serve_words(n, words);
        fflush(stderr);
        dup2(was, 2);
        const ssize_t got = pread(to, said, sizeof said - 1, 0);
        said[got > 0 ? got : 0] = 0;
        for (int k = 0; k < n; k++) free(words[k]);
        if (ended != 2 || !strstr(said, ALL[i].says) || strstr(said, ALL[i].not_)) SAY("%s: ended with %d and said\n%s", ALL[i].is[0], ended, said);
    }
    close(to); close(was); unlink(path);
    printf("%zu asks written amiss, each told in a line of its own\n", sizeof ALL / sizeof *ALL);
}
static void meant(unsigned threads) {
    #define CUP_ "a = Asset(\"SM_Cup\")\na.box((.1, .1, .1), at=(0, 0, .05), mat=\"Steel\")\n"
    #define TEX_(mat) CUP_ "a.texture({\"Steel\": " mat "}, size=128).done()\n"
    #define STAR_(at, more) TEX_("tex.like(\"paint\").add(tex.layer(color=\"#ff0000\", mask=tex.stamp(" at ", \"star\"" more ")))")
    static const Meant OF[] = {
        // The right question in another shape, and the wrong file.
        {TEX_("tex.like(\"clay\")"), "\"op\":\"query\",\"q\":{\"bounds\":\"SM_Cup\"}", "there is no query `bounds`; did you mean `bbox`?", NULL}, {NULL, "\"op\":\"query\",\"recipe\":\"m.star\",\"q\":{\"clearance\":[\"SM_Cup\"]}", "clearance is of two assets", NULL},
        {NULL, "\"op\":\"query\",\"recipe\":\"m.star\",\"q\":{\"section\":\"SM_Cup\"}", "section is an asset and a height", NULL}, {NULL, "\"op\":\"query\",\"recipe\":\"m.star\",\"q\":{\"at\":[1,2]}", "at is a place", NULL}, {NULL, "\"op\":\"query\",\"recipe\":\"m.star\",\"q\":{\"colour\":1}", "q is one of bbox", NULL},
        {NULL, "\"op\":\"view\",\"path\":\"m.star\",\"size\":90000", "size is the pixels of a side", NULL}, {NULL, "\"op\":\"build\",\"recipe\":\"m.sta\"", "no such file; did you mean m.star?", NULL}, {NULL, "\"op\":\"rig\",\"path\":\"m.star\"", "m.star makes no Figure, only SM_Cup", NULL},
        {NULL, "\"op\":\"build\",\"recipe\":\"m.star\",\"assets\":[\"SM_Cop\"]", "did you mean \\\"SM_Cup\\\"?", "it has"}, {NULL, "\"op\":\"build\",\"recipe\":\"a.glb\"", "it is a model's file, not a recipe", NULL}, {NULL, "\"op\":\"build\",\"recipe\":\"art.py\"", "it is Python, not a recipe", NULL},
        {NULL, "\"op\":\"brief\",\"path\":\"m.star\",\"set\":{\"musts\":[\"a lid\"]}", "a brief has no `musts`; did you mean `must`?", NULL},
        // Cut and tiled is told of the tool's own shapes, never of who brings points of their own or says what the material is.
        {"a = Asset(\"SM_Cup\")\na.box((.4, .3, .2), at=(0, 0, .1), mat=\"Oak\")\na.done()\n", "\"op\":\"build\"", "\"unfinished\"", NULL},
        {"a = Asset(\"SM_Cup\")\na.add(solid.mesh([(0, 0, 0), (.3, 0, 0), (0, .3, 0), (0, 0, .3)], [(0, 2, 1), (0, 1, 3), (1, 2, 3), (2, 0, 3)]), \"Oak\")\na.done()\n", "\"op\":\"build\"", "\"ok\":true", "unfinished"},
        {"a = Asset(\"SM_Cup\")\na.box((.4, .3, .2), at=(0, 0, .1), mat=\"Oak\")\na.done()\nmaterial(\"Oak\", rough=.4)\n", "\"op\":\"build\"", "\"ok\":true", "unfinished"},
        // As large as a house is said of what is well; what is empty is told once, and as that; a hull nobody sees past the thing itself.
        {"a = Asset(\"SM_Cup\")\na.box((12, 2, 3), at=(0, 0, 1.5), mat=\"Steel\")\na.done()\n", "\"op\":\"build\"", "\"large\":\"12 x 2 x 3 m\"", NULL}, {"a = Asset(\"SM_Cup\")\na.done()\n", "\"op\":\"build\"", "there is nothing in SM_Cup", "check the units"},
        {CUP_ "a.hull((10, 10, 10), at=(0, 0, 5))\na.done(collide=\"boxes\")\n", "\"op\":\"build\"", "m past what is seen", NULL}, {CUP_ "a.hull((.2, .2, .2), at=(0, 0, .1))\na.done(collide=\"boxes\")\n", "\"op\":\"build\"", "\"ok\":true", "past what is seen"},
        {TEX_("tex.like(\"cobble\")"), "\"op\":\"build\"", "\"ok\":true", NULL}, {TEX_("tex.like(\"Oak\")"), "\"op\":\"build\"", "\"ok\":true", NULL}, {TEX_("tex.like(\"cobbler\")"), "\"op\":\"build\"", "\"ok\":false", NULL}, {TEX_("tex.coat(\"#ffffff\", on=\"nothing\")"), "\"op\":\"build\"", "no ready material", NULL},
        {TEX_("tex.like(\"chrome\", rust=.5)"), "\"op\":\"build\"", "has nothing that `rust` changes", NULL}, {TEX_("tex.like(\"steel\", rust=.5, heat=.4)"), "\"op\":\"build\"", "\"ok\":true", "changes, so it does nothing"},
        {TEX_("tex.like(\"wood\", weave=\"twill\")"), "\"op\":\"build\"", "has nothing that `weave` changes", NULL}, {TEX_("tex.like(\"chrome\", rust=0)"), "\"op\":\"build\"", "\"ok\":true", "changes, so it does nothing"},
        {"tex.cover(\"Grass\", \"valley\")\n" CUP_ "a.done()\n", "\"op\":\"build\"", "tex.cover(\\\"Grass\\\") is of nothing", NULL},
        {STAR_("(0, -.05, .05), .04", ", dir=(0, -1, 0)"), "\"op\":\"build\"", "\"ok\":true", "a stamp at"}, {STAR_("(0, -.05, .05), .04", ""), "\"op\":\"build\"", "\"ok\":true", "a stamp at"},
        {STAR_("(0, -.05, .05), .04", ", dir=(0, 0, 1), deep=.001"), "\"op\":\"build\"", "falls on nothing of its material", NULL}, {STAR_("(0, -.5, .05), .04", ""), "\"op\":\"build\"", "is 0.45 m off the skin", NULL},
        {STAR_("(0, -.05, .05), .001", ""), "\"op\":\"build\"", "a stamp 1.0 mm", NULL},
        // A file's own UVs are kept through add() where they are asked for; a box's cannot be.
        {CUP_ "a.texture({\"Steel\": tex.like(\"paint\")}, size=64, uv=\"keep\").done()\n", "\"op\":\"build\"", "uv=\\\"wrap\\\"", NULL},
        {TEX_("tex.like(\"paint\")"), "\"op\":\"export\",\"dir\":\"art\"", "\"ok\":true", NULL},
        {"b = Asset(\"SM_B\")\nb.add(solid.file(\"art/SM_Cup.glb\"), \"Steel\")\nb.texture({\"Steel\": tex.like(\"paint\")}, size=64, uv=\"keep\").done()\n", "\"op\":\"build\"", "\"ok\":true", NULL},
        {TEX_("tex.like(\"paint\")"), "\"op\":\"build\"", "\"ok\":true", NULL},
        {NULL, "\"op\":\"build\",\"path\":\"m.star\",\"asset\":\"SM_Cup\"", "\"ok\":true", NULL}, {NULL, "\"op\":\"view\",\"name\":\"SM_Cup\",\"size\":\"96x64\",\"yaw\":20", "\"width\":96", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":[64,96],\"views\":\"front\"", "\"width\":96", NULL}, {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":\"large\"", "`size` is a number, not", NULL}, {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":64.4,\"zoom\":\"2\"", "\"width\":64", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":64,\"zoom\":\"3x\"", "`zoom` is a number, not", NULL}, {NULL, "\"op\":\"diff\",\"a\":\"SM_Cup\",\"b\":\"SM_Cup\",\"picture\":\"maybe\"", "`picture` is true or false", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":64,\"views\":\"left\"", "SM_Cup.sight", NULL}, {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":64,\"views\":[\"front\",\"back\"]", "SM_Cup.sight", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":64,\"views\":\"sideways\"", "views is sheet", NULL}, {NULL, "\"op\":\"view\",\"asset\":\"SM_Cup\",\"size\":64,\"turn\":20,\"from\":[[90,0]]", "\"ok\":false", NULL},
        // A moment of a clip, of a recipe's figure and of the file it made: as it stands then, in view and in a render, however that is said.
        {"f = Figure(\"SK_Arm\")\nf.bone(\"root\", None, (0, 0, 0))\nf.bone(\"arm\", \"root\", (0, 0, .2))\nf.add(solid.box((.1, .1, .2), at=(0, 0, .1)), \"Steel\", bone=\"root\")\n"
         "f.add(solid.box((.06, .06, .3), at=(0, 0, .33)), \"Oak\", bone=\"arm\")\nf.clip(\"Nod\", 1).keys(\"arm\", [(0, (0, 0, 0)), (.5, (80, 0, 0)), (1, (0, 0, 0))])\nf.done(lods=[])\n",
         "\"op\":\"export\",\"dir\":\"arm\",\"engine\":\"any\"", "\"ok\":true", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"from\":\"front\"", "0.48 high", "\"at\""}, {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"time\":0.5", "Nod, 0.5 s\",\"metres\":\"0.1 wide, 0.331 deep", NULL},
        {NULL, "\"op\":\"view\",\"path\":\"arm/SK_Arm.glb\",\"size\":64,\"clip\":\"Nod\",\"time\":0.5,\"near\":\"arm\"", "0.331 deep", NULL}, {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"clip\":\"Nodd\"", "did you mean \\\"Nod\\\"", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"clip\":\"Nod\",\"overlay\":\"faults\"", "leave out clip and time", NULL}, {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"overlay\":\"wire\"", "\"ok\":true", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"near\":\"[0,.1,.2,.05]\"", "0.05 m across", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"near\":[0,0.1,0.2,30,10,0.05]", "0.05 m across", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"near\":\"[0,.1,.2,.05,1]\"", "across=0.2 says", NULL},
        {NULL, "\"op\":\"view\",\"asset\":\"SK_Arm\",\"size\":64,\"near\":[0,0.1,0.2,-1]", "across=0.2 says", NULL},
        {NULL, "\"op\":\"render\",\"path\":\"arm/SK_Arm.glb\",\"clip\":\"Nod\",\"time\":0.5,\"size\":32,\"samples\":1", "\"ok\":true", NULL}, {NULL, "\"op\":\"render\",\"path\":\"m.star\",\"clip\":\"Nod\",\"size\":32", "of={", NULL}};
    meant_all(OF, sizeof OF / sizeof *OF, threads);
}
/// What a build says of what is broken, and that it says nothing of the same thing made well.
static void honest(unsigned threads) {
    #define BUILD_ "\"op\":\"build\""
    #define BEAST_ "f = Figure(\"SK_M\")\nf.bone(\"root\")\nf.bone(\"body\", \"root\", at=(0, 0, .2))\nf.add(solid.clay(unit=.01).ball((0, 0, 30), (12, 20, 12)).limb([(0, -18, 34, 4), (0, -40, 40, 1)], mark=\"horn\"), \"Skin\", bone=\"body\")\n"
    #define HORN_ "P = {\"Skin\": [tex.layer(color=\"#306030\"), tex.layer(color=\"#e0d0a0\", mask=tex.mark(\"horn\"))]}\n"
    #define FINE_(name, r) "a = Asset(\"" name "\")\na.add(solid.ball(.2, at=(0, 0, .2), seg=32), \"Skin\")\na.texture({\"Skin\": tex.like(\"oak\")}, size=256, high=[(solid.ball(" r ", at=(0, 0, .2), seg=96), \"Skin\")]).done()\n"
    #define ROW_(slid) "a = Asset(\"SM_Row\")\nfor i, y in enumerate([" slid "]):\n    a.box((.02, .02, .008), at=(i * .025, 0, .004), mat=\"Key\")\n    a.box((.008, .01, .0006), at=(i * .025, y, .0083), mat=\"Mark\")\n" \
        "a.texture({\"Key\": tex.like(\"plastic\"), \"Mark\": tex.like(\"steel\")}, size=256).done()\n"
    #define HATCH_ "a = Asset(\"SM_Floor\")\na.add(solid.box((4, 4, .2), at=(0, 0, .1)).cut(solid.box((.9, .9, 1), at=(.8, .6, .1))), \"Oak\")\n"
    #define POT_(turn) "f = Figure(\"SK_Pot\")\nf.bone(\"root\")\nf.bone(\"pot\", \"root\", at=(0, 0, .1))\nf.bone(\"leg\", \"root\", at=(.3, 0, .3))\n" \
        "f.add(solid.lathe([(0, 0), (.2, 0), (.25, .15), (.2, .3), (.19, .3), (.24, .15), (.19, .01), (0, .01)], seg=48), \"Clay\", bone=\"pot\")\nf.add(solid.tube([(.3, 0, .3), (.45, 0, .35), (.6, 0, .05)], .02), \"Leg\", bone=\"leg\")\nf.done()\n" \
        "c = f.clip(\"Tuck\", 1)\nc.key(0, \"leg\", rot=(0, 0, 0))\nc.key(.5, \"leg\", rot=(0, 0, " turn "))\nc.key(1, \"leg\", rot=(0, 0, 0))\n"
    #define LID_(turn) "g = Figure(\"SK_Chest\")\ng.bone(\"root\")\ng.bone(\"lid\", \"root\", at=(0, .15, .2))\ng.add(solid.box((.4, .3, .2), at=(0, 0, .1)).cut(solid.box((.38, .28, .2), at=(0, 0, .12))), \"Oak\", bone=\"root\")\n" \
        "g.add(solid.box((.4, .3, .02), at=(0, 0, .212), bev=.003), \"Lid\", bone=\"lid\")\ng.done()\nk = g.clip(\"Open\", 1)\nk.key(0, \"lid\", rot=(0, 0, 0))\nk.key(1, \"lid\", rot=(" turn ", 0, 0))\n"
    #define TILT_(mask) "a = Asset(\"SM_Pot\")\na.add(solid.cyl(.1, .3, at=(0, 0, .2), rot=(30, 0, 0)), \"Clay\")\na.texture({\"Clay\": tex.layer(color=\"#a06030\", mask=" mask ")}, size=128).done()\n"
    #define TEA_(turn) "a = Asset(\"SM_Cup\")\na.add(solid.lathe([(0, 0), (.04, 0), (.045, .1), (.042, .1), (.037, .004), (0, .004)], seg=48), \"Ceramic\")\n" \
        "a.add(solid.surface(lambda u, v: (.039 * u * cos(6.28318 * v), " turn ".039 * u * sin(6.28318 * v), .08), 8, 48), \"Tea\")\na.done()\n"
    #define ROUND_ "def gon(r, n): return [(r * cos(radians(i * 360 / n)), r * sin(radians(i * 360 / n))) for i in range(n)]\n"
    static const Meant OF[] = {
        // A mark its maker gave a clay is there for the paint of a figure too; and one that is on nothing is told.
        {BEAST_ HORN_ "f.texture(P, size=128).done(lods=[])\n", BUILD_, "\"ok\":true", "nothing of this has that mark"},
        {"solid.clay(unit=.01).ball((0, 0, 5), 5, mark=\"horn\")\n" HORN_ "a = Asset(\"SM_Cup\")\na.box((.1, .1, .1), at=(0, 0, .05), mat=\"Skin\")\na.texture(P, size=128).done()\n", BUILD_, "nothing of this has that mark", NULL},
        {"a = Asset(\"SM_H\")\na.add(room.goods(\"hoard\", color=\"gold\"), \"Gold\")\na.done()\n", BUILD_, "should be a colour such as", NULL},
        // An edge cut off flat is one step, and is meant; a round one that shows is mended on the box.
        {"a = Asset(\"SM_Box\")\na.add(solid.box((.4, .3, .2), at=(0, 0, .1), bev=.05, seg=1), \"Steel\")\na.done()\n", BUILD_, "\"tris\":44", "coarse"},
        {"a = Asset(\"SM_Box\")\na.box((.4, .3, .2), at=(0, 0, .1), bev=.05, mat=\"Steel\")\na.done()\n", BUILD_, "seg=4 on the box", "lathe"},
        // A fine mesh that lies under the skin it is baked on, and one that lies on it.
        {FINE_("SM_Under", ".185"), BUILD_, "\"ok\":true", "is baked dark"}, {FINE_("SM_Over", ".203"), BUILD_, "\"ok\":true", "is baked dark"},
        // A row of letters that slid, all by as much; and things that lie here and there on others, a buckle on its strap.
        {ROW_(".005, .005, .005, .005"), BUILD_, "sits 5.0 mm off the middle", NULL}, {ROW_(".0035, .005, .0072, 0"), BUILD_, "\"ok\":true", "off the middle"},
        // What stands for a floor in the engine: a slab through its hatch, or its own shape; a stair that a slope stands for is meant.
        {HATCH_ "a.hull((4, 4, .2), at=(0, 0, .1))\na.done(collide=\"boxes\")\n", BUILD_, "a body can't pass at", NULL}, {HATCH_ "a.done(collide=\"mesh\")\n", BUILD_, "\"ok\":true", "a body can't pass at"},
        {ROUND_ "a = Asset(\"SM_Tower\")\na.add(solid.cyl(2, 3, at=(0, 0, 1.5), seg=96).cut(solid.cyl(1.7, 4, at=(0, 0, 1.5), seg=96)).cut(solid.box((1, 1, 2.1), at=(0, -1.85, 1.05))), \"Stone\")\na.done(collide=\"mesh\")\n", BUILD_, "\"ok\":true", "a body can't pass at"},
        {ROUND_ "a = Asset(\"SM_Ring\")\na.add(solid.sheet(gon(3, 96), [gon(2, 96)], .12, at=(0, 0, .06), rot=(0, 0, 0), bev=.01), \"Stone\")\na.done(collide=\"mesh\")\n", BUILD_, "\"ok\":true", "a body can't pass at"},
        {"a = Asset(\"SM_Step\")\nfor i in range(3): a.add(solid.box((1.2, .3, .15 * (i + 1)), at=(0, i * .3, .075 * (i + 1))), \"Stone\")\na.hull((1.2, .9, .45), at=(0, .3, .225))\na.done(collide=\"boxes\")\n", BUILD_, "\"ok\":true", "a body can't pass at"},
        // A stiff leg that turns down through a pot, and one that stops short of it.
        {POT_("150"), BUILD_, "mm through the", NULL}, {POT_("60"), BUILD_, "\"ok\":true", "mm through the"},
        {LID_("-100"), BUILD_, "\"ok\":true", "mm through the"}, {LID_("60"), BUILD_, "mm through the", NULL},
        // An open sheet that looks down into its cup, and one that looks up.
        {TEA_("-"), BUILD_, "an open sheet of Tea", NULL}, {TEA_(""), BUILD_, "\"ok\":true", "an open sheet of"},
        // What an insect is painted with stays, where something else is named.
        {"f = Figure(\"SK_Bug\")\nf.insect(\"beetle\", long=.3)\nf.add(solid.ball(.01, at=(0, 0, .1)), \"Cap\", bone=\"abdomen_1\")\nf.texture({\"Cap\": tex.like(\"brass\")}, size=256).done(lods=[])\n", BUILD_, "\"ok\":true", "unpainted"},
        // The slack of a leash lies on the floor.
        {"f = Figure(\"SK_Cloud\")\nf.bone(\"root\")\nf.bone(\"puff\", \"root\", at=(0, 0, 1.2))\nf.bone(\"peg\", \"root\", at=(1.2, 0, .012))\nf.add(solid.ball(.3, at=(0, 0, 1.4)), \"Cloud\", bone=\"puff\")\nf.add(solid.ball(.03, at=(1.2, 0, .03)), \"Peg\", bone=\"peg\")\n"
         "f.chain(\"puff@0\", to=\"peg\", long=2.4, rope=.012)\nf.done(lods=[])\n", BUILD_, "\"ok\":true", "through the floor"},
        // Places of a part as it was before it was turned.
        {TILT_("tex.axis(\"r\", at=(0, 0, .2), rot=(30, 0, 0)).step(.1, .2)"), BUILD_, "\"ok\":true", NULL}, {TILT_("tex.axis(\"u\", rot=(30, 0, 0))"), BUILD_, "has no at= or rot=", NULL}, {TILT_("tex.axis(\"w\")"), BUILD_, "degrees round z", NULL}};
    meant_all(OF, sizeof OF / sizeof *OF, threads);
}
/// What those met who made a .glb with their own code and had this program look at it: words a shell carries, a sheet that is no ribbon, what is told of a camera
/// that looks past, and of a part that turns.
static void by_hand(unsigned threads) {
    static const char STAND[] = "a = Asset(\"SM_Stand\")\na.box((.4, .3, .02), at=(0, 0, .01), mat=\"Steel\")\na.box((.02, .02, .5), at=(.2, .1, .25), mat=\"Oak\")\na.done()\n";
    static const struct { const char *said, *is; } LOOSE[] = {
        {"[.22, -.5, 1., +3, (1, 2,), True, None, 'a\\'\"b.5']", "[0.22,-0.5,1.0,3,[1,2],true,null,\"a'\\\"b.5\"]"}, {"{'from': (0, -.4, .5), 'far': False,}", "{\"from\":[0,-0.4,0.5],\"far\":false}"},
        {"{\"a\": \"True .5 (x)\"}", "{\"a\":\"True .5 (x)\"}"}, {"[1e+3, 1.5e-2]", "[1e+3,1.5e-2]"}, {"[.4,-.22,.5}", NULL}, {"Trueish", NULL}, {"", NULL}, {"'open", NULL}, {"[1..2]", NULL}, {"front", NULL}};
    static const struct { const char *req, *has, *hasnt; } ASK[] = {
        {"\"op\":\"export\",\"recipe\":\"stand.star\",\"dir\":\"any\",\"engine\":\"any\"", "\"ok\":true", NULL},
        {"\"op\":\"check\",\"path\":\"any/SM_Stand.glb\",\"more\":\"hole\"", "\"hole\":\"none\"", NULL}, {"\"op\":\"check\",\"path\":\"any/SM_Stand.glb\",\"more\":\"parts\"", "\"parts\":[", NULL},
        {"\"op\":\"check\",\"path\":\"any/SM_Stand.glb\",\"more\":\"all\"", "x, -z, y of the file", NULL}, {"\"op\":\"check\",\"path\":\"any/SM_Stand.glb\",\"more\":\"none\"", "more has no `none`", NULL},
        {"\"op\":\"build\",\"recipe\":\"stand.star\",\"assets\":\"SM_Nix\"", "\"ok\":false", NULL},
        {"\"op\":\"query\",\"recipe\":\"any/SM_Stand.glb\",\"q\":{\"turn\":\"nix\"}", "has no node nix; it has", NULL}, {"\"op\":\"query\",\"recipe\":\"any/SM_Stand.glb\",\"q\":{\"turn\":\"SM_Stand\",\"axis\":\"up\"}", "axis is x, y or z", NULL},
        {"\"op\":\"query\",\"recipe\":\"any/SM_Stand.glb\",\"q\":{\"turn\":\"SM_Stand\",\"deg\":9}", "turn has no `deg`", NULL}, {"\"op\":\"query\",\"recipe\":\"any/SM_Stand.glb\",\"q\":{\"turn\":\"SM_Stand\",\"to\":1e9}", "to is how many degrees", NULL},
        {"\"op\":\"query\",\"recipe\":\"any/SM_Stand.glb\",\"q\":{\"turn\":\"SM_Stand\"}", "nothing is left that it could meet", NULL}, {"\"op\":\"query\",\"recipe\":\"stand.star\",\"q\":{\"turn\":\"SM_Stand\"}", "turn is asked of a .glb", NULL},
        {"\"op\":\"view\",\"path\":\"any/SM_Stand.glb\",\"turn\":20,\"views\":[\"front\",\"back\"]", "from, or views, says where", NULL}, {"\"op\":\"view\",\"path\":\"any/SM_Stand.glb\",\"turn\":20,\"from\":[\"front\",\"back\"]", "from, or views, says where", NULL},
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":2,\"floor\":\"none\"", "\"ok\":true", "nothing is known"},
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":2,\"floor\":\"flurb\"", "floor: nothing is known of", NULL}, {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":2,\"floor\":\"oak\"", "\"ok\":true", "nothing is known"},
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":2,\"floor\":{\"color\":[0.1,0.2,0.3]}", "\"ok\":true", NULL},
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":2,\"mats\":{\"Oak\":\"flurb\"}", "Oak: nothing is known of", NULL},
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":2,\"camera\":{\"from\":[0,-3,1],\"to\":[0,-8,1]}", "it lies from [-0.2, -0.15, ", NULL},
        // Dark by the light it stands in, and dark of itself.
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":8,\"exposure\":-5,\"mats\":{\"*\":{\"color\":\"#a0a0a0\",\"metal\":0,\"rough\":1}}", "its own colours 0.6", NULL},
        {"\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":48,\"samples\":8,\"mats\":{\"*\":{\"color\":\"#141414\",\"metal\":0,\"rough\":1,\"shine\":0}}", "\"ok\":true", "it is dark"}};
    static const char *const CALLS[] = {"view", "render", "check", "query", "spec", "stop", "serve", "grain", "stats"};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    mem_open(&m);
    for (size_t i = 0; i < sizeof LOOSE / sizeof *LOOSE; i++) {
        const Tree *t = service_loose(&m, jot_t(LOOSE[i].said), &w);
        const char *is = t ? jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, t, false))) : NULL;
        if (!is != !LOOSE[i].is || (is && strcmp(is, LOOSE[i].is))) SAY("%s is read as %s\n", LOOSE[i].said, is ? is : "nothing");
        if (!is && i == 4 && (w.line != 1 || w.column != 12)) SAY("%s is wrong at %zu:%zu\n", LOOSE[i].said, w.line, w.column);
    }
    for (size_t i = 0; i < sizeof CALLS / sizeof *CALLS; i++) {
        const Text t = service_help(&m, CALLS[i]);
        const char *head = jot_fmt(&m, "relay-art %s", CALLS[i]);
        if (t.n < strlen(head) || memcmp(t.p, head, strlen(head))) SAY("%s: no help\n", CALLS[i]);
        if (i < 4 && !memmem(t.p, t.n, "Its options", 11)) SAY("%s: its options are not told\n", CALLS[i]);
    }
    if (service_help(&m, "vie").n || service_help(&m, "").n) SAY("a call there is none of has help\n");
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 28});
    put(fmt3(&m, root, "stand.star"), STAND, sizeof STAND - 1);
    for (int again = 0; again < 2; again++) for (size_t i = 0; i < sizeof ASK / sizeof *ASK; i++) {
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s,\"root\":\"%s\"}", ASK[i].req, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (!strstr(said, ASK[i].has) || (ASK[i].hasnt && strstr(said, ASK[i].hasnt))) SAY("%s does not say %s, or says %s:\n%s\n", ASK[i].req, ASK[i].has, ASK[i].hasnt ? ASK[i].hasnt : "", said);
    }
    // Four large sides stand two by two, and four cameras in one picture as large as each is shown alone, told in their order.
    const Tree *sides = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"view\",\"path\":\"any/SM_Stand.glb\",\"from\":[\"front\",\"left\",\"back\",\"right\"],\"size\":800,\"root\":\"%s\"}", root)), &w), -1);
    const Tree *eyes = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{\"op\":\"render\",\"path\":\"any/SM_Stand.glb\",\"size\":300,\"samples\":1,\"camera\":[{\"name\":\"near\",\"turn\":10},{\"turn\":90},{\"turn\":180}],\"root\":\"%s\"}", root)), &w), -1);
    const Tree *of[2] = {jot_get(sides, "path"), jot_get(eyes, "preview")};
    for (int i = 0; i < 2; i++) {
        Bytes b = {0};
        Wrong no;
        Text t;
        if (!jot_word(of[i], &t) || !file_load(&m, fmt3(&m, root, jot_word_of(&m, t)), 1 << 26, &b, &no) || b.n < 24) { SAY("no sheet of %s\n", i ? "cameras" : "sides"); continue; }
        const unsigned wide = (unsigned)b.p[18] << 8 | b.p[19], high = (unsigned)b.p[22] << 8 | b.p[23];
        if (wide > 2 * high || high > 2 * wide || wide < 600) SAY("a sheet of %s is %u by %u\n", i ? "cameras" : "sides", wide, high);
    }
    if (!strstr(jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, eyes, false))), "all 3 in one picture, by rows: near, 2, 3")) SAY("which camera is where is not told: %.*s\n", TREE_T(jot_text(&m, eyes, false)));
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("what was made by hand is looked at as its maker asks");
}
/// Whether a thing of JSON says null somewhere: glTF has none.
static bool nothing_in(const Tree *t) { if (t->kind == JSON_NULL) return true; bool is = false; if (t->kind == JSON_OBJECT || t->kind == JSON_LIST) for (size_t i = 0; i < t->n; i++) is |= nothing_in(t->p[i].is); return is; }
static const Tree *gltf_of(Mem *m, const char *path, Bytes *b) {
    Wrong no;
    JsonWrong w;
    *b = (Bytes){0};
    if (!file_load(m, path, 1 << 26, b, &no) || b->n < 20) { SAY("%s: %s\n", path, no.why); return jot_null(m); }
    const size_t n = (size_t)b->p[12] | (size_t)b->p[13] << 8 | (size_t)b->p[14] << 16;
    const Tree *t = n <= b->n - 20 ? jot_read(m, (Text){(const char *)b->p + 20, n}, &w) : NULL;
    return t ? t : jot_null(m);
}
/// What goes to other people's programs, and what comes from them: a drawn thing, whose files said null; one for any program, whole in itself; a box as three of them write it.
static void elsewhere(unsigned threads) {
    static const char DRAWN[] = "look(\"toon\")\na = Asset(\"SM_Pot\")\na.box((.4, .3, .3), mat=\"Oak\")\na.done()\n",
        WALL[] = "a = Asset(\"SM_Wall\")\na.box((2, .3, 2), at=(0, 0, 1), mat=\"Bricks\", wear_all=.5)\na.box((.3, .3, .3), at=(0, -.4, .2), mat=\"Gold\")\na.done(collide=\"box\")\ntex.tile(\"T_Bricks\", tex.like(\"brick\"), size=256, metres=2)\n",
        OBJ[] = "mtllib a.mtl\nv 0 0 0\nv 1 0 0\nv 0 2 0\nv 1 2 0\nv 0 0 3\nv 1 0 3\nv 0 2 3\nv 1 2 3\nusemtl Red\nf 1 3 4 2\nf 5 6 8 7\nf 1 2 6 5\nf 3 7 8 4\nf 1 5 7 3\nf 2 4 8 6\n", MTL[] = "newmtl Red\nKd .8 .05 .04\n",
        PLY[] = "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\nelement face 1\nproperty list uchar int vertex_indices\nend_header\n0 0 0\n1 0 0\n0 0 1\n3 0 1 2\n",
        STL[] = "solid a\nfacet normal 0 0 0\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 0 1\nendloop\nendfacet\nendsolid a\n";
    static const struct { const char *req, *has; } ASK[] = {
        {"\"op\":\"export\",\"recipe\":\"drawn.star\",\"dir\":\"ue\"", "\"ok\":true"}, {"\"op\":\"export\",\"recipe\":\"wall.star\",\"dir\":\"any\",\"engine\":\"any\"", "\"ok\":true"},
        {"\"op\":\"export\",\"recipe\":\"drawn.star\",\"dir\":\"dry\",\"engine\":\"any\"", "ink lines"},
        {"\"op\":\"check\",\"path\":\"a.obj\"", "12 tris, 1 part, 1 loose piece, 1 material; 1.000 x 3.000 x 2.000 m"}, {"\"op\":\"check\",\"path\":\"a.ply\"", "1 tris"}, {"\"op\":\"check\",\"path\":\"a.stl\"", "1 tris"},
        {"\"op\":\"convert\",\"path\":\"a.obj\",\"out\":\"b.glb\"", "\"ok\":true"}, {"\"op\":\"check\",\"path\":\"a.dae\"", ".dae is not read: from the program that made it, export a .glb"}, {"\"op\":\"adopt\",\"path\":\"a.dae\"", ".dae is not read"}};
    char dir[ROOM]; room_in(dir, "art-service-XXXXXX");
    Mem m;
    JsonWrong w;
    mem_open(&m);
    const char *root = work_in(&m, dir);
    Service *v = service_open(&(ServiceSet){.threads = threads, .shelf = fmt3(&m, dir, "shelf"), .keep = 1 << 28});
    put(fmt3(&m, root, "drawn.star"), DRAWN, sizeof DRAWN - 1); put(fmt3(&m, root, "wall.star"), WALL, sizeof WALL - 1); put(fmt3(&m, root, "a.obj"), OBJ, sizeof OBJ - 1); put(fmt3(&m, root, "a.mtl"), MTL, sizeof MTL - 1);
    put(fmt3(&m, root, "a.ply"), PLY, sizeof PLY - 1); put(fmt3(&m, root, "a.stl"), STL, sizeof STL - 1); put(fmt3(&m, root, "a.dae"), "<COLLADA/>", 10);
    for (size_t i = 0; i < sizeof ASK / sizeof *ASK; i++) {
        const Tree *a = service_handle(v, &m, jot_read(&m, jot_t(jot_fmt(&m, "{%s,\"root\":\"%s\"}", ASK[i].req, root)), &w), -1);
        const char *said = jot_fmt(&m, "%.*s", TREE_T(jot_text(&m, a, false)));
        if (!strstr(said, ASK[i].has)) SAY("%s does not say %s:\n%s\n", ASK[i].req, ASK[i].has, said);
    }
    Bytes b;
    const Tree *drawn = gltf_of(&m, fmt3(&m, root, "ue/SM_Pot.glb"), &b), *wall = gltf_of(&m, fmt3(&m, root, "any/SM_Wall.glb"), &b), *mats = jot_get(wall, "materials"), *nodes = jot_get(wall, "nodes"), *pics = jot_get(wall, "images");
    if (drawn->kind != JSON_OBJECT || nothing_in(drawn)) SAY("a drawn thing's file says null, which is no glTF\n");
    const Tree *dry = jot_get(gltf_of(&m, fmt3(&m, root, "dry/SM_Pot.glb"), &b), "materials");
    if (dry->kind != JSON_LIST || dry->n != jot_get(drawn, "materials")->n - 1) SAY("one for any program is black with ink from behind\n");
    wall = gltf_of(&m, fmt3(&m, root, "any/SM_Wall.glb"), &b);
    if (wall->kind != JSON_OBJECT || nothing_in(wall)) SAY("one for any program says null\n");
    for (size_t i = 0; nodes->kind == JSON_LIST && i < nodes->n; i++) { Text t; if (jot_word(jot_get(nodes->p[i].is, "name"), &t) && jot_starts(t, "UCX_")) SAY("one for any program has a hull in it\n"); }
    if (mats->kind != JSON_LIST || mats->n != 2) SAY("one for any program has %zu materials\n", mats->n);
    for (size_t i = 0; mats->kind == JSON_LIST && i < mats->n; i++) if (jot_get(mats->p[i].is, "pbrMetallicRoughness")->kind != JSON_OBJECT) SAY("one for any program leaves a material to its name\n");
    if (pics->kind != JSON_LIST || !pics->n) SAY("one for any program has no picture\n");
    for (size_t i = 0; pics->kind == JSON_LIST && i < pics->n; i++) if (!jot_none(jot_get(pics->p[i].is, "uri"))) SAY("one for any program has a picture that lies beside it\n");
    if (memmem(b.p, b.n, "\"COLOR_0\"", 9)) SAY("one for any program shows its wear as a colour\n");
    const Tree *red = jot_at(jot_get(jot_get(jot_at(jot_get(gltf_of(&m, fmt3(&m, root, "b.glb"), &b), "materials"), 0), "pbrMetallicRoughness"), "baseColorFactor"), 0);
    double x = 0.;
    if (!jot_f64(red, &x) || fabs(x - .8) > 1e-3) SAY("an .obj's red is %g\n", x);
    service_close(v);
    walk(dir, true);
    mem_close(&m);
    puts("elsewhere: whole in itself, and theirs are read");
}
int main(int argc, char **argv) {
    // The real card belongs to who works at this machine: none of what is made up here goes to it.
    setenv("RELAY_ART_GPU", "0", 1);
    if (argc > 1 && !strcmp(argv[1], "asks")) return guard_work(argc - 2, argv + 2);
    // As the program's own `mcp` and the daemon it starts.
    if (argc == 3 && !strcmp(argv[1], "session")) return mcp_serve(argv[2]);
    if (argc == 2 && !strcmp(argv[1], "serve")) { Mem m; mem_open(&m); return serve_start(&m, &(ServeSet){.socket = serve_socket(&m), .idle = 60., .shelf = serve_shelf(&m), .program = OURS, .left = lots}) ? 3 : 0; }
    if (argc == 4 && !strcmp(argv[1], "serves")) { Mem m; mem_open(&m); printf("it does not serve: %s\n", serve_start(&m, &(ServeSet){.socket = argv[2], .idle = 60., .shelf = argv[3], .program = OURS, .left = lots})); return 3; }
    if (argc != 3 && !(argc == 4 && !strcmp(argv[1], "mixed"))) return 2;
    if (!strcmp(argv[1], "calls")) calls(atoi(argv[2]), 41);
    else if (!strcmp(argv[1], "more")) calls(atoi(argv[2]), 97);
    else if (!strcmp(argv[1], "side")) side(atoi(argv[2]));
    else if (!strcmp(argv[1], "daemon")) daemon_(atoi(argv[2]));
    else if (!strcmp(argv[1], "falls")) falls(atoi(argv[2]), false);
    else if (!strcmp(argv[1], "ends")) falls(atoi(argv[2]), true);
    else if (!strcmp(argv[1], "states")) states();
    else if (!strcmp(argv[1], "twins")) twins();
    else if (!strcmp(argv[1], "mixed")) mixed(argv[2], argc > 3 ? atoi(argv[3]) : 0);
    else if (!strcmp(argv[1], "spoilt")) spoilt();
    else if (!strcmp(argv[1], "sweep")) sweep(atoi(argv[2]));
    else if (!strcmp(argv[1], "left")) left();
    else if (!strcmp(argv[1], "hunted")) hunted(atoi(argv[2]));
    else if (!strcmp(argv[1], "tally")) tally(atoi(argv[2]));
    else if (!strcmp(argv[1], "tiles")) tiles((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "covers")) covers((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "marks")) marks((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "small")) smalls((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "elsewhere")) elsewhere((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "one")) in_one((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "settled")) settled((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "clay")) clay((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "onto")) onto((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "glass")) glass();
    else if (!strcmp(argv[1], "eyes")) eyes();
    else if (!strcmp(argv[1], "torn")) torn((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "both")) both((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "own")) own((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "photo")) on_photo();
    else if (!strcmp(argv[1], "typed")) typed();
    else if (!strcmp(argv[1], "meant")) meant((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "honest")) honest((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "byhand")) by_hand((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "kits")) kits((unsigned)atoi(argv[2]));
    else if (!strcmp(argv[1], "turns")) turns(atoi(argv[2]));
    else if (!strcmp(argv[1], "adopts")) adopts();
    else if (!strcmp(argv[1], "lean")) lean();
    else if (!strcmp(argv[1], "alone")) alone(atoi(argv[2]));
    else if (!strcmp(argv[1], "starts")) starts(atoi(argv[2]));
    else if (!strcmp(argv[1], "follows")) follows(atoi(argv[2]));
    else if (!strcmp(argv[1], "outlives")) outlives();
    else if (!strcmp(argv[1], "again")) again();
    else if (!strcmp(argv[1], "rests")) rests();
    else if (!strcmp(argv[1], "idles")) idles();
    else if (!strcmp(argv[1], "putin")) putin();
    else if (!strcmp(argv[1], "listed")) listed(atoi(argv[2]));
    else if (!strcmp(argv[1], "shared")) shared(atoi(argv[2]));
    else if (!strcmp(argv[1], "trim")) trim(atoi(argv[2]));
    else return 2;
    return 0;
}
