// What is worn by itself, with no Rust round it, under the tools check.sh has: a person in a shirt cut from the skin, a coat pressed under it,
// plates with their straps and a skirt and a rope that swing through a clip; and what nobody should say of any of it: numbers no recipe lets
// through, bodies cut short, cloth of nothing.
//
// run: worn 1
// run: worn 3
// run: odd 40 0/4
// run: odd 40 1/4
// run: odd 40 2/4
// run: odd 40 3/8
// run: odd 40 7/8
// threads: worn 4
// Two of the body's names are the motion's too, which plates know; each keeps its own here.
#define Flesh PersonFlesh
#define Digits PersonDigits
#define V3Lists PersonV3Lists
#include "groom/person.h"
#undef Flesh
#undef Digits
#undef V3Lists
#include <time.h>
#include "call/call.h"
#include "dress/lap.h"
#include "dress/mend.h"
#include "dress/moves.h"
#include "dress/press.h"
#include "dress/strap.h"
#include "dress/swept.h"
#include "dress/swing.h"
#include "dress/wear.h"
#define COUNT(list) (sizeof(list) / sizeof *(list))
#define SAME_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })

static void *room_of(Mem *m, size_t n) { size_t cap = 0; void *p = mem_grow(m, NULL, &cap, n, 1); memset(p, 0, n); return p; }
static const char *named_of(Mem *m, Text t) { char *c = room_of(m, t.n + 1); memcpy(c, t.p, t.n); return c; }
static size_t made, refused;
// ---- what something is made from stays as it was: `X a = *b;` shares the lists of b, and who writes into one of them changes both
static uint64_t mixed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
#define MIXED(h, list) mixed(mixed(h, &(list).n, sizeof (list).n), (list).p, (list).n * sizeof *(list).p)
static uint64_t mesh_sum(uint64_t h, const Mesh *x) {
    h = MIXED(h, x->at); h = MIXED(h, x->corners); h = MIXED(h, x->from); h = mixed(h, &x->layers.n, sizeof x->layers.n);
    for (size_t i = 0; i < x->layers.n; i++) { const Data *d = &x->layers.p[i].data; if (d->kind == OF_U32) h = MIXED(h, d->u32); else if (d->kind == OF_F32) h = MIXED(h, d->f32); else if (d->kind == OF_V3) h = MIXED(h, d->v3); }
    return h;
}
static uint64_t hang_sum(uint64_t h, const Hangs *w) { h = mixed(h, &w->n, sizeof w->n); for (size_t i = 0; i < w->n; i++) for (int k = 0; k < HANGS; k++) { h = mixed(h, &w->p[i].c[k].bone, sizeof w->p[i].c[k].bone); h = mixed(h, &w->p[i].c[k].by, sizeof(float)); } return h; }
static uint64_t clips_sum(uint64_t h, const Clips *l) {
    h = mixed(h, &l->n, sizeof l->n);
    for (size_t c = 0; c < l->n; c++) { const Clip *k = &l->p[c]; h = mixed(h, &k->frames.n, sizeof(size_t)); for (size_t t = 0; t < k->frames.n; t++) h = MIXED(h, k->frames.p[t]); h = mixed(h, &k->morphs.n, sizeof(size_t)); for (size_t t = 0; t < k->morphs.n; t++) h = MIXED(h, k->morphs.p[t]); }
    return h;
}
static uint64_t body_sum(const Figure *f) {
    uint64_t h = clips_sum(hang_sum(mesh_sum(14695981039346656037u, &f->mesh), &f->skin), &f->clips);
    h = mixed(h, &f->joints.n, sizeof(size_t));
    for (size_t j = 0; j < f->joints.n; j++) { h = mixed(h, &f->joints.p[j].rest, sizeof(Trs)); h = mixed(h, &f->joints.p[j].parent, sizeof(size_t)); }
    h = mixed(h, &f->morphs.n, sizeof(size_t)); h = mixed(h, &f->parts.n, sizeof(size_t));
    for (size_t i = 0; i < f->morphs.n; i++) for (size_t k = 0; k < f->morphs.p[i].moves.n; k++) { h = mixed(h, &f->morphs.p[i].moves.p[k].v, 4); h = mixed(h, &f->morphs.p[i].moves.p[k].by, sizeof(V3)); }
    return h;
}
static uint64_t sheet_sum(const DressSewn *s) { return MIXED(MIXED(MIXED(MIXED(14695981039346656037u, s->at), s->tris), s->held), s->edges); }
static uint64_t sway_sum(uint64_t h, const struct Sway *s) {
    h = MIXED(MIXED(hang_sum(mesh_sum(h, &s->wall.mesh), &s->wall.skin), s->nodes), s->thick);
    return MIXED(MIXED(hang_sum(mesh_sum(mesh_sum(h, &s->s.whole), &s->s.sheet.mesh), &s->s.sheet.skin), s->s.free), s->s.place);
}
static uint64_t sways_sum(const Sways *l) { uint64_t h = l->n; for (size_t i = 0; i < l->n; i++) h = sway_sum(h, &l->p[i]); return h; }
static void as_it_was(uint64_t was, uint64_t is, const char *what) { if (was != is) { printf("%s is no more what it was\n", what); exit(1); } }
static void told_mesh(const Mesh *x) {
    for (size_t i = 0; i < x->corners.n; i++) if (AT(x->corners, i) >= x->at.n) bad("a corner that is nowhere");
    TOLD(x->at); TOLD(x->corners);
}
static void whole_mesh(const Mesh *x) { for (size_t i = 0; i < x->at.n; i++) for (int k = 0; k < 3; k++) if (!isfinite(AT(x->at, i).c[k])) bad("a point that is nowhere"); told_mesh(x); }
static void told_hangs(const Hangs *w, size_t bones) { for (size_t i = 0; i < w->n; i++) for (int k = 0; k < HANGS; k++) { const Share s = w->p[i].c[k]; if (s.by > 0.f && s.bone >= bones) bad("hung on no bone"); told(&s.bone, sizeof s.bone); told(&s.by, sizeof s.by); } }
static void no(const char *why) { refused++; if (!why || !*why) bad("refused without a reason"); told(why, strlen(why)); }
static Ids all_of(Mem *m, size_t n, uint32_t is) { Ids o = {0}; SIZED(m, o, n); FILL(o, is); return o; }
static void layer(Mem *m, Mesh *x, const char *name, Ids v) { Data d = {.kind = OF_U32, .u32 = v}; if (!mesh_set(m, x, name, BY_FACE, &d)) bad("a layer that does not fit"); }

/// A sheet round the body, from `top` down, `many` round and `rows` down.
static DressSewn round_sheet(Mem *m, float top, float down, float r, float wider, uint32_t many, uint32_t rows) {
    DressSewn s = {.stuff = true, .fabric = {0.25, 900., 60., 1.5e-5, 1.2}, .t = 0.0015f};
    for (uint32_t j = 0; j <= rows; j++) for (uint32_t i = 0; i < many; i++) {
        const float a = (float)i / (float)many * 6.2831855f, h = (float)j / (float)rows, w = r + wider * h;
        PUSH(m, s.at, v3(cosf(a) * w, sinf(a) * w * 0.8f, top - down * h));
        PUSH(m, s.arm, false);
        if (!j) { PUSH(m, s.held, i); PUSH(m, s.edges, AT(s.at, i)); }
    }
    for (uint32_t j = 0; j < rows; j++) for (uint32_t i = 0; i < many; i++) {
        const uint32_t a = j * many + i, b = j * many + (i + 1) % many;
        PUSH(m, s.tris, (Tri){{a, a + many, b}});
        PUSH(m, s.tris, (Tri){{b, a + many, b + many}});
    }
    return s;
}
/// `more` put on the figure as a part of its own.
static void put_on(Mem *m, Figure *f, const Mesh *more, const SharesList *w, const char *part, uint32_t garment, uint32_t swings) {
    Mesh own = mesh_copy(m, more);
    const size_t n = faces_of(&own);
    own.layers.n = 0;
    layer(m, &own, "worn", all_of(m, n, garment)); layer(m, &own, "part", all_of(m, n, (uint32_t)f->parts.n + 1)); layer(m, &own, "mat", all_of(m, n, 3)); layer(m, &own, "swing", all_of(m, n, swings));
    mesh_add(m, &f->mesh, &own);
    const Hangs h = dress_hangs(m, w);
    for (size_t i = 0; i < h.n; i++) PUSH(m, f->skin, h.p[i]);
    if (f->skin.n != f->mesh.at.n) bad("weights that do not fit");
    PUSH(m, f->parts, part);
}
static size_t bone_of(const Figure *f, const char *name) { const size_t j = rig_joint(f, name); if (j == NO_BONE) bad("a person without that bone"); return j; }
/// A pocket on a thigh: what swings lies on the thigh, and what it meets is the same as with no pocket there. One that stands off it is met.
static void pocketed(Mem *m, const Figure *f, unsigned threads) {
    const V3 hip = rig_stands(m, f).p[bone_of(f, "thigh_l")].t;
    const Tris tris = dress_tris(m, &f->mesh);
    Flags hips = {0};
    for (size_t t = 0; t < tris.n; t++) PUSH(m, hips, len(sub(AT(f->mesh.at, tris.p[t].v[0]), hip)) < 0.3f);
    const Figure body = dress_part(m, f, hips);
    size_t faces[3];
    for (int k = 0; k < 3; k++) {
        Figure g = body;
        g.mesh = mesh_copy(m, &body.mesh);
        g.skin = SAME_OF(m, body.skin);
        if (k) {
            V3s lifted = {0};
            Tris on = {0};
            SharesList w = {0};
            for (size_t t = 0; t < tris.n; t++) {
                const uint32_t *of = tris.p[t].v;
                const Tri3 c = {{AT(f->mesh.at, of[0]), AT(f->mesh.at, of[1]), AT(f->mesh.at, of[2])}};
                if (len(sub(c.p[0], v3(hip.c[0], hip.c[1] - 0.09f, hip.c[2] - 0.1f))) > 0.06f) continue;
                PUSH(m, on, ((Tri){{(uint32_t)lifted.n, (uint32_t)lifted.n + 1, (uint32_t)lifted.n + 2}}));
                for (int q = 0; q < 3; q++) { Shares one = {0}; PUSH(m, one, ((Share){(uint16_t)bone_of(f, "thigh_l"), 1.f})); PUSH(m, lifted, add(c.p[q], v3(0.f, k == 1 ? -0.003f : -0.05f, 0.f))); PUSH(m, w, one); }
            }
            if (on.n < 4) bad("a thigh with no faces");
            const Mesh pocket = mesh_of_tris(m, lifted, on);
            put_on(m, &g, &pocket, &w, "pocket", 0, 0);
        }
        const V3s none = {0};
        const Figure wall = swing_wall(m, &g, f, ARM_WHOLE, none, (Floats){0}, (Tris){0}, threads);
        faces[k] = faces_of(&wall.mesh);
    }
    if (faces[1] != faces[0]) bad("a pocket is a wall of its own");
    if (faces[2] == faces[0]) bad("what stands off a thigh is no wall");
}
/// Legs that go to and fro, and arms.
static Clip walk(Mem *m, const Figure *f, size_t frames, float far) {
    static const char *const SWING[4] = {"thigh_l", "thigh_r", "upperarm_r", "upperarm_l"};
    Clip c = {.name = "Go", .fps = 15.f, .looped = true};
    size_t j[4];
    for (int k = 0; k < 4; k++) j[k] = rig_joint(f, SWING[k]);
    for (size_t t = 0; t <= frames; t++) {
        Pose p = SAME_OF(m, rig_rest(m, f));
        const float a = sinf((float)t / (float)frames * 6.2831855f) * far;
        for (int k = 0; k < 4; k++) if (j[k] < p.n) p.p[j[k]].r = quat_norm(quat_mul(p.p[j[k]].r, quat_axis(v3(0.f, 1.f, 0.f), k % 2 ? -a : a)));
        PUSH(m, c.frames, p);
    }
    return c;
}

// ---- a shirt cut from the skin, and what lies under it
static void shirt(Mem *m, const Figure *f, Words on, const CreaseAsk *ask, float out, uint32_t soft, unsigned threads, bool may_fail) {
    Floats bones = {0};
    const char *why = NULL;
    const uint64_t body = body_sum(f);
    if (!wear_clothed(m, f, on, (NearAsk){0}, &bones, &why)) { if (!may_fail) bad(why); no(why); return; }
    const Floats in = wear_inside(m, f, rig_stands(m, f), &f->mesh, f->skin, bones);
    TOLD(in);
    const Mesh plain = wear_cut(m, &f->mesh, in, out, soft);
    told_mesh(&plain);
    Mesh light, fine;
    Ats beside = {0};
    wear_creased(m, &f->mesh, f->skin, in, out, soft, f, ask, threads, &light, &fine, &beside);
    told_mesh(&light); told_mesh(&fine); TOLD(beside);
    as_it_was(body, body_sum(f), "who a shirt is cut from");
    if (!may_fail && (faces_of(&light) < 100 || faces_of(&fine) < faces_of(&light))) bad("a shirt of nothing");
    made++;
}
static void pressed(Mem *m, const Figure *f, float r, float over, unsigned threads) {
    const DressSewn a = round_sheet(m, 1.35f, 0.5f, r, 0.02f, 24, 8), b = round_sheet(m, 1.38f, 0.45f, r + over, 0.f, 20, 6);
    PressLayers all = {0};
    PUSH(m, all, ((PressLayer){.at = a.at, .tris = a.tris, .thick = 0.002f, .arm = a.arm, .from = -INFINITY}));
    PUSH(m, all, ((PressLayer){.at = b.at, .tris = b.tris, .thick = 0.002f, .arm = b.arm, .from = -INFINITY}));
    const Bvh skin = bvh_new(m, mesh_tri3s(m, f->mesh.at, f->mesh.corners), threads);
    const V3s was = AT(all, 0).at;
    const uint64_t body = body_sum(f), coat = sheet_sum(&a), outer = sheet_sum(&b);
    press_tucked(m, &all, &skin, (PressLoosen){0}, threads);
    TOLD(AT(all, 0).at);
    const PressMoves by = press_along(m, was, AT(all, 0).at, a.tris, threads);
    const V3 q = press_at(&by, v3(0.1f, 0.05f, 1.1f));
    as_it_was(coat, sheet_sum(&a), "a coat before it was pressed");
    as_it_was(outer, sheet_sum(&b), "what a coat was pressed under");
    as_it_was(body, body_sum(f), "who a coat is pressed on");
    told(&q, sizeof q);
    PressLayer l = AT(all, 1);
    const bool drawn = cinch_drawn(&l, &skin, v3(0.f, 0.f, 1.05f), 0.05f, 1.f, 0.003f, false);
    told(&(uint8_t){drawn}, 1); TOLD(l.at);
    made++;
}

// ---- plates, as a recipe says them
static RPlateRecipes plates(Mem *m) {
    static const char SAID[] = "f = Figure(\"SK_F\").human()\nf.armor([\"torso\", \"arms\", \"legs\"], \"Steel\", without=\"fingers\", trim=\"Gold\", rivets=2, head=\"flat\")\n";
    const StarRules rules = star_rules();
    const CallHelp none = {0};
    CallStore *said = room_of(m, sizeof *said);
    CallWrong wrong = {0};
    if (!call_run(m, &rules, SAID, sizeof SAID - 1, &none, said, &wrong)) { printf("%.*s\n", (int)wrong.message.n, wrong.message.p); exit(1); }
    if (said->recipe.figures.n != 1 || said->recipe.figures.p[0].plates.n < 8) bad("no plates");
    return said->recipe.figures.p[0].plates;
}
static void armour(Mem *m, Figure *f, RPlateRecipes all, unsigned threads, bool may_fail) {
    const Figure *const body[1] = {f};
    PlateSlots *slots = room_of(m, all.n * sizeof *slots + 1);
    for (size_t i = 0; i < all.n; i++) slots[i] = (PlateSlots){4, 5};
    PlatesMade o = {0};
    size_t which = 0;
    const char *why = NULL;
    const PlateAsk ask = {0};
    if (!plate_all(m, all, f, rig_stands(m, f), (PlateSkins){body, 1}, (PlateSkins[2]){{0}, {0}}, slots, true, &ask, threads, &o, &which, &why)) { if (!may_fail) { printf("%zu: ", which); bad(why); } no(why); return; }
    StrapPlate *named = room_of(m, o.n * sizeof *named + 1);
    for (size_t i = 0; i < o.n; i++) { named[i] = (StrapPlate){named_of(m, all.p[i].name), &o.p[i]}; if (may_fail) told_mesh(&o.p[i].mesh); else whole_mesh(&o.p[i].mesh); }
    const Tri3s under = mesh_tri3s(m, f->mesh.at, f->mesh.corners);
    for (size_t i = 0; i < o.n; i++) {
        StrapsMade s = {0};
        if (strap_make(m, &all.p[i], &o.p[i], named, o.n, false, under, dress_size(m, f), (uint32_t[2]){6, 7}, threads, &s)) { if (may_fail) told_mesh(&s.mesh); else whole_mesh(&s.mesh); told(s.other.p, s.other.n * sizeof *s.other.p); }
        const SharesList on = harness_add_to(m, f, named[i].name, o.p[i].lames, o.p[i].frames, false, NO_BONE);
        for (size_t k = 0; k < on.n; k++) for (size_t j = 0; j < AT(on, k).n; j++) if (AT(AT(on, k), j).bone >= f->joints.n) bad("a lame on no bone");
        made++;
    }
    // Their own skin for plates, in bands across bones: what is on two goes with one, and who it was made from is not touched.
    Figure g = *f;
    Ids plate = {0}, part = {0};
    for (size_t t = 0; t * 3 < g.mesh.corners.n; t++) { const uint32_t z = (uint32_t)((AT(g.mesh.at, AT(g.mesh.corners, t * 3)).c[2] + 1.f) * 12.f); PUSH(m, plate, z % 3 > 0); PUSH(m, part, z / 3); }
    Layers own = {0};
    for (size_t i = 0; i < g.mesh.layers.n; i++) PUSH(m, own, g.mesh.layers.p[i]);
    g.mesh.layers = own;
    layer(m, &g.mesh, "plate", plate); layer(m, &g.mesh, "part", part);
    const Figure banded = g;
    const uint64_t bands = body_sum(&banded);
    harness_stiffen(m, &g);
    as_it_was(bands, body_sum(&banded), "who is stiffened");
    if (body_sum(&g) == bands) bad("nothing was stiffened");
    Clip c = walk(m, f, 6, 0.4f);
    const uint64_t armed = body_sum(f);
    harness_drive(m, f, &c, threads);
    as_it_was(armed, body_sum(f), "who plates move on");
    for (size_t t = 0; t < c.frames.n; t++) TOLD(AT(c.frames, t));
}

// ---- what swings
static void swaying(Mem *m, const Figure *body, const DressSewn *s, RSwing how, size_t frames, float far, unsigned threads, bool may_fail) {
    Figure f = *body;
    f.mesh = mesh_copy(m, &body->mesh);
    f.skin = SAME_OF(m, body->skin); f.parts = SAME_OF(m, body->parts); f.joints = SAME_OF(m, body->joints);
    f.dress = (uint32_t)f.parts.n;
    const uint64_t under = body_sum(body), cloth = sheet_sum(s);
    const Mesh sheet = mesh_of_tris(m, s->at, s->tris);
    const DressHangs w = dress_weights(m, &sheet, s, body, body, true, threads);
    const Figure still = {0};
    struct Sway skirt, tail;
    Why why = swing_garment(m, "skirt", how, &s->fabric, s, &w.sheet, body, &still, body, threads, &skirt);
    Sways sways = {0};
    if (why) { if (!may_fail) bad(why); no(why); } else { PUSH(m, sways, skirt); put_on(m, &f, &sheet, &w.mesh, "skirt", 1, 1); }
    // A tail of hide from the back of the hips.
    DressSewn t = round_sheet(m, 0.f, 0.5f, 0.008f, 0.f, 6, 9);
    for (size_t i = 0; i < t.at.n; i++) t.at.p[i] = add(t.at.p[i], v3(0.f, 0.25f, 0.95f));
    const Mesh rope = mesh_of_tris(m, t.at, t.tris);
    const uint16_t hips = (uint16_t)rig_joint(body, "pelvis");
    if (hips < body->joints.n) {
        why = swing_rope(m, "tail", how, &rope, hips, v3(0.f, 0.25f, 0.95f), body, body, threads, &tail);
        if (why) { if (!may_fail) bad(why); no(why); }
        else {
            SharesList on = {0};
            for (size_t i = 0; i < rope.at.n; i++) { Shares one = {0}; PUSH(m, one, (Share){hips, 1.f}); PUSH(m, on, one); }
            PUSH(m, sways, tail);
            put_on(m, &f, &rope, &on, "tail", 2, (uint32_t)sways.n);
        }
    }
    f.sways = sways;
    Clips clips = {0};
    PUSH(m, clips, walk(m, &f, frames, far));
    f.clips = clips;
    Swings o = {0};
    const uint64_t dressed = body_sum(&f), hanging = sways_sum(&sways);
    why = swing_all(m, &f, sways, clips, NULL, true, threads, NULL, &o);
    as_it_was(dressed, body_sum(&f), "who a skirt swings on");
    as_it_was(hanging, sways_sum(&sways), "a skirt before it swings");
    if (why) { if (!may_fail) bad(why); no(why); return; }
    swing_onto(m, &o, &f, threads);
    told_hangs(&f.skin, f.joints.n);
    for (size_t c = 0; c < f.clips.n; c++) for (size_t k = 0; k < f.clips.p[c].frames.n; k++) { if (f.clips.p[c].frames.p[k].n != f.joints.n) bad("a frame without some of its bones"); TOLD(f.clips.p[c].frames.p[k]); }
    for (size_t k = 0; k < o.sims.n; k++) if (o.sims.p[k].is) { const SwingPlaces p = swing_placed(m, &f, k, &o.sims.p[k], threads); for (size_t i = 0; i < p.n; i++) told(&p.p[i].much, sizeof(float)); }
    const RigFindings wild = swing_wild(m, &f, 0);
    told(&wild.n, sizeof wild.n);
    // Then what is put right on a dressed body that moves.
    struct Girth girth;
    if (hoop_needed(m, &f, true, &girth)) { f.girth = &girth; hoop_clear(m, &f, &f.clips.p[0]); TOLD(f.clips.p[0].frames.p[0]); }
    if (lap_lies(&f)) { const LapLaids l = lap_swung(m, &f, threads); lap_onto(&l, &f); }
    const Ids out = lining_out(m, &f, f.mesh.at, threads);
    TOLD(out);
    const Figure wall = veil_guarded(m, *body, body);
    told_mesh(&wall.mesh);
    const uint64_t moved = body_sum(&f);
    Figure less;
    Why no_less = NULL;
    if (dress_fewer(m, &f, f.clips, faces_of(&f.mesh) / 2, threads, &less, &no_less)) told_mesh(&less.mesh); else if (!no_less) bad("not fewer, without a reason"); else no(no_less);
    as_it_was(moved, body_sum(&f), "who was made of fewer faces");
    as_it_was(under, body_sum(body), "who a skirt is worn by");
    as_it_was(cloth, sheet_sum(s), "the cloth of a skirt");
    made++;
}
/// A lamp that a grip has laid across the hand at rest hangs plumb in a clip; what is worn there stays as it was laid.
static void plumb(Mem *m, const Figure *body, unsigned threads) {
    const size_t hand = rig_joint(body, "hand_l");
    const Pose stands = rig_stands(m, body);
    const V3 from = AT(stands, hand).t;
    DressSewn t = round_sheet(m, 0.f, 0.3f, 0.008f, 0.f, 6, 9);
    for (size_t i = 0; i < t.at.n; i++) t.at.p[i] = add(v3(t.at.p[i].c[2], t.at.p[i].c[1], t.at.p[i].c[0]), from);
    const Mesh lamp = mesh_of_tris(m, t.at, t.tris);
    for (int is = 0; is < 2; is++) {
        Figure f = *body;
        f.mesh = mesh_copy(m, &body->mesh);
        f.skin = SAME_OF(m, body->skin); f.parts = SAME_OF(m, body->parts); f.joints = SAME_OF(m, body->joints);
        f.dress = (uint32_t)f.parts.n;
        struct Sway s;
        Sways sways = {0};
        SharesList on = {0};
        const Why none = swing_rope(m, "lamp", (RSwing){1., 1}, &lamp, (uint16_t)hand, from, body, body, threads, &s);
        if (none) bad(none);
        s.plumb = is;
        PUSH(m, sways, s);
        for (size_t i = 0; i < lamp.at.n; i++) { Shares one = {0}; PUSH(m, one, ((Share){(uint16_t)hand, 1.f})); PUSH(m, on, one); }
        put_on(m, &f, &lamp, &on, "lamp", 1, 1);
        f.sways = sways;
        Clip c = {.name = "Hold", .fps = 15.f, .looped = true};
        for (int i = 0; i < 16; i++) { PUSH(m, c.frames, rig_rest(m, body)); }
        Clips clips = {0};
        PUSH(m, clips, c);
        f.clips = clips;
        Swings o = {0};
        const Why why = swing_all(m, &f, sways, clips, NULL, true, threads, NULL, &o);
        if (why) bad(why);
        swing_onto(m, &o, &f, threads);
        Pose now = {0};
        rig_globals(m, &f.joints, AT(f.clips.p[0].frames, 12), &now);
        const Pose rest = rig_stands(m, &f);
        const size_t own = body->joints.n;
        const float low = -quat_turn(quat_mul(AT(now, own).r, quat_inv(AT(rest, own).r)), v3(-1.f, 0.f, 0.f)).c[2];
        if (is ? !(low > 0.98f) : low > 0.5f) { printf("a lamp hangs %.2f of straight down; ", (double)low); bad(is ? "not plumb" : "what is worn hangs plumb"); }
    }
    made++;
}
static Words names(Mem *m, const char *const *of, size_t n) { Words w = {0}; for (size_t i = 0; i < n; i++) PUSH(m, w, of[i]); return w; }
/// A cloak that fell in a wind still flies in a clip in which who wears it stands; and it goes aside for a hand, which what hangs at the hips does not.
static void cloaked(Mem *m, const Figure *body, unsigned threads) {
    DressSewn s = {.stuff = true, .fabric = {0.06, 400., 20., 2e-6, 1.6}, .t = 0.001f};
    enum { MANY = 9, ROWS = 12 };
    for (uint32_t j = 0; j <= ROWS; j++) for (uint32_t i = 0; i < MANY; i++) {
        PUSH(m, s.at, v3((float)i / (float)(MANY - 1) * 0.4f - 0.2f, 0.22f, 1.35f - 0.6f * (float)j / (float)ROWS));
        PUSH(m, s.arm, false);
        if (!j) { PUSH(m, s.held, i); PUSH(m, s.edges, AT(s.at, i)); }
        if (j && i) { const uint32_t a = (j - 1) * MANY + i - 1; PUSH(m, s.tris, ((Tri){{a, a + MANY, a + 1}})); PUSH(m, s.tris, ((Tri){{a + 1, a + MANY, a + MANY + 1}})); }
    }
    const Mesh cloth = mesh_of_tris(m, s.at, s.tris);
    float far[2] = {0};
    for (int is = 0; is < 3; is++) {
        SharesList on = {0};
        const uint16_t by = (uint16_t)bone_of(body, is < 2 ? "spine_04" : "pelvis");
        for (size_t i = 0; i < s.at.n; i++) { Shares one = {0}; PUSH(m, one, ((Share){by, 1.f})); PUSH(m, on, one); }
        struct Sway w = {0};
        Why why = swing_hung(m, "cloak", (RSwing){1., 0}, &s.fabric, &s, &on, body, body, threads, &w);
        if (why) bad(why);
        if (w.gives != (is < 2)) bad(is < 2 ? "a cloak does not give way to a hand" : "what hangs at the hips gives way to a hand");
        if (is == 2) break;
        if (is) w.blown = v3(0.f, 5.f, 0.f);
        Figure f = *body;
        f.mesh = mesh_copy(m, &body->mesh);
        f.skin = SAME_OF(m, body->skin); f.parts = SAME_OF(m, body->parts); f.joints = SAME_OF(m, body->joints);
        f.dress = (uint32_t)f.parts.n;
        put_on(m, &f, &cloth, &on, "cloak", 0, 1);
        Sways sways = {0};
        PUSH(m, sways, w);
        f.sways = sways;
        Clip c = {.name = "Stand", .fps = 15.f, .looped = true};
        for (int i = 0; i < 31; i++) PUSH(m, c.frames, rig_rest(m, body));
        Clips clips = {0};
        PUSH(m, clips, c);
        f.clips = clips;
        Swings o = {0};
        if ((why = swing_all(m, &f, sways, clips, NULL, true, threads, NULL, &o))) bad(why);
        const V3s at = AT(AT(AT(o.sims, 0).at, 0), 25);
        for (size_t i = 0; i < at.n; i++) far[is] = mostf(far[is], at.p[i].c[1]);
    }
    if (!(far[1] > far[0] + 0.05f)) { printf("%.3f m behind her in a wind, %.3f in none; ", (double)far[1], (double)far[0]); bad("a cloak drops out of its wind"); }
    made++;
}
/// A suit is pulled where its line sets out and no further than that turns: a line led round is no ring on it.
static void pulled(Mem *m, const Figure *f, unsigned threads) {
    static const char *const ON[] = {"spine_*", "pelvis"};
    Floats bones = {0};
    const char *why = NULL;
    if (!wear_clothed(m, f, names(m, ON, COUNT(ON)), (NearAsk){0}, &bones, &why)) bad(why);
    const Floats in = wear_inside(m, f, rig_stands(m, f), &f->mesh, f->skin, bones);
    CreaseAsk ask = {.folds = 1.f, .wide = 0.02f, .out = 0.004f, .fine = 1};
    Mesh light, fine[2];
    const float r = 0.07f, high = 1.1f;
    for (int is = 0; is < 2; is++) {
        Ats beside = {0};
        if (is) {
            RReal6Bools line = {0};
            for (int i = 0; i < 24; i++) { const double a = (double)i / 24. * 6.283185307179586; PUSH(m, line, ((RReal6Bool){{{(double)r * cos(a), 0., (double)high + (double)r * sin(a), 0., -1., 0.}}, false})); }
            PUSH(m, ask.pulls, line);
        }
        wear_creased(m, &f->mesh, f->skin, in, 0.004f, 4, f, &ask, threads, &light, &fine[is], &beside);
        if (beside.n) bad("a pull beside the suit");
    }
    if (fine[0].at.n != fine[1].at.n) bad("a pull cuts the suit another way");
    float first = 0.f, on = 0.f;
    for (size_t i = 0; i < fine[0].at.n; i++) {
        const V3 p = fine[0].at.p[i];
        const float x = p.c[0], z = p.c[2] - high, a = atan2f(z, x) + (z < 0.f ? 6.2831855f : 0.f), much = len(sub(fine[1].at.p[i], p));
        if (p.c[1] > 0.f || fabsf(hypotf(x, z) - r) > 0.006f) continue;
        if (a > 0.1f && a < 0.8f) first = mostf(first, much);
        if (a > 1.8f && a < 5.5f) on = mostf(on, much);
    }
    if (!(first > 0.0008f && on < first * 0.35f)) { printf("%.2f mm where it sets out, %.2f on its way round; ", (double)first * 1e3, (double)on * 1e3); bad("a pull goes round"); }
    made++;
}
static void shapes(void *of, Mem *m, const Figure *f, Morphs *all, MendAmounts *much) {
    (void)of;
    Morph one = {.name = MEND_NAME "0"};
    for (uint32_t v = 0; v < f->mesh.at.n; v += 3) PUSH(m, one.moves, ((__typeof__(*one.moves.p)){v, v3(0.f, 0.f, 0.01f)}));
    PUSH(m, *all, one);
    for (size_t c = 0; c < f->clips.n; c++) { FloatsList a = {0}; for (size_t t = 0; t < f->clips.p[c].frames.n; t++) { Floats x = {0}; PUSH(m, x, (float)t * 0.1f); PUSH(m, a, x); } PUSH(m, *much, a); }
}
static Ids unseen(void *of, Mem *m, const Figure *f, Clips clips) { (void)of; (void)clips; Ids o = {0}; for (uint32_t t = 0; t < faces_of(&f->mesh); t += 5) PUSH(m, o, t); return o; }
static void mended(Mem *m, const Figure *body) {
    Figure f = *body, less;
    f.mesh = mesh_copy(m, &body->mesh);
    layer(m, &f.mesh, "worn", all_of(m, faces_of(&f.mesh), 1));
    // With shapes of its own, as many as a list first has room for: one more pushed on to a list that is not a copy takes the old one away.
    Morphs few_ = {0};
    for (uint32_t i = 0; i < 16; i++) { Morph s = {.name = "own"}; PUSH(m, s.moves, ((Move){i, v3(0.001f, 0.f, 0.f)})); PUSH(m, few_, s); }
    f.morphs = few_;
    Clips c = {0};
    PUSH(m, c, walk(m, &f, 4, 0.5f));
    c.p[0].morphs = (FloatsList){0};
    for (size_t t = 0; t < c.p[0].frames.n; t++) { Floats much = {0}; for (int i = 0; i < 16; i++) PUSH(m, much, 0.f); PUSH(m, c.p[0].morphs, much); }
    f.clips = c;
    Flags keep = {0};
    for (size_t t = 0; t < faces_of(&f.mesh); t++) PUSH(m, keep, t % 2 == 0);
    less = dress_part(m, &f, keep);
    const MendAsk ask = {NULL, shapes, unseen};
    const Figure before = f, sparse = less;
    const uint64_t was = body_sum(&before), few = body_sum(&sparse), of = body_sum(body);
    const Mended d = mend_of(m, &f, &less, 1, &ask), again = mend_for(m, &d, &f, &less, 1, &ask);
    if (!mend_takes(&d) || !mend_takes(&again)) bad("nothing goes");
    as_it_was(was, body_sum(&f), "who is to be mended");
    mend_onto(m, &d, &f, &less, 1);
    as_it_was(was, body_sum(&before), "who was mended");
    as_it_was(few, body_sum(&sparse), "the sparser one of who was mended");
    as_it_was(of, body_sum(body), "the body of who was mended");
    if (f.skin.n != f.mesh.at.n || f.morphs.n != before.morphs.n + 1) bad("mended to what does not fit");
    told_mesh(&f.mesh); told_mesh(&less.mesh);
    for (size_t i = 0; i < f.morphs.n; i++) for (size_t k = 0; k < AT(f.morphs, i).moves.n; k++) if (AT(AT(f.morphs, i).moves, k).v >= f.mesh.at.n) bad("a shape of a point that is gone");
    made++;
}

// ---- what lies in a hoard is only ever what would be made: each thing that a swing is made from is changed by itself, and with what lay there from
// before it comes to the very same as with nothing; and it was made anew, for its key is another.
typedef struct { Figure f; struct Sway s; Clip c; SweptDones over; V3 wind; float k; bool care, quick; } Going;
static uint64_t went_sum(const SweptRun *r) {
    uint64_t h = 1;
    if (r->bad) bad(r->bad);
    const float two[2] = {r->gap, r->swings};
    const uint8_t is[2] = {r->looped, r->care};
    h = mixed(mixed(h, two, sizeof two), is, sizeof is);
    h = mixed(h, &r->at.n, sizeof r->at.n);
    for (size_t i = 0; i < r->at.n; i++) h = MIXED(h, r->at.p[i]);
    h = mixed(h, &r->counts.n, sizeof r->counts.n);
    for (size_t i = 0; i < r->counts.n; i++) h = MIXED(h, r->counts.p[i]);
    for (size_t i = 0; i < r->by.n; i++) h = MIXED(h, r->by.p[i]);
    return h;
}
static uint64_t gone(const Going *g, unsigned threads, Hoard *h) {
    Mem own;
    mem_open(&own);
    const SweptBase base = swept_base(&own, &g->f, &g->s);
    const SweptRun r = swept_run(&own, &g->f, &g->s, &g->c, 0, &g->over, g->wind, g->k, g->care, g->quick, threads, h, &base);
    const uint64_t sum = went_sum(&r);
    mem_close(&own);
    return sum;
}
static Clip clip_copy(Mem *m, const Clip *c) { Clip o = *c; o.frames = (Poses){0}; for (size_t i = 0; i < c->frames.n; i++) { Pose p = SAME_OF(m, c->frames.p[i]); PUSH(m, o.frames, p); } return o; }
/// The `i`th thing changed, in lists of its own; false: there are no more.
static bool changed(Mem *m, Going *g, size_t i, const char **what) {
    static const char *const WHAT[] = {"a frame", "how fast it goes", "whether it loops", "how many frames", "a bone at rest", "what holds a bone", "how much it swings", "a point of the wall", "the wall's faces", "the wall's skin", "the wind", "a size",
        "with care", "for a draft", "a point of what swings", "how far it goes", "its fabric", "its skin", "its faces", "how thick a rope is", "what holds a rope", "how far off what is under it lies", "where what is under it went", "what is under it at rest", "nothing under it", "what stands there"};
    if (i >= COUNT(WHAT)) return false;
    *what = WHAT[i];
    struct Sway *s = &g->s;
    // The bone that is over all others that count: the thigh of a skirt, the hips of a rope.
    const size_t hips = bone_of(&g->f, "pelvis");
    switch (i) {
    case 0: g->c = clip_copy(m, &g->c); g->c.frames.p[3].p[hips].r = quat_norm(quat_mul(g->c.frames.p[3].p[hips].r, quat_axis(v3(0.f, 0.f, 1.f), 0.1f))); break;
    case 1: g->c.fps *= 1.1f; break;
    case 2: g->c = clip_copy(m, &g->c); g->c.looped = false; g->c.frames.p[g->c.frames.n - 1].p[hips].r = quat_norm(quat_mul(g->c.frames.p[0].p[hips].r, quat_axis(v3(0.f, 0.f, 1.f), 0.2f))); break;
    case 3: g->c.frames.n--; break;
    case 4: g->f.joints = SAME_OF(m, g->f.joints); g->f.joints.p[hips].rest.t.c[1] += 0.01f; break;
    case 5: g->f.joints = SAME_OF(m, g->f.joints); g->f.joints.p[hips].parent = g->f.joints.p[hips].parent == NO_BONE ? NO_BONE : 0; g->f.joints.p[hips].rest.r = quat_norm(quat_mul(g->f.joints.p[hips].rest.r, quat_axis(v3(0.f, 0.f, 1.f), 0.1f))); break;
    case 6: s->swing.amount *= 0.9; break;
    case 7: s->wall.mesh.at = SAME_OF(m, s->wall.mesh.at); s->wall.mesh.at.p[s->wall.mesh.at.n / 2].c[0] += 0.004f; break;
    case 8: s->wall.mesh = mesh_copy(m, &s->wall.mesh); s->wall.mesh.from.n--; s->wall.mesh.corners.n -= 3; s->wall.mesh.layers.n = 0; break;
    case 9: { s->wall.skin = SAME_OF(m, s->wall.skin); Hang *h = &s->wall.skin.p[s->wall.skin.n / 2]; *h = rig_whole(h->c[0].bone ? 0 : hips); break; }
    case 10: g->wind = v3(0.4f, -0.2f, 0.f); break;
    case 11: g->k = 1.3f; break;
    case 12: g->care = !g->care; break;
    case 13: g->quick = !g->quick; break;
    case 14: if (s->rope) { s->nodes = SAME_OF(m, s->nodes); s->nodes.p[2].c[1] += 0.01f; } else { s->s.sheet.mesh.at = SAME_OF(m, s->s.sheet.mesh.at); s->s.sheet.mesh.at.p[s->s.sheet.mesh.at.n - 1].c[1] += 0.01f; } break;
    case 15: s->s.free = SAME_OF(m, s->s.free); for (size_t v = 0; v < s->s.free.n; v++) s->s.free.p[v] *= 0.8f; break;
    case 16: s->s.fabric.weight *= 1.5; break;
    case 17: s->s.sheet.skin = SAME_OF(m, s->s.sheet.skin); if (s->s.sheet.skin.n) s->s.sheet.skin.p[0] = rig_whole(s->s.sheet.skin.p[0].c[0].bone ? 0 : hips); break;
    case 18: if (!s->rope) { s->s.sheet.mesh = mesh_copy(m, &s->s.sheet.mesh); s->s.sheet.mesh.from.n--; s->s.sheet.mesh.corners.n -= 3; s->s.sheet.mesh.layers.n = 0; } break;
    case 19: s->thick = SAME_OF(m, s->thick); for (size_t v = 0; v < s->thick.n; v++) s->thick.p[v] *= 1.4f; break;
    case 20: s->holder = s->holder ? 0 : (uint16_t)hips; break;
    case 21: case 22: case 23: case 24: {
        g->over = SAME_OF(m, g->over);
        if (i == 24) { g->over.n = 0; break; }
        SweptDone *o = &g->over.p[0];
        if (i == 21) o->lift += 0.004f;
        else if (i == 22) { o->at = SAME_OF(m, o->at); o->at.p[0] = SAME_OF(m, o->at.p[0]); o->at.p[0].p[2] = SAME_OF(m, o->at.p[0].p[2]); o->at.p[0].p[2].p[5].c[2] += 0.01f; }
        else { o->rest = SAME_OF(m, o->rest); o->rest.p[5].c[2] += 0.01f; }
        break;
    }
    default: { Stage *stage = room_of(m, sizeof *stage); const Mesh box = mesh_of_tris(m, round_sheet(m, 0.5f, 0.4f, 0.3f, 0.f, 6, 1).at, round_sheet(m, 0.5f, 0.4f, 0.3f, 0.f, 6, 1).tris); stage->floored = true; stage_put(m, stage, "box", &box, false); g->c.stage = stage; g->c.things = 1; }
    }
    return true;
}
static void hoarded(Mem *m, const Figure *f, const DressSewn *skirt, unsigned threads) {
    const Mesh sheet = mesh_of_tris(m, skirt->at, skirt->tris);
    const DressHangs w = dress_weights(m, &sheet, skirt, f, f, true, threads);
    const Figure still = {0};
    const RSwing how = {0.8, 0};
    Going all[2] = {0};
    Why why = swing_garment(m, "skirt", how, &skirt->fabric, skirt, &w.sheet, f, &still, f, threads, &all[0].s);
    if (why) bad(why);
    const DressSewn t = round_sheet(m, 0.9f, 0.4f, 0.008f, 0.f, 6, 9);
    V3s at = SAME_OF(m, t.at);
    for (size_t i = 0; i < at.n; i++) at.p[i] = add(at.p[i], v3(0.f, 0.25f, 0.f));
    const Mesh rope = mesh_of_tris(m, at, t.tris);
    why = swing_rope(m, "tail", how, &rope, (uint16_t)bone_of(f, "pelvis"), v3(0.f, 0.25f, 0.9f), f, f, threads, &all[1].s);
    if (why) bad(why);
    const Clip c = walk(m, f, 5, 0.3f);
    for (int i = 0; i < 2; i++) { all[i].f = *f; all[i].c = c; all[i].k = 1.f; all[i].quick = true; }
    // Both over a sheet that swung before them.
    const SweptRun under = swept_run(m, f, &all[0].s, &c, 0, &(SweptDones){0}, v3(0.f, 0.f, 0.f), 1.f, false, true, threads, NULL, NULL);
    if (under.bad) bad(under.bad);
    SweptDone done = {.rest = all[0].s.s.sheet.mesh.at, .tris = dress_tris(m, &all[0].s.s.sheet.mesh), .lift = 0.004f};
    PUSH(m, done.at, under.at);
    for (int i = 0; i < 2; i++) PUSH(m, all[i].over, done);
    for (int i = 0; i < 2; i++) {
        Hoard first;
        Bytes there = {0};
        hoard_open(&first, (Bytes){0});
        const uint64_t was = gone(&all[i], threads, &first);
        if (was != gone(&all[i], threads, NULL)) bad("made another way where it is kept");
        hoard_fill(m, &there, &first);
        hoard_close(&first);
        hoard_open(&first, there);
        if (was != gone(&all[i], threads, &first)) bad("what was kept is another");
        if (hoard_grew(&first)) bad("what was kept is not found");
        hoard_close(&first);
        const char *what;
        for (size_t k = 0;; k++) {
            Mem own;
            mem_open(&own);
            Going g = all[i];
            const bool is = changed(&own, &g, k, &what);
            // What a rope has not a sheet has, and the other way round: a change of that is none.
            const bool none = all[i].s.rope ? k >= 15 && k <= 18 : k == 19 || k == 20;
            // Without a draft it takes long: once is enough.
            if (is && (k != 13 || i)) {
                Hoard h;
                hoard_open(&h, there);
                const uint64_t now = gone(&g, threads, &h);
                if (now != gone(&g, threads, NULL)) { printf("%s was changed, and what was kept is told\n", what); exit(1); }
                if (hoard_grew(&h) == none) { printf("%s was changed: %s\n", what, none ? "made anew for nothing" : "its key was not"); exit(1); }
                hoard_close(&h);
            }
            mem_close(&own);
            if (!is) break;
        }
        told(&was, sizeof was);
        made++;
    }
}
/// A hoard by itself: what was asked for stays when there is no room for all, and what is cut short is left out.
static void hoard_alone(Mem *m) {
    Hoard h;
    Bytes b = {0}, all = {0}, again = {0};
    HoardKey keys[5];
    ShelfRead r;
    SIZED(m, b, HOARD_CAP / 4);
    FILL(b, 7);
    hoard_open(&h, (Bytes){0});
    for (uint32_t i = 0; i < 5; i++) { HoardAsk a = hoard_ask("one"); HOARD_ONE(&a, i); keys[i] = hoard_key(&a); b.p[0] = (uint8_t)i; hoard_keep(&h, &keys[i], &b); }
    hoard_fill(m, &all, &h);
    hoard_close(&h);
    if (all.n > HOARD_CAP) bad("a hoard over its size");
    hoard_open(&h, all);
    if (h.all.n != 3 || !hoard_had(&h, &keys[2], &r) || r.n != b.n || r.p[0] != 2 || hoard_had(&h, &keys[4], &r)) bad("a hoard that holds something else");
    b.p[0] = 4;
    hoard_keep(&h, &keys[4], &b);
    if (!hoard_grew(&h)) bad("a hoard that did not grow");
    hoard_fill(m, &again, &h);
    hoard_close(&h);
    again.n -= 5;
    hoard_open(&h, again);
    if (h.all.n != 2 || !hoard_had(&h, &keys[2], &r) || !hoard_had(&h, &keys[4], &r)) bad("what was asked for is not what stays");
    hoard_close(&h);
    if (hoard_had(NULL, &keys[0], &r) || hoard_grew(NULL)) bad("something in no hoard");
}

static double past(double x) { static const double ODD[] = {0., -1., 1e300, -1e300, 1e-300, INFINITY, NAN}; return die(3) ? ((double)chance() * 2. - 0.5) * x : ODD[die(7)]; }
int main(int n, char **a) {
    if (n < 3) return 1;
    const bool odd = !strcmp(a[1], "odd");
    // `2/4`: only each fourth of what is odd, from the third on. What the others roll is rolled all the same.
    unsigned mine = 0, of = 1;
    if (n > 3 && (sscanf(a[3], "%u/%u", &mine, &of) != 2 || mine >= of)) return 1;
    const unsigned many = (unsigned)atoi(a[2]), threads = odd ? 2 : many;
    static const char *const SHIRT[] = {"spine_*", "clavicle", "upperarm:.6"};
    static const char *const WORDS[] = {"spine_*", "upperarm:.6", "thigh_l:0.4", "thigh_l:", "head:nan", "no_bone", "", ":", "*", "hand", "calf:-2", "\xc3\xa9", "pelvis:1e300"};
    Mem mem, *m = &mem;
    mem_open(m);
    const char *why = NULL;
    HumanRecipe h = of_kind("human", 3000);
    // Whom it is all tried on is c/human's, the same by any number of threads, and nine tenths of the time: made by four.
    Figure *f = person(m, skull_lore(m, 4), &h, 4, &why);
    if (!f) bad(why);
    (void)bone_of(f, "pelvis");
    const CreaseAsk ask = {.folds = 1.f, .wide = 0.05f, .out = 0.006f, .fine = 1};
    const RPlateRecipes suit = plates(m);
    const uint64_t whole = body_sum(f);
    const DressSewn skirt = round_sheet(m, 0.98f, 0.55f, 0.2f, 0.12f, 20, 7);
    if (!odd) {
        plumb(m, f, threads);
        pocketed(m, f, threads);
        cloaked(m, f, threads);
        pulled(m, f, threads);
        shirt(m, f, names(m, SHIRT, COUNT(SHIRT)), &ask, 0.006f, 4, threads, false);
        pressed(m, f, 0.24f, -0.02f, threads);
        swaying(m, f, &skirt, (RSwing){1., 0}, 8, 0.35f, threads, false);
        mended(m, f);
        if (threads == 1) hoard_alone(m);
        hoarded(m, f, &skirt, threads);
        Figure g = *f;
        g.joints = SAME_OF(m, f->joints);
        armour(m, &g, suit, threads, false);
        as_it_was(whole, body_sum(f), "who all of it was tried on");
    } else for (unsigned i = 0; i < many; i++) {
        if (getenv("SAY")) { printf("%u after %016llx at %ld s\n", i, (unsigned long long)sum, clock() / CLOCKS_PER_SEC); fflush(stdout); }
        Mem own;
        mem_open(&own);
        const bool now = i % of == mine;
        // A whole person, half of one, one without skin, and one without most bones.
        Figure g = *f;
        const uint32_t cut = die(6);
        if (cut == 1) { g.mesh.corners.n = g.mesh.corners.n / 6 * 3; g.mesh.from.n = g.mesh.corners.n / 3 + 1; g.mesh.layers.n = 0; }
        if (cut == 2 || cut == 3) { g.mesh = (Mesh){0}; g.skin.n = 0; g.morphs.n = 0; }
        if (cut == 3) g.joints.n = 3;
        g.joints = SAME_OF(&own, g.joints);
        // Rolled one after another: in what order a call's words are worked out is the compiler's.
        double x[8];
        uint32_t d[4];
        for (int k = 0; k < 8; k++) x[k] = past(1.);
        for (int k = 0; k < 4; k++) d[k] = die(1000);
        switch (i % 5) {
        case 0: case 1: {
            const char *on[3];
            for (int k = 0; k < 3; k++) on[k] = WORDS[die(i % 2 ? 3 : COUNT(WORDS))];
            const CreaseAsk o = {.folds = (float)(x[0] * 3.), .wide = (float)(x[1] * 0.1), .out = (float)(x[2] * 0.02), .fine = d[0] % 3};
            if (now) shirt(&own, &g, names(&own, on, 1 + d[1] % 3), &o, (float)(x[3] * 0.02), d[2] % 6, threads, true);
            break;
        }
        case 2: if (now) pressed(&own, &g, (float)(x[0] * 0.4), (float)(x[1] * 0.05), threads); break;
        case 3: {
            RPlateRecipes some = {0};
            for (int k = 0; k < 3; k++) {
                RPlateRecipe p = suit.p[die((uint32_t)suit.n)];
                double *const NUMBER[] = {&p.arc, &p.reach.c[0], &p.reach.c[1], &p.out, &p.thick, &p.rim, &p.round, &p.stiff, &p.keel, &p.flute, &p.bulge, &p.full, &p.lap, &p.yoke, &p.up.c[0], &p.up.c[2], &p.face.c[1], &p.flare.c[0]};
                for (int j = 0; j < 2; j++) { const uint32_t at = die(COUNT(NUMBER)); *NUMBER[at] = past(1.); };
                if (!die(3)) p.lames = die(9);
                if (!die(4)) p.flutes = die(40);
                if (!die(8)) p.along.n = 0;
                if (!die(8)) { RTexts odd_ = {0}; PUSH(&own, odd_, text_of(WORDS[die(COUNT(WORDS))])); p.along = odd_; }
                if (!die(8)) p.over.n = 0;
                PUSH(&own, some, p);
            }
            if (now) armour(&own, &g, some, threads, true);
            break;
        }
        default: {
            DressSewn s = round_sheet(&own, (float)(1. + x[0] * 0.2), (float)(x[1] * 0.8), (float)(x[2] * 0.3), (float)(x[3] * 0.2), 3 + d[0] % 14, 1 + d[1] % 6);
            if (!die(4)) s.held.n = 0;
            if (!die(6)) s.edges.n = 0;
            double *const STUFF[] = {&s.fabric.weight, &s.fabric.stretch, &s.fabric.shear, &s.fabric.bend, &s.fabric.air};
            if (!die(2)) *STUFF[d[3] % 5] = x[6];
            if (now) swaying(&own, &g, &s, (RSwing){x[4] * 2., d[2] % 9}, 2 + d[3] % 5, (float)x[5], threads, true);
        }
        }
        if (now) as_it_was(whole, body_sum(f), "who all of it was tried on");
        mem_close(&own);
    }
    printf("%zu made, %zu refused, %016llx\n", made, refused, (unsigned long long)sum);
    mem_close(m);
    return 0;
}
