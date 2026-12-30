// A model from outside looked at as a stranger would (c/eye): whatever its numbers are, it is told nothing or what is wrong, in words, at a place and by a number.
#include "fuzz/fuzz_glb.h"
#include "eye/eye.h"
#include "review/bones.h"
// c/fig/fig.h and c/render have two of one name each, so of the first only what is asked here.
struct Figure *fig_room(Mem *m);
bool fig_read(Mem *m, const uint8_t *bytes, size_t n, const char *name, unsigned threads, struct Figure *out, const char **why);
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    const char *why = NULL;
    struct Figure *f = fig_room(&m);
    if (fig_read(&m, p, n, "x", 1, f, &why)) {
        BodyOf b = review_figure(&m, f, NULL, (Text){"", 0});
        GlanceNumber is[GLANCE_KINDS];
        review_figure_looks(&m, &b, NULL, NULL, 1);
        const Faults l = glance_look(&m, &b, 1, is);
        for (size_t i = 0; i < l.n; i++) {
            const Fault *o = &l.p[i];
            if (!*o->check || !*o->text || !o->at.is) give_up("a finding with no words or no place");
            if (!isfinite(o->worth) || !(o->worth > 0.f) || (i && o->worth > l.p[i - 1].worth)) give_up("not the worst first");
        }
        for (int i = 0; i < GLANCE_KINDS; i++) if (!isfinite(is[i].is) || !(is[i].most > 0.f)) give_up("a measure that is no number");
    } else if (!why || !*why) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
