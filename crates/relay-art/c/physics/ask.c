// src/physics/ask.rs in C: what a thing weighs and whether it stands, `art_query {"physics": asset}`; and art_spec("physics").
#include "physics/work.h"

D2s phys_round_floor(Mem *m, D2s p) {
    Keyeds key = {0}, spare = {0}; D2s s = {0}, out = {0};
    // By Y, then by X with those of one X left as they are.
    for (size_t i = 0; i < p.n; i++) PUSH(m, key, (Keyed){dkey(p.p[i].c[1]), (uint32_t)i});
    sort_keyed(m, &key, &spare, 1);
    for (size_t i = 0; i < key.n; i++) key.p[i].key = dkey(AT(p, key.p[i].v).c[0]);
    sort_keyed(m, &key, &spare, 1);
    for (size_t i = 0; i < key.n; i++) { D2 q = p.p[key.p[i].v]; if (!s.n || !(hypot(q.c[0] - s.p[s.n - 1].c[0], q.c[1] - s.p[s.n - 1].c[1]) < 1e-6)) PUSH(m, s, q); }
    if (s.n < 3) return s;
    for (int pass = 0; pass < 2; pass++) {
        size_t from = out.n;
        for (size_t i = 0; i < s.n; i++) {
            D2 q = s.p[pass ? s.n - 1 - i : i];
            while (out.n >= from + 2) {
                D2 o = out.p[out.n - 2], a = out.p[out.n - 1];
                if (!((a.c[0] - o.c[0]) * (q.c[1] - o.c[1]) - (a.c[1] - o.c[1]) * (q.c[0] - o.c[0]) <= 1e-12)) break;
                out.n--;
            }
            PUSH(m, out, q);
        }
        out.n--;
    }
    return out;
}
Json phys_thing(Mem *mem, const PhAsset *a, const PhMade *made, unsigned threads) {
    Mem own_, *m = &own_; mem_open(m);
    const PhThing *t = thing_of(m, a, made, threads); D3 c = t->heft.at, lo = t->lo, hi = t->hi; double high = c.c[2] - lo.c[2]; D2s feet = {0};
    // What touches the floor: all within 2 mm of the lowest.
    for (size_t s = 0; s < t->shapes.n; s++) for (size_t i = 0; i < t->shapes.p[s].p.n; i++) { D3 p = t->shapes.p[s].p.p[i]; if (p.c[2] - t->shapes.p[s].r < lo.c[2] + 0.002) PUSH(m, feet, ((D2){{p.c[0], p.c[1]}})); }
    D2s hull = phys_round_floor(m, feet); bool has = false; double least_ = 0.; D2 way = {{0., 0.}};
    // The edge it goes over most readily.
    if (hull.n > 2) for (size_t i = 0; i < hull.n; i++) {
        D2 p = hull.p[i], q = hull.p[(i + 1) % hull.n]; double l = hypot(q.c[0] - p.c[0], q.c[1] - p.c[1]);
        D2 out = {{(q.c[1] - p.c[1]) / l, -(q.c[0] - p.c[0]) / l}}; double d = (p.c[0] - c.c[0]) * out.c[0] + (p.c[1] - c.c[1]) * out.c[1];
        if (!has || d < least_) { has = true; least_ = d; way = out; }
    }
    World w = phworld_new(m, threads); size_t i = phworld_add(&w, thing_body(m, t, "it", (DPose){DUP(-lo.c[2] + PH_SKIN), DQ_STILL})); DPose was = w.bodies.p[i].at;
    bool quiet = phworld_settle(&w, 6.); DPose is = AT(w.bodies, i).at; D3 d = dsub(is.x, was.x);
    double lean = in_degrees(dlen(dq_log(dq_mul(is.q, dq_inv(was.q))))), went = hypot(d.c[0], d.c[1]), mass = t->heft.mass; bool stands = quiet && lean < 5. && went < 0.02;
    JsonOut o = json_out(mem, false);
    json_open(&o, '{');
    put_real(&o, "mass_kg", phys_round(mass, mass < 1. ? 1e4 : 100.));
    put_text(&o, "made_of", t->stuff.name);
    put_d3(&o, "centre", d3(phys_round(c.c[0], 1e3), phys_round(c.c[1], 1e3), phys_round(c.c[2], 1e3)));
    put_bool(&o, "stands", stands);
    put_whole(&o, "shapes", t->shapes.n);
    double weight = mass * 9.81;
    if (has && stands) {
        double grip = sqrt(0.6 * t->stuff.friction), over = weight * most(least_, 0.) / most(hi.c[2] - lo.c[2], 1e-6);
        put_real(&o, "tips_at_deg", phys_round(in_degrees(atan2(most(least_, 0.), high)), 10.));
        json_key(&o, "tips_toward"); json_open(&o, '['); json_real(&o, phys_round(way.c[0], 100.)); json_real(&o, phys_round(way.c[1], 100.)); json_close(&o, ']');
        // Pushed level at its top, towards that side.
        put_real(&o, "push_over_n", phys_round(over, 10.));
        put_real(&o, "slides_at_n", phys_round(weight * grip, 10.));
        put_text(&o, "pushed_at_top", over < weight * grip ? "tips" : "slides");
    }
    if (!stands) {
        D3 rot = dq_degrees(is.q);
        json_key(&o, "ends"); json_open(&o, '{');
        put_real(&o, "turned", phys_round(lean, 1.)); put_real(&o, "went_cm", phys_round(went * 100., 10.));
        put_d3(&o, "rot", d3(phys_round(rot.c[0], 10.), phys_round(rot.c[1], 10.), phys_round(rot.c[2], 10.)));
        if (quiet) put_real(&o, "after_s", phys_round(w.time, 10.)); else put_text(&o, "after_s", "rolls on");
        json_close(&o, '}');
        put_text(&o, "fix", "a wider or lower foot, or place it as it falls: physics.drop()");
    }
    if (t->unknown.n) { json_key(&o, "unknown"); json_open(&o, '['); for (size_t u = 0; u < t->unknown.n; u++) json_say(&o, t->unknown.p[u]); json_close(&o, ']'); }
    json_close(&o, '}');
    mem_close(m);
    return written(mem, &o);
}

const char phys_SPEC[] =
    "Things that weigh what they are made of. Mass comes from volume and material name (steel, gold, oak, stone,\n"
    "brick, glass, wax, cloth, flesh, ..; WroughtIron and OakPlanks are understood); say made_of=\"oak\" or mass=3.2 when it is not.\n"
    "Metres, kilograms, seconds, newtons; +Z up.\n"
    "\n"
    "PLACED BY WEIGHT, into the level beside put(); what comes out touches and does not float:\n"
    "  physics.drop(asset, at=(x,y,z), rot=, push=(m/s))        let go of there, left where it comes to rest\n"
    "  physics.pile(asset or [assets], n=24, at=, on=table, wide=)     a heap: skulls, coins, sacks\n"
    "  physics.scatter(assets, n=12, at= or on=table, wide=2 or (x,y), tumble=False)     strewn, standing as they do\n"
    "  physics.settle([assets], push={crate: (2,0,0)})          what put() placed let go of; push= knocks some over first\n"
    "  all: seed=, floor=0 (None: no floor), mass=, made_of=. The build's \"physics\" says how it went.\n"
    "\n"
    "MOVED, AND MADE A CLIP: a figure of its own with a bone a body, exported like any other\n"
    "  s = physics.sim(\"Crate_Falls\", seconds=None, fps=30, floor=0, water=None, wind=(0,0,0))   no seconds: until all lies still\n"
    "  n = s.add(asset, at=, rot=, breaks=4, push=, spin=, start=0)     its name comes back. breaks: the m/s of a fall that breaks it,\n"
    "      into its shatter() pieces, or its own parts when it has none\n"
    "  s.ground(asset, at=)            does not move, met by its own triangles; in pictures, not in the file\n"
    "  s.push(n, (m/s), at=point, start=)   s.blast(at, speed=9, reach=3, start=.3)   s.thrust(n, (newtons), own=True, start=, end=)\n"
    "  s.hinge(n, at=, axis=\"z\", limits=(0,100), to=other, motor=(deg/s, Nm), snaps=newtons, until=seconds)\n"
    "  s.slide  s.ball  s.weld (same words)      s.rope(n, at_on_it, to_place, on=other, long=, link=.05 or rope=.01, mat=)\n"
    "  The manifest's clip has \"hits\" [{t, at, bone, on, stuff, speed, push}] for sounds and dust, and \"broke\".\n"
    "\n"
    "HANGING FROM A FIGURE: bones put in, at rest as it hangs, swung in every clip, off the body, loops closed. Before the clips or after.\n"
    "  f.chain(\"hand_r\", holds=censer, strands=3, long=.5)       a flail, a lantern, a censer; at= a bone or \"hand_r+0,0,-.05\"\n"
    "  f.chain(\"belt\", to=\"thigh_l\", long=.4, link=.02)          held at both ends; rope=.004 instead of links; link=an asset: beads\n"
    "  f.necklace(holds=pendant, long=.6)                        lies on the skin\n"
    "  holds_at=(x,y,z) where it is held (its top when left out), swing=.5 calmer, 2 wilder, spread=, bones=, mass=, mat=\n"
    "\n"
    "A BODY LET GO, in a clip, after what moves it; it goes on as it was going, and lies on the floor or on scene() things:\n"
    "  c.ragdoll(start=.5, push=(0, 2, .3), at=\"spine_03\", fade=.45)   push: how fast the blow has the body going, 1 a shove, 5 a horse\n"
    "      fade: how long its muscles last (over 1: it throws its arms out). The clip grows until it lies still.\n"
    "  c.ragdoll(start=.1, push=(0, 1.2, 0), back=.7)                  staggers and is in the clip again .7 s later: a hit\n"
    "  c.ragdoll(.1, (0, 1.5, 0), only=\"spine_01\", back=.6)            the upper body alone; the legs go on\n"
    "  The manifest's figure has \"ragdoll\": bodies, joint limits and what passes through what; ue_model {art} makes Unreal's own of it.\n"
    "\n"
    "ASKED: art_query {\"physics\": \"SM_X\"}: mass, what of, how many degrees tip it over, how hard a push. {\"physics\": true}: does the level hold.\n"
    "\n"
    "```\n"
    "crate = Asset(\"SM_Box\")\n"
    "crate.box((.4, .4, .4), at=(0, 0, .2), mat=\"PinePlanks\", bev=.004)\n"
    "crate.done(shatter=shatter(9))\n"
    "physics.pile(crate, n=3, at=(2, 0, 0))\n"
    "s = physics.sim(\"Box_Falls\")\n"
    "s.add(crate, at=(0, 0, 2), rot=(20, 10, 0), breaks=4)\n"
    "f = Figure(\"SK_Guard\")\n"
    "f.human(tris=4000)\n"
    "f.done()\n"
    "f.chain(\"hand_l\", holds=crate, long=.4)\n"
    "f.clip(\"Walk\", loop=True).walk(speed=1.4)\n"
    "f.clip(\"Death\").use(clip=\"Walk\").ragdoll(start=.5, push=(.4, 2, 0))\n"
    "```\n"
    "Look: art_film(recipe, \"SK_Guard\", \"Death\"). Weak: one body a bone, so no cloth or flesh gives; a chain does not wrap round a limb well.";
