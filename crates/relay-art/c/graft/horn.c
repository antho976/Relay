// src/rig/graft/horn.rs in C: what grows out of a skin and is hard: a horn, a spike, a claw, a tusk; one, or a row of them from one place to
// another, or one on each finger or toe. The skin rises to meet it.
#include "graft/work.h"
#include "hide/work.h"

// What a crust grows has its own kind: `spur`, wide at its root.
const GraftKind graft_KINDS[GRAFT_KINDS] = {{"horn", 0.24, 0.050, 75., 25.}, {"spike", 0.07, 0.022, 14., 20.}, {"claw", 0.032, 0.0105, 62., 0.}, {"tusk", 0.13, 0.030, 55., 40.},
    {"thorn", 0.028, 0.014, 35., 15.}};
const GraftKind *graft_kind(Text name) {
    for (size_t i = 0; i < GRAFT_KINDS; i++) if (hide_says(name, graft_KINDS[i].name)) return &graft_KINDS[i];
    return NULL;
}

/// Where on a head horns grow, by a word: centimetres of the head over its eyes, degrees from the front, and how far up they look.
typedef struct { const char *name; float high, round, up; } OnHead;
static const OnHead HEAD[3] = {{"brow", 4.6f, 30.f, 0.35f}, {"temples", 4.4f, 66.f, 0.25f}, {"crown", 6.0f, 64.f, 0.95f}};
static const OnHead *on_head(Text at) {
    for (size_t i = 0; i < 3; i++) if (hide_says(at, HEAD[i].name)) return &HEAD[i];
    return NULL;
}
bool horn_on_head(Text at) { return on_head(at); }

static bool bone_at(const Figure *f, Pose g, const char *name, V3 *out) {
    size_t j = rig_joint(f, name);
    if (j == NO_BONE) return false;
    *out = AT(g, j).t;
    return true;
}
/// The ends of the left side's fingers or toes.
static bool tips(Mem *m, bool hands, const Figure *f, Pose g, const Bvh *tree, OnSkins *out, const char **why) {
    static const char *const FINGERS[5] = {"thumb", "index", "middle", "ring", "pinky"};
    V3 a, b;
    Hit h;
    size_t had = out->n;
    if (hands) {
        for (size_t i = 0; i < 5; i++) {
            if (!bone_at(f, g, rig_words(m, "%s_02_l", FINGERS[i]), &a) || !bone_at(f, g, rig_words(m, "%s_03_l", FINGERS[i]), &b)) continue;
            V3 way = unit(sub(b, a));
            if (bvh_ray(tree, b, way, 0.2f, &h)) PUSH(m, *out, (OnSkin){add(b, mul(way, h.t)), way});
        }
    } else if (bone_at(f, g, "foot_l", &a) && bone_at(f, g, "ball_l", &b)) {
        // Five across the front of the foot, each at the farthest skin there.
        V3 ahead = unit(v3(b.c[0] - a.c[0], b.c[1] - a.c[1], 0.f)), side = unit(cross(ahead, v3(0.f, 0.f, 1.f)));
        V3 mid = v3(b.c[0], b.c[1], b.c[2] * 0.75f);
        float l = bvh_ray(tree, mid, mul(side, -1.f), 0.3f, &h) ? h.t : 0.03f;
        float r = bvh_ray(tree, mid, mul(side, 1.f), 0.3f, &h) ? h.t : 0.03f;
        for (int k = 0; k < 5; k++) {
            float x = -l + (l + r) * ((float)k + 0.5f) / 5.f;
            V3 from = add(add(mid, mul(side, x * 0.92f)), mul(ahead, 0.4f));
            if (bvh_ray(tree, from, mul(ahead, -1.f), 0.6f, &h)) PUSH(m, *out, (OnSkin){add(from, mul(ahead, -h.t)), ahead});
        }
    }
    if (out->n > had) return true;
    *why = rig_words(m, "at=\"%s\" needs the bones a human() body has there; say each place, \"index_03_l:.9@0\"", hands ? "hands" : "feet");
    return false;
}

bool horn_rows(Mem *m, const RGraftHorn *h, Text at, const Figure *f, Pose g, const PlaceAsk *bones, const Bvh *tree, const HideFace *face, OnSkins *out, const char **why) {
    if (hide_says(at, "hands") || hide_says(at, "feet")) return tips(m, hide_says(at, "hands"), f, g, tree, out, why);
    const char *place = hide_plain(m, at);
    const OnHead *w = on_head(at);
    Hit hit;
    if (w) {
        if (!face) { *why = rig_words(m, "at=%s: this body has no head to have that on", rig_quoted(m, place)); return false; }
        V3 from = v3(0.f, face->eye.c[1] + 0.62f * (face->ear.c[1] - face->eye.c[1]), face->eye.c[2] + w->high * face->cm);
        float a = to_radians(w->round);
        V3 way = unit(v3(sinf(a), -cosf(a), w->up));
        if (!bvh_ray(tree, from, way, 30.f * face->cm, &hit)) { *why = rig_words(m, "at=%s: there is no skin there", rig_quoted(m, place)); return false; }
        PUSH(m, *out, (OnSkin){add(from, mul(way, hit.t)), way});
        return true;
    }
    OnSkin first, last;
    if (!mount_point(m, bones, tree, place, NULL, &first, why)) return false;
    if (!h->to.is) { PUSH(m, *out, first); return true; }
    if (!mount_point(m, bones, tree, hide_plain(m, h->to.v), NULL, &last, why)) return false;
    uint32_t n = h->many > 2 ? h->many : 2;
    // Over the skin between them: what is nearest to the straight line, seen from outside.
    for (uint32_t k = 0; k < n; k++) {
        float t = (float)k / (float)(n - 1), high = len(sub(last.at, first.at));
        V3 way = unit(lerp(first.out, last.out, t)), here = lerp(first.at, last.at, t), from = add(here, mul(way, 0.5f * high));
        if (k == 0) here = first.at;
        else if (k == n - 1) here = last.at;
        else if (bvh_ray(tree, from, mul(way, -1.f), high * 1.5f, &hit)) here = add(from, mul(way, -hit.t));
        PUSH(m, *out, (OnSkin){here, way});
    }
    return true;
}

typedef struct { V3 root; float r, cell; } Fine;
static float size_at(void *of, V3 p) {
    const Fine *f = of;
    float d = len(sub(p, f->root));
    return d > f->r * 9.f ? FLT_MAX : f->cell + 0.45f * mostf(d - f->r * 2.2f, 0.f);
}
enum { STEPS = 96 };
typedef struct { V3 at, way; } Along;
static Along along(const Along path[STEPS + 1], float s) {
    float x = s * (float)STEPS;
    size_t i = place((double)x);
    if (i > STEPS - 1) i = STEPS - 1;
    float k = x - (float)i;
    return (Along){lerp(path[i].at, path[i + 1].at, k), unit(lerp(path[i].way, path[i + 1].way, k))};
}
static float fract(float x) { return x - truncf(x); }
typedef enum { HORN, SPIKE, CLAW, TUSK, THORN, SPUR } Kind_;

bool horn_grow(Site *w, const RGraftHorn *h, bool mirrored, RTexts *made, const char **why) {
    (void)why;
    Soup *s = w->s;
    Mem *m = s->m;
    uint32_t seed = w->seed;
    const Text said = h->kind;
    Kind_ kind = hide_says(said, "horn") ? HORN : hide_says(said, "claw") ? CLAW : hide_says(said, "tusk") ? TUSK : hide_says(said, "thorn") ? THORN : hide_says(said, "spur") ? SPUR : SPIKE;
#define C(k) chance(seed, 300 + (k))
    float un = (float)h->uneven;
    float long_ = (float)h->long_ * (1.f - 0.45f * un * C(0)), r = (float)h->thick / 2.f * (1.f - 0.3f * un * C(1));
    Here f = w->frame;
    float turn = to_radians((float)h->turn * (mirrored ? -1.f : 1.f) + 40.f * un * (C(2) - 0.5f));
    V3 over = add(mul(f.y, cosf(turn)), mul(f.x, sinf(turn)));
    float lean = to_radians((float)h->lean + 16.f * un * (C(3) - 0.5f)), ls = sinf(lean), lc = cosf(lean);
    V3 first = add(mul(f.z, lc), mul(over, ls)), toward = sub(mul(over, lc), mul(f.z, ls));
    float bend = to_radians((float)h->bend) * (1.f + 0.3f * un * (C(4) - 0.5f));
    V3 side = unit(cross(first, toward)), root = f.at;
    // ---- the skin rises to it all round, in a rim, and lies in small folds before that
    // (A crust has made the skin as fine as that already.)
    Fine fine = {root, r, r * (w->fine ? 0.16f : 0.55f)};
    if (kind != SPUR) soup_finer(s, (SizeAsk){&fine, size_at});
    // How far off it is still felt, in widths of it: a thick one on a head must not swell the face.
    float reach = mostf(leastf(2.6f, 0.045f * w->size / r), 0.9f);
    for (size_t v = 0; v < s->p.n; v++) {
        Point *p = &s->p.p[v];
        V3 d = sub(p->at, root);
        float far = len(d);
        if (far > r * 3.6f || dot(p->up, f.z) < -0.1f) continue;
        float t = atan2f(dot(d, f.y), dot(d, f.x)) / TAU_F, q = far / r;
        AT(s->touched, v) = 1;
        if (kind == SPUR) {
            // Bone out of bone: the plate itself runs up into it.
            float up = 1.25f * cube(1.f - q / 3.6f) * (1.f + 0.16f * ring_noise(seed, 5, 7.f, t));
            p->at = add(p->at, mul(unit(lerp(p->up, first, 0.6f)), r * up));
            continue;
        }
        float rim = mostf(1.f - sq((q - 1.15f) / 0.75f), 0.f) * 0.34f * (1.f + 0.45f * ring_noise(seed, 5, 6.f, t));
        float foot = 0.30f * (1.f - ease((q - 0.8f) / reach));
        float fold = 0.07f * ring_noise(seed, 6, 11.f, t) * (1.f - ease((q - 1.4f) / (foot * 0.77f))) * ease((q - 0.9f) / 0.5f);
        p->at = add(p->at, mul(p->up, leastf(r, 0.022f * w->size) * (rim + foot + fold)));
    }
    // ---- its own shape along a bent way
    bool claw = kind == CLAW || kind == THORN;
    size_t rings = 6, sides = 8;
    if (w->fine) {
        rings = place((double)(kind == HORN ? withinf(long_ / r * 20.f, 40.f, 420.f) : withinf(long_ / r * 9.f, 30.f, 160.f)));
        sides = kind == HORN ? 48 : 32;
    } else if (kind == HORN || kind == TUSK) {
        rings = place((double)withinf(mostf(bend / 0.22f, long_ / r * 0.7f), 8.f, 34.f));
        sides = 12;
    }
    float whole_ = long_ + r * 0.9f;
    Along path[STEPS + 1];
    V3 at = sub(root, mul(first, r * 0.9f));
    for (size_t k = 0; k <= STEPS; k++) {
        float a = bend * powf((float)k / (float)STEPS, 1.1f);
        V3 d = add(mul(first, cosf(a)), mul(toward, sinf(a)));
        path[k] = (Along){at, d};
        at = add(at, mul(d, whole_ / (float)STEPS));
    }
    Point hold = site_held(w, root);
    hold.up = v3(0.f, 0.f, 0.f);
    float waves = withinf(long_ / (r * 0.62f), 5.f, 34.f);
    PointRows shape = {0};
    for (size_t k = 0; k < rings; k++) {
        float x = powf((float)k / (float)rings, 0.92f), thin;
        Along on_ = along(path, x);
        V3 front = unit(cross(side, on_.way));
        switch (kind) {
        case HORN: thin = powf(mostf(1.f - powf(x, 1.25f), 0.f), 0.85f); break;
        case TUSK: thin = powf(mostf(1.f - sq(x), 0.f), 0.7f); break;
        case SPUR: thin = mostf(1.f - x, 0.f) * (0.50f + 0.95f * expf(-x * 8.f)); break;
        default: thin = mostf(1.f - powf(x, 1.3f), 0.f);
        }
        thin = thin * 0.985f + 0.015f;
        Points row = {0};
        for (size_t j = 0; j < sides; j++) {
            float t = (float)j / (float)sides, sn = sinf(t * TAU_F), cs = cosf(t * TAU_F);
            float r1 = r * thin * (1.f + 0.04f * ring_noise(seed, 9, 3.f, t));
            // Growth rings, close together at the root, worn away toward the tip; flutes along it.
            if (w->fine && kind == HORN) {
                float y = fract(powf(x, 0.85f) * waves + 0.16f * ring_noise(seed, 10, 1.4f, t));
                float own = 0.7f + 0.6f * C(40 + to_u32(powf(x, 0.85f) * waves));
                r1 *= 1.f + 0.10f * own * (powf(sinf(y * PI_F), 0.45f) - 0.75f) * (1.f - ease((x - 0.45f) / 0.4f)) + 0.018f * ring_noise(seed, 11, 19.f, t);
            } else if (w->fine && kind == SPUR) {
                // Ridges that run up it, broken, and lumps.
                r1 *= 1.f + (0.10f * ring_noise(seed, 11, 9.f, t) + 0.05f * ring_noise(seed, 12, 21.f, t) + 0.07f * ring_noise(seed, 13, 3.f, x * 1.7f + t)) * (1.f - 0.7f * x);
            } else if (w->fine) r1 *= 1.f + 0.02f * ring_noise(seed, 11, 15.f, t) * (1.f - x);
            float wide_ = claw ? 0.70f : 1.f, high = !claw ? 0.92f : sn > 0.f ? 0.80f : 1.12f;
            Point p = hold;
            p.at = add(on_.at, add(mul(side, cs * r1 * wide_), mul(front, sn * r1 * high)));
            p.mark[0] = x;
            p.mark[1] = t;
            PUSH(m, row, p);
        }
        PUSH(m, shape, row);
    }
#undef C
    uint32_t mat = slot_of(w->mats, h->mat);
    Point tip = hold;
    tip.at = along(path, 1.f).at;
    tip.mark[0] = 1.f;
    tip.mark[1] = 0.f;
    site_tube(w, shape, mat, w->part, &tip);
    PUSH(m, *made, h->mat);
    return true;
}
