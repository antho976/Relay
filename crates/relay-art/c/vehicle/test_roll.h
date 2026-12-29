// What rolls: that what is joined stays joined in every clip, that tracks stay on their wheels and out of the ground, that rails lie where
// they are said to. Of test.c, its words "rolls" and "rails".
#pragma once
#include "rig/rig.h"
#include "vehicle/railway.h"
// The clips of a figure and those that this folder writes have one name; here both are wanted.
#define Clips ClipsWritten
#include "vehicle/roll.h"
#undef Clips

/// Where a place of a bone, told as the thing stands at rest, is at a time of a clip.
static D3 gone_to(const Craft *b, const RClipRecipe *r, double t, const char *bone, D3 p) {
    while (bone && *bone) {
        const VehicleBone *own = NULL;
        for (size_t i = 0; i < b->bones.n && !own; i++) if (craft_is(AT(b->bones, i).name, bone)) own = &AT(b->bones, i);
        if (!own) break;
        Quat rot = quat_euler(d3(0., 0., 0.));
        D3 at = own->at;
        for (size_t i = 0; i < r->acts.n; i++) {
            __auto_type key = &r->acts.p[i].a.key;
            if (!recipe_is(key->bone, bone) || !key->keys.n) continue;
            size_t z = 0;
            while (z + 1 < key->keys.n && key->keys.p[z + 1].t <= t) z++;
            RKeyAt u = key->keys.p[z], v = key->keys.p[z + 1 < key->keys.n ? z + 1 : z];
            double w = v.t > u.t ? within((t - u.t) / (v.t - u.t), 0., 1.) : 0.;
            if (u.ease == EASE_HOLD) w = 0.;
            if (u.ease == EASE_SMOOTH) w = w * w * (3. - 2. * w);
            if (u.rot.is) rot = quat_mul(rot, quat_norm(quat_slerp(quat_euler(u.rot.v), quat_euler(v.rot.v), (float)w)));
            if (u.at.is) for (int c = 0; c < 3; c++) at.c[c] += mix(u.at.v.c[c], v.at.v.c[c], w);
        }
        V3 q = quat_turn(rot, v3((float)(p.c[0] - own->at.c[0]), (float)(p.c[1] - own->at.c[1]), (float)(p.c[2] - own->at.c[2])));
        p = d3(at.c[0] + (double)q.c[0], at.c[1] + (double)q.c[1], at.c[2] + (double)q.c[2]);
        bone = own->parent;
    }
    return p;
}
static const RClipRecipe *clip_of(const RClipRecipes *all, const char *name) { for (size_t i = 0; i < all->n; i++) if (recipe_is(all->p[i].name, name)) return &all->p[i]; return NULL; }
static const double TIMES = 53.;
/// Two bones that share a pin: how far the one's end of it goes from the other's.
static double parted(const Craft *b, const RClipRecipe *r, const char *one, const char *two, D3 pin) {
    double worst = 0.;
    for (int i = 0; i <= TIMES; i++) { double t = r->seconds.v * i / TIMES; worst = most(worst, dlen(dsub(gone_to(b, r, t, one, pin), gone_to(b, r, t, two, pin)))); }
    return worst;
}
#define JOINED(one, two, pin, most_) do { double far_ = parted(b, r, one, two, pin); if (!(far_ < (most_))) WRONG("%.*s: %s comes %.1f mm from %s", (int)r->name.n, r->name.p, one, far_ * 1e3, two); } while (0)

static void steam_joined(Mem *m) {
    Craft *b = vehicle_drawn(m, recipe_words("locomotive"), 2.);
    RClipRecipes all = vehicle_clips(m, b, recipe_words("locomotive"), (RSpan){0});
    const RClipRecipe *r = clip_of(&all, "drive");
    FOR(int, s, 0, 1) {
        const char *n = s ? "r" : "l", *rod = craft_name(m, "main_rod_%s", n), *side = craft_name(m, "coupling_rod_%s", n), *small = craft_name(m, "valve_rod_%s", n), *rock = craft_name(m, "valve_link_%s", n), *head = craft_name(m, "crosshead_%s", n);
        // Between two keys a pin goes straight and its wheel round: 24 keys a turn are 2.8 mm of that.
        JOINED(rod, "wheel_drive_2", craft_at(b, rod), 0.0035);
        JOINED(rod, head, craft_at(b, head), 0.002);
        JOINED(small, "wheel_drive_2", craft_at(b, small), 0.002);
        JOINED(small, rock, dadd(craft_at(b, rock), d3(0., 0., -0.46)), 0.002);
        for (int i = 1; i <= 3; i++) { const char *w = craft_name(m, "wheel_drive_%d", i); JOINED(side, w, dadd(dsub(craft_at(b, side), craft_at(b, "wheel_drive_2")), craft_at(b, w)), 0.0035); }
        // It slides, and stays level.
        double lo = 9., hi = -9.;
        for (int i = 0; i <= TIMES; i++) {
            D3 p = gone_to(b, r, r->seconds.v * i / TIMES, head, craft_at(b, head));
            lo = least(lo, p.c[1]); hi = most(hi, p.c[1]);
            if (fabs(p.c[2] - craft_at(b, head).c[2]) > 0.02) WRONG("a crosshead leaves its bars");
        }
        if (hi - lo < 0.4 || hi - lo > 0.9) WRONG("a crosshead goes %.2f m", hi - lo);
    }
}
static void digger_joined(Mem *m) {
    Craft *b = vehicle_drawn(m, recipe_words("digger"), 2.);
    RClipRecipes all = vehicle_clips(m, b, recipe_words("digger"), (RSpan){0});
    const RClipRecipe *r = clip_of(&all, "dig");
    D2 heel = digger_heel();
    JOINED("link", "bucket", d3(0., heel.c[0], heel.c[1]), 0.004);
    // Each rod lies in its barrel whatever the arm does.
    for (size_t k = 5; k < 13; k += 2) {
        const char *barrel = DIGGER_ARM[k], *rod = DIGGER_ARM[k + 1];
        D3 a = craft_at(b, barrel), c = craft_at(b, rod), way = dunit(dsub(c, a)), tip = dadd(a, dmul(way, 0.5)), low = dsub(c, dmul(way, 0.5));
        double off = 0., near = 9.;
        for (int i = 0; i <= TIMES; i++) {
            double t = r->seconds.v * i / TIMES;
            D3 p = gone_to(b, r, t, barrel, a), q = gone_to(b, r, t, rod, c), along = dunit(dsub(q, p));
            FOR(int, e, 0, 1) { D3 x = dsub(e ? gone_to(b, r, t, rod, low) : gone_to(b, r, t, barrel, tip), p); off = most(off, dlen(dsub(x, dmul(along, ddot(x, along))))); }
            near = least(near, dlen(dsub(q, p)));
        }
        if (off > 0.006 || near < dlen(dsub(c, a)) * 0.45) WRONG("%s leaves %s by %.1f mm, %.2f m at the shortest", rod, barrel, off * 1e3, near);
    }
    // The bucket digs: under the ground, and not far.
    double low = 9.;
    EACH(PartAt, p, b->parts) if (craft_is(p->bone, "bucket")) for (size_t i = 0; i < p->s.p.n; i += 7) for (int k = 0; k <= TIMES; k++) low = least(low, gone_to(b, r, r->seconds.v * k / TIMES, "bucket", AT(p->s.p, i)).c[2]);
    if (low > -0.2 || low < -2.5) WRONG("the bucket digs %.2f m", -low);
}
static void tracks_run(Mem *m, const char *kind, double pitch) {
    Craft *b = vehicle_drawn(m, recipe_words(kind), 2.);
    RClipRecipes all = vehicle_clips(m, b, recipe_words(kind), (RSpan){0});
    FOR(int, c, 0, 1) FOR(int, s, 0, 1) {
        const RClipRecipe *r = clip_of(&all, c ? "steer" : "drive");
        size_t n = 0;
        while (n < 200 && bone_at(b, craft_name(m, "track_%02zu_%s", n + 1, s ? "r" : "l")) != NO_BONE) n++;
        if (n < 40) { WRONG("%s: %zu links", kind, n); return; }
        D3s first = {0}, last = {0};
        double low = 9.;
        for (int k = 0; k <= 12; k++) {
            D3s at = {0};
            // Told in the frame of what carries them: the hull's own sway is not theirs.
            for (size_t i = 0; i < n; i++) {
                const char *l = craft_name(m, "track_%02zu_%s", i + 1, s ? "r" : "l");
                PUSH(m, at, gone_to(b, r, r->seconds.v * k / 12., l, craft_at(b, l)));
            }
            for (size_t i = 0; i < n; i++) {
                double d = dlen(dsub(AT(at, i), AT(at, (i + 1) % n)));
                if (fabs(d - pitch) > pitch * 0.12) { WRONG("%s, %.*s: links %zu and the next are %.0f mm apart, not %.0f", kind, (int)r->name.n, r->name.p, i + 1, d * 1e3, pitch * 1e3); return; }
                low = least(low, AT(at, i).c[2]);
            }
            if (!k) first = at;
            last = at;
        }
        if (low < 0.02 || low > 0.09) WRONG("%s: its lowest pin is %.0f mm over the ground", kind, low * 1e3);
        size_t same = 0, stay = 0;
        for (size_t i = 0; i < n; i++) for (size_t j = 0; j < n; j++) if (dlen(dsub(AT(first, i), AT(last, j))) < 0.004) { same++; stay += i == j; }
        if (same != n || stay) WRONG("%s, %.*s: %zu of %zu links end where another began, %zu where they were", kind, (int)r->name.n, r->name.p, same, n, stay);
    }
}
/// Of two faces at an edge one goes along it one way and one the other: how many edges of a part have two that go the same way. An export is
/// refused for them.
typedef struct { int64_t a[3], b[3]; int64_t up; } Sided;
LIST(Sided, Sideds);
static int by_edge(const void *a, const void *b) {
    const int64_t *x = a, *y = b;
    for (int k = 0; k < 7; k++) if (x[k] != y[k]) return x[k] < y[k] ? -1 : 1;
    return 0;
}
static size_t turned_over(Mem *m, const Shell *s) {
    Sideds all = {0};
    EACH(Tri, t, s->t) for (int k = 0; k < 3; k++) {
        D3 p = AT(s->p, t.v[k]), q = AT(s->p, t.v[(k + 1) % 3]);
        int64_t a[3], b[3];
        for (int c = 0; c < 3; c++) { a[c] = (int64_t)round(p.c[c] * 1e4); b[c] = (int64_t)round(q.c[c] * 1e4); }
        int way = memcmp(a, b, sizeof a);
        if (!way) continue;
        PUSH(m, all, ((Sided){{way < 0 ? a[0] : b[0], way < 0 ? a[1] : b[1], way < 0 ? a[2] : b[2]}, {way < 0 ? b[0] : a[0], way < 0 ? b[1] : a[1], way < 0 ? b[2] : a[2]}, (int64_t)(way < 0)}));
    }
    if (all.n) qsort(all.p, all.n, sizeof *all.p, by_edge);
    size_t bad_ = 0;
    for (size_t i = 0, end; i < all.n; i = end) {
        for (end = i + 1; end < all.n && !memcmp(&AT(all, end), &AT(all, i), 6 * sizeof(int64_t));) end++;
        bad_ += end - i == 2 && AT(all, i).up == AT(all, i + 1).up;
    }
    return bad_;
}
static void one_side(Mem *m) {
    static const char *const ROLLS[] = {"tank", "digger", "tractor", "bus", "bicycle", "carriage", "cart", "locomotive", "coach", "wagon", "train", "railcar", "minecart"};
    for (size_t i = 0; i < sizeof ROLLS / sizeof *ROLLS; i++) {
        Craft *b = vehicle_drawn(m, recipe_words(ROLLS[i]), 1.);
        EACH(PartAt, p, b->parts) { size_t n = turned_over(m, &p->s); if (n) WRONG("%s: %zu edges of %s on %s have faces turned over", ROLLS[i], n, craft_stuff(p->of), p->bone); }
    }
}
/// Plain boxes are not thinned with the rest: with a face less one sees into them, and an export is refused.
static void boxes_whole(Mem *m) {
    RVehicleSpec s = {.kind = recipe_words("train"), .tris = 100000, .look = {.state = VEHICLE_STATE_CLEAN, .pixels = 1024}};
    Craft *b = vehicle_built(m, &s);
    size_t before = 0, after = 0;
    for (size_t i = 0; i < vehicle_parts(b); i++) {
        Mesh whole = shell_mesh(m, &AT(b->parts, i)->s), thin = {0};
        if (vehicle_mesh(m, b, i, halved, m, &thin)) continue;
        if (faces_of(&thin) == faces_of(&whole)) continue;
        Flags a = wreck_boxes(m, &whole), c = wreck_boxes(m, &thin);
        EACH(uint8_t, is, a) before += is;
        EACH(uint8_t, is, c) after += is;
    }
    if (before < 1000 || after < before) WRONG("train: %zu triangles of plain boxes, %zu once it is thinned", before, after);
}
/// A figure's bones and points are one list of names.
static void named_once(Mem *m) {
    size_t n;
    const VehicleKind *all = vehicle_kinds(&n);
    for (size_t i = 0; i < n; i++) {
        Craft *b = vehicle_drawn(m, recipe_words(all[i].name), 2.);
        for (size_t p = 0; p < b->points.n; p++) {
            if (bone_at(b, AT(b->points, p).name) != NO_BONE) WRONG("%s: a bone and a point are both called %s", all[i].name, AT(b->points, p).name);
            for (size_t q = 0; q < p; q++) if (craft_is(AT(b->points, p).name, AT(b->points, q).name)) WRONG("%s: two points are called %s", all[i].name, AT(b->points, p).name);
        }
        // What goes round and round ends as it began, but for the links of a track.
        RClipRecipes clips = vehicle_clips(m, b, recipe_words(all[i].name), (RSpan){0});
        EACH(RClipRecipe, r, clips) if (r.looped) EACH(VehicleBone, x, b->bones) if (strncmp(x.name, "track_", 6)) {
            D3 far = dadd(x.at, d3(0.3, 0.4, 0.5));
            double off = dlen(dsub(gone_to(b, &r, 0., x.name, far), gone_to(b, &r, r.seconds.v, x.name, far)));
            if (off > 0.01) WRONG("%s, %.*s: %s ends %.2f m from where it began", all[i].name, (int)r.name.n, r.name.p, x.name, off);
        }
        for (size_t p = 0; p < b->bones.n; p++) for (size_t q = 0; q < p; q++) if (craft_is(AT(b->bones, p).name, AT(b->bones, q).name)) WRONG("%s: two bones are called %s", all[i].name, AT(b->bones, p).name);
    }
}
static void rolls(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    named_once(m);
    one_side(m);
    boxes_whole(m);
    steam_joined(m);
    digger_joined(m);
    tracks_run(m, "tank", 0.16);
    tracks_run(m, "digger", 0.19);
    mem_close(m);
}

static void rails_lie(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    size_t cap = 0;
    Railway *k = mem_grow(m, NULL, &cap, 1, sizeof *k);
    D3 line[] = {{{0., 0., 0.}}, {{0., 20., 0.}}, {{4., 40., 1.}}, {{16., 58., 1.}}};
    if (!railway_laid(line, 4, k)) WRONG("a line that is none");
    FOR(int, i, 0, 1, 2, 3) {
        double near = 9.;
        for (double s = 0.; s <= k->all; s += 0.01) near = least(near, dlen(dsub(railway_at(k, s), line[i])));
        if (near > 0.01) WRONG("the rails miss place %d by %.0f mm", i, near * 1e3);
    }
    for (double s = 0.; s + 1. < k->all; s += 0.37) if (fabs(dlen(dsub(railway_at(k, s + 1.), railway_at(k, s))) - 1.) > 0.004) WRONG("a metre at %.1f m is %.3f", s, dlen(dsub(railway_at(k, s + 1.), railway_at(k, s))));
    // Past its ends straight on; a ring closes, and bends as its places do.
    if (fabs(railway_at(k, -3.).c[1] + 3.) > 0.02) WRONG("before its beginning it is at %.2f", railway_at(k, -3.).c[1]);
    D3s ring = {0};
    for (int i = 0; i <= 12; i++) PUSH(m, ring, d3(30. * cos(TAU * (i % 12) / 12.), 30. * sin(TAU * (i % 12) / 12.), 0.));
    if (!railway_laid(ring.p, ring.n, k) || !k->round || fabs(k->tight - 30.) > 0.9 || fabs(k->all - TAU * 30.) > 0.3 || dlen(dsub(railway_at(k, k->all + 2.), railway_at(k, 2.))) > 1e-6) WRONG("a ring of 30 m: %.1f round, tightest %.1f", k->all, k->tight);
    // What is no line.
    D3 none[] = {{{0., 0., 0.}}, {{0., 0., 0.}}}, far[] = {{{0., 0., 0.}}, {{1e9, 0., 0.}}}, nan_[] = {{{0., 0., 0.}}, {{(double)NAN, 1., 0.}}}, inf[] = {{{0., 0., 0.}}, {{(double)INFINITY, 1., 0.}}}, big[] = {{{-1e308, 0., 0.}}, {{1e308, 1., 0.}}};
    if (railway_laid(none, 2, k) || railway_laid(far, 2, k) || railway_laid(nan_, 2, k) || railway_laid(inf, 2, k) || railway_laid(big, 2, k) || railway_laid(line, 1, k) || railway_laid(line, 0, k) || railway_laid(line, RAILWAY_PLACES + 1, k)) WRONG("a line where there is none");
    // Any places at all: a line or none, and every place on it a number.
    uint32_t dice = 7;
    for (int go = 0; go < 400; go++) {
        D3s p = {0};
        dice = dice * 1664525u + 1013904223u;
        size_t n = 2 + (dice >> 9) % (RAILWAY_PLACES - 1);
        double wide = (dice >> 20) % 3 ? 60. : 2.;
        for (size_t i = 0; i < n; i++) { D3 q = {0}; for (int c = 0; c < 3; c++) { dice = dice * 1664525u + 1013904223u; q.c[c] = ((double)(dice >> 8) / 16777216. - 0.5) * wide; } PUSH(m, p, q); }
        if (dice >> 30 == 1) AT(p, n - 1) = AT(p, 0);
        if (!railway_laid(p.p, n, k)) continue;
        for (double s = -5.; s < k->all + 5.; s += 0.7) { D3 q = railway_at(k, s); if (!isfinite(q.c[0] + q.c[1] + q.c[2])) { WRONG("a place that is no number"); break; } }
    }
    // The running tops at the gauge of what runs on them, z = 0; the bed under them.
    FOR(int, i, 0, 1, 2) {
        static const char *const KINDS[] = {"rails", "rails_new", "rails_mine"};
        D3 way[] = {{{0., 0., 0.}}, {{0., 8., 0.}}};
        RVehicleSpec s = {.kind = recipe_words(KINDS[i]), .tris = 60000, .seed = 2, .way = {.p = way, .n = 2, .cap = 2}};
        Craft *b = vehicle_built(m, &s);
        double inner = 9., top = -9.;
        EACH(PartAt, p, b->parts) {
            if (p->of == METAL) EACH(D3, q, p->s.p) { inner = least(inner, fabs(q.c[0])); top = most(top, q.c[2]); }
            if (p->of != STONE) EACH(D3, q, p->s.p) if (q.c[2] > 0.002) { WRONG("%s: something of %s stands %.0f mm over them", KINDS[i], craft_stuff(p->of), q.c[2] * 1e3); break; }
        }
        double gauge = i == 2 ? 0.60 : RAIL_GAUGE;
        if (fabs(inner - gauge / 2.) > 0.012 || fabs(top) > 0.001) WRONG("%s: the rails' inner edges are %.3f m from the middle, their tops at %.4f", KINDS[i], inner, top);
        s.wrecked = true;
        s.way.n = 0;
        if (craft_tris(vehicle_built(m, &s))) WRONG("rails on no line");
    }
    mem_close(m);
}
