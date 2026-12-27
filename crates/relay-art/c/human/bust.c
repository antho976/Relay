#include "human/bust.h"
#include "human/files.h"
#include <stdio.h>
#include <stdlib.h>

#define PICK(i, ...) (((const float[]){__VA_ARGS__})[i])
#define DEEP(name, letters) ((name) ? (uint32_t)(strchr(letters, name) ? strchr(letters, name) - (letters) : 99) : 99)

/// A small whole number, as the Rust reads one: no sign but a plus, nothing beside it.
static bool small(const char *s, uint8_t *out) {
    int n = 0;
    if (*s == '+') s++;
    if (!*s) return false;
    for (; *s; s++) { if (*s < '0' || *s > '9' || (n = n * 10 + (*s - '0')) > 255) return false; }
    *out = (uint8_t)n;
    return true;
}
static BustOf told(const char *name) {
    char a = name[0], b = a ? name[1] : 0;
    const char *rest = b ? name + 2 : "";
    BustOf o = {.is = OF_SKIN};
#define ROW(letters, what, at, from) { uint32_t r = DEEP(at, letters); if (r != 99 && small(from, &o.k)) { o.is = what; o.r = (uint8_t)r; } return o; }
    switch (a) {
        case 'E': ROW("zabcdefg", OF_LID, b, rest)
        case 'L': ROW("abcdef", OF_LIP, b, rest)
        case 'M': ROW("abcd", OF_BAG, b, rest)
        case 'J': if (b == 'e' || b == 'f' || b == 'g') { o.is = OF_NECK; o.down = b == 'e' ? 0.25f : b == 'f' ? 0.6f : 1.f; } return o;
        case 'S': {
            // The row is all but a letter at its end, or all but its last number.
            size_t n = strlen(name + 1), row = n;
            while (row && (name[row] < '0' || name[row] > '9')) row--;
            if (row == n && row) row--;
            static const struct { const char *row; float down; } ROWS[] = {{"15", 0.15f}, {"16", 0.4f}, {"17", 0.7f}, {"18", 1.f}};
            for (int i = 0; i < 4; i++) if (row == 2 && !memcmp(name + 1, ROWS[i].row, 2)) { o.is = OF_NECK; o.down = ROWS[i].down; }
            return o;
        }
        default: ROW("ABHTUWXY", OF_EAR, a, name + (a != 0))
    }
#undef ROW
}
/// How far a point is over the lips, the lids and the ears: 0 where the lips meet and 1 where their red ends, 0 on the edge of a lid and 1
/// in its fold, 1 on an ear.
static V3 over(const BustOf *o) {
    switch (o->is) {
        case OF_LIP: return v3(PICK(o->r, 0.f, 0.33f, 0.67f, 1.f, 1.5f, 2.2f), 3.f, 0.f);
        case OF_BAG: return v3(-0.5f, 3.f, 0.f);
        case OF_LID: return v3(3.f, PICK(o->r, -0.3f, 0.f, 0.33f, 0.67f, 1.f, 1.6f, 2.4f, 3.f), 0.f);
        case OF_EAR: return v3(3.f, 3.f, leastf((float)o->r / 2.f, 1.f));
        case OF_NECK: case OF_SKIN: default: return v3(3.f, 3.f, 0.f);
    }
}
BustBase bust_base(Mem *m) {
    CageWritten w = cage_read(m, (const char *)human_cage_file.p, human_cage_file.n);
    BustBase b = {.names = w.names, .on = w.at};
    Flags mid = {0};
    Floats four = {0};
    SIZED(m, mid, w.at.n);
    SIZED(m, b.of, w.at.n);
    SIZED(m, four, w.at.n * 4);
    for (size_t i = 0; i < w.at.n; i++) {
        AT(mid, i) = AT(w.at, i).c[0] == 0.f;
        AT(b.of, i) = told(AT(w.names, i));
        V3 o = over(&AT(b.of, i));
        AT(four, i * 4) = 1.f;
        for (size_t k = 0; k < 3; k++) AT(four, i * 4 + 1 + k) = o.c[k];
    }
    b.nets = cage_nets(m, w.from, w.v, mid, BUST_LEVELS);
    b.still = cage_smooth3(m, &b.nets, cage_through(m, &b.nets, w.at, 12));
    Floats all = cage_smooth(m, &b.nets, four.p, 4);
    SIZED(m, b.over, all.n / 4);
    for (size_t i = 0; i < b.over.n; i++) for (size_t k = 0; k < 3; k++) AT(b.over, i).c[k] = AT(all, i * 4 + 1 + k);
    b.down = chin_rows(m, w.names, w.at);
    return b;
}
size_t bust_point(const BustBase *b, const char *name) {
    for (size_t i = 0; i < b->names.n; i++) if (!strcmp(AT(b->names, i), name)) return i;
    return 0;
}

typedef struct { V3 at, r, by; } Pull;
enum { PULLS = 96 };
/// What a head is like, as its regions go by it. far_down: how much longer its jaw.
typedef struct { Pull pull[PULLS]; size_t n; float soft, skull, broad, far_down, after, wide, nl, nw, skull_long, crown, nose_ridge, nose_ball; } Shape;
static void draw(Shape *s, V3 at, V3 r, V3 by) {
    if (!(len(by) > 1e-5f)) return;
    if (s->n == PULLS) give_up("a head drawn along in more places than there is room for");
    s->pull[s->n++] = (Pull){at, r, by};
}
/// The regions alone, at a place of the usual head.
static V3 moved(const Shape *s, V3 q) {
    V3 d = v3(0.f, 0.f, 0.f);
    for (size_t i = 0; i < s->n; i++) d = add(d, bust_pull(q, s->pull[i].at, s->pull[i].r, s->pull[i].by));
    d.c[0] *= easef(q.c[0] / 0.8f);
    // The s->skull over the brow and behind the ears.
    float w = easef((q.c[2] + 0.45f * (q.c[1] + 3.f) - 0.5f) / 5.f);
    d = add(d, mul(sub(q, v3(0.f, 1.f, 1.f)), s->skull * w));
    // Long from front to back, or short and round; high over the brow, or low.
    float above = easef((q.c[2] + 5.f) / 5.f);
    d.c[1] += (q.c[1] + 2.f) * 0.085f * s->skull_long * easef((q.c[1] + 3.f) / 5.f) * above;
    d.c[0] -= q.c[0] * 0.045f * s->skull_long * easef((q.c[1] + 8.f) / 6.f) * above;
    d.c[2] += mostf(q.c[2] - 3.f, 0.f) * 0.10f * s->crown * easef((q.c[2] - 3.f) / 3.f);
    // The whole of it broader or narrower, its middle less so.
    d.c[0] += q.c[0] * s->broad * (0.45f + 0.55f * easef((q.c[0] - 1.f) / 4.f));
    // The face below the nose's root, longer or shorter: the lip under the nose least of all, and the chin takes what that leaves.
    float front = easef((1.5f - q.c[1]) / 5.f);
    if (q.c[2] < -1.f) { d.c[2] += (q.c[2] + 1.f + 1.5f * (easef((-4.6f - q.c[2]) / 2.0f) - easef((-8.4f - q.c[2]) / 2.6f))) * s->far_down * front; }
    // What is under the nose goes most of the way with it: the lip between them is neither an ape's nor none.
    d.c[2] -= 0.30f * s->after * easef((-4.6f - q.c[2]) / 1.4f) * front;
    // The jaw, from its corner to beside the chin.
    float low = easef((-0.8f - q.c[2]) / 7.0f) * easef((q.c[0] - 1.6f) / 2.6f) * easef((3.f - q.c[1]) / 3.f);
    float drawn = q.c[0] * s->wide * low;
    // Hers is an oval: under the mouth it draws in to a small round chin.
    if (s->soft > 0.f && q.c[1] < -1.f) { drawn -= q.c[0] * 0.135f * s->soft * easef((-5.0f - q.c[2]) / 5.4f) * easef((q.c[2] + 14.4f) / 3.4f) * easef((-q.c[1] - 1.f) / 3.f) * (0.4f + 0.6f * easef((q.c[0] - 1.f) / 2.2f)); }
    d.c[0] += drawn;
    // Drawn in, the cheek beside the mouth keeps as far forward as it was, or the mouth would stand on a muzzle.
    if (drawn < 0.f) { d.c[1] += 0.75f * drawn * easef((q.c[0] - 1.7f) / 1.2f) * easef((5.6f - q.c[0]) / 1.8f) * easef((-5.f - q.c[1]) / 2.f) * easef((q.c[2] + 10.2f) / 2.f); }
    // The nose as a whole, longer or shorter: what stands out most goes furthest, so its line stays a line.
    if (q.c[1] < -8.6f && q.c[0] < 2.9f && q.c[2] < 1.2f && q.c[2] > -6.2f) {
        float w = easef((2.9f - q.c[0]) / 1.3f) * easef((q.c[2] + 6.2f) / 1.3f) * easef((1.2f - q.c[2]) / 1.6f);
        d.c[1] += (q.c[1] + 8.6f) * 0.26f * s->nl * w;
        d.c[2] += (q.c[2] - 0.2f) * 0.10f * s->nl * w;
    }
    // Her bridge is as s->wide as it is round, and runs out into the cheeks.
    if (s->soft > 0.f && q.c[1] < -8.4f && q.c[0] < 2.2f) {
        d.c[0] += q.c[0] * 0.04f * s->soft * easef((0.8f - q.c[2]) / 1.2f) * easef((q.c[2] + 4.6f) / 1.2f) * easef((2.2f - q.c[0]) / 1.0f);
    }
    // Its bridge is a blade or a s->broad back; its tip fine or a ball.
    if (q.c[1] < -8.7f && q.c[0] < 2.f && q.c[2] < 1.6f && q.c[2] > -5.4f) {
        float aside = easef((2.f - q.c[0]) / 1.0f);
        d.c[0] += q.c[0] * aside * (0.24f * s->nose_ridge * easef((1.6f - q.c[2]) / 1.4f) * easef((q.c[2] + 3.8f) / 1.4f) + 0.24f * s->nose_ball * easef((-2.6f - q.c[2]) / 1.0f) * easef((-q.c[1] - 9.6f) / 1.0f));
    }
    // The nose's wings and its sides.
    if (q.c[1] < -8.8f && q.c[2] < 0.6f && q.c[2] > -5.2f && q.c[0] < 2.6f) {
        float w = easef((q.c[2] - 0.6f) / -3.6f) * easef((2.6f - q.c[0]) / 0.9f) * easef((q.c[2] + 5.3f) / 0.6f);
        d.c[0] += q.c[0] * s->nw * w;
    }
    return d;
}
BustHead bust_head(Mem *mem, const BustBase *b, const BustLike *like) {
#define f(name) like->face(like->of, name)
#define pull(at, r, by) draw(&shape, at, r, by)
    Shape shape = {.n = 0};
    float m = (like->masc - 0.5f) * 2.f, old = like->old, young = like->young, heavy = like->heavy, lean = like->lean;
    // How much of a woman's softer shape.
    float soft = mostf(-m, 0.f) * (1.f - 0.7f * leastf(lean, 1.f)) * (1.f - 0.6f * old);
    // ---- forehead and brow
    float fore = f("forehead") + 0.75f * young - (m > 0.f ? 0.12f : 0.50f) * m;
    // It leans from the brow up.
    pull(v3(0.f, -8.6f, 7.2f), v3(8.5f, 6.f, 6.4f), v3(0.f, -0.72f * fore, 0.10f * fore));
    // Hers is round, foremost in its middle.
    pull(v3(0.f, -5.6f, 9.6f), v3(8.5f, 6.0f, 4.8f), v3(0.f, -0.60f * soft, 0.34f * soft));
    float brow = f("brow") + (m > 0.f ? 0.36f : 0.85f) * m - 0.45f * young;
    // A ridge stands out; where there is none the forehead runs straight down to the eyes.
    float tall = brow > 0.f ? 2.0f : 2.3f, far = brow > 0.f ? 0.46f : 0.26f;
    pull(v3(2.5f, -9.4f, 2.1f), v3(3.8f, 3.f, tall), v3(0.f, -far * brow, -0.16f * brow));
    pull(v3(0.f, -9.6f, 2.0f), v3(2.6f, 2.4f, tall), v3(0.f, -0.55f * far * brow, 0.f));
    pull(v3(4.9f, -7.7f, 1.7f), v3(2.4f, 2.8f, tall), v3(0.10f * brow, -0.20f * brow, 0.f));
    // Her brow runs down into the nose nearly level, with no knob at its inner ends.
    pull(v3(0.f, -9.1f, -0.1f), v3(2.4f, 1.8f, 1.5f), v3(0.f, -0.24f * soft, 0.f));
    pull(v3(0.66f, -9.5f, 1.9f), v3(0.7f, 1.6f, 1.4f), v3(0.f, -0.05f * soft, 0.f));
    // It is arched, highest over the outer third.
    pull(v3(4.0f, -8.8f, 2.2f), v3(2.6f, 2.8f, 1.9f), v3(0.f, 0.f, 0.26f * soft));
    // ---- nose
    float nl = f("nose_long") + (m > 0.f ? 0.30f : 0.16f) * m - 0.75f * young + 0.22f * old;
    // However short, it is still a nose.
    nl = (nl < 0.f ? nl / (1.f - 0.6f * nl) : nl);
    float after = f("nose_long");
    after = after < 0.f ? after / (1.f - 0.6f * after) : after;
    float nw = 0.30f * f("nose_wide") + 0.06f * mostf(m, 0.f) - 0.05f * young + 0.05f * old + 0.06f * heavy;
    float hump = f("nose_bridge") + (m > 0.f ? 0.30f : -0.10f) * m - 0.85f * young;
    float up = f("nose_tip") - (m > 0.f ? 0.55f : 0.24f) * m + 0.55f * young - 0.30f * old;
    pull(v3(0.f, -10.2f, -1.4f), v3(3.0f, 3.2f, 3.2f), v3(0.f, -0.38f * hump, 0.f));
    pull(v3(0.f, -9.2f, 0.3f), v3(2.3f, 2.0f, 2.0f), v3(0.f, -0.19f * hump, 0.f));
    // Hers stands out as far for its length, and dips a little.
    pull(v3(0.f, -9.9f, -1.7f), v3(2.4f, 2.8f, 2.4f), v3(0.f, -0.10f * soft, 0.f));
    pull(v3(0.f, -11.4f, -4.0f), v3(2.4f, 2.6f, 2.2f), v3(0.f, -0.16f * soft, 0.f));
    pull(v3(0.f, -11.6f, -4.1f), v3(1.6f, 2.0f, 1.6f), v3(0.f, 0.10f * up, 0.42f * up));
    pull(v3(0.f, -9.2f, 0.5f), v3(1.7f, 2.4f, 2.0f), v3(0.f, -0.34f * f("nose_root"), 0.05f * f("nose_root")));
    pull(v3(0.f, -11.1f, -4.0f), v3(1.5f, 1.8f, 1.4f), v3(0.f, -0.10f * f("nose_ball"), -0.08f * f("nose_ball")));
    pull(v3(1.45f, -9.8f, -4.3f), v3(1.0f, 1.5f, 1.2f), v3(0.06f * f("nostrils"), 0.f, 0.30f * f("nostrils")));
    // ---- cheeks
    float bones = f("cheekbones") + (m > 0.f ? 0.10f : 0.35f) * m + 0.25f * lean - 0.45f * young - 0.15f * heavy;
    bones = (bones > 0.6f ? 0.6f + 0.5f * (bones - 0.6f) : bones);
    pull(v3(5.1f, -7.0f, -2.0f), v3(3.2f, 3.8f, 3.0f), v3(0.24f * bones, -0.28f * bones, 0.10f * bones));
    pull(v3(6.5f, -3.6f, -1.6f), v3(2.2f, 3.8f, 2.8f), v3(0.22f * bones, 0.f, 0.f));
    float full = 0.75f * f("cheeks") + 1.35f * heavy + 0.75f * young - 0.14f * mostf(m, 0.f) - 0.42f * leastf(m, 0.f) - 0.80f * lean - 0.35f * old;
    pull(v3(4.7f, -7.0f, -5.2f), v3(3.0f, 4.0f, 3.4f), v3(0.45f * full, -0.42f * full, 0.f));
    pull(v3(3.2f, -8.6f, -3.4f), v3(2.0f, 2.4f, 1.8f), v3(0.f, -0.16f * full, 0.f));
    pull(v3(4.6f, -5.6f, -9.0f), v3(3.2f, 4.0f, 2.8f), v3(0.62f * heavy + 0.18f * old, -0.20f * heavy, -0.55f * heavy - 0.45f * old));
    pull(v3(0.f, -6.4f, -11.6f), v3(4.6f, 4.4f, 2.6f), v3(0.f, -0.25f * heavy, -1.5f * heavy + 0.30f * lean - 0.25f * old));
    pull(v3(6.6f, -4.4f, 2.2f), v3(2.2f, 3.4f, 3.2f), v3(-0.24f * lean - 0.22f * old + 0.12f * young, 0.f, 0.f));
    // ---- jaw and chin
    float chin = f("chin") + (m > 0.f ? 0.18f : 0.06f) * m - 0.85f * young;
    pull(v3(0.f, -9.6f, -10.3f), v3(3.2f, 2.8f, 2.3f), v3(0.f, -0.62f * chin, -0.32f * chin));
    pull(v3(0.f, -9.2f, -11.0f), v3(4.2f, 4.4f, 2.6f), v3(0.f, 0.f, 0.24f * soft));
    pull(v3(1.6f, -9.0f, -10.3f), v3(2.6f, 2.8f, 2.4f), v3((m > 0.f ? 0.26f : 0.20f) * m, 0.f, 0.f));
    // The jaw's corner under the ear: square on a man, drawn in and up on a woman.
    pull(v3(5.3f, -1.2f, -7.6f), v3(2.0f, 3.4f, 2.4f), v3((m > 0.f ? 0.16f : 0.10f) * m, 0.f, (m > 0.f ? -0.26f : -0.34f) * m));
    // The cheekbone's own plane: it stands forward and out under the eye's outer half, and the cheek falls away below it.
    float plane = (1.f - 0.6f * young) * (1.f - 0.55f * heavy) * (1.f - 0.45f * soft);
    float hollow = plane * (0.35f + 0.45f * withinf(f("cheekbones") - f("cheeks"), -1.f, 1.f));
    pull(v3(4.5f, -7.8f, -2.7f), v3(2.5f, 2.8f, 1.9f), v3(0.08f * plane, -0.13f * plane, 0.f));
    pull(v3(5.1f, -6.6f, -5.2f), v3(2.2f, 3.0f, 2.3f), v3(-0.16f * hollow, 0.16f * hollow, 0.f));
    // Beside the chin the jaw's front turns back, on a man more.
    pull(v3(2.7f, -8.3f, -9.0f), v3(1.5f, 2.0f, 1.6f), v3(0.f, (0.10f + 0.08f * mostf(m, 0.f)) * plane, 0.f));
    // The hollow between cheekbone and jaw, filled on a woman.
    pull(v3(4.5f, -6.6f, -5.4f), v3(2.2f, 2.8f, 2.4f), v3(-0.07f * mostf(m, 0.f), 0.10f * mostf(m, 0.f), 0.f));
    // Her cheek is one pad from under the eye to beside the mouth, its outline one curve down to the chin.
    pull(v3(3.7f, -8.0f, -3.7f), v3(3.0f, 3.2f, 3.0f), v3(0.10f * soft, -0.40f * soft, 0.f));
    // From the lid down to it runs one even slope.
    pull(v3(2.5f, -8.6f, -2.35f), v3(1.9f, 2.2f, 1.1f), v3(0.f, -0.12f * soft, 0.f));
    pull(v3(2.7f, -8.4f, -1.25f), v3(1.7f, 2.0f, 0.7f), v3(0.f, 0.03f * soft, 0.f));
    pull(v3(4.8f, -6.2f, -5.2f), v3(3.4f, 4.6f, 4.8f), v3(0.26f * soft, -0.40f * soft, 0.f));
    // Beside the chin the jaw's body is as full.
    pull(v3(3.4f, -7.6f, -9.4f), v3(2.4f, 2.2f, 1.9f), v3(0.30f * soft, -0.04f * soft, 0.f)); pull(v3(2.6f, -4.6f, -11.9f), v3(1.8f, 2.6f, 1.1f), v3(-0.26f * soft, 0.f, 0.10f * soft));
    pull(v3(5.4f, -3.6f, -6.0f), v3(2.8f, 5.0f, 4.8f), v3(0.36f * soft, -0.05f * soft, 0.f));
    pull(v3(4.4f, -4.6f, -8.6f), v3(2.6f, 4.2f, 2.6f), v3(0.24f * soft, -0.10f * soft, 0.f));
    // Its corner low and square, or high with one slope from the ear to the chin.
    float square = f("jaw_angle");
    pull(v3(5.3f, -1.0f, -7.8f), v3(2.6f, 4.4f, 3.4f), v3(0.24f * square, 0.22f * square, -0.62f * square));
    pull(v3(4.2f, -4.6f, -9.4f), v3(2.4f, 3.4f, 2.0f), v3(0.10f * square, 0.f, -0.20f * square));
    pull(v3(2.0f, -8.7f, -10.5f), v3(2.7f, 3.0f, 2.3f), v3(0.46f * f("chin_wide"), -0.12f * f("chin_wide"), 0.f));
    pull(v3(0.f, -8.8f, -11.2f), v3(5.2f, 5.4f, 3.4f), v3(0.f, 0.f, -0.55f * f("chin_long")));
    // ---- temples, and how far over the eye the brow lies
    pull(v3(6.0f, -5.2f, 3.6f), v3(3.0f, 4.6f, 4.6f), v3(0.44f * f("temples"), -0.12f * f("temples"), 0.f));
    pull(v3(3.2f, -9.0f, 2.3f), v3(4.6f, 3.2f, 2.0f), v3(0.f, 0.f, 0.36f * f("brow_high")));
    // Behind the jaw it runs into the neck without an edge.
    pull(v3(5.4f, 2.4f, -6.8f), v3(1.9f, 2.8f, 3.4f), v3(-0.26f * soft, 0.f, 0.f));
    // ---- the profile: one that comes forward in the middle, or one whose brow and chin do
    float round = f("profile");
    pull(v3(0.f, -9.8f, -4.6f), v3(7.0f, 6.0f, 5.6f), v3(0.f, -0.42f * round, 0.f));
    pull(v3(0.f, -8.6f, -11.0f), v3(5.6f, 6.0f, 3.6f), v3(0.f, 0.62f * round, 0.f));
    pull(v3(0.f, -9.0f, 5.6f), v3(7.5f, 5.0f, 5.0f), v3(0.f, 0.30f * round, 0.f));
    // ---- mouth
    float out = f("mouth_out") + 0.12f * young;
    pull(v3(0.f, -9.8f, -7.1f), v3(4.4f, 3.8f, 2.8f), v3(0.f, 0.f, -0.22f * f("philtrum")));
    float curve = f("mouth_curve") + 0.25f * soft + 0.15f;
    pull(v3(2.8f, -9.0f, -7.1f), v3(1.5f, 2.2f, 1.5f), v3(0.f, 0.04f * curve, 0.20f * curve));
    // At rest the lips lie behind the line from the nose to the chin.
    pull(v3(0.f, -9.8f, -7.1f), v3(4.8f, 3.8f, 3.2f), v3(0.f, 0.17f, 0.f));
    // The teeth's whole arch goes, wide and to the chin, and the lips a little more: no ball under the nose.
    pull(v3(0.f, -9.4f, -7.6f), v3(5.4f, 4.6f, 4.2f), v3(0.f, -0.42f * out, 0.f));
    pull(v3(0.f, -9.8f, -7.1f), v3(3.4f, 2.4f, 1.5f), v3(0.f, -0.14f * out, 0.f));
    // ---- ageing: bags under the eyes, the brow sunk, the corners of the mouth drawn down
    pull(v3(3.3f, -8.4f, -1.2f), v3(1.8f, 1.4f, 0.9f), v3(0.f, -0.28f * old, -0.12f * old));
    // The cheek hangs over the line from the nose to the mouth, and the jaw's edge sags beside the chin.
    pull(v3(3.4f, -8.6f, -5.2f), v3(1.5f, 1.8f, 2.2f), v3(0.06f * old, -0.26f * old, -0.10f * old));
    pull(v3(2.2f, -9.2f, -5.0f), v3(0.8f, 1.4f, 1.9f), v3(0.f, 0.16f * old, 0.f));
    pull(v3(4.0f, -7.4f, -9.6f), v3(1.9f, 2.4f, 1.7f), v3(0.17f * old, -0.25f * old, -0.42f * old));
    // The pad of the cheek has slid down off its bone, and the temple and the skin under the eye have sunk in.
    pull(v3(3.9f, -8.1f, -2.3f), v3(2.2f, 2.4f, 1.5f), v3(0.f, 0.20f * old, -0.10f * old));
    pull(v3(6.0f, -5.4f, 2.6f), v3(2.4f, 3.6f, 3.4f), v3(-0.20f * old, 0.06f * old, 0.f));
    // The lip under the nose has grown long, and the outer end of the brow come down on the lid.
    pull(v3(0.f, -9.8f, -6.9f), v3(3.6f, 3.4f, 2.4f), v3(0.f, 0.06f * old, -0.14f * old));
    pull(v3(4.7f, -8.f, 1.5f), v3(2.0f, 2.2f, 1.3f), v3(0.f, 0.f, -0.20f * old));
    pull(v3(3.6f, -9.f, 1.6f), v3(2.8f, 2.f, 1.4f), v3(0.f, 0.f, -0.16f * old));
    pull(v3(2.7f, -8.7f, -7.2f), v3(1.6f, 2.f, 1.4f), v3(0.f, 0.05f * old, -0.16f * old));

    float far_down = 0.12f * f("jaw_long") + 0.006f * m - 0.13f * young + 0.03f * lean;
    float wide = 0.13f * f("jaw_wide") + (m > 0.f ? 0.024f : 0.030f) * m - 0.09f * young + 0.05f * heavy - 0.02f * lean;
    float skull = 0.08f * f("skull") + 0.05f * young;
    float broad = 0.075f * f("face_wide") - 0.012f * lean + 0.035f * heavy;
    float eyes = f("eye_size"), size = 1.f + (eyes > 0.f ? 0.34f * eyes : 0.26f * eyes) + 0.17f * young - (m > 0.f ? 0.025f : 0.08f) * m;
    float sunk = 0.35f * f("eye_deep") + 0.07f * m - 0.10f * young + 0.10f * old;
    float aside = 0.40f * f("eye_wide") + 0.75f * mostf(size - 1.f, -0.2f);
    float tilt = 0.15f * f("eye_tilt") - (m > 0.f ? 0.012f : 0.035f) * m - 0.05f * old;
    float open = 0.11f + 0.38f * f("eye_open") - 0.16f * old - 0.05f * m;
    float droop = f("lids") + 0.75f * old + 0.18f * m;
    float single = f("eye_fold");
    float mouth_wide = 0.24f * f("mouth_wide") + 0.012f * mostf(m, 0.f) - 0.03f * leastf(m, 0.f) - 0.13f * young;
    float lips = f("lips") - (m > 0.f ? 0.34f : 0.03f) * m - 0.42f * old + 0.10f * young;
    // Full lips are full, not a beak.
    lips = (lips > 0.f ? lips / (1.f + 0.38f * lips) : lips);
    float ears = 1.04f + (f("ears") > 0.f ? 0.36f : 0.20f) * f("ears") + 0.08f * old + 0.05f * young;
    float ear_out = f("ears_out"), point = mostf(f("ears_point"), 0.f), lip_upper = f("lip_upper");
    shape.soft = soft, shape.skull = skull, shape.broad = broad, shape.far_down = far_down, shape.after = after, shape.wide = wide, shape.nl = nl, shape.nw = nw;
    shape.skull_long = f("skull_long"), shape.crown = f("crown"), shape.nose_ridge = f("nose_ridge"), shape.nose_ball = f("nose_ball");
#undef f
#undef pull
    V3 off = moved(&shape, BUST_EYE);
    off.c[0] = mostf(off.c[0], -0.2f) + aside;
    off.c[1] += sunk;
    BustEye eye = {add(BUST_EYE, off), size, tilt, open};
    V3s on = {0};
    SIZED(mem, on, b->on.n);
    for (size_t i = 0; i < on.n; i++) {
        V3 q = AT(b->on, i);
        BustOf of = AT(b->of, i);
        uint8_t r = of.r, k = of.k;
        V3 p = add(q, mul(moved(&shape, q), of.is == OF_NECK ? 1.f - easef(of.down / 0.5f) : 1.f));
        // ---- the eye goes as one: its own size, tilt and place, easing off round it
        V3 e = sub(q, BUST_EYE);
        float far = sqrtf(e.c[0] * e.c[0] + e.c[2] * e.c[2]);
        float near = (q.c[1] < -4.f ? 1.f - easef((far - 1.75f) / 2.1f) : 0.f);
        if (near == 0.f && q.c[1] < -2.f && far < 4.8f) {
            float w = (1.f - easef((far - 1.6f) / 3.2f)) * easef((-q.c[1] - 2.f) / 3.f) * (size - 1.f);
            p.c[0] += e.c[0] * w * easef(q.c[0] / 1.5f);
            p.c[2] += e.c[2] * w;
        }
        if (near > 0.f) {
            V3 t = mul(e, size);
            if (of.is == OF_LID) {
                float w = PICK(r, 1.f, 1.f, 1.f, 0.95f, 0.75f, 0.4f, 0.1f, 0.f);
                float line = 0.05f * e.c[0] - 0.02f;
                // The upper lid does most of it; the lower one has the cheek under it.
                t.c[2] += (e.c[2] - line) * open * w * size * (e.c[2] > line ? 1.15f : 0.5f);
                float top = fabsf((float)k - 4.f) / 4.f;
                if (k < 9 && k > 0) {
                    // At rest the upper lid lies over the top of the iris.
                    t.c[2] -= 0.13f * size * w * (1.f - top * top);
                    // A heavy lid: its fold comes down over it, and the lid with it a little.
                    float s = (1.f - top * top * 0.6f) * droop;
                    float dy = PICK(r, 0.f, 0.f, 0.f, 0.f, -0.03f, -0.07f, -0.03f, 0.f), dz = PICK(r, 0.f, -0.05f, -0.05f, -0.06f, -0.10f, -0.17f, -0.08f, 0.f);
                    t.c[1] += dy * s; t.c[2] += dz * s;
                    // Her brow rounds off into the socket with no ledge over the lid.
                    t.c[1] += PICK(r, 0.f, 0.f, 0.f, -0.02f, -0.06f, -0.10f, 0.06f, 0.02f) * soft * (1.f - 0.5f * top * top);
                    t.c[2] += PICK(r, 0.f, 0.f, 0.f, 0.f, 0.02f, 0.06f, 0.12f, 0.f) * soft;
                }
                if (single > 0.f && (k < 7 || k == 15)) {
                    // No crease: the fold is full and lies over the lid, down past the inner corner.
                    float inner = easef((3.5f - (float)k) / 3.5f) * (float)(k < 7) + 0.4f * (float)(k == 15);
                    float dy = PICK(r, 0.f, 0.f, -0.01f, -0.10f, -0.24f, -0.14f, -0.03f, 0.f), dz = PICK(r, 0.f, 0.f, -0.02f, 0.02f, -0.15f, -0.20f, -0.05f, 0.f);
                    t.c[1] += dy * single; t.c[2] += (dz - 0.16f * inner * (float)(r >= 3 && r < 6)) * single;
                    if (r >= 3 && r < 6) { t.c[0] += 0.10f * inner * single; }
                }
            }
            t.c[2] += e.c[0] * tilt;
            // In depth only the lids go with it: the brow and the cheek stand where their own bone does.
            float tall = e.c[2] * (e.c[2] > 0.f ? 1.35f : 1.1f);
            float deep = leastf(near, 1.f - easef((sqrtf(e.c[0] * e.c[0] + tall * tall) - 1.6f) / 1.4f));
            // Its size eases off far more slowly than its place, and never reaches the bridge of the nose.
            V3 grown = mul(e, size - 1.f);
            V3 to = sub(add(eye.at, t), grown);
            float wide = (of.is == OF_LID && of.r <= 5 ? 1.f : 1.f - easef((far - 1.6f) / 3.2f));
            p = v3(
                p.c[0] + (to.c[0] - p.c[0]) * near + grown.c[0] * wide * easef(q.c[0] / 1.5f),
                p.c[1] + (to.c[1] - p.c[1]) * deep + grown.c[1] * leastf(wide, deep),
                p.c[2] + (to.c[2] - p.c[2]) * near + grown.c[2] * wide
            );
            // What lies on the ball stays on it.
            if (of.is == OF_LID && of.r <= 3) {
                V3 d = sub(p, eye.at);
                float was = len(e);
                if (was < 1.5f) { p = add(eye.at, mul(unit(d), was * size)); }
                // What turns in behind the lid goes into the ball at once, or it would show in the corners.
                if (of.r == 0) { p = add(eye.at, mul(sub(p, eye.at), 0.86f)); }
            }
        }
        // ---- the mouth: wider as one, its lips fuller out of the line between them
        float reach = of.is == OF_LIP || of.is == OF_BAG ? 1.f : 1.f - easef((len(sub(q, v3(2.2f, -9.f, -7.2f))) - 1.f) / 3.6f);
        if (reach > 0.f && q.c[1] < -3.f) {
            float by = q.c[0] * mouth_wide * reach * (1.f - 0.45f * easef((q.c[0] - 2.9f) / 2.2f));
            p.c[0] += by;
            // Its corners go round the arch of the teeth, not out into the cheek.
            p.c[1] += 0.5f * by * easef((q.c[0] - 0.8f) / 1.8f);
            if (of.is == OF_LIP) {
                bool upper = k < 5;
                float t = 1.f - (fabsf((float)k - 5.f) / 5.f);
                float round = mostf(1.f - t * t, 0.f);
                float line = -7.17f;
                float grow = PICK(r, 0.f, 0.f, 0.35f, 0.55f, 0.48f, 0.12f) * lips;
                // A woman's lower lip is the fuller.
                float her = PICK(r, 0.f, 0.f, 0.6f, 1.f, 0.9f, 0.3f) * soft * (upper ? -0.02f : 0.05f);
                p.c[2] += (q.c[2] - line) * (grow * (upper ? 0.85f : 1.f) + her + PICK(r, 0.f, 0.f, 0.5f, 1.f, 0.85f, 0.2f) * lip_upper * (upper ? 0.24f : -0.16f)) * sqrtf(round);
                p.c[1] -= PICK(r, 0.04f, 0.09f, 0.24f, 0.16f, 0.08f, 0.03f) * lips * round;
                // Thin ones lie back in the face, with no shelf at their edge.
                p.c[1] += PICK(r, 0.f, 0.02f, 0.10f, 0.10f, 0.02f, 0.f) * mostf(-lips, 0.f) * round;
                // And hers lie back in the line from nose to chin: full, not pushed out.
                p.c[1] += PICK(r, 0.08f, 0.10f, 0.15f, 0.12f, 0.05f, 0.f) * soft * sqrtf(round);
            }
        }
        // ---- the ear about its root
        if (of.is == OF_EAR) {
            // It grows back from its front edge, which stays on the cheek.
            V3 root = v3(6.95f, -1.05f, -1.2f);
            V3 d = sub(q, root);
            float w = PICK(r, 0.25f, 0.7f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f);
            V3 t = mul(d, 1.f + (ears - 1.f) * w);
            // Out from the skull about the line of its root.
            float a = (0.24f * ear_out - 0.09f) * w;
            float s = sinf(a), c = cosf(a);
            float from = mostf(t.c[1] + 0.15f, 0.f);
            t = v3(t.c[0] + from * s, t.c[1] + from * (c - 1.f) - mostf(t.c[0], 0.f) * s * 0.3f, t.c[2]);
            // Drawn out to a point, back and up.
            float u = mostf((t.c[2] - 0.8f) / 2.6f, 0.f) * w;
            float mid = d.c[1] - 1.35f;
            t.c[2] += 3.6f * point * (u * u) * mostf(1.f - 0.12f * mid * mid, 0.3f);
            t.c[1] += (1.9f * (u * u) - 0.45f * mid * leastf(u, 1.6f)) * point;
            t.c[0] += 0.5f * u * point;
            p = add(add(root, moved(&shape, root)), t);
        }
        if (q.c[0] == 0.f) { p.c[0] = 0.f; }
        AT(on, i) = p;
    }
    // The rim of the ear's root lies in the head's own skin.
    for (size_t i = 0; i < on.n; i++) {
        V3 q = AT(b->on, i);
        const BustOf *of = &AT(b->of, i);
        if (of->is == OF_EAR && of->r <= 1) AT(on, i) = lerp(AT(on, i), add(q, moved(&shape, q)), of->r ? 0.45f : 0.8f);
    }
    return (BustHead){on, eye};
}

static float over_ball(V3 v) { return atan2f(v.c[2], -v.c[1]); }
static V3 rim(const BustBase *b, const BustHead *h, uint32_t k) { char name[16]; snprintf(name, sizeof name, "Eb%u", k); return sub(AT(h->on, bust_point(b, name)), h->eye.at); }
static float brief(const V2 *all, float x) {
    size_t k = 0;
    while (k < 9 && !(all[k].c[0] > x)) k++;
    k = k > 1 ? k : 1;
    V2 a = all[k - 1], b = all[k];
    return a.c[1] + (b.c[1] - a.c[1]) * withinf((x - a.c[0]) / (b.c[0] - a.c[0]), 0.f, 1.f);
}
typedef enum { BLINK, SQUINT, JAW_OPEN, SMILE, FROWN, PUCKER, BROW_UP, BROW_DOWN, SNEER, FEELS } Feel;
static V3 pulled(V3 q, const Pull *all, size_t n) { V3 s = v3(0.f, 0.f, 0.f); for (size_t i = 0; i < n; i++) s = add(s, bust_pull(q, all[i].at, all[i].r, all[i].by)); return s; }
#define SUM(...) pulled(q, (const Pull[]){__VA_ARGS__}, sizeof((const Pull[]){__VA_ARGS__}) / sizeof(Pull))
#define P(ax, ay, az, rx, ry, rz, bx, by, bz) {{{ax, ay, az}}, {{rx, ry, rz}}, {{bx, by, bz}}}
V3s bust_feel(Mem *m, const BustBase *b, const BustHead *h, const char *name) {
    static const char *const NAMES[FEELS] = {"blink", "squint", "jaw_open", "smile", "frown", "pucker", "brow_up", "brow_down", "sneer"};
    int feel = 0;
    while (feel < FEELS && strcmp(NAMES[feel], name)) feel++;
    // How little skin there is from the jaw's edge to the neck to give when it goes down, by how far out from the
    // middle: 0 on a person, 1 where a heavy jaw lies on the neck.
    V2 all[10] = {0};
    if (feel == JAW_OPEN) for (uint32_t n = 0; n < 10; n++) {
        char at[8];
        snprintf(at, sizeof at, "Jd%u", n);
        size_t d = bust_point(b, at);
        at[1] = 'g';
        size_t g = bust_point(b, at);
        all[n] = (V2){{AT(b->on, d).c[0], 1.f - easef((len(sub(AT(h->on, d), AT(h->on, g))) / len(sub(AT(b->on, d), AT(b->on, g))) - 0.15f) / 0.6f)}};
    }
    V3s out = {0};
    SIZED(m, out, b->on.n);
    for (size_t i = 0; i < out.n; i++) {
        V3 q = AT(b->on, i), p = AT(h->on, i), d = v3(0.f, 0.f, 0.f);
        BustOf of = AT(b->of, i);
        uint8_t r = of.r, k = of.k;
        // Which lip a point is of: -1 the upper, 1 the lower, less of it near the corner and away from the mouth.
        float lip = 0.f, t = ((float)k - 5.f) / 5.f;
        if (of.is == OF_LIP) lip = copysignf(1.f, t) * sqrtf(fabsf(t)) * PICK(r, 1.f, 1.f, 1.f, 1.f, 0.9f, 0.7f);
        if (of.is == OF_BAG) lip = copysignf(1.f, t) * sqrtf(fabsf(t));
        bool mouth = of.is == OF_LIP || of.is == OF_BAG;
        switch (feel) {
            case BLINK: case SQUINT: {
                if (of.is != OF_LID) { if (feel == SQUINT) d = SUM(P(3.6f, -8.2f, -2.0f, 2.6f, 3.f, 1.8f, 0.f, -0.10f, 0.24f), P(3.4f, -9.f, 2.f, 2.8f, 2.4f, 1.4f, 0.f, 0.f, -0.14f)); break; }
                // Turned about the ball's middle, so that a lid slides over the ball and not through it.
                if (k == 0 || k == 8) break;
                uint32_t up = k < 8 ? k : 16u - k, low = k < 8 ? 16u - k : k;
                float gap = over_ball(rim(b, h, up)) - over_ball(rim(b, h, low)), upper = feel == BLINK ? 0.90f : 0.30f, lower = feel == BLINK ? 0.09f : 0.26f;
                float by = k < 8 ? -gap * upper * PICK(r, 1.f, 1.f, 1.f, 0.90f, 0.50f, 0.10f, 0.f, 0.f) : gap * lower * PICK(r, 1.f, 1.f, 1.f, 0.9f, 0.6f, 0.35f, 0.12f, 0.f);
                V3 v = sub(p, h->eye.at);
                float s = sinf(by), c = cosf(by);
                d = sub(v3(v.c[0], v.c[1] * c + v.c[2] * s, v.c[2] * c - v.c[1] * s), v);
                // The fold opens out over the closed lid.
                if (feel == BLINK && k < 8 && r == 4) d.c[1] -= 0.05f * gap;
                if (feel == SQUINT && k > 8 && r > 3) d = add(d, v3(0.f, -0.07f, 0.05f));
                break;
            }
            case JAW_OPEN: {
                // Down with the jaw: all of what is under the mouth and before the ear, less toward the cheek.
                V3 hinge = BUST_HINGE;
                float on = withinf((q.c[1] - hinge.c[1]) / (-8.4f - hinge.c[1]), 0.f, 1.f), line = -2.6f + (-7.17f + 2.6f) * on;
                // A cheek gives over all its height, the lips' own skin close to them.
                float soft = 4.6f - 2.3f * on + 2.2f * easef((q.c[0] - 2.4f) / 1.8f), w = easef((line - q.c[2] + soft * 0.5f) / soft);
                if (of.is == OF_LIP) { float own = 0.5f + 0.5f * lip; w = own + (w - own) * PICK(r, 0.f, 0.f, 0.f, 0.05f, 0.2f, 0.45f); }
                else if (of.is == OF_BAG) w = 0.5f + 0.5f * lip * PICK(r, 1.f, 1.f, 0.9f, 0.7f);
                else if (of.is == OF_NECK) w *= 1.f - easef(of.down / 0.92f);
                else if (of.is == OF_EAR) w = 0.f;
                w *= 1.f - easef((q.c[1] - hinge.c[1] + 1.6f) / 3.2f);
                // The floor of the mouth gives from the chin back to the throat, not all in the crease there: a short neck has that in a
                // finger's breadth.
                w *= 1.f - 0.45f * easef((q.c[1] + 7.8f) / 3.2f) * easef((-10.4f - q.c[2]) / 2.f);
                w *= 1.f - 0.65f * brief(all, fabsf(q.c[0])) * easef((q.c[1] + 9.f) / 3.f) * easef((-8.f - q.c[2]) / 2.f);
                V3 v = sub(p, add(hinge, sub(h->eye.at, BUST_EYE)));
                float s = sinf(BUST_JAW * w), c = cosf(BUST_JAW * w);
                d = sub(v3(v.c[0], v.c[1] * c - v.c[2] * s, v.c[2] * c + v.c[1] * s), v);
                // The corners are drawn in and the cheeks with them.
                d = add(d, bust_pull(q, v3(2.6f, -8.5f, -7.2f), v3(2.4f, 2.6f, 2.6f), v3(-0.28f, 0.10f, 0.f)));
                break;
            }
            case SMILE:
                d = mul(SUM(P(2.6f, -8.6f, -7.15f, 2.5f, 2.8f, 2.2f, 0.78f, 0.55f, 0.66f), P(0.8f, -9.8f, -7.1f, 2.2f, 2.4f, 1.8f, 0.10f, 0.22f, 0.06f),
                    // The cheek is pushed up and out over the line from the nose to the mouth, which deepens.
                    P(4.0f, -8.0f, -4.0f, 2.6f, 2.8f, 2.4f, 0.18f, -0.50f, 0.62f), P(2.65f, -8.9f, -5.2f, 1.0f, 1.6f, 2.0f, 0.10f, 0.42f, 0.12f),
                    P(1.9f, -9.3f, -4.0f, 1.1f, 1.4f, 1.1f, 0.17f, 0.f, 0.07f), P(3.4f, -8.3f, -1.1f, 2.2f, 1.8f, 1.0f, 0.f, -0.10f, 0.22f)), of.is == OF_BAG ? 0.8f : 1.f);
                break;
            case FROWN:
                d = SUM(P(2.6f, -8.6f, -7.15f, 2.2f, 2.6f, 1.9f, 0.06f, 0.14f, -0.62f), P(0.9f, -9.5f, -8.6f, 2.4f, 2.2f, 1.5f, 0.f, -0.16f, 0.20f), P(3.2f, -8.2f, -8.7f, 1.2f, 1.8f, 1.4f, 0.08f, -0.14f, -0.10f));
                break;
            case PUCKER: {
                V3 v = SUM(P(2.6f, -8.6f, -7.15f, 2.6f, 2.8f, 2.4f, -1.05f, -0.62f, 0.f), P(0.6f, -10.f, -7.1f, 2.6f, 2.6f, 2.2f, -0.10f, -0.55f, 0.f));
                // The red rolls out.
                if (of.is == OF_LIP && r >= 1 && r <= 3) { float x = 1.f - fabsf((float)k - 5.f) / 5.f; v.c[2] -= 0.14f * copysignf(1.f, lip) * (1.f - x * x) * PICK(r, 0.f, 0.f, 0.5f, 1.f); }
                d = mul(v, of.is == OF_BAG ? 0.7f : 1.f);
                break;
            }
            case BROW_UP: d = SUM(P(2.6f, -9.2f, 2.2f, 3.2f, 2.8f, 2.4f, 0.f, 0.04f, 0.60f), P(4.8f, -7.8f, 1.8f, 2.4f, 2.6f, 2.0f, 0.f, 0.03f, 0.40f), P(2.5f, -9.f, 4.8f, 4.6f, 3.f, 2.6f, 0.f, 0.f, 0.20f)); break;
            case BROW_DOWN: d = SUM(P(1.6f, -9.6f, 1.9f, 2.4f, 2.4f, 1.9f, -0.34f, -0.20f, -0.62f), P(3.4f, -9.f, 1.9f, 2.6f, 2.4f, 1.6f, -0.12f, -0.08f, -0.36f), P(0.75f, -9.6f, 2.2f, 0.8f, 1.6f, 1.4f, -0.06f, -0.18f, -0.05f)); break;
            case SNEER:
                d = mul(SUM(P(1.8f, -9.4f, -4.1f, 1.7f, 1.8f, 1.8f, 0.14f, 0.06f, 0.52f), P(1.5f, -9.7f, -6.6f, 1.9f, 2.f, 1.5f, 0.04f, -0.02f, 0.50f),
                    P(2.6f, -8.9f, -5.0f, 1.1f, 1.8f, 1.8f, 0.06f, 0.30f, 0.16f), P(0.9f, -9.7f, -0.2f, 1.1f, 1.6f, 1.6f, 0.f, -0.08f, 0.16f)), mouth ? 0.5f - 0.5f * lip : 1.f);
                break;
            default: break;
        }
        AT(out, i) = d;
    }
    return out;
}
