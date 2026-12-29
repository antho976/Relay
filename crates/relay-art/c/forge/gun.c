// Guns put together: which pieces are of one stuff, and the mesh they come to.
#include "forge/gun.h"
#include "solid/in.h"

const char *const GUN_MATS[18] = {"Steel", "Bright", "Polymer", "Wood", "Rubber", "Ivory", "Brass", "Glass", "Mark", "Dot", "Glow", "Dark", "Shell", "Strap", "Grip", "Barrel", "Gear", "Alloy"};

const char *gun_hand(const Gun *g) { return like(g->grip, "rubber") ? "Rubber" : like(g->grip, "wood") ? "Wood" : like(g->grip, "ivory") ? "Ivory" : "Polymer"; }

Bench gun_bench(Mem *m, const Gun *g, const GunWriter *by, D3 *hold) {
    static const struct { const char *kind; Mounts (*make)(const Gun *g, Bench *b); } KINDS[] = {{"revolver", gun_revolver}, {"western", gun_western}, {"flintlock", gun_flintlock}, {"rifle", gun_rifle},
        {"shotgun", gun_shotgun}, {"pump", gun_pump}, {"smg", gun_smg}, {"sniper", gun_sniper}, {"scifi", gun_scifi}};
    Bench b = {.m = m, .by = by, .fine = bench_fine(g->detail)};
    Mounts (*make)(const Gun *, Bench *) = gun_pistol;
    for (size_t i = 0; i < COUNT(KINDS); i++) if (like(g->kind, KINDS[i].kind)) make = KINDS[i].make;
    bench_joint(&b, "gun", "", Q(0., 0., 0.));
    Mounts on = make(g, &b);
    gun_points(&on, &b);
    const size_t was[2] = {b.pieces.n, b.boxes.n};
    gun_fit(g, &on, &b);
    if (g->only && like(g->only, GUN_FITTING)) {
        // What goes on a gun and not the gun, its origin where a gun has it.
        static const char *const AT_[][2] = {{"scope", "mount_sight"}, {"reddot", "mount_sight"}, {"silencer", "mount_muzzle"}, {"foregrip", "mount_under"}, {"bipod", "mount_under"}, {"torch", "mount_side"}};
        size_t n = 0;
        for (size_t i = was[0]; i < b.pieces.n; i++) { b.pieces.p[i].bone = GUN_FITTING; b.pieces.p[n++] = b.pieces.p[i]; }
        b.pieces.n = n;
        n = 0;
        for (size_t i = was[1]; i < b.boxes.n; i++) b.boxes.p[n++] = b.boxes.p[i];
        b.boxes.n = n;
        for (size_t i = 0; i < COUNT(AT_); i++) if (gun_has(g, AT_[i][0])) for (size_t k = 0; k < b.points.n; k++) if (like(b.points.p[k].name, AT_[i][1])) on.hold = b.points.p[k].at;
        b.joints.n = 1; b.points.n = 0;
        AT(b.joints, 0).name = GUN_FITTING;
    }
    // Where the hand closes on it is of its own, painted with something to hold by.
    for (size_t i = 0; i < b.pieces.n; i++) if (b.pieces.p[i].used >= 0.8f && like(b.pieces.p[i].mat, gun_hand(g))) b.pieces.p[i].mat = "Grip";
    AT(b.joints, 0).at = on.hold;
    *hold = on.hold;
    return b;
}

GunFrame gun_frame(Mem *m, const Gun *g) { D3 hold; Bench b = gun_bench(m, g, NULL, &hold); return (GunFrame){b.joints, b.points, b.boxes, hold}; }

GunStuffs gun_stuffs(Mem *m, const Gun *g) {
    D3 hold; Bench b = gun_bench(m, g, NULL, &hold); GunStuffs out = {0};
    for (size_t j = 0; j < b.joints.n; j++) {
        const char *name = b.joints.p[j].name;
        if (g->only && !like(g->only, name)) continue;
        for (size_t k = 0; k < COUNT(GUN_MATS); k++) for (size_t i = 0; i < b.pieces.n; i++) if (like(b.pieces.p[i].bone, name) && like(b.pieces.p[i].mat, GUN_MATS[k])) { PUSH(m, out, (GunStuff){name, GUN_MATS[k]}); break; }
    }
    return out;
}

/// How a triangle looks, as long as it is large: in doubles from its points.
static D3 way_of(V3s p, Tri t) { D3 a = wide(AT(p, t.v[0])), b = wide(AT(p, t.v[1])), c = wide(AT(p, t.v[2])); return dcross(dsub(b, a), dsub(c, a)); }
static bool thin(V3s p, Tri t) { return dlen(way_of(p, t)) < 2.2e-10; }
/// Cuts leave a few triangles as thin as a hair, three points on one line. The one beside each is turned with it, so both have an area,
/// and no seam opens: the same points, the same outline.
static void flat_out(Mesh *o) {
    V3s p = o->at; size_t n = o->corners.n / 3; Tri *t = (Tri *)(void *)o->corners.p; bool any = false;
    for (size_t i = 0; i < n && !any; i++) any = thin(p, t[i]);
    for (int round = 0; round < 4 && any; round++) {
        bool turned = false;
        for (size_t i = 0; i < n; i++) {
            if (!thin(p, t[i])) continue;
            // Its longest side, and who else has it, the other way round.
            size_t k = 0, j = 0; double longest = 0.; uint32_t far = 0; bool found = false;
            for (size_t e = 0; e < 3; e++) { double l = dlen(dsub(wide(AT(p, t[i].v[e])), wide(AT(p, t[i].v[(e + 1) % 3])))); if (!e || !(l < longest)) { longest = l; k = e; } }
            uint32_t a = t[i].v[k], b = t[i].v[(k + 1) % 3], mid = t[i].v[(k + 2) % 3];
            for (size_t x = 0; x < n && !found; x++) for (size_t e = 0; e < 3; e++) if (t[x].v[e] == b && t[x].v[(e + 1) % 3] == a) { found = true; j = x; far = t[x].v[(e + 2) % 3]; break; }
            if (!found) continue;
            Tri one = {{mid, a, far}}, two = {{b, mid, far}}; D3 was = way_of(p, t[j]);
            // Not where two others share that line already.
            bool there = false;
            for (size_t x = 0; x < n && !there; x++) for (size_t e = 0; e < 3; e++) { uint32_t c = t[x].v[e], d = t[x].v[(e + 1) % 3]; there |= (c == mid && d == far) || (c == far && d == mid); }
            if (there || thin(p, one) || thin(p, two) || !(ddot(way_of(p, one), was) > 0.) || !(ddot(way_of(p, two), was) > 0.)) continue;
            t[i] = one; t[j] = two; turned = true;
        }
        if (!turned) break;
    }
}

typedef struct { Mem *m; const GunPiece *const *mine; const char *kind; Xf to; Mesh *made; Why *bad; } Making;
static void make_some(void *of, size_t from, size_t to) {
    Making *k = of;
    for (size_t i = from; i < to; i++) {
        const GunPiece *p = k->mine[i]; Mem own; Mesh raw = {0}; Makers by = {.threads = 1};
        mem_open(&own);
        Why why = shape_mesh(&own, &p->shape, &by, &raw);
        if (why) k->bad[i] = solid_why(k->m, "a %s part of a %s: %s", p->mat, k->kind, why);
        else {
            Mesh sewn = mesh_weld(&own, &raw, 1e-7f, 1), o = mesh_triangulate(k->m, &sewn);
            mesh_move(k->m, &o, &k->to);
            flat_out(&o);
            // On every piece, since joined ones keep only what all have.
            Data used = {.kind = OF_F32}; size_t n = 0;
            SIZED(k->m, used.f32, o.at.n); FILL(used.f32, p->used);
            (void)mesh_set(k->m, &o, "mark:use", BY_POINT, &used);
            for (size_t l = 0; l < o.layers.n; l++) if (!like(o.layers.p[l].name, "inner")) o.layers.p[n++] = o.layers.p[l];
            o.layers.n = n;
            k->made[i] = o;
        }
        mem_close(&own);
    }
}

LIST(const GunPiece *, Mine);
LIST(Mesh, Made);
LIST(Why, Bad);
Why gun_make(Mem *m, const Gun *g, const char *mat, const GunWriter *by, unsigned threads, Mesh *out) {
    D3 hold; Bench b = gun_bench(m, g, by, &hold); Mine mine = {0};
    for (size_t i = 0; i < b.pieces.n; i++) if (like(b.pieces.p[i].mat, mat) && (!g->only || like(g->only, b.pieces.p[i].bone))) PUSH(m, mine, &b.pieces.p[i]);
    if (!mine.n) return "there is nothing of it in that stuff";
    Made made = {0}; Bad bad = {0};
    SIZED(m, made, mine.n); SIZED(m, bad, mine.n);
    Making k = {m, mine.p, g->kind, gun_into(hold), made.p, bad.p};
    share(mine.n, 1, threads, make_some, &k);
    for (size_t i = 0; i < bad.n; i++) if (bad.p[i]) return bad.p[i];
    Mesh all = {0};
    for (size_t i = 0; i < made.n; i++) mesh_add(m, &all, &made.p[i]);
    solid_box_uv(m, &all, 1, 1., P(0., 0.));
    *out = all;
    return NULL;
}

const char *gun_like(const Gun *g, const char *mat) {
    static const char *const AS[][2] = {{"Steel", "steel"}, {"Bright", "steel"}, {"Barrel", "steel"}, {"Alloy", "steel"}, {"Wood", "wood"}, {"Rubber", "ink"}, {"Dark", "ink"}, {"Gear", "ink"}, {"Ivory", "enamel"}, {"Mark", "enamel"},
        {"Brass", "brass"}, {"Glass", "optic"}, {"Dot", "ember"}, {"Glow", "neon"}, {"Strap", "linen"}, {"Shell", "leather"}};
    const char *of = like(mat, "Grip") ? gun_hand(g) : mat;
    for (size_t i = 0; i < COUNT(AS); i++) if (like(of, AS[i][0])) return AS[i][1];
    return "bakelite";
}
