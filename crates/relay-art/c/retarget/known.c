// Which bone of a body is which of ours: first by what they are called, whoever named them, and where that leaves a limb open or says one
// thing twice, by where they stand. A person at rest is alike on both sides, has its hands at the ends of two like bones that hang on one
// above the hips, and its ankles at the ends of two like ones that hang on the hips; more is not asked of it.
#include <float.h>
#include <ctype.h>
#include "retarget/in.h"

/// More bones than any body has that a game moves: faces with all their own are some hundreds.
enum { MOST = 4096 };

static bool lowered_has(const char *name, const char *word) {
    const size_t n = strlen(word);
    for (; *name; name++) { size_t k = 0; while (k < n && name[k] && tolower((unsigned char)name[k]) == word[k]) k++; if (k == n) return true; }
    return false;
}
static bool ends_on(const char *name, const char *word) { const size_t a = strlen(name), b = strlen(word); return a >= b && lowered_has(name + a - b, word); }
/// What is on a skeleton beside the body: ends, helpers, hair, cloth, a face's own.
static bool beside(const char *name) {
    static const char *const IN[] = {"ik_", "_ik", "ik.", "twist", "roll", "corrective", "socket", "attach", "helper", "nub", "endsite", "end_site", "jiggle", "breast", "skirt", "cape", "cloak", "hair", "weapon", "prop",
        "facial", "eye", "jaw", "tongue", "teeth", "brow", "cheek", "_sec_", "j_adj", "mch-", "vb "}, *const LAST[] = {"_end", "ear", "ear_l", "ear_r"};
    for (size_t i = 0; i < sizeof IN / sizeof *IN; i++) if (lowered_has(name, IN[i])) return true;
    for (size_t i = 0; i < sizeof LAST / sizeof *LAST; i++) if (ends_on(name, LAST[i])) return true;
    return false;
}

typedef struct {
    Mem *m; const Figure *f; size_t n;
    Pose g;
    Words plain;
    Ats twin;                   // the one across from it
    Flags off, mid;             // beside the body; on its middle
    Floats held;                // how much skin hangs on it; none for a file of clips
    float low, tall, at;
    V3 across, ahead;           // level, of length 1; `ahead` is only known to a sign until `look`
    bool looks;
    Words ours; Flags placed;
} Look;
typedef struct { size_t c[3]; float score; } Limb;
#define X_(l, j) (dot(AT((l)->g, j).t, (l)->across) - (l)->at)
#define Z_(l, j) (AT((l)->g, j).t.c[2])
static float apart(const Look *l, size_t a, size_t b) { return len(sub(AT(l->g, a).t, AT(l->g, b).t)); }
static size_t above(const Look *l, size_t j) { return AT(l->f->joints, j).parent; }
static bool under(const Look *l, size_t j, size_t top) { return j != top && rig_under(l->f, j, top); }
#define KIDS(l, j, k) for (size_t k = (j) + 1; k < (l)->n; k++) if (above(l, k) == (j) && !AT((l)->off, k))
static size_t kids_of(const Look *l, size_t j) { size_t o = 0; KIDS(l, j, k) o++; return o; }

// ---- its two sides
static size_t across_from(const Look *l, size_t j, V3 way, float at) {
    const V3 p = AT(l->g, j).t, q = sub(p, mul(way, 2.f * (dot(p, way) - at)));
    float best = 0.03f * l->tall; size_t o = NO_BONE;
    for (size_t k = 0; k < l->n; k++) { const float d = len(sub(AT(l->g, k).t, q)); if (k != j && d < best) { best = d; o = k; } }
    return o;
}
static bool sides(Look *l) {
    float most_ = 0.f; bool any = false;
    for (int w = 0; w < 2; w++) {
        const V3 way = w ? v3(0.f, 1.f, 0.f) : v3(1.f, 0.f, 0.f);
        float lo = FLT_MAX, hi = -FLT_MAX;
        for (size_t j = 0; j < l->n; j++) if (!AT(l->off, j)) { const float x = dot(l->g.p[j].t, way); lo = leastf(lo, x); hi = mostf(hi, x); }
        for (int c = 0; c < 2; c++) {
            const float at = c ? (lo + hi) * 0.5f : 0.f; float far = 0.f;
            // By how far out they are: a back that bends has many that are nearly across from one another.
            for (size_t j = 0; j < l->n; j++) { const float x = dot(l->g.p[j].t, way) - at; if (!l->off.p[j] && x > 0.03f * l->tall && across_from(l, j, way, at) != NO_BONE) far += x; }
            if (far > most_ * 1.001f) { most_ = far; l->across = way; l->at = at; any = true; }
        }
    }
    if (!any) return false;
    l->ahead = v3(l->across.c[1], -l->across.c[0], 0.f);
    SIZED(l->m, l->twin, l->n);
    SIZED(l->m, l->mid, l->n);
    for (size_t j = 0; j < l->n; j++) {
        l->mid.p[j] = fabsf(X_(l, j)) < 0.015f * l->tall;
        l->twin.p[j] = l->mid.p[j] ? NO_BONE : across_from(l, j, l->across, l->at);
    }
    return true;
}

// ---- limbs by where they are
/// Of what lies between the middle and `end`, the two that make like halves of it.
static Limb halves(const Look *l, size_t end) {
    Limb o = {{NO_BONE, NO_BONE, end}, -FLT_MAX};
    for (size_t e = above(l, end); e != NO_BONE && !AT(l->mid, e); e = above(l, e)) for (size_t s = above(l, e); s != NO_BONE && !AT(l->mid, s); s = above(l, s)) {
        const float a = apart(l, s, e), b = apart(l, e, end), all = a + b, x = all - 2.f * fabsf(a - b);
        if (a > 0.05f * l->tall && b > 0.05f * l->tall && x > o.score) o = (Limb){{s, e, end}, x};
    }
    return o;
}
static bool limb_by_place(const Look *l, bool arm, Limb *out) {
    const float t = l->tall;
    *out = (Limb){{NO_BONE, NO_BONE, NO_BONE}, -FLT_MAX};
    for (size_t j = 0; j < l->n; j++) {
        if (l->off.p[j] || l->mid.p[j] || l->twin.p[j] == NO_BONE || !(X_(l, j) > 0.f)) continue;
        const float z = Z_(l, j) - l->low;
        if (arm ? z < 0.3f * t : z > 0.2f * t) continue;
        Limb o = halves(l, j);
        if (o.c[0] == NO_BONE) continue;
        const float high = Z_(l, o.c[0]) - l->low, all = apart(l, o.c[0], o.c[1]) + apart(l, o.c[1], j);
        if (arm) {
            const size_t many = kids_of(l, j); size_t up = above(l, j);
            if (high < 0.55f * t || all < 0.18f * t || all > 0.75f * t) continue;
            while (up != NO_BONE && AT(l->off, up)) up = above(l, up);
            if (many >= 3) o.score += 0.12f * t;
            if (up == NO_BONE || apart(l, j, up) < 0.06f * t) o.score -= 0.10f * t;
            if (many == 1) KIDS(l, j, k) if (apart(l, j, k) >= 0.06f * t) o.score -= 0.10f * t;
            if (l->held.n && !(AT(l->held, j) > 0.f)) o.score -= 0.10f * t;
        } else {
            const V3 a = AT(l->g, o.c[1]).t, b = AT(l->g, j).t;
            if (high < 0.3f * t || high > 0.7f * t || all < 0.25f * t) continue;
            o.score -= hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]);
        }
        if (o.score > out->score) *out = o;
    }
    return out->c[0] != NO_BONE;
}
static bool twins_of(const Look *l, const Limb *of, Limb *out) {
    *out = *of;
    for (int k = 0; k < 3; k++) if ((out->c[k] = AT(l->twin, of->c[k])) == NO_BONE) return false;
    return under(l, out->c[2], out->c[1]) && under(l, out->c[1], out->c[0]);
}

// ---- by name
/// The one bone of that name, whoever named it; none when it is said of two.
static size_t named(const Look *l, const char *word) {
    size_t o = NO_BONE;
    for (size_t j = 0; j < l->n; j++) if (!l->off.p[j] && !strcmp(l->plain.p[j], word)) { if (o != NO_BONE) return NO_BONE; o = j; }
    return o;
}
static bool limb_by_name(const Look *l, const char *const word[3], char side, Limb *out) {
    for (int k = 0; k < 3; k++) if ((out->c[k] = named(l, rig_words(l->m, "%s_%c", word[k], side))) == NO_BONE) return false;
    return under(l, out->c[2], out->c[1]) && under(l, out->c[1], out->c[0]);
}
static void call(Look *l, size_t j, const char *ours) { if (j != NO_BONE && !AT(l->ours, j)) { AT(l->ours, j) = ours; AT(l->placed, j) = strcmp(AT(l->plain, j), ours) != 0; } }

/// Both of a pair: [0] is the one on its left. `named_so`: whether names said it.
static bool pair_of(const Look *l, bool arm, Limb out[2], bool *named_so) {
    static const char *const WORD[2][3] = {{"thigh", "calf", "foot"}, {"upperarm", "lowerarm", "hand"}};
    *named_so = limb_by_name(l, WORD[arm], 'l', &out[0]) && limb_by_name(l, WORD[arm], 'r', &out[1]);
    if (*named_so) return true;
    return l->across.c[0] + l->across.c[1] != 0.f && limb_by_place(l, arm, &out[0]) && twins_of(l, &out[0], &out[1]);
}

// ---- which way it looks
static void look(Look *l, const Limb leg[2]) {
    float x = 0.f;
    for (int s = 0; s < 2; s++) {
        const size_t foot = leg[s].c[2]; float far = 0.f;
        KIDS(l, foot, k) { const float d = dot(sub(AT(l->g, k).t, AT(l->g, foot).t), l->ahead); if (fabsf(d) > fabsf(far)) far = d; }
        if (fabsf(far) < 0.01f * l->tall && l->held.n) {
            // Feet with no toes to them: by where the skin on them reaches.
            float lo = FLT_MAX, hi = -FLT_MAX; const float at = dot(AT(l->g, foot).t, l->ahead);
            for (size_t v = 0; v < l->f->skin.n && v < l->f->mesh.at.n; v++) if (l->f->skin.p[v].c[0].by > 0.5f && l->f->skin.p[v].c[0].bone == foot) { const float d = dot(l->f->mesh.at.p[v], l->ahead) - at; lo = leastf(lo, d); hi = mostf(hi, d); }
            if (hi > lo) far = (lo + hi) * 0.5f;
        }
        x += far;
    }
    l->looks = fabsf(x) > 0.01f * l->tall;
    if (x < 0.f) l->ahead = mul(l->ahead, -1.f);
}
static bool on_left(const Look *l, size_t j) { return X_(l, j) * (-l->ahead.c[1] * l->across.c[0] + l->ahead.c[0] * l->across.c[1]) > 0.f; }

// ---- the middle
static size_t meet(const Look *l, size_t a, size_t b) { while (a != NO_BONE && !rig_under(l->f, b, a)) a = above(l, a); return a; }
static size_t hips_of(const Look *l, const Limb leg[2]) {
    const size_t is = named(l, "pelvis"), both = meet(l, leg[0].c[0], leg[1].c[0]);
    const V3 at = mul(add(AT(l->g, leg[0].c[0]).t, AT(l->g, leg[1].c[0]).t), 0.5f);
    if (is != NO_BONE && len(sub(AT(l->g, is).t, at)) < 0.15f * l->tall) return is;
    float best = 0.13f * l->tall; size_t o = NO_BONE;
    for (size_t j = 0; j < l->n; j++) {
        if (l->off.p[j] || (l->mid.n && !AT(l->mid, j))) continue;
        // Of two in one place the one the legs hang on.
        const float d = len(sub(l->g.p[j].t, at)) - (both != NO_BONE && rig_under(l->f, both, j) ? 0.03f * l->tall : 0.f);
        if (d < best) { best = d; o = j; }
    }
    return o;
}
static size_t head_of(const Look *l, size_t chest) {
    const size_t is = named(l, "head");
    if (is != NO_BONE) return is;
    size_t j = chest;
    for (size_t step = 0; step < l->n; step++) {
        size_t next = NO_BONE; float best = 0.f;
        // A face hangs on the head by many bones: the head is where the line ends.
        if (j != chest && kids_of(l, j) >= 3) break;
        KIDS(l, j, k) if (AT(l->mid, k) && Z_(l, k) - Z_(l, j) > best && (!l->held.n || AT(l->held, k) > 0.f || kids_of(l, k))) { best = Z_(l, k) - Z_(l, j); next = k; }
        if (next == NO_BONE) break;
        j = next;
    }
    return j == chest ? NO_BONE : j;
}
/// How far up from the hips to the neck each of our back's bones is.
static const float BACK[5] = {0.10f, 0.26f, 0.42f, 0.60f, 0.78f};
/// The back's bones, from below: each of ours that stands where one of them does, in their order. Of more than five some have no name of ours.
static void back(Look *l, const Ats *run, float from, float to) {
    const size_t n = run->n;
    float cost[6][64]; uint8_t came[6][64];                 // the best with `a` of ours and `b` of theirs looked at
    size_t many = n < 63 ? n : 63;
    const float span = mostf(to - from, 1e-4f);
    for (size_t a = 0; a <= 5; a++) for (size_t b = 0; b <= many; b++) {
        if (!a && !b) { cost[a][b] = 0.f; came[a][b] = 0; continue; }
        float best = FLT_MAX; uint8_t by = 0;
        // Each that finds none costs as much as one that is a whole back off: as many as can be have one.
        if (a && SPOT(cost[a - 1], b) + 1.f < best) { best = SPOT(cost[a - 1], b) + 1.f; by = 1; }
        if (b && SPOT(cost[a], b - 1) + 1.f < best) { best = SPOT(cost[a], b - 1) + 1.f; by = 2; }
        if (a && b) { const float d = fabsf((Z_(l, AT(*run, b - 1)) - from) / span - SPOT(BACK, a - 1)), x = SPOT(cost[a - 1], b - 1) + leastf(d, 1.f); if (x < best) { best = x; by = 3; } }
        SPOT(cost[a], b) = best; SPOT(came[a], b) = by;
    }
    for (size_t a = 5, b = many; a || b;) {
        const uint8_t by = SPOT(came[a], b);
        if (by == 3) { call(l, AT(*run, b - 1), rig_words(l->m, "spine_%02zu", a)); a--; b--; }
        else if (by == 1) a--; else b--;
    }
}
static void middle(Look *l, const Limb arm[2], size_t hips, size_t head, size_t chest) {
    Ats up = {0}, spine = {0}, neck = {0}; bool own = true;
    for (size_t j = above(l, head); j != NO_BONE && j != hips; j = above(l, j)) if (!AT(l->off, j) && Z_(l, j) > Z_(l, hips) - 0.05f * l->tall) PUSH(l->m, up, j);
    const float shoulder = (Z_(l, arm[0].c[0]) + Z_(l, arm[1].c[0])) * 0.5f;
    bool passed = chest == NO_BONE || !rig_under(l->f, head, chest);
    for (size_t i = 0; i < up.n; i++) {                     // from the head down
        const size_t j = up.p[i];
        const bool of_back = passed ? Z_(l, j) < shoulder || (chest != NO_BONE && rig_under(l->f, chest, j)) : rig_under(l->f, chest, j);
        if (of_back) PUSH(l->m, spine, j); else PUSH(l->m, neck, j);
    }
    for (size_t i = 0; i < spine.n / 2; i++) { const size_t x = spine.p[i]; spine.p[i] = spine.p[spine.n - 1 - i]; spine.p[spine.n - 1 - i] = x; }
    // Called as ours are already, as Unreal's: so they stay, wherever they stand.
    for (size_t i = 0; i < spine.n; i++) own &= !strcmp(l->f->joints.p[spine.p[i]].name, rig_words(l->m, "spine_%02zu", i + 1));
    if (own) for (size_t i = 0; i < spine.n && i < 5; i++) call(l, spine.p[i], rig_words(l->m, "spine_%02zu", i + 1));
    else back(l, &spine, Z_(l, hips), Z_(l, neck.n ? neck.p[neck.n - 1] : head));
    if (neck.n) call(l, neck.p[neck.n - 1], "neck_01");
    if (neck.n > 1) call(l, neck.p[0], "neck_02");
}

// ---- what hangs on a limb
/// Those between two of a limb, and what turns with it beside: they share out its roll.
static void rolls(Look *l, size_t a, size_t b, const char *what, char side) {
    size_t n = 0;
    for (size_t j = a + 1; j < l->n && n < 3; j++) {
        const char *name = l->f->joints.p[j].name;
        const bool on_way = under(l, b, j) && under(l, j, a), turns = above(l, j) == a && j != b && (lowered_has(name, "twist") || lowered_has(name, "roll"));
        if ((on_way || turns) && !AT(l->ours, j)) call(l, j, rig_words(l->m, "%s_twist_%02zu_%c", what, ++n, side));
    }
}
typedef struct { Ats joints; float reach, front; } Digit;
static Digit digit_from(const Look *l, size_t j, V3 way, V3 front, V3 hand) {
    Digit o = {0};
    PUSH(l->m, o.joints, j);
    for (size_t at = j; o.joints.n < 6;) {
        size_t next = NO_BONE; float far = -1.f;
        KIDS(l, at, k) if (apart(l, at, k) > far) { far = apart(l, at, k); next = k; }
        if (next == NO_BONE) break;
        PUSH(l->m, o.joints, next);
        at = next;
    }
    // The last of four that holds no skin is a finger's end, no joint of it.
    while (o.joints.n > 3 && l->held.n && !(AT(l->held, AT(o.joints, o.joints.n - 1)) > 0.f)) o.joints.n--;
    const V3 end = sub(AT(l->g, AT(o.joints, o.joints.n < 3 ? o.joints.n - 1 : 2)).t, hand);
    o.reach = dot(end, way);
    o.front = dot(sub(AT(l->g, j).t, hand), front);
    // More than three: the first lies in the palm.
    if (o.joints.n > 3) for (size_t i = 0; i + 1 < o.joints.n; i++) o.joints.p[i] = o.joints.p[i + 1];
    if (o.joints.n > 3) o.joints.n = 3;
    return o;
}
static void fingers(Look *l, const Limb *arm, char side) {
    static const char *const DIGIT[5] = {"thumb", "index", "middle", "ring", "pinky"};
    const size_t hand = arm->c[2]; bool any = false; LIST(Digit, Digits_); Digits_ all = {0};
    for (int d = 0; d < 5; d++) for (int k = 1; k <= 3; k++) {
        const char *is = rig_words(l->m, "%s_%02d_%c", DIGIT[d], k, side); size_t j = NO_BONE;
        for (size_t i = hand + 1; i < l->n && j == NO_BONE; i++) if (!l->off.p[i] && !strcmp(l->plain.p[i], is) && under(l, i, hand)) j = i;
        if (j != NO_BONE) { call(l, j, is); any = true; }
    }
    if (any) return;
    const V3 at = AT(l->g, hand).t, way = unit(sub(at, AT(l->g, arm->c[1]).t)), front = unit(sub(l->ahead, mul(way, dot(l->ahead, way))));
    KIDS(l, hand, k) PUSH(l->m, all, digit_from(l, k, way, front, at));
    if (!all.n || all.n > 8) return;
    size_t thumb = NO_BONE;
    // A thumb reaches less far than any finger and is before them.
    if (all.n >= 3) for (size_t i = 0; i < all.n; i++) if (all.p[i].joints.n > 1 && (thumb == NO_BONE || all.p[i].reach < all.p[thumb].reach)) thumb = i;
    if (thumb != NO_BONE) for (size_t k = 0; k < all.p[thumb].joints.n; k++) call(l, all.p[thumb].joints.p[k], rig_words(l->m, "thumb_%02zu_%c", k + 1, side));
    for (size_t i = 1; i < all.n; i++) for (size_t k = i; k && all.p[k].front > all.p[k - 1].front; k--) {
        const Digit x = all.p[k]; all.p[k] = all.p[k - 1]; all.p[k - 1] = x;
        if (thumb == k) thumb = k - 1; else if (thumb == k - 1) thumb = k;
    }
    for (size_t i = 0, d = 1; i < all.n && d < 5; i++) if (i != thumb) { for (size_t k = 0; k < all.p[i].joints.n; k++) call(l, all.p[i].joints.p[k], rig_words(l->m, "%s_%02zu_%c", SPOT(DIGIT, d), k + 1, side)); d++; }
}
static void limbs(Look *l, Limb arm[2], Limb leg[2], size_t chest) {
    static const char *const ARM[3] = {"upperarm", "lowerarm", "hand"}, *const LEG[3] = {"thigh", "calf", "foot"};
    for (int s = 0; s < 2; s++) {
        const char side = s ? 'r' : 'l';
        for (int k = 0; k < 3; k++) { call(l, arm[s].c[k], rig_words(l->m, "%s_%c", ARM[k], side)); call(l, leg[s].c[k], rig_words(l->m, "%s_%c", LEG[k], side)); }
        size_t collar = NO_BONE;
        // The first of what goes from the chest to one arm alone.
        for (size_t j = above(l, arm[s].c[0]); j != NO_BONE && j != chest && !AT(l->ours, j); j = above(l, j)) if (!AT(l->off, j)) collar = j;
        if (collar != NO_BONE) call(l, collar, rig_words(l->m, "clavicle_%c", side));
        size_t toe = named(l, rig_words(l->m, "ball_%c", side)); const size_t foot = leg[s].c[2];
        if (toe == NO_BONE || !under(l, toe, foot)) {
            float far = 0.02f * l->tall;
            toe = NO_BONE;
            KIDS(l, foot, k) { const float d = dot(sub(AT(l->g, k).t, AT(l->g, foot).t), l->ahead); if (d > far) { far = d; toe = k; } }
        }
        call(l, toe, rig_words(l->m, "ball_%c", side));
        rolls(l, arm[s].c[0], arm[s].c[1], "upperarm", side);
        rolls(l, arm[s].c[1], arm[s].c[2], "lowerarm", side);
        rolls(l, leg[s].c[0], leg[s].c[1], "thigh", side);
        rolls(l, leg[s].c[1], leg[s].c[2], "calf", side);
        fingers(l, &arm[s], side);
    }
}

static bool begun(Look *l, const Figure *f) {
    Mem *m = l->m;
    l->f = f; l->n = f->joints.n;
    if (l->n < 12 || l->n > MOST) return false;
    l->g = rig_stands(m, f);
    for (size_t j = 0; j < l->n; j++) for (int k = 0; k < 3; k++) if (!(fabsf(l->g.p[j].t.c[k]) < 1e9f)) return false;
    l->plain = moved_plains(m, f);
    SIZED(m, l->ours, l->n); FILL(l->ours, NULL);
    SIZED(m, l->placed, l->n); FILL(l->placed, 0);
    SIZED(m, l->off, l->n);
    for (size_t j = l->n; j-- > 0;) {
        // What a part of the body hangs on is of it too, whatever it is called.
        l->off.p[j] = beside(f->joints.p[j].name);
        for (size_t k = j + 1; k < l->n && l->off.p[j]; k++) if (f->joints.p[k].parent == j && !l->off.p[k]) l->off.p[j] = 0;
    }
    float hi = -FLT_MAX;
    l->low = FLT_MAX;
    if (f->skin.n) {
        SIZED(m, l->held, l->n); FILL(l->held, 0.f);
        for (size_t v = 0; v < f->skin.n; v++) for (int k = 0; k < HANGS; k++) { const Share *s = &f->skin.p[v].c[k]; if (s->by > 0.f && s->bone < l->n) l->held.p[s->bone] += s->by; }
        for (size_t v = 0; v < f->mesh.at.n; v++) { const float z = f->mesh.at.p[v].c[2]; l->low = leastf(l->low, z); hi = mostf(hi, z); }
    }
    if (!(hi > l->low)) for (size_t j = 0; j < l->n; j++) if (!l->off.p[j]) { l->low = leastf(l->low, Z_(l, j)); hi = mostf(hi, Z_(l, j)); }
    l->tall = hi - l->low;
    return l->tall > 1e-6f && l->tall < 1e9f;
}
/// Whether it goes on four legs: its back lies level and its hands stand on the floor. A beast has a leg and an arm on either side, hips and a head too,
/// and was made half a man of, a wolf's shoulder blade its upper arm.
static bool on_fours(const Look *l, const Limb arm[2], const Limb leg[2], size_t hips, size_t chest) {
    const V3 back = sub(AT(l->g, chest).t, AT(l->g, hips).t);
    if (len(back) < 0.05f * l->tall || fabsf(back.c[2]) > 0.6f * len(back)) return false;
    for (int s = 0; s < 2; s++) if (Z_(l, arm[s].c[2]) - Z_(l, leg[s].c[2]) > 0.30f * l->tall) return false;
    return true;
}
RetargetKnown retarget_known(Mem *m, const Figure *f, Pair2s map) {
    Mem own; RetargetKnown o = {0}; Look l = {.m = &own}; Limb arm[2], leg[2]; bool said[2];
    mem_open(&own);
    if (!begun(&l, f)) { mem_close(&own); return o; }
    // What the recipe says of a bone is its name.
    for (size_t i = 0; i < map.n; i++) { const size_t j = rig_joint(f, map.p[i].theirs); if (j == NO_BONE) continue; for (size_t k = 0; k < l.n; k++) if (k != j && !strcmp(l.plain.p[k], map.p[i].ours)) l.plain.p[k] = "?"; l.plain.p[j] = map.p[i].ours; l.off.p[j] = 0; }
    sides(&l);
    size_t hips, head, chest;
    if (l.mid.n && pair_of(&l, false, leg, &said[0]) && pair_of(&l, true, arm, &said[1]) && (hips = hips_of(&l, leg)) != NO_BONE) {
        chest = meet(&l, arm[0].c[0], arm[1].c[0]);
        if (chest == NO_BONE) {
            // Arms that hang on nothing: the highest of the back that is under them.
            const float z = (Z_(&l, arm[0].c[0]) + Z_(&l, arm[1].c[0])) * 0.5f; float high = -FLT_MAX;
            for (size_t j = 0; j < l.n; j++) if (!l.off.p[j] && AT(l.mid, j) && under(&l, j, hips) && Z_(&l, j) < z && Z_(&l, j) > high) { high = Z_(&l, j); chest = j; }
        }
        look(&l, leg);
        // Nothing on its feet says it: then by the sides its bones are named for.
        if (!l.looks && (said[0] || said[1])) { if (!on_left(&l, (said[1] ? arm : leg)[0].c[2])) l.ahead = mul(l.ahead, -1.f); l.looks = true; }
        if (chest != NO_BONE && !map.n && on_fours(&l, arm, leg, hips, chest)) chest = NO_BONE;
        if (chest != NO_BONE && (head = head_of(&l, chest)) != NO_BONE) {
            // By where they are: a file may have them named the wrong way round.
            for (int k = 0; k < 2; k++) { Limb *p = k ? arm : leg; if (!on_left(&l, p[0].c[2])) { const Limb x = p[0]; p[0] = p[1]; p[1] = x; } }
            call(&l, hips, "pelvis");
            call(&l, head, "head");
            limbs(&l, arm, leg, chest);
            middle(&l, arm, hips, head, chest);
            size_t top = hips;
            while (above(&l, top) != NO_BONE) top = above(&l, top);
            if (top != hips) call(&l, top, "root");
            o.person = true;
        }
    }
    if (o.person) {
        o.ahead = (V2){{l.ahead.c[0], l.ahead.c[1]}};
        o.looks = l.looks; o.tall = l.tall; o.low = l.low;
        for (size_t j = 0; j < l.n; j++) { PUSH(m, o.ours, l.ours.p[j] ? rig_words(m, "%s", l.ours.p[j]) : NULL); PUSH(m, o.placed, l.placed.p[j]); o.by_place += l.placed.p[j]; }
        // And whatever else it says, the bones of a tail or a coat too.
        for (size_t i = 0; i < map.n; i++) { const size_t j = rig_joint(f, map.p[i].theirs); if (j == NO_BONE) continue; for (size_t k = 0; k < o.ours.n; k++) if (o.ours.p[k] && !strcmp(o.ours.p[k], map.p[i].ours)) o.ours.p[k] = NULL; AT(o.ours, j) = rig_words(m, "%s", map.p[i].ours); }
    }
    mem_close(&own);
    return o;
}
/// Centimetres, inches or a hundredth taken for metres; a giant and a gnome are what they are.
RetargetWay retarget_sized(float tall) {
    static const float UNIT[3] = {0.01f, 0.0254f, 100.f};
    RetargetWay o = {0.f, 1.f, tall};
    for (int i = 0; i < 3 && (tall > 25.f || tall < 0.1f) && o.scale == 1.f; i++) if (tall * UNIT[i] > 0.9f && tall * UNIT[i] < 2.6f) o.scale = UNIT[i];
    return o;
}
RetargetWay retarget_way(Mem *m, const Figure *f, Pair2s map) {
    RetargetWay o = {0.f, 1.f, 0.f}; const RetargetKnown k = retarget_known(m, f, map);
    if (!k.person) return o;
    o = retarget_sized(k.tall);
    if (k.looks) {
        const float d = to_degrees(atan2f(k.ahead.c[0] * -1.f, -k.ahead.c[1])), q = roundf(d / 90.f) * 90.f;       // from its way to -Y
        o.turn = fabsf(q) < 1.f ? 0.f : q;
    }
    return o;
}
