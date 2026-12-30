// Any .glb made ready for a game (c/ready): what it has to be bumped into by, its UVs, its pictures and its names come from whoever wrote it. What is made of it is read again, and
// looked at once more it lacks nothing that could be done. The first byte says what is asked for.
#include "fuzz/fuzz.h"
#include "probe/pack.h"
#include "ready/ready.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static const char *const PIVOT[4] = {NULL, "keep", "corner", "back"};
    if (!n) return 0;
    Mem own, *m = &own;
    mem_open(m);
    Bytes b = {0}, out, none;
    ReadyTold t, again;
    ReadyAsk ask = {.stem = "a", .collision = -1, .light = -1, .names = -1, .pictures = -1, .one = -1, .only = SIZE_MAX, .threads = 1, .write = true};
    bytes_put(m, &b, p + 1, n - 1);
    ask.pivot = PIVOT[*p & 3];
    if (*p & 4) ask.kind = READY_BACKGROUND;
    if (*p & 8) ask.one = 1;
    if (*p & 16) ask.up = "y";
    if (*p & 32) ask.only = 0;
    // These two take the longest, and are asked for in one of four.
    if ((*p & 192) != 64) ask.collision = 0;
    if ((*p & 192) != 128) ask.light = 0;
    const char *why = probe_plain(m, &b, false);
    if (!why) why = ready_made(m, b.p, b.n, &ask, &out, &t);
    if (why) { if (!*why) give_up("refused without a reason"); }
    else if (out.n) {
        LOOK(out);
        const ReadyAsk look = {.stem = "a", .collision = ask.collision, .light = ask.light, .names = -1, .pictures = -1, .one = 0, .keep = true, .only = SIZE_MAX, .threads = 1};
        if ((why = probe_plain(m, &out, false)) || (why = ready_made(m, out.p, out.n, &look, &none, &again))) give_up(why);      // what it made is read again
    }
    mem_close(m);
    return 0;
}
