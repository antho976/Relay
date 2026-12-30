// A model from outside looked at by its maker (c/onlook): whatever its bytes are, it is refused with a reason, or there is a sheet and a camera that can be stood at again.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "fuzz/fuzz_glb.h"
#include "onlook/onlook.h"
#include "view/folder.h"
static char top[40];
static void end(void) { char t[80]; snprintf(t, sizeof t, "rm -r %s", top); if (system(t)) return; }
static void ask(Mem *m, OnlookKept *k, const char *root, const char *t) {
    Json j;
    JsonWrong w;
    if (!json_read(m, t, strlen(t), &j, &w)) give_up("the test's own question");
    const Doc *d = onlook_call(m, k, &(OnlookWith){.root = root, .threads = 1}, &j), *why = stuff_doc_get(d, "error");
    JsonOut o = json_out(m, false);
    if (!why && !stuff_doc_get(d, "path")) give_up("neither a sheet nor a reason");
    stuff_doc_put(&o, d);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static OnlookKept *k;
    static Mem own;
    if (!k) {
        memcpy(top, "/tmp/relay-onlook-XXXXXX", 25);
        if (!mkdtemp(top)) give_up("no folder to be had");
        atexit(end);
        mem_open(&own);
        k = onlook_kept(&own);
    }
    Mem m;
    const char *why;
    mem_open(&m);
    if (!folder_write(&m, top, "x.glb", p, n, &why)) give_up(why);
    ask(&m, k, top, "{\"path\":\"x.glb\",\"from\":[\"front\",\"top\"],\"show\":[\"clay\",\"color\",\"texels\"],\"size\":[1,null,2]}");
    ask(&m, k, top, "{\"path\":\"x.glb\",\"near\":[40,60],\"show\":\"color\"}");
    // What it holds goes, so that what is not given back shows.
    onlook_let(k);
    mem_close(&m);
    return 0;
}
