// Round sides stay round where something was cut into them. A cut (a bevel, a hole, a join) leaves points in the middle of a facet's
// edge and inside the facet: such a point touches one facet only, takes that one's own flat way, and a turned neck shows every one of
// its sides. A point that changes nothing of the shape changes nothing of how it is lit either: it takes its normal from the two ends
// of the line it lies on; and one inside a facet that is a piece of a curve takes it from the facet's round edges, by how near each
// is. src/round.rs in C.
#include "model/finish.h"

/// Lists by number, each in the order it was put together: what[from[k]] up to from[k + 1].
typedef struct { Ids from, what; } Groups;
static Groups groups_of(Mem *mem, const Ids *key, const Ids *what, size_t keys) {
    Groups g = {.from = zeroes_u32(mem, keys + 1)};
    Ids next = zeroes_u32(mem, keys);
    SIZED(mem, g.what, key->n);
    for (size_t i = 0; i < key->n; i++) AT(g.from, AT(*key, i) + 1)++;
    for (size_t k = 0; k < keys; k++) AT(g.from, k + 1) += AT(g.from, k);
    for (size_t i = 0; i < key->n; i++) { uint32_t k = AT(*key, i); AT(g.what, AT(g.from, k) + AT(next, k)) = AT(*what, i); AT(next, k)++; }
    return g;
}
static size_t many_of(const Groups *g, size_t k) { return AT(g->from, k + 1) - AT(g->from, k); }
static uint32_t one_of(const Groups *g, size_t k, size_t i) { return AT(g->what, AT(g->from, k) + i); }

typedef struct { uint32_t fan; V3 at; int32_t next; } On;        // a point a run goes through, and the one put there before
LIST(On, Ons);
typedef struct { BentLine line; int32_t first, last; } Run;
LIST(Run, Runs_);
static int end_of(const BentLine *l, uint32_t fan) { return l->fans[0] == fan ? 1 : 0; }       // the end that `fan` is not
/// Two lines, straight on, and the shape does not know the point.
static bool passed(const BentLines *lines, const Groups *at, uint32_t fan) {
    if (many_of(at, fan) != 2 || one_of(at, fan, 0) == one_of(at, fan, 1)) return false;
    const BentLine *a = &AT(*lines, one_of(at, fan, 0)), *b = &AT(*lines, one_of(at, fan, 1));
    int i = end_of(a, fan), j = end_of(b, fan);
    V3 p = a->at[1 - i];
    return dot(unit(sub(a->at[i], p)), unit(sub(b->at[j], p))) < -0.9998f;
}
static float clamped(float x) { return withinf(x, 0.f, 1.f); }

void finish_mend(Mem *mem, V3s *normal, U64s by_fan, BentLines lines, const Mesh *m, const V3s *face_n) {
    size_t fans = normal->n;
    // How many facets a fan has where it is fewer than three, and its first.
    Flags few = flags(mem, fans);
    Ids facet = zeroes_u32(mem, fans), key = {0}, what = {0}, key2 = {0}, what2 = {0};
    bool any = false;
    for (size_t i = 0, j; i < by_fan.n; i = j) {
        size_t fan = AT(by_fan, i) >> 32;
        for (j = i; j < by_fan.n && AT(by_fan, j) >> 32 == fan; j++) {}
        if (j - i > 2) continue;
        AT(few, fan) = (uint8_t)(j - i);
        AT(facet, fan) = (uint32_t)AT(by_fan, i);
        any = true;
    }
    if (!any || !lines.n) return;
    for (size_t i = 0; i < lines.n; i++) for (int k = 0; k < 2; k++) if (AT(few, AT(lines, i).fans[k]) == 2) { PUSH(mem, key, AT(lines, i).fans[k]); PUSH(mem, what, (uint32_t)i); }
    Groups at = groups_of(mem, &key, &what, fans);
    // From end to end: each run of lines through such points is one.
    Flags done = flags(mem, lines.n);
    Runs_ whole_ = {0};
    Ons on = {0};
    for (size_t i = 0; i < lines.n; i++) {
        if (AT(done, i)) continue;
        AT(done, i) = 1;
        Run run = {AT(lines, i), (int32_t)on.n, (int32_t)on.n};
        for (int k = 0; k < 2; k++) {
            uint32_t last = (uint32_t)i;
            while (passed(&lines, &at, run.line.fans[k])) {
                uint32_t f = run.line.fans[k], next = one_of(&at, f, 0) != last ? one_of(&at, f, 0) : one_of(&at, f, 1);
                if (AT(done, next)) break;
                AT(done, next) = 1;
                PUSH(mem, on, (On){f, run.line.at[k], 0});
                const BentLine *l = &AT(lines, next);
                int e = end_of(l, f);
                run.line.fans[k] = l->fans[e]; run.line.at[k] = l->at[e]; last = next;
            }
        }
        run.last = (int32_t)on.n;
        PUSH(mem, whole_, run);
    }
    for (size_t i = 0; i < whole_.n; i++) {
        const Run *r = &AT(whole_, i);
        V3 a = AT(*normal, r->line.fans[0]), b = AT(*normal, r->line.fans[1]);
        float all = len(sub(r->line.at[1], r->line.at[0]));
        if (all <= 0.f || dot(a, a) < 0.5f || dot(b, b) < 0.5f) continue;
        for (int32_t j = r->first; j < r->last; j++) AT(*normal, AT(on, j).fan) = unit(lerp(a, b, clamped(len(sub(AT(on, j).at, r->line.at[0])) / all)));
    }
    // Inside a facet: only one that curves on to both sides, for a flat wall with one round edge is flat.
    size_t facets = faces_of(m);
    key.n = what.n = 0;
    for (size_t f = 0; f < fans; f++) if (AT(few, f) == 1) { PUSH(mem, key, AT(facet, f)); PUSH(mem, what, (uint32_t)f); }
    Groups inside = groups_of(mem, &key, &what, facets);
    for (size_t i = 0; i < whole_.n; i++) for (int k = 0; k < 2; k++) { uint32_t g = AT(whole_, i).line.facets[k]; if (many_of(&inside, g)) { PUSH(mem, key2, g); PUSH(mem, what2, (uint32_t)i); } }
    Groups round_ = groups_of(mem, &key2, &what2, facets);
    V3s off = {0}, new = {0};
    for (size_t g = 0; g < facets; g++) {
        size_t many = many_of(&round_, g), own = many_of(&inside, g);
        if (!many) continue;
        V3 n = unit(AT(*face_n, g)), most_ = v3(0.f, 0.f, 0.f);
        bool both = false;
        off.n = new.n = 0;
        for (size_t i = 0; i < many; i++) {
            const BentLine *l = &AT(whole_, one_of(&round_, g, i)).line;
            V3 o = sub(unit(add(AT(*normal, l->fans[0]), AT(*normal, l->fans[1]))), n);
            if (dot(o, o) > dot(most_, most_)) most_ = o;
            PUSH(mem, off, o);
        }
        for (size_t i = 0; i < many; i++) both |= dot(AT(off, i), most_) < -0.05f * dot(most_, most_);
        if (!both) continue;
        for (size_t i = 0; i < own; i++) {
            V3 p = AT(m->at, AT(m->corners, one_of(&inside, g, i))), sum = v3(0.f, 0.f, 0.f);
            for (size_t j = 0; j < many; j++) {
                const BentLine *l = &AT(whole_, one_of(&round_, g, j)).line;
                V3 way = sub(l->at[1], l->at[0]);
                float t = clamped(dot(way, sub(p, l->at[0])) / mostf(dot(way, way), 1e-20f)), far = mostf(len(sub(p, lerp(l->at[0], l->at[1], t))), 1e-7f);
                sum = add(sum, mul(lerp(AT(*normal, l->fans[0]), AT(*normal, l->fans[1]), t), 1.f / far));
            }
            PUSH(mem, new, unit(sum));
        }
        for (size_t i = 0; i < own; i++) if (dot(AT(new, i), n) > 0.5f) AT(*normal, one_of(&inside, g, i)) = AT(new, i);
    }
}
