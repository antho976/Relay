// Marks, stains and drawings on bodies of tubes, with no Rust round them, for the tools check.sh has: everything asked of them, in one number.
//   test all <threads> <seed>   test bad <threads> <seed>: bodies that hang by numbers that are none, recipes past their ends
// run: all 1 1
// run: all 3 2
// run: bad 1 3
// run: bad 2 4
// threads: all 4 1
#include "hide/tubes.h"

static double odd(bool bad, double which, double x) { static const double BAD[4] = {-1., 0., NAN, 1e-12}; return bad && which < .08 ? BAD[(int)(which * 49.)] : x; }
#define ODD(x) odd(bad, PART, x)
static const char *any(HideFace *f) {
    static const char *const ON[5] = {"spine_02:.5@30", "thigh_l:.4@90", "upperarm_l:.5@90", "chest", "nowhere"};
    (void)f;
    return die(3) ? hide_WORDS[die(HIDE_WORDS)] : ON[die(5)];
}
static void marks(Mem *m, const HideMarks *h, const Figure *f, unsigned threads) {
    (void)threads;
    for (size_t i = 0; i < h->bits.n; i++) { const HideBit *b = &AT(h->bits, i); place3(b->a); place3(b->b); num(b->wide[1]); num(b->deep[0]); put(&b->seed, 4); }
    for (size_t i = 0; i < h->dots.n; i++) { const HideDot *d = &AT(h->dots, i); place3(d->at); place3(d->way); num(d->r); num(d->tall); }
    for (size_t i = 0; i < h->skin.n; i++) { const MarkedHere *s = &AT(h->skin, i); for (int k = 0; k < 8; k++) num(s->is[k]); place3(s->way); }
    V3s p = {0}, n = {0};
    for (size_t i = 0; i < f->mesh.at.n; i += 5) { PUSH(m, p, AT(f->mesh.at, i)); PUSH(m, n, unit(v3(1.f, (float)(i % 3), .2f))); }
    struct { float (*p)[MARKED_SAYS]; size_t n, cap; } out = {0};
    SIZED(m, out, p.n);
    hide_run(h, p, n, .0004f, out.p);
    for (size_t i = 0; i < p.n; i++) for (int k = 0; k < MARKED_SAYS; k++) num(AT(out, i)[k]);
    Marked say = hide_marked(h);
    for (size_t c = 0; c < say.charts; c++) for (uint32_t t = 0; t < faces_of(&f->mesh); t += 3) {
        const uint32_t *v = &AT(f->mesh.corners, 3 * (size_t)t);
        Round at = {{v[0], v[1], v[2]}, {.3f, .3f, .4f}};
        num(say.cover(say.of, c, say.within(say.of, c, &at), .0005f));
    }
}
int main(int n, char **a) {
    if (n < 4) return 1;
    bool bad = !strcmp(a[1], "bad");
    unsigned threads = (unsigned)atoi(a[2]);
    dice = (uint32_t)atoi(a[3]);
    static const char *const KINDS[22] = {"pores", "wrinkles", "veins", "sag", "drawn", "scar", "cut", "stitches", "stretchmarks", "cords", "freckles", "moles", "spots", "warts", "pits", "boils", "sores", "bumps", "blotches", "pale", "bruises", "none such"};
    static const char *const STAINS[14] = {"blood", "spatter", "runs", "smear", "soaked", "wet", "sweat", "mud", "grime", "dust", "dead", "snow", "frost", "none such"}, *const FONTS[3] = {"serif", "sans", "runes"}, *const INKS[3] = {"tattoo", "paint", "brand"};
    size_t good = 0, told = 0;
    for (int body = 0; body < (bad ? 2 : 1); body++) {
        Mem own, *m = &own;
        mem_open(m);
        Figure f = tubes(m, false, bad);
        HideFace own_face = face(head_of(m, &f));
        HidePen pen = {NULL, pen_regions, pen_drawn, pen_text};
        V3s was = {0};
        SIZED(m, was, f.mesh.at.n);
        copy(was.p, f.mesh.at.p, was.n * sizeof *was.p);
        PlaceAsk places = {&was, looks};
        throw_all();
        HidePerson who = {.brute = PICK(2), .age = ODD(20. + PART * 70.), .weight = PART * 2., .muscle = PART * 1.5, .masc = PART};
        PUSH(m, who.own, ((HideOwn){"veins", "forearms", .5}));
        Flags is = {0};
        for (size_t i = 0; i < faces_of(&f.mesh); i++) PUSH(m, is, (uint8_t)(!bad || die(9)));
        HideOver o = {&f, &f.mesh, f.skin, body % 2 ? NULL : &who, body % 3 == 2 ? NULL : &own_face, is, &places, &pen, threads};
        uint8_t key[32] = {(uint8_t)body};
        RSpan span;
        const char *why = "";
        for (int k = 0; k < 6; k++) {
            HideMarks h;
            RHideRecipes all = {0};
            for (uint32_t j = die(5); j; j--) {
                throw_all();
                RHideRecipe r = {.kind = {PICK(6) > 0, said(KINDS[PICK(bad ? 22 : 21)])}, .much = ODD(PART), .size = (RRealOpt){PICK(2), .001 + PART * .01}, .reach = (RRealOpt){PICK(2), .01 + PART * .3}, .long_ = (RRealOpt){PICK(2), .01 + PART * .3}, .turn = PART * 360., .both = PICK(2), .seed = PICK(99), .age = (RRealOpt){PICK(2), ODD(PART * 95.)}, .pores = (RRealOpt){PICK(2), ODD(PART * 2.)}, .wrinkles = (RRealOpt){PICK(2), ODD(PART * .6)}, .veins = (RRealOpt){PICK(2), ODD(PART * 2.)}};
                for (uint32_t w = die(3); w; w--) PUSH(m, r.at, said(any(&own_face)));
                PUSH(m, all, r);
            }
            throw_all();
            RStainRecipe s = {.kind = said(STAINS[PICK(bad ? 14 : 13)]), .much = ODD(PART), .reach = (RRealOpt){PICK(2), .01 + PART * .3}, .turn = (RRealOpt){PICK(2), ODD(PART * 360.)}, .dry = PART, .size = .5 + PART, .both = PICK(2), .seed = PICK(99)};
            PUSH(m, s.at, said(any(&own_face)));
            throw_all();
            RInkRecipe i = {.at = said(any(&own_face)), .kind = said(INKS[PICK(3)]), .size = (RRealOpt){PICK(2), .01 + PART * .3}, .turn = PART * 360., .round = PICK(2), .much = PART, .worn = PART, .both = PICK(2), .seed = PICK(99)};
            switch (die(5)) {
                case 0: i.what.is = INK_WHAT_PATH; i.what.path = said(bad && die(2) ? "" : "M0 0 L1 0"); break;
                case 1: i.what.is = INK_WHAT_TEXT; i.what.text = (RInkText){said("Mark"), said(FONTS[die(3)])}; break;
                case 2: i.what.is = INK_WHAT_NAMED; i.what.named = said(hide_FLAT[die(HIDE_FLAT)]); break;
                case 3: i.what.is = INK_WHAT_NAMED; i.what.named = said(hide_BANDS[die(HIDE_BANDS)]); break;
                default: i.what.is = INK_WHAT_NAMED; i.what.named = said(hide_FACES[die(HIDE_FACES)]);
            }
            for (int q = 0; q < 3; q++) {
                bool ok = q == 0 ? hide_made(m, &o, &all, key, &h, &span, &why) : q == 1 ? hide_stained(m, &o, &s, key, &h, &span, &why) : hide_inked(m, &o, &i, key, &h, &span, &why);
                if (n > 4) { printf("%d.%d: %zu lines, %zu spots of", k, q, ok ? h.bits.n : 0, ok ? h.dots.n : 0); if (q == 0) for (size_t w = 0; w < all.n; w++) printf(" %s", AT(all, w).kind.v.p); puts(""); fflush(stdout); }
                if (ok) { good++; marks(m, &h, &f, threads); } else { told++; put(why, strlen(why)); if (n > 4) puts(why); }
            }
        }
        mem_close(m);
    }
    printf("%zu made, %zu refused, %016llx\n", good, told, (unsigned long long)sum);
    return 0;
}
