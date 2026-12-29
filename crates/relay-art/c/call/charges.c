// Drawings by a name for shields, banners, seals and coins, in black and white: what tex.stamp(shape="lion") and its kin lay on. Each fills
// the square from -1 to 1, up is +y, and looks to the left as a shield's beasts do. A loop within another is a hole.
#include "call/charges.h"

typedef struct { float x, y; } At;
typedef struct { const At *p; size_t n; bool mirrored; } Loop;       // mirrored: its right half, from the middle's top to its foot, or a loop of its own on each side
typedef struct { const char *name; Loop of[6]; } Charge;
#define L(name, ...) static const At name[] = {__VA_ARGS__}

// A lion on its hind legs, claws out, its tail over its back.
L(LION, {-.54f, .93f}, {-.46f, .96f}, {-.42f, 1.00f}, {-.34f, 1.00f}, {-.28f, .95f}, {-.17f, 1.00f}, {-.15f, .88f}, {-.02f, .92f}, {-.02f, .79f}, {.12f, .78f}, {.07f, .66f}, {.20f, .62f}, {.11f, .52f}, {.23f, .46f},
    {.13f, .38f}, {.22f, .30f}, {.14f, .22f}, {.20f, .08f}, {.28f, -.06f}, {.35f, -.18f}, {.44f, -.26f}, {.54f, -.20f}, {.61f, -.08f}, {.62f, .10f}, {.55f, .30f}, {.50f, .50f}, {.56f, .66f}, {.50f, .76f}, {.58f, .80f},
    {.58f, .92f}, {.68f, .88f}, {.74f, 1.00f}, {.81f, .87f}, {.92f, .88f}, {.88f, .77f}, {.95f, .66f}, {.82f, .64f}, {.75f, .58f}, {.70f, .45f}, {.76f, .28f}, {.81f, .08f}, {.77f, -.14f}, {.66f, -.30f}, {.56f, -.38f},
    {.57f, -.50f}, {.62f, -.62f}, {.54f, -.74f}, {.46f, -.83f}, {.56f, -.86f}, {.68f, -.86f}, {.63f, -.96f}, {.52f, -.93f}, {.46f, -1.00f}, {.38f, -.95f}, {.27f, -1.00f}, {.23f, -.91f}, {.32f, -.80f}, {.36f, -.68f},
    {.28f, -.55f}, {.16f, -.46f}, {.03f, -.43f}, {-.06f, -.50f}, {-.08f, -.62f}, {-.18f, -.70f}, {-.25f, -.80f}, {-.16f, -.87f}, {-.27f, -.89f}, {-.32f, -.98f}, {-.41f, -.90f}, {-.52f, -.93f}, {-.50f, -.82f}, {-.42f, -.70f},
    {-.34f, -.58f}, {-.27f, -.44f}, {-.20f, -.30f}, {-.17f, -.14f}, {-.22f, 0.f}, {-.36f, -.04f}, {-.50f, -.13f}, {-.62f, -.22f}, {-.66f, -.33f}, {-.75f, -.27f}, {-.87f, -.30f}, {-.83f, -.20f}, {-.91f, -.12f},
    {-.79f, -.11f}, {-.68f, -.05f}, {-.55f, .06f}, {-.42f, .14f}, {-.34f, .20f}, {-.28f, .26f}, {-.38f, .28f}, {-.56f, .28f}, {-.72f, .25f}, {-.78f, .17f}, {-.85f, .24f}, {-.97f, .24f}, {-.91f, .33f}, {-.96f, .43f},
    {-.83f, .41f}, {-.72f, .40f}, {-.56f, .42f}, {-.42f, .42f}, {-.32f, .44f}, {-.40f, .50f}, {-.52f, .52f}, {-.63f, .52f}, {-.71f, .58f}, {-.62f, .62f}, {-.52f, .65f}, {-.64f, .67f}, {-.78f, .69f}, {-.84f, .76f},
    {-.83f, .85f}, {-.74f, .88f}, {-.63f, .87f});
L(LION_EYE, {-.62f, .79f}, {-.55f, .84f}, {-.48f, .81f}, {-.55f, .77f});
L(LION_EAR, {-.36f, .92f}, {-.26f, .84f}, {-.20f, .70f}, {-.24f, .56f}, {-.28f, .70f}, {-.36f, .80f});
L(LION_RIB, {.08f, .16f}, {.17f, .06f}, {.24f, -.09f}, {.27f, -.24f}, {.22f, -.10f}, {.14f, .04f});

// An eagle with its wings spread, its head to one side.
L(EAGLE, {-.02f, .98f}, {-.13f, .93f}, {-.26f, .88f}, {-.30f, .78f}, {-.20f, .80f}, {-.11f, .77f}, {-.12f, .66f}, {-.17f, .56f}, {-.24f, .62f}, {-.34f, .76f}, {-.46f, .88f}, {-.56f, .95f}, {-.62f, .82f}, {-.72f, .86f}, {-.74f, .68f}, {-.85f, .68f}, {-.84f, .48f}, {-.95f, .44f}, {-.90f, .26f}, {-1.f, .18f},
    {-.92f, .02f}, {-.99f, -.10f}, {-.88f, -.22f}, {-.90f, -.38f}, {-.76f, -.36f}, {-.72f, -.50f}, {-.62f, -.38f}, {-.54f, -.44f}, {-.50f, -.28f}, {-.40f, -.28f}, {-.36f, -.14f}, {-.27f, -.16f}, {-.24f, -.30f}, {-.32f, -.42f}, {-.44f, -.50f}, {-.56f, -.50f}, {-.48f, -.58f}, {-.54f, -.68f}, {-.42f, -.62f},
    {-.38f, -.72f}, {-.32f, -.60f}, {-.22f, -.52f}, {-.15f, -.46f}, {-.20f, -.62f}, {-.30f, -.76f}, {-.22f, -.80f}, {-.20f, -.92f}, {-.10f, -.86f}, {0.f, -1.f}, {.10f, -.86f}, {.20f, -.92f}, {.22f, -.80f}, {.30f, -.76f}, {.20f, -.62f}, {.15f, -.46f}, {.22f, -.52f}, {.32f, -.60f}, {.38f, -.72f}, {.42f, -.62f},
    {.54f, -.68f}, {.48f, -.58f}, {.56f, -.50f}, {.44f, -.50f}, {.32f, -.42f}, {.24f, -.30f}, {.27f, -.16f}, {.36f, -.14f}, {.40f, -.28f}, {.50f, -.28f}, {.54f, -.44f}, {.62f, -.38f}, {.72f, -.50f}, {.76f, -.36f}, {.90f, -.38f}, {.88f, -.22f}, {.99f, -.10f}, {.92f, .02f}, {1.f, .18f}, {.90f, .26f},
    {.95f, .44f}, {.84f, .48f}, {.85f, .68f}, {.74f, .68f}, {.72f, .86f}, {.62f, .82f}, {.56f, .95f}, {.46f, .88f}, {.34f, .76f}, {.24f, .62f}, {.17f, .56f}, {.16f, .70f}, {.15f, .84f}, {.09f, .94f});
L(EAGLE_EYE, {-.09f, .87f}, {-.04f, .90f}, {0.f, .86f}, {-.05f, .83f});
L(EAGLE_WING, {.33f, .56f}, {.42f, .42f}, {.52f, .24f}, {.56f, .04f}, {.48f, .20f}, {.39f, .36f});

// A stag's head from the front.
L(STAG, {0.f, .22f}, {.12f, .20f}, {.17f, .32f}, {.16f, .50f}, {.10f, .66f}, {.16f, .80f}, {.17f, .66f}, {.24f, .54f}, {.27f, .40f}, {.40f, .46f}, {.48f, .60f}, {.45f, .78f}, {.38f, .92f}, {.52f, .82f}, {.56f, .64f}, {.68f, .74f}, {.72f, .92f}, {.76f, .74f}, {.70f, .60f}, {.84f, .62f}, {.92f, .74f}, {.92f, .56f},
    {.80f, .48f}, {.62f, .44f}, {.48f, .34f}, {.34f, .24f}, {.26f, .10f}, {.40f, .16f}, {.60f, .18f}, {.72f, .12f}, {.56f, .0f}, {.38f, -.06f}, {.25f, -.10f}, {.25f, -.28f}, {.18f, -.50f}, {.15f, -.72f}, {.13f, -.90f}, {0.f, -1.f});
L(STAG_EYE, {.10f, -.16f}, {.20f, -.10f}, {.20f, -.20f}, {.13f, -.24f});
L(STAG_NOSE, {0.f, -.78f}, {.08f, -.76f}, {.07f, -.86f}, {0.f, -.90f});

// A wolf's head, torn off at the neck as they are drawn.
L(WOLF, {-.12f, .98f}, {-.04f, .74f}, {.10f, .92f}, {.16f, .66f}, {.34f, .60f}, {.30f, .48f}, {.52f, .36f}, {.44f, .24f}, {.66f, .10f}, {.56f, .0f}, {.78f, -.16f}, {.66f, -.24f}, {.86f, -.42f}, {.72f, -.48f}, {.84f, -.70f}, {.62f, -.64f}, {.62f, -.92f}, {.40f, -.74f}, {.28f, -1.f}, {.14f, -.74f}, {-.06f, -.94f},
    {-.06f, -.62f}, {-.16f, -.40f}, {-.14f, -.22f}, {-.28f, -.24f}, {-.46f, -.34f}, {-.62f, -.36f}, {-.70f, -.28f}, {-.58f, -.20f}, {-.42f, -.08f}, {-.52f, -.06f}, {-.56f, .02f}, {-.64f, -.06f}, {-.70f, .02f}, {-.78f, -.04f}, {-.90f, .02f}, {-.96f, .14f}, {-.86f, .22f}, {-.64f, .30f}, {-.44f, .42f}, {-.32f, .56f}, {-.24f, .70f});
L(WOLF_EYE, {-.34f, .32f}, {-.24f, .42f}, {-.12f, .40f}, {-.20f, .32f});
L(WOLF_EAR, {-.10f, .80f}, {-.04f, .64f}, {-.12f, .58f}, {-.16f, .68f});

L(CROWN, {0.f, .78f}, {.09f, .70f}, {.05f, .58f}, {.18f, .10f}, {.40f, .40f}, {.36f, .52f}, {.45f, .62f}, {.55f, .54f}, {.50f, .42f}, {.58f, .02f}, {.84f, .30f}, {.82f, .42f}, {.92f, .50f}, {1.f, .40f}, {.93f, .28f}, {.80f, -.38f}, {.84f, -.44f}, {.80f, -.72f}, {0.f, -.78f});
L(CROWN_BAND, {0.f, -.42f}, {.72f, -.40f}, {.72f, -.46f}, {0.f, -.49f});
L(CROWN_GEM, {0.f, -.54f}, {.10f, -.60f}, {0.f, -.67f});
L(CROWN_GEMS, {.36f, -.52f}, {.46f, -.58f}, {.36f, -.65f}, {.26f, -.59f});

L(LILY, {0.f, 1.f}, {.12f, .80f}, {.22f, .56f}, {.22f, .34f}, {.14f, .12f}, {.10f, -.06f}, {.24f, -.04f}, {.36f, .14f}, {.48f, .34f}, {.66f, .42f}, {.84f, .34f}, {.92f, .14f}, {.86f, -.08f}, {.72f, -.16f}, {.60f, -.08f}, {.62f, .02f}, {.72f, .02f}, {.68f, .14f}, {.56f, .10f}, {.46f, -.06f}, {.36f, -.18f}, {.36f, -.32f},
    {.14f, -.32f}, {.20f, -.50f}, {.34f, -.62f}, {.42f, -.54f}, {.48f, -.68f}, {.36f, -.80f}, {.20f, -.74f}, {.10f, -.66f}, {.08f, -.84f}, {0.f, -1.f});
L(LILY_BAND, {0.f, -.17f}, {.28f, -.18f}, {.28f, -.23f}, {0.f, -.23f});

L(TOWER, {0.f, .98f}, {.14f, .98f}, {.14f, .80f}, {.28f, .80f}, {.28f, .98f}, {.44f, .98f}, {.44f, .80f}, {.54f, .80f}, {.54f, .98f}, {.70f, .98f}, {.70f, .54f}, {.52f, .40f}, {.52f, -.62f}, {.68f, -.78f}, {.68f, -1.f}, {.22f, -1.f}, {.22f, -.56f}, {.12f, -.42f}, {0.f, -.36f});
L(TOWER_SLIT, {0.f, .22f}, {.08f, .14f}, {.08f, -.10f}, {0.f, -.10f});
L(TOWER_COURSE, {0.f, .44f}, {.40f, .44f}, {.40f, .39f}, {0.f, .39f});

L(SWORD, {0.f, 1.f}, {.08f, .86f}, {.09f, -.38f}, {.40f, -.34f}, {.46f, -.42f}, {.40f, -.50f}, {.07f, -.50f}, {.06f, -.80f}, {.13f, -.88f}, {.11f, -.97f}, {0.f, -1.f});
L(SWORD_FULLER, {0.f, .60f}, {.02f, .50f}, {.02f, -.30f}, {0.f, -.30f});

L(KEY, {-.09f, .30f}, {-.09f, -1.f}, {.09f, -1.f}, {.09f, -.92f}, {.42f, -.92f}, {.42f, -.78f}, {.30f, -.78f}, {.30f, -.68f}, {.46f, -.68f}, {.46f, -.52f}, {.09f, -.52f}, {.09f, .30f}, {.26f, .36f}, {.40f, .50f}, {.44f, .66f}, {.38f, .84f}, {.24f, .96f}, {0.f, 1.f}, {-.24f, .96f}, {-.38f, .84f}, {-.44f, .66f}, {-.40f, .50f}, {-.26f, .36f});
L(KEY_BOW, {0.f, .84f}, {.18f, .78f}, {.26f, .66f}, {.18f, .54f}, {0.f, .48f}, {-.18f, .54f}, {-.26f, .66f}, {-.18f, .78f});

L(HAMMER, {-.10f, .42f}, {-.10f, -1.f}, {.10f, -1.f}, {.10f, .42f}, {.52f, .42f}, {.60f, .34f}, {.74f, .34f}, {.74f, .94f}, {.60f, .94f}, {.52f, .86f}, {-.30f, .88f}, {-.60f, .74f}, {-.84f, .48f}, {-.50f, .54f}, {-.30f, .44f});
L(HAMMER_FACE, {-.16f, .72f}, {.42f, .72f}, {.42f, .58f}, {-.16f, .58f});

L(SKULL, {0.f, 1.f}, {.28f, .96f}, {.52f, .82f}, {.68f, .58f}, {.72f, .28f}, {.66f, .02f}, {.66f, -.14f}, {.52f, -.26f}, {.40f, -.34f}, {.38f, -.60f}, {.32f, -.84f}, {.16f, -.96f}, {0.f, -.98f});
L(SKULL_EYE, {.16f, .20f}, {.30f, .28f}, {.48f, .22f}, {.52f, .04f}, {.42f, -.10f}, {.24f, -.08f}, {.14f, .04f});
L(SKULL_NOSE, {0.f, -.04f}, {.10f, -.26f}, {.04f, -.30f}, {0.f, -.24f});
L(SKULL_TEETH, {0.f, -.50f}, {.24f, -.47f}, {.24f, -.52f}, {.15f, -.54f}, {.15f, -.76f}, {.12f, -.76f}, {.12f, -.55f}, {.02f, -.56f}, {.02f, -.80f}, {0.f, -.80f});

L(OAK, {0.f, 1.f}, {.12f, .92f}, {.20f, .98f}, {.30f, .84f}, {.42f, .86f}, {.46f, .72f}, {.62f, .72f}, {.60f, .56f}, {.76f, .50f}, {.70f, .36f}, {.86f, .24f}, {.74f, .12f}, {.84f, -.04f}, {.66f, -.10f}, {.66f, -.26f}, {.48f, -.22f}, {.38f, -.36f}, {.28f, -.22f}, {.16f, -.14f}, {.13f, -.40f}, {.16f, -.62f}, {.30f, -.76f},
    {.52f, -.84f}, {.70f, -.98f}, {.44f, -.92f}, {.24f, -.88f}, {.16f, -1.f}, {.08f, -.84f}, {0.f, -.96f});
L(OAK_GAP, {.18f, .02f}, {.34f, .14f}, {.44f, .32f}, {.30f, .24f}, {.16f, .16f});
L(OAK_GAPS, {.14f, .42f}, {.24f, .56f}, {.24f, .72f}, {.12f, .58f});

#define ONE(l) {l, sizeof l / sizeof *l, false}
#define TWO(l) {l, sizeof l / sizeof *l, true}
static const Charge CHARGES[] = {{"lion", {ONE(LION), ONE(LION_EYE), ONE(LION_EAR), ONE(LION_RIB)}}, {"eagle", {ONE(EAGLE), ONE(EAGLE_EYE), TWO(EAGLE_WING)}}, {"stag", {TWO(STAG), TWO(STAG_EYE), TWO(STAG_NOSE)}}, {"wolf", {ONE(WOLF), ONE(WOLF_EYE), ONE(WOLF_EAR)}},
    {"crown", {TWO(CROWN), TWO(CROWN_BAND), TWO(CROWN_GEM), TWO(CROWN_GEMS)}}, {"lily", {TWO(LILY), TWO(LILY_BAND)}}, {"tower", {TWO(TOWER), TWO(TOWER_SLIT), TWO(TOWER_COURSE)}}, {"sword", {TWO(SWORD), TWO(SWORD_FULLER)}}, {"key", {ONE(KEY), ONE(KEY_BOW)}},
    {"hammer", {ONE(HAMMER), ONE(HAMMER_FACE)}}, {"skull", {TWO(SKULL), TWO(SKULL_EYE), TWO(SKULL_NOSE), TWO(SKULL_TEETH)}}, {"oak", {TWO(OAK), TWO(OAK_GAP), TWO(OAK_GAPS)}}};
_Static_assert(COUNT(CHARGES) == CALL_CHARGES, "call_CHARGES has as many names");
const char *const call_CHARGES[CALL_CHARGES] = {"lion", "eagle", "stag", "wolf", "crown", "lily", "tower", "sword", "key", "hammer", "skull", "oak"};

static D2 at(At p, bool other) { return (D2){{other ? -(double)p.x : (double)p.x, (double)p.y}}; }
/// Where a line turns a little it is round, and where it turns much, by 55 degrees or more, a point: each slight corner cut off, twice.
static D2s rounded(Star *s, D2s l) {
    for (int round_ = 0; round_ < 2; round_++) {
        D2s o = {0};
        for (size_t i = 0; i < l.n; i++) {
            const D2 a = AT(l, (i + l.n - 1) % l.n), p = AT(l, i), b = AT(l, (i + 1) % l.n);
            const double x0 = p.c[0] - a.c[0], y0 = p.c[1] - a.c[1], x1 = b.c[0] - p.c[0], y1 = b.c[1] - p.c[1];
                    if (x0 * x1 + y0 * y1 < 0.57 * hypot(x0, y0) * hypot(x1, y1)) { ADD(o, p); continue; }
            ADD(o, ((D2){{p.c[0] - x0 * 0.25, p.c[1] - y0 * 0.25}}));
            ADD(o, ((D2){{p.c[0] + x1 * 0.25, p.c[1] + y1 * 0.25}}));
        }
        l = o;
    }
    return l;
}
bool call_charge(Star *s, Text name, RD2sList *out) {
    size_t i = 0;
    while (i < COUNT(CHARGES) && !recipe_is(name, CHARGES[i].name)) i++;
    if (i == COUNT(CHARGES)) return false;
    for (size_t k = 0; k < COUNT(CHARGES[i].of) && CHARGES[i].of[k].n; k++) {
        const Loop *l = &CHARGES[i].of[k];
        D2s a = {0}, b = {0};
        for (size_t j = 0; j < l->n; j++) ADD(a, at(l->p[j], false));
        if (!l->mirrored) { ADD(*out, rounded(s, a)); continue; }
        // One that begins or ends in the middle is one loop with its other half; one that does not is there twice.
        const bool whole_ = l->p[0].x == 0.f && l->p[l->n - 1].x == 0.f;
        for (size_t j = l->n; j-- > 0;) if (!whole_ || l->p[j].x != 0.f) ADD(b, at(l->p[j], true));
        if (whole_) { for (size_t j = 0; j < b.n; j++) ADD(a, AT(b, j)); ADD(*out, rounded(s, a)); } else { ADD(*out, rounded(s, a)); ADD(*out, rounded(s, b)); }
    }
    return true;
}
