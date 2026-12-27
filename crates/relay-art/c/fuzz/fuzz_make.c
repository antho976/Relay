// A recipe made whole: its shapes, pictures and files.
#include "fuzz/fuzz_recipe.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    MakeTool *t = tool();
    Mem m;
    mem_open(&m);
    Text x = recipe_of(&m, p, n, ")\na.done()\n");
    MakeFiles out;
    MakeNotes notes;
    MakeWrong wrong;
    MakeAsk ask = {.file = "fuzz.star", .text = x.p, .n = x.n};
    if (make_recipe(t, &m, &ask, &out, &notes, &wrong)) for (size_t i = 0; i < out.n; i++) {
        LOOK(out.p[i].b);
        if (strchr(out.p[i].name, '/')) give_up("a file that would lie elsewhere");
    }
    else if (!wrong.message || !*wrong.message) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
