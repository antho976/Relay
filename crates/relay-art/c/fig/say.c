#include <strings.h>
#include "fig/say.h"
#include "act/act.h"
#include "dress/moves.h"
#include "dress/swing.h"
#include "fig/copy.h"

bool fig_holds(const char *name, const char *word) { size_t n = strlen(word); for (; *name; name++) if (!strncasecmp(name, word, n)) return true; return false; }
const char *fig_say_thin(Mem *m, const char *bone, float thin, float cell, size_t more) {
    // The Rust writes the way to put it right beside this, which nothing here carries.
    return rig_words(m, "the shape on %s is %.1f mm thick, too thin for a skin whose points are %.1f mm apart: none of it is there%s", bone, (double)(2e3f * thin), (double)(1e3f * cell), more ? rig_words(m, ", nor of %zu others", more) : "");
}
const char *fig_say_vast(Mem *m, V3 own, float tall) {
    return rig_words(m, "it is %.2f by %.2f by %.2f m, larger than the whole body, %.2f m: a recipe is in metres (a lock of hair is .01 wide), and what the body only stands by is an asset of its own", (double)own.c[0], (double)own.c[1], (double)own.c[2], (double)tall);
}
void fig_girth(Mem *m, Figure *f, bool wide) { size_t cap = 0; struct Girth *g = mem_grow(m, NULL, &cap, 1, sizeof *g); f->girth = hoop_needed(m, f, wide, g) ? g : NULL; }
/// What swings goes with what is brought into a hand.
static void goes(void *of, Mem *m, Figure *f, const Trs *by, Flags with) {
    (void)of;
    f->sways = COPY_OF(m, f->sways);
    for (size_t i = 0; i < f->sways.n; i++) swing_goes(m, &f->sways.p[i], by, with);
}
bool fig_holds_on(Mem *m, Figure *f, const RFigureRecipe *r, const FigNeeds *n, RSpan *at, const char **why) {
    const RHoldRecipe **all = NULL; size_t cap = 0, which = 0; HoldHelp help = {.near = n->near, .sways.goes = goes};
    if (!r->holds.n) return true;
    all = mem_grow(m, NULL, &cap, r->holds.n, sizeof *all);
    for (size_t i = 0; i < r->holds.n; i++) all[i] = &r->holds.p[i];
    if (hold_add(m, f, all, r->holds.n, &help, &which, why)) return true;
    *at = r->holds.p[which < r->holds.n ? which : 0].span;
    return false;
}
bool fig_spot(Mem *m, const Figure *f, Pose g, NearAsk near, const RSpot *s, V3 *out, const char **why) {
    if (s->is == SPOT_AT) { *out = v3((float)s->at.c[0], (float)s->at.c[1], (float)s->at.c[2]); return true; }
    return member_place(m, f, g, g, fig_word(m, s->on), near, out, why);
}
