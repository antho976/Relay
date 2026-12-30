// A face that is there, whoever made it, looked at in its shapes: does an eye shut, does skin go into it, do teeth come through the lips.
#include "mimic/in.h"
#include <ctype.h>

bool mimic_word(const char *name, const char *word) {
    const size_t n = strlen(word);
    for (; *name; name++) { size_t i = 0; while (i < n && name[i] && tolower((unsigned char)name[i]) == word[i]) i++; if (i == n) return true; }
    return false;
}
typedef struct { MimicEye e; Ids near; Tris cover; Flags seen; float each; size_t open; } Look;      // near: the points round it; cover: the faces that hide it; seen: by direction, whether one sees the ball there at rest
typedef struct { const Figure *f; Ids mat; Look eye[2]; Ids lips; Tris skin, all, teeth; Flags behind; float size; MimicLook *out; const Morph *const *of; const Morph *open; Mem *own; } Judge;
enum { WAYS = 1400 };
static V3 way_of(const MimicEye *e, size_t i) {
    const float z = 1.f - 0.75f * ((float)i + 0.5f) / (float)WAYS, a = 2.3999632f * (float)i, c = sqrtf(mostf(1.f - z * z, 0.f));
    return add(mul(e->ahead, z), add(mul(e->across, c * cosf(a)), mul(e->up, c * sinf(a))));
}
static Tri3s laid(Mem *m, V3s at, Tris t) { Tri3s o = {0}; for (size_t i = 0; i < t.n; i++) PUSH(m, o, ((Tri3){{AT(at, t.p[i].v[0]), AT(at, t.p[i].v[1]), AT(at, t.p[i].v[2])}})); return o; }
static bool thin(const char *name) { return mimic_word(name, "lash") || mimic_word(name, "hair") || mimic_word(name, "brow") || mimic_word(name, "beard") || mimic_word(name, "water") || mimic_word(name, "tear") || mimic_word(name, "wet") || mimic_word(name, "cornea") || mimic_word(name, "lens"); }
static bool teeth_is(const char *name) { return mimic_word(name, "teeth") || mimic_word(name, "tooth") || mimic_word(name, "fang") || mimic_word(name, "tusk"); }

/// What of the skin has a tooth right before it, seen from its outside: how far.
static float before(const Bvh *teeth, const Bvh *skin, V3 p, V3 n, float size) {
    Hit t; const V3 o = add(p, mul(n, 1e-4f * size));
    static const V3 OUT[4] = {{{0.f, -1.f, 0.f}}, {{0.6f, -0.8f, 0.f}}, {{-0.6f, -0.8f, 0.f}}, {{0.f, -0.8f, 0.6f}}};
    if (!bvh_ray(teeth, o, n, 0.05f * size, &t) || bvh_meets(skin, o, n, t.t)) return 0.f;
    // And one sees it: what stands before one lip may lie behind the other.
    const V3 a = add(o, mul(n, t.t + 1e-3f * size));
    for (int i = 0; i < 4; i++) if (!bvh_meets(skin, a, OUT[i], 4.f * size) && !bvh_meets(teeth, a, OUT[i], 4.f * size)) return t.t;
    return 0.f;
}
static V3s outward(Mem *m, V3s at, Tris t) {
    V3s o = {0}; SIZED(m, o, at.n); FILL(o, mimic_none());
    for (size_t i = 0; i < t.n; i++) { const V3 a = AT(at, t.p[i].v[0]), n = cross(sub(AT(at, t.p[i].v[1]), a), sub(AT(at, t.p[i].v[2]), a)); for (int k = 0; k < 3; k++) o.p[t.p[i].v[k]] = add(o.p[t.p[i].v[k]], n); }
    return o;
}
static void eye_looks(Mem *m, const Judge *j, int side, V3s at, bool shuts, MimicLook *o) {
    const Look *l = &j->eye[side]; const MimicEye *e = &l->e;
    if (!e->is) return;
    if (shuts && l->open >= 12) {
        const Bvh skin = bvh_new(m, laid(m, at, l->cover), 1); V3 sum = mimic_none(); size_t many = 0;
        for (size_t i = 0; i < WAYS; i++) { const V3 w = way_of(e, i); if (mimic_seen(e, &skin, w) && mimic_seen(e, &skin, unit(add(w, mul(e->up, 0.04f))))) { many++; sum = add(sum, w); } }
        // The very corner, where the wet of an eye lies, is let be, and a line as thin as a hair.
        if (many * 11 > l->open) { o->bare = (float)many * l->each; o->bare_at = add(e->mid, mul(unit(sum), e->r)); }
    }
    size_t many = 0; float deep = 0.f; V3 where = mimic_none(); Bvh skin = {0};
    for (size_t i = 0; i < l->near.n; i++) {
        const uint32_t v = l->near.p[i]; const V3 a = sub(j->f->mesh.at.p[v], e->mid), b = sub(at.p[v], e->mid); const float was = len(a), is = len(b);
        if (!(is > 1e-9f) || dot(b, e->ahead) < 0.3f * is || was < mimic_round(e, mul(a, 1.f / was)) - 0.01f * e->r) continue;
        const float in = mimic_round(e, mul(b, 1.f / is)) - is;
        if (in <= 0.08f * e->r) continue;
        // In a fold nobody sees it: it is one where the ball comes out there.
        if (!skin.nodes.n) skin = bvh_new(m, laid(m, at, l->cover), 1);
        // Nor that a lid's edge has it before itself: farther on it is hidden then.
        const V3 way = mul(b, 1.f / is), off = sub(way, mul(e->ahead, dot(way, e->ahead))), on = unit(add(way, mul(unit(off), len(off) > 0.f ? 0.14f : 0.f)));
        if (mimic_seen(e, &skin, way) && mimic_seen(e, &skin, on)) { many++; if (in > deep) { deep = in; where = at.p[v]; } }
    }
    if (many >= 3 && deep > o->sunk) { o->sunk = deep; o->sunk_at = where; }
}
static void mouth_looks(Mem *m, const Judge *j, V3s at, MimicLook *o) {
    if (!j->teeth.n || !j->lips.n) return;
    const Bvh teeth = bvh_new(m, laid(m, at, j->teeth), 1), skin = bvh_new(m, laid(m, at, j->skin), 1); const V3s up = outward(m, at, j->skin); size_t many = 0;
    for (size_t i = 0; i < j->lips.n; i++) {
        const uint32_t v = j->lips.p[i]; const float l = len(up.p[v]);
        if (AT(j->behind, i) || !(l > 0.f) || up.p[v].c[1] > -0.35f * l) continue;
        const float d = before(&teeth, &skin, at.p[v], mul(up.p[v], 1.f / l), j->size);
        if (d > 0.004f * j->size) { many++; if (d > o->through) { o->through = d; o->through_at = at.p[v]; } }
    }
    if (many < 3) o->through = 0.f;
    // Under the jaw: what had skin below it at rest, went with the jaw and has none now.
    if (!strncmp(o->shape, "jaw", 3) && !(o->through > 0.f)) {
        const V3 down = v3(0.f, 0.f, -1.f); const Bvh all = bvh_new(m, laid(m, at, j->all), 1); Bvh rest = {0}; Flags seen = {0}; float far = 0.f; V3 where = mimic_none(); size_t bare = 0;
        SIZED(m, seen, at.n); FILL(seen, 0);
        for (size_t i = 0; i < j->teeth.n; i++) for (int c = 0; c < 3; c++) {
            const uint32_t v = j->teeth.p[i].v[c]; const V3 p = at.p[v], was = AT(j->f->mesh.at, v); Hit t; Near n;
            if (seen.p[v] || was.c[2] - p.c[2] < 0.02f * j->size) continue;
            seen.p[v] = 1;
            // Inside the throat nothing is under it for long either.
            if (bvh_ray(&all, p, down, 4.f * j->size, &t) || bvh_ray(&all, p, v3(0.f, -0.6f, -0.8f), 4.f * j->size, &t)) continue;
            if (!rest.nodes.n) rest = bvh_new(m, laid(m, j->f->mesh.at, j->all), 1);
            if (!bvh_ray(&rest, was, down, 4.f * j->size, &t)) continue;
            bare++;
            if (bvh_nearest(&all, p, FAR_OFF, &n) && n.d > far) { far = n.d; where = p; }
        }
        if (bare >= 3 && far > 0.004f * j->size) { o->through = far; o->through_at = where; o->under = true; }
    }
}
static void judge_some(void *of, size_t from, size_t to) {
    const Judge *j = of;
    for (size_t i = from; i < to; i++) {
        Mem *m = &j->own[i]; const Morph *x = j->of[i]; V3s at = COPY_OF(m, j->f->mesh.at); MimicLook *o = &j->out[i]; const char *name = speak_NAMES[speak_shape(x->name)]; const bool shuts = !strncmp(name, "eyeBlink", 8);
        for (size_t k = 0; k < x->moves.n; k++) AT(at, x->moves.p[k].v) = add(AT(at, x->moves.p[k].v), x->moves.p[k].by);
        // Lips that close are for a jaw that is open.
        if (!strcmp(name, "mouthClose") && j->open) for (size_t k = 0; k < j->open->moves.n; k++) AT(at, j->open->moves.p[k].v) = add(AT(at, j->open->moves.p[k].v), j->open->moves.p[k].by);
        for (int s = 0; s < 2; s++) if (!strncmp(name, "eye", 3) || !strncmp(name, "cheek", 5) || !strncmp(name, "brow", 4)) eye_looks(m, j, s, at, shuts && (name[8] == 'R') == s, o);
        if (!strncmp(name, "mouth", 5) || !strncmp(name, "jaw", 3)) mouth_looks(m, j, at, o);
    }
}
MimicLooks mimic_looks(Mem *to, const Figure *f, unsigned threads) {
    Mem own, *m = &own, each[SPEAK_SHAPES]; Judge j = {.f = f, .own = each}; const Mesh *g = &f->mesh; MimicLooks out = {0}; const Morph *of[SPEAK_SHAPES]; size_t n = 0; MimicLook said[SPEAK_SHAPES];
    if (!f->morphs.n || g->corners.n != faces_of(g) * 3 || f->skin.n != g->at.n) return out;
    for (size_t i = 0; i < f->morphs.n && n < SPEAK_SHAPES; i++) { const int s = speak_shape(f->morphs.p[i].name); if (s < 0 || s >= SPEAK_RECORDED || !strcmp(speak_NAMES[s], "tongueOut")) continue; of[n] = &f->morphs.p[i]; said[n++] = (MimicLook){.shape = f->morphs.p[i].name}; if (!strcmp(f->morphs.p[i].name, "jawOpen")) j.open = &f->morphs.p[i]; }
    if (!n) return out;
    mem_open(m);
    const Ids *mat = open_ids(g, "mat", BY_FACE); const Pose stands = rig_stands(m, f); size_t bone[2] = {rig_joint(f, "eye_l"), rig_joint(f, "eye_r")}; Ids whose = {0};
    #define NAME(t) (mat && AT(*mat, t) < f->mats.n ? f->mats.p[mat->p[t]] : "")
    SIZED(m, whose, g->at.n); FILL(whose, 0);
    for (size_t v = 0; v < g->at.n; v++) for (int s = 0; s < 2; s++) if (bone[s] != NO_BONE && f->skin.p[v].c[0].bone == bone[s] && f->skin.p[v].c[0].by > 0.98f) whose.p[v] = (uint32_t)s + 1;
    // ---- eyes
    for (int s = 0; s < 2; s++) {
        Look *l = &j.eye[s]; V3s ball = {0}; Tri3s t = {0}; Flags in = {0};
        if (bone[s] == NO_BONE) continue;
        for (size_t v = 0; v < g->at.n; v++) if (whose.p[v] == (uint32_t)s + 1) PUSH(m, ball, g->at.p[v]);
        MimicEye *e = &l->e;
        if (!mimic_ball(ball, &e->mid, &e->r) || len(sub(e->mid, AT(stands, bone[s]).t)) > 0.6f * e->r) continue;
        e->ahead = v3(0.f, -1.f, 0.f); e->up = v3(0.f, 0.f, 1.f); e->across = v3(s ? -1.f : 1.f, 0.f, 0.f);
        SIZED(m, in, g->at.n); FILL(in, 0);
        for (size_t k = 0; k < faces_of(g); k++) {
            const uint32_t *v = &AT(g->corners, k * 3 + 2) - 2; const char *name = NAME(k);
            if (whose.p[v[0]] == (uint32_t)s + 1) { PUSH(m, t, open_tri(g, k)); continue; }
            if (whose.p[v[0]] || thin(name)) continue;
            if (len(sub(g->at.p[v[0]], e->mid)) > 12.f * e->r) continue;
            PUSH(m, l->cover, ((Tri){{v[0], v[1], v[2]}}));
            for (int c = 0; c < 3; c++) if (!in.p[v[c]] && len(sub(g->at.p[v[c]], e->mid)) < 1.6f * e->r) { in.p[v[c]] = 1; PUSH(m, l->near, v[c]); }
        }
        e->ball = bvh_new(m, t, threads); e->is = l->cover.n > 0;
        if (!e->is) continue;
        const Bvh skin = bvh_new(m, laid(m, g->at, l->cover), threads);
        for (size_t i = 0; i < WAYS; i++) l->open += mimic_seen(e, &skin, way_of(e, i));
        l->each = 2.f * 3.14159265f * 0.75f * e->r * e->r / (float)WAYS;
    }
    // ---- lips: skin round the teeth
    Box3 b = {{{FAR_OFF, FAR_OFF, FAR_OFF}}, {{-FAR_OFF, -FAR_OFF, -FAR_OFF}}}; Flags on = {0};
    for (size_t k = 0; k < faces_of(g); k++) if (teeth_is(NAME(k))) { const Tri3 t = open_tri(g, k); PUSH(m, j.teeth, ((Tri){{AT(g->corners, k * 3), AT(g->corners, k * 3 + 1), AT(g->corners, k * 3 + 2)}})); for (int c = 0; c < 3; c++) { b.lo = lower(b.lo, t.p[c]); b.hi = upper(b.hi, t.p[c]); } }
    if (j.teeth.n) {
        const V3 wide = sub(b.hi, b.lo); j.size = 2.f * wide.c[0];
        SIZED(m, on, g->at.n); FILL(on, 0);
        for (size_t k = 0; k < faces_of(g); k++) {
            const uint32_t *v = &AT(g->corners, k * 3 + 2) - 2; const V3 p = g->at.p[v[0]]; const char *name = NAME(k);
            if (whose.p[v[0]] || thin(name) || teeth_is(name) || mimic_word(name, "mouth") || mimic_word(name, "gum") || mimic_word(name, "tongue")) continue;
            if (p.c[2] < b.hi.c[2] && p.c[2] > b.lo.c[2] - 3.f * j.size && fabsf(p.c[1] - b.lo.c[1]) < 3.f * j.size) PUSH(m, j.all, ((Tri){{v[0], v[1], v[2]}}));
            if (p.c[0] < b.lo.c[0] - 0.3f * wide.c[0] || p.c[0] > b.hi.c[0] + 0.3f * wide.c[0] || p.c[2] < b.lo.c[2] - 0.4f * wide.c[0] || p.c[2] > b.hi.c[2] + 0.4f * wide.c[0] || p.c[1] > b.hi.c[1] || p.c[1] < b.lo.c[1] - wide.c[0]) continue;
            PUSH(m, j.skin, ((Tri){{v[0], v[1], v[2]}}));
            for (int c = 0; c < 3; c++) if (!on.p[v[c]]) { on.p[v[c]] = 1; PUSH(m, j.lips, v[c]); }
        }
        const Bvh skin = bvh_new(m, laid(m, g->at, j.skin), threads); const V3s up = outward(m, g->at, j.skin);
        // A tusk is to stand out: what does at rest is no tooth that comes through.
        { size_t many; const Ids of = mimic_pieces(m, g, &many); const Bvh all = bvh_new(m, laid(m, g->at, j.teeth), threads); Flags out_ = {0}; Tris in = {0}; SIZED(m, out_, many); FILL(out_, 0);
          for (size_t i = 0; i < j.lips.n; i++) {
              const uint32_t v = j.lips.p[i]; const V3 u = up.p[v]; const float l = len(u); Hit t;
              if (l > 0.f && u.c[1] < -0.35f * l && bvh_ray(&all, add(g->at.p[v], mul(u, 1e-4f * j.size / l)), mul(u, 1.f / l), 0.1f * j.size, &t) && !bvh_meets(&skin, add(g->at.p[v], mul(u, 1e-4f * j.size / l)), mul(u, 1.f / l), t.t)) out_.p[AT(of, AT(j.teeth, t.tri).v[0])] = 1;
          }
          for (size_t i = 0; i < j.teeth.n; i++) if (!out_.p[of.p[j.teeth.p[i].v[0]]]) PUSH(m, in, j.teeth.p[i]);
          j.teeth = in; }
        const Bvh teeth = bvh_new(m, laid(m, g->at, j.teeth), threads);
        // What has teeth before it as it stands is made so: a tusk, the back of a lip.
        for (size_t i = 0; i < j.lips.n; i++) { const V3 u = up.p[j.lips.p[i]]; const float l = len(u); PUSH(m, j.behind, l > 0.f && before(&teeth, &skin, g->at.p[j.lips.p[i]], mul(u, 1.f / l), j.size) > 0.f); }
    }
    #undef NAME
    j.out = said; j.of = of;
    for (size_t i = 0; i < n; i++) mem_open(&each[i]);
    share(n, 1, threads, judge_some, &j);
    for (size_t i = 0; i < n; i++) { mem_close(&each[i]); PUSH(to, out, said[i]); }
    mem_close(m);
    return out;
}
RigFindings mimic_judge(Mem *m, const Figure *f, unsigned threads) {
    const MimicLooks l = mimic_looks(m, f, threads); RigFindings out = {0};
    for (int kind = 0; kind < 3; kind++) {
        size_t worst = SIZE_MAX; float most_ = 0.f; const char *others = ""; Words of = {0};
        for (size_t i = 0; i < l.n; i++) { const float x = kind == 0 ? l.p[i].bare : kind == 1 ? l.p[i].sunk : l.p[i].through; if (x > most_) { most_ = x; worst = i; } }
        if (worst == SIZE_MAX) continue;
        for (size_t i = 0; i < l.n; i++) if (i != worst && (kind == 0 ? l.p[i].bare : kind == 1 ? l.p[i].sunk : l.p[i].through) > 0.f) others = rig_words(m, "%s%s%s", others, *others ? ", " : "; also in ", l.p[i].shape);
        const MimicLook *x = &l.p[worst]; const V3 at = kind == 0 ? x->bare_at : kind == 1 ? x->sunk_at : x->through_at;
        const char *where = rig_words(m, "(%.3f, %.3f, %.3f)", (double)at.c[0], (double)at.c[1], (double)at.c[2]);
        PUSH(m, of, x->shape);
        PUSH(m, out, ((RigFinding){.check = "face", .of = of,
            .message = kind == 0 ? rig_words(m, "the lids do not meet: in %s, whole, %.1f mm2 of the eye are seen near %s%s", x->shape, (double)(most_ * 1e6f), where, others) : kind == 1 ? rig_words(m, "skin goes into the eye: %.1f mm deep in %s near %s%s", (double)(most_ * 1e3f), x->shape, where, others) : rig_words(m, "teeth come through the %s: by %.1f mm in %s near %s%s", x->under ? "skin under the jaw" : "lips", (double)(most_ * 1e3f), x->shape, where, others),
            .fix = kind == 0 ? "art_rig(path, face=true) shows it. A lid turns about the middle of the ball until it lies on the other; f.mimic() makes the shapes of a face anew from its skin" : kind == 1 ? "a lid goes round the ball, not straight down; f.mimic() makes the shapes of a face anew from its skin" : x->under ? "the skin of the throat stays where the jaw goes down: f.mimic() makes the shapes of a face anew from its skin; much={..} lets a shape go less far" : "f.mimic(much={..}) lets a shape go less far; else the teeth lie farther back"}));
    }
    return out;
}
Clip mimic_clip(Mem *m, const Figure *f, Words only, Words *names) {
    Clip c = {.name = "face", .fps = 1.f}; const Pose rest = rig_rest(m, f); Ats of = {0};
    PUSH(m, c.frames, rest); PUSH(m, *names, "at rest");
    for (int s = 0; s < SPEAK_SHAPES; s++) for (size_t i = 0; i < f->morphs.n; i++) if (!strcmp(f->morphs.p[i].name, speak_NAMES[s])) {
        bool in = !only.n;
        for (size_t k = 0; k < only.n; k++) in |= !strncmp(speak_NAMES[s], only.p[k], strlen(only.p[k]));
        if (!in) continue;
        PUSH(m, of, i); PUSH(m, *names, f->morphs.p[i].name); PUSH(m, c.frames, rest);
    }
    for (size_t k = 0; k < c.frames.n; k++) {
        Floats x = {0}; SIZED(m, x, f->morphs.n); FILL(x, 0.f);
        for (size_t i = 0; k && i < f->morphs.n; i++) if (of.p[k - 1] == i || (!strcmp(f->morphs.p[i].name, "jawOpen") && !strcmp(f->morphs.p[of.p[k - 1]].name, "mouthClose"))) x.p[i] = 1.f;
        PUSH(m, c.morphs, x);
    }
    return c;
}
