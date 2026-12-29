// Insects by themselves, with no recipe round them, for the checkers:
//   test all <threads>   every kind and every look: closed bodies on bones that hang together, as many triangles as asked, painted, in one number
//   test walks <n>       every kind walks: level, up, down a wall, across, round a bend and to a side. A foot that stands stays where it stands on the
//                        ground there is; as many stand as must; those of a side lift one after another from the last on; every joint bends one way
//   test acts            every act of every kind: what loops meets itself, what does not begins as it stands, no foot goes through the floor, the dead lie on it
//   test bad <n>         n of them with every slider somewhere, to its ends
// run: all 1
// run: walks 3
// run: acts
// run: bad 40
// threads: all 8
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "insect/kit.h"

static uint64_t sum = 14695981039346656037u;
static size_t made, amiss;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
#define SAY(...) do { printf("%s %s: ", kind, what); printf(__VA_ARGS__); printf("\n"); amiss++; } while (0)

/// Every edge of a part is shared by two faces that go along it opposite ways: a point may be there twice, where two rings meet.
typedef struct { V3 a, b; int way; } Rim;
static int by_rim(const void *x, const void *y) { int c = memcmp(x, y, 2 * sizeof(V3)); return c ? c : ((const Rim *)x)->way - ((const Rim *)y)->way; }
static size_t open_at(Mem *m, const InsectPart *p) {
    LIST(Rim, Rims); Rims all = {0}; size_t open = 0;
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) {
        V3 a = p->pts.p[p->tris.p[t].v[k]], b = p->pts.p[p->tris.p[t].v[(k + 1) % 3]]; for (int q = 0; q < 3; q++) { a.c[q] += 0.f; b.c[q] += 0.f; }
        int c = memcmp(&a, &b, sizeof a); if (!c) continue;
        PUSH(m, all, (c < 0 ? (Rim){a, b, 1} : (Rim){b, a, -1}));
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_rim);
    for (size_t i = 0; i < all.n;) { size_t j = i; int way = 0; while (j < all.n && !memcmp(&all.p[i], &all.p[j], 2 * sizeof(V3))) way += all.p[j++].way; open += way != 0; i = j; }
    return open;
}
static bool finite_(V3 p) { return isfinite(X(p)) && isfinite(Y(p)) && isfinite(Z(p)); }
static size_t bone_of(const InsectBuilt *b, const char *n) { for (size_t i = 0; n && i < b->bones.n; i++) if (!strcmp(b->bones.p[i].name, n)) return i; return NO_BONE; }

static const InsectBuilt *body(Mem *m, const RInsect *r, const char *kind, unsigned threads, bool usual) {
    const char *what = "body", *why = NULL; const InsectBuilt *b = insect_built(m, r); size_t faces = 0; float low = FLT_MAX, long_ = (float)r->long_; made++;
    for (size_t i = 0; i < b->bones.n; i++) {
        const InsectBone *o = &b->bones.p[i]; if (bone_of(b, o->name) != i) SAY("two bones %s", o->name);
        if (o->parent && bone_of(b, o->parent) >= i) SAY("%s hangs on nothing before it", o->name);
        if (!finite_(o->at)) SAY("%s is nowhere", o->name);
        put(&o->at, sizeof o->at);
    }
    for (size_t i = 0; i < b->parts.n; i++) {
        const InsectPart *p = &b->parts.p[i]; size_t open = p->stuff == INSECT_BRISTLE ? 0 : open_at(m, p); if (open) SAY("%zu open edges on %s in %s", open, p->bone, insect_stuff_name(p->stuff));
        if (bone_of(b, p->bone) == NO_BONE) SAY("a part on no bone %s", p->bone);
        if (p->along.n != p->pts.n || p->across.n != p->pts.n || p->ring.n != p->pts.n) SAY("marks of %s are too few", p->bone);
        for (size_t k = 0; k < p->pts.n; k++) { if (!finite_(p->pts.p[k])) { SAY("a point that is none on %s", p->bone); break; } if (p->stuff != INSECT_BRISTLE) low = leastf(low, Z(p->pts.p[k])); }
        if (p->stuff != INSECT_BRISTLE) faces += p->tris.n;
        put(p->pts.p, p->pts.n * sizeof *p->pts.p); put(p->tris.p, p->tris.n * sizeof *p->tris.p);
        if (i % 7 == 0) { Mesh one; if (!insect_make(m, (uint32_t)i, b, threads, &one, &why)) SAY("%s", why); else put(one.at.p, one.at.n * sizeof *one.at.p); }
    }
    if (usual && (faces > r->tris || (double)faces < 0.55 * r->tris)) SAY("%zu triangles, asked for %u", faces, r->tris);
    if (usual && (low < -0.02f * long_ || low > 0.01f * long_)) SAY("its lowest is at %.3f of its length", (double)(low / long_));
    if (usual && insect_faces(b) - faces > 15500) SAY("%zu hairs", insect_faces(b) - faces);
    Mesh whole; for (int s = 0; s < INSECT_STUFFS; s++) { bool any = false; for (size_t i = 0; i < b->parts.n; i++) any |= (int)b->parts.p[i].stuff == s; if (insect_make(m, INSECT_WHOLE + (uint32_t)s, b, threads, &whole, &why) != any) SAY("all of %s", insect_stuff_name((InsectStuff)s)); }
    InsectCoat c = {.color = d3(.3, .2, .1), .second = d3(.6, .5, .3), .limbs = d3(.1, .1, .1), .eyes = d3(0., 0., 0.), .pattern = insect_PATTERNS[made % 8], .shine = .5, .metal = .3, .wear = .3, .dirt = .3, .seed = 1};
    RTexture t = insect_texture(m, r, b, &c, (RSpan){0}); RStuffs st = insect_stuffs(m, r, b, (RSpan){0}); if (!t.mats.n) SAY("no paint"); put(&t.mats.n, sizeof t.mats.n); put(&st.n, sizeof st.n);
    return b;
}

// ---- where a clip puts it
typedef struct { Quat q; V3 at; } Own;
static Own own_of(const InsectBuilt *b, const InsectMoved *c, size_t j, size_t i) {
    V3 t = v3(0.f, 0.f, 0.f); Quat q = STILL; const InsectBone *o = &b->bones.p[j]; size_t up = bone_of(b, o->parent);
    for (size_t k = 0; k < c->keys.n; k++) if (!strcmp(c->keys.p[k].bone, o->name)) { const InsectKey *y = &c->keys.p[k].keys.p[i]; q = insect_turned((float)y->rot.c[0], (float)y->rot.c[1], (float)y->rot.c[2]); t = v3((float)y->at.c[0], (float)y->at.c[1], (float)y->at.c[2]); }
    if (up == NO_BONE) return (Own){q, add(o->at, t)};
    Own u = own_of(b, c, up, i); return (Own){quat_norm(quat_mul(u.q, q)), add(u.at, quat_turn(u.q, add(sub(o->at, b->bones.p[up].at), t)))};
}
static V3 tip_of(const InsectBuilt *b, const InsectMoved *c, const InsectLeg *l, size_t i) { Own o = own_of(b, c, bone_of(b, l->foot), i); return add(o.at, quat_turn(o.q, sub(l->tip, l->ankle))); }

/// No joint jumps: as judge/clip.c has it, by which an export is refused.
static void jumpy(const InsectMoved *c, const char *kind, const char *what) {
    for (size_t k = 0; k < c->keys.n; k++) {
        const InsectKeys *y = &c->keys.p[k].keys; size_t many = y->n - 1; float worst = 0.f; size_t at = 0;
#define TURN(i) (2.f * to_degrees(acosf(leastf(fabsf(quat_mul(quat_inv(insect_turned((float)y->p[i].rot.c[0], (float)y->p[i].rot.c[1], (float)y->p[i].rot.c[2])), insect_turned((float)y->p[i + 1].rot.c[0], (float)y->p[i + 1].rot.c[1], (float)y->p[i + 1].rot.c[2])).c[3]), 1.f))))
        for (size_t i = 0; i < many; i++) {
            float is = TURN(i), near = 0.f; if (is < 11.f) continue;
            for (int q = -2; q <= 2; q++) { int64_t j = (int64_t)i + q, l = (int64_t)many; if (!q) continue; if (c->looped) j = ((j % l) + l) % l; if (j >= 0 && j < l) near = mostf(near, TURN((size_t)j)); }
            if (is > near * 3.4f + 2.f && is > worst) { worst = is; at = i + 1; }
        }
#undef TURN
        if (worst > 0.f) SAY("%s jumps %.0f degrees at frame %zu of %zu", c->keys.p[k].bone, (double)worst, at, many);
    }
}

static void walk(Mem *m, const RInsect *r, const InsectBuilt *b, const char *kind, const char *what, InsectAsk a) {
    a.travel = true; InsectMoved c = insect_moved(m, r, b, "walk", &a, 30.); size_t n = c.keys.p[0].keys.n - 1, legs = b->legs.n; float long_ = b->scale; jumpy(&c, kind, what);
    Quat back = quat_inv(quat_mul(quat_axis(v3(1.f, 0.f, 0.f), rad(-(float)a.slope)), quat_axis(v3(0.f, 1.f, 0.f), rad(-(float)a.side)))); float slid = 0.f, off = 0.f, apart = 0.f; size_t fewest = legs, lifts[INSECT_LEG * 4] = {0};
    LIST(uint8_t, Downs); Downs down = {0}; V3s at = {0}; SIZED(m, down, legs * (n + 1)); SIZED(m, at, legs * (n + 1));
    for (size_t i = 0; i <= n; i++) {
        size_t stand = 0;
        for (size_t k = 0; k < legs; k++) { V3 p = quat_turn(back, tip_of(b, &c, &b->legs.p[k], i)); Z(p) -= Z(b->legs.p[k].tip); AT(at, i * legs + k) = p; bool is = Z(p) < 0.004f * long_; AT(down, i * legs + k) = is; stand += is; off = mostf(off, -Z(p)); if (i && is && down.p[(i - 1) * legs + k]) slid = mostf(slid, hypotf(X(p) - X(at.p[(i - 1) * legs + k]), Y(p) - Y(at.p[(i - 1) * legs + k]))); }
        fewest = least_of(fewest, stand);
    }
    if (off > 0.004f * long_) SAY("a foot is %.4f of its length in the ground", (double)(off / long_));
    if (slid > 0.012f * long_) SAY("a foot that stands slides %.4f of its length in a frame", (double)(slid / long_));
    // Of six three at least, of eight four, of a mantis's four two.
    if (fewest + (legs > 4) < legs / 2) SAY("only %zu of %zu feet stand", fewest, legs);
    for (size_t k = 0; k < legs; k++) for (size_t i = 1; i <= n; i++) if (down.p[(i - 1) * legs + k] && !down.p[i * legs + k]) { SPOT(lifts, k) = i; break; }
    // The one before the last lifts after it, by less than half a round.
    for (size_t k = 0; k < legs; k++) for (size_t j = 0; j < legs; j++) if (b->legs.p[k].right == b->legs.p[j].right && b->legs.p[j].pair == b->legs.p[k].pair - 1) { double x = (double)lifts[j] - (double)lifts[k], round_ = c.seconds * 30. / (double)most_of(c.cues.n / legs, 1); x = fmod(x + 8. * round_, round_); if (x > round_ * 0.60 || (lifts[j] == lifts[k] && n > 20)) SAY("foot %d lifts %.2f of a round after foot %d", b->legs.p[j].pair, x / round_, b->legs.p[k].pair); }
    // It got as far as it was asked to.
    V3 went = sub(own_of(b, &c, 0, n).at, own_of(b, &c, 0, 0).at); if (a.has_speed && a.turn == 0. && fabs((double)len(went) - a.speed * c.seconds) > 1e-3 * (double)long_ + 1e-4) SAY("went %.3f m, not %.3f", (double)len(went), a.speed * c.seconds);
    (void)apart; put(&n, sizeof n); for (size_t i = 0; i < at.n; i += 5) for (int q = 0; q < 3; q++) { int32_t z = (int32_t)lroundf(at.p[i].c[q] / long_ * 1000.f); put(&z, 4); }
}
/// What is in the air and what lies dead is asked for no foot, by its cues alone; and no other figure is meant by those.
static void borne(Mem *m) {
    static const char *const BONES[] = {"trunk", "coxa_2_l", "femur_3_r"}; const char *kind = "cues", *what = "borne";
    for (int other = 0; other < 2; other++) {
        Figure f = {.name = "SK_X"};
        const Trs none = {0};
        for (int i = 0; i < 3 - other; i++) PUSH(m, f.joints, ((Joint){BONES[i], NO_BONE, none}));
        static const struct { const char *cue; float t; bool air; float from, to; } ALL[] = {{"wings", 0.f, true, 0.f, 1.f}, {"take_off", 0.4f, true, 0.4f, 1.f}, {"land", 0.6f, true, 0.f, 0.6f}, {"die", 0.1f, false, 0.1f, 1.f}};
        for (size_t i = 0; i < COUNT(ALL); i++) {
            Clip c = {.name = "C", .fps = 30.f}; SIZED(m, c.frames, 30); PUSH(m, c.events, ((Event){.name = ALL[i].cue, .t = ALL[i].t, .bone = "trunk"})); insect_borne(m, &f, &c);
            bool is = ALL[i].air ? c.roam.borne.n == 1 && c.roam.borne.p[0].by == BORNE_AIR && fabsf(c.roam.borne.p[0].from - ALL[i].from) < 1e-3f && c.roam.borne.p[0].to >= ALL[i].to - 1e-3f : c.tossed.n == 1 && c.tossed.p[0].c[0] <= ALL[i].from && c.tossed.p[0].c[1] >= ALL[i].to;
            if (is == (other != 0)) SAY("%s says something else", ALL[i].cue);
        }
    }
}
static void act(Mem *m, const RInsect *r, const InsectBuilt *b, const char *kind, const char *what) {
    if (insect_cannot(insect_of_kind(r), what)) return;
    InsectAsk a = {.much = 1.}; InsectMoved c = insect_moved(m, r, b, what, &a, 30.); size_t n = c.keys.p[0].keys.n - 1; double gap = 0., first = 0.; float low = FLT_MAX; jumpy(&c, kind, what);
    for (size_t k = 0; k < c.keys.n; k++) { const InsectKeys *y = &c.keys.p[k].keys; if (bone_of(b, c.keys.p[k].bone) == NO_BONE) SAY("moves no bone %s", c.keys.p[k].bone); for (int q = 0; q < 3; q++) { double d = fabs(y->p[0].rot.c[q] - y->p[n].rot.c[q]); gap = most(gap, fabs(d - round(d / 360.) * 360.)); first = most(first, fabs(y->p[0].rot.c[q])); } }
    if (c.looped && gap > 0.05) SAY("does not meet itself: %.2f degrees", gap);
    if (!c.looped && strcmp(what, "land") && first > 9.) SAY("does not begin as it stands: %.1f degrees", first);
    for (size_t i = 0; i <= n; i += 3) for (size_t k = 0; k < b->legs.n; k++) low = leastf(low, Z(tip_of(b, &c, &b->legs.p[k], i)));
    if (low < -0.012f * b->scale) SAY("a foot goes %.3f of its length through the floor", (double)(-low / b->scale));
    if (!strcmp(what, "dead")) {
        float least_ = FLT_MAX; for (size_t i = 0; i < b->parts.n; i++) { const InsectPart *p = &b->parts.p[i]; if (p->stuff == INSECT_BRISTLE || !strncmp(p->bone, "wing", 4) || !strncmp(p->bone, "feeler", 6)) continue; Own o = own_of(b, &c, bone_of(b, p->bone), n); V3 at = b->bones.p[bone_of(b, p->bone)].at; for (size_t k = 0; k < p->pts.n; k++) least_ = leastf(least_, Z(add(o.at, quat_turn(o.q, sub(p->pts.p[k], at))))); }
        if (fabsf(least_) > 0.06f * b->scale) SAY("lies %.3f of its length %s the floor", (double)fabsf(least_ / b->scale), least_ < 0.f ? "under" : "over");
    }
    for (size_t k = 0; k < c.cues.n; k++) if (bone_of(b, c.cues.p[k].bone) == NO_BONE || !(c.cues.p[k].at >= 0. && c.cues.p[k].at <= c.seconds)) SAY("%s at %.2f s on %s", c.cues.p[k].name, c.cues.p[k].at, c.cues.p[k].bone);
    put(&n, sizeof n); put(&c.keys.n, sizeof c.keys.n);
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    int n = argc > 2 ? atoi(argv[2]) : 1; Mem mem, *m = &mem;
    if (!strcmp(argv[1], "all")) {
        for (int i = 0; i < INSECT_KINDS; i++) { mem_open(m); RInsect r = insect_usual(&insect_KINDS[i]); if (r.tris > 12000) r.tris = 12000; body(m, &r, insect_KINDS[i].name, (unsigned)n, true); mem_close(m); }
        for (int i = 0; i < INSECT_LOOKS; i++) {
            const InsectLook *l = &insect_LOOKS[i]; mem_open(m); RInsect r = insect_usual(&insect_KINDS[l->is]); r.tris = 9000;
#define IF(it) if (l->it > 0.) r.it = l->it
            IF(legs); IF(thick); IF(head); IF(jaws); IF(claws); IF(horn); IF(spikes); IF(hair);
#undef IF
            body(m, &r, l->name, (unsigned)n, false); mem_close(m);
        }
    } else if (!strcmp(argv[1], "walks")) {
        static const struct { const char *is; double slope, side, way, turn, speed; } HOW[] = {{"level", 0., 0., 0., 0., 0.}, {"up a slope", 35., 0., 0., 0., 0.}, {"down a wall", -90., 0., 0., 0., 0.}, {"across a slope", 0., 30., 0., 0., 0.}, {"round a bend", 0., 0., 0., 40., .3}, {"to its side", 0., 0., 90., 0., 0.}, {"slowly", 10., 0., 0., 0., .06}, {"on the ceiling", 180., 0., 0., 0., 0.}};
        for (int i = 0; i < INSECT_KINDS; i++) for (size_t h = 0; h < COUNT(HOW); h += (size_t)n > 2 ? 1 : 3) {
            mem_open(m); const InsectKind *k = &insect_KINDS[i]; RInsect r = insect_usual(k); r.tris = 4000; r.hair = 0.; const InsectBuilt *b = insect_built(m, &r); made++;
            walk(m, &r, b, k->name, HOW[h].is, (InsectAsk){.has_speed = HOW[h].speed > 0., .speed = HOW[h].speed, .has_way = HOW[h].way != 0., .way = HOW[h].way, .turn = HOW[h].turn, .slope = HOW[h].slope, .side = HOW[h].side, .much = 1.}); mem_close(m);
        }
    } else if (!strcmp(argv[1], "acts")) {
        for (int i = 0; i < INSECT_KINDS; i++) { mem_open(m); const InsectKind *k = &insect_KINDS[i]; RInsect r = insect_usual(k); r.tris = 4000; r.hair = 0.; const InsectBuilt *b = insect_built(m, &r); made++; for (int a = 0; a < INSECT_ACTS; a++) act(m, &r, b, k->name, insect_ACTS[a].name); mem_close(m); }
        // What it cannot is said, and no more than that.
        const char *kind = "words", *what = "acts"; if (insect_act("nothing") || !insect_act("scuttle") || strcmp(insect_act("bite"), "strike") || insect_kind("lobster") || !insect_kind("grasshopper")) SAY("one is not what it means"); mem_open(m); borne(m); mem_close(m);
    } else if (!strcmp(argv[1], "bad")) {
        uint32_t s = 5;
        for (int i = 0; i < n; i++) {
            static const double AT_[6] = {.3, .3, 1., 3., 3., 1.7}; mem_open(m); const InsectKind *k = &insect_KINDS[i % INSECT_KINDS]; RInsect r = insect_usual(k); double *of[] = {&r.legs, &r.thick, &r.head, &r.jaws, &r.feelers, &r.abdomen, &r.claws, &r.spikes};
            for (size_t j = 0; j < COUNT(of); j++) *of[j] = AT_[next(&s) % 6];
            if (next(&s) % 3 == 0) r.wings = 0.;
            if (next(&s) % 3 == 0) r.spikes = 0.;
            r.horn = next(&s) % 2 ? 3. : 0.; r.hair = AT_[next(&s) % 6]; r.long_ = next(&s) % 2 ? .005 : 12.; r.tris = next(&s) % 2 ? INSECT_LEAST : 20000;
            const InsectBuilt *b = body(m, &r, k->name, 1, false); InsectAsk a = {.has_speed = true, .speed = next(&s) % 2 ? 60. : 0., .has_seconds = true, .seconds = next(&s) % 2 ? .1 : 1., .much = (double)(next(&s) % 3), .turn = next(&s) % 2 ? 360. : 0., .slope = (double)(next(&s) % 361) - 180., .side = (double)(next(&s) % 181) - 90., .travel = next(&s) % 2};
            const char *kind = k->name, *what = insect_ACTS[next(&s) % INSECT_ACTS].name; if (insect_cannot(k, what) || (r.wings <= 0. && insect_aloft(what))) what = "walk";
            InsectMoved c = insect_moved(m, &r, b, what, &a, 30.); for (size_t j = 0; j < c.keys.n; j++) for (size_t q = 0; q < c.keys.p[j].keys.n; q++) { const InsectKey *y = &c.keys.p[j].keys.p[q]; for (int w = 0; w < 3; w++) if (!isfinite(y->rot.c[w]) || !isfinite(y->at.c[w])) { SAY("a key that is none on %s", c.keys.p[j].bone); goto done; } }
        done: mem_close(m);
        }
    } else return 2;
    printf("%zu made, %zu wrong, %016llx\n", made, amiss, (unsigned long long)sum);
    return amiss != 0;
}
