// What the Rust answers and the C does not yet, by the name of the call. Whoever brings one writes its `op_..` and puts it in the table of
// answer.c in place of its line here.
#include "service/in.h"

static const char *const LATER[][2] = {
    {"view", "pictures of a model (view)"}, {"rig", "figures (rig)"}, {"film", "figures (film)"}, {"convert", "figures (convert)"}, {"render", "finished pictures (render)"}, {"effect", "sheets of smoke and fire (effect)"},
    {"grain", "the fine tiles as an array (grain)"}, {"match", "comparing with a reference (match)"}, {"trace", "tracing a reference (trace)"}, {"review", "review"}, {"brief", "brief"}, {"snap", "snapshots (snap)"},
};
Tree *duty_do_not_yet(Duty *a, const char *what) { return WRONG(a, "not in C yet: %s", what); }
Tree *duty_do_later(Duty *a) {
    for (size_t i = 0; i < sizeof LATER / sizeof *LATER; i++) if (jot_is(jot_get(a->req, "op"), LATER[i][0])) return duty_do_not_yet(a, LATER[i][1]);
    return NULL;
}
