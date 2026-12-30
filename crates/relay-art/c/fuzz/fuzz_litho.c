// What a recipe has printed on goods: any design with any words, inks and size is a drawing whose dots are colours. The first bytes say which and how
// large, the rest is what stands on it.
#include "make/in.h"
#include "goods/litho.h"
#include "fuzz/fuzz.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (n < 8) return 0;
    const LithoFont fonts[2] = {{make_fonts.serif.p, make_fonts.serif.n}, {make_fonts.sans.p, make_fonts.sans.n}};
    size_t kinds = 0; while (litho_name(kinds)) kinds++;
    const char *kind = litho_name(p[0] % kinds);
    Mem m; mem_open(&m);
    LithoAsk a = {.kind = {kind, strlen(kind)}, .size = {{exp2(p[1] / 16. - 10.), exp2(p[2] / 16. - 10.)}}, .age = p[3] / 200., .fold = p[4] / 200., .seed = p[5], .fonts = fonts};
    // A band of paper a hundred times as long as it is wide, written full by hand, is half a minute's work under the checkers and no fault.
    a.size.c[0] = least(a.size.c[0], 40. * a.size.c[1]);
    for (int i = 0; i < p[6] % 4; i++) PUSH(&m, a.inks, d3((p[7] >> i & 7) / 7., (p[7] >> (i + 1) & 7) / 7., (p[7] >> (i + 2) & 7) / 7.));
    for (size_t i = 8, to; i < n && a.words.n < 40; i = to + 1) { for (to = i; to < n && p[to] != '\n'; to++) {} PUSH(&m, a.words, ((LithoWord){(const char *)p + i, to - i})); }
    const LithoPic *o = litho_made(&m, &a, a.size.c[1] / 90.);
    if (!o) give_up("a design that is not drawn");
    for (; o; o = o->less) for (size_t i = 0; i < o->px.n; i++) for (int k = 0; k < 4; k++) if (!(o->px.p[i].c[k] >= 0.f && o->px.p[i].c[k] <= 1.001f)) give_up("a dot that is no colour");
    mem_close(&m);
    return 0;
}
