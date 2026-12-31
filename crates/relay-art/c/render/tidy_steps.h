// The steps themselves (tidy_many.h), once `exps` is there.
static const float BELLS[3] = {.375f, .25f, .0625f};
#define BELL(d) BELLS[(d) < 0 ? -(d) : (d)]
#define EACH(x) for (int x = 0; x < s->w; x += LANES)

/// What a pixel is told by, and how unlike it one at `x`, `y` is in colour, the way it faces and how much shows through; as much as they may differ by luck is no difference.
typedef struct { F8 color[3], lean[4], unsure[3], hair[2], clear, stray; } Own;
TIDY void own_at(const Tidy *s, int x, int y, Own *o) {
    for (int k = 0; k < 3; k++) { o->color[k] = GET(TIDY_COLOR + k, x, y); o->unsure[k] = GET(TIDY_UNSURE + k, x, y); }
    for (int k = 0; k < 4; k++) o->lean[k] = GET(TIDY_LEAN + k, x, y);
    for (int k = 0; k < 2; k++) o->hair[k] = GET(TIDY_HAIR + k, x, y);
    o->clear = GET(TIDY_CLEAR, x, y); o->stray = GET(TIDY_STRAY, x, y);
}
#define OVER8(d, a, b) MOST8((d) - 4.f * ((a) + (b)), NOUGHT8)
TIDY void aparts(const Tidy *s, const Own *o, int x, int y, F8 *out) {
    const F8 n = SQ(o->lean[0] - GET(TIDY_LEAN, x, y)) + SQ(o->lean[1] - GET(TIDY_LEAN + 1, x, y)) + SQ(o->lean[2] - GET(TIDY_LEAN + 2, x, y));
    const F8 c = SQ(o->color[0] - GET(TIDY_COLOR, x, y)) + SQ(o->color[1] - GET(TIDY_COLOR + 1, x, y)) + SQ(o->color[2] - GET(TIDY_COLOR + 2, x, y));
    F8 all = OVER8(n, o->unsure[1], GET(TIDY_UNSURE + 1, x, y)) * 24.f + OVER8(c, o->unsure[0], GET(TIDY_UNSURE, x, y)) * 60.f * (1.f - .95f * o->stray) + OVER8(SQ(o->clear - GET(TIDY_CLEAR, x, y)), o->unsure[2], GET(TIDY_UNSURE + 2, x, y)) * 60.f;
    // Hair is not like what it hangs before, nor like hair that crosses it.
    if (s->hairs) all = all + (SQ(o->hair[0] - GET(TIDY_HAIR, x, y)) + SQ(o->hair[1] - GET(TIDY_HAIR + 1, x, y))) * 4.f;
    *out = all;
}

// ------------------------------------------------------------------ colours found by luck
TIDY void unsures(const Tidy *s, int y) {
    EACH(x) {
        // A pixel that by luck never saw what those round it saw now and then is no surer than they are. More than a straight edge's three must say so, or a solid thing by glass would lose
        // its edge.
        for (int k = 0; k < 3; k++) {
            F8 sum = NOUGHT8, count = NOUGHT8;
            const F8 one = ALL8(1.f);
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                if (y + dy < 0 || y + dy >= s->h) continue;
                const F8 u = GET(TIDY_NEXT + k, x + dx, y + dy);
                const U8 is = (U8)(u >= 1e-6f) & (U8)GET(TIDY_IS, x + dx, y + dy);
                sum += LEFT(is, u); count += LEFT(is, one);
            }
            const F8 u = GET(TIDY_NEXT + k, x, y), mean = sum / count;
            PUT(TIDY_UNSURE + k, x, y, PICK(count >= 4.f, MOST8(u, mean), u));
        }
    }
}
TIDY void settles(const Tidy *s, int y) {
    EACH(x) {
        Own o;
        own_at(s, x, y, &o);
        const U8 lucky = (U8)(o.unsure[0] >= 1e-6f) & (U8)GET(TIDY_THERE, x, y);
        for (int k = 0; k < 3; k++) PUT(TIDY_NEXT + k, x, y, o.color[k]);
        if (!ANY(lucky)) continue;
        F8 sum[3] = {{0}}, all = NOUGHT8;
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
            const int qx = x + dx * s->step, qy = y + dy * s->step;
            if (qy < 0 || qy >= s->h) continue;
            F8 d;
            aparts(s, &o, qx, qy, &d);
            // What is sure of its colour is another thing beside it.
            const F8 k = LEFT(GET(TIDY_THERE, qx, qy), BELL(dx) * BELL(dy) * EXPS(MINUS8(d)) * PICK(GET(TIDY_UNSURE, qx, qy) < 1e-6f, ALL8(.02f), ALL8(1.f)));
            for (int c = 0; c < 3; c++) sum[c] += GET(TIDY_COLOR + c, qx, qy) * k;
            all += k;
        }
        const F8 by = 1.f / all;
        for (int k = 0; k < 3; k++) PUT(TIDY_NEXT + k, x, y, PICK(lucky, sum[k] * by, o.color[k]));
    }
}

// ------------------------------------------------------------------ specks
/// How bright light is once the colour is back in it: a little red on a green thing is a great deal of light with the green divided out, and nothing to see.
#define BRIGHTS(l0, l1, l2, b, by) (LUMS((l0) * (b)[0], (l1) * (b)[1], (l2) * (b)[2]) / (by))
TIDY void begins(const Tidy *s, int y) {
    EACH(x) {
        // What a pixel's colour takes of the light; as much as shows of it, so an edge has none of its own.
        F8 b[3];
        for (int c = 0; c < 3; c++) { b[c] = MOST8(GET(TIDY_COLOR + c, x, y), NOUGHT8) + .02f; PUT(TIDY_BASE + c, x, y, b[c]); PUT(TIDY_LIGHT + c, x, y, GET(TIDY_LIGHT + c, x, y) / b[c]); }
        const F8 l = LUMS(b[0], b[1], b[2]);
        PUT(TIDY_LUM, x, y, l);
        PUT(TIDY_LIGHT + 4, x, y, GET(TIDY_LIGHT + 4, x, y) / (l * l));
    }
}
/// In bent glass a pixel's colour is that of whatever its rays met last, black where they met nothing in time: it has steps where the light seen has none. With such a colour divided out the
/// light jumps twentyfold at each, no pixel there finds one like it, and the grain of the picture stays as specks and upright lines. So where light varies more without the colour than with it,
/// by more than its noise explains, the colour leads astray: what is round such a pixel is held against it as it is seen. 0 not at all, 1 altogether. Hair goes its own way.
TIDY void strays(const Tidy *s, int y) {
    EACH(x) {
        PUT(TIDY_STRAY, x, y, NOUGHT8);
        U8 there = (U8)GET(TIDY_THERE, x, y);
        if (s->hairs) there &= ~(U8)(SQ(GET(TIDY_HAIR, x, y)) + SQ(GET(TIDY_HAIR + 1, x, y)) > .1f);
        if (!ANY(there)) continue;
        // Of the light without its colour, and with it: how much, that squared, and its noise.
        F8 n = NOUGHT8, much[2] = {{0}}, twice[2] = {{0}}, luck[2] = {{0}}, vary[2];
        for (int e = -1; e < 60; e++) {
            const int qx = e < 0 ? x : x + s->rest[e][0], qy = e < 0 ? y : y + s->rest[e][1];
            if (qy < 0 || qy >= s->h) continue;
            const U8 is = (U8)GET(TIDY_THERE, qx, qy);
            const F8 by = GET(TIDY_LUM, qx, qy), v = LEFT(is, GET(TIDY_LIGHT + 4, qx, qy));
            const F8 bare = LEFT(is, LUMS(GET(TIDY_LIGHT, qx, qy) * GET(TIDY_BASE, qx, qy), GET(TIDY_LIGHT + 1, qx, qy) * GET(TIDY_BASE + 1, qx, qy), GET(TIDY_LIGHT + 2, qx, qy) * GET(TIDY_BASE + 2, qx, qy)) / by), seen = LEFT(is, bare * by);
            n += LEFT(is, ALL8(1.f));
            much[0] += bare; twice[0] += bare * bare; luck[0] += v;
            much[1] += seen; twice[1] += seen * seen; luck[1] += LEFT(is, v * by * by);
        }
        for (int k = 0; k < 2; k++) {
            const F8 mean = much[k] / n, whole = MOST8(mean * mean, ALL8(1e-9f));
            luck[k] = luck[k] / n / whole;
            vary[k] = MOST8((twice[k] / n - mean * mean) / whole - luck[k], NOUGHT8);
        }
        const F8 t = (vary[0] - 4.f * vary[1] - .2f * luck[0] - 3e-4f) * 500.f;
        PUT(TIDY_STRAY, x, y, LEFT(there, LEAST8(MOST8(t, NOUGHT8), ALL8(1.f))));
    }
}
/// The light of another as a pixel takes it: without its colour, or as far as that leads astray as it is seen; and the noise of it.
typedef struct { F8 own, by[3], lum; } Takes;
TIDY void takes_at(const Tidy *s, int x, int y, Takes *t) {
    const F8 a = GET(TIDY_STRAY, x, y);
    t->own = 1.f - a; t->lum = a / GET(TIDY_LUM, x, y);
    for (int c = 0; c < 3; c++) t->by[c] = a / GET(TIDY_BASE + c, x, y);
}
#define TAKEN(t, c, x, y) (GET(TIDY_LIGHT + (c), x, y) * ((t).own + (t).by[c] * GET(TIDY_BASE + (c), x, y)))
#define TAKEN_NOISE(t, x, y) SQ((t).own + (t).lum * GET(TIDY_LUM, x, y))
/// Most are none, which is seen of all together: those that may be are looked at one by one.
TIDY void specks(const Tidy *s, int y) {
    bool any = false;
    EACH(x) {
        PUT(TIDY_OVER, x, y, ALL8(1.f)); PUT(TIDY_OVER + 1, x, y, NOUGHT8);
        const U8 there = (U8)GET(TIDY_THERE, x, y);
        if (!ANY(there)) continue;
        const F8 b[3] = {GET(TIDY_BASE, x, y), GET(TIDY_BASE + 1, x, y), GET(TIDY_BASE + 2, x, y)}, by = GET(TIDY_LUM, x, y);
        Takes as;
        takes_at(s, x, y, &as);
        F8 first = ALL8(-FLT_MAX), next = ALL8(-FLT_MAX), count = NOUGHT8;
        const F8 one = ALL8(1.f), none = ALL8(-FLT_MAX);
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            if ((!dx && !dy) || y + dy < 0 || y + dy >= s->h) continue;
            const U8 is = (U8)GET(TIDY_THERE, x + dx, y + dy);
            const F8 l = PICK(is, BRIGHTS(TAKEN(as, 0, x + dx, y + dy), TAKEN(as, 1, x + dx, y + dy), TAKEN(as, 2, x + dx, y + dy), b, by), none);
            count += LEFT(is, one);
            next = MOST8(LEAST8(l, first), next);
            first = MOST8(l, first);
        }
        const F8 l = BRIGHTS(GET(TIDY_LIGHT, x, y), GET(TIDY_LIGHT + 1, x, y), GET(TIDY_LIGHT + 2, x, y), b, by), luck = ROOTS(GET(TIDY_LIGHT + 4, x, y));
        U8 may = there & (U8)(count > 2.f) & (U8)(l > next * 1.2f) & (U8)(luck > l * .15f);
        // A hair is held against itself farther on.
        if (s->hairs) may |= there & (U8)(SQ(GET(TIDY_HAIR, x, y)) + SQ(GET(TIDY_HAIR + 1, x, y)) > .1f);
        if (!ANY(may)) continue;
        uint32_t each[LANES];
        memcpy(each, &may, sizeof each);
        for (int l_ = 0; l_ < LANES; l_++) if (each[l_]) { tidy_speck(s, x + l_, y); any |= *tidy_at(s, TIDY_OVER + 1, x + l_, y) > 0.f; }
    }
    AT(s->sparks, y) = any;
}
/// What a speck had over goes to those round it.
TIDY void shares(const Tidy *s, int y) {
    bool any = false;
    for (int dy = -2; dy <= 2; dy++) any |= y + dy >= 0 && y + dy < s->h && AT(s->sparks, y + dy);
    EACH(x) {
        F8 p[5];
        const F8 by = GET(TIDY_OVER, x, y);
        for (int c = 0; c < 5; c++) p[c] = GET(TIDY_LIGHT + c, x, y);
        for (int c = 0; c < 3; c++) p[c] = p[c] * by;
        p[4] = p[4] * by * by;
        const U8 there = (U8)GET(TIDY_THERE, x, y);
        if (any && ANY(there)) {
            Own o;
            own_at(s, x, y, &o);
            Takes as;
            takes_at(s, x, y, &as);
            for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
                if (y + dy < 0 || y + dy >= s->h || !AT(s->sparks, y + dy)) continue;
                const F8 all = GET(TIDY_OVER + 1, x + dx, y + dy);
                const U8 is = there & (U8)(all > 0.f);
                if (!ANY(is)) continue;
                F8 d;
                aparts(s, &o, x + dx, y + dy, &d);
                const F8 k = LEFT(is, BELL(dx) * BELL(dy) * EXPS(MINUS8(d)) * all * (1.f - GET(TIDY_OVER, x + dx, y + dy)));
                for (int c = 0; c < 3; c++) p[c] += TAKEN(as, c, x + dx, y + dy) * k;
            }
        }
        for (int c = 0; c < 5; c++) PUT(TIDY_NEXT + c, x, y, p[c]);
    }
}

// ------------------------------------------------------------------ fine work
#define DOT4S(a, b) ((a)[0] * (b)[0] + (a)[1] * (b)[1] + (a)[2] * (b)[2] + (a)[3] * (b)[3])
/// What of the light goes with fine work: scratches, pores, threads and brushed lines a pixel or a few wide, whose light no single pixel can tell from noise. How light changes with the way a
/// place leans and how dull it is, is the same for those round it: it is found from them all at once (a line through their light, as in Bitterli 2016), taken off before the cleaning and put
/// back after it.
TIDY void works(const Tidy *s, int y) {
    EACH(x) {
        for (int c = 0; c < 3; c++) PUT(TIDY_WORK + c, x, y, NOUGHT8);
        // Not on an edge against nothing: how much light is there goes by how much of the thing is. Nor where the light has little to do with the thing.
        U8 want = (U8)GET(TIDY_IS, x, y) & ~(U8)(GET(TIDY_CLEAR, x, y) > .01f) & ~(U8)(GET(TIDY_STRAY, x, y) > 0.f);
        if (s->hairs) {
            const F8 a = GET(TIDY_HAIR, x, y), b = GET(TIDY_HAIR + 1, x, y);
            want &= ~(U8)(ROOTS(a * a + b * b) > .35f);
        }
        if (!ANY(want)) continue;
        Own o;
        own_at(s, x, y, &o);
        F8 is[5];
        for (int c = 0; c < 5; c++) is[c] = GET(TIDY_LIGHT + c, x, y);
        const F8 dim = LUMS(is[0], is[1], is[2]) + 1e-6f, least_ = MOST8(4.f * dim, ALL8(1e-9f));
        // Everything from the pixel's own, so that small differences keep their digits.
        F8 all = ALL8(1.f), luck = is[4], f[4] = {{0}}, l[3] = {{0}}, ff[4][4] = {{{0}}}, fl[4][3] = {{{0}}};
        for (int e = 0; e < 60; e++) {
            const int qx = x + s->rest[e][0], qy = y + s->rest[e][1];
            if (qy < 0 || qy >= s->h) continue;
            U8 on = want & (U8)GET(TIDY_IS, qx, qy) & ~(U8)(GET(TIDY_CLEAR, qx, qy) > .01f);
            if (!ANY(on)) continue;
            F8 d, g[4], v[3], p[3];
            aparts(s, &o, qx, qy, &d);
            F8 k = EXPS(MINUS8(d));
            on &= ~(U8)(k < .01f);
            if (!ANY(on)) continue;
            // A lamp mirrored near by is no measure of how a place leans: what is far brighter than it has little to say.
            for (int c = 0; c < 3; c++) p[c] = GET(TIDY_LIGHT + c, qx, qy);
            const F8 much = LUMS(p[0], p[1], p[2]) / least_;
            k = LEFT(on, PICK(much > 1.f, k / (much * much), k));
            for (int c = 0; c < 4; c++) g[c] = GET(TIDY_LEAN + c, qx, qy) - o.lean[c];
            for (int c = 0; c < 3; c++) v[c] = p[c] - is[c];
            all += k; luck += GET(TIDY_LIGHT + 4, qx, qy) * k;
            for (int c = 0; c < 3; c++) l[c] += v[c] * k;
            for (int a = 0; a < 4; a++) {
                f[a] += g[a] * k;
                for (int b = 0; b <= a; b++) ff[a][b] += g[a] * g[b] * k;
                for (int c = 0; c < 3; c++) fl[a][c] += g[a] * v[c] * k;
            }
        }
        for (int a = 0; a < 4; a++) f[a] /= all;
        for (int c = 0; c < 3; c++) l[c] /= all;
        // Nothing leans here, or too few are like it to say.
        want &= ~((U8)(all < 12.f) | (U8)(DOT4S(f, f) < 1e-8f));
        if (!ANY(want)) continue;
        for (int a = 0; a < 4; a++) {
            for (int b = 0; b <= a; b++) ff[a][b] = ff[a][b] / all - f[a] * f[b];
            for (int c = 0; c < 3; c++) fl[a][c] = fl[a][c] / all - f[a] * l[c];
            // Leaning by less than this is no work of anybody's.
            ff[a][a] += 1.6e-5f;
        }
        // Square root of a square, then down it and up again.
        for (int a = 0; a < 4; a++) for (int b = 0; b <= a; b++) {
            F8 sum = ALL8(-0.f);
            for (int k = 0; k < b; k++) sum += ff[a][k] * ff[b][k];
            const F8 v = ff[a][b] - sum;
            ff[a][b] = a == b ? ROOTS(MOST8(v, ALL8(1e-9f))) : v / ff[b][b];
        }
        // What one pixel says of its luck is luck too: those round it have their say.
        luck = 3.f * ROOTS(MOST8(is[4], luck / all));
        for (int c = 0; c < 3; c++) {
            F8 v[4];
            for (int a = 0; a < 4; a++) { F8 sum = ALL8(-0.f); for (int k = 0; k < a; k++) sum += ff[a][k] * v[k]; v[a] = (fl[a][c] - sum) / ff[a][a]; }
            for (int a = 3; a >= 0; a--) { F8 sum = ALL8(-0.f); for (int k = a + 1; k < 4; k++) sum += ff[k][a] * v[k]; v[a] = (v[a] - sum) / ff[a][a]; }
            // No more than the pixel itself may have by luck and what it has.
            const F8 w = MINUS8(DOT4S(v, f)), lo = MINUS8(l[c]) - luck, hi = MINUS8(l[c]) + luck;
            PUT(TIDY_WORK + c, x, y, LEFT(want, PICK(w < lo, lo, PICK(w > hi, hi, w))));
        }
    }
}

// ------------------------------------------------------------------ wider and wider
/// The noise said of one pixel is itself a guess: that of its neighbours with it.
TIDY void nears(const Tidy *s, int y) {
    EACH(x) {
        F8 sum = NOUGHT8, d = NOUGHT8, c = NOUGHT8, some = NOUGHT8;
        const U8 there = (U8)GET(TIDY_THERE, x, y);
        Takes as;
        takes_at(s, x, y, &as);
        for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
            if (y + dy < 0 || y + dy >= s->h) continue;
            const F8 k = ALL8(BELL(dx) * BELL(dy)), is = LEFT(GET(TIDY_IS, x + dx, y + dy), k), on = LEFT(GET(TIDY_THERE, x + dx, y + dy), k);
            d += GET(TIDY_SHADE + 1, x + dx, y + dy) * is; c += is;
            sum += GET(TIDY_LIGHT + 4, x + dx, y + dy) * TAKEN_NOISE(as, x + dx, y + dy) * on; some += on;
        }
        F8 noise = sum / MOST8(some, ALL8(1e-9f));
        // Where few samples in a hundred bring most of the light, a pixel that had none of them takes itself for dark and sure, and stays as a black speck: it is no surer than what is like it is
        // on the whole.
        if (s->level < 2 && ANY(there)) {
            Own o;
            own_at(s, x, y, &o);
            F8 far = NOUGHT8, all = NOUGHT8;
            for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
                const int qx = x + dx * 2, qy = y + dy * 2;
                if (qy < 0 || qy >= s->h) continue;
                F8 u;
                aparts(s, &o, qx, qy, &u);
                const F8 k = LEFT(GET(TIDY_THERE, qx, qy), EXPS(MINUS8(u)));
                far += GET(TIDY_LIGHT + 4, qx, qy) * TAKEN_NOISE(as, qx, qy) * k; all += k;
            }
            const F8 more = .6f * far / MOST8(all, ALL8(1e-9f));
            noise = PICK(there, MOST8(noise, more), noise);
        }
        PUT(TIDY_NEAR, x, y, noise); PUT(TIDY_NEAR + 1, x, y, d / c);
    }
}
TIDY void evens(const Tidy *s, int y) {
    const int step = 1 << s->level;
    EACH(x) {
        F8 p[5], shade[2];
        for (int c = 0; c < 5; c++) { p[c] = GET(TIDY_LIGHT + c, x, y); PUT(TIDY_NEXT + c, x, y, p[c]); }
        for (int c = 0; c < 2; c++) { shade[c] = GET(TIDY_SHADE + c, x, y); PUT(TIDY_NEXT + 5 + c, x, y, shade[c]); }
        const U8 there = (U8)GET(TIDY_THERE, x, y), floors = (U8)GET(TIDY_FLOOR, x, y);
        const bool things = ANY(there), floor = ANY(floors);
        if (!things && !floor) continue;
        Own o;
        own_at(s, x, y, &o);
        Takes as;
        takes_at(s, x, y, &as);
        const F8 b[3] = {GET(TIDY_BASE, x, y), GET(TIDY_BASE + 1, x, y), GET(TIDY_BASE + 2, x, y)}, by = GET(TIDY_LUM, x, y), near[2] = {GET(TIDY_NEAR, x, y), GET(TIDY_NEAR + 1, x, y)};
        const F8 lp = BRIGHTS(p[0], p[1], p[2], b, by), small = ABS8(lp) * .004f;
        F8 sum[5] = {{0}}, all = NOUGHT8, dark[2] = {{0}}, darks = NOUGHT8;
        for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) {
            const int qx = x + dx * step, qy = y + dy * step;
            if (qy < 0 || qy >= s->h) continue;
            const float bell = BELL(dx) * BELL(dy);
            if (floor) {
                const F8 a = GET(TIDY_SHADE, qx, qy), n = GET(TIDY_NEAR + 1, qx, qy) * 4.f;
                const F8 d = ABS8(shade[0] - a) / (3.f * ROOTS(LEAST8(near[1], n)) + .003f), k = LEFT(floors & (U8)GET(TIDY_FLOOR, qx, qy), bell * EXPS(MINUS8(d)));
                dark[0] += a * k; dark[1] += GET(TIDY_SHADE + 1, qx, qy) * k * k;
                darks += k;
            }
            const U8 on = there & (U8)GET(TIDY_THERE, qx, qy);
            if (!things || !ANY(on)) continue;
            // An edge looks as noise does, but only where it is: what is sure of itself on both sides of it is left out of it.
            F8 q[5], d;
            const F8 more = TAKEN_NOISE(as, qx, qy);
            for (int c = 0; c < 3; c++) q[c] = TAKEN(as, c, qx, qy);
            q[3] = GET(TIDY_LIGHT + 3, qx, qy); q[4] = GET(TIDY_LIGHT + 4, qx, qy) * more;
            const F8 twice = GET(TIDY_NEAR, qx, qy) * more * 2.f, noise = LEAST8(near[0], twice);
            // On an outline the light is the picture over a colour that is itself of two things: too red and too blue by as much is as bright as it
            // should be, and stays a red dot. There each colour is asked for itself.
            const F8 worst = MOST8(MOST8(ABS8(p[0] - q[0]) * b[0], ABS8(p[1] - q[1]) * b[1]), ABS8(p[2] - q[2]) * b[2]) / by;
            const F8 l = PICK(o.unsure[0] >= 1e-6f, worst, ABS8(lp - BRIGHTS(q[0], q[1], q[2], b, by))) / (2.5f * ROOTS(noise) + 1e-4f + small);
            aparts(s, &o, qx, qy, &d);
            const F8 k = LEFT(on, bell * EXPS(MINUS8(d + l)));
            for (int c = 0; c < 4; c++) sum[c] += q[c] * k;
            sum[4] += q[4] * k * k;
            all += k;
        }
        if (things) {
            const U8 is = (U8)(all > 0.f);
            for (int c = 0; c < 4; c++) PUT(TIDY_NEXT + c, x, y, PICK(is, sum[c] / all, p[c]));
            PUT(TIDY_NEXT + 4, x, y, PICK(is, sum[4] / (all * all), p[4]));
        }
        if (floor) {
            const U8 is = (U8)(darks > 0.f);
            PUT(TIDY_NEXT + 5, x, y, PICK(is, dark[0] / darks, shade[0]));
            PUT(TIDY_NEXT + 6, x, y, PICK(is, dark[1] / (darks * darks), shade[1]));
        }
        if (!s->hairs) continue;
        // Of hair only those along it. Across it each pixel is other hairs, and a picture without them is one of felt.
        for (int l = 0; l < LANES && x + l < s->w; l++) { float way[2]; if (tidy_strand(s, x + l, y, way)) tidy_along(s, x + l, y, way); }
    }
}

#define TIDY_ROWS(name) \
TIDY_FOR void name(const Tidy *s, TidyStep step, int from, int to) { \
    for (int y = from; y < to; y++) switch (step) { \
        case TIDY_UNSURES: unsures(s, y); break; \
        case TIDY_SETTLES: settles(s, y); break; \
        case TIDY_BEGINS: begins(s, y); break; \
        case TIDY_STRAYS: strays(s, y); break; \
        case TIDY_SPECKS: specks(s, y); break; \
        case TIDY_SHARES: shares(s, y); break; \
        case TIDY_WORKS: works(s, y); break; \
        case TIDY_NEARS: nears(s, y); break; \
        case TIDY_EVENS: evens(s, y); break; \
    } \
}
