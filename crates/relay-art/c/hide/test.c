// Marks, stains and drawings on bodies of tubes, with no Rust round them, for the tools check.sh has: everything asked of them, in one number.
//   test all <threads> <seed>   test bad <threads> <seed>: bodies that hang by numbers that are none, recipes past their ends
// run: drum 1 1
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
/// Written down and read again they say the same at every place, drawings aside, which nobody writes.
static void again(Mem *m, const HideMarks *h, const Figure *f, unsigned threads) {
    Bytes b = {0}; HideMarks is; V3s p = {0}, n = {0};
    if (!hide_marks_pack(m, &b, h)) return;
    if (!hide_marks_unpack(m, &b, f->mesh.at.n, threads, &is)) { if (hide_marks_few(h)) { puts("marks that cannot be read again"); exit(1); } return; }
    for (size_t i = 0; i < f->mesh.at.n; i += 3) { PUSH(m, p, AT(f->mesh.at, i)); PUSH(m, n, unit(v3(1.f, (float)(i % 3), .2f))); }
    struct { float (*p)[MARKED_SAYS]; size_t n, cap; } a = {0}, c = {0};
    SIZED(m, a, p.n);
    SIZED(m, c, p.n);
    hide_run(h, p, n, .0004f, a.p);
    hide_run(&is, p, n, .0004f, c.p);
    if (memcmp(a.p, c.p, p.n * sizeof *a.p) || is.bits.n != h->bits.n || is.dots.n != h->dots.n) { puts("marks read again say something else"); exit(1); }
    // One of no kind there is was spoilt on the disk: it is not read.
    if (is.bits.n) AT(is.bits, is.bits.n / 2).line = (HideLine)77;
    else if (is.dots.n) AT(is.dots, is.dots.n / 2).spot = (HideSpot)77;
    HideMarks odd;
    Bytes o = {0};
    if (is.bits.n + is.dots.n && hide_marks_pack(m, &o, &is) && hide_marks_unpack(m, &o, f->mesh.at.n, threads, &odd)) { puts("a mark of no kind is read"); exit(1); }
    hide_marks_done(&is);
}
/// A drawing on a drum of 32 tall faces, whose bone lies along Y: how many of its points are said a place, and whether up on it is up. `hung`: its points hang on the bone already.
static bool from_y(void *of, Mem *m, const char *s, D3 *from, D3 *way, const char **why) { (void)of; (void)m; (void)s; (void)why; *from = d3(0., 0., 1.); *way = d3(0., -1., 0.); return true; }
static int drum(void) {
    int bad = 0;
    for (int hung = 0; hung < 2; hung++) {
        Mem own, *m = &own; mem_open(m);
        Figure f = {.name = "SK_Drum"}; V3s at = {0}; Tris t = {0};
        PUSH(m, f.joints, ((Joint){"door", NO_BONE, {.t = v3(0.f, 0.f, 1.f), .r = {{0.f, 0.f, 0.f, 1.f}}, .s = {{1.f, 1.f, 1.f}}}}));
        PUSH(m, f.joints, ((Joint){"latch", 0, {.t = v3(0.f, 1.f, 0.f), .r = {{0.f, 0.f, 0.f, 1.f}}, .s = {{1.f, 1.f, 1.f}}}}));
        for (uint32_t k = 0; k < 32; k++) for (int z = 0; z < 2; z++) { const float w = (float)k * 0.19634954f; PUSH(m, at, v3(.3f * sinf(w), -.3f * cosf(w), z ? 1.3f : .7f)); if (hung) PUSH(m, f.skin, ((Hang){.c = {{0, 1.f}}})); }
        for (uint32_t k = 0; k < 32; k++) { const uint32_t e = (k + 1) % 32; PUSH(m, t, ((Tri){{k * 2, e * 2, e * 2 + 1}})); PUSH(m, t, ((Tri){{k * 2, e * 2 + 1, k * 2 + 1}})); }
        f.mesh = mesh_of_tris(m, at, t);
        HidePen pen = {NULL, pen_regions, pen_drawn, pen_text}; PlaceAsk places = {NULL, from_y}; uint8_t key[32] = {0}; HideMarks h; RSpan span; const char *why = "";
        const HideOver o = {.f = &f, .mesh = &f.mesh, .hangs = f.skin, .places = &places, .pen = &pen, .threads = 1};
        const RInkRecipe ink = {.at = said("door"), .kind = said("paint"), .size = {true, .3}, .much = 1., .seed = 1, .what = {.is = INK_WHAT_TEXT, .text = {said("7"), said("sans")}}};
        size_t placed = 0; bool upright = true;
        if (!hide_inked(m, &o, &ink, key, &h, &span, &why)) printf("refused: %s\n", why);
        else if (h.charts.n == 1) for (size_t v = 0; v < h.charts.p[0].uv.n; v++) { const V2 p = h.charts.p[0].uv.p[v]; if (p.c[0] == p.c[0]) { placed++; upright &= p.c[1] * (at.p[v].c[2] - 1.f) > 0.f; } }
        if (placed < 16 || placed > 40 || !upright) { printf("%s: %zu of 64 points have a place in the drawing%s\n", hung ? "hung" : "not hung yet", placed, upright ? "" : ", and it lies on its side"); bad = 1; }
        if (placed) hide_marks_done(&h);
        mem_close(m);
    }
    if (!bad) puts("a number stands upright on a drum, whole");
    return bad;
}
int main(int n, char **a) {
    if (n > 1 && !strcmp(a[1], "drum")) return drum();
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
                if (ok) { good++; marks(m, &h, &f, threads); again(m, &h, &f, threads); hide_marks_done(&h); } else { told++; put(why, strlen(why)); if (n > 4) puts(why); }
            }
        }
        mem_close(m);
    }
    printf("%zu made, %zu refused, %016llx\n", good, told, (unsigned long long)sum);
    return 0;
}
