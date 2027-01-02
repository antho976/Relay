// src/rig/check.rs in C (judge.h): bones, names, sides, weights and size. What is of one bone's name (twin, is_left, to_segment) is c/rig's.
#include <float.h>
#include "mimic/mimic.h"
#include "act/act.h"
#include "dress/harness.h"
#include "judge/judge.h"
#include "retarget/retarget.h"
#include "over/over.h"

const char *seam_wrong(Mem *m, const Figure *f, const char **fix);              // c/human/seam.c: neck.rs

/// Up to five of them, and how many more.
static const char *some(Mem *m, Words names) {
    const char *o = "";
    for (size_t i = 0; i < names.n && i < 5; i++) o = rig_words(m, "%s%s%s", o, i ? ", " : "", names.p[i]);
    return names.n > 5 ? rig_words(m, "%s and %zu more", o, names.n - 5) : o;
}
float judge_near_bone(const Figure *f, Pose g, size_t j, V3 p) {
    float best = len(sub(p, AT(g, j).t));
    for (size_t k = j + 1; k < f->joints.n; k++) if (f->joints.p[k].parent == j) best = leastf(best, to_segment(p, g.p[j].t, AT(g, k).t).far);
    return best;
}
/// As `{:?}` writes a float that has no more than some digits after its point.
static const char *with_point(Mem *m, float x) { const char *s = rig_num(m, x); return strpbrk(s, ".nN") ? s : rig_words(m, "%s.0", s); }
static float hundredth(float x) { return roundf(x * 100.f) / 100.f; }

/// A boot: its outside, the garments under it (those of lower numbers), its top, and which bones hold it.
typedef struct { uint32_t part, number; float top; Flags held; Bvh is; } Boot;
LIST(Boot, Boots);
/// Trousers that go into a boot and are too wide for it bulge out through its shaft, and hang in the air beside it. From each face of the
/// cloth in to the nearest bone of a boot: how far off the boot's outside is it, and how far under its top? (Over the top cloth may stand out.)
static void out_of_boots(Mem *m, const Figure *f, Pose g, const Ids *worn, float tall, unsigned threads, RigFindings *out) {
    const Ids *part = member_layer(&f->mesh, "part");
    const float k = tall / 1.75f, off = 0.012f * k, under = 0.05f * k;
    const uint32_t first = f->dress + f->cut;                // shoes and gloves are the parts from here to `sewn`
    const size_t faces = f->mesh.corners.n / 3;
    if (!part || f->sewn <= first) return;
    Mem own;
    mem_open(&own);
    Boots boots = {0};
    uint32_t most_ = 0;
    for (uint32_t b = first; b < f->sewn; b++) {
        Boot o = {.part = b, .top = -FLT_MAX};
        Tri3s l = {0};
        bool foot = false;
        SIZED(&own, o.held, f->joints.n);
        FILL(o.held, 0);
        for (size_t t = 0; t < faces; t++) if (AT(*part, t) == b) {
            Tri3 x;
            for (size_t c = 0; c < 3; c++) {
                const uint32_t v = f->mesh.corners.p[t * 3 + c];
                x.p[c] = AT(f->mesh.at, v);
                o.top = mostf(o.top, x.p[c].c[2]);
                for (int i = 0; i < HANGS; i++) if (AT(f->skin, v).c[i].by > 0.3f) AT(o.held, f->skin.p[v].c[i].bone) = 1;
            }
            o.number = AT(*worn, t) / 2;
            // Its lining shuts a hand under its top, over the cloth in it: that is no outside.
            if (AT(*worn, t) % 2 == 0) PUSH(&own, l, x);
        }
        for (size_t j = 0; j < o.held.n; j++) foot |= o.held.p[j] && !strncmp(f->joints.p[j].name, "foot_", 5);
        if (!foot || o.number < 2) continue;                 // a glove, or nothing under it
        o.is = bvh_new(&own, l, threads);
        most_ = most_ > o.number ? most_ : o.number;
        PUSH(&own, boots, o);
    }
    /// What of one garment is out of its boot.
    typedef struct { float area, far, low; size_t face; const Boot *boot; } Bulge;
    LIST(Bulge, Bulges);
    Bulges bulges = {0};
    SIZED(&own, bulges, most_ * boots.n);
    FILL(bulges, ((Bulge){.low = FLT_MAX}));
    for (size_t t = 0; boots.n && t < faces; t++) {
        const uint32_t is = AT(*worn, t), a = is / 2;
        if (!a || is % 2 || a >= most_ || (AT(*part, t) >= first && part->p[t] < f->sewn)) continue;
        V3 p[3], mid = {{0.f, 0.f, 0.f}}, in = mid;
        for (size_t c = 0; c < 3; c++) { p[c] = AT(f->mesh.at, AT(f->mesh.corners, t * 3 + c)); mid = add(mid, mul(p[c], 1.f / 3.f)); }
        float near = FLT_MAX;
        const Boot *boot = NULL;
        for (size_t b = 0; b < boots.n; b++) for (size_t j = 0; j < f->joints.n; j++) {
            const size_t up = f->joints.p[j].parent;
            if (up == NO_BONE || !boots.p[b].held.p[up]) continue;
            const V3 from = AT(g, up).t, to = AT(g, j).t;
            const ToLine s = to_segment(mid, from, to);
            if (s.far < near) { near = s.far; in = add(from, mul(sub(to, from), s.along)); boot = &boots.p[b]; }
        }
        Hit h;
        if (!boot || a >= boot->number || !(mid.c[2] < boot->top - under) || !(near > off)) continue;
        if (!bvh_ray(&boot->is, mid, mul(sub(in, mid), 1.f / near), near, &h) || h.t < off) continue;
        Bulge *o = &AT(bulges, a * boots.n + (size_t)(boot - boots.p));
        o->area += len(cross(sub(p[1], p[0]), sub(p[2], p[0]))) / 2.f;
        o->low = leastf(o->low, mid.c[2]);
        if (h.t > o->far) { o->far = h.t; o->face = t; o->boot = boot; }
    }
    for (uint32_t a = 1; a < most_; a++) {
        // Of a pair the worse.
        const Bulge *o = &AT(bulges, a * boots.n);
        for (size_t b = 1; b < boots.n; b++) if (AT(bulges, a * boots.n + b).area > o->area) o = &bulges.p[a * boots.n + b];
        if (!(o->area > 1.5e-3f * k * k)) continue;
        const uint32_t v = f->mesh.corners.p[o->face * 3], q = part->p[o->face], b = o->boot->part;
        const char *cloth = q < f->parts.n && *f->parts.p[q] ? f->parts.p[q] : "a garment", *shoe = b < f->parts.n && *f->parts.p[b] ? f->parts.p[b] : "the boot", *bone = AT(f->joints, AT(f->skin, v).c[0].bone).name;
        const V3 p = f->mesh.at.p[v];
        RigFinding x = {.check = "loose", .error = true,
            .message = rig_words(m, "%s comes out through %s: %.0f cm2 of it hang beside the shaft, up to %.0f cm off it and %.0f cm under its top, near %s at (%.2f, %.2f, %.2f)", cloth, shoe, (double)(o->area * 1e4f), (double)(o->far * 100.f), (double)((o->boot->top - o->low) * 100.f), bone, (double)p.c[0], (double)p.c[1], (double)p.c[2]),
            .fix = "it is wider than what it goes into: a closer fit= on it (\"regular\", \"slim\"), or tuck=False on the shoes, and it hangs over them"};
        PUSH(m, x.of, cloth);
        PUSH(m, x.of, bone);
        PUSH(m, *out, x);
    }
    mem_close(&own);
}

/// Whether a hand is brought to one of these in every clip (a pike beside a guard): it stands by itself only while nothing moves.
static bool reached(const Figure *f, Words of) {
    const Layer *part = mesh_layer(&f->mesh, "part");
    for (size_t k = 0; k < f->holds.n && part && part->data.kind == OF_U32; k++) {
        const Hold *h = f->holds.p[k];
        if (!h->has_on || !h->follows) continue;
        for (size_t t = 0; t < f->mesh.corners.n / 3; t++) {
            if (AT(f->skin, f->mesh.corners.p[t * 3]).c[0].bone != h->joint) continue;
            const char *name = AT(f->parts, AT(part->data.u32, t));
            for (size_t i = 0; i < of.n; i++) if (!strcmp(of.p[i], name)) return true;
        }
    }
    return false;
}
/// What was added to a body and goes through the floor the body itself stands on; NULL for none. `low`: the lowest point of all.
static const char *sunk(const Figure *f, float low) {
    const Layer *part = mesh_layer(&f->mesh, "part");
    const char *name = NULL;
    float body = FLT_MAX;
    for (size_t c = 0; c < f->mesh.corners.n && part && part->data.kind == OF_U32; c++) {
        const float z = AT(f->mesh.at, f->mesh.corners.p[c]).c[2];
        const uint32_t p = AT(part->data.u32, c / 3);
        if (!p) body = leastf(body, z);
        else if (z <= low && p < f->parts.n && *f->parts.p[p]) name = f->parts.p[p];
    }
    return low < 0.f && body < FLT_MAX && body > low * 0.1f ? name : NULL;
}
typedef struct { int is; uint16_t bone; } Whole;             // 0: not known, 1: of no one bone, 2: all of one
LIST(Whole, Wholes);
RigFindings judge_figure(Mem *m, const Figure *f, RigFindings cloth, unsigned threads) {
    RigFindings out = {0};
    hold_check(m, f, &out);
    bool let_go = false;
    for (size_t i = 0; i < f->clips.n; i++) let_go |= baked_whole(&f->clips.p[i]);
    if (!let_go) { RigFindings l = pieces_floating(m, f, threads); for (size_t i = 0; i < l.n; i++) if (!reached(f, l.p[i].of)) PUSH(m, out, l.p[i]); }
    #define SAY(check_, bad_, message_, fix_) PUSH(m, out, (RigFinding){.check = check_, .error = bad_, .message = message_, .fix = fix_})
    size_t faces = f->mesh.corners.n / 3, bones = f->joints.n;
    Pose g = rig_stands(m, f);
    Words roots = {0}, odd = {0}, sized = {0};
    for (size_t j = 0; j < bones; j++) {
        const Joint *b = &f->joints.p[j];
        if (b->parent == NO_BONE) PUSH(m, roots, b->name);
        if (strpbrk(b->name, " :|") && j >= f->guest.n) PUSH(m, odd, b->name);
        for (int k = 0; k < 3; k++) if (fabsf(b->rest.s.c[k] - 1.f) > 1e-3f) { PUSH(m, sized, b->name); break; }
    }
    if (roots.n > 1) SAY("root", true, rig_words(m, "%zu bones hang on nothing (%s); a game wants one root", roots.n, some(m, roots)), "hang them all on one root bone at the origin");
    else if (faces && bones && len(v3(g.p[0].t.c[0], g.p[0].t.c[1], 0.f)) > 0.02f) SAY("root", false, rig_words(m, "the root %s stands %.2f m from the origin", f->joints.p[0].name, (double)len(g.p[0].t)), "put the root bone on the floor at the origin, or a capsule in the game stands beside the body");
    if (odd.n) SAY("name", false, rig_words(m, "bone names with spaces or colons: %s", some(m, odd)), "use letters, digits and _; engines rename the rest");
    if (sized.n) SAY("scale", true, rig_words(m, "bones scaled at rest: %s", some(m, sized)), "a bone at rest is of size 1; scale the mesh and the bones' places instead");
    // Things let go (`physics.sim`): no body, but as many bones as there are things.
    if (let_go) {
        for (size_t i = 0; i < f->notes.n; i++) SAY("physics", false, f->notes.p[i], "say it in add(), if it matters");
        return out;
    }
    { const RigFindings l = mimic_judge(m, f, threads); for (size_t i = 0; i < l.n; i++) PUSH(m, out, l.p[i]); }
    const char *fix = "", *bad = seam_wrong(m, f, &fix);
    if (bad) SAY("neck", true, bad, fix);
    // Sides: a twin for each, mirrored across X.
    Words lone = {0}, skew = {0};
    size_t pairs = 0;
    // A socket needs no twin: nothing hangs on it, and it holds no skin or, whole, what is held there.
    Flags bare = {0}, lames = harness_lames(m, f), holds = {0};
    SIZED(m, bare, bones);
    SIZED(m, holds, bones);
    for (size_t j = 0; j < bones; j++) { bare.p[j] = faces > 0; holds.p[j] = 0; }
    for (size_t j = 0; j < bones; j++) if (f->joints.p[j].parent != NO_BONE) AT(bare, f->joints.p[j].parent) = 0;
    for (size_t v = 0; v < f->skin.n; v++) for (int k = 0; k < HANGS; k++) {
        Share s = f->skin.p[v].c[k];
        if (s.by >= 0.001f && s.by < 0.99f) AT(bare, s.bone) = 0;
        // (A bone that holds nothing, as a root on the floor, is no nearer one: below.)
        if (s.by > 0.2f) AT(holds, s.bone) = 1;
    }
    // Nor need the lames of a hand that holds something be where the other's are.
    for (size_t j = 0; j < bones; j++) {
        const char *t = AT(lames, j) ? NULL : rig_twin(m, f->joints.p[j].name);
        if (!t) continue;
        size_t k = rig_joint(f, t);
        if (k == NO_BONE) { if (!bare.p[j]) PUSH(m, lone, f->joints.p[j].name); continue; }
        pairs++;
        if (k <= j) continue;
        V3 p = AT(g, k).t;
        float off = len(sub(g.p[j].t, v3(-p.c[0], p.c[1], p.c[2])));
        if (off > 0.01f) PUSH(m, skew, rig_words(m, "%s by %.1f cm", f->joints.p[j].name, (double)(off * 100.f)));
    }
    // One arm by itself, as of who is seen from his own eyes, has no other side to be like: no pair at all, and most of its bones of that side.
    const bool one_arm = lone.n && !pairs && lone.n * 2 >= bones - 1;
    if (lone.n && !one_arm) SAY("sides", false, rig_words(m, "bones of one side with no twin: %s", some(m, lone)), "check the names' sides, so mirroring and moving clips to another body pair them");
    if (skew.n && faces) SAY("sides", false, rig_words(m, "left and right are not mirror images: %s", some(m, skew)), "build one side and mirror it, unless it is meant");
    if (!faces) return out;
    if (f->loose) SAY("weights", true, rig_words(m, "%zu points hang on no bone; they stay behind when the body moves", (size_t)f->loose), "add them again in a recipe with bone=\"auto\", or weights() of a body like it");
    // Not those of a garment: `cloth.wear` gives it up to eight itself, for it would tear at an elbow or a fork with four.
    Flags own = {0};
    SIZED(m, own, f->skin.n);
    FILL(own, 1);
    const Ids *worn = member_layer(&f->mesh, "worn"), *mat = member_layer(&f->mesh, "mat");
    if (worn) for (size_t c = 0; c < faces * 3; c++) if (AT(*worn, c / 3)) AT(own, f->mesh.corners.p[c]) = 0;
    size_t over = 0;
    for (size_t v = 0; v < f->skin.n; v++) { int n = 0; for (int k = 0; k < HANGS; k++) n += f->skin.p[v].c[k].by > 0.001f; over += own.p[v] && n > 4; }
    if (over) SAY("weights", false, rig_words(m, "%zu points hang on more than four bones", over), "fine for UE5 on a PC; phones and Godot's usual skin take four");
    V3 lo = v3(FLT_MAX, FLT_MAX, FLT_MAX), hi = v3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
    for (size_t v = 0; v < f->mesh.at.n; v++) { lo = lower(lo, f->mesh.at.p[v]); hi = upper(hi, f->mesh.at.p[v]); }
    // A point much nearer other bones than those that hold it: a hand's skin on a hip.
    float size = f->mesh.at.n ? len(sub(hi, lo)) : 1.f;
    // A cape hung from one bone was hung so: what is all of one bone is no skin that went astray.
    Wholes one = {0};
    Flags whole = {0};
    SIZED(m, whole, f->skin.n);
    FILL(whole, 0);
    if (mat) {
        SIZED(m, one, f->mats.n);
        for (size_t i = 0; i < one.n; i++) one.p[i] = (Whole){0};
        for (size_t c = 0; c < faces * 3 && c / 3 < mat->n; c++) {
            const Hang *h = &AT(f->skin, f->mesh.corners.p[c]);
            Whole is = {1, 0};
            for (int k = 0; k < HANGS && is.is == 1; k++) if (h->c[k].by > 0.99f) is = (Whole){2, h->c[k].bone};
            if (mat->p[c / 3] >= one.n) continue;
            Whole *o = &one.p[mat->p[c / 3]];
            if (!o->is) *o = is; else if (o->is == 2 && !(is.is == 2 && is.bone == o->bone)) o->is = 1;
        }
        for (size_t c = 0; c < faces * 3 && c / 3 < mat->n; c++) AT(whole, f->mesh.corners.p[c]) = mat->p[c / 3] < one.n && one.p[mat->p[c / 3]].is == 2;
    }
    size_t far = 0, first = NO_BONE;
    Flags ends = {0};
    SIZED(m, ends, bones);
    FILL(ends, 1);
    for (size_t j = 0; j < bones; j++) if (f->joints.p[j].parent != NO_BONE) AT(ends, f->joints.p[j].parent) = 0;
    for (size_t v = 0; v < f->skin.n; v++) {
        if (whole.p[v]) continue;
        V3 p = AT(f->mesh.at, v);
        float held = FLT_MAX;
        for (int k = 0; k < HANGS; k++) if (f->skin.p[v].c[k].by > 0.2f) held = leastf(held, judge_near_bone(f, g, f->skin.p[v].c[k].bone, p));
        // Far alone is no fault (the top of a head): some other bone must be much the nearer.
        if (!(held < FLT_MAX && held > size * 0.18f)) continue;
        bool nearer = false;
        // (A bone nothing hangs on says nowhere how long it is: to it belongs what lies on beyond it, away from the bone it hangs on.)
        for (int k = 0; k < HANGS && !nearer; k++) {
            const size_t j = f->skin.p[v].c[k].bone;
            if (!(f->skin.p[v].c[k].by > 0.2f) || !AT(ends, j)) continue;
            const size_t up = f->joints.p[j].parent;
            const V3 on = up == NO_BONE ? v3(0.f, 0.f, 0.f) : sub(AT(g, j).t, AT(g, up).t), to = sub(p, AT(g, j).t);
            nearer = up == NO_BONE || dot(on, to) > 0.5f * len(on) * len(to);
        }
        if (nearer) continue;
        for (size_t j = 0; j < bones && !nearer; j++) nearer = holds.p[j] && judge_near_bone(f, g, j, p) < held * 0.3f;
        if (!nearer) continue;
        if (!far++) first = v;
    }
    if (far > f->skin.n / 200) {
        V3 p = AT(f->mesh.at, first);
        SAY("weights", false, rig_words(m, "%zu points are held by bones far from them; one at [%s, %s, %s] by %s", far, with_point(m, hundredth(p.c[0])), with_point(m, hundredth(p.c[1])), with_point(m, hundredth(p.c[2])), AT(f->joints, f->skin.p[first].c[0].bone).name),
            "look at art_film with paint=\"weights\", or name the bone of what is added");
    }
    if (!f->mesh.at.n) return out;
    float tall = hi.c[2] - lo.c[2];
    if (worn) out_of_boots(m, f, g, worn, tall, threads, &out);
    // What lies on the floor, a snake or a worm, is long and not tall.
    const float longest = mostf(tall, mostf(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]));
    if (!(longest >= 0.05f && tall <= 30.f)) SAY("size", false, rig_words(m, "it is %.2f m tall", (double)tall), "check the units it was exported in; a person is about 1.8 m");
    judge_stands(m, f, g, tall, &out);
    // What a hand holds has its middle where that is.
    bool held = rig_joint(f, "gun") != NO_BONE || rig_joint(f, "trigger") != NO_BONE;
    // A coat on the bones of who wears it begins where it begins: the feet are on the floor, and no skin of it goes down to them.
    float foot = FLT_MAX;
    for (size_t j = 1; j < bones; j++) foot = leastf(foot, AT(g, j).t.c[2]);
    held = held || one_arm || (lo.c[2] > 0.f && foot < lo.c[2] - 0.05f * tall && foot > -0.05f * tall);
    if (bones > 1 && !held && fabsf(lo.c[2]) > 0.05f * mostf(tall, 0.2f) && lo.c[2] > -0.5f * tall) {
        const char *thing = sunk(f, lo.c[2]);
        if (thing) SAY("ground", false, rig_words(m, "%s goes %.2f m through the floor", thing, (double)-lo.c[2]), "where it is put is its origin, a weapon's is its grip and not its foot: raise it by that much");
        else SAY("ground", false, rig_words(m, "its lowest point is at z = %.2f m", (double)lo.c[2]), "stand it on z = 0, unless it flies or is only arms");
    }
    // It faces the way its toes, or the skin of its feet, point from its ankles.
    V2 ahead;
    if (moved_ahead(m, f, &ahead) && ahead.c[1] > 0.7f) SAY("facing", true, "it faces +Y; relay-art and glTF want a body to face -Y", "turn it half round before it is rigged (art_convert turn=180)");
    if (moved_swapped(m, f)) SAY("sides", false, "its bones named left are on its right", "swap the names, or mirror the body; clips moved with use() allow for it");
    for (size_t i = 0; i < cloth.n; i++) SAY("cloth", cloth.p[i].error, cloth.p[i].message, cloth.p[i].fix);
    for (size_t i = 0; i < f->notes.n; i++) {
        static const char *const UNPAINTED = "skin(), stain() and ink() are painted by texture(), and it has none: nothing of them is there";
        bool skin = !strcmp(f->notes.p[i], UNPAINTED);
        if (retarget_told(f->notes.p[i])) continue;
        if (!strncmp(f->notes.p[i], "LOD", 3)) { SAY("lod_lost", false, f->notes.p[i], "a larger share of the triangles in lods=, or fewer, simpler parts of it"); continue; }
        SAY(skin ? "skin" : "file", false, f->notes.p[i], skin ? "f.texture(tex.body(f)) for a human(), f.texture({\"its skin material\": tex.like(\"skin\")}) for another" : "see to it where the file was made, if it matters");
    }
    broken_sort(m, &out);
    return out;
}
