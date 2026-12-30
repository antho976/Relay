// src/rig/parts.rs in C: what of a body can rest on something, each as the skin it is, since that and not a bone is what touches.
#include <float.h>
#include "rig/motion.h"

enum { MOST = 170, TOP = MOST / 4 };         // the most points of one part that are looked at each time

/// `all` thinned to `many` points that lie as far from each other as they can, put at the end of `out`.
static void spread(Mem *m, SkinAts all, size_t many, SkinAts *out) {
    if (all.n <= many) { for (size_t i = 0; i < all.n; i++) PUSH(m, *out, all.p[i]); return; }
    Floats far = {0};
    SIZED(m, far, all.n);
    FILL(far, FLT_MAX);
    for (size_t k = 0, at = 0; k < many; k++) {
        V3 p = all.p[at].at;
        PUSH(m, *out, all.p[at]);
        float best = -1.f;
        at = 0;
        for (size_t i = 0; i < all.n; i++) {
            V3 d = sub(all.p[i].at, p);
            far.p[i] = leastf(far.p[i], dot(d, d));
            if (far.p[i] > best) { best = far.p[i]; at = i; }
        }
    }
}

Flags rig_added(Mem *m, const Figure *f) {
    Flags o = {0};
    SIZED(m, o, f->joints.n);
    FILL(o, 0);
    for (size_t c = 0; c < f->chains.n; c++) for (size_t b = 0; b < f->chains.p[c].bones.n; b++) for (size_t j = 0; j < o.n; j++) if (!strcmp(f->joints.p[j].name, f->chains.p[c].bones.p[b])) o.p[j] = 1;
    return o;
}

bool rest_palm(Mem *m, const Figure *f, Pose rest, size_t hand, V3 *out) {
    static const char *const digit[4] = {"index", "pinky", "ring", "middle"};
    bool left = rig_is_left(AT(f->joints, hand).name);
    Words names = moved_plains(m, f);
    size_t at[4];
    for (int k = 0; k < 4; k++) at[k] = moved_find(names, rig_words(m, "%s_01%s", digit[k], left ? "_l" : "_r"));
    size_t last = at[1] != NO_BONE ? at[1] : at[2] != NO_BONE ? at[2] : at[3];
    if (at[0] == NO_BONE || last == NO_BONE) return false;
    V3 a = AT(rest, at[0]).t, b = AT(rest, last).t, ahead = sub(mul(add(a, b), 0.5f), AT(rest, hand).t), thumb = sub(a, b), n = left ? cross(ahead, thumb) : cross(thumb, ahead);
    if (!(len(n) > 1e-8f)) return false;
    *out = unit(n);
    return true;
}

static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static const char *side_of(const char *n) { size_t k = strlen(n); return k >= 2 && n[k - 2] == '_' && (n[k - 1] == 'l' || n[k - 1] == 'r') ? n + k - 2 : ""; }
static bool moves_with(const char *n) {
    static const char *const word[7] = {"thumb", "index", "middle", "ring", "pinky", "ball", "toe"};
    for (int k = 0; k < 7; k++) if (begins(n, word[k])) return true;
    return strstr(n, "half") || strstr(n, "twist") || strstr(n, "metacarpal");
}
static const struct Slide *slide_of(const Figure *f, size_t j) { for (size_t i = 0; i < f->slides.n; i++) if (f->slides.p[i].joint == j) return &f->slides.p[i]; return NULL; }

/// What part of a body the skin on a bone is; NULL for what is held or worn on a bone of its own.
static const char *region(Mem *m, const Figure *f, Words names, size_t j) {
    // A plate over a knee or an elbow is what that comes to rest on.
    const struct Slide *s = slide_of(f, j);
    if (s) {
        const char *n = AT(names, s->of[1]);
        return begins(n, "calf") ? rig_words(m, "knee%s", n + 4) : begins(n, "lowerarm") ? rig_words(m, "elbow%s", n + 8) : NULL;
    }
    for (size_t i = j; i != NO_BONE; i = AT(f->joints, i).parent) {
        const char *n = AT(names, i);
        size_t up = f->joints.p[i].parent;
        // What is held in a hand hangs on a bone of its own and is no part of it.
        if (j != i && !moves_with(names.p[j])) return NULL;
        const char *is = begins(n, "foot") || (begins(n, "ball") && (up == NO_BONE || !begins(AT(names, up), "foot"))) ? "foot"
            : begins(n, "calf") ? "knee" : begins(n, "thigh") ? "thigh" : begins(n, "hand") ? "hand" : begins(n, "lowerarm") ? "elbow" : begins(n, "upperarm") ? "upperarm"
            : begins(n, "clavicle") || begins(n, "spine") ? "back" : begins(n, "neck") || !strcmp(n, "head") ? "head" : !strcmp(n, "pelvis") ? "seat" : NULL;
        if (is) return rig_words(m, "%s%s", is, side_of(n));
    }
    return NULL;
}
static size_t part_named(RestParts p, const char *name) { for (size_t i = 0; i < p.n; i++) if (!strcmp(p.p[i].name, name)) return i; return NO_BONE; }

/// What is asked of the skin on one bone: which part it is of, or by how far down a thigh or an upper arm it is.
typedef struct { enum { NOWHERE, PLAIN, THIGH, UPPER } is; size_t part, other; size_t line[2], down[2]; bool plate; Ats kids; } Where;
LIST(Where, Wheres);
static float down_line(Pose rest, const size_t l[2], V3 p) { return l[0] == NO_BONE || l[1] == NO_BONE ? 0.f : to_segment(p, AT(rest, l[0]).t, AT(rest, l[1]).t).along; }

RestParts rest_parts(Mem *m, const Figure *f) {
    static const struct { const char *name, *bone; RestKind kind; bool two; float far, thick; } all[7] = {
        {"foot", "foot", REST_FOOT, true, 0.24f, 0.02f}, {"knee", "calf", REST_KNEE, true, 0.1f, 0.05f}, {"hand", "hand", REST_HAND, true, 0.24f, 0.02f}, {"elbow", "lowerarm", REST_ELBOW, true, 0.1f, 0.05f},
        {"seat", "pelvis", REST_SEAT, false, 0.24f, 0.1f}, {"back", "spine_01", REST_BACK, false, 0.24f, 0.1f}, {"head", "head", REST_HEAD, false, 0.2f, 0.1f}};
    Pose rest = rig_stands(m, f);
    float size = motion_scale(f, rest);
    Words names = moved_plains(m, f), regions = {0};
    size_t n = f->joints.n;
    RestParts parts = {0}, out = {0};
    for (size_t j = 0; j < n; j++) PUSH(m, regions, region(m, f, names, j));
    for (int k = 0; k < 7; k++) for (int s = 0; s < (all[k].two ? 2 : 1); s++) {
        const char *side = !all[k].two ? "" : s ? "_r" : "_l";
        RestPart p = {.name = rig_words(m, "%s%s", all[k].name, side), .kind = all[k].kind, .bone = moved_find(names, rig_words(m, "%s%s", all[k].bone, side))};
        if (p.bone == NO_BONE) continue;
        if (p.kind == REST_HAND) p.has_palm = rest_palm(m, f, rest, p.bone, &p.palm);
        PUSH(m, parts, p);
    }
    Flags swings = {0}, hung = rig_added(m, f);
    SIZED(m, swings, f->mesh.at.n);
    FILL(swings, 0);
    const Layer *sw = mesh_layer(&f->mesh, "swing");
    if (sw && sw->data.kind == OF_U32) for (size_t t = 0; t < faces_of(&f->mesh); t++) if (AT(sw->data.u32, t)) for (uint32_t c = f->mesh.from.p[t]; c < f->mesh.from.p[t + 1]; c++) AT(swings, AT(f->mesh.corners, c)) = 1;

    Wheres where = {0};
    SIZED(m, where, n);
    for (size_t j = 0; j < n; j++) {
        Where w = {.part = NO_BONE, .other = NO_BONE, .plate = slide_of(f, j) != NULL};
        const char *r = regions.p[j];
        if (r && !hung.p[j]) {
            const char *side = side_of(r);
            size_t base = strlen(r) - strlen(side);
            bool thigh = base == 5 && begins(r, "thigh"), upper = base == 8 && begins(r, "upperarm");
            w.is = thigh ? THIGH : upper ? UPPER : PLAIN;
            w.part = part_named(parts, thigh ? rig_words(m, "knee%s", side) : upper ? rig_words(m, "elbow%s", side) : r);
            w.other = part_named(parts, thigh ? "seat" : "back");
            w.line[0] = moved_find(names, rig_words(m, "%s%s", thigh ? "thigh" : "upperarm", side));
            w.line[1] = moved_find(names, rig_words(m, "%s%s", thigh ? "calf" : "lowerarm", side));
            for (size_t k = 0; k < n; k++) if (f->joints.p[k].parent == j) PUSH(m, w.kids, k);
            // Along the shin, or along the forearm, of the part a point comes to be of.
            size_t to = w.part;
            bool knee = to != NO_BONE && parts.p[to].kind == REST_KNEE;
            w.down[0] = moved_find(names, rig_words(m, "%s%s", knee ? "calf" : "lowerarm", side));
            w.down[1] = moved_find(names, rig_words(m, "%s%s", knee ? "foot" : "hand", side));
        }
        where.p[j] = w;
    }
    SkinAts spare[16] = {0}, more[16] = {0};
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        const Hang *h = &f->skin.p[v];
        size_t j = h->c[0].bone;
        const Where *w = &AT(where, j);
        // A lantern on a chain is no part of the hand.
        if (w->is == NOWHERE) continue;
        V3 p = f->mesh.at.p[v];
        size_t i = w->part;
        if (w->is == THIGH) { float x = down_line(rest, w->line, p); if (!(x > 0.8f)) { if (!(x < 0.45f)) continue; i = w->other; } }
        else if (w->is == UPPER && !(down_line(rest, w->line, p) > 0.85f)) i = w->other;
        if (i == NO_BONE) continue;
        RestPart *o = &AT(parts, i);
        float near = len(sub(p, AT(rest, j).t));
        for (size_t k = 0; k < w->kids.n; k++) near = leastf(near, to_segment(p, rest.p[j].t, AT(rest, w->kids.p[k]).t).far);
        // All of a plate over a joint is where that rests, its boss first, however far out it stands.
        if (near > size * all[o->kind].far && !w->plate) continue;
        bool low = (o->kind == REST_KNEE || o->kind == REST_ELBOW) && down_line(rest, w->down, p) > 0.6f;
        SkinAt q = {p, *h};
        if (AT(swings, v)) PUSH(m, SPOT(spare, i), q); else if (low) PUSH(m, SPOT(more, i), q); else PUSH(m, o->all, q);
    }
    for (size_t i = 0; i < parts.n; i++) {
        RestPart *p = &parts.p[i];
        if (p->all.n < 12) for (size_t k = 0; k < SPOT(spare, i).n; k++) PUSH(m, p->all, spare[i].p[k]);
        spread(m, p->all, MOST, &p->skin);
        p->can = p->skin.n;
        spread(m, SPOT(more, i), TOP, &p->skin);
    }
    if (!faces_of(&f->mesh)) for (size_t i = 0; i < parts.n; i++) {
        // Bones alone: each stands for a little of the skin that is not there.
        RestPart *p = &parts.p[i];
        float thick = size * all[p->kind].thick;
        for (size_t e = 0; e <= n; e++) {
            size_t j = e ? e - 1 : p->bone;
            if (e && (j == p->bone || !regions.p[j] || strcmp(regions.p[j], p->name))) continue;
            for (int d = 0; d < 6; d++) {
                V3 way = v3(0.f, 0.f, 0.f), at = AT(rest, j).t;
                way.c[d / 2] = d % 2 ? -1.f : 1.f;
                PUSH(m, p->all, (SkinAt){add(at, mul(way, p->kind == REST_FOOT ? withinf(at.c[2], 0.001f, thick * 4.f) : thick)), rig_whole(j)});
            }
        }
        p->skin = p->all;
        p->can = p->skin.n;
    }
    for (size_t i = 0; i < parts.n; i++) if (parts.p[i].all.n >= 6) PUSH(m, out, parts.p[i]);
    return out;
}

V3s rest_at(Mem *m, SkinAts skin, Xfs by) {
    V3s o = {0};
    SIZED(m, o, skin.n);
    for (size_t i = 0; i < skin.n; i++) { Xf x = rig_blend(by, &skin.p[i].on); o.p[i] = xf_point(&x, skin.p[i].at); }
    return o;
}
bool rest_is(const RestPart *p, const char *word) {
    char w[64], own[64];
    size_t n = strlen(word), k = strlen(p->name);
    if (n >= sizeof w - 1 || k >= sizeof own) return false;
    for (size_t i = 0; i <= n; i++) w[i] = (char)(word[i] >= 'A' && word[i] <= 'Z' ? word[i] + 32 : word[i]);
    memcpy(own, p->name, k + 1);
    const char *side = p->name + k;
    for (char s = 'l'; ; s = 'r') { while (k >= 2 && own[k - 2] == '_' && own[k - 1] == s) own[k -= 2] = 0; if (s == 'r') break; }
    side = p->name + k;
    if (!strcmp(w, p->name) || !strcmp(w, own) || (n == k + 1 && begins(w, own) && w[k] == 's')) return true;
    if (!strcmp(own, "foot")) return !strcmp(w, "feet");
    if (!strcmp(own, "knee")) return !strcmp(w, "shin") || !strcmp(w, "shins") || !strcmp(w, "calf") || ((begins(w, "shin") || begins(w, "calf")) && !strcmp(w + 4, side));
    return !strcmp(own, "elbow") && (!strcmp(w, "forearms") || !strcmp(w, "forearm") || (begins(w, "lowerarm") && !strcmp(w + 8, side)));
}
