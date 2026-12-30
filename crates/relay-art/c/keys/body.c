#include <float.h>
#include "keys/keys.h"

// ---- the parts of a body, from its bones and what skin they hold
static const char *const TRUNK[] = {"body", "trunk", "torso", "pelvis", "hip", "hips", "spine", "chest", "back", "belly", "abdomen", "thorax", "hull", "waist", "root"};
static const char *const FACES[] = {"head", "neck", "skull", "face"};
#define MANY_OF(a) (sizeof(a) / sizeof *(a))
/// Whether a name begins with a word that ends there: `spine_03`, `Spine2`, no `backpack`.
static bool begins(const char *name, const char *word) {
    size_t i = 0;
    for (; word[i]; i++) if ((name[i] | 32) != word[i]) return false;
    const char c = (char)(name[i] | 32);
    return !(c >= 'a' && c <= 'z');
}
static bool begins_any(const char *name, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (begins(name, all[i])) return true; return false; }
/// A name without the number at its end and without its side: `leg_1_01_l` is `leg_1`, and its side 1.
static const char *stem_of(Mem *m, const char *name, int *side) {
    size_t n = strlen(name);
    char *o = NULL;
    size_t cap = 0;
    o = mem_grow(m, o, &cap, n + 1, 1);
    copy(o, name, n);
    o[n] = 0;
    *side = 0;
    const char *t = rig_twin(m, name);
    if (t) {
        *side = rig_is_left(name) ? 1 : -1;
        if (n > 2 && strchr("_.-", o[n - 2]) && strchr("lLrR", o[n - 1])) n -= 2;
        else for (size_t i = 0; i + 2 < n; i++) if (o[i] == '_' && strchr("lr", o[i + 1]) && o[i + 2] == '_') { memmove(o + i, o + i + 2, n - i - 2); n -= 2; break; }
        o[n] = 0;
    }
    size_t k = n;
    while (k && o[k - 1] >= '0' && o[k - 1] <= '9') k--;
    if (k < n && k) { if (strchr("_.-", o[k - 1])) k--; if (k) { n = k; o[n] = 0; } }
    return o;
}
/// What there is of each bone's skin, by the bone that has most of a point.
typedef struct { size_t n; float low; } Held;
LIST(Held, Helds);
typedef struct {
    Mem *m; KeysBody *b; const Figure *f;
    Helds own, all;             // of the bone; of it and all under it
    Ids kids, floor;            // how many kept bones hang on it; how many under it end on the floor
    float tol; bool skin;
} Finding;

static bool on_floor(const Finding *s, size_t j) { return s->skin ? AT(s->own, j).n && AT(s->own, j).low <= s->b->low + s->tol : AT(s->b->rest, j).t.c[2] <= s->b->low + s->tol; }
static void measure(Finding *s) {
    const Figure *f = s->f;
    const size_t n = f->joints.n;
    KeysBody *b = s->b;
    float lo = FLT_MAX, hi = -FLT_MAX;
    SIZED(s->m, s->own, n);
    SIZED(s->m, s->all, n);
    for (size_t j = 0; j < n; j++) s->own.p[j] = (Held){0, FLT_MAX};
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        const float z = f->mesh.at.p[v].c[2];
        Held *h = &AT(s->own, f->skin.p[v].c[0].bone);
        h->n++;
        h->low = leastf(h->low, z);
        lo = leastf(lo, z);
        hi = mostf(hi, z);
        s->skin = true;
    }
    if (!s->skin) for (size_t j = 0; j < n; j++) { lo = leastf(lo, AT(b->rest, j).t.c[2]); hi = mostf(hi, b->rest.p[j].t.c[2]); }
    copy(s->all.p, s->own.p, n * sizeof *s->own.p);
    for (size_t j = n; j-- > 0;) {
        const size_t up = f->joints.p[j].parent;
        if (up == NO_BONE) continue;
        AT(s->all, up).n += s->all.p[j].n;
        s->all.p[up].low = leastf(s->all.p[up].low, s->all.p[j].low);
    }
    if (lo > hi) lo = hi = 0.f;
    float wide = 0.f;
    for (size_t j = 0; j < n; j++) wide = mostf(wide, len(sub(b->rest.p[j].t, b->rest.p[0].t)));
    b->size = mostf(mostf(hi - lo, wide * 0.5f), 1e-3f);
    // What hangs in the air stands on nothing.
    b->low = lo < 0.1f * b->size ? lo : -FLT_MAX;
    s->tol = 0.03f * b->size;
}
static void which(Finding *s) {
    const Figure *f = s->f;
    const size_t n = f->joints.n;
    KeysBody *b = s->b;
    Mem *m = s->m;
    const Flags added = rig_added(m, f);
    SIZED(m, b->kept, n);
    SIZED(m, b->trunk, n);
    SIZED(m, s->kids, n);
    SIZED(m, s->floor, n);
    FILL(b->trunk, 0);
    FILL(s->kids, 0u);
    FILL(s->floor, 0u);
    for (size_t j = 0; j < n; j++) b->kept.p[j] = !AT(added, j) && !starts_with(f->joints.p[j].name, "ik_") && (!s->skin || s->all.p[j].n);
    for (size_t i = 0; i < f->driven.n; i++) AT(b->kept, f->driven.p[i].joint) = 0;
    // The last bone of each way down that touches the floor is an end on it.
    Flags below = {0};
    SIZED(m, below, n);
    FILL(below, 0);
    for (size_t j = n; j-- > 0;) {
        const size_t up = f->joints.p[j].parent;
        if (!b->kept.p[j]) continue;
        if (!below.p[j] && b->low > -FLT_MAX && on_floor(s, j)) { below.p[j] = 1; s->floor.p[j]++; }
        if (up == NO_BONE) continue;
        AT(b->kept, up) = 1;
        s->kids.p[up]++;
        s->floor.p[up] += s->floor.p[j];
        below.p[up] |= below.p[j];
    }
    for (size_t j = 0; j < n; j++) {
        const size_t up = f->joints.p[j].parent;
        const char *name = f->joints.p[j].name;
        if (!b->kept.p[j]) continue;
        if (up == NO_BONE) { b->trunk.p[j] = 1; continue; }
        if (!AT(b->trunk, up)) continue;
        bool is = (begins_any(name, TRUNK, MANY_OF(TRUNK)) && !rig_twin(m, name)) || (f->joints.p[up].parent == NO_BONE && s->kids.p[up] == 1);
        // One that carries several ends on the floor which stand apart, and is well above them.
        if (!is && s->floor.p[j] > 1 && b->rest.p[j].t.c[2] - b->low > 0.25f * b->size) {
            V3 lo = v3(FLT_MAX, FLT_MAX, 0.f), hi = v3(-FLT_MAX, -FLT_MAX, 0.f);
            for (size_t k = j; k < n; k++) if (b->kept.p[k] && s->floor.p[k] == 1 && on_floor(s, k) && rig_under(f, k, j)) { lo = lower(lo, b->rest.p[k].t); hi = upper(hi, b->rest.p[k].t); }
            is = hypotf(hi.c[0] - lo.c[0], hi.c[1] - lo.c[1]) > 0.5f * (b->rest.p[j].t.c[2] - b->low);
        }
        b->trunk.p[j] = is;
    }
    // What carries all of it: the first of the trunk below a root that holds nothing itself.
    b->body = 0;
    for (size_t j = 0; j < n; j++) if (b->trunk.p[j] && f->joints.p[j].parent == NO_BONE) { b->body = j; break; }
    if (n && s->kids.p[b->body] == 1 && !s->own.p[b->body].n) for (size_t j = 0; j < n; j++) if (b->kept.p[j] && f->joints.p[j].parent == b->body) { b->body = j; break; }
}
/// Which bone a row goes on with after one, or NO_BONE.
static size_t goes_on(const Finding *s, size_t j) {
    const Figure *f = s->f;
    const KeysBody *b = s->b;
    if (!s->kids.p[j]) return NO_BONE;
    size_t same = NO_BONE, down = NO_BONE, downs = 0, only = NO_BONE;
    int side;
    const char *own = stem_of(s->m, f->joints.p[j].name, &side);
    for (size_t k = j + 1; k < f->joints.n; k++) {
        if (f->joints.p[k].parent != j || !b->kept.p[k]) continue;
        only = k;
        if (same == NO_BONE && !strcmp(own, stem_of(s->m, f->joints.p[k].name, &side))) same = k;
        if (s->floor.p[k]) { down = k; downs++; }
    }
    if (s->kids.p[j] == 1) return only;
    return same != NO_BONE ? same : downs == 1 ? down : NO_BONE;
}
static const char *called(Mem *m, const KeysBody *b, const KeysRow *row) {
    const Figure *f = b->f;
    int side;
    const char *stem = stem_of(m, f->joints.p[row->bones.p[0]].name, &side), *own = stem;
    bool arm = false, leg = false, fore = false;
    for (size_t i = 0; i < row->bones.n; i++) {
        const char *w = f->joints.p[row->bones.p[i]].name;
        if (begins(w, "leg") || begins(w, "arm")) return side ? rig_words(m, "%s_%s", stem, side > 0 ? "l" : "r") : stem;
        arm |= member_has(w, "upperarm") || member_has(w, "forearm") || begins(w, "hand");
        leg |= member_has(w, "foot") || member_has(w, "thigh") || member_has(w, "calf") || member_has(w, "hoof") || member_has(w, "paw");
        fore |= member_has(w, "forefoot") || member_has(w, "foreleg") || member_has(w, "forepaw");
    }
    if (fore) own = "foreleg"; else if (leg) own = "leg"; else if (arm) own = "arm";
    return side ? rig_words(m, "%s_%s", own, side > 0 ? "l" : "r") : own;
}
/// Where a row ends: the farthest of the skin that its last bone and all under that hold, or what of it is on the floor.
static void ended(Finding *s, KeysRow *row, const Ids *of, uint32_t is) {
    const Figure *f = s->f;
    KeysBody *b = s->b;
    const size_t last = row->bones.p[row->bones.n - 1];
    row->root = AT(b->rest, row->bones.p[0]).t;
    V3 from = b->rest.p[last].t, along = row->bones.n > 1 ? sub(from, AT(b->rest, row->bones.p[row->bones.n - 2]).t) : v3(0.f, 0.f, 0.f);
    float far = -1.f, low = FLT_MAX;
    for (size_t v = 0; v < f->skin.n && v < f->mesh.at.n; v++) {
        if (AT(*of, f->skin.p[v].c[0].bone) != is) continue;
        const V3 p = f->mesh.at.p[v];
        // Of a row of one bone or more alike: farthest from where it begins and on past its last joint.
        far = mostf(far, len(sub(p, from)) + 0.25f * len(sub(p, row->root)));
        low = leastf(low, p.c[2]);
    }
    row->stands = b->low > -FLT_MAX && (far >= 0.f ? low : from.c[2]) <= b->low + s->tol && !row->trunk;
    V3 sum = v3(0.f, 0.f, 0.f);
    size_t n = 0;
    for (size_t v = 0; far >= 0.f && v < f->skin.n && v < f->mesh.at.n; v++) {
        if (AT(*of, f->skin.p[v].c[0].bone) != is) continue;
        const V3 p = f->mesh.at.p[v];
        if (row->stands ? p.c[2] > low + 0.35f * s->tol : len(sub(p, from)) + 0.25f * len(sub(p, row->root)) < 0.97f * far) continue;
        sum = add(sum, p);
        n++;
    }
    row->tip = n ? mul(sum, 1.f / (float)n) : add(from, mul(along, row->stands ? 0.f : 0.5f));
    if (row->stands) row->tip.c[2] = n ? low : from.c[2];
    row->end = trs_from(&(Trs){row->tip, STILL, v3(1.f, 1.f, 1.f)}, &b->rest.p[last]).t;
    row->line = sub(row->tip, row->root);
    row->line = len(row->line) < 1e-5f ? v3(0.f, -1.f, 0.f) : unit(row->line);
    row->way = row->front ? v3(0.f, -1.f, 0.f) : row->line;
    row->foot = row->bones.n;
    // What of it is so low already lies on the ground: from there on it is a foot. A long last bone that comes down on its point is none.
    const float high = mostf(row->root.c[2] - row->tip.c[2], 1e-4f);
    for (size_t i = row->stands ? row->bones.n : 0; i-- > 1;) { if (AT(b->rest, row->bones.p[i]).t.c[2] - row->tip.c[2] > 0.2f * high) break; row->foot = i; }
    // As its parent has it, so that it turns with that.
    const size_t up = b->f->joints.p[row->bones.p[0]].parent;
    V3 fold = v3(0.f, 0.f, 0.f);
    if (row->foot < row->bones.n && row->foot) { const V3 toe = sub(row->tip, AT(b->rest, row->bones.p[row->foot]).t); fold = v3(toe.c[0], toe.c[1], 0.f); }
    else if (starts_with(b->f->joints.p[row->bones.p[0]].name, "upperarm")) fold = v3(0.3f * (float)row->side, 1.f, -0.4f);
    if (len(fold) > 1e-5f) row->fold = quat_turn(up == NO_BONE ? STILL : quat_inv(AT(b->rest, up).r), unit(fold));
}
static void rows_of(Finding *s) {
    const Figure *f = s->f;
    KeysBody *b = s->b;
    Mem *m = s->m;
    const size_t n = f->joints.n;
    // The trunk: what carries it, and the longest way of its bones from there.
    KeysRow body = {.name = "body", .trunk = true, .front = true}, back = {.name = "back", .trunk = true, .front = true};
    PUSH(m, body.bones, b->body);
    Ids deep = {0};
    SIZED(m, deep, n);
    FILL(deep, 0u);
    for (size_t j = n; j-- > 0;) if (b->trunk.p[j] && f->joints.p[j].parent != NO_BONE) { uint32_t *up = &AT(deep, f->joints.p[j].parent); if (deep.p[j] + 1 > *up) *up = deep.p[j] + 1; }
    for (size_t at = b->body;;) {
        size_t next = NO_BONE;
        for (size_t k = at + 1; k < n; k++) if (b->trunk.p[k] && f->joints.p[k].parent == at && (next == NO_BONE || deep.p[k] > deep.p[next])) next = k;
        if (next == NO_BONE) break;
        PUSH(m, back.bones, next);
        at = next;
    }
    PUSH(m, b->rows, body);
    if (back.bones.n) PUSH(m, b->rows, back);
    Flags in = {0};
    SIZED(m, in, n);
    FILL(in, 0);
    for (size_t j = 0; j < n; j++) {
        if (!b->kept.p[j] || b->trunk.p[j] || in.p[j] || f->joints.p[j].parent == NO_BONE) continue;
        KeysRow row = {0};
        for (size_t k = j; k != NO_BONE; k = goes_on(s, k)) { PUSH(m, row.bones, k); in.p[k] = 1; }
        // A collar bone is no part of an arm: it only shrugs.
        while (row.bones.n > 3 && (member_has(f->joints.p[row.bones.p[0]].name, "clavicle") || member_has(f->joints.p[row.bones.p[0]].name, "scapula"))) { row.bones.n--; memmove(row.bones.p, row.bones.p + 1, row.bones.n * sizeof *row.bones.p); }
        (void)stem_of(m, f->joints.p[row.bones.p[0]].name, &row.side);
        for (size_t i = 0; i < row.bones.n; i++) row.front |= begins_any(f->joints.p[row.bones.p[i]].name, FACES, MANY_OF(FACES));
        row.name = called(m, b, &row);
        PUSH(m, b->rows, row);
    }
    // Each bone's skin counts to the row whose last bone it hangs under.
    Ids of = {0};
    SIZED(m, of, n);
    FILL(of, UINT32_MAX);
    for (size_t i = 0; i < b->rows.n; i++) { const KeysRow *r = &b->rows.p[i]; AT(of, r->bones.p[r->bones.n - 1]) = (uint32_t)i; }
    for (size_t j = 0; j < n; j++) if (of.p[j] == UINT32_MAX && f->joints.p[j].parent != NO_BONE && !in.p[j] && !b->trunk.p[j]) of.p[j] = AT(of, f->joints.p[j].parent);
    for (size_t i = 0; i < b->rows.n; i++) {
        KeysRow *r = &b->rows.p[i];
        if (r->trunk) { ended(s, r, &of, (uint32_t)i); r->foot = r->bones.n; continue; }
        // The toes of a foot are its skin as well.
        const size_t last = r->bones.p[r->bones.n - 1];
        Ids under = of;
        if (s->kids.p[last]) { under = (Ids){0}; SIZED(m, under, n); for (size_t j = 0; j < n; j++) under.p[j] = j >= last && rig_under(f, j, last) ? (uint32_t)i : UINT32_MAX; }
        ended(s, r, &under, (uint32_t)i);
    }
    // A leg is one that stands and hangs on none that does.
    for (size_t i = 0; i < b->rows.n; i++) {
        const KeysRow *r = &b->rows.p[i];
        bool is = r->stands && !r->trunk;
        for (size_t up = f->joints.p[r->bones.p[0]].parent; is && up != NO_BONE; up = f->joints.p[up].parent)
            for (size_t k = 0; is && k < b->rows.n; k++) if (k != i && b->rows.p[k].stands) for (size_t q = 0; is && q < b->rows.p[k].bones.n; q++) is = b->rows.p[k].bones.p[q] != up;
        if (is) PUSH(m, b->legs, i);
    }
}
KeysBody keys_body(Mem *m, const Figure *f) {
    KeysBody b = {.f = f, .rest = rig_stands(m, f), .size = 1.f};
    if (!f->joints.n) return b;
    Finding s = {.m = m, .b = &b, .f = f};
    measure(&s);
    which(&s);
    rows_of(&s);
    return b;
}

// ---- a word for a part
/// The row a bone is of, from where that begins to the bone: what a turn of the bone alone turns, and what is led where the bone is to be.
static KeysRow bone_row(Mem *m, const KeysBody *b, size_t j) {
    const Figure *f = b->f;
    KeysRow o = {.name = f->joints.p[j].name, .foot = 1};
    for (size_t i = 0; i < b->rows.n; i++) {
        const KeysRow *r = &b->rows.p[i];
        for (size_t k = 0; k < r->bones.n; k++) {
            if (r->bones.p[k] != j) continue;
            o = *r;
            o.name = f->joints.p[j].name;
            o.bones = (Ats){0};
            for (size_t q = 0; q < r->bones.n; q++) PUSH(m, o.bones, r->bones.p[q]);
            o.from = k;
            // The way it is turned is its own: to its next joint, or its skin's end.
            const V3 to = k + 1 < r->bones.n ? AT(b->rest, r->bones.p[k + 1]).t : r->tip, d = sub(to, AT(b->rest, j).t);
            if (len(d) > 1e-5f) o.line = unit(d);
            if (!o.front) o.way = o.line;
            // Its end is its joint, and what is of the foot stays that.
            o.end = v3(0.f, 0.f, 0.f);
            o.tip = b->rest.p[j].t;
            o.foot = r->foot < k + 1 ? r->foot : k + 1;
            o.bones.n = k + 1;
            return o;
        }
    }
    PUSH(m, o.bones, j);
    o.foot = 1;
    o.root = o.tip = AT(b->rest, j).t;
    o.way = o.line = v3(0.f, -1.f, 0.f);
    o.front = true;
    return o;
}
static bool sided(const char *w, size_t *n, int *side) {
    *side = 0;
    if (*n > 2 && w[*n - 2] == '_' && strchr("lr", w[*n - 1])) { *side = w[*n - 1] == 'l' ? 1 : -1; *n -= 2; }
    return *side != 0;
}
bool keys_find(Mem *m, const KeysBody *b, const char *word, KeysRows *out, const char **why) {
    *out = (KeysRows){0};
    const Figure *f = b->f;
    const bool body = !strcmp(word, "body") || !strcmp(word, "hips") || !strcmp(word, "trunk"), back = !strcmp(word, "back") || !strcmp(word, "spine") || !strcmp(word, "chest");
    // A row before a bone of the same name: "tail" is all of it.
    for (size_t i = 0; i < b->rows.n; i++) if (!strcmp(b->rows.p[i].name, word)) PUSH(m, *out, b->rows.p[i]);
    if (out->n) return true;
    const size_t j = rig_joint(f, word);
    if (j != NO_BONE) { PUSH(m, *out, bone_row(m, b, j)); return true; }
    if (body && b->rows.n) { PUSH(m, *out, b->rows.p[0]); return true; }
    // A trunk of one bone is its back as well.
    if (back && b->rows.n && (b->rows.n < 2 || !b->rows.p[1].trunk)) { PUSH(m, *out, b->rows.p[0]); return true; }
    if (back && b->rows.n > 1) {
        const Ats *up = &b->rows.p[1].bones;
        const KeysRow row = strcmp(word, "chest") ? b->rows.p[1] : bone_row(m, b, up->p[up->n - 1]);
        PUSH(m, *out, row);
        return true;
    }
    size_t n = strlen(word);
    int side;
    (void)sided(word, &n, &side);
    if (n == 4 && !memcmp(word, "legs", 4)) for (size_t i = 0; i < b->legs.n; i++) { const KeysRow *r = &b->rows.p[b->legs.p[i]]; if (!side || r->side == side) PUSH(m, *out, *r); }
    if (out->n) return true;
    if (n > 2 && word[n - 1] == 's') n--;
    for (size_t i = 0; i < b->rows.n; i++) {
        const KeysRow *r = &b->rows.p[i];
        size_t k = strlen(r->name);
        int own;
        (void)sided(r->name, &k, &own);
        if (r->trunk || (side && own != side) || k < n || memcmp(r->name, word, n) || (k > n && r->name[n] != '_')) continue;
        PUSH(m, *out, *r);
    }
    if (out->n) return true;
    const char *all = "";
    size_t said = 0;
    for (size_t i = 0; i < b->rows.n && said < 24; i++) {
        bool twice = false;
        for (size_t k = 0; k < i; k++) twice |= !strcmp(b->rows.p[k].name, b->rows.p[i].name);
        if (!twice) all = rig_words(m, "%s%s%s", all, said++ ? ", " : "", b->rows.p[i].name);
    }
    *why = rig_words(m, "no part named %s; it has %s%s, or any bone by its name", word, all, b->rows.n > 24 ? " .." : "");
    return false;
}
float keys_long(const KeysBody *b, size_t j) {
    for (size_t i = 0; i < b->rows.n; i++) for (size_t k = 0; k < b->rows.p[i].bones.n; k++) if (b->rows.p[i].bones.p[k] == j) return len(sub(k + 1 < b->rows.p[i].bones.n ? AT(b->rest, b->rows.p[i].bones.p[k + 1]).t : b->rows.p[i].tip, AT(b->rest, j).t));
    return 0.f;
}
bool keys_known(Mem *m, const Figure *f, const RWalk *w) {
    const Words names = moved_plains(m, f);
    if (moved_find(names, "pelvis") == NO_BONE) return false;
    return w->legs.n || (moved_find(names, "foot_l") != NO_BONE && moved_find(names, "foot_r") != NO_BONE);
}
Ats keys_loose(Mem *m, const KeysBody *b, const Flags *told) {
    Ats o = {0};
    for (size_t i = 0; i < b->rows.n; i++) {
        const KeysRow *r = &b->rows.p[i];
        bool is = !r->trunk && !r->stands && !r->front;
        static const char *const NOT[] = {"thumb", "index", "middle", "ring", "pinky", "finger", "eye", "jaw", "clavicle", "scapula", "tongue", "tooth", "teeth", "lid", "toe", "ball"};
        for (size_t k = 0; is && k < r->bones.n; k++) is = !(told && AT(*told, r->bones.p[k])) && !member_has_any(b->f->joints.p[r->bones.p[k]].name, NOT, MANY_OF(NOT));
        if (is) PUSH(m, o, r->bones.p[0]);
    }
    return o;
}
void keys_springy(const KeysBody *b, size_t top, float *stiff, float *damp) {
    float l = 0.05f * b->size;
    for (size_t i = 0; i < b->rows.n; i++) for (size_t k = 0; k < b->rows.p[i].bones.n; k++) if (b->rows.p[i].bones.p[k] == top) l = mostf(l, len(sub(b->rows.p[i].tip, AT(b->rest, top).t)));
    *stiff = withinf(60.f / l, 25.f, 1200.f);
    *damp = 0.7f * sqrtf(*stiff);
}
Ats keys_twins(Mem *m, const Figure *f) {
    const Pose rest = rig_stands(m, f);
    Ats o = {0};
    float wide = 0.f;
    for (size_t j = 0; j < rest.n; j++) wide = mostf(wide, len(sub(rest.p[j].t, rest.p[0].t)));
    for (size_t j = 0; j < rest.n; j++) {
        size_t is = j, up = f->joints.p[j].parent;
        float best = 0.02f * wide;
        const V3 at = v3(-rest.p[j].t.c[0], rest.p[j].t.c[1], rest.p[j].t.c[2]);
        if (up != NO_BONE && fabsf(at.c[0]) > 0.01f * wide) for (size_t k = 0; k < rest.n; k++) {
            const size_t over = f->joints.p[k].parent;
            // Those before a bone have theirs already: what it hangs on must be the other of what that hangs on.
            if (k == j || over == NO_BONE || AT(o, up) != over) continue;
            const float d = len(sub(rest.p[k].t, at));
            if (d < best) { best = d; is = k; }
        }
        PUSH(m, o, is);
    }
    return o;
}
