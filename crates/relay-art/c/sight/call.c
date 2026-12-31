// See sight.h.
#include "sight/in.h"
#include "photo/photo.h"
#include "review/bones.h"
#include "review/match_in.h"
#include "view/folder.h"
#include "view/view.h"

#define SAY(...) ask_say(m, __VA_ARGS__)
#define COUNT(a) (sizeof(a) / sizeof *(a))
enum { PANELS = 24, WIDEST = 1500 };

typedef struct { const char *word; uint32_t looks; } LookWord;
#define L(x) (1u << LOOK_##x)
static const LookWord WORDS[] = {
    {"textured", L(LIT)}, {"materials", L(LIT)}, {"colour", L(COLOR)}, {"albedo", L(COLOR)}, {"roughness", L(ROUGH)}, {"metalness", L(METAL)}, {"metallic", L(METAL)}, {"occlusion", L(AO)}, {"orm", L(AO) | L(ROUGH) | L(METAL)},
    {"glow", L(EMIT)}, {"emissive", L(EMIT)}, {"checker", L(UV)}, {"seams", L(UV)}, {"density", L(TEXELS)}, {"flipped", L(FACES)}, {"wire", L(FACES)}, {"wireframe", L(FACES)}, {"triangles", L(FACES)}, {"maps", L(COLOR) | L(NORMAL) | L(ROUGH) | L(METAL) | L(AO)},
    {"all", L(LIT) | L(CLAY) | L(COLOR) | L(NORMAL) | L(ROUGH) | L(METAL) | L(AO) | L(UV) | L(STRETCH) | L(TEXELS) | L(FACES)},
};
/// Where one looks from, by a word. The thing's front looks to -Y, its left is +X.
typedef struct { const char *word, *says; float turn, tilt; } FromWord;
static const FromWord FROM[] = {
    {"front", "front, from -Y", 0.f, 0.f}, {"left", "its left, from +X", 90.f, 0.f}, {"back", "back, from +Y", 180.f, 0.f}, {"right", "its right, from -X", -90.f, 0.f}, {"top", "top, from +Z", 0.f, 90.f}, {"above", "top, from +Z", 0.f, 90.f}, {"below", "below, from -Z", 0.f, -90.f},
    {"-y", "front, from -Y", 0.f, 0.f}, {"+x", "its left, from +X", 90.f, 0.f}, {"+y", "back, from +Y", 180.f, 0.f}, {"-x", "its right, from -X", -90.f, 0.f}, {"+z", "top, from +Z", 0.f, 90.f}, {"-z", "below, from -Z", 0.f, -90.f},
    {"x", "its left, from +X", 90.f, 0.f}, {"y", "back, from +Y", 180.f, 0.f}, {"z", "top, from +Z", 0.f, 90.f}, {"side", "its left, from +X", 90.f, 0.f}, {"bottom", "below, from -Z", 0.f, -90.f}, {"under", "below, from -Z", 0.f, -90.f},
    {"solid", "3/4 front", 35.f, 25.f}, {"3/4", "3/4 front", 35.f, 25.f}, {"three-quarter", "3/4 front", 35.f, 25.f}, {"3/4 back", "3/4 back", -145.f, 25.f}, {"3/4 below", "3/4 below", 35.f, -35.f},
};
static const struct { const char *word; SeeLight is; } LIGHTS[] = {{"studio", {-38.f, 42.f, 1.f, true, false}}, {"day", {35.f, 58.f, 1.5f, true, false}}, {"grazing", {-84.f, 6.f, 1.9f, true, false}}, {"flat", {0.f, 15.f, 0.3f, true, false}}};

/// One camera of the sheet. `far`: metres off, as a game shows it.
typedef struct { const char *says; SeeCam cam; size_t size[2]; float far; bool near; V3 at; float across, turn, tilt; } Stand;
LIST(Stand, Stands);
typedef struct { Mem *m; Star *s; const char *root; const BodyOf *b; const Mesh *mesh; const V3s *bones; unsigned threads; float side; const char *why; } Call;

static const Json *list_of(const Json *j, Json *one, bool numbers) {
    // [turn, tilt] or a place is one thing, and so is what is no list.
    if (j->kind == JSON_LIST && !(numbers && j->n && json_at(j, 0)->kind == JSON_NUMBER)) return j;
    *one = (Json){.kind = JSON_LIST, .n = j->kind != JSON_NULL, .list = (Json *)(uintptr_t)j};
    return one;
}
bool sight_is(const Json *req) {
    static const char *const OWN[] = {"path", "from", "near", "across", "light", "away", "photo", "camera", "clip", "time"}, *const LOOK[] = {"lit", "emit", "stretch", "texels", "faces", "all", "density", "flipped", "wire", "wireframe", "triangles", "seams", "faults"};
    const Json *o = json_get(req, "overlay");
    for (size_t i = 0; i < COUNT(OWN); i++) if (json_get(req, OWN[i])->kind != JSON_NULL) return true;
    for (size_t i = 0; i < COUNT(LOOK); i++) if (json_is(o, LOOK[i])) return true;
    return o->kind == JSON_LIST;
}
bool sight_only_form(const Json *req) {
    const Json *o = json_get(req, "overlay");
    if (o->kind == JSON_NULL) return sight_on_photo(req);
    for (size_t i = 0; o->kind == JSON_LIST && i < o->n; i++) if (!json_is(json_at(o, i), "clay")) return false;
    return o->kind == JSON_LIST ? o->n > 0 : json_is(o, "clay");
}
bool sight_for_faults(const Json *req) {
    const Json *o = json_get(req, "overlay");
    return json_is(o, "faults") || (o->kind == JSON_LIST && o->n == 1 && json_is(json_at(o, 0), "faults"));
}
static bool looks_of(Call *c, const Json *req, bool looks[LOOKS]) {
    Mem *m = c->m;
    Json one;
    const Json *o = json_get(req, "overlay"), *l = list_of(o, &one, false);
    for (int i = 0; i < LOOKS; i++) looks[i] = false;
    if (o->kind == JSON_NULL) { looks[LOOK_LIT] = true; return true; }
    for (size_t i = 0; i < l->n; i++) {
        const Json *j = json_at(l, i);
        uint32_t is = 0;
        for (size_t k = 0; k < LOOKS; k++) if (json_is(j, sight_looks[k])) is = 1u << k;
        for (size_t k = 0; k < COUNT(WORDS) && !is; k++) if (json_is(j, WORDS[k].word)) is = WORDS[k].looks;
        if (!is) {
            const char *all = "", *said = j->kind == JSON_TEXT ? SAY(" %.*s", (int)j->n, j->text) : "";
            for (size_t k = 0; k < LOOKS; k++) all = SAY("%s%s%s", all, k ? ", " : "", sight_looks[k]);
            c->why = SAY("no look%s; overlay is one or a list of: %s, or all; faults by itself", said, all);
            return false;
        }
        for (int k = 0; k < LOOKS; k++) looks[k] |= is >> k & 1;
    }
    return l->n > 0 || (c->why = "overlay is an empty list", false);
}
/// Its size is what it shows, not a square round it.
SeeCam sight_sized(Mem *m, const View *v, const V3 *p, size_t n, size_t side, size_t size[2]) {
    V3 w[3];
    float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
    eye_ways(v, v3(0.f, 0.f, 0.f), w);
    for (size_t i = 0; i < n; i++) for (int k = 0; k < 2; k++) { const float x = dot(p[i], w[k]); if (isfinite(x)) { lo[k] = leastf(lo[k], x); hi[k] = mostf(hi[k], x); } }
    const float r = sqrtf(withinf(mostf(hi[0] - lo[0], 1e-9f) / mostf(hi[1] - lo[1], 1e-9f), 0.3f, 3.3f));
    size[0] = place((double)roundf((float)side * r));
    size[1] = place((double)roundf((float)side / r));
    return see_around(m, p, n, v, size);
}
static void sized(Call *c, Stand *t, const View *v, const V3 *p, size_t n, size_t side) { t->cam = sight_sized(c->m, v, p, n, side, t->size); }
typedef struct { const char *says; float turn, tilt; Eye eye; float photo; } Stance;
LIST(Stance, Stances);
static bool way_of(Call *c, const Json *j, Stance *out) {
    Mem *m = c->m;
    double x, y;
    if (j->kind == JSON_LIST && j->n == 2 && json_f64(json_at(j, 0), &x) && json_f64(json_at(j, 1), &y) && fabs(y) <= 90. && fabs(x) <= 3600.) { *out = (Stance){.says = SAY("turn %.0f tilt %.0f", x, y), .turn = (float)x, .tilt = (float)y}; return true; }
    if (j->kind == JSON_TEXT && j->n > 6 && !memcmp(j->text, "photo:", 6)) {
        PhotoKept k;
        if (!photo_named(m, c->root, SAY("%.*s", (int)j->n - 6, j->text + 6), &k, &c->why)) return false;
        *out = (Stance){.says = SAY("as photo %s", k.name), .turn = k.cam.aim.turn, .tilt = k.cam.aim.tilt, .eye = k.eye, .photo = k.wide};
        return true;
    }
    for (size_t i = 0; i < COUNT(FROM); i++) if (json_is(j, FROM[i].word)) { *out = (Stance){.says = FROM[i].says, .turn = FROM[i].turn, .tilt = FROM[i].tilt}; return true; }
    c->why = "from is front (-y), left (+x), back (+y), right (-x), top (+z), below (-z), 3/4, 3/4 back, 3/4 below, [turn, tilt] in degrees (turn 0 the front, 90 its left, tilt above 0 from above), \"photo:<name>\", or a list of those";
    return false;
}
bool sight_way(Mem *m, const char *root, const Json *j, V3 *toward, const char **why) {
    Call c = {.m = m, .root = root};
    Stance is;
    if (!way_of(&c, j, &is)) { *why = c.why; return false; }
    *toward = sight_toward(is.turn, is.tilt);
    return true;
}
bool sight_light(const Json *j, SeeLight *out) { for (size_t k = 0; k < COUNT(LIGHTS); k++) if (json_is(j, LIGHTS[k].word)) { *out = LIGHTS[k].is; return true; } return false; }
V3 sight_toward(float turn, float tilt) { const float t = to_radians(turn), u = to_radians(tilt); return v3(sinf(t) * cosf(u), -cosf(t) * cosf(u), sinf(u)); }
static void angles_of(V3 n, float *turn, float *tilt) { *turn = 57.29578f * atan2f(n.c[0], -n.c[1]); *tilt = 57.29578f * asinf(withinf(n.c[2], -1.f, 1.f)); if (fabsf(*tilt) > 80.f) *tilt = *tilt < 0.f ? -80.f : 80.f; }
bool sight_camera(Mem *m, const char *root, const Json *req, float aspect, Eye *out, const char **why) {
    static const char HOW[] = "camera is a .json file or what stands in one: {\"from\": [x, y, z], \"to\": [x, y, z], \"lens\": 85, \"roll\": 0}, in the metres of a .glb: Y up, the front to +Z";
    const Json *j = json_get(req, "camera");
    Json file;
    if (j->kind == JSON_TEXT) {
        const char *rel = SAY("%.*s", (int)j->n, j->text);
        bool is;
        if (!folder_json(m, root, rel, false, &file, &is, why)) { *why = SAY("%s: no camera is read from it. %s", rel, HOW); return false; }
        if (!is) { *why = SAY("there is no %s. %s", rel, HOW); return false; }
        j = &file;
    }
    *why = HOW;
    if (j->kind != JSON_OBJECT) return false;
    V3 at[2];
    double x[3], lens = 50., roll = 0.;
    for (int i = 0; i < 2; i++) {
        const Json *p = json_get(j, i ? "to" : "from");
        if (p->kind != JSON_LIST || p->n != 3) return false;
        for (size_t k = 0; k < 3; k++) if (!json_f64(json_at(p, k), &x[k]) || !(fabs(x[k]) < 1e6)) return false;
        at[i] = v3((float)x[0], (float)-x[2], (float)x[1]);
    }
    if (json_get(j, "lens")->kind != JSON_NULL && !(json_f64(json_get(j, "lens"), &lens) && lens >= 1. && lens <= 1e5)) return false;
    if (json_get(j, "roll")->kind != JSON_NULL && !(json_f64(json_get(j, "roll"), &roll) && fabs(roll) <= 3600.)) return false;
    if (!(len(sub(at[0], at[1])) > 1e-6f)) return false;
    View v = eye_view();
    V3 w[3];
    v.from = (MaybeV3){true, at[0]}; v.to = (MaybeV3){true, at[1]}; v.roll = (float)roll;
    eye_ways(&v, at[1], w);
    const float half = 18.f / (float)lens;
    *out = (Eye){.at = at[0], .right = w[0], .up = w[1], .back = w[2], .half = {half, half / aspect}, .focus = len(sub(at[0], at[1]))};
    return true;
}
/// The place of the surface nearest a point.
static size_t nearest(const Mesh *s, V3 p, V3 *at) {
    size_t best = 0;
    float off = FLT_MAX;
    for (size_t t = 0; t < s->corners.n / 3; t++) {
        const Tri3 q = review_tri(s, t);
        // The inside, held to it: near enough to look at.
        V3 w = see_weights(p, q.p[0], q.p[1], q.p[2]);
        float sum = 0.f;
        for (int k = 0; k < 3; k++) { w.c[k] = mostf(w.c[k], 0.f); if (!isfinite(w.c[k])) w.c[k] = 1.f; sum += w.c[k]; }
        const V3 on = mul(add(add(mul(q.p[0], w.c[0]), mul(q.p[1], w.c[1])), mul(q.p[2], w.c[2])), 1.f / mostf(sum, 1e-9f));
        const float d = len(sub(on, p));
        if (d < off) { off = d; best = t; *at = on; }
    }
    return best;
}
static bool blocked(const Mesh *s, V3 o, V3 d, float far, size_t but) {
    for (size_t t = 0; t < s->corners.n / 3; t++) {
        if (t == but) continue;
        const Tri3 q = review_tri(s, t);
        const V3 a = sub(q.p[1], q.p[0]), b = sub(q.p[2], q.p[0]), p = cross(d, b);
        const float det = dot(a, p);
        if (fabsf(det) < 1e-20f) continue;
        const V3 r = sub(o, q.p[0]), x = cross(r, a);
        const float u = dot(r, p) / det, v = dot(d, x) / det, l = dot(b, x) / det;
        if (u >= 0.f && v >= 0.f && u + v <= 1.f && l > far * 1e-3f && l < far) return true;
    }
    return false;
}
enum { TRIES = 11 };
/// Glass hides nothing: an iris is seen through its cornea.
typedef struct { const BodyOf *b; const Ids *slot; const uint8_t *in; } Clear;
static bool solid_(const void *of, uint32_t t, V3 c, size_t x, size_t y) {
    const Clear *w = of;
    const size_t i = w->slot && t < w->slot->n ? w->slot->p[t] : 0;
    (void)c; (void)x; (void)y;
    return w->in[t] || i >= w->b->looks.n || !(w->b->looks.p[i].glass > 0.f);
}
static const float TRY[TRIES][2] = {{0.f, 0.f}, {30.f, 0.f}, {-30.f, 0.f}, {0.f, 25.f}, {0.f, -25.f}, {40.f, 25.f}, {-40.f, 25.f}, {60.f, 0.f}, {-60.f, 0.f}, {50.f, -25.f}, {-50.f, -25.f}};
/// A place in numbers, what they are for goes to `v`: 3, with how wide 4, with from where too 6; else 0.
static size_t placed(const Json *j, float v[6]) {
    double x;
    if (j->kind != JSON_LIST || (j->n != 3 && j->n != 4 && j->n != 6)) return 0;
    const size_t n = j->n;
    for (size_t k = 0; k < n && k < 6; k++) { if (!json_f64(json_at(j, k), &x) || fabs(x) > 1e9) return 0; v[k] = (float)x; }
    return n;
}
/// One written as words, as a shell and its quotes leave it: "[0, 0, .1]", "0,0,.1".
static size_t spelt_place(const Json *j, float v[6]) {
    char t[96], *p = t, *end;
    size_t k = 0;
    if (j->n >= sizeof t) return 0;
    memcpy(t, j->text, j->n);
    t[j->n] = 0;
    for (; k < 6 && (k < 3 || p[strspn(p, " '\")]")]); k++) {
        p += strspn(p, k ? ", " : " '\"([");
        if (!strchr("+-.0123456789", *p) || !*p) return 0;
        const double x = strtod(p, &end);
        if (end == p || !(fabs(x) <= 1e9)) return 0;
        v[k] = (float)x;
        p = end;
    }
    return p[strspn(p, " '\")]")] || k == 5 ? 0 : k;
}
static const char NEAR[] = "near is a place [x, y, z] in metres, with how wide [x, y, z, metres], with from where too [x, y, z, turn, tilt, metres], the name of a part or a material, or a list of those; across=0.2 says how many metres are seen";
static bool close_to(Call *c, const Json *j, float across, const Stances *from, size_t side, Stands *out) {
    Mem *m = c->m;
    const Mesh *s = c->mesh;
    Stand t = {.near = true};
    V3 at = {{0.f}}, face = {{0.f}};
    const char *name;
    V3s of = {0};
    Flags in = {0};
    Ids parts = {0};
    size_t bone = 0;
    const size_t joints = review_joints(c->b);
    float v_[6] = {0.f};
    const size_t many = j->kind == JSON_TEXT ? spelt_place(j, v_) : placed(j, v_);
    bool part = false, spelt = j->kind == JSON_TEXT && many, place_ = many > 0;
    Stances mine = {0};
    if (many) at = v3(v_[0], v_[1], v_[2]);
    if (many > 3) { across = v_[many - 1]; if (!(across > 1e-6f && across < 1e6f)) { c->why = NEAR; return false; } }
    if (many == 6) { PUSH(m, mine, ((Stance){.says = SAY("turn %.0f tilt %.0f", (double)v_[3], (double)v_[4]), .turn = v_[3], .tilt = withinf(v_[4], -90.f, 90.f)})); from = &mine; }
    name = j->kind == JSON_TEXT ? SAY("%.*s", (int)j->n, j->text) : "";
    if (j->kind == JSON_TEXT && !spelt && *name == '[') { c->why = NEAR; return false; }
    if (j->kind == JSON_TEXT && !spelt) {
        while (bone < joints && strcmp(review_joint(c->b, bone), name)) bone++;
        part = review_find(m, c->s, c->b, name, &parts, &c->why);
        if (!part && (bone == joints || bone >= c->bones->n)) {
            V3s all = {0};
            if (!sight_named(m, c->root, s, name, &at, &all, &c->why)) { if (joints > 1) c->why = SAY("%s, and bones such as head and hand_l", c->why); return false; }
            place_ = true;
            if (all.n && !(across > 0.f)) {
                Box3 b = {at, at};
                for (size_t i = 0; i < all.n; i++) { b.lo = lower(b.lo, all.p[i]); b.hi = upper(b.hi, all.p[i]); }
                across = mostf(1.6f * len(sub(b.hi, b.lo)), 0.02f * c->side);
            }
        }
    }
    if (place_) {
        const V3 said = at;
        const size_t tri = nearest(s, said, &at);
        const Tri3 q = review_tri(s, tri);
        face = unit(cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0])));
        if (j->kind == JSON_LIST || spelt) name = SAY("[%.3g, %.3g, %.3g]", (double)said.c[0], (double)said.c[1], (double)said.c[2]);
        const float off = len(sub(at, said));
        if (off > 0.1f * c->side) name = SAY(off > 5.f * c->side && off > 1.f ? "%s (%.3g m off it: a place is in metres, as the recipe has them)" : "%s (%.3g m off it)", name, (double)off);
        // The way the surface looks round there, not only the one triangle.
        const float r = (across > 0.f ? across : 0.15f * c->side) / 3.f;
        V3 sum = mul(face, 1e-9f);
        for (size_t i = 0; i < s->corners.n / 3; i++) { const Tri3 p = review_tri(s, i); const V3 n = cross(sub(p.p[1], p.p[0]), sub(p.p[2], p.p[0])); if (len(sub(p.p[0], at)) < r && dot(n, face) > 0.f) sum = add(sum, n); }
        face = unit(sum);
        t.across = across > 0.f ? across : 0.15f * c->side;
    } else if (j->kind == JSON_TEXT) {
        Box3 box = {v3(FLT_MAX, FLT_MAX, FLT_MAX), v3(-FLT_MAX, -FLT_MAX, -FLT_MAX)};
        if (!part) {
            // A bone lies within: what is round it, from the front, a little aside.
            at = c->bones->p[bone];
            face = sight_toward(20.f, 8.f);
            t.across = across > 0.f ? across : 0.17f * c->side;
            parts = (Ids){0};
        }
        if (part) { SIZED(m, in, s->corners.n / 3); FILL(in, 0); }
        float all = 0.f;
        for (size_t i = 0; i < parts.n; i++) { const Ids *l = &AT(c->b->parts, parts.p[i]).tris; for (size_t k = 0; k < l->n; k++) {
            const Tri3 q = review_tri(s, l->p[k]);
            const V3 n = cross(sub(q.p[1], q.p[0]), sub(q.p[2], q.p[0]));
            AT(in, l->p[k]) = 1;
            if (isfinite(len(n))) { face = add(face, n); all += len(n); }
            for (int p = 0; p < 3; p++) { PUSH(m, of, q.p[p]); box.lo = lower(box.lo, q.p[p]); box.hi = upper(box.hi, q.p[p]); }
        } }
        if (part) {
        // A thing that is closed looks nowhere: then from the front, a little aside.
        face = len(face) > 0.25f * all ? unit(face) : sight_toward(30.f, 15.f);
        at = mul(add(box.lo, box.hi), 0.5f);
        t.across = across > 0.f ? across : 1.08f * len(sub(box.hi, box.lo));
        // Close to a thing in two places, a pair of eyes: one of them, not the middle between them where nothing is of it.
        if (across > 0.f && of.n) {
            const V3 middle = at;
            size_t near_to = 0;
            for (size_t i = 1; i < of.n; i++) if (len(sub(of.p[i], middle)) < len(sub(of.p[near_to], middle))) near_to = i;
            if (len(sub(of.p[near_to], middle)) > .25f * across) {
                Box3 one = {of.p[near_to], of.p[near_to]};
                V3 looks = {{0.f}};
                for (size_t i = 0; i + 2 < of.n; i += 3) {
                    if (len(sub(of.p[i], of.p[near_to])) > leastf(across, 1.8f * len(sub(of.p[near_to], middle)))) { for (size_t t_ = 0; t_ < 3; t_++) of.p[i + t_] = of.p[near_to]; continue; }
                    for (size_t t_ = 0; t_ < 3; t_++) { one.lo = lower(one.lo, of.p[i + t_]); one.hi = upper(one.hi, of.p[i + t_]); }
                    const V3 n = cross(sub(of.p[i + 1], of.p[i]), sub(of.p[i + 2], of.p[i]));
                    if (isfinite(len(n))) looks = add(looks, n);
                }
                at = mul(add(one.lo, one.hi), .5f);
                if (len(looks) > 0.f) face = unit(looks);
            }
        }
        if (across > 0.f) of.n = 0;
        }
    } else { c->why = NEAR; return false; }
    t.at = at;
    for (size_t w = 0; w < (from->n ? from->n : 1); w++) {
        View v = eye_view();
        v.lens = 85.f;
        v.fill = 0.94f;
        const float dist = t.across * v.lens / 36.f;
        if (from->n) { v.turn = from->p[w].turn; v.tilt = from->p[w].tilt; }
        else {
            // Straight at it, or from where it can be seen.
            float turn, tilt, best = -1.f;
            angles_of(face, &turn, &tilt);
            for (size_t i = 0; i < TRIES && best < 0.97f; i++) {
                const float a = turn + TRY[i][0], b = withinf(tilt + TRY[i][1], -85.f, 85.f);
                const V3 to = sight_toward(a, b);
                float worth = mostf(dot(to, face), 0.f);
                if (in.n) {
                    View u = eye_view();
                    u.turn = a; u.tilt = b;
                    Mem own;
                    mem_open(&own);
                    const SeeCam cam = see_around(&own, of.n ? of.p : &at, of.n ? of.n : 1, &u, (size_t[2]){72, 72});
                    const Layer *slot = mesh_layer(s, "mat");
                    const SeeSeen g = see_seen(&own, s, &cam, (size_t[2]){72, 72}, &(SeeAsk){&(Clear){c->b, slot && slot->data.kind == OF_U32 ? &slot->data.u32 : NULL, in.p}, NULL, solid_, NULL}, c->threads);
                    size_t is = 0, any = 0;
                    for (size_t q = 0; q < g.tri.n; q++) { any += g.tri.p[q] != SEE_NONE; is += g.tri.p[q] != SEE_NONE && in.p[g.tri.p[q]]; }
                    worth = (0.3f + 0.7f * mostf(dot(to, face), 0.f)) * (float)is / (float)(any ? any : 1);
                    mem_close(&own);
                } else if (place_ && blocked(s, at, to, dist, SIZE_MAX)) worth *= 0.2f;
                if (worth > best) { best = worth; v.turn = a; v.tilt = b; }
            }
        }
        Stand o = t;
        o.turn = v.turn;
        o.tilt = v.tilt;
        if (of.n) sized(c, &o, &v, of.p, of.n, side);
        else {
            o.size[0] = o.size[1] = side;
            v.to = (MaybeV3){true, at};
            v.from = (MaybeV3){true, add(at, mul(sight_toward(v.turn, v.tilt), dist))};
            o.cam = see_around(m, &at, 1, &v, o.size);
        }
        o.says = from->n ? SAY("%s, %s", name, from->p[w].says) : name;
        PUSH(m, *out, o);
    }
    return true;
}
static bool from_far(Call *c, float far, const Stance *w, Stands *out) {
    Mem *m = c->m;
    Box3 box;
    if (!mesh_box(c->mesh, &box)) return true;
    // A game's picture of 1920 by 1080 that shows a quarter of the way round: 960 pixels at one metre off for each metre.
    const V3 mid = mul(add(box.lo, box.hi), 0.5f), back = sight_toward(w->turn, w->tilt);
    const float across = len(sub(box.hi, box.lo)) * 1.05f, px = withinf(across / far * 960.f, 6.f, 900.f);
    if (far < 0.6f * len(sub(box.hi, box.lo))) { c->why = SAY("away is how many metres off the camera is: %.3g is within the thing; near= shows a part of it", (double)far); return false; }
    View v = eye_view();
    Stand t = {.far = far, .turn = w->turn, .tilt = w->tilt};
    v.turn = w->turn; v.tilt = w->tilt;
    v.to = (MaybeV3){true, mid};
    v.from = (MaybeV3){true, add(mid, mul(back, far))};
    t.size[0] = t.size[1] = place((double)ceilf(px));
    v.lens = 18.f / ((float)t.size[0] / 2.f / 960.f);
    t.cam = see_around(m, &mid, 1, &v, t.size);
    t.says = SAY("%s, %.3g m", w->says, (double)far);
    PUSH(m, *out, t);
    return true;
}
/// As large as it is, and beside it the same dots drawn larger, cut to what is there.
static SeePhoto larger(Mem *m, const SeePhoto *p, size_t side) {
    size_t b[4] = {p->w, p->h, 0, 0};
    for (size_t i = 0; i < p->px.n; i++) if (p->px.p[i].c[3]) { const size_t x = i % p->w, y = i / p->w; if (x < b[0]) b[0] = x; if (y < b[1]) b[1] = y; if (x + 1 > b[2]) b[2] = x + 1; if (y + 1 > b[3]) b[3] = y + 1; }
    if (b[2] <= b[0]) return *p;
    const size_t w = b[2] - b[0], h = b[3] - b[1], by = 1 + (side - 1) / (w > h ? w : h), k = by > 12 ? 12 : by, gap = 6;
    SeePhoto o = {.w = k > 1 ? w + gap + w * k : w, .h = h * k};
    SIZED(m, o.px, o.w * o.h);
    FILL(o.px, ((Rgba){{0, 0, 0, 0}}));
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) o.px.p[(o.h - h + y) * o.w + x] = AT(p->px, (b[1] + y) * p->w + b[0] + x);
    if (k > 1) for (size_t y = 0; y < o.h; y++) for (size_t x = 0; x < w * k; x++) o.px.p[y * o.w + w + gap + x] = AT(p->px, (b[1] + y / k) * p->w + b[0] + x / k);
    return o;
}
/// Rows of panels in the order they are asked for, at the width that takes the least room. Panels too large for that go by the longer side of the sheet:
/// whoever looks at it sees it made as small as that side says, and one column of eight large ones was a ribbon with nothing to be seen on it.
static void packed(SightPanels *l, size_t *w, size_t *h) {
    enum { FITS, LARGE, PUT };
    float best = FLT_MAX;
    size_t by = WIDEST, all = 0;
    for (size_t i = 0; i < l->n; i++) all += l->p[i].is.w + 3;
    for (int turn = FITS; turn <= PUT; turn++) {
        if (turn == LARGE && best < FLT_MAX) continue;
        const size_t to = turn == PUT ? by : turn == LARGE && all > WIDEST ? all : WIDEST;
        for (size_t wide_ = turn == PUT ? by : 200; wide_ <= to; wide_ += 25) {
            size_t x = 0, y = 0, high = 0, over = 0;
            for (size_t i = 0; i < l->n; i++) {
                SightPanel *p = &l->p[i];
                if (x && x + p->is.w > wide_) { y += high + 2; x = high = 0; }
                if (turn == PUT) { p->x = x; p->y = y; }
                x += p->is.w;
                over = x > over ? x : over;
                x += 3;
                high = p->is.h + SIGHT_HEAD > high ? p->is.h + SIGHT_HEAD : high;
            }
            y += high;
            if (turn == PUT) { *w = over ? over : 1; *h = y ? y : 1; }
            if (turn == PUT || !over || !y || (turn == FITS && y > WIDEST)) continue;
            // Of two that take about the same, the one that is no strip.
            float worth = (float)(over * y) * (1.f + 0.05f * fabsf(log2f((float)over / (float)y / 1.4f)));
            if (turn == LARGE) worth = (float)(over > y ? over : y) + 1e-4f * (float)(over + y);
            if (worth < best) { best = worth; by = wide_; }
        }
    }
}
SeePaper sight_sheet(Mem *m, SightPanels *all, bool laid) {
    size_t w = 1, h = 1;
    if (laid) for (size_t i = 0; i < all->n; i++) { const SightPanel *p = &all->p[i]; if (p->x + p->is.w > w) w = p->x + p->is.w; if (p->y + SIGHT_HEAD + p->is.h > h) h = p->y + SIGHT_HEAD + p->is.h; }
    else packed(all, &w, &h);
    SeePaper paper = see_paper(m, w, h);
    for (size_t i = 0; i < all->n; i++) {
        const SightPanel *p = &all->p[i];
        see_put(&paper, &p->is, p->x, p->y + SIGHT_HEAD);
        // No longer than its picture is wide, so that it runs into no other.
        const size_t fits = p->is.w / 4;
        see_say(&paper, SAY("%.*s", (int)(fits < 200 ? fits : 200), p->head), (int64_t)p->x + 1, (int64_t)p->y + 1, 1, (Rgba){{230, 232, 236, 255}});
    }
    return paper;
}
static double near_(float x, double by) { return round((double)x * by) / by + 0.; }
static const char *place_said(Call *c, V3 p) { Mem *m = c->m; const int d = c->side < 0.6f ? 4 : c->side < 30.f ? 3 : 2; return SAY("[%.*f, %.*f, %.*f]", d, near_(p.c[0], 1e4), d, near_(p.c[1], 1e4), d, near_(p.c[2], 1e4)); }
static const char *part_said(Call *c, uint32_t t) { Mem *m = c->m; return c->b->parts.n > 1 && t < c->b->part.n ? SAY("%s ", AT(c->b->parts, c->b->part.p[t]).name) : ""; }
static double share_where(const SightFacts *f, const Floats *v, float from, bool under) {
    double all = 0., is = 0.;
    for (size_t i = 0; i < v->n; i++) { all += (double)f->area.p[i]; if (under ? v->p[i] < from : v->p[i] > from) is += (double)f->area.p[i]; }
    return all > 0. ? is / all : 0.;
}
/// What is amiss, in words, each with where.
static void words(Call *c, const SightFacts *f, const bool looks[LOOKS], Doc *said) {
    Mem *m = c->m;
    Floats bad = {0};
    SIZED(m, bad, f->area.n);
    if (looks[LOOK_FACES]) {
        double turned = 0., all = 0.;
        for (size_t i = 0; i < bad.n; i++) { bad.p[i] = f->turned.p[i] ? 1.f : 0.f; turned += (double)bad.p[i] * (double)f->area.p[i]; all += (double)f->area.p[i]; }
        size_t many = 0;
        for (size_t i = 0; i < bad.n; i++) many += f->turned.p[i] != 0;
        const char *t = "none turned wrong; orange: the back of an open sheet, clear in a game";
        if (many) {
            const SightSpots l = sight_spots(m, c->mesh, f, &bad, 3);
            t = SAY("%zu triangles (%.1f%% of the surface) face the wrong way, magenta:", many, turned / most(all, 1e-30) * 100.);
            for (size_t i = 0; i < l.n; i++) t = SAY("%s%s %s%s%s", t, i ? "," : "", part_said(c, l.p[i].tri), place_said(c, l.p[i].at), f->turned.p[l.p[i].tri] == 2 ? " (a whole shell inside out)" : "");
            t = SAY("%s; turn them over", t);
        }
        stuff_doc_set(m, said, "faces", stuff_doc_text(m, t));
    }
    if (!f->laid) { if (looks[LOOK_UV] || looks[LOOK_STRETCH] || looks[LOOK_TEXELS]) stuff_doc_set(m, said, "uv", stuff_doc_text(m, "it has no UVs")); return; }
    if (looks[LOOK_STRETCH]) {
        const double much = share_where(f, &f->stretch, 2.f, false);
        const char *t = SAY("green even, yellow 1.8, red 2.5 times longer one way; %.1f%% of the surface over 2", much * 100.);
        for (size_t i = 0; i < bad.n; i++) bad.p[i] = f->stretch.p[i] > 2.f ? leastf(f->stretch.p[i], 20.f) : 0.f;
        const SightSpots l = sight_spots(m, c->mesh, f, &bad, much > 0.001 ? 3 : 0);
        for (size_t i = 0; i < l.n; i++) t = SAY("%s%s %s%s %.1f", t, i ? "," : ", worst", part_said(c, l.p[i].tri), place_said(c, l.p[i].at), (double)f->stretch.p[l.p[i].tri]);
        stuff_doc_set(m, said, "stretch", stuff_doc_text(m, t));
    }
    if (looks[LOOK_TEXELS]) {
        bool any = false;
        for (size_t i = 0; i < c->b->looks.n && i < 255; i++) any |= f->size[i][0] > 0;
        const char *t = any ? SAY("%.0f a metre on the half, %.0f to %.0f on nine tenths; grey as the half, blue finer, red coarser", (double)f->middle, (double)f->low, (double)f->high) : "it has no pictures: the colours are how its layout is spread, grey as the half, red coarser";
        const double few = share_where(f, &f->texels, f->middle * 0.5f, true);
        for (size_t i = 0; i < bad.n; i++) bad.p[i] = f->texels.p[i] < f->middle * 0.5f ? f->middle / mostf(f->texels.p[i], f->middle * 0.02f) : 0.f;
        const SightSpots l = sight_spots(m, c->mesh, f, &bad, few > 0.001 ? 3 : 0);
        if (l.n) t = SAY("%s; %.1f%% has less than half of that,", t, few * 100.);
        for (size_t i = 0; i < l.n; i++) t = SAY("%s%s %s%s %.0f", t, i ? "," : " worst", part_said(c, l.p[i].tri), place_said(c, l.p[i].at), (double)f->texels.p[l.p[i].tri]);
        stuff_doc_set(m, said, "texels", stuff_doc_text(m, t));
    }
}
Doc *sight_call(Mem *m, Star *s, const char *root, const Json *req, const BodyOf *b, const SightHairs *hairs, unsigned threads) {
    static const LookWord NO_FLAT = {"", L(LIT) | L(CLAY) | L(STRETCH) | L(TEXELS) | L(FACES) | L(PARTS)};
    ReviewStand rest = {.mesh = b->mesh};
    const char *still;
    // At a moment of a clip it is looked at as it stands then, and a bone is where it is then.
    const ReviewWhen when = review_when(m, b, req);
    if (!when.clip && json_get(req, "time")->kind != JSON_NULL) return folder_fail(m, SAY("%s has no clip, so no moment of one: leave out time", b->name));
    if (when.clip && !review_stand(m, s, b, when, threads, &rest, &still)) return folder_fail(m, still);
    if (!when.clip && review_joints(b) > 1 && !review_stand(m, s, b, when, threads, &rest, &still)) rest = (ReviewStand){.mesh = b->mesh};
    Call c = {m, s, root, b, rest.mesh, &rest.bones, threads, mostf(review_size(b->mesh), 1e-9f), NULL};
    bool looks[LOOKS];
    double x;
    uint64_t u;
    if (!c.mesh->corners.n) return folder_fail(m, SAY("%s has no triangles that can be drawn", b->name));
    if (!looks_of(&c, req, looks)) return folder_fail(m, c.why);
    // ---- from where
    Stances from = {0};
    Json one[4];
    static const Json NOWHERE = {.kind = JSON_NULL};
    const Json *f = json_get(req, "from");
    const Json turned = {.kind = JSON_LIST, .n = 2, .list = (Json[2]){*json_get(req, "turn"), *json_get(req, "tilt")}};
    if (f->kind == JSON_NULL && json_get(req, "views")->kind != JSON_NULL && !json_is(json_get(req, "views"), "sheet")) f = json_get(req, "views");
    const bool any_way = turned.list[0].kind == JSON_NUMBER || turned.list[1].kind == JSON_NUMBER;
    if (f->kind != JSON_NULL && any_way) {
        // A side and how far it is turned from there: one way; what is turned already is told.
        Stance w;
        double by[2] = {0., 0.};
        if (f->kind != JSON_TEXT) return folder_fail(m, "from, or views, says where it is seen from already, such as [turn, tilt]: leave that out, or turn and tilt");
        if (!way_of(&c, f, &w)) return folder_fail(m, c.why);
        json_f64(&turned.list[0], &by[0]);
        if (json_f64(&turned.list[1], &by[1])) w.tilt = withinf((float)by[1], -90.f, 90.f);
        w.turn += (float)by[0];
        if (w.photo > 0.f) return folder_fail(m, "from=\"photo:..\" is that camera; leave out turn and tilt");
        w.says = SAY("turn %.0f tilt %.0f", (double)w.turn, (double)w.tilt);
        PUSH(m, from, w);
        f = &NOWHERE;
    } else if (any_way && turned.list[0].kind != JSON_NUMBER) {
        json_f64(&turned.list[1], &x);
        PUSH(m, from, ((Stance){.says = SAY("turn 35 tilt %.0f", x), .turn = 35.f, .tilt = withinf((float)x, -90.f, 90.f)}));
    } else if (f->kind == JSON_NULL && any_way) { if (turned.list[1].kind == JSON_NULL && json_f64(&turned.list[0], &x)) PUSH(m, from, ((Stance){.says = SAY("turn %.0f tilt 25", x), .turn = (float)x, .tilt = 25.f})); else f = &turned; }
    const Json *l = list_of(f, &one[0], true);
    for (size_t i = 0; i < l->n; i++) { Stance w; if (!way_of(&c, json_at(l, i), &w)) return folder_fail(m, c.why); PUSH(m, from, w); }
    if (json_get(req, "camera")->kind != JSON_NULL) {
        // How high its picture is nobody says: high enough, for only the part that has the thing is shown.
        Stance w = {.says = "by that camera", .photo = .3f};
        if (from.n) return folder_fail(m, "camera says where it is seen from already: leave out from, turn and tilt");
        if (!sight_camera(m, root, req, w.photo, &w.eye, &c.why)) return folder_fail(m, c.why);
        angles_of(w.eye.back, &w.turn, &w.tilt);
        PUSH(m, from, w);
    }
    // ---- under what
    struct { const char *says; SeeLight is; } lights[4];
    size_t lit = 0;
    l = list_of(json_get(req, "light"), &one[1], false);
    for (size_t i = 0; i < l->n && lit < 4; i++) {
        size_t k = 0;
        while (k < COUNT(LIGHTS) && !json_is(json_at(l, i), LIGHTS[k].word)) k++;
        if (k == COUNT(LIGHTS)) return folder_fail(m, "light is studio, day, grazing (from the side, for bumps and dents) or flat, or a list of those; for more, art_render");
        lights[lit].says = LIGHTS[k].word;
        lights[lit++].is = LIGHTS[k].is;
    }
    if (!lit) { lights[0].says = ""; lights[0].is = LIGHTS[0].is; lit = 1; }
    // ---- near what, how far off
    const Json *near = json_get(req, "near"), *away = json_get(req, "away"), *across = json_get(req, "across");
    if (near->kind == JSON_NULL && json_get(req, "at")->kind != JSON_NULL) near = json_get(req, "at");
    float wide_ = 0.f;
    if (json_f64(json_get(req, "zoom"), &x) && x > 0.) wide_ = c.side / (float)x;
    if (across->kind != JSON_NULL && !(json_f64(across, &x) && x > 1e-6 && x < 1e6 && (wide_ = (float)x) > 0.f)) return folder_fail(m, "across is how many metres of the thing a picture shows, such as 0.05");
    const Json *places = list_of(near, &one[2], true), *offs = list_of(away, &one[3], false);
    if (places->n && offs->n) return folder_fail(m, "away shows all of it as large as in the game, near a part of it large: one or the other");
    size_t count = 0, flats = 0, looks_n = 0;
    for (int i = 0; i < LOOKS; i++) if (looks[i]) { looks_n++; count += i <= LOOK_CLAY ? lit : 1; flats += !(NO_FLAT.looks >> i & 1); }
    const bool alone = looks_n == 1 && looks[LOOK_LIT] && lit == 1;
    if (!from.n && !places->n) {
        static const int WHOLE[4] = {18, 1, 2, 4}, TWO[2] = {18, 21}, ONE_[1] = {18};
        const int *of = offs->n || count > 6 ? ONE_ : alone ? WHOLE : TWO;
        for (int i = 0; i < (offs->n || count > 6 ? 1 : alone ? 4 : 2); i++) PUSH(m, from, ((Stance){.says = FROM[of[i]].says, .turn = FROM[of[i]].turn, .tilt = FROM[of[i]].tilt}));
    }
    const size_t stands_n = (places->n ? places->n * (from.n ? from.n : 1) : from.n) * (offs->n && !places->n ? offs->n : 1);
    if (stands_n * count + flats > PANELS) return folder_fail(m, SAY("that is %zu pictures; %d at most in one sheet: fewer looks, sides or places", stands_n * count + flats, PANELS));
    size_t side = place((double)withinf(sqrtf(400000.f / (float)(stands_n * count + flats)), 130.f, 460.f));
    if (json_u64(json_get(req, "size"), &u) && u > 8192) return folder_fail(m, "size is the pixels of a side of each picture, 32 to 1400");
    if (json_u64(json_get(req, "size"), &u)) side = u < 32 ? 32 : u > 1400 ? 1400 : (size_t)u;
    Stands stands = {0};
    for (size_t i = 0; i < places->n; i++) if (!close_to(&c, json_at(places, i), wide_, &from, side, &stands)) return folder_fail(m, c.why);
    for (size_t i = 0; i < offs->n && !places->n; i++) {
        if (!json_f64(json_at(offs, i), &x) || !(x > 0. && x < 1e5)) return folder_fail(m, "away is how many metres off the game's camera is, such as 5, or a list of those");
        for (size_t k = 0; k < from.n; k++) if (!from_far(&c, (float)x, &from.p[k], &stands)) return folder_fail(m, c.why);
    }
    V3s all_ = c.mesh->at;
    if (hairs && hairs->ends.n) {
        all_ = (V3s){0};
        for (size_t i = 0; i < c.mesh->at.n; i++) PUSH(m, all_, c.mesh->at.p[i]);
        for (size_t i = 0; i < hairs->ends.n; i++) PUSH(m, all_, hairs->ends.p[i]);
    }
    for (size_t i = 0; i < from.n && !places->n && !offs->n; i++) {
        const Stance *w = &from.p[i];
        Stand t = {.says = w->says, .turn = w->turn, .tilt = w->tilt};
        if (w->photo > 0.f) {
            // Only the part of the photograph's picture that has it.
            const SeeCam whole_ = {w->eye, {0.f, 0.f}};
            float box_[4] = {1.f, 1.f, 0.f, 0.f};
            for (size_t k = 0; k < all_.n; k++) { const V2 at = see_at(&whole_, all_.p[k]); if ((w->eye.flat || dot(sub(all_.p[k], w->eye.at), w->eye.back) < 0.f) && isfinite(at.c[0]) && isfinite(at.c[1])) { for (int d = 0; d < 2; d++) { box_[d] = leastf(box_[d], at.c[d]); box_[d + 2] = mostf(box_[d + 2], at.c[d]); } } }
            for (int d = 0; d < 2; d++) { box_[d] = withinf(box_[d] - 0.01f, 0.f, 1.f); box_[d + 2] = withinf(box_[d + 2] + 0.01f, 0.f, 1.f); }
            if (!(box_[2] > box_[0] + 1e-3f && box_[3] > box_[1] + 1e-3f)) return folder_fail(m, SAY(strncmp(w->says, "as ", 3) ? "%s does not show it: its places are in the metres of a .glb, Y up, the front to +Z" : "the camera of %s does not show it", w->says + 3));
            t.cam = see_crop(&whole_, box_);
            const float r = sqrtf(withinf(w->photo * (box_[2] - box_[0]) / (box_[3] - box_[1]), 0.2f, 5.f));
            t.size[0] = place((double)roundf((float)side * r));
            t.size[1] = place((double)roundf((float)side / r));
        } else {
            View v = eye_view();
            v.turn = w->turn; v.tilt = w->tilt; v.fill = 0.96f;
            if (wide_ > 0.f) { v.flat = true; v.across = (MaybeF){true, wide_}; t.size[0] = t.size[1] = side; t.cam = see_around(m, all_.p, all_.n, &v, t.size); }
            else sized(&c, &t, &v, all_.p, all_.n, side);
        }
        PUSH(m, stands, t);
    }
    // ---- drawn
    const SightFacts facts = sight_facts(m, b, c.mesh);
    const Sight kit = sight_open(m, b, c.mesh, &facts, looks, threads);
    Doc *said = stuff_doc_object(m);
    SightPanels all = {0};
    for (size_t i = 0; i < stands.n; i++) {
        const Stand *t = &stands.p[i];
        SeeSeen seen = {0};
        for (int k = 0; k < LOOKS; k++) for (size_t q = 0; looks[k] && q < (k <= LOOK_CLAY ? lit : 1); q++) {
            const bool real = k == LOOK_LIT && hairs && hairs->draw;
            SightPanel p = {0};
            if (!real) p.is = sight_draw(m, &kit, (SightLook)k, &t->cam, t->size, lights[q].is, &seen);
            else if (!hairs->draw(hairs->of, m, &t->cam, t->size, lights[q].is, &p.is, &c.why)) return folder_fail(m, c.why);
            const char *light = k <= LOOK_CLAY && *lights[q].says ? SAY(", %s light", lights[q].says) : "";
            if (t->far > 0.f) p.is = larger(m, &p.is, side * 3 / 5);
            p.head = alone ? t->says : SAY("%s%s, %s", sight_looks[k], light, t->says);
            if (hairs && hairs->both && !real) p.head = SAY("strips, %s", p.head);
            PUSH(m, all, p);
        }
    }
    // The pictures of the material that most of it is of, or of the part that is looked at.
    double of[256] = {0.};
    for (size_t t = 0; t < facts.area.n; t++) of[facts.slot.p[t]] += (double)facts.area.p[t];
    size_t slot = 0;
    for (size_t i = 1; i < b->looks.n && i < 255; i++) if (of[i] > of[slot]) slot = i;
    for (size_t i = 0; i < places->n; i++) for (size_t k = 0; k < b->mats.n && k < b->looks.n && k < 255; k++) if (json_is(json_at(places, i), b->mats.p[k])) slot = k;
    if (flats && facts.laid && slot < b->looks.n) {
        const float r = facts.size[slot][0] ? sqrtf(withinf((float)facts.size[slot][0] / (float)facts.size[slot][1], 0.25f, 4.f)) : 1.f;
        const size_t to[2] = {place((double)roundf((float)side * r)), place((double)roundf((float)side / r))};
        for (int k = 0; k < LOOKS; k++) {
            float used, over;
            if (!looks[k] || NO_FLAT.looks >> k & 1) continue;
            SightPanel p = {.is = sight_flat(m, &kit, (SightLook)k, slot, to, &used, &over), .head = SAY("%s, flat%s", sight_looks[k], b->looks.n > 1 ? SAY(", %s", b->mats.p[slot]) : "")};
            PUSH(m, all, p);
            if (k != LOOK_UV) continue;
            Ids seen = {0};
            size_t pieces = 0;
            SIZED(m, seen, facts.pieces);
            FILL(seen, 0);
            for (size_t t = 0; t < facts.piece.n; t++) if (facts.slot.p[t] == slot && !seen.p[facts.piece.p[t]]++) pieces++;
            const char *t = SAY("%zu pieces, %.0f%% of the picture used", pieces, (double)used * 100.);
            t = over < 0.f ? SAY("%s; the picture is laid over and over", t) : over > 0.002f ? SAY("%s; %.1f%% is used twice, red: mirrored on purpose, or paint shows in two places", t, (double)over * 100.) : SAY("%s, none twice", t);
            stuff_doc_set(m, said, "uv", stuff_doc_text(m, t));
        }
        if (b->looks.n > 1) stuff_doc_set(m, said, "flat_of", stuff_doc_text(m, SAY("%s; near=<another material> shows that one's", b->mats.p[slot])));
    }
    const char *none = "";
    for (int k = LOOK_COLOR; k <= LOOK_EMIT; k++) if (looks[k] && slot < b->looks.n && !kit.maps[slot][k].w) {
        const Material *a = &b->looks.p[slot];
        const float v = k == LOOK_ROUGH ? a->rough : k == LOOK_METAL ? a->metal : 1.f;
        none = SAY("%s%s%s%s", none, *none ? ", " : "", sight_looks[k], k == LOOK_ROUGH || k == LOOK_METAL ? SAY(" (%.2g all over)", (double)v) : "");
    }
    if (*none) stuff_doc_set(m, said, "no_picture_of", stuff_doc_text(m, none));
    SeePaper paper = sight_sheet(m, &all, false);
    const Bytes png = see_png(m, &paper);
    const char *path = SAY(".relay-art/views/%s.sight%s.png", match_file(m, b->name), folder_mark(m, req, NULL)), *before, *why;
    if (!folder_picture(m, root, path, png.p, png.n, &before, &why)) return folder_fail(m, why);
    folder_few(m, root, ".relay-art/views", SAY("%s.sight", match_file(m, b->name)));
    // ---- in words
    Doc *v = stuff_doc_object(m);
    Box3 box;
    stuff_doc_set(m, v, "asset", stuff_doc_text(m, b->name));
    stuff_doc_set(m, v, "path", stuff_doc_text(m, path));
    if (before) stuff_doc_set(m, v, "before", stuff_doc_text(m, before));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    if (when.clip) stuff_doc_set(m, v, "at", stuff_doc_text(m, SAY("%s, %.4g s", when.clip, (double)when.time)));
    if (mesh_box(c.mesh, &box)) { const V3 e = sub(box.hi, box.lo); stuff_doc_set(m, v, "metres", stuff_doc_text(m, SAY("%.3g wide, %.3g deep, %.3g high", (double)e.c[0], (double)e.c[1], (double)e.c[2]))); }
    stuff_doc_set(m, v, "tris", stuff_doc_whole(m, c.mesh->corners.n / 3));
    if (places->n) {
        Doc *n = stuff_doc_list(m);
        for (size_t i = 0; i < stands.n; i++) { const Stand *t = &stands.p[i]; stuff_doc_add(m, n, stuff_doc_text(m, SAY("%s: from [%.0f, %.0f], %.3g m across", t->says, near_(t->turn > 180.f ? t->turn - 360.f : t->turn < -180.f ? t->turn + 360.f : t->turn, 1.), near_(t->tilt, 1.), (double)t->across))); }
        stuff_doc_set(m, v, "near", n);
    }
    if (offs->n && !places->n) {
        Doc *n = stuff_doc_list(m);
        for (size_t i = 0; i < stands.n; i += from.n) {
            const float a = 960.f / stands.p[i].far;
            stuff_doc_add(m, n, stuff_doc_text(m, SAY("%.3g m: a millimetre is %.2g pixels%s", (double)stands.p[i].far, (double)a / 1e3, facts.middle > 1.f && facts.size[slot][0] ? SAY(", %.1f texels a pixel%s", (double)(facts.middle / a), facts.middle / a > 2.5f ? ": its pictures could be smaller" : facts.middle / a < 0.7f ? ": its pictures are too coarse" : "") : "")));
        }
        stuff_doc_set(m, v, "in_game", n);
    }
    if (hairs) stuff_doc_set(m, v, "hair", stuff_doc_text(m, hairs->said));
    words(&c, &facts, looks, v);
    for (size_t i = 0; i < said->of.n; i++) stuff_doc_set(m, v, said->of.p[i].key, said->of.p[i].is);
    if (looks[LOOK_PARTS]) {
        Doc *n = stuff_doc_object(m);
        for (size_t i = 0; i < b->parts.n && i < 40; i++) if (b->parts.p[i].tris.n) { const Rgba h_ = sight_hue((uint32_t)i); stuff_doc_set(m, n, b->parts.p[i].name, stuff_doc_text(m, SAY("#%02x%02x%02x", h_.c[0], h_.c[1], h_.c[2]))); }
        stuff_doc_set(m, v, "parts", n);
    }
    if (json_get(req, "inline")->kind == JSON_TRUE) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
