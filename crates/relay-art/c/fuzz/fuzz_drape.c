// A maker's cloth from outside (c/drape): its file, what is told by point, and what it lies on, each refused with a reason or answered with a file that is read again.
#include "fuzz/fuzz.h"
#include "drape/ask.h"
#include "drape/drape.h"
typedef struct { Bytes b; } Told;
static const char *reads(void *of, Mem *m, const char *path, Bytes *out) {
    (void)m;
    if (path[0] != 'x') return "there is no such file";
    *out = ((const Told *)of)->b;
    return NULL;
}
static int left;
static bool go_on(void *of) { (void)of; return left-- > 0; }
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const ASKS[] = {"{\"path\":\"x\",\"floor\":-0.5,\"rough\":true,\"points\":100,\"time\":0.05}", "{\"path\":\"x\",\"on\":\"x\",\"rough\":true,\"points\":100,\"time\":0.05,\"thick\":0.01,\"finer\":1}",
        "{\"path\":\"x\",\"data\":\"x\",\"floor\":0,\"points\":200,\"time\":0.02,\"up\":\"y\",\"scale\":0.5}", "{\"path\":\"x\",\"on\":[\"x\"]}", "{\"through\":[[0,0,1],[0.5,0.5,0.5],[1,0,0]],\"on\":[\"x\"],\"wide\":0.1}"};
    if (n < 2) return 0;
    Mem m;
    mem_open(&m);
    Told t = {{(uint8_t *)(uintptr_t)(p + 1), n - 1, n - 1}};
    const int which = p[0] % 5;
    Json ask;
    JsonWrong w;
    if (!json_read(&m, ASKS[which], strlen(ASKS[which]), &ask, &w)) give_up("an ask that is no JSON");
    left = 150;                                 // 400 are a second of the program itself, and half a minute under the checkers and the look at comparisons
    const DrapeAsker by = {reads, go_on, &t, 1};
    const char *why;
    if (which < 3) {
        DrapeAnswer a;
        why = drape_asked(&m, &ask, &by, &a);
        DrapeFile f;
        if (!why && ((why = drape_read(&m, a.file.p, a.file.n, false, 1., &f)) || f.at.n != a.points)) give_up(why ? why : "another number of points");
    } else if (which == 3) { DrapeSeen r; why = drape_rays_asked(&m, &ask, &by, &r); }
    else { DrapeLine l; why = drape_line_asked(&m, &ask, &by, &l); }
    if (why && !*why) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
