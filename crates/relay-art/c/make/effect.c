// What an effect is asked for with, read for the call that says it (c/fx). In a file of its own: c/fx has names that others here have too.
#include "call/call.h"
#include "fx/fx.h"

bool make_effect(Star *s, Text ask, Text name);
bool make_effect(Star *s, Text ask, Text name) {
    Json j;
    JsonWrong w;
    FxAsk a;
    if (!json_read(((CallStore *)star_of(s))->m, ask.p, ask.n, &j, &w)) { star_fail(s, "%s", w.why); return false; }
    return fx_read(s, &j, name, &a);
}
