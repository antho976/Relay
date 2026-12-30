// The recipe language by itself: any text runs to its end or is refused with a reason, in the steps and the room it may have.
#include "fuzz/fuzz_text.h"
#include "star/star.h"
#include "star/in.h"
/// What programs are full of: without it nearly every one is refused before it runs.
static Val print(Star *s, Val self, const Val *a, const Native *of) {
    (void)self; (void)of;
    for (size_t i = 0; i < tuple_of(a[0])->n; i++) { Text x = star_str(s, tuple_of(a[0])->p[i]); fuzz_look(x.p, x.n); }
    return star_none();
}
static const Param REST[] = {{"args", P_REST}}, BOTH[] = {{"args", P_REST}, {"kwargs", P_WORDS}};
static const Native PRINT = {"print", print, PARAMS(REST), NULL, NULL};
/// And one that takes options as the tool's own calls do.
static Val opts(Star *s, Val self, const Val *a, const Native *of) {
    (void)self; (void)of;
    static const char *const NAMES[] = {"at", "r", "seg", "cap", "mat", "size", "long", "turn", "pts"};
    BOUND(b); const Val *p; size_t n = 0;
    double at[3] = {0}, r = .5, size[2] = {1., 1.}; uint32_t seg = 12; bool cap = true; Text mat = {0};
    if (!star_bind(s, &b, "opts", NAMES, 9, 1, a[0], a[1]) || !bound_nums(s, &b, "at", at, 3) || !bound_num(s, &b, "r", &r) || !bound_count(s, &b, "seg", 3, &seg) || !bound_bool(s, &b, "cap", &cap)
        || !bound_text(s, &b, "mat", &mat) || !bound_nums(s, &b, "size", size, 2)
        || (star_in_bound(&b, "pts").kind != V_UNSET && !star_a_list(s, star_in_bound(&b, "pts"), "opts() `pts`", &p, &n))) return WRONG;
    fuzz_look(mat.p, mat.n);
    return star_none();
}
static const Native OPTS = {"opts", opts, PARAMS(BOTH), NULL, NULL};
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    StarRules r = star_rules();
    r.steps = 20000;
    r.bytes = (size_t)64 << 20;
    r.seconds = 8.;                              // an endless loop is stopped by its own clock well before run.sh's
    r.file = "fuzz.star";
    Star *s = star_open(&m, &r);
    star_give(s, "print", star_native(s, &PRINT));
    star_give(s, "opts", star_native(s, &OPTS));
    star_math(s, NULL, 0);
    if (!star_run(s, (const char *)p, n) && !star_wrong(s)->why.n) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
