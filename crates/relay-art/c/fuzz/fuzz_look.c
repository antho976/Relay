// `[look]` of a project's art.toml: it is written out as a call that is run before every recipe of the project. Whatever stands in it, it is that one
// call and no other, answered as in a recipe: a look, or a reason.
#include "call/call.h"
#include "fuzz/fuzz_text.h"
#include "tree/tree.h"
const char *check_look(Mem *m, Text toml);                      // check/check.h, whose words are not the recipe's
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    const char *look = check_look(&m, (Text){(const char *)p, n});
    if (look) {
        fuzz_look(look, strlen(look));
        CallHelp help = {0};
        help.look = jot_t(look);
        StarRules r = star_rules();
        r.steps = 20000;
        r.bytes = (size_t)64 << 20;
        CallStore said;
        CallWrong wrong = {0};
        static const char TEXT[] = "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Steel\")\na.done()\n";
        const bool ran = call_eval(&m, &r, TEXT, sizeof TEXT - 1, &help, &said, &wrong);
        if (!ran && !wrong.message.n) give_up("refused without a reason");
        if (ran && said.recipe.assets.n != 1) give_up("art.toml made a thing");
    }
    mem_close(&m);
    return 0;
}
