// See match.h.
#include "review/match_in.h"
#include "review/bones.h"
#include "render/opts.h"

enum { MEASURED = 720, SHOWN = 440 };                       // the longest side the two are measured at, and shown at, in pixels

// ---- words and numbers of the answer
static Doc *say_real(Mem *m, float x) {
    char room[REAL_ROOM];
    if (!isfinite(x)) return stuff_doc_none(m);
    size_t n = real32_text(x, room);
    Json j = {.kind = JSON_NUMBER, .n = n, .text = ask_say(m, "%.*s", (int)n, room)};
    return stuff_doc(m, &j);
}
static Doc *say_names(Mem *m, const BodyNames *n) { Doc *l = stuff_doc_list(m); for (size_t i = 0; i < n->n; i++) stuff_doc_add(m, l, stuff_doc_text(m, n->p[i])); return l; }
static float unit_(float x) { return withinf(x, 0.f, 1.f); }
Doc *match_scores(Mem *m, const float of[4]) {
    static const char *const NAMES[5] = {"all", "shape", "colour", "detail", "light"};
    float s[5];
    Doc *d = stuff_doc_object(m);
    for (int i = 0; i < 4; i++) s[i + 1] = unit_(of[i]);
    s[0] = s[1] * 0.4f + s[2] * 0.25f + s[3] * 0.2f + s[4] * 0.15f;
    for (int i = 0; i < 5; i++) stuff_doc_set(m, d, NAMES[i], stuff_doc_whole(m, place((double)roundf(unit_(s[i]) * 100.f))));
    return d;
}
static Doc *say_aim(Mem *m, const AimCam *a) {
    const float of[7] = {a->turn, a->tilt, a->roll, a->deep, a->size, a->at[0], a->at[1]};
    Doc *l = stuff_doc_list(m);
    for (int i = 0; i < 7; i++) stuff_doc_add(m, l, say_real(m, of[i]));
    return l;
}
static Doc *say_faults(Mem *m, const MatchFaults *f) {
    Doc *l = stuff_doc_list(m);
    for (size_t i = 0; i < f->n; i++) { Doc *two = stuff_doc_list(m); stuff_doc_add(m, two, stuff_doc_text(m, f->p[i].key)); stuff_doc_add(m, two, stuff_doc_text(m, f->p[i].text)); stuff_doc_add(m, l, two); }
    return l;
}
/// What both kinds of match say alike; `widths`: what the widths are called.
static void tell(Mem *m, Doc *said, const MatchFaults *f, const MatchInside *in, const ApartGround *g, float metre, const char *widths) {
    BodyNames shape = {0};
    for (size_t i = 0; i < f->n; i++) PUSH(m, shape, ask_say(m, "%zu. %s", i + 1, f->p[i].text));
    if (shape.n) stuff_doc_set(m, said, "shape", say_names(m, &shape));
    if (in->colour.n) stuff_doc_set(m, said, "colour", say_names(m, &in->colour));
    if (in->detail.n) stuff_doc_set(m, said, "detail", say_names(m, &in->detail));
    if (in->light.n) stuff_doc_set(m, said, "light", say_names(m, &in->light));
    ApartWides rows = sides_widths(m, g, 10);
    float least_ = 0.03f * sides_high(g);
    bool any = false;
    for (size_t i = 0; i < rows.n; i++) any |= fabsf(rows.p[i].want - rows.p[i].mine) > least_;
    if (!any) return;
    Doc *d = stuff_doc_object(m), *of[3] = {stuff_doc_list(m), stuff_doc_list(m), stuff_doc_list(m)};
    for (size_t i = 0; i < rows.n; i++) {
        stuff_doc_add(m, of[0], stuff_doc_real(m, measure_near(rows.p[i].at, 100.)));
        stuff_doc_add(m, of[1], stuff_doc_real(m, round(measure_cm(rows.p[i].want * metre))));
        stuff_doc_add(m, of[2], stuff_doc_real(m, round(measure_cm(rows.p[i].mine * metre))));
    }
    stuff_doc_set(m, d, "down", of[0]);
    stuff_doc_set(m, d, "reference", of[1]);
    stuff_doc_set(m, d, "yours", of[2]);
    stuff_doc_set(m, said, widths, d);
}

// ---- the picture
static Rgbas as_picture(Mem *m, const Flags *on) { Rgbas px = {0}; SIZED(m, px, on->n); for (size_t i = 0; i < px.n; i++) px.p[i] = on->p[i] ? (Rgba){{255, 255, 255, 255}} : (Rgba){{0, 0, 0, 255}}; return px; }
static bool edge(const Rgbas *a, size_t i, const size_t to[2]) {
    size_t x = i % to[0], y = i / to[0];
#define OFF(j) (AT(*a, j).c[0] < 128)
    return !OFF(i) && ((x && OFF(i - 1)) || (x + 1 < to[0] && OFF(i + 1)) || (y && OFF(i - to[0])) || (y + 1 < to[1] && OFF(i + to[0])));
#undef OFF
}
/// The reference, mine beside it, and mine with what differs marked: red where only the reference is, blue where only mine is, and the
/// faults by their numbers.
static SeePaper drawn(Mem *m, const ApartGround *g, const Rgbas *shot, const MatchFaults *f) {
    static const char *const HEADS[3] = {"REFERENCE", "YOURS", "RED MISSING BLUE TOO MUCH"};
    float k = leastf((float)SHOWN / (float)(g->w > g->h ? g->w : g->h), 1.f);
    size_t to[2] = {place((double)roundf((float)g->w * k)), place((double)roundf((float)g->h * k))};
    for (int i = 0; i < 2; i++) if (!to[i]) to[i] = 1;
    enum { TOP = 9 };
    SeePaper p = see_paper(m, to[0] * 3 + 8, to[1] + TOP);
    Rgbas a = as_picture(m, &g->want.on), b = as_picture(m, &g->mine.on), want = snap_shrink(m, g->w, g->h, &AT(g->want.px, 0), to, g->threads), mine = snap_shrink(m, g->w, g->h, &AT(*shot, 0), to, g->threads);
    a = snap_shrink(m, g->w, g->h, &AT(a, 0), to, g->threads);
    b = snap_shrink(m, g->w, g->h, &AT(b, 0), to, g->threads);
    int64_t wide_ = (int64_t)to[0] + 4;
    for (size_t i = 0; i < to[0] * to[1]; i++) {
        int64_t x = (int64_t)(i % to[0]), y = (int64_t)(i / to[0]) + TOP;
        Rgba c = AT(mine, i);
        bool line = edge(&a, i, to), is = a.p[i].c[0] >= 128, own = AT(b, i).c[0] >= 128;
        see_dot(&p, x, y, AT(want, i));
        // The cut the numbers come from, so that a wrong one is seen.
        if (line) see_dot(&p, x, y, (Rgba){{90, 220, 255, 170}});
        see_dot(&p, x + wide_, y, c);
        uint8_t grey = (uint8_t)(((float)c.c[0] * 0.3f + (float)c.c[1] * 0.6f + (float)c.c[2] * 0.1f) * 0.6f + 24.f);
        see_dot(&p, x + 2 * wide_, y, (Rgba){{grey, grey, grey, c.c[3]}});
        if (is && !own) see_dot(&p, x + 2 * wide_, y, (Rgba){{235, 70, 60, 215}});
        if (!is && own) see_dot(&p, x + 2 * wide_, y, (Rgba){{70, 130, 255, 200}});
        if (line) see_dot(&p, x + 2 * wide_, y, (Rgba){{255, 214, 90, 230}});
    }
    for (int i = 0; i < 3; i++) see_say(&p, HEADS[i], i * wide_ + 1, 1, 1, (Rgba){{230, 232, 236, 255}});
    for (size_t i = f->n; i; i--) {
        int64_t x = whole((double)(f->p[i - 1].at.c[0] * k)) + 2 * wide_, y = whole((double)(f->p[i - 1].at.c[1] * k)) + TOP, right = (int64_t)p.w - 11, end = (int64_t)p.h - 15;
        x = x > right ? right : x;
        y = y > end ? end : y;
        see_say(&p, ask_say(m, "%zu", i), x < 2 * wide_ ? 2 * wide_ : x, y < TOP ? TOP : y, 2, (Rgba){{255, 240, 120, 255}});
    }
    return p;
}

/// A crop of the reference: its pixels and its mask, at a size.
static ApartSide part_of(Mem *m, const PlateOf *p, const CutOf *c, const size_t b[4], const size_t to[2], unsigned threads) {
    size_t w = b[2] - b[0], h = b[3] - b[1];
    Rgbas px = {0}, on = {0};
    Flags is = {0};
    SIZED(m, px, w * h);
    SIZED(m, on, w * h);
    for (size_t i = 0; i < w * h; i++) {
        size_t at = (b[1] + i / w) * p->w + b[0] + i % w;
        Rgba q = AT(p->px, at);
        px.p[i] = (Rgba){{q.c[0], q.c[1], q.c[2], 255}};
        on.p[i] = AT(c->mask, at) ? (Rgba){{255, 255, 255, 255}} : (Rgba){{0, 0, 0, 255}};
    }
    px = snap_shrink(m, w, h, &AT(px, 0), to, threads);
    on = snap_shrink(m, w, h, &AT(on, 0), to, threads);
    SIZED(m, is, on.n);
    for (size_t i = 0; i < on.n; i++) is.p[i] = on.p[i].c[0] >= 128;
    return sides_side(m, px, is, threads);
}

// ---- the places the agent named in the reference, and where they are on the model
static const char *quoted(Mem *m, Star *s, const char *t) { Text q = opts_quoted(s, (Text){t, strlen(t)}); return ask_say(m, "%.*s", (int)q.n, q.p); }
/// Where a landmark is on the model: a place of a body, a bone, or the middle of a part. False: there is none.
static bool mark_of(Mem *m, Star *s, const BodyOf *b, const ReviewStand *st, const ReviewMarks *marks, const char *name, V3 *out) {
    Ids parts = {0}, tris = {0};
    const char *why;
    for (size_t i = 0; i < marks->n; i++) if (!strcmp(marks->p[i].name, name)) { *out = marks->p[i].at; return true; }
    for (size_t i = 0; i < review_joints(b); i++) if (!strcmp(review_joint(b, i), name)) { *out = AT(st->bones, i); return true; }
    if (!review_find(m, s, b, name, &parts, &why)) return false;
    for (size_t k = 0; k < parts.n; k++) { const Ids *t = &AT(b->parts, parts.p[k]).tris; for (size_t j = 0; j < t->n; j++) PUSH(m, tris, t->p[j]); }
    const Box3 box = measure_box(st->mesh, &tris);
    *out = mul(add(box.lo, box.hi), 0.5f);
    return true;
}
static bool pins_of(Mem *m, Star *s, const BodyOf *b, const ReviewStand *st, const PlateOf *p, const Json *says, AimPins *out, const char **why) {
    static const char *const LIMBS[] = {"elbow", "wrist", "hand", "knee", "ankle", "sole", "foot", "ball", "lowerarm", "calf"};
    const Json *o = json_get(says, "landmarks"), *clip = json_get(says, "clip");
    // In a clip named for it the limbs are where the reference has them.
    const bool posed = clip && clip->kind == JSON_TEXT;
    if (!o || o->kind == JSON_NULL) return true;
    if (o->kind != JSON_OBJECT) { *why = "landmarks is {\"head_top\": [x, y], \"chin\": [x, y], \"sole_l\": [x, y], ...}"; return false; }
    V2s raw = {0};
    BodyNames names = {0};
    for (size_t i = 0; i < o->n; i++) {
        const Json *a = &o->pairs[i].is;
        V2 at;
        PUSH(m, names, ask_say(m, "%.*s", (int)o->pairs[i].len, o->pairs[i].key));
        if (a->kind != JSON_LIST || a->n != 2) { *why = ask_say(m, "landmark %s is a place in the reference, [x, y]", names.p[i]); return false; }
        for (size_t k = 0; k < 2; k++) { double x; at.c[k] = json_f64(json_at(a, k), &x) ? (float)x : NAN; }
        PUSH(m, raw, at);
    }
    bool shares = subject_shares(&raw);
    const ReviewMarks marks = review_marks(m, b, st);
    const char *has = marks.n ? "" : "none";
    for (size_t i = 0; i < marks.n; i++) has = ask_say(m, "%s%s%s", has, i ? " " : "", marks.p[i].name);
    for (size_t i = 0; i < raw.n; i++) {
        const char *name = names.p[i];
        V3 at;
        V2 q = snap_place(p, raw.p[i], shares);
        if (!isfinite(q.c[0]) || !isfinite(q.c[1]) || q.c[0] < 0.f || q.c[1] < 0.f || q.c[0] > (float)p->w || q.c[1] > (float)p->h) { *why = ask_say(m, "landmark %s is outside the reference: say it in the file's pixels, or in shares of it from 0 to 1", name); return false; }
        if (!mark_of(m, s, b, st, &marks, name, &at)) { *why = ask_say(m, "no landmark %s: a body has %s; a bone or a part of the model does too", quoted(m, s, name), has); return false; }
        bool limb = false;
        for (size_t k = 0; k < sizeof LIMBS / sizeof *LIMBS; k++) limb |= !strncmp(name, LIMBS[k], strlen(LIMBS[k]));
        PUSH(m, *out, ((AimPin){name, at, {q.c[0] / (float)p->h, q.c[1] / (float)p->h}, limb && !posed ? 0.12f : 1.f}));
    }
    return true;
}
/// A length between two places: the reference's, and mine.
typedef struct { bool is; V2 seen, own; } Twice;
typedef struct { const AimPins *pins; const V2s *own; } Seen;
static Twice one(const Seen *s, const char *name) {
    for (size_t i = 0; i < s->pins->n; i++) if (!strcmp(s->pins->p[i].name, name)) return (Twice){true, {{s->pins->p[i].seen[0], s->pins->p[i].seen[1]}}, AT(*s->own, i)};
    return (Twice){0};
}
static V2 half_way(V2 a, V2 b) { return (V2){{(a.c[0] + b.c[0]) / 2.f, (a.c[1] + b.c[1]) / 2.f}}; }
static Twice mid(const Seen *s, const char *a, const char *b) { Twice x = one(s, a), y = one(s, b); return !y.is ? x : !x.is ? y : (Twice){true, half_way(x.seen, y.seen), half_way(x.own, y.own)}; }
static float apart2(V2 a, V2 b) { return hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
typedef struct { float by; const char *text; } Span;
LIST(Span, Spans);
static void span(Mem *m, Spans *out, const char *name, Twice a, Twice b, bool across) {
    if (!a.is || !b.is) return;
    float theirs = apart2(a.seen, b.seen), own = apart2(a.own, b.own);
    if (theirs < 0.008f || own < 0.008f) return;
    float by = own / theirs - 1.f;
    if (fabsf(by) > 0.06f) PUSH(m, *out, ((Span){fabsf(by) * mostf(theirs, own), ask_say(m, "%s %.0f%% too %s", name, (double)roundf(fabsf(by) * 100.f), across ? (by > 0.f ? "wide" : "narrow") : by > 0.f ? "long" : "short")}));
}
static Spans spans_of(Mem *m, const Seen *s) {
    static const char *const LIMB[4][3] = {{"upper arm", "shoulder", "elbow"}, {"forearm", "elbow", "wrist"}, {"thigh", "hip", "knee"}, {"shin", "knee", "ankle"}};
    Spans out = {0};
    Twice shoulder = mid(s, "shoulder_l", "shoulder_r"), hip = mid(s, "hip_l", "hip_r");
    if (!hip.is) hip = one(s, "pelvis");
    span(m, &out, "head", one(s, "head_top"), one(s, "chin"), false);
    span(m, &out, "neck", one(s, "chin"), shoulder, false);
    span(m, &out, "torso", shoulder, hip, false);
    span(m, &out, "shoulders across", one(s, "shoulder_l"), one(s, "shoulder_r"), true);
    span(m, &out, "hips across", one(s, "hip_l"), one(s, "hip_r"), true);
    for (const char *e = "lr"; *e; e++) for (int i = 0; i < 4; i++) span(m, &out, ask_say(m, "%s %c", LIMB[i][0], *e), one(s, ask_say(m, "%s_%c", LIMB[i][1], *e)), one(s, ask_say(m, "%s_%c", LIMB[i][2], *e)), false);
    MATCH_SORT(out, by);
    return out;
}
static MaybeF number(const Json *says, const char *k) { double x; const Json *j = json_get(says, k); return j && json_f64(j, &x) ? (MaybeF){true, (float)x} : (MaybeF){0}; }
static Doc *say_place(Mem *m, V3 p) { Doc *l = stuff_doc_list(m); for (int k = 0; k < 3; k++) stuff_doc_add(m, l, stuff_doc_real(m, measure_near(p.c[k], 1e3))); return l; }

bool match_body(Mem *m, Star *s, const BodyOf *b, const PlateOf *plate, const CutOf *cut, const MatchAsked *ask, unsigned threads, MatchOf *out, const char **why) {
    ReviewStand st;
    if (!review_stand(m, s, b, review_when(m, b, ask->says), threads, &st, why)) return false;
    AimShape shape = aim_shape(m, b, st.mesh);
    AimPins pins = {0};
    if (!pins_of(m, s, b, &st, plate, ask->says, &pins, why)) return false;
    AimHint hint = {number(ask->says, "turn"), number(ask->says, "tilt"), number(ask->says, "lens")};
    if (!(hint.lens.x > 1.f)) hint.lens.is = false;
    Aimed found = ask->known ? *ask->known : aim_find(m, b, st.mesh, &shape, cut, &plate->px, &pins, hint, ask->before, threads);
    float cw = (float)cut->w, ch = (float)cut->h, wide_ = cw / ch, lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    SeeCam all = {aim_eye(&found.aim, &shape, wide_), {0.f, 0.f}};
    // The part of the picture both are in.
    for (size_t i = 0; i < st.mesh->at.n; i++) {
        V3 p = st.mesh->at.p[i];
        if (!isfinite(p.c[0]) || !isfinite(p.c[1]) || !isfinite(p.c[2])) continue;
        V2 q = see_at(&all, p);
        for (int k = 0; k < 2; k++) { lo[k] = leastf(lo[k], q.c[k]); hi[k] = mostf(hi[k], q.c[k]); }
    }
    size_t c[4];
    subject_bounds(cut, c);
    float margin = 0.04f * (float)(c[3] - c[1] > c[2] - c[0] ? c[3] - c[1] : c[2] - c[0]);
    const float want_[4] = {leastf(lo[0] * cw, (float)c[0]) - margin, leastf(lo[1] * ch, (float)c[1]) - margin, mostf(hi[0] * cw, (float)c[2]) + margin, mostf(hi[1] * ch, (float)c[3]) + margin};
    size_t crop[4] = {place((double)mostf(want_[0], 0.f)), place((double)mostf(want_[1], 0.f)), place((double)leastf(want_[2], cw)), place((double)leastf(want_[3], ch))};
    for (int k = 2; k < 4; k++) if (!crop[k]) crop[k] = 1;
    if (crop[2] <= crop[0] + 8 || crop[3] <= crop[1] + 8) { *why = "no camera was found that shows the model where the reference has its subject: give landmarks, or turn and tilt"; return false; }
    size_t w = crop[2] - crop[0], h = crop[3] - crop[1];
    float k = leastf((float)MEASURED / (float)(w > h ? w : h), 1.f);
    size_t to[2] = {place((double)roundf((float)w * k)), place((double)roundf((float)h * k))};
    for (int i = 0; i < 2; i++) if (to[i] < 8) to[i] = 8;
    ApartGround g = {.w = to[0], .h = to[1], .want = part_of(m, plate, cut, crop, to, threads), .threads = threads};
    SeeCam cam = see_crop(&all, (float[4]){(float)crop[0] / cw, (float)crop[1] / ch, (float)crop[2] / cw, (float)crop[3] / ch});
    SeeSeen seen = see_seen(m, st.mesh, &cam, to, NULL, threads);
    V3s face = see_facing(m, st.mesh, &cam, &seen, threads);
    Flags on = {0}, both = {0};
    Floats l = {0};
    ApartKnown known = {0};
    size_t n = to[0] * to[1];
    SIZED(m, on, n);
    SIZED(m, both, n);
    SIZED(m, l, n);
    SIZED(m, known.part, n);
    SIZED(m, known.region, n);
    SIZED(m, known.metre, n);
    for (size_t i = 0; i < n; i++) {
        uint32_t t = AT(seen.tri, i);
        float z = AT(seen.z, i);
        on.p[i] = t != SEE_NONE;
        both.p[i] = on.p[i] && AT(g.want.on, i);
        l.p[i] = AT(g.want.lab, i).c[0];
        known.part.p[i] = t == SEE_NONE ? UINT32_MAX : AT(b->part, t);
        known.region.p[i] = t == SEE_NONE ? UINT32_MAX : AT(b->region, t);
        known.metre.p[i] = isfinite(z) ? see_pixel(&cam, to[0], z) : 0.f;
    }
    // Lit as the reference is, as far as that can be told, so that a shade is not taken for a paint.
    float lit[3];
    SeeLight light = SEE_LIGHT;
    l = sides_blur(m, &l, &g.want.on, to[0], to[1], (float)to[1] / 90.f, threads);
    if (sides_lit(&l, &face, &both, lit) && lit[2] > 0.1f) light = (SeeLight){withinf(lit[0], -80.f, 80.f), withinf(lit[1], -10.f, 75.f), 1.f, false, false};
    SeePhoto shot = see_photo(m, b, st.mesh, &cam, to, 2, light, threads);
    Rgbas px = {0};
    SIZED(m, px, shot.px.n);
    copy(px.p, shot.px.p, px.n * sizeof *px.p);
    g.mine = sides_side(m, px, on, threads);
    if (!strcmp(cut->how, "colour") || !strcmp(cut->how, "box and colour")) sides_mend(&g);
    float metre = 1.f / (found.aim.size * ch * k);
    MatchFaults faults = match_faults(m, &g, &known, b, cam.eye.right, metre);
    // ---- landmarks: how far each is from where the reference has it, and lengths between them.
    V2s own = {0};
    Spans spans = {0};
    Doc *off = stuff_doc_object(m);
    for (size_t i = 0; i < pins.n; i++) {
        const AimPin *p = &pins.p[i];
        V2 q = see_at(&all, p->at);
        q.c[0] *= wide_;
        PUSH(m, own, q);
        float d[2] = {(p->seen[0] - q.c[0]) / found.aim.size, (p->seen[1] - q.c[1]) / found.aim.size};
        if (!(hypotf(d[0], d[1]) > 0.012f * shape.reach)) continue;
        Doc *two = stuff_doc_list(m);
        stuff_doc_add(m, two, stuff_doc_real(m, measure_cm(d[0])));
        stuff_doc_add(m, two, stuff_doc_real(m, measure_cm(-d[1])));
        stuff_doc_set(m, off, p->name, two);
    }
    if (pins.n) spans = spans_of(m, &(Seen){&pins, &own});
    MatchInside in = match_inside(m, &g, &known.region, &b->regions);
    if (faults.n > 9) faults.n = 9;
    float meets = sides_meets(&g);
    in.of[0] = 1.f - (1.f - meets) * 2.2f;
    if (off->of.n) {
        // What the agent pointed at counts beside the outline.
        float far = -0.f, holds = -0.f;
        for (size_t i = 0; i < pins.n; i++) { const AimPin *p = &pins.p[i]; V2 q = AT(own, i); far += leastf(hypotf(q.c[0] - p->seen[0], q.c[1] - p->seen[1]) / found.aim.size / shape.reach, 0.3f) * p->holds; holds += p->holds; }
        far /= mostf(holds, 1e-3f);
        in.of[0] = in.of[0] * 0.75f + 0.25f * mostf(1.f - far * 5.f, 0.f);
    }
    // ---- what it is not sure of
    BodyNames unsure = {0};
    for (size_t i = 0; i < cut->notes.n; i++) PUSH(m, unsure, cut->notes.p[i]);
    if (found.is && found.worse < 0.035f && !hint.turn.is) {
        double turn = (double)aim_wrap(found.other.turn), tilt = (double)found.other.tilt;
        PUSH(m, unsure, ask_say(m, "turn %.0f tilt %.0f fits the outline nearly as well: if that is the view, say turn=%.0f, tilt=%.0f", turn, tilt, turn, tilt));
    }
    if (meets < 0.84f) PUSH(m, unsure, ask_say(m, "the outlines share %.0f%%: %s are another, so cm by the arms and edges are rough%s", (double)roundf(meets * 100.f), review_joints(b) > 1 ? "the pose, the cut or the proportions" : "the cut or the proportions", pins.n ? "" : "; clip and time nearer to its pose, or landmarks, hold the camera"));
    float high = sides_high(&g);
    if (high < 260.f) PUSH(m, unsure, ask_say(m, "the reference shows its subject %zu px high: finer detail cannot be told", place((double)high)));
    Doc *said = stuff_doc_object(m), *at = stuff_doc_object(m), *line = stuff_doc_object(m), *kept = stuff_doc_object(m), *other = stuff_doc_none(m);
    stuff_doc_set(m, said, "asset", stuff_doc_text(m, b->name));
    stuff_doc_set(m, said, "score", match_scores(m, in.of));
    stuff_doc_set(m, at, "turn", stuff_doc_real(m, measure_near(aim_wrap(found.aim.turn), 1.)));
    stuff_doc_set(m, at, "tilt", stuff_doc_real(m, measure_near(found.aim.tilt, 1.)));
    stuff_doc_set(m, at, "roll", stuff_doc_real(m, measure_near(found.aim.roll, 1.)));
    stuff_doc_set(m, at, "lens", stuff_doc_real(m, measure_near(aim_lens(&found.aim, &shape, wide_), 1.)));
    stuff_doc_set(m, at, "from", say_place(m, all.eye.at));
    stuff_doc_set(m, at, "to", say_place(m, sub(all.eye.at, mul(all.eye.back, all.eye.focus))));
    stuff_doc_set(m, said, "camera", at);
    stuff_doc_set(m, line, "shared", stuff_doc_real(m, measure_near(meets, 100.)));
    stuff_doc_set(m, line, "cut", stuff_doc_text(m, cut->how));
    stuff_doc_set(m, line, "sure", stuff_doc_real(m, measure_near(cut->sure, 100.)));
    stuff_doc_set(m, said, "outline", line);
    tell(m, said, &faults, &in, &g, metre, "widths_cm");
    if (spans.n) { Doc *x = stuff_doc_list(m); for (size_t i = 0; i < spans.n && i < 6; i++) stuff_doc_add(m, x, stuff_doc_text(m, spans.p[i].text)); stuff_doc_set(m, said, "proportions", x); }
    if (off->of.n) stuff_doc_set(m, said, "landmarks_off_cm", off);
    if (unsure.n) stuff_doc_set(m, said, "unsure", say_names(m, &unsure));
    if (found.is) { other = stuff_doc_list(m); stuff_doc_add(m, other, say_aim(m, &found.other)); stuff_doc_add(m, other, say_real(m, found.worse)); }
    stuff_doc_set(m, kept, "aim", say_aim(m, &found.aim));
    stuff_doc_set(m, kept, "other", other);
    stuff_doc_set(m, kept, "zones", in.zones);
    stuff_doc_set(m, kept, "faults", say_faults(m, &faults));
    stuff_doc_set(m, said, "kept", kept);
    *out = (MatchOf){said, drawn(m, &g, &shot.px, &faults)};
    return true;
}

// ---- two pictures
typedef struct { float is, s, x, y; } Laid;
typedef struct { const CutOf *at; const ApartSide *want; const size_t *to; } Lay;
/// How much of both is shared with mine sized and moved so, looked at in every sixth pixel.
static Laid laid(const Lay *l, float s, float ox, float oy) {
    size_t both = 0, any = 0;
    for (size_t y = 0; y < l->to[1]; y += 6) for (size_t x = 0; x < l->to[0]; x += 6) {
        float u = ((float)x - ox) / s, v = ((float)y - oy) / s;
        bool on = u >= 0.f && v >= 0.f && place((double)u) < l->at->w && place((double)v) < l->at->h && AT(l->at->mask, place((double)v) * l->at->w + place((double)u)), w = AT(l->want->on, y * l->to[0] + x);
        both += on && w;
        any += on || w;
    }
    return (Laid){(float)both / (float)(any ? any : 1), s, ox, oy};
}
MatchOf match_pictures(Mem *m, const PlateOf *mine, const CutOf *at, const PlateOf *plate, const CutOf *cut, unsigned threads) {
    static const char *const NAMES[5] = {"top", "upper", "middle", "lower", "bottom"};
    static const float STEPS[5] = {0.08f, 0.04f, 0.02f, 0.01f, 0.005f};
    size_t c[4], b[4];
    subject_bounds(cut, c);
    subject_bounds(at, b);
    size_t cw = c[2] - c[0], ch = c[3] - c[1], margin = place((double)((float)(cw > ch ? cw : ch) * 0.06f)) + 2;
    size_t crop[4] = {c[0] > margin ? c[0] - margin : 0, c[1] > margin ? c[1] - margin : 0, c[2] + margin < cut->w ? c[2] + margin : cut->w, c[3] + margin < cut->h ? c[3] + margin : cut->h}, w = crop[2] - crop[0], h = crop[3] - crop[1];
    float k = leastf((float)MEASURED / (float)(w > h ? w : h), 1.f);
    size_t to[2] = {place((double)((float)w * k)), place((double)((float)h * k))};
    for (int i = 0; i < 2; i++) if (to[i] < 8) to[i] = 8;
    ApartGround g = {.w = to[0], .h = to[1], .want = part_of(m, plate, cut, crop, to, threads), .threads = threads};
    Lay lay = {at, &g.want, to};
    // Where mine goes: its box on the reference's, then moved and sized a little until most is shared.
    float s = (float)ch * k / (float)(b[3] > b[1] + 1 ? b[3] - b[1] : 1), tw = (float)to[0] / 2.f, th = (float)to[1] / 2.f;
    Laid best = laid(&lay, s, ((float)(c[0] + c[2]) / 2.f - (float)crop[0]) * k - (float)(b[0] + b[2]) / 2.f * s, ((float)(c[1] + c[3]) / 2.f - (float)crop[1]) * k - (float)(b[1] + b[3]) / 2.f * s);
    for (int i = 0; i < 5; i++) for (int n = 0; n < 6; n++) {
        const Laid o = best;
        float d = STEPS[i] * (float)to[1], more = o.s * (1.f + STEPS[i]), less = o.s / (1.f + STEPS[i]);
        // Sized about the middle of the picture, so that one move is one change.
#define TURNED(z) {0.f, z, tw - (tw - o.x) * (z) / o.s, th - (th - o.y) * (z) / o.s}
        const Laid tries[6] = {TURNED(more), TURNED(less), {0.f, o.s, o.x + d, o.y}, {0.f, o.s, o.x - d, o.y}, {0.f, o.s, o.x, o.y + d}, {0.f, o.s, o.x, o.y - d}};
#undef TURNED
        Laid next = {0};
        for (int t = 0; t < 6; t++) { Laid x = laid(&lay, tries[t].s, tries[t].x, tries[t].y); if (!t || rank(x.is) >= rank(next.is)) next = x; }
        if (next.is <= o.is + 1e-5f) break;
        best = next;
    }
    size_t side = place((double)mostf(1.f / best.s, 1.f)), all = to[0] * to[1];
    Rgbas px = {0}, shot = {0};
    Flags on = {0};
    SIZED(m, px, all);
    SIZED(m, on, all);
    for (size_t i = 0; i < all; i++) {
        float u = ((float)(i % to[0]) + 0.5f - best.x) / best.s, v = ((float)(i / to[0]) + 0.5f - best.y) / best.s, mid_ = (float)(side - 1) / 2.f;
        uint32_t sum[3] = {0, 0, 0}, n = 0, is = 0;
        for (size_t dy = 0; dy < side; dy++) for (size_t dx = 0; dx < side; dx++) {
            float x = u + (float)dx - mid_, y = v + (float)dy - mid_;
            if (x < 0.f || y < 0.f || place((double)x) >= mine->w || place((double)y) >= mine->h) continue;
            size_t j = place((double)y) * mine->w + place((double)x);
            for (int q = 0; q < 3; q++) sum[q] += AT(mine->px, j).c[q];
            n++;
            is += AT(at->mask, j) != 0;
        }
        on.p[i] = n && is * 2 >= n;
        for (int q = 0; q < 3; q++) px.p[i].c[q] = (uint8_t)(n ? sum[q] / n : 0);
        px.p[i].c[3] = on.p[i] ? 255 : 0;
    }
    SIZED(m, shot, all);
    copy(shot.p, px.p, all * sizeof *px.p);
    g.mine = sides_side(m, px, on, threads);
    // No model, no parts: fifths of the height.
    BodyNames names = {0};
    ApartKnown known = {0};
    float y0 = (float)(c[1] - crop[1]) * k, high = sides_high(&g);
    for (int i = 0; i < 5; i++) PUSH(m, names, NAMES[i]);
    SIZED(m, known.part, all);
    SIZED(m, known.region, all);
    SIZED(m, known.metre, all);
    for (size_t i = 0; i < all; i++) {
        known.region.p[i] = AT(g.mine.on, i) ? (uint32_t)place((double)withinf(((float)(i / to[0]) - y0) / high * 5.f, 0.f, 4.f)) : UINT32_MAX;
        known.part.p[i] = known.region.p[i] == UINT32_MAX ? UINT32_MAX : 0;
        known.metre.p[i] = 1.f / high;
    }
    MatchInside in = match_inside(m, &g, &known.region, &names);
    MatchFaults faults = match_only(m, &g, &known, NAMES);
    float meets = sides_meets(&g);
    in.of[0] = 1.f - (1.f - meets) * 2.2f;
    Doc *said = stuff_doc_object(m), *line = stuff_doc_object(m), *kept = stuff_doc_object(m);
    BodyNames unsure = {0};
    stuff_doc_set(m, said, "score", match_scores(m, in.of));
    stuff_doc_set(m, line, "shared", stuff_doc_real(m, measure_near(meets, 100.)));
    stuff_doc_set(m, line, "cut", stuff_doc_text(m, cut->how));
    stuff_doc_set(m, line, "sure", stuff_doc_real(m, measure_near(leastf(cut->sure, at->sure), 100.)));
    stuff_doc_set(m, said, "outline", line);
    // Widths as shares of the height: there is no size in a picture.
    tell(m, said, &faults, &in, &g, 0.01f / high * 100.f, "widths_of_height");
    for (size_t i = 0; i < cut->notes.n; i++) PUSH(m, unsure, ask_say(m, "reference: %s", cut->notes.p[i]));
    for (size_t i = 0; i < at->notes.n; i++) PUSH(m, unsure, ask_say(m, "yours: %s", at->notes.p[i]));
    if (unsure.n) stuff_doc_set(m, said, "unsure", say_names(m, &unsure));
    stuff_doc_set(m, kept, "zones", in.zones);
    stuff_doc_set(m, kept, "faults", say_faults(m, &faults));
    stuff_doc_set(m, said, "kept", kept);
    return (MatchOf){said, drawn(m, &g, &shot, &faults)};
}
