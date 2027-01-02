// Joints on the limbs that were found, where they bend, where one swells to a head or a foot, and else as often as it is long; both sides alike where the
// body is; then what the recipe said of it, which goes before all that was found; and names that say what each is.
#include <float.h>
#include <stdlib.h>
#include "bones/in.h"

// While they are worked on a row's `joints` are flags, one a point of it, and `names` the words said for each.
enum { AT_MOST = 64, SEEN = 96 };                              // bones a limb; places on it that are tried for a joint
static V3 across(V3 p, float mid) { return v3(2.f * mid - p.c[0], p.c[1], p.c[2]); }
static float long_of(const BonesRow *r) { return r->far.n ? r->far.p[r->far.n - 1] : 0.f; }
static int by_size(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static float usual_wide(Mem *m, const BonesRow *r) { Floats w = {0}; for (size_t i = 0; i < r->wide.n; i++) PUSH(m, w, r->wide.p[i]); if (!w.n) return 0.f; qsort(w.p, w.n, sizeof *w.p, by_size); return w.p[w.n / 2]; }

// ---- both sides
static BonesRow mirrored(Mem *m, const BonesRow *r, float mid) {
    BonesRow o = *r;
    o.at = (V3s){0}; o.wide = (Floats){0}; o.far = (Floats){0}; o.joints = (Floats){0}; o.names = (Words){0};
    for (size_t i = 0; i < r->at.n; i++) { PUSH(m, o.at, across(r->at.p[i], mid)); PUSH(m, o.wide, AT(r->wide, i)); PUSH(m, o.far, AT(r->far, i)); }
    o.tip = across(r->tip, mid);
    return o;
}
static void jointed(Mem *m, BonesRow *r, uint32_t want);
static void sided(Mem *m, BonesFound *b) {
    const float size = b->solid.size, cell = b->solid.cell;
    if (!b->alike) return;
    Ats twin = {0};
    PUSH(m, twin, 0);
    for (size_t i = 1; i < b->rows.n; i++) PUSH(m, twin, NO_BONE);
    for (size_t i = 1; i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i]; float off = 0.f;
        if (twin.p[i] != NO_BONE) continue;
        // (Its end is some corner of it, on one side or the other.)
        for (size_t k = 0; k < r->at.n; k++) if (r->far.p[k] < 0.8f * long_of(r)) off = mostf(off, fabsf(r->at.p[k].c[0] - b->mid));
        if (off < 0.03f * size + 1.5f * cell && AT(b->rows, r->on).side == 0) {
            r->middle = true; twin.p[i] = i;
            for (size_t k = 0; k < r->at.n; k++) r->at.p[k].c[0] = b->mid;
            r->tip.c[0] = b->mid;
            continue;
        }
        size_t best = NO_BONE; float near = 0.1f * size;
        for (size_t j = i + 1; j < b->rows.n; j++) {
            const BonesRow *q = &b->rows.p[j]; const float d = len(sub(across(q->tip, b->mid), r->tip));
            if (twin.p[j] != NO_BONE || AT(twin, r->on) != q->on || d >= near || long_of(q) > 1.6f * long_of(r) || long_of(r) > 1.6f * long_of(q)) continue;
            near = d; best = j;
        }
        r->side = r->tip.c[0] > b->mid ? 'l' : 'r';
        if (best == NO_BONE) {
            // The shape has it on the other side too, and it was not told apart there: there it is made of this one.
            BonesRow o = mirrored(m, r, b->mid);
            bool there = false;
            for (size_t j = 1; j < b->rows.n && !there; j++) { float d; const float at = bones_nearest(&b->rows.p[j], o.tip, 0.f, FLT_MAX, &d); there = j != i && d < 1.5f * bones_wide(&b->rows.p[j], at); }
            if (there || AT(twin, r->on) == NO_BONE || bones_cube(&b->solid, o.tip) == NOWHERE) { r->side = 0; twin.p[i] = i; continue; }
            o.on = twin.p[r->on]; o.side = r->side == 'l' ? 'r' : 'l';
            twin.p[i] = b->rows.n; PUSH(m, twin, i);
            PUSH(m, b->rows, o);
            continue;
        }
        // The middle of the two, on both sides.
        BonesRow *q = &b->rows.p[best]; const size_t n = r->at.n > q->at.n ? r->at.n : q->at.n; BonesRow o = {.on = r->on, .side = r->side, .stands = r->stands || q->stands, .from = (r->from + q->from) * 0.5f};
        for (size_t k = 0; k < n; k++) {
            const float t = (float)k / (float)(n - 1);
            PUSH(m, o.at, lerp(bones_along(r, t * long_of(r)), across(bones_along(q, t * long_of(q)), b->mid), 0.5f));
            PUSH(m, o.wide, (bones_wide(r, t * long_of(r)) + bones_wide(q, t * long_of(q))) * 0.5f);
        }
        o.tip = lerp(r->tip, across(q->tip, b->mid), 0.5f);
        bones_measure(m, &o);
        const size_t on = q->on;
        *r = o; *q = mirrored(m, &o, b->mid);
        q->on = on; q->side = o.side == 'l' ? 'r' : 'l';
        twin.p[i] = best; twin.p[best] = i;
    }
    // A pair whose joints all lie in the middle is one thing, a cap on a stem, and only its rim was taken for two ends.
    BonesRows left = {0}; Ats to = {0}; Flags gone = {0};
    SIZED(m, gone, b->rows.n); FILL(gone, 0);
    for (size_t i = 1; i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i]; float off = 0.f; const size_t q = twin.p[i];
        if (q == NO_BONE || q <= i || !r->side) continue;
        BonesRow o = mirrored(m, r, b->mid);
        jointed(m, &o, 0);
        for (size_t k = 0; k < o.joints.n; k++) if (o.joints.p[k] > 0.f) off = mostf(off, fabsf(o.at.p[k].c[0] - b->mid));
        if (off > 0.01f * size + cell) continue;
        for (size_t k = 0; k < r->at.n; k++) r->at.p[k].c[0] = b->mid;
        r->tip.c[0] = b->mid; r->side = 0; r->middle = true;
        bones_measure(m, r);
        gone.p[q] = 1; twin.p[i] = i;
        for (size_t k = 1; k < b->rows.n; k++) if (b->rows.p[k].on == q) b->rows.p[k].on = i;
    }
    for (size_t i = 0; i < b->rows.n; i++) { PUSH(m, to, left.n); if (!gone.p[i]) PUSH(m, left, b->rows.p[i]); }
    for (size_t i = 1; i < left.n; i++) left.p[i].on = AT(to, left.p[i].on);
    b->rows = left;
}

// ---- what each is called
static bool like_word(const char *a, const char *b) { return a && b && !strcmp(a, b); }
typedef struct { size_t row; float at; } Placed;
static int from_front(const void *a, const void *b) { const Placed *x = a, *y = b; return x->at < y->at ? -1 : x->at > y->at ? 1 : x->row < y->row ? -1 : x->row > y->row; }
void bones_called(Mem *m, BonesFound *b) {
    const float size = b->solid.size; size_t crown = NO_BONE;
    // Of a body with no two sides the largest of what goes up in its middle is its head.
    if (!b->alike) for (size_t i = 1; i < b->rows.n; i++) {
        const BonesRow *r = &b->rows.p[i]; const V3 d = sub(r->tip, r->at.p[0]);
        if (r->on || r->stands || d.c[2] < 0.6f * len(d) || (crown != NO_BONE && long_of(r) * usual_wide(m, r) <= long_of(&b->rows.p[crown]) * usual_wide(m, &b->rows.p[crown]))) continue;
        crown = i;
    }
    for (size_t i = 1; i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i]; const V3 d = sub(r->tip, r->at.p[0]);
        // What grows on a stem and is as long is a limb of its own, not a twig of that.
        if (r->on && !(like_word(b->rows.p[r->on].name, "head") || like_word(b->rows.p[r->on].name, "tail"))) continue;
        if (r->on && (r->middle || long_of(r) < 0.3f * long_of(&b->rows.p[r->on]) || long_of(r) < 0.15f * size)) continue;
        const bool mid = r->middle || i == crown || (!b->alike && !r->on && fabsf(r->tip.c[0] - b->mid) < 0.06f * size && fabsf(d.c[1]) > 0.7f * len(d));
        r->name = r->stands ? "leg" : !mid ? "arm" : d.c[1] > 0.5f * len(d) || d.c[2] < -0.6f * len(d) ? "tail" : "head";
    }
    static const char *const KINDS[] = {"leg", "arm", "tail", "head"};
    LIST(Placed, Placeds);
    for (size_t k = 0; k < 4; k++) {
        Placeds all = {0}; size_t n = 0;
        for (size_t i = 1; i < b->rows.n; i++) if (like_word(b->rows.p[i].name, KINDS[k])) { const V3 a = b->rows.p[i].at.p[0], z = b->rows.p[i].tip; PUSH(m, all, ((Placed){i, a.c[1] + 0.25f * z.c[1] + 0.01f * z.c[2]})); }
        if (all.n) qsort(all.p, all.n, sizeof *all.p, from_front);
        Ats units = {0};
        for (size_t i = 0; i < all.n; i++) if (b->rows.p[all.p[i].row].side != 'r') { PUSH(m, units, all.p[i].row); n++; }
        for (size_t u = 0; u < n && n > 1; u++) {
            BonesRow *r = &b->rows.p[units.p[u]]; const V3 tip = r->tip; const char side = r->side;
            r->name = rig_words(m, "%s_%zu", KINDS[k], u + 1);
            for (size_t i = 1; side && i < b->rows.n; i++) if (b->rows.p[i].side == 'r' && like_word(b->rows.p[i].name, KINDS[k]) && len(sub(across(b->rows.p[i].tip, b->mid), tip)) < 1e-4f * size) b->rows.p[i].name = r->name;
        }
    }
    // What grows on a limb goes by that limb.
    for (int deep = 0; deep < 8; deep++) for (size_t p = 1; p < b->rows.n; p++) {
        int letter = 0;
        if (!b->rows.p[p].name || b->rows.p[p].said) continue;
        for (size_t i = 1; i < b->rows.n; i++) {
            BonesRow *r = &b->rows.p[i];
            if (r->on != p || r->name) continue;
            if (r->side == 'r' && !b->rows.p[p].side) continue;
            r->name = letter < 26 ? rig_words(m, "%s_%c", b->rows.p[p].name, 'a' + letter) : rig_words(m, "%s_%c%c", b->rows.p[p].name, 'a' + letter / 26 - 1, 'a' + letter % 26);
            letter++;
            for (size_t k = 1; k < b->rows.n; k++) if (b->rows.p[k].on == p && !b->rows.p[k].name && b->rows.p[k].side == 'r' && len(sub(across(b->rows.p[k].tip, b->mid), r->tip)) < 1e-4f * size) b->rows.p[k].name = r->name;
        }
    }
    for (size_t i = 1; i < b->rows.n; i++) if (!b->rows.p[i].name) b->rows.p[i].name = rig_words(m, "limb_%zu", i);
}
static const char *listed(Mem *m, const BonesFound *b) {
    const char *all = "";
    for (size_t i = 1; i < b->rows.n; i++) if (b->rows.p[i].name && b->rows.p[i].side != 'r') all = rig_words(m, "%s%s%s", all, *all ? ", " : "", b->rows.p[i].name);
    return *all ? all : "none but its body";
}

// ---- where a limb bends
/// How far the line from i to j is from what lies between, for how thick the limb is there.
static float strays(const BonesRow *r, const Ats *seen, size_t i, size_t j) {
    const V3 a = AT(r->at, AT(*seen, i)), b = AT(r->at, AT(*seen, j)), d = sub(b, a); const float l2 = mostf(dot(d, d), 1e-20f); float sum = 0.f;
    for (size_t k = i + 1; k < j; k++) {
        const V3 p = r->at.p[seen->p[k]]; const float t = bones_01(dot(sub(p, a), d) / l2), off = len(sub(p, add(a, mul(d, t)))) / (0.8f * r->wide.p[seen->p[k]] + 0.03f * r->far.p[r->far.n - 1]);
        sum += off * off;
    }
    return sum / (float)(seen->n - 1);
}
/// Sets a flag at each point of it where a bone begins. want: so many, 0: as it needs.
static void jointed(Mem *m, BonesRow *r, uint32_t want) {
    const size_t n = r->at.n; const float all = long_of(r), w = usual_wide(m, r); Ats seen = {0}, picked = {0};
    r->joints.n = 0; r->names.n = 0;
    for (size_t i = 0; i < n; i++) { PUSH(m, r->joints, 0.f); PUSH(m, r->names, NULL); }
    AT(r->joints, 0) = 1.f;
    if (n < 3 || !(all > 0.f)) return;
    const size_t many = n < SEEN ? n : SEEN;
    for (size_t i = 0; i < many; i++) PUSH(m, seen, i * (n - 1) / (many - 1));
    // Fewest bones that stay in the limb: each more has to earn its place.
    enum { TRIED = 7 };
    const size_t least_ = want ? (want < TRIED ? want : TRIED) : all > 5.f * w ? 2 : 1, most_ = want ? least_ : TRIED - 1; float cost[TRIED + 1][SEEN]; uint8_t from[TRIED + 1][SEEN]; Floats off = {0};
    SIZED(m, off, many * many);
    for (size_t i = 0; i < many; i++) for (size_t j = 0; j < many; j++) off.p[i * many + j] = j > i ? strays(r, &seen, i, j) : 0.f;
    for (size_t k = 0; k <= TRIED; k++) for (size_t i = 0; i < SEEN; i++) { cost[k][i] = k || i ? FAR_OFF : 0.f; from[k][i] = 0; }
    for (size_t k = 1; k <= most_; k++) for (size_t j = 1; j < many; j++) for (size_t i = 0; i < j; i++) {
        const float share_ = (r->far.p[seen.p[j]] - r->far.p[seen.p[i]]) / all;
        if (cost[k - 1][i] >= FAR_OFF || share_ < (j == many - 1 ? 0.14f : 0.08f) || (j == many - 1 && k > 1 && share_ * all < leastf(1.6f * w, 0.3f * all))) continue;
        const float x = cost[k - 1][i] + AT(off, i * many + j) + (want ? 0.02f * (float)want : 0.004f) * share_ * share_;
        if (x < cost[k][j]) { cost[k][j] = x; from[k][j] = (uint8_t)i; }
    }
    size_t best = least_; float least_cost = FAR_OFF;
    for (size_t k = least_; k <= most_; k++) if (cost[k][many - 1] < FAR_OFF && cost[k][many - 1] + 0.05f * (float)k < least_cost) { least_cost = cost[k][many - 1] + 0.05f * (float)k; best = k; }
    if (least_cost < FAR_OFF) for (size_t k = best, j = many - 1; k > 1; k--) { j = from[k][j]; PUSH(m, picked, AT(seen, j)); }
    // An end much thicker than what holds it, a head or a hand, is a bone of its own.
    size_t neck = 0, knob = 0;
    for (size_t i = n / 4; i < n; i++) if (r->far.p[i] < 0.9f * all && (!neck || r->wide.p[i] < r->wide.p[neck])) neck = i;
    for (size_t i = neck; neck && i < n; i++) if (!knob || r->wide.p[i] > r->wide.p[knob]) knob = i;
    if (!want && neck && r->wide.p[knob] > 1.7f * r->wide.p[neck] && all - r->far.p[neck] > 1.2f * r->wide.p[knob] * 0.8f) {
        size_t i = neck;
        while (i < knob && r->wide.p[i] < 1.25f * r->wide.p[neck]) i++;
        size_t k = 0;
        for (size_t q = 0; q < picked.n; q++) if (r->far.p[picked.p[q]] < r->far.p[i] - mostf(1.2f * r->wide.p[neck], 0.08f * all)) picked.p[k++] = picked.p[q];
        picked.n = k;
        if (r->far.p[i] > 0.1f * all) PUSH(m, picked, i);
    }
    for (size_t i = 0; i < picked.n; i++) r->joints.p[picked.p[i]] = 1.f;
    if (want > TRIED) { for (size_t i = 1; i < n; i++) r->joints.p[i] = 0.f; }
    // What is long and thin bends all along.
    Floats ends = {0};
    for (size_t i = 0; i < n; i++) if (r->joints.p[i] > 0.f) PUSH(m, ends, r->far.p[i]);
    PUSH(m, ends, all);
    for (size_t k = 0; k + 1 < ends.n; k++) {
        const float a = ends.p[k], l = ends.p[k + 1] - a, thick = mostf(bones_wide(r, a + 0.5f * l), 1e-6f);
        // One with a knee and straight on both sides of it is of stiff lengths; a leg too.
        float off = 0.f; const V3 from_ = bones_along(r, a), way = unit(sub(bones_along(r, a + l), from_));
        for (size_t i = 0; i < n; i++) if (r->far.p[i] > a && r->far.p[i] < a + l) { const V3 q = sub(r->at.p[i], from_); off = mostf(off, len(sub(q, mul(way, dot(q, way))))); }
        // But a leg that is one length from hip to ankle was stood up straight: its knee is half way, from the middle of the hip down.
        if (!want && picked.n && !k && r->stands && l > 0.6f * all && l > 4.f * thick && off < 0.35f * thick + 0.012f * all) { size_t i = 1; const float x = a + 0.5f * l; while (i + 2 < n && r->far.p[i] < x) i++; r->joints.p[i] = 1.f; continue; }
        if (!want && (picked.n || r->stands) && off < 0.35f * thick + 0.012f * all) continue;
        size_t into = want > TRIED ? want : want ? 1 : l > 7.f * thick ? (size_t)withinf(roundf(l / (5.f * thick)), 1.f, 8.f) : 1;
        for (size_t q = 1; q < into; q++) { size_t i = 1; const float x = a + l * (float)q / (float)into; while (i + 2 < n && r->far.p[i] < x) i++; r->joints.p[i] = 1.f; }
    }
}
static void trunk_jointed(Mem *m, BonesRow *r, uint32_t want) {
    const float w = mostf(usual_wide(m, r), 1e-6f), l = long_of(r) / w; const size_t n = r->at.n;
    size_t into = want ? want : (size_t)withinf(mostf(leastf(roundf(l / 1.7f), 4.f), roundf(l / 3.5f)), 1.f, 24.f);
    r->joints.n = 0; r->names.n = 0;
    if (into + 1 > n) into = n - 1;
    for (size_t i = 0; i < n; i++) { PUSH(m, r->joints, 0.f); PUSH(m, r->names, NULL); }
    AT(r->joints, 0) = 1.f;
    for (size_t q = 1; q < into; q++) { size_t i = q; const float x = long_of(r) * (float)q / (float)into; while (i + 1 < n && r->far.p[i] < x) i++; r->joints.p[i] = 1.f; }
}

// ---- what the recipe said
static void put_in(Mem *m, BonesRow *r, size_t at, V3 p) {
    PUSH(m, r->at, p); PUSH(m, r->wide, 0.f); PUSH(m, r->joints, 0.f); PUSH(m, r->names, NULL);
    for (size_t i = r->at.n - 1; i > at; i--) { r->at.p[i] = r->at.p[i - 1]; r->wide.p[i] = r->wide.p[i - 1]; r->joints.p[i] = r->joints.p[i - 1]; r->names.p[i] = r->names.p[i - 1]; }
    r->at.p[at] = p; r->wide.p[at] = r->wide.p[at ? at - 1 : 1]; r->joints.p[at] = 0.f; r->names.p[at] = NULL;
}
static bool in_it(Mem *m, const BonesFound *b, const char *name, V3 p, uint32_t *cube, const char **why) {
    const BonesSolid *s = &b->solid; float near = FAR_OFF; V3 at = p;
    if ((*cube = bones_cube(s, p)) != NOWHERE) return true;
    for (size_t v = 0; v < s->at.n; v++) if (len(sub(s->at.p[v], p)) < near) { near = len(sub(s->at.p[v], p)); at = s->at.p[v]; *cube = (uint32_t)v; }
    if (near < 0.08f * s->size) return true;
    *why = rig_words(m, "at=: %s at (%.3g, %.3g, %.3g) is %.3g m outside of the shape; the nearest of it is at (%.3g, %.3g, %.3g)", name, (double)p.c[0], (double)p.c[1], (double)p.c[2], (double)near, (double)at.c[0], (double)at.c[1], (double)at.c[2]);
    return false;
}
/// One place: a joint of the limb that runs there.
static bool said_joint(Mem *m, const BonesAsk *ask, BonesFound *b, const char *name, V3 p, const char **why) {
    size_t row = NO_BONE; float best = FAR_OFF, where_ = 0.f, off = 0.f; uint32_t v;
    if (!in_it(m, b, name, p, &v, why)) return false;
    for (size_t i = 0; i < b->rows.n; i++) {
        float d; const float at = bones_nearest(&b->rows.p[i], p, 0.f, FLT_MAX, &d);
        // Of two that are as near a limb goes before the trunk it hangs on.
        if (d - (i ? 0.f : -0.3f * bones_wide(&b->rows.p[i], at)) < best) { best = d - (i ? 0.f : -0.3f * bones_wide(&b->rows.p[i], at)); off = d; row = i; where_ = at; }
    }
    BonesRow *r = &AT(b->rows, row); const float w = bones_wide(r, where_);
    if (!ask->parts && off > 1.5f * w + 2.f * b->solid.cell) {
        const V3 q = bones_along(r, where_);
        *why = rig_words(m, "at=: no limb runs through %s at (%.3g, %.3g, %.3g); the nearest, %s, is %.3g m off at (%.3g, %.3g, %.3g). For a limb of its own give a list of places, from its first joint to its tip: \"%s\": [(..), (..)]", name, (double)p.c[0], (double)p.c[1], (double)p.c[2], r->name, (double)off, (double)q.c[0], (double)q.c[1], (double)q.c[2], name);
        return false;
    }
    // The joint found nearest to it moves there, if it is not a bone's half away; else it is one more.
    size_t near = NO_BONE; float gap = FAR_OFF, before = -FAR_OFF, after = FAR_OFF;
    for (size_t i = 0; i < r->at.n; i++) if (r->joints.p[i] > 0.f) {
        const float x = r->far.p[i] - where_;
        if (fabsf(x) < gap && !r->names.p[i]) { gap = fabsf(x); near = i; }
        if (x <= 0.f) before = mostf(before, r->far.p[i]); else after = leastf(after, r->far.p[i]);
    }
    // Stiff pieces turn where they meet and nowhere else: there it is that joint that is meant.
    if (ask->parts) {
        for (size_t i = near = 0; i < b->rows.n; i++) for (size_t k = 0; k < b->rows.p[i].at.n; k++) if (b->rows.p[i].joints.p[k] > 0.f && !b->rows.p[i].names.p[k]) {
            const float x = len(sub(b->rows.p[i].at.p[k], p));
            if (!near || x < gap) { gap = x; row = i; near = k + 1; }
        }
        if (!near) { *why = rig_words(m, "at=: %s: every joint has a name already", name); return false; }
        r = &b->rows.p[row]; r->at.p[near - 1] = p; r->names.p[near - 1] = name;
        bones_measure(m, r);
        return true;
    }
    const float bone = leastf(after, long_of(r)) - mostf(before, 0.f);
    if (near != NO_BONE && gap < 0.45f * bone + 0.3f * w && !(near == 0 && row == 0)) { r->joints.p[near] = 0.f; if (near == 0) { r->at.p[0] = p; r->joints.p[0] = 1.f; r->names.p[0] = name; bones_measure(m, r); return true; } }
    size_t i = 1;
    while (i < r->at.n && r->far.p[i] < where_) i++;
    put_in(m, r, i < r->at.n ? i : r->at.n - 1, p);
    if (i >= r->at.n) i = r->at.n - 2;
    r->joints.p[i] = 1.f; r->names.p[i] = name;
    // What lay beside it goes nearer to a line through it.
    const float reach = mostf(0.35f * bone, w); const V3 by = sub(p, bones_along(&(BonesRow){.at = r->at, .far = r->far}, where_)); (void)by;
    bones_measure(m, r);
    const float now = r->far.p[i];
    for (size_t k = 1; k + 1 < r->at.n; k++) if (k != i && r->joints.p[k] <= 0.f && fabsf(r->far.p[k] - now) < reach) {
        size_t lo = k, hi = k;
        while (lo > 0 && lo != i && fabsf(r->far.p[lo] - now) < reach) lo--;
        while (hi + 1 < r->at.n && hi != i && fabsf(r->far.p[hi] - now) < reach) hi++;
        const float a = r->far.p[lo], z = r->far.p[hi];
        r->at.p[k] = lerp(r->at.p[lo], r->at.p[hi], z > a ? bones_01((r->far.p[k] - a) / (z - a)) : 0.f);
    }
    bones_measure(m, r);
    return true;
}
/// The name without what says its side, and that.
static char side_of(const char *name, size_t *n) { *n = strlen(name); if (*n > 2 && name[*n - 2] == '_' && (name[*n - 1] == 'l' || name[*n - 1] == 'r')) { *n -= 2; return name[*n + 1]; } return 0; }
/// More places: a limb of its own through all of them, in place of the one found that ends where it does.
/// Where the trunk runs on into what is now a limb with a name, a lid, it ends; what grew on that part of it grows on the limb.
static void ceded(BonesFound *b, size_t limb) {
    BonesRow *t = &b->rows.p[0]; const BonesRow *o = &b->rows.p[limb]; float wide_ = 0.f; size_t n = t->at.n;
    for (size_t i = 0; i < o->wide.n; i++) wide_ = mostf(wide_, o->wide.p[i]);
    while (n > 0) { float d; bones_nearest(o, t->at.p[n - 1], 0.f, FLT_MAX, &d); if (d > 1.2f * wide_) break; n--; }
    if (n == t->at.n || n < 3 || t->far.p[n - 1] < 0.3f * long_of(t)) return;
    const float end = t->far.p[n - 1];
    t->at.n = t->wide.n = t->far.n = t->joints.n = t->names.n = n; t->tip = t->at.p[n - 1];
    for (size_t i = 1; i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i];
        if (r->on || r->from <= end) continue;
        r->from = end;
        if (i != limb && !r->stands) { r->on = limb; r->from = bones_nearest(o, r->at.p[0], 0.f, FLT_MAX, NULL); }
    }
}
static uint32_t piece_at(const BonesFound *b, V3 p) { const uint32_t v = bones_cube(&b->solid, p); return v < b->solid.piece.n ? b->solid.piece.p[v] : NOWHERE; }
/// Whether a limb that was found is only what is to be had of a piece that floats, a lid, and the one that was named runs in the midst of it.
static bool same_piece(const BonesFound *b, const BonesRow *r, const BonesRow *o) {
    float wide_ = 0.f; const uint32_t own = piece_at(b, r->at.p[r->at.n - 1]);
    if (r->said || own == NOWHERE || own == piece_at(b, b->rows.p[0].at.p[0]) || own != piece_at(b, bones_along(o, 0.5f * long_of(o)))) return false;
    for (size_t i = 0; i < r->wide.n; i++) wide_ = mostf(wide_, r->wide.p[i]);
    for (size_t i = 0; i < r->at.n; i++) {
        float d; bones_nearest(o, r->at.p[i], 0.f, FLT_MAX, &d);
        if (d > 1.3f * wide_ + 2.f * b->solid.cell) return false;
    }
    return true;
}
/// The last limb takes the place of all that are the same piece as it.
static void merged(BonesFound *b) {
    const size_t limb = b->rows.n - 1; size_t n = 0;
    for (size_t i = 1; i < limb;) {
        if (!same_piece(b, &b->rows.p[i], &b->rows.p[b->rows.n - 1])) { i++; continue; }
        n = b->rows.n - 1;
        for (size_t k = 1; k <= n; k++) if (k != i) {
            BonesRow *r = &b->rows.p[k];
            if (r->on == i) { r->on = k == n ? b->rows.p[i].on : n; r->from = bones_nearest(&b->rows.p[r->on], r->at.p[0], 0.f, FLT_MAX, NULL); }
            if (r->on > i) r->on--;
        }
        for (size_t k = i; k < n; k++) b->rows.p[k] = b->rows.p[k + 1];
        b->rows.n--;
        if (i >= b->rows.n - 1) break;
    }
}
static bool said_limb(Mem *m, BonesFound *b, const char *name, V3s at, const char **why) {
    const float size = b->solid.size; size_t n, in = NO_BONE; const char side = side_of(name, &n); BonesRow o = {.name = rig_words(m, "%.*s", (int)n, name), .side = side, .said = true}; float near = 0.08f * size;
    for (size_t i = 0; i < at.n; i++) {
        uint32_t v;
        if (!in_it(m, b, name, at.p[i], &v, why)) return false;
        // Points between as well: a limb is held by the whole of its line.
        if (i) for (int k = 1; k < 8; k++) { const V3 p = lerp(at.p[i - 1], at.p[i], (float)k / 8.f); const uint32_t c = bones_cube(&b->solid, p); PUSH(m, o.at, p); PUSH(m, o.wide, mostf(c == NOWHERE ? 1.f : b->solid.deep.p[c], 1.f) * b->solid.cell); PUSH(m, o.joints, 0.f); PUSH(m, o.names, NULL); }
        PUSH(m, o.at, at.p[i]); PUSH(m, o.wide, mostf(AT(b->solid.deep, v), 1.f) * b->solid.cell); PUSH(m, o.joints, i + 1 < at.n ? 1.f : 0.f); PUSH(m, o.names, NULL);
    }
    o.tip = at.p[at.n - 1];
    bones_measure(m, &o);
    for (size_t i = 1; i < b->rows.n; i++) {
        const BonesRow *r = &b->rows.p[i]; const float d = len(sub(r->tip, o.tip));
        if (!r->said && r->name && d < near + 0.5f * usual_wide(m, r)) { near = d; in = i; }
    }
    float best = FAR_OFF;
    for (size_t i = 0; i < b->rows.n; i++) {
        bool own = i == in; float d;
        for (size_t p = i; p && !own; p = b->rows.p[p].on) own = p == in;
        if (own || !b->rows.p[i].name) continue;
        const float x = bones_nearest(&b->rows.p[i], at.p[0], 0.f, FLT_MAX, &d);
        d -= 0.7f * bones_wide(&b->rows.p[i], x);
        if (d < best) { best = d; o.on = i; o.from = x; }
    }
    if (in == NO_BONE) {
        while (o.on && same_piece(b, &b->rows.p[o.on], &o)) o.on = b->rows.p[o.on].on;
        o.from = bones_nearest(&b->rows.p[o.on], at.p[0], 0.f, FLT_MAX, NULL);
        PUSH(m, b->rows, o);
        merged(b);
        if (!b->rows.p[b->rows.n - 1].on) ceded(b, b->rows.n - 1);
        return true;
    }
    o.stands = b->rows.p[in].stands;
    b->rows.p[in] = o;
    for (size_t i = 1; i < b->rows.n; i++) if (b->rows.p[i].on == in) b->rows.p[i].from = bones_nearest(&b->rows.p[in], b->rows.p[i].at.p[0], 0.f, FLT_MAX, NULL);
    return true;
}
static bool listened(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why) {
    BonesSaids all = {0};
    for (size_t i = 0; i < ask->said.n; i++) {
        const BonesSaid *s = &ask->said.p[i]; size_t n; const char side = side_of(s->name, &n); bool other = false, mid = true;
        PUSH(m, all, *s);
        for (size_t k = 0; k < s->at.n; k++) mid &= fabsf(s->at.p[k].c[0] - b->mid) < 1.5f * b->solid.cell;
        if (!b->alike || !side || mid) continue;
        // On a body that is alike what is said of one side holds for the other.
        BonesSaid o = {.name = rig_words(m, "%.*s_%c", (int)n, s->name, side == 'l' ? 'r' : 'l')};
        for (size_t k = 0; k < ask->said.n; k++) other |= !strcmp(ask->said.p[k].name, o.name);
        for (size_t k = 0; k < s->at.n; k++) PUSH(m, o.at, across(s->at.p[k], b->mid));
        if (!other) PUSH(m, all, o);
    }
    for (int limbs = 1; limbs >= 0; limbs--) for (size_t i = 0; i < all.n; i++) {
        const BonesSaid *s = &all.p[i];
        if ((s->at.n > 1) != limbs) continue;
        if (!s->at.n) { *why = rig_words(m, "at=: %s has no place", s->name); return false; }
        if (limbs ? !said_limb(m, b, s->name, s->at, why) : !said_joint(m, ask, b, s->name, s->at.p[0], why)) return false;
    }
    return true;
}

// ---- all of it as a skeleton
static bool taken(const Joints *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return true; return false; }
static const char *own_name(Mem *m, const Joints *l, const char *name) {
    size_t n; const char side = side_of(name, &n); const char *o = name;
    for (int k = 2; taken(l, o); k++) o = side ? rig_words(m, "%.*s_%d_%c", (int)n, name, k, side) : rig_words(m, "%s_%d", name, k);
    return o;
}
static bool put(Mem *m, BonesFound *b, V3s *stand, const char *name, size_t parent, V3 at, const char **why) {
    if (b->joints.n >= 1000) { *why = "more than a thousand bones"; return false; }
    PUSH(m, b->joints, ((Joint){name, parent, trs_at(parent == NO_BONE ? at : sub(at, AT(*stand, parent)))}));
    PUSH(m, *stand, at);
    return true;
}
/// "leg" is each of leg_1, leg_2 .., "leg_2" that one.
static bool meant(const char *name, const char *word, size_t n) {
    if (strncmp(name, word, n)) return false;
    if (!name[n]) return true;
    if (name[n] != '_' || !name[n + 1] || !((n == 3 && (!strncmp(word, "leg", 3) || !strncmp(word, "arm", 3))) || (n == 4 && (!strncmp(word, "tail", 4) || !strncmp(word, "head", 4))))) return false;
    for (const char *c = name + n + 1; *c; c++) if (*c < '0' || *c > '9') return false;
    return true;
}
static uint32_t wanted(const BonesAsk *ask, const BonesRow *r, size_t row) {
    uint32_t want = row ? ask->each : 0; bool own = false;
    for (size_t k = 0; k < ask->many.n; k++) { const char *w = ask->many.p[k].limb; const bool is = !strcmp(r->name, w); if (is || (!own && meant(r->name, w, strlen(w)))) want = ask->many.p[k].many; own |= is; }
    return want > AT_MOST ? AT_MOST : want;
}
bool bones_name(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why) {
    sided(m, b);
    bones_called(m, b);
    Flags gone = {0};
    SIZED(m, gone, b->rows.n); FILL(gone, 0);
    for (size_t k = 0; k < ask->drop.n; k++) {
        bool any = false; size_t n; const char side = side_of(ask->drop.p[k], &n);
        for (size_t i = 1; i < b->rows.n; i++) { const BonesRow *r = &b->rows.p[i]; if (meant(r->name, ask->drop.p[k], n) && (!side || side == r->side)) { gone.p[i] = 1; any = true; } }
        if (!any) { *why = rig_words(m, "drop=: no limb %s was found; there are %s", ask->drop.p[k], listed(m, b)); return false; }
    }
    for (size_t k = 0; k < ask->many.n; k++) {
        bool any = !strcmp(ask->many.p[k].limb, "body");
        for (size_t i = 1; i < b->rows.n; i++) any |= meant(b->rows.p[i].name, ask->many.p[k].limb, strlen(ask->many.p[k].limb));
        if (!any) { *why = rig_words(m, "bones=: no limb %s was found; there are body, %s", ask->many.p[k].limb, listed(m, b)); return false; }
    }
    for (size_t i = 0; i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i]; const uint32_t want = wanted(ask, r, i);
        if (r->side == 'r') continue;
        if (i) jointed(m, r, want); else trunk_jointed(m, r, want);
    }
    // The right as the left, joint for joint.
    for (size_t i = 1; i < b->rows.n; i++) {
        BonesRow *r = &b->rows.p[i]; bool is = false;
        for (size_t k = 1; r->side == 'r' && k < b->rows.n && !is; k++) {
            const BonesRow *q = &b->rows.p[k];
            if (q->side != 'l' || strcmp(q->name, r->name) || q->at.n != r->at.n) continue;
            r->joints = (Floats){0}; r->names = (Words){0};
            for (size_t j = 0; j < q->joints.n; j++) { PUSH(m, r->joints, q->joints.p[j]); PUSH(m, r->names, NULL); }
            is = true;
        }
        if (r->side == 'r' && !is) jointed(m, r, wanted(ask, r, i));
    }
    // What is left out goes with all that grows on it.
    BonesRows left = {0}; Ats to = {0};
    for (size_t i = 0; i < b->rows.n; i++) {
        BonesRow r = b->rows.p[i];
        if (i && (gone.p[i] || AT(gone, r.on))) { gone.p[i] = 1; PUSH(m, to, NO_BONE); continue; }
        if (i) r.on = AT(to, r.on);
        PUSH(m, to, left.n); PUSH(m, left, r);
    }
    b->rows = left;
    return bones_finish(m, ask, b, why);
}
bool bones_finish(Mem *m, const BonesAsk *ask, BonesFound *b, const char **why) {
    if (!listened(m, ask, b, why)) return false;
    // ---- one after another, each after what it hangs on
    V3s stand = {0}; const float size = b->solid.size; Flags done = {0};
    float fore = FLT_MAX, aft = -FLT_MAX;
    for (size_t i = 0; i < b->solid.at.n; i++) { fore = leastf(fore, b->solid.at.p[i].c[1]); aft = mostf(aft, b->solid.at.p[i].c[1]); }
    const BonesRow *body = &b->rows.p[0]; const bool here = fabsf(b->mid) < 0.15f * size && fore < 0.f && aft > 0.f && fabsf(b->solid.low) < 0.08f * size;      // it stands over the origin, and a game moves it by that
    if (!put(m, b, &stand, "root", NO_BONE, here ? v3(0.f, 0.f, 0.f) : v3(b->mid, body->at.p[0].c[1], b->solid.low), why)) return false;
    SIZED(m, done, b->rows.n); FILL(done, 0);
    for (size_t left_ = b->rows.n; left_;) {
        const size_t was = left_;
        for (size_t i = 0; i < b->rows.n; i++) {
            BonesRow *r = &b->rows.p[i]; size_t on = 0, k = 0, many = 0; Floats joints = {0}; Words names = {0};
            if (done.p[i] || (i && !AT(done, r->on))) continue;
            if (i) { const BonesRow *p = &b->rows.p[r->on]; on = p->first; for (size_t j = 1; j < p->joints.n && p->joints.p[j] <= r->from + 1e-6f; j++) on = p->first + j; }
            bones_measure(m, r);
            for (size_t j = 0; j < r->joints.n; j++) many += r->joints.p[j] > 0.f;
            r->first = b->joints.n;
            for (size_t j = 0; j < r->joints.n; j++) if (r->joints.p[j] > 0.f) {
                const char *end = r->side == 'l' ? "_l" : r->side == 'r' ? "_r" : "", *name = r->names.p[j] ? r->names.p[j] : many == 1 && (!i || r->said) ? rig_words(m, "%s%s", r->name, end) : rig_words(m, "%s_%02zu%s", r->name, k + 1, end);
                if (r->names.p[j] && taken(&b->joints, name)) { *why = rig_words(m, "at=: %s is the name of two joints", name); return false; }
                name = own_name(m, &b->joints, name);
                if (!put(m, b, &stand, name, k ? b->joints.n - 1 : on, r->at.p[j], why)) return false;
                PUSH(m, joints, r->far.p[j]); PUSH(m, names, name);
                k++;
            }
            r->joints = joints; r->names = names;
            done.p[i] = 1; left_--;
        }
        if (left_ == was) give_up("a limb that hangs on itself");
    }
    // Where each limb ends, for hands and feet to be told where to go; nothing is held by these.
    for (size_t i = 1; i < b->rows.n; i++) {
        const BonesRow *r = &b->rows.p[i];
        if (!put(m, b, &stand, own_name(m, &b->joints, rig_words(m, "%s_tip%s", r->name, r->side == 'l' ? "_l" : r->side == 'r' ? "_r" : "")), r->first + r->joints.n - 1, r->tip, why)) return false;
    }
    const char *told = rig_words(m, "rig(): bones by its shape%s: body %zu", b->alike ? ", both sides alike" : "", b->rows.p[0].joints.n);
    for (size_t i = 1; i < b->rows.n; i++) if (b->rows.p[i].side != 'r') told = rig_words(m, "%s, %s%s %zu", told, b->rows.p[i].name, b->rows.p[i].side ? "_l/_r" : "", b->rows.p[i].joints.n);
    PUSH(m, b->notes, told);
    return true;
}
bool bones_find(Mem *m, const Mesh *mesh, const BonesAsk *ask, unsigned threads, BonesFound *out, const char **why) {
    Mem own; BonesFound b = {0};
    mem_open(&own);
    const bool ok = bones_solid(&own, mesh, ask->cubes, threads, &b.solid, why) && (ask->parts ? bones_parts(&own, mesh, ask, &b, why) : bones_lines(&own, ask, &b, why) && bones_name(&own, ask, &b, why));
    *out = b;
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(*why));
    return ok;
}
