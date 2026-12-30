// run: car pickup truck
// run: motorbike armoured rowboat
// run: ship hovercraft spaceship
// run: biplane fighter
// run: jet transport
// run: helicopter airship
// run: balloon drone
// run: spoilt
// run: shut car motorbike rowboat
// run: shut pickup armoured
// run: shut truck hovercraft
// run: shut ship spaceship
// run: shut biplane drone
// run: shut helicopter
// run: shut fighter
// run: shut airship
// run: shut jet
// run: shut balloon
// run: shut transport
// run: right car pickup truck motorbike armoured rowboat ship hovercraft spaceship
// run: right biplane fighter jet transport
// run: right helicopter airship balloon drone
// run: tank digger
// run: tractor bus bicycle
// run: carriage cart minecart wagon
// run: locomotive coach
// run: train railcar
// run: rails rails_new rails_mine
// run: shut tank tractor cart
// run: shut digger bicycle minecart
// run: shut locomotive wagon carriage
// run: shut bus coach
// run: shut train railcar
// run: right tank digger tractor bus bicycle carriage cart locomotive coach wagon train railcar minecart
// run: rolls
// run: lie
// Every vehicle by itself: drawn, wrecked, made into meshes, its clips and its paint, with a sum of all of it for the two compilers
// to agree on; and what nobody ought to ask for. "shut": no back of anything is seen from round it, whole in every clip and wrecked,
// for with one an export is refused. "right": what looked wrong once: rust on a clean one, wheels that sink into the road, that steer apart
// or that something lies in, lumpy rims, side windows with corners, a plate written in blocks.
#include <stdio.h>
#include <stdlib.h>
#include "over/over.h"
#include "vehicle/craft.h"
#include "vehicle/fly.h"
#include "vehicle/parts.h"
#include "vehicle/vehicle.h"

static uint64_t sum = 0;
static size_t bad = 0, tris = 0;
static void add_up(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 0x100000001B3u; }
/// Every other triangle, or as many as are wanted of them.
static bool halved(void *of, Mem *mem, const Mesh *m, size_t want, Mesh *out) {
    if (!of) return false;
    Flags keep = {0};
    SIZED(mem, keep, faces_of(m));
    for (size_t i = 0; i < keep.n; i++) AT(keep, i) = i < want;
    *out = mesh_keep(mem, m, keep);
    return true;
}
static RLayers made(void *of, Mem *mem, const char *name, const VehicleLook *l) {
    (void)of;
    RLayers v = {0};
    if (l->scale > 0. && strcmp(name, "rope")) PUSH(mem, v, ((RLayer){.fill = l->wear, .like = {true, recipe_words(name)}}));
    return v;
}
static int grain(const char *name) { return !strcmp(name, "none") ? 0 : !strcmp(name, "rust") ? 7 : -1; }

static void told_of(Text kind, RVehicleState state, uint64_t seed, uint32_t many, bool thin) {
    Mem m;
    mem_open(&m);
    RVehicleSpec s = {.kind = kind, .wrecked = state == VEHICLE_STATE_WRECKED, .seed = seed, .tris = many, .look = {.state = state, .pixels = 1024}};
    RSpan span = {.file = recipe_words("a.star"), .line = 1, .col = 2};
    static D3 way[] = {{{0., 0., 0.}}, {{0., 6., 0.}}, {{0.5, 12., 0.2}}};
    if (kind.n >= 5 && !memcmp(kind.p, "rails", 5)) s.way = (D3s){.p = way, .n = 3, .cap = 3};
    Craft *b = vehicle_built(&m, &s);
    for (size_t i = 0; i <= vehicle_parts(b); i++) {
        Mesh mesh = {0};
        const char *wrong = vehicle_mesh(&m, b, i, halved, thin ? &m : NULL, &mesh);
        if (wrong) { if (i < vehicle_parts(b) && vehicle_part(b, i, kind, state).tris) bad++; continue; }
        if (mesh_wrong(&mesh)) { bad++; continue; }
        const Shell *of = &AT(b->parts, i)->s;
        for (size_t k = 0; k < of->p.n; k++) for (int c = 0; c < 3; c++) if (!isfinite(AT(of->p, k).c[c]) || !isfinite(AT(of->n, k).c[c])) bad++;
        tris += faces_of(&mesh);
        add_up(mesh.at.p, mesh.at.n * sizeof(V3));
        VehiclePart p = vehicle_part(b, i, kind, state);
        add_up(p.mat, strlen(p.mat));
    }
    RClipRecipes clips = vehicle_clips(&m, b, kind, span);
    VehicleMats mats = {NULL, made, grain};
    RTexture t = vehicle_texture(&m, b, &s, span, &mats);
    Text said = recipe_debug(&m, recipe_way_RClipRecipes(), &clips), paint = recipe_debug(&m, recipe_way_RTexture(), &t);
    add_up(said.p, said.n);
    add_up(paint.p, paint.n);
    // A recipe of one asset that is this, moved, and one that is not.
    RSolid is = {.is = SOLID_MODEL}, moved = {.is = SOLID_MOVED};
    ROp op = {.is = OP_VEHICLE, .vehicle = {.of = s, .part = 1}};
    is.model = &op;
    moved.moved.of = (RShape){.is = SHAPE_SOLID, .solid = &is};
    RPart part = {.shape = {.is = SHAPE_SOLID, .solid = &moved}, .span = span};
    RAssetRecipe assets[2] = {{.parts = {&part, 1, 1}}, {.parts = {0}}};
    RRecipe r = {.assets = {assets, 2, 2}};
    RStuffs all = {0};
    vehicle_settle(&m, &r, &all, &mats);
    if (!assets[0].texture || assets[1].texture || all.n < 2) bad++;
    Text stuffs = recipe_debug(&m, recipe_way_RStuffs(), &all);
    add_up(stuffs.p, stuffs.n);
    mem_close(&m);
}
// ---- shut
static size_t bone_at(const Craft *b, const char *n) { for (size_t i = 0; n && i < b->bones.n; i++) if (!strcmp(AT(b->bones, i).name, n)) return i; return NO_BONE; }
const char *solid_fewer(Mem *mem, const Mesh *m, size_t tris, float error, Mesh *out);   // solid/solid.h and recipe/ both have a SHAPE_BOX
static bool fewest(void *of, Mem *mem, const Mesh *a, size_t n, Mesh *out) { (void)of; return !solid_fewer(mem, a, n, 0.f, out); }
static bool flying(Mem *m, const Craft *b, Text kind) {
    RClipRecipes clips = vehicle_clips(m, b, kind, (RSpan){0});
    EACH(RClipRecipe, r, clips) if (r.name.n == 3 && !memcmp(r.name.p, "fly", 3) && !recipe_is(kind, "spaceship")) return true;
    return false;
}
static void is_shut(Text kind, bool wrecked) {
    Mem mem, *m = &mem;
    mem_open(m);
    RVehicleSpec s = {.kind = kind, .wrecked = wrecked, .seed = 3, .tris = 150000};
    // The wreck of what flies is looked at as thinned as it is made: its skin's two sides came through each other once.
    bool thinned = wrecked && flying(m, vehicle_drawn(m, kind, 2.), kind);
    if (thinned) s.tris = vehicle_usual(kind);
    Craft *b = vehicle_built(m, &s);
    Figure f = {.name = "it"};
    EACH(VehicleBone, x, b->bones) {
        size_t up = bone_at(b, x.parent);
        D3 p = up == NO_BONE ? x.at : dsub(x.at, AT(b->bones, up).at);
        PUSH(m, f.joints, ((Joint){x.name, up, trs_at(v3((float)p.c[0], (float)p.c[1], (float)p.c[2]))}));
    }
    V3s at = {0};
    Tris all = {0};
    Ids mat = {0};
    for (size_t i = 0; i < b->parts.n; i++) {
        const Part *part = AT(b->parts, i);
        uint32_t first = (uint32_t)at.n;
        PUSH(m, f.mats, craft_stuff(part->of));
        Mesh thin = {0};
        if (thinned && !vehicle_mesh(m, b, i, fewest, NULL, &thin)) {
            thin = mesh_triangulate(m, &thin);
            EACH(V3, p, thin.at) { PUSH(m, at, p); PUSH(m, f.skin, ((Hang){.c = {{(uint16_t)bone_at(b, part->bone), 1.f}}})); }
            for (size_t t = 0; t + 2 < thin.corners.n; t += 3) { PUSH(m, all, ((Tri){{AT(thin.corners, t) + first, AT(thin.corners, t + 1) + first, AT(thin.corners, t + 2) + first}})); PUSH(m, mat, (uint32_t)i); }
            continue;
        }
        EACH(D3, p, part->s.p) {
            PUSH(m, at, v3((float)p.c[0], (float)p.c[1], (float)p.c[2]));
            PUSH(m, f.skin, ((Hang){.c = {{(uint16_t)bone_at(b, part->bone), 1.f}}}));
        }
        EACH(Tri, t, part->s.t) { PUSH(m, all, ((Tri){{t.v[0] + first, t.v[1] + first, t.v[2] + first}})); PUSH(m, mat, (uint32_t)i); }
    }
    f.mesh = mesh_of_tris(m, at, all);
    Data d = {.kind = OF_U32, .u32 = mat};
    mesh_set(m, &f.mesh, "mat", BY_FACE, &d);
    RClipRecipes clips = vehicle_clips(m, b, kind, (RSpan){0});
    if (!wrecked) EACH(RClipRecipe, r, clips) {
        Clip c = {.name = rig_words(m, "%.*s", (int)r.name.n, r.name.p), .fps = 2.f};
        for (double t = 0.; t < r.seconds.v + 0.25; t += 0.5) {
            Pose p = {0};
            EACH(Joint, j, f.joints) PUSH(m, p, j.rest);
            for (size_t i = 0; i < r.acts.n; i++) {
                const RKeyAts keys = r.acts.p[i].a.key.keys;
                size_t j = bone_at(b, rig_words(m, "%.*s", (int)r.acts.p[i].a.key.bone.n, r.acts.p[i].a.key.bone.p)), z = 0;
                while (z + 1 < keys.n && keys.p[z + 1].t <= t) z++;
                RKeyAt u = keys.p[z], v = keys.p[z + 1 < keys.n ? z + 1 : z];
                double w = v.t > u.t ? within((t - u.t) / (v.t - u.t), 0., 1.) : 0.;
                Trs *to = &AT(p, j);
                if (u.rot.is) to->r = quat_norm(quat_slerp(quat_euler(u.rot.v), quat_euler(v.rot.v), (float)w));
                if (u.at.is) for (int k = 0; k < 3; k++) to->t.c[k] += (float)mix(u.at.v.c[k], v.at.v.c[k], w);
            }
            PUSH(m, c.frames, p);
        }
        PUSH(m, f.clips, c);
    }
    BrokenWhole w = broken_whole(m, &f, 4);
    for (size_t c = 0; c <= f.clips.n; c++) {
        const Clip *clip = c ? &AT(f.clips, c - 1) : NULL;
        BrokenSpots spots = broken_check(m, &w, clip, 4);
        EACH(BrokenSpot, x, spots) {
            RigFinding o = broken_finding(m, &w, &x, clip, 1);
            if (!o.error) continue;
            bad++;
            printf("%.*s%s, %s: %s\n", (int)kind.n, kind.p, wrecked ? " wrecked" : "", clip ? clip->name : "standing", o.message);
        }
    }
    tris += all.n;
    mem_close(m);
}
// ---- right
static bool begins(Text s, const char *with) { return s.n >= strlen(with) && !memcmp(s.p, with, strlen(with)); }
#define WRONG(...) do { bad++; printf(__VA_ARGS__); putchar('\n'); } while (0)
static void is_right(Text kind) {
    Mem mem, *m = &mem;
    mem_open(m);
    const char *say = rig_words(m, "%.*s", (int)kind.n, kind.p);
    // Of what flies no face lies turned over against the next one: such a model is refused in a level.
    Craft *drawn = vehicle_drawn(m, kind, 1.);
    size_t turned = flying(m, drawn, kind) ? fly_sewn(drawn) : 0;
    if (turned) WRONG("%s: %zu faces lie turned over", say, turned);
    VehicleMats mats = {NULL, made, grain};
    for (int dirty = 0; dirty < 2; dirty++) {
        RVehicleSpec s = {.kind = kind, .seed = 5, .tris = 24000, .look = {.state = dirty ? VEHICLE_STATE_DIRTY : VEHICLE_STATE_CLEAN, .pixels = 1024}};
        RTexture t = vehicle_texture(m, vehicle_built(m, &s), &s, (RSpan){0}, &mats);
        // A dirty car or pickup is a few years old: its paint does not rust either.
        bool young = !strcmp(say, "car") || !strcmp(say, "pickup");
        EACH(RTextMat, x, t.mats) if (!dirty || (young && begins(x.a, "OldPaint"))) EACH(RLayer, l, x.b.layers) if (l.grain.is && l.grain.v.a == 7) { WRONG("%s: rust on its %.*s", say, (int)x.a.n, x.a.p); break; }
    }
    Craft *b = vehicle_drawn(m, kind, 1.);
    RClipRecipes clips = vehicle_clips(m, b, kind, (RSpan){0});
    EACH(RClipRecipe, r, clips) {
        double left = 0., right = 0.;
        for (size_t i = 0; i < r.acts.n; i++) {
            const RAct *act = &r.acts.p[i].a;
            if (!begins(act->key.bone, "hub_")) continue;
            for (size_t j = 0; j < act->key.keys.n; j++) {
                RKeyAt k = act->key.keys.p[j];
                if (begins(r.name, "drive") && k.at.is && k.at.v.c[2] < 0.) { WRONG("%s: %.*s goes %.0f mm into the road", say, (int)act->key.bone.n, act->key.bone.p, k.at.v.c[2] * -1e3); break; }
                if (begins(r.name, "steer") && j == 1 && begins(act->key.bone, "hub_front_l")) left = k.rot.v.c[2];
                if (begins(r.name, "steer") && j == 1 && begins(act->key.bone, "hub_front_r")) right = k.rot.v.c[2];
            }
        }
        if (left != right || left != 0.) if (!(left > 0. && right > 0. && left > right + 1.)) WRONG("%s: its front wheels steer by %.0f and %.0f degrees", say, left, right);
    }
    // Nothing of the body lies in a tyre, straight or turned.
    EACH(VehicleBone, w, b->bones) if (!strncmp(w.name, "wheel_", 6) && strcmp(say, "motorbike")) {
        double r = 0., wide = 0.;
        EACH(PartAt, p, b->parts) if (p->of == RUBBER && !strcmp(p->bone, w.name)) EACH(D3, q, p->s.p) {
            r = most(r, hypot(q.c[1] - w.at.c[1], q.c[2] - w.at.c[2]));
            if (fabs(q.c[0]) > fabs(w.at.c[0])) wide = most(wide, fabs(q.c[0] - w.at.c[0]));
        }
        size_t in = 0;
        D3 one = {0};
        const char *whose = "";
        EACH(PartAt, p, b->parts) if (p->of != RUBBER && (!strcmp(p->bone, "cab") || !strcmp(p->bone, "chassis") || !strcmp(p->bone, "hull"))) EACH(Tri, t, p->s.t) {
            D3 q = dmul(dadd(dadd(AT(p->s.p, t.v[0]), AT(p->s.p, t.v[1])), AT(p->s.p, t.v[2])), 1. / 3.);
            D3 d = dsub(q, w.at);
            bool lies = false;
            for (int turned = -1; turned <= 1; turned++) {
                double by = strncmp(w.name, "wheel_front", 11) || !strcmp(say, "armoured") ? 0. : radians(28. * turned);
                double from = hypot(d.c[1] * cos(by) - d.c[0] * sin(by), d.c[2]);
                lies |= from < r * 0.96 && from > r * 0.62 && fabs(d.c[0] * cos(by) + d.c[1] * sin(by)) < wide * 0.9;
            }
            if (lies) { in++; one = q; whose = craft_stuff(p->of); }
        }
        if (in) WRONG("%s: %zu triangles in the tyre of %s, one of %s at (%.2f, %.2f, %.2f)", say, in, w.name, whose, one.c[0], one.c[1], one.c[2]);
    }
    // A side window has the corners it is meant to have, and between them it is a curve.
    EACH(PartAt, p, b->parts) if (p->of == GLASS && !strncmp(p->bone, "door_", 5)) {
        size_t kinks = 0;
        for (size_t i = 0; i < p->s.t.n; i++) for (int k = 0; k < 3; k++) {
            uint32_t a = AT(p->s.t, i).v[k], c = AT(p->s.t, i).v[(k + 1) % 3], next = a;
            bool rim = true;
            EACH(Tri, t, p->s.t) for (int j = 0; j < 3; j++) if (t.v[j] == c && t.v[(j + 1) % 3] == a) rim = false;
            if (!rim) continue;
            EACH(Tri, t, p->s.t) for (int j = 0; j < 3; j++) if (t.v[j] == c) {
                bool twin = false;
                EACH(Tri, u, p->s.t) for (int h = 0; h < 3; h++) if (u.v[h] == t.v[(j + 1) % 3] && u.v[(h + 1) % 3] == c) twin = true;
                if (!twin) next = t.v[(j + 1) % 3];
            }
            double turn = degrees(acos(within(ddot(dunit(dsub(AT(p->s.p, c), AT(p->s.p, a))), dunit(dsub(AT(p->s.p, next), AT(p->s.p, c)))), -1., 1.)));
            if (turn > 15. && turn < 50. && dlen(dsub(AT(p->s.p, c), AT(p->s.p, a))) > 0.05 && dlen(dsub(AT(p->s.p, next), AT(p->s.p, c))) > 0.05) kinks++;
        }
        if (kinks) WRONG("%s: %zu kinks in the outline of a side window", say, kinks);
    }
    mem_close(m);
}
/// A prop of few triangles: its number plate is still read, and no face is shaded round to a bevel that went.
static void few_right(Mem *m) {
    RVehicleSpec s = {.kind = recipe_words("car"), .tris = 12000};
    Craft *b = vehicle_built(m, &s);
    size_t kept = 0, lost = 0;
    double all = 0., off = 0.;
    for (size_t i = 0; i < vehicle_parts(b); i++) {
        Mesh o = {0};
        if (vehicle_mesh(m, b, i, fewest, NULL, &o)) continue;
        const Part *p = AT(b->parts, i);
        EACH(uint32_t, t, p->kept) {
            const D3 d = AT(p->s.p, AT(p->s.t, t).v[0]);
            const V3 at = v3((float)d.c[0], (float)d.c[1], (float)d.c[2]);
            bool there = false;
            for (size_t k = 0; k < o.at.n && !there; k++) there = len(sub(AT(o.at, k), at)) < 3e-4f;
            kept++;
            lost += !there;
        }
        const Layer *soft = mesh_layer(&o, "soft"), *n = mesh_layer(&o, "normal");
        for (size_t f = 0; soft && n && f < faces_of(&o); f++) {
            const uint32_t *v = &AT(o.corners, AT(o.from, f));
            const V3 w = cross(sub(AT(o.at, v[1]), AT(o.at, v[0])), sub(AT(o.at, v[2]), AT(o.at, v[0])));
            const double area = (double)len(w);
            bool bad_ = false;
            for (int k = 0; k < 3; k++) bad_ |= dot(w, AT(n->data.v3, v[k])) < 0.5f * len(w);
            all += area;
            if (bad_ && AT(soft->data.f32, f) > 0.f) off += area;
        }
    }
    if (kept < 300 || lost) WRONG("a car of 12000 triangles: %zu of %zu of its plates' letters are lost", lost, kept);
    if (off > all * 0.002) WRONG("a car of 12000 triangles: %.1f %% of it is shaded round to where a bevel was", off / all * 100.);
}
static void parts_right(void) {
    Mem mem, *m = &mem;
    mem_open(m);
    // Round a wheel, all that lies as far out and as deep faces the same way.
    FOR(Rim, kind, RIM_STEEL, RIM_TRUCK) {
        Craft b = craft_new(m, 1.);
        craft_bone(&b, "hub_x", "root", d3(0., 0., 0.4), d3(0., 0., 1.));
        craft_bone(&b, "wheel_x", "hub_x", d3(0., 0., 0.4), d3(1., 0., 0.));
        gear_wheel(&b, "x", d3(0., 0., 0.4), (Wheel){.r = 0.4, .wide = 0.26, .rim = 0.22, .tread = TREAD_ROUGH, .kind = kind}, false);
        double lo[200], hi[200], worst = 0.;
        int lumps = 0;
        for (int i = 0; i < 200; i++) { lo[i] = 2.; hi[i] = -2.; }
        Shell *s = craft_on(&b, "wheel_x", METAL);
        EACH(Tri, t, s->t) {
            D3 p = AT(s->p, t.v[0]), w = dunit(dcross(dsub(AT(s->p, t.v[1]), p), dsub(AT(s->p, t.v[2]), p))), n = AT(s->n, t.v[0]);
            size_t out = place(hypot(p.c[1], p.c[2] - 0.4) * 500.);
            if (dlen(n) < 0.5 || out >= 200 || w.c[0] < 0.3) continue;
            lo[out] = least(lo[out], n.c[0]); hi[out] = most(hi[out], n.c[0]);
        }
        for (int i = 60; i < 90; i++) if (hi[i] - lo[i] > 0.12) { lumps++; worst = most(worst, hi[i] - lo[i]); }
        // A crease that runs round it is two rows of them at the most.
        if (lumps > 2) WRONG("a rim is lumpy: in %d rows round it what lies equally far out faces ways %.2f apart", lumps, worst);
    }
    // A plate's letters are round where letters are: their sides face more ways than four.
    Craft b = craft_new(m, 1.);
    craft_bone(&b, "chassis", "root", d3(0., 0., 0.), d3(0., 0., 1.));
    car_plate(&b, "chassis", d3(0., 0., 0.), d3(0., -1., 0.), 1.);
    unsigned ways = 0;
    Shell *s = craft_on(&b, "chassis", TRIM);
    EACH(Tri, t, s->t) {
        D3 p = AT(s->p, t.v[0]), w = dcross(dsub(AT(s->p, t.v[1]), p), dsub(AT(s->p, t.v[2]), p));
        if (dlen(w) < 1e-8 || p.c[1] > -0.007) continue;
        w = dunit(w);
        if (fabs(w.c[1]) < 0.2) ways |= 1u << place((atan2(w.c[2], w.c[0]) + PI) / TAU * 23.99);
    }
    if (__builtin_popcount(ways) < 12) WRONG("a plate's letters are blocks: their sides face %d ways", __builtin_popcount(ways));
    mem_close(m);
}
#include "vehicle/test_roll.h"
int main(int n, char **words) {
    // A run's words come as one.
    char *w = n > 1 ? words[1] : (char[]){"rowboat"};
    if (!strcmp(w, "spoilt")) {
        told_of(recipe_words("no such"), VEHICLE_STATE_WRECKED, UINT64_MAX, 0, false);
        told_of((Text){NULL, 0}, VEHICLE_STATE_DIRTY, 0, UINT32_MAX, true);
        told_of(recipe_words("rowboat"), VEHICLE_STATE_WRECKED, 1u << 31, UINT32_MAX, true);
        Mem m;
        mem_open(&m);
        Craft *b = vehicle_drawn(&m, recipe_words("rowboat"), 1.);
        Mesh out;
        if (!vehicle_mesh(&m, b, SIZE_MAX, halved, NULL, &out) || vehicle_kind(recipe_words("")) || !vehicle_kind(recipe_words("lorry"))) bad++;
        // Drawn far coarser and finer than it ever is.
        for (double coarse = 0.3; coarse < 40.; coarse *= 5.) for (int i = 0; i < 2; i++) tris += craft_tris(vehicle_drawn(&m, recipe_words(i ? "motorbike" : "car"), coarse));
        mem_close(&m);
    } else if (!strcmp(w, "shut")) for (int i = 2; i < n; i++) { is_shut(recipe_words(words[i]), false); is_shut(recipe_words(words[i]), true); }
    else if (!strcmp(w, "rolls")) rolls();
    else if (!strcmp(w, "lie")) rails_lie();
    else if (!strcmp(w, "right")) { parts_right(); { Mem m; mem_open(&m); few_right(&m); mem_close(&m); } for (int i = 2; i < n; i++) is_right(recipe_words(words[i])); }
    else for (int i = 1; i < n; i++) {
        told_of(recipe_words(words[i]), VEHICLE_STATE_CLEAN, 1, 24000, true);
        told_of(recipe_words(words[i]), VEHICLE_STATE_DIRTY, 5, 9000, false);
        told_of(recipe_words(words[i]), VEHICLE_STATE_WRECKED, 3, 20000, true);
    }
    printf("%zu triangles, %zu bad, %016llx\n", tris, bad, (unsigned long long)sum);
    return bad != 0;
}
