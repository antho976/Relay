// The versions kept of a recipe (since/kept.c) as somebody else may have left them: any list of them, and any ask over it. The first line is the ask, the rest
// the list. What is made is one box as long as the recipe's text, so that a run is over in a moment; whatever is said, nothing is written elsewhere.
#define OWN_CHANGES
#include "fuzz/fuzz_text.h"
#include "since/in.h"
#include "view/folder.h"
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>
static const char LIST_[] = ".relay-art/snap/a/snaps.json", NOW[] = "now it is a longer one", *const FILES_[] = {"a.star", "more/b.txt"};
static const char *const ASKS[] = {"{\"path\":\"a.star\"}", "{\"path\":\"a.star\",\"against\":\"one\"}", "{\"path\":\"a.star\",\"back\":\"one\"}", "{\"path\":\"a.star\",\"back\":1}", "{\"path\":\"a.star\",\"label\":\"two\",\"against\":\"before\"}"};
static char dir[] = "/tmp/art-fuzz-XXXXXX";
static const char *root;
static Mem room;
static Bytes real_;
static void gone(const char *at_) {
    DIR *d = opendir(at_);
    char at[4096];
    if (!d) return;
    for (struct dirent *e; (e = readdir(d));) {
        struct stat s;
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..") || snprintf(at, sizeof at, "%s/%s", at_, e->d_name) >= (int)sizeof at || lstat(at, &s)) continue;
        if (S_ISDIR(s.st_mode)) gone(at); else unlink(at);
    }
    closedir(d);
    rmdir(at_);
}
static void end(void) { gone(dir); }
static bool things(void *of, Mem *m, const SinceAt *at, SinceThings *out, BodyNames *files, Doc **bad) {
    Bytes b;
    const char *why;
    (void)of;
    for (int i = 0; i < 2; i++) PUSH(m, *files, SPOT(FILES_, i));
    if (!folder_read(m, at->root, at->rel, &b, &why)) { *bad = folder_fail(m, why); return false; }
    size_t *long_ = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *long_);
    *long_ = b.n;
    PUSH(m, *out, ((SinceThing){.name = "SM_A", .key = ask_say(m, "%064zx", b.n), .of = long_}));
    return true;
}
static bool body(void *of, Mem *m, const SinceThing *t, BodyOf *out, Doc **bad) {
    static const uint32_t SIDES[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    static const char *const MATS[] = {"Oak"};
    const float x = 0.01f * (float)(*(const size_t *)t->of % 1000 + 1);
    V3s at = {0};
    Tris tris = {0};
    Mesh *s = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *s);
    (void)of;
    (void)bad;
    for (int i = 0; i < 8; i++) PUSH(m, at, v3(i & 1 ? x : 0.f, i & 2 ? 0.1f : 0.f, i & 4 ? 0.1f : 0.f));
    for (int i = 0; i < 12; i++) PUSH(m, tris, ((Tri){{SPOT(SIDES, i)[0], SPOT(SIDES, i)[1], SPOT(SIDES, i)[2]}}));
    *s = mesh_of_tris(m, at, tris);
    *out = review_asset(m, t->name, s, MATS, 1, NULL, (Text){"", 0});
    Material g = material_plain();
    g.name = "Oak";
    PUSH(m, out->looks, g);
    return true;
}
static const SinceMaker MAKER = {NULL, things, body};
static void put(const char *rel, const void *p, size_t n) {
    Mem m;
    const char *why;
    mem_open(&m);
    if (!folder_write(&m, root, rel, p, n, &why)) give_up(why);
    mem_close(&m);
}
static void ask(const uint8_t *p, size_t n) {
    Mem m;
    Json j;
    JsonWrong w;
    mem_open(&m);
    if (json_read(&m, p, n, &j, &w) && j.kind == JSON_OBJECT) {
        const Doc *d = since_call(&m, star_open(&m, NULL), root, &j, &MAKER, 1);
        JsonOut o = json_out(&m, false);
        stuff_doc_put(&o, d);
        LOOK(o.to);
        Json back;
        if (!json_read(&m, o.to.p, o.to.n, &back, &w)) give_up("an answer that is no JSON");
        const Json *no = json_get(&back, "error");
        if (json_get(&back, "ok")->kind == JSON_FALSE && json_get(no, "message")->kind != JSON_TEXT) give_up("a no without a reason");
    }
    mem_close(&m);
}
/// Two versions as the calls leave them, and a file beside the worktree that nobody may touch.
static void begin(void) {
    if (root) return;
    if (!mkdtemp(dir)) give_up("no folder");
    atexit(end);
    mem_open(&room);
    const char *work = ask_say(&room, "%s/work", dir), *why;
    if (mkdir(work, 0777)) give_up("no folder");
    root = dir;
    put("out.txt", "mine", 4);
    root = work;
    put(FILES_[1], "one", 3);
    for (int i = 0; i < 2; i++) { put(FILES_[0], i ? NOW : "first", i ? sizeof NOW - 1 : 5); const char *a = i ? ASKS[0] : "{\"path\":\"a.star\",\"label\":\"one\"}"; ask((const uint8_t *)a, strlen(a)); }
    if (!folder_read(&room, root, LIST_, &real_, &why)) give_up(why);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    begin();
    const char *a = SPOT(ASKS, seed / 7 % (sizeof ASKS / sizeof *ASKS));
    const size_t long_ = strlen(a);
    if ((!n || seed % 29 == 0) && long_ + 1 + real_.n <= most_) { copy(p, a, long_); p[long_] = '\n'; copy(p + long_ + 1, real_.p, real_.n); n = long_ + 1 + real_.n; }
    size_t cut = 0;
    while (cut < n && p[cut] != '\n') cut++;
    if (cut >= n || seed % 5 == 0) return text_changed(p, n, most_, seed / 5);
    return cut + 1 + text_changed(p + cut + 1, n - cut - 1, most_ - cut - 1, seed / 5);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    begin();
    size_t cut = 0;
    while (cut < n && p[cut] != '\n') cut++;
    if (cut >= n) return 0;
    put(FILES_[0], NOW, sizeof NOW - 1);
    put(FILES_[1], "one", 3);
    // None: the one there is.
    if (n - cut > 1) put(LIST_, p + cut + 1, n - cut - 1); else put(LIST_, real_.p, real_.n);
    ask(p, cut);
    Mem m;
    Bytes b;
    const char *why;
    mem_open(&m);
    if (!folder_read(&m, dir, "out.txt", &b, &why) || b.n != 4 || memcmp(b.p, "mine", 4)) give_up("a file outside was written over");
    if (!access(ask_say(&m, "%s/.git", root), F_OK)) give_up("something was written into git's own");
    mem_close(&m);
    return 0;
}
