// What a recipe says, with all its calls answered as the whole tool answers them (letters, paths, rooms, stuffs, bounds), and settled; nothing is made.
#include "fuzz/fuzz_recipe.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    MakeTool *t = tool();
    Mem m;
    mem_open(&m);
    StarRules r = star_rules();
    r.steps = 20000;
    r.bytes = (size_t)64 << 20;
    r.file = "fuzz.star";
    Text x = recipe_of(&m, p, n, ")\n");
    CallStore said;
    CallWrong wrong = {0};
    if (!call_eval(&m, &r, x.p, x.n, make_helped(t), &said, &wrong) && !wrong.message.n) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
