#include "globe/globe.h"
#include "tex/noise.h"

#define PI_F_ 3.14159265358979323846f
#define TURN_F 6.28318530717958647692f

// ------------------------------------------------------------------ whose
/// In millimetres: half the ball, how far its middle is behind the cornea's top, the cornea's radius of curvature, half the iris across and up, and how far the
/// iris's middle lies behind the cornea's top (chamber and cornea). A man: Gullstrand's eye and usual biometry (cornea 11.7 by 11.0 mm, 7.8 mm of radius, the
/// iris 3.6 mm in, which is seen at 3.05). Cat: 22.3 long, cornea 16.5 by 16.2, radius to 8.5, chamber 4.52. Dog: 20.8 long, cornea 13 to 17, radius 8.9,
/// chamber 4.29. Horse: 39 to 42 long, cornea 29.7 to 34 by 23 to 26.5, radius 15.5. Tawny owl 28.5 and eagle 33 long; the rest of those, and all that are not `sure`, by likeness.
const GlobeKind globe_kinds[GLOBE_KINDS] = {
    {"human", 12.0f, 13.1f, 7.8f, 5.85f, 5.5f, 3.6f, true}, {"cat", 10.2f, 12.1f, 8.5f, 8.25f, 8.1f, 5.1f, true}, {"dog", 10.2f, 10.9f, 8.9f, 7.6f, 7.2f, 4.9f, true},
    {"horse", 20.5f, 21.2f, 15.5f, 15.9f, 12.4f, 7.2f, true}, {"owl", 13.0f, 17.2f, 13.0f, 10.4f, 10.4f, 8.0f, false}, {"eagle", 16.5f, 17.5f, 9.6f, 8.6f, 8.6f, 5.2f, false},
    {"lion", 18.0f, 20.0f, 13.5f, 12.5f, 12.2f, 7.4f, false}, {"wolf", 11.3f, 12.1f, 9.6f, 8.2f, 7.9f, 5.2f, false}, {"fox", 8.2f, 9.2f, 7.0f, 6.2f, 6.0f, 4.0f, false},
    {"cow", 17.5f, 18.2f, 15.0f, 14.3f, 11.3f, 6.6f, false}, {"goat", 13.0f, 13.7f, 11.0f, 11.0f, 8.6f, 5.4f, false}, {"sheep", 13.0f, 13.7f, 11.2f, 11.0f, 8.4f, 5.4f, false},
    {"deer", 15.5f, 16.3f, 13.0f, 12.8f, 10.0f, 6.0f, false}, {"pig", 12.0f, 12.7f, 9.0f, 7.8f, 7.0f, 4.2f, false}, {"rabbit", 8.6f, 9.4f, 7.3f, 6.7f, 6.5f, 3.4f, true},
    {"bear", 10.5f, 11.2f, 8.8f, 7.2f, 7.0f, 4.6f, false}, {"ape", 11.5f, 12.4f, 7.8f, 6.2f, 5.9f, 3.7f, false}, {"rat", 3.1f, 3.4f, 2.9f, 2.7f, 2.7f, 1.0f, false},
    {"elephant", 18.0f, 19.0f, 14.5f, 12.8f, 11.0f, 6.0f, false}, {"camel", 17.0f, 17.9f, 14.5f, 14.0f, 11.0f, 6.4f, false}, {"bird", 7.2f, 7.8f, 4.0f, 3.7f, 3.7f, 2.4f, false},
    {"snake", 2.6f, 2.8f, 2.4f, 2.0f, 2.0f, 0.9f, false}, {"gecko", 3.6f, 3.9f, 3.2f, 2.9f, 2.9f, 1.4f, false}, {"crocodile", 14.0f, 15.0f, 12.0f, 10.0f, 10.0f, 5.6f, false},
    {"frog", 4.6f, 5.0f, 4.3f, 3.7f, 3.4f, 1.9f, false}, {"dragon", 20.0f, 22.0f, 16.0f, 15.0f, 14.6f, 9.0f, false}};

static V3 linear(uint32_t hex) {
    V3 o;
    for (int k = 0; k < 3; k++) { float c = (float)(hex >> (16 - 8 * k) & 255) / 255.f; o.c[k] = c <= .04045f ? c / 12.92f : powf((c + .055f) / 1.055f, 2.4f); }
    return o;
}
bool globe_kind(const char *name, GlobeEye *out) {
    // What is told of its pupil and colours; `back`: how its tapetum shines, 0 for none; `whites`: 0 a man's, 1 a hunter's, pale and brown at the iris, 2 one that grazes, brown all over, 3 a bird's or a reptile's, dark.
    static const struct { const char *name; GlobePupil pupil; float open, narrow; uint32_t color, inner; float ring, crypts, collar, threads; int whites; uint32_t back; } PAINT[GLOBE_KINDS] = {
        {"human", GLOBE_ROUND, .34f, 1.f, 0x5d6b3f, 0x8a6a35, .66f, .75f, .85f, 110.f, 0, 0x000000}, {"cat", GLOBE_SLIT, .62f, .26f, 0xb98a2c, 0x9aa24a, .38f, .40f, .15f, 150.f, 1, 0xb8e86a},
        {"dog", GLOBE_ROUND, .38f, 1.f, 0x6a3d18, 0x4a2a12, .75f, .25f, .45f, 96.f, 1, 0x9fe07a}, {"horse", GLOBE_LEVEL, .58f, .42f, 0x3a1d0c, 0x2a1408, .60f, .10f, .20f, 90.f, 2, 0x6fd0c0},
        {"owl", GLOBE_ROUND, .46f, 1.f, 0xd9820f, 0xe8a51c, .85f, .05f, .10f, 120.f, 3, 0xe0704a}, {"eagle", GLOBE_ROUND, .42f, 1.f, 0xc99a35, 0xb07a20, .80f, .10f, .15f, 110.f, 3, 0x000000},
        {"lion", GLOBE_ROUND, .34f, 1.f, 0xb98a2c, 0x9c7a30, .60f, .15f, .30f, 90.f, 1, 0xd8e070}, {"wolf", GLOBE_ROUND, .34f, 1.f, 0xa8863c, 0x7d6640, .80f, .20f, .45f, 96.f, 1, 0xb8e07a},
        {"fox", GLOBE_SLIT, .55f, .34f, 0xa8651f, 0x8a5a1c, .70f, .25f, .15f, 130.f, 1, 0xd8e070}, {"cow", GLOBE_LEVEL, .56f, .45f, 0x2e180c, 0x24120a, .50f, .10f, .20f, 90.f, 2, 0x6fc8d8},
        {"goat", GLOBE_LEVEL, .60f, .36f, 0xa88232, 0x8f6c30, .65f, .12f, .15f, 76.f, 2, 0x7fd0c8}, {"sheep", GLOBE_LEVEL, .60f, .38f, 0x8f6c30, 0x7a5a28, .65f, .12f, .15f, 76.f, 2, 0x7fd0c8},
        {"deer", GLOBE_LEVEL, .56f, .46f, 0x3a1d0c, 0x2a1408, .55f, .10f, .20f, 90.f, 2, 0xa8d8d0}, {"pig", GLOBE_ROUND, .38f, 1.f, 0x4b3322, 0x3a2618, .60f, .25f, .40f, 90.f, 1, 0x000000},
        {"rabbit", GLOBE_ROUND, .50f, 1.f, 0x2a150b, 0x1c0e07, .50f, .10f, .20f, 90.f, 2, 0x702010}, {"bear", GLOBE_ROUND, .40f, 1.f, 0x2c170b, 0x1f1008, .60f, .15f, .30f, 90.f, 1, 0xd8c060},
        {"ape", GLOBE_ROUND, .38f, 1.f, 0x42210e, 0x331a0b, .70f, .35f, .55f, 100.f, 2, 0x000000}, {"rat", GLOBE_ROUND, .60f, 1.f, 0x2c170b, 0x1c0f08, .40f, .0f, .10f, 60.f, 2, 0x702010},
        {"elephant", GLOBE_ROUND, .34f, 1.f, 0x5c3a1c, 0x452a14, .60f, .20f, .35f, 90.f, 2, 0x000000}, {"camel", GLOBE_LEVEL, .54f, .50f, 0x2c170b, 0x1f1008, .55f, .10f, .20f, 90.f, 2, 0x000000},
        {"bird", GLOBE_ROUND, .50f, 1.f, 0x3a1d0c, 0x2a1408, .60f, .05f, .10f, 80.f, 3, 0x000000}, {"snake", GLOBE_SLIT, .80f, .20f, 0xb0792a, 0xc9a050, .55f, .20f, .10f, 60.f, 3, 0x000000},
        {"gecko", GLOBE_SLIT, .86f, .12f, 0x9a8a5a, 0xb8a878, .55f, .45f, .10f, 60.f, 3, 0xd08050}, {"crocodile", GLOBE_SLIT, .82f, .16f, 0xa3913a, 0xb8a850, .60f, .25f, .10f, 70.f, 3, 0xf06030},
        {"frog", GLOBE_LEVEL, .56f, .52f, 0xb98a2a, 0xd8a83a, .70f, .35f, .10f, 60.f, 3, 0x90d870}, {"dragon", GLOBE_SLIT, .80f, .18f, 0xe0a018, 0xc04a10, .70f, .30f, .20f, 80.f, 3, 0xf0a030}};
    static const uint32_t WHITES[4][2] = {{0xd2c8bd, 0xa47f6e}, {0xb7a390, 0x9a7f6c}, {0x4a352a, 0x6d574a}, {0x2a211c, 0x40342c}};
    for (size_t i = 0; i < GLOBE_KINDS; i++) if (!strcmp(name, globe_kinds[i].name)) {
        const GlobeKind *k = &globe_kinds[i];
        const float r = 1.f / k->ball;
        if (strcmp(PAINT[i].name, k->name)) give_up("the kinds of eyes are in two orders");
        *out = (GlobeEye){.r = k->ball * 1e-3f, .apex = k->apex * r, .curve = k->curve * r, .wide = k->wide * r, .high = k->high * r, .deep = k->deep * r, .pupil = PAINT[i].pupil, .open = PAINT[i].open, .narrow = PAINT[i].narrow,
            .color = linear(PAINT[i].color), .inner = linear(PAINT[i].inner), .white = linear(WHITES[PAINT[i].whites][0]), .far = linear(WHITES[PAINT[i].whites][1]), .ring = PAINT[i].ring, .crypts = PAINT[i].crypts, .collar = PAINT[i].collar,
            .threads = PAINT[i].threads, .veins = PAINT[i].whites ? .5f : 1.1f, .soft = PAINT[i].whites ? .07f : .13f, .back = mul(linear(PAINT[i].back), .35f), .seed = 1};
        return true;
    }
    return false;
}
const char *globe_beast(const char *name, float height, GlobeEye *out) {
    static const char *const AS[][2] = {{"boar", "pig"}, {"ram", "sheep"}, {"ox", "cow"}, {"bactrian", "camel"}, {"raptor", "crocodile"}, {"wyvern", "dragon"}, {"turtle", "ape"}};
    if (!strcmp(name, "cat") && height > .5f) name = "lion";
    for (size_t i = 0; i < sizeof AS / sizeof *AS; i++) if (!strcmp(name, AS[i][0])) name = AS[i][1];
    if (globe_kind(name, out)) return name;
    if (!globe_kind("dog", out)) give_up("a dog has no eye");
    return "dog";
}
GlobeName globe_clear_name(const GlobeEye *e, const char *kind) {
    GlobeName o = {GLOBE_CLEAR};
    size_t n = strlen(o.c);
    if (e->back.c[0] + e->back.c[1] + e->back.c[2] > 0.f) for (size_t i = 0; kind[i] && n + 1 < sizeof o.c; i++) o.c[n++] = i ? kind[i] : (char)(kind[i] - 'a' + 'A');
    return o;
}
void globe_dye(GlobeEye *e, V3 color) { e->inner = lerp(e->inner, color, e->back.c[1] > 0.f ? .7f : .45f); e->color = color; }
void globe_fit(GlobeEye *e, float r, float wide, float apex) {
    const float by = wide > 0.f ? wide / e->wide : 1.f;
    e->r = r; e->wide *= by; e->high *= by; e->deep *= by; e->apex = leastf(1.f + (e->apex - 1.f) * by, apex);
    // The ball that goes through the iris's edge and the cornea's top.
    const float up = e->apex - sqrtf(mostf(1.f - e->wide * e->wide, 0.f));
    e->curve = (e->wide * e->wide + up * up) / (2.f * up);
}

// ------------------------------------------------------------------ its shape
static inline float eased(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }
static inline float mixed(float a, float b, float t) { return a + (b - a) * t; }
/// How far round the clear skin goes on past the iris before it is down on the white, in radians.
#define OVER .17f
/// And how far it stands off the white there: nearer than a renderer steps off a surface it would be on it and under it by turns, a black line.
#define FILM .0045f
static float wide_at(const GlobeEye *e, float turn) { const float c = cosf(turn) / e->wide, s = sinf(turn) / e->high; return 1.f / sqrtf(c * c + s * s); }
float globe_edge(const GlobeEye *e, float turn) { return asinf(leastf(wide_at(e, turn), .985f)); }
float globe_out(const GlobeEye *e, float a, float turn) {
    const float mid = e->apex - e->curve, s = mid * sinf(a), in = e->curve * e->curve - s * s;
    if (in <= 0.f) return 1.f + FILM;
    // The cornea's own ball where it stands out of the white's, and an even run from the one to the other.
    const float x = mid * cosf(a) + sqrtf(in) - 1.f, k = .022f, up = .5f * (x + sqrtf(x * x + k * k));
    return 1.f + FILM + up * (1.f - eased((a - globe_edge(e, turn)) / OVER));
}
float globe_iris(const GlobeEye *e, float q, float turn) {
    const float mid = e->apex - e->deep, rim = cosf(globe_edge(e, turn)) - .05f;
    return mixed(mid, leastf(rim, mid + .10f), q * q);
}
float globe_pupil(const GlobeEye *e, float turn) {
    const float c = fabsf(cosf(turn)), s = fabsf(sinf(turn)), l = e->open, w = e->open * e->narrow;
    if (e->pupil == GLOBE_ROUND) return l;
    // A slit is two arcs that meet in points: across, w * (1 - (up / l)^2).
    if (e->pupil == GLOBE_SLIT) { const float a = w * s * s / (l * l); return a > 1e-6f ? (sqrtf(c * c + 4.f * a * w) - c) / (2.f * a) : w / mostf(c, 1e-6f); }
    // One that lies level is a bar with round corners.
    const float x = c / l, y = s / w;
    return 1.f / sqrtf(sqrtf(x * x * x * x + y * y * y * y));
}
void globe_seems(const GlobeEye *e, float ior, float *deep, float *larger) {
    const float at = 1.f / (ior / e->deep - (ior - 1.f) / e->curve);
    *deep = at; *larger = ior * at / e->deep;
}
const char *globe_wrong_with(const GlobeEye *e) {
    if (!(e->r > 1e-5f && e->r < 100.f)) return "its radius is no size of an eye: metres from its middle to the white, .012 for a man";
    if (!(e->wide > .05f && e->wide <= .985f && e->high > .05f && e->high <= .985f)) return "its iris is as wide as the whole ball, or nothing: a man's is about half as wide as the ball";
    if (!(e->apex > .8f && e->apex < 2.f)) return "its cornea's top is within the ball or far off it: a man's is 1.09 radii from the ball's middle";
    if (!(e->curve > .1f && e->curve < 3.f)) return "its cornea is bent round no ball that could be: a man's has .65 of the ball's radius";
    if (!(e->deep > .02f && e->deep < e->apex)) return "its iris lies before its cornea or behind the ball's middle: a man's is .3 radii behind the cornea's top";
    if (!(e->open > 0.f && e->open < .97f && e->narrow > .02f && e->narrow <= 1.f)) return "its pupil is none, or larger than its iris: a share of the iris, a man's .3 in daylight, .7 in the dark";
    if (!(e->ring >= 0.f && e->ring < 100.f && e->veins >= 0.f && e->veins < 100.f)) return "its dark ring and its veins are shares, 0 for none";
    // The clear skin has to be over all of the iris.
    for (int t = 0; t < 8; t++) for (int i = 0; i <= 8; i++) {
        const float turn = (float)t * TURN_F / 8.f, q = (float)i / 8.f, w = q * wide_at(e, turn), z = globe_iris(e, q, turn), l = sqrtf(w * w + z * z);
        if (z <= 0.f || l > globe_out(e, atan2f(w, z), turn) - .004f) return "its iris comes through its cornea: lay it deeper, or make it smaller";
    }
    return NULL;
}

/// Rows of places round the axis, the first a point before it and (`shut`) the last one behind.
typedef struct { Mem *m; GlobeMesh o; uint32_t round; } Lathe;
/// The place, and how far out it lies on the picture (.5: its edge).
static void put(Lathe *l, V3 at, float far, float turn) { PUSH(l->m, l->o.at, at); PUSH(l->m, l->o.uv, ((V2){{.5f + far * cosf(turn), .5f + far * sinf(turn)}})); }
static void face(Lathe *l, uint32_t a, uint32_t b, uint32_t c) { PUSH(l->m, l->o.tris, ((Tri){{a, b, c}})); }
static void sewn_rows(Lathe *l, uint32_t rows, bool shut) {
    const uint32_t n = l->round;
    for (uint32_t k = 0; k < n; k++) face(l, 0, 1 + k, 1 + (k + 1) % n);
    for (uint32_t r = 0; r + 1 < rows; r++) for (uint32_t k = 0; k < n; k++) {
        const uint32_t a = 1 + r * n + k, b = 1 + r * n + (k + 1) % n, c = a + n, d = b + n;
        face(l, a, c, d); face(l, a, d, b);
    }
    if (shut) for (uint32_t k = 0; k < n; k++) { const uint32_t last = 1 + rows * n + k; face(l, last, 1 + (rows - 1) * n + (k + 1) % n, 1 + (rows - 1) * n + k); }
}
static V3 out_at(float a, float turn, float far) { return v3(sinf(a) * cosf(turn) * far, sinf(a) * sinf(turn) * far, cosf(a) * far); }

/// How much of the picture's half of .5 the iris has: .38 where it fills the lids' opening, .30 where white is seen beside it, whose vessels need room as well.
static float laid_iris(const GlobeEye *e) { return mixed(.30f, .38f, eased((e->wide - .50f) / .28f)); }
/// The wall round it has hardly any, the white the rest: how far out a place of that lies which is `a` round, its iris ending at `edge`. What no lid ever bares is laid tight.
static float laid_white(const GlobeEye *e, float a, float edge) { const float wall = laid_iris(e) + .006f; return wall + (.497f - wall) * powf(withinf((a - edge) / (PI_F_ - edge), 0.f, 1.f), .50f); }
/// The rows of the white behind where the clear skin's rim is, as shares of the way from there to the back, by how fine it is.
static const float BACK[3][6] = {{.34f, .72f, 1.20f, 1.75f, 2.35f, 2.85f}, {.62f, 1.50f, 2.50f}, {.90f, 2.20f}};
static float row_back(int few, int i, float edge) { return mixed(edge + OVER, PI_F_, BACK[few][i] / PI_F_); }
/// Where white is seen between the lids, all of that lies under the clear, as it does under tears: an edge of the clear there is a disc drawn on the eye. How many rows more that is.
static int rows_wet(const GlobeEye *e, int few) {
    int n = 0;
    if (asinf(leastf(e->wide, .985f)) + OVER < .95f) while (n < 2 && row_back(few, n, asinf(e->wide)) < 1.40f) n++;
    return n;
}

GlobeMesh globe_ball(Mem *m, const GlobeEye *e, uint32_t round) {
    // Of a figure of few triangles it is seen from afar: a hollow with one edge.
    static const float ROWS[3][5] = {{.30f, .50f, .70f, .86f, 1.f}, {.40f, .75f, 1.f}, {1.f}};
    static const int IRIS[3] = {5, 3, 1}, WHITE[3] = {6, 3, 2};
    const int few = round <= 12 ? 2 : round <= 24;
    Lathe l = {.m = m, .round = round};
    put(&l, v3(0.f, 0.f, globe_iris(e, 0.f, 0.f) * e->r), 0.f, 0.f);
    uint32_t rows = 0;
#define ROUND(at_, far_) do { for (uint32_t k = 0; k < round; k++) { const float turn = (float)k * TURN_F / (float)round, edge = globe_edge(e, turn); (void)edge; put(&l, mul(at_, e->r), far_, turn); } rows++; } while (0)
    for (int i = 0; i < IRIS[few]; i++) { const float q = ROWS[few][i]; ROUND(v3(q * wide_at(e, turn) * cosf(turn), q * wide_at(e, turn) * sinf(turn), globe_iris(e, q, turn)), q * laid_iris(e)); }
    ROUND(out_at(edge, turn, 1.f), laid_white(e, edge, edge));
    ROUND(out_at(edge + OVER, turn, 1.f), laid_white(e, edge + OVER, edge));
    // As far round as its iris leaves room for: rows between where the clear skin ends and the back.
    for (int i = 0; i < WHITE[few]; i++) ROUND(out_at(row_back(few, i, edge), turn, 1.f), laid_white(e, row_back(few, i, edge), edge));
#undef ROUND
    // The place behind is as many as there are sides: each has a spot of its own on the picture's rim.
    for (uint32_t k = 0; k < round; k++) put(&l, v3(0.f, 0.f, -e->r), .4985f, ((float)k + .5f) * TURN_F / (float)round);
    sewn_rows(&l, rows, true);
    return l.o;
}
GlobeMesh globe_clear(Mem *m, const GlobeEye *e, uint32_t round) {
    static const float ROWS[3][6] = {{.16f, .34f, .52f, .69f, .85f, 1.f}, {.30f, .60f, .84f, 1.f}, {.60f, 1.f}};
    static const int FRONT[3] = {6, 4, 2};
    const int few = round <= 12 ? 2 : round <= 24, in = FRONT[few], wet = rows_wet(e, few), rows = in + 3 + wet;
    Lathe l = {.m = m, .round = round};
    put(&l, v3(0.f, 0.f, globe_out(e, 0.f, 0.f) * e->r), 0.f, 0.f);
    for (int i = 0; i < rows; i++) for (uint32_t k = 0; k < round; k++) {
        const float turn = (float)k * TURN_F / (float)round, edge = globe_edge(e, turn), a = i < in ? edge * ROWS[few][i] : i == in ? edge + .5f * OVER : i == in + 1 || !wet ? edge + OVER : row_back(few, (i < rows - 1 ? i : rows - 2) - in - 2, edge);
        // From its last row it goes straight down into the white, so that nothing shows between them.
        put(&l, mul(out_at(a, turn, i < rows - 1 ? globe_out(e, a, turn) : .985f), e->r), i < in ? laid_iris(e) * ROWS[few][i] : laid_white(e, a, edge), turn);
    }
    sewn_rows(&l, (uint32_t)rows, false);
    return l.o;
}

const char *const globe_MARKS[2] = {"grown", "round"};
V2 globe_mark(V3 at) {
    // A place of the iris, which lies within the ball, is told as the one of the ball right before it.
    const float w = hypotf(at.c[0], at.c[1]), a = at.c[2] > 0.f && w * w + at.c[2] * at.c[2] < .995f ? asinf(leastf(w, 1.f)) : atan2f(w, at.c[2]), by = leastf(a / 3.2f, .5f) / mostf(w, 1e-6f);
    return (V2){{.5f + by * at.c[0], .5f + by * at.c[1]}};
}
V3 globe_marked(float across, float up) {
    const float x = across - .5f, y = up - .5f, far = hypotf(x, y), a = far * 3.2f, by = sinf(a) / mostf(far, 1e-6f);
    return v3(x * by, y * by, cosf(a));
}
void globe_put(GlobeMesh *g, const GlobeStand *s) {
    for (size_t i = 0; i < g->at.n; i++) { const V3 p = g->at.p[i]; g->at.p[i] = add(s->at, add(add(mul(s->axes[0], p.c[0]), mul(s->axes[1], p.c[1])), mul(s->axes[2], p.c[2]))); }
    if (dot(cross(s->axes[0], s->axes[1]), s->axes[2]) < 0.f) for (size_t i = 0; i < g->tris.n; i++) { Tri *t = &g->tris.p[i]; const uint32_t v = t->v[1]; t->v[1] = t->v[2]; t->v[2] = v; }
}
GlobeStand globe_stand(V3 at, V3 look, V3 up, float turn) {
    const V3 z = unit(look);
    V3 x = cross(up, z);
    // One that looks straight up has its top to the back.
    if (len(x) < 1e-3f) x = cross(v3(0.f, 1.f, 0.f), z);
    if (len(x) < 1e-3f) x = cross(v3(0.f, 0.f, 1.f), z);
    x = unit(x);
    const V3 y = cross(z, x);
    const float c = cosf(turn), s = sinf(turn);
    return (GlobeStand){at, {add(mul(x, c), mul(y, s)), sub(mul(y, c), mul(x, s)), z}};
}
GlobeStand globe_other(const GlobeStand *of) {
    GlobeStand o = *of;
    o.at.c[0] = -o.at.c[0];
    for (int k = 0; k < 3; k++) o.axes[k].c[0] = -o.axes[k].c[0];
    return o;
}

// ------------------------------------------------------------------ its paint
static float one(int32_t x, int32_t y, uint32_t seed) { return noise_unit(noise_hash(x, y, 0, seed)); }
/// Smooth numbers 0 to 1 on a net that comes round after `round` steps across.
static float netted(float x, float y, int32_t round, uint32_t seed) {
    const float fx = floorf(x), fy = floorf(y), u = eased(x - fx), v = eased(y - fy);
    const int32_t i = (((int32_t)fx % round) + round) % round, j = (i + 1) % round, k = (int32_t)fy;
    return mixed(mixed(one(i, k, seed), one(j, k, seed), u), mixed(one(i, k + 1, seed), one(j, k + 1, seed), u), v);
}
static V3 toned(V3 c, float by) { return mul(c, by); }
/// Vessels that come in from the corners of the eye: each in its own slot of the way round, wandering in it, thinner the nearer to the iris. How much of one is here.
static float vessels(float turn, float a, float from, int32_t many, float thick, float reach, uint32_t seed) {
    const float x = turn / TURN_F * (float)many, y = a * 6.5f;
    float best = 0.f;
    const int32_t at = (int32_t)floorf(x);
    for (int32_t i = at - 1; i <= at + 1; i++) {
        const int32_t s = ((i % many) + many) % many;
        const float own = one(s, 1, seed), start = from + reach * (.2f + 1.1f * own * own);
        // It forks on its way in: two that part from where they were one.
        for (int32_t two = 0; two < 2; two++) {
            const float part = two ? .5f * eased((start + .5f - a) / .4f) * (one(s, 2, seed) - .5f) * 2.f : 0.f;
            const float wander = (netted((float)s * 7.f + .5f, y, 1 << 20, seed + 3) - .5f) * .9f + (netted((float)s * 7.f + 3.5f, y * 3.1f, 1 << 20, seed + 4) - .5f) * .22f;
            const float mid = (float)i + .5f + wander + part, off = fabsf(x - mid) * TURN_F / (float)many * sinf(a);
            const float w = thick * (.4f + .6f * own) * (.50f + .50f * eased((a - start) / .42f)) * (two ? .7f : 1.f);
            best = mostf(best, expf(-(off / w) * (off / w)) * eased((a - start) / .12f) * (.35f + .65f * one(s, 5, seed)));
        }
    }
    return best;
}

GlobeLook globe_look(const GlobeEye *e, V3 p) {
    const float x = p.c[0] / e->wide, y = p.c[1] / e->high, q = p.c[2] > 0.f ? hypotf(x, y) : 9.f, turn = atan2f(p.c[1], p.c[0]), round = atan2f(y, x);
    GlobeLook o = {.rough = .10f};
    const uint32_t seed = e->seed * 977u;
    const float a = atan2f(hypotf(p.c[0], p.c[1]), p.c[2]), edge = globe_edge(e, turn);
    // ---- the white: pale beside the iris, redder to the corners, uneven, with vessels both fine and coarse
    const float side = .35f + .65f * fabsf(cosf(turn)), far = eased((a - edge - .04f) / .66f) * side;
    o.color = lerp(e->white, e->far, far);
    const float cloud = netted(turn / TURN_F * 14.f, a * 5.f, 14, seed + 11) * .6f + netted(turn / TURN_F * 40.f, a * 13.f, 40, seed + 12) * .4f;
    o.color = toned(o.color, .93f + .14f * cloud);
    if (e->veins > 0.f) {
        const float coarse = vessels(turn, a, edge + .03f, 34, .0125f, .20f, seed + 21) * side, fine = vessels(turn, a, edge + .01f, 58, .0062f, .24f, seed + 22) * (.5f + .5f * side);
        o.color = lerp(o.color, v3(o.color.c[0] * .80f, o.color.c[1] * .30f, o.color.c[2] * .27f), leastf(e->veins * mostf(coarse * .85f, fine * .62f), 1.f));
        o.rise = .0016f * coarse;
    }
    o.rise += .0007f * (netted(turn / TURN_F * 60.f, a * 19.f, 60, seed + 13) - .5f);
    // Where the one goes over into the other: the white is thin there and dark shows through.
    const float white = eased((q - 1.f + .7f * e->soft) / (2.3f * e->soft));
    if (white >= 1.f) return o;
    // ---- the iris
    const float hole = globe_pupil(e, round), s = withinf((q - hole) / mostf(1.f - hole, 1e-3f), 0.f, 1.f), n = e->threads, t = round / TURN_F;
    const int32_t coarse = (int32_t)(n * .5f), mid = (int32_t)n, fine = (int32_t)(n * 2.2f), hair = (int32_t)(n * 4.7f);
    // Threads run out from the pupil, each bent its own way, pale ones over one another; no two of a length.
    const float bend = (netted(t * 24.f, s * 3.f, 24, seed + 31) - .5f) * .012f + (netted(t * 9.f, s * 1.7f + 3.f, 9, seed + 41) - .5f) * .016f;
    const float u = t + bend;
    const float f1 = netted(u * (float)coarse, s * 1.6f, coarse, seed + 32), f2 = netted(u * (float)mid, s * 2.3f + 7.f, mid, seed + 33), f3 = netted(u * (float)fine, s * 3.1f, fine, seed + 34), f4 = netted(u * (float)hair, s * 4.f, hair, seed + 35);
    float thread = .32f * f1 + .32f * f2 + .23f * f3 + .13f * f4;
    thread = withinf(.5f + (thread - .5f) * 1.8f, 0.f, 1.f);
    // Where they part, what is dark under them shows: thin gaps, in some places many and in others none, that begin and end anywhere.
    const float crowd = eased((netted(t * 11.f, s * 2.1f + 5.f, 11, seed + 42) - .30f) / .45f);
    const float g1 = netted(u * (float)mid * 1.f + .5f, s * 2.6f + 2.f, mid, seed + 43), g2 = netted(u * (float)fine, s * 3.7f + 9.f, fine, seed + 44);
    const float gap = mostf(eased((g1 - .66f) / .22f), .8f * eased((g2 - .70f) / .20f)) * (.25f + .75f * crowd);
    // And wedges of a deeper shade, broad at the pupil, that taper on the way out.
    const float wedge = eased((netted(u * 17.f, s * 1.1f + 4.f, 17, seed + 47) + .35f * (f2 - .5f) - .50f - .16f * s) / .30f);
    // Specks and flecks of pigment, that follow no thread.
    const float speck = netted(x * 26.f + 90.f, y * 26.f + 90.f, 1 << 20, seed + 45) * .5f + netted(x * 57.f + 90.f, y * 57.f + 90.f, 1 << 20, seed + 46) * .5f - .5f;
    const float frill_at = .30f + .10f * (netted(t * 18.f, 0.f, 18, seed + 36) - .5f) + .035f * (netted(t * 52.f, 0.f, 52, seed + 37) - .5f);
    const float frill = expf(-((s - frill_at) / .055f) * ((s - frill_at) / .055f)) * e->collar;
    // Pits: long with the threads, each in its own cell, more of them just past the frill.
    float pit = 0.f;
    if (e->crypts > 0.f) for (int ring = 0; ring < 2; ring++) {
        const int32_t many = ring ? 31 : 22;
        const float cx = u * (float)many + (ring ? .37f : 0.f), wide = .30f, mid_ = ring ? .70f : .46f;
        const int32_t c = (int32_t)floorf(cx), w = ((c % many) + many) % many;
        const float big = one(w, ring, seed + 38);
        if (big > .45f) {
            const float dx = (cx - (float)c - .5f - .25f * (one(w, ring, seed + 39) - .5f)) / (wide * big), dy = (s - mid_ - .14f * (one(w, ring, seed + 40) - .5f)) / (.15f * big);
            pit = mostf(pit, eased((1.f - dx * dx - dy * dy + .9f * (f2 - .5f) + .5f * (f3 - .5f)) / 1.1f) * (ring ? .6f : 1.f));
        }
    }
    pit *= e->crypts;
    // Folds round it, that an open pupil lays.
    const float fold = eased((s - .55f) / .2f) * (.5f + .5f * sinf((s + .02f * f1) * 46.f)) * .5f;
    float light = mixed(.62f, 1.38f, thread) * (1.f - .58f * gap) * (1.f - .24f * wedge) * (1.f + .85f * speck) * (1.f - .60f * pit) * (1.f + .40f * frill) * (1.f - .10f * fold);
    // Next to the pupil it is another colour, and a dark hem stands round that.
    const float within_ = 1.f - eased((s - frill_at + .10f) / .24f);
    V3 c = lerp(e->color, e->inner, within_ * (.55f + .4f * thread));
    const V3 grey = v3(1.f, .96f, .88f);
    c = toned(c, light);
    c = lerp(c, mul(grey, dot(c, v3(.25f, .6f, .15f)) * 1.3f), .42f * thread * thread * (1.f - gap) * leastf(dot(e->color, v3(.25f, .6f, .15f)) * 9.f, 1.f));
    // What is deeper is so in its colour too.
    const float most = mostf(mostf(e->color.c[0], e->color.c[1]), mostf(e->color.c[2], 1e-4f)), deep = .55f * mostf(gap, .7f * wedge);
    for (int k = 0; k < 3; k++) c.c[k] *= mixed(1.f, e->color.c[k] / most, deep);
    const float hem = 1.f - eased(s / .045f);
    c = lerp(c, v3(.012f, .008f, .006f), .85f * hem);
    c = toned(c, 1.f - e->ring * eased((q - .70f - .05f * (f1 - .5f)) / .30f));
    const float dark = eased((hole - q) / .022f + .5f);
    c = lerp(c, v3(.0035f, .0035f, .0035f), dark);
    o.color = lerp(c, o.color, white);
    // Within the clear of the eye nothing shines: what mirrors is the cornea before it.
    o.rough = mixed(mixed(.62f, 1.f, dark), o.rough, white);
    o.pupil = dark > .5f ? 1.f : 0.f;
    o.rise = mixed((.0065f * (thread - .5f) - .004f * gap - .011f * pit + .010f * frill - .004f * fold) * (1.f - dark), o.rise, white);
    return o;
}
GlobeLook globe_seen(const GlobeEye *e, const GlobeStand *s, V3 p) {
    const V3 d = mul(sub(p, s->at), 1.f / e->r);
    return globe_look(e, v3(dot(d, s->axes[0]), dot(d, s->axes[1]), dot(d, s->axes[2])));
}
