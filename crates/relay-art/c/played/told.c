// What is told of the clips of a figure by looking at them as they were written: of a file as it is; of what a recipe made, as it is written and read again.
#include "fig/ask.h"
#include "fig/fig.h"
#include "played/played.h"

/// What is judged here of anybody's file goes by the skin and the bones alone; what else is asked of a clip that a recipe made goes by what it was meant to be, which no file says.
static bool any_file(const char *check) {
    static const char *const KEPT[] = {"poke", "torn", "shows", "loose", "cloth", "swing", "physics"};
    for (size_t i = 0; i < sizeof KEPT / sizeof *KEPT; i++) if (!strcmp(check, KEPT[i])) return true;
    return false;
}
/// What the other look at a clip calls the same fault.
static bool same_kind(const char *here, const char *there) {
    static const char *const SAME[][8] = {
        {"slide", "slide", "touch", "ground"}, {"ground", "ground", "touch", "balance", "reach"}, {"balance", "balance", "ground"}, {"loop", "loop", "jump"}, {"jump", "jump", "loop", "hinge", "arc", "tremble"},
        {"hinge", "hinge", "jump"}, {"limit", "hinge", "neck", "jump"}, {"stiff", "settle", "twins", "stiff", "weight", "lifeless"}, {"through", "clip", "touch", "poke", "torn", "shows"}, {"held", "held", "grip", "clip", "touch"},
    };
    for (size_t i = 0; i < sizeof SAME / sizeof *SAME; i++) if (!strcmp(here, SAME[i][0])) for (size_t k = 1; k < 8 && SAME[i][k]; k++) if (!strcmp(there, SAME[i][k])) return true;
    return false;
}
/// What of a clip its recipe has a reason for: something stands round it that no file shows, weights that fell, a leap that was meant.
static bool meant(const Clip *c, const PlayedFault *l) {
    const char *k = l->is.check;
    if (c->physics) return true;
    const bool stands = !strcmp(k, "ground") || !strcmp(k, "balance");
    if (c->stage && (stands || !strcmp(k, "slide"))) return true;
    for (size_t i = 0; stands && i < c->tossed.n; i++) if (c->tossed.p[i].c[0] < l->to && c->tossed.p[i].c[1] > l->from) return true;
    return false;
}
typedef struct { Mem *m; const PlayedBody *b; PlayedTolds *to; } Telling;
static void tell_some(void *of, size_t from, size_t to) {
    Telling *k = of;
    for (size_t i = from; i < to; i++) k->to->p[i].is = played_clip(k->m, k->b, k->to->p[i].clip);
}
PlayedTolds played_told(Mem *m, const Figure *f, bool filed, unsigned threads) {
    PlayedTolds o = {0};
    const Figure *as = f;
    for (size_t i = 0; i < f->clips.n; i++) PUSH(m, o, ((PlayedTold){.clip = &f->clips.p[i]}));
    if (!f->clips.n || f->joints.n < 2 || !f->mesh.at.n) return o;
    if (!filed) {
        // With nothing it is painted with: that moves nothing.
        static const FigMaps NONE_;
        const char *why;
        const Bytes b = fig_write(m, f, &NONE_, true);
        Figure *g = fig_room(m);
        if (!fig_read(m, b.p, b.n, f->name, threads, g, &why)) return o;
        size_t at = 0;
        // (One without frames is not written.)
        for (size_t i = 0; i < o.n; i++) o.p[i].clip = f->clips.p[i].frames.n && at < g->clips.n ? &g->clips.p[at++] : &f->clips.p[i];
        as = g;
    }
    LIST(PlayedBody, Bodies_);
    Bodies_ room = {0};
    PUSH(m, room, played_body(m, as, threads));
    PlayedBody *b = room.p;
    b->threads = f->clips.n < 2 ? threads : 1;
    o.on = b;
    Telling k = {m, b, &o};
    share(o.n, 1, threads, tell_some, &k);
    b->threads = threads;
    for (size_t i = 0; !filed && i < o.n; i++) {
        PlayedFaults *l = &o.p[i].is;
        size_t n = 0;
        for (size_t q = 0; q < l->n; q++) if (!meant(&f->clips.p[i], &l->p[q])) l->p[n++] = l->p[q];
        l->n = n;
    }
    return o;
}
void played_with(Mem *m, RigFindings *all, const PlayedFaults *seen, bool filed) {
    RigFindings o = {0};
    for (size_t i = 0; i < seen->n; i++) {
        bool had = false;
        for (size_t k = 0; !filed && k < all->n; k++) had |= same_kind(seen->p[i].is.check, all->p[k].check);
        RigFinding l = seen->p[i].is;
        // Said of a recipe's, but it stops no export: an act of ours that ends oddly is not its maker's to mend.
        l.error &= filed;
        if (!had) PUSH(m, o, l);
    }
    for (size_t k = 0; k < all->n; k++) if (!filed || any_file(all->p[k].check)) PUSH(m, o, all->p[k]);
    *all = o;
}
