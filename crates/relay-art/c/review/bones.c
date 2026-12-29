// See bones.h.
#include "shown/rig.h"
#include "review/bones.h"
#include "ask/look.h"
#include "fig/fig.h"
#include "render/opts.h"
#include "other/blake3/blake3.h"
#include <float.h>
#include <stdlib.h>
#include <strings.h>

const Figure *shown_filed(Mem *m, const Figure *f, const Figure **bare, const FigMaps *maps, const char *name, unsigned threads, const char **why);      // shown/in.h

static bool one_of(const char *w, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (!strcmp(w, all[i])) return true; return false; }
#define ONE_OF(w, ...) one_of(w, (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static bool begins(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
static const Ids *numbers(const Mesh *s, const char *name) { const Layer *l = mesh_layer(s, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }
static const char *text_of(Mem *m, Text t) { return ask_say(m, "%.*s", (int)t.n, t.p); }

// ---- the parts
/// Whether a shape keeps the UVs of its flat pattern, as cloth does (`uv_of` of src/cloth/mod.rs, which knows of nothing else that does).
static bool is_cloth(const RShape *s) {
    while (s->is == SHAPE_SOLID) {
        const RSolid *o = s->solid;
        if (o->is == SOLID_CLOTH) return true;
        if (o->is == SOLID_MOVED) s = &o->moved.of; else if (o->is == SOLID_SMOOTH) s = &o->smooth.of; else if (o->is == SOLID_FEWER) s = &o->fewer.of; else break;
    }
    return false;
}
/// The place of a body a bone is of; NULL for one that is of none.
static const char *place_of(Mem *m, const char *bone) {
    static const char *const SIDED[][3] = {{"clavicle", "shoulder_l", "shoulder_r"}, {"upperarm", "upperarm_l", "upperarm_r"}, {"lowerarm", "forearm_l", "forearm_r"}, {"hand", "hand_l", "hand_r"}, {"thigh", "thigh_l", "thigh_r"}, {"calf", "shin_l", "shin_r"},
        {"foot", "foot_l", "foot_r"}, {"ball", "foot_l", "foot_r"}};
    const char *n = moved_plain(m, bone);
    size_t k = strlen(n);
    const bool left = k > 1 && !strcmp(n + k - 2, "_l");
    while (k > 1 && !memcmp(n + k - 2, "_l", 2)) k -= 2;
    while (k > 1 && !memcmp(n + k - 2, "_r", 2)) k -= 2;
    n = ask_say(m, "%.*s", (int)k, n);
    if (!strcmp(n, "head")) return "head";
    if (begins(n, "neck")) return "neck";
    if (ONE_OF(n, "spine_03", "spine_04", "spine_05")) return "chest";
    if (ONE_OF(n, "spine_01", "spine_02")) return "waist";
    if (!strcmp(n, "pelvis")) return "hips";
    for (size_t i = 0; i < sizeof SIDED / sizeof *SIDED; i++) if (!strcmp(n, SIDED[i][0])) return SIDED[i][left ? 1 : 2];
    if (begins(n, "thumb") || begins(n, "index") || begins(n, "middle") || begins(n, "ring") || begins(n, "pinky")) return left ? "hand_l" : "hand_r";
    return NULL;
}
static uint8_t slot(Mem *m, BodyNames *names, const char *n) {
    size_t i = 0;
    while (i < names->n && strcmp(names->p[i], n)) i++;
    if (i == names->n) PUSH(m, *names, n);
    return (uint8_t)i;
}
static void places(Mem *m, BodyOf *b, const Figure *f) {
    Words of_ = {0};
    Flags of = {0};
    size_t known = 0;
    for (size_t j = 0; j < f->joints.n; j++) { PUSH(m, of_, place_of(m, f->joints.p[j].name)); known += of_.p[j] != NULL; }
    for (size_t j = 0; j < f->joints.n; j++) {
        const char *n = NULL;
        // No body of a kind known: its own bones say, the first 200 of them.
        if (known < 6) n = j < 200 ? f->joints.p[j].name : "rest";
        else for (size_t k = j; k != NO_BONE && !n; k = AT(f->joints, k).parent) n = AT(of_, k);
        PUSH(m, of, slot(m, &b->regions, n ? n : "root"));
    }
    SIZED(m, b->region, faces_of(b->mesh));
    for (size_t t = 0; t < b->region.n; t++) {
        // The bone two of its corners hang on, or the first's.
        uint8_t at[3];
        for (size_t k = 0; k < 3; k++) at[k] = AT(of, AT(f->skin, AT(b->mesh->corners, t * 3 + k)).c[0].bone);
        b->region.p[t] = at[1] == at[2] ? at[1] : at[0];
    }
}
BodyOf review_figure(Mem *m, const Figure *f, const RFigureRecipe *r, Text text) {
    const Mesh *mesh = &f->mesh;
    BodyOf b = {.name = f->name, .mesh = mesh, .figure = f};
    const size_t faces = faces_of(mesh);
    const Ids *mat = numbers(mesh, "mat"), *part = numbers(mesh, "part"), *named = numbers(mesh, "named");
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, b.mats, f->mats.p[i]);
#define SLOT(t) (mat ? AT(*mat, t) : 0)
    const bool match = r && f->parts.n >= r->parts.n + r->clothes.n + f->hairy.n && !r->base && part && part->n == faces;
    // A file's: what is of one material is one part.
    size_t n = match ? f->parts.n : f->mats.n > 0 ? f->mats.n : 1;
    SIZED(m, b.part, faces);
    for (size_t t = 0; t < faces; t++) { b.part.p[t] = match ? part->p[t] : SLOT(t); if (b.part.p[t] >= n) n = (size_t)b.part.p[t] + 1; }
    const size_t first = match ? f->parts.n - f->hairy.n - r->parts.n : 0, worn = f->dress;
    for (size_t i = 0; i < n; i++) {
        BodyPiece p = {.name = "", .mat = "", .kind = BODY_OWN, .bone = -1};
        if (!match) p.mat = i < f->mats.n ? f->mats.p[i] : "";
        else if (i >= first && i < first + r->parts.n) { const RPart *q = &r->parts.p[i - first].part; p.kind = is_cloth(&q->shape) ? BODY_CLOTH : BODY_SOLID; p.line = q->span.line; p.col = q->span.col; p.by = q->span.by; p.mat = text_of(m, q->mat); }
        else if (i >= worn && i < worn + r->clothes.n) { const RGarment *c = &r->clothes.p[i - worn]; p.kind = BODY_CLOTH; p.line = c->span.line; p.col = c->span.col; p.by = c->span.by; p.mat = text_of(m, c->mat); }
        else if (i >= worn + r->clothes.n && i - worn - r->clothes.n < r->panels.n) { const RPanelRecipe *q = &r->panels.p[i - worn - r->clothes.n]; p.kind = BODY_SOLID; p.line = q->span.line; p.col = q->span.col; p.by = q->span.by; p.mat = text_of(m, q->mat); }
        else if (i < f->parts.n) p.mat = f->parts.p[i];
        PUSH(m, b.parts, p);
    }
    for (size_t t = 0; t < faces; t++) PUSH(m, AT(b.parts, b.part.p[t]).tris, (uint32_t)t);
    for (size_t i = 0; i < n; i++) {
        BodyPiece *p = &b.parts.p[i];
        if (*p->mat || !p->tris.n) continue;
        const uint32_t t = p->tris.p[0];
        if (named && AT(*named, t) < f->named.n) p->mat = f->named.p[AT(*named, t)];
        else if (SLOT(t) < f->mats.n) p->mat = f->mats.p[SLOT(t)];
    }
#undef SLOT
    // What a body is made of is one part by its stuff: hair is hair, not a hundred locks.
    for (size_t i = 1; i < n; i++) {
        BodyPiece *p = &b.parts.p[i], *q = b.parts.p;
        if (p->kind != BODY_OWN || !*p->mat) continue;
        while (q < p && !(q->kind == BODY_OWN && !strcmp(q->mat, p->mat) && q->tris.n)) q++;
        if (q == p) continue;
        for (size_t k = 0; k < p->tris.n; k++) { b.part.p[p->tris.p[k]] = (uint32_t)(q - b.parts.p); PUSH(m, q->tris, p->tris.p[k]); }
        p->tris.n = 0;
    }
    for (size_t i = 0; i < n; i++) {
        BodyPiece *p = &b.parts.p[i];
        bool one = p->tris.n > 0;
        const uint16_t bone = one ? AT(f->skin, AT(mesh->corners, (size_t)p->tris.p[0] * 3)).c[0].bone : 0;
        for (size_t k = 0; k < p->tris.n * 3 && one; k++) { const Share *s = &AT(f->skin, AT(mesh->corners, (size_t)p->tris.p[k / 3] * 3 + k % 3)).c[0]; one = s->by > 0.999f && s->bone == bone; }
        if (one) p->bone = bone;
    }
    review_names(m, &b, text);
    places(m, &b, f);
    return b;
}
void review_figure_looks(Mem *m, BodyOf *b, const FigMaps *maps, void *shelf, unsigned threads) {
    const Figure *f = b->figure, *read = NULL, *bare = NULL;
    const char *why;
    Notes notes = {0};
    LookKit kit;
    Look look = {0};
    if (maps && maps->n) read = shown_filed(m, f, &bare, maps, b->name, threads, &why);
    if (!read) read = f;
    const FileLook *l = &read->look;
    look_kit(&kit, m, shelf, threads);
    Json mats = {.kind = JSON_LIST, .n = l->materials.n}, pics = {.kind = JSON_LIST, .n = l->textures.n};
    mats.list = l->materials.p;
    pics.list = l->textures.p;
    look.materials = &mats;
    look.textures = &pics;
    for (size_t i = 0; i < l->images.n; i++) PUSH(m, look.images, ((LookImage){l->images.p[i].bytes.p, l->images.p[i].bytes.n}));
    const LookMats all = look_of(&kit, &look, read->mats.p, read->mats.n, &notes);
    b->looks.n = b->more.n = 0;
    for (size_t i = 0; i < b->mats.n; i++) {
        size_t k = 0;
        while (k < all.n && strcmp(all.p[k].mat.name, b->mats.p[i])) k++;
        Material x = k < all.n ? all.p[k].mat : look_by_name(m, b->mats.p[i]).mat;
        material_ready(m, &x, threads);
        PUSH(m, b->looks, x);
        PUSH(m, b->more, k < all.n ? ((BodyMore){all.p[k].ao, all.p[k].ao_file.p, all.p[k].ao_file.n, all.p[k].both}) : (BodyMore){0});
    }
}

// ---- how it stands
size_t review_joints(const BodyOf *b) { return b->figure ? b->figure->joints.n : 0; }
const char *review_joint(const BodyOf *b, size_t i) { return AT(b->figure->joints, i).name; }
size_t review_clips(const BodyOf *b) { return b->figure ? b->figure->clips.n : 0; }
const char *review_clip(const BodyOf *b, size_t i) { return AT(b->figure->clips, i).name; }
/// The face shapes at a time of a clip.
static Floats amounts(Mem *m, const Clip *c, float time) {
    Floats o = {0};
    if (!c->morphs.n) return o;
    const float f = withinf(time * c->fps, 0.f, (float)(c->morphs.n - 1));
    const size_t i = place((double)floorf(f)), j = i + 1 < c->morphs.n ? i + 1 : c->morphs.n - 1;
    const Floats *a = &AT(c->morphs, i), *b = &AT(c->morphs, j);
    for (size_t k = 0; k < a->n && k < b->n; k++) PUSH(m, o, a->p[k] + (b->p[k] - a->p[k]) * (f - (float)i));
    return o;
}
static V3s bones_at(Mem *m, const Pose *g) { V3s o = {0}; for (size_t i = 0; i < g->n; i++) PUSH(m, o, g->p[i].t); return o; }
ReviewWhen review_when(Mem *m, const BodyOf *b, const Json *q) {
    const Json *clip = json_get(q, "clip"), *time = json_get(q, "time");
    ReviewWhen o = {0};
    double t;
    bool timed = false;
    for (size_t i = 0; q->kind == JSON_OBJECT && i < q->n; i++) timed |= q->pairs[i].len == 4 && !memcmp(q->pairs[i].key, "time", 4);
    if (json_f64(time, &t)) o.time = (float)t;
    if (clip->kind == JSON_TEXT) o.clip = ask_say(m, "%.*s", (int)clip->n, clip->text);
    else if (timed && review_clips(b)) o.clip = review_clip(b, 0);
    return o;
}
bool review_stand(Mem *m, Star *s, const BodyOf *b, ReviewWhen at, unsigned threads, ReviewStand *out, const char **why) {
    const Figure *f = b->figure;
    *out = (ReviewStand){.mesh = b->mesh};
    if (!at.clip) { if (f) { const Pose g = rig_stands(m, f); out->bones = bones_at(m, &g); } return true; }
    if (!f) { *why = ask_say(m, "%s has no bones, so no clip", b->name); return false; }
    const Clip *c = rig_clip(f, at.clip);
    if (!c) {
        BodyNames all = {0};
        const char *has = "";
        for (size_t i = 0; i < f->clips.n; i++) { PUSH(m, all, f->clips.p[i].name); has = ask_say(m, "%s%s%s", has, i ? ", " : "", f->clips.p[i].name); }
        const Text said = opts_quoted(s, (Text){at.clip, strlen(at.clip)});
        const char *near = star_nearest(s, (Text){at.clip, strlen(at.clip)}, all.p, all.n);
        if (near) { const Text n = opts_quoted(s, (Text){near, strlen(near)}); *why = ask_say(m, "%s has no clip %.*s; did you mean %.*s?", b->name, (int)said.n, said.p, (int)n.n, n.p); }
        else *why = !all.n ? ask_say(m, "%s has no clips; leave `clip` out", b->name) : ask_say(m, "%s has no clip %.*s; it has %s", b->name, (int)said.n, said.p, has);
        return false;
    }
    Pose p = {0};
    clip_at(m, c, at.time, &p);
    Mesh *mesh = NULL;
    size_t cap = 0;
    mesh = mem_grow(m, mesh, &cap, 1, sizeof *mesh);
    *mesh = rig_posed_mesh(m, f, p, amounts(m, c, at.time), threads);
    out->mesh = mesh;
    const Pose g = rig_where(m, f, p);
    out->bones = bones_at(m, &g);
    return true;
}
Floats review_times(Mem *m, const BodyOf *b, size_t clip, size_t most_) {
    const Clip *c = &AT(b->figure->clips, clip);
    Floats o = {0};
    if (!most_) most_ = 1;
    const size_t n = c->frames.n < 1 ? 1 : c->frames.n < most_ ? c->frames.n : most_;
    for (size_t i = 0; i < n; i++) PUSH(m, o, n == 1 ? 0.f : clip_length(c) * (float)i / (float)(n - 1));
    return o;
}
static V3s there(Mem *m, const Figure *f, const Clip *c, float time, unsigned threads) { Pose p = {0}; clip_at(m, c, time, &p); return rig_posed(m, f, p, amounts(m, c, time), threads); }
V3s review_there(Mem *m, const BodyOf *b, size_t clip, float time, unsigned threads) { return there(m, b->figure, &AT(b->figure->clips, clip), time, threads); }
const char *review_prints(Mem *m, const BodyOf *b, size_t clip, float *long_) {
    const Clip *c = &AT(b->figure->clips, clip);
    blake3_hasher h;
    uint8_t s[6];
    blake3_hasher_init(&h);
    *long_ = clip_length(c);
    for (int i = 0; i < 5; i++) {
        Pose p = {0};
        clip_at(m, c, *long_ * (float)i / 4.f, &p);
        const Pose g = rig_where(m, b->figure, p);
        for (size_t j = 0; j < g.n; j++) for (int k = 0; k < 3; k++) {
            const int64_t x = whole((double)roundf(g.p[j].t.c[k] * 2000.f));
            const int32_t y = x > INT32_MAX ? INT32_MAX : x < INT32_MIN ? INT32_MIN : (int32_t)x;
            blake3_hasher_update(&h, &y, sizeof y);
        }
    }
    blake3_hasher_finalize(&h, s, sizeof s);
    return ask_say(m, "%02x%02x%02x%02x%02x%02x", s[0], s[1], s[2], s[3], s[4], s[5]);
}
static bool same_pose(const Pose *a, const Pose *b) {
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const Trs *x = &a->p[i], *y = &b->p[i];
        for (int k = 0; k < 3; k++) if (!(x->t.c[k] == y->t.c[k]) || !(x->s.c[k] == y->s.c[k])) return false;
        for (int k = 0; k < 4; k++) if (!(x->r.c[k] == y->r.c[k])) return false;
    }
    return true;
}
bool review_still(const BodyOf *b, size_t clip) {
    const Poses *p = &AT(b->figure->clips, clip).frames;
    return !p->n || (same_pose(&p->p[0], &p->p[p->n / 2]) && same_pose(&p->p[0], &p->p[p->n / 3]));
}

// ---- its landmarks and measures
/// Where the first bone of that name in Unreal's words is; false: it has none.
static bool bone_at(const Words *plains, const ReviewStand *s, const char *name, V3 *out) { const size_t j = moved_find(*plains, name); if (j == NO_BONE) return false; *out = AT(s->bones, j); return true; }
static bool at_place(const BodyOf *b, uint32_t t, const char *place_) { return !strcmp(AT(b->regions, AT(b->region, t)), place_); }
static bool hairy(const BodyPiece *p) { return strcasestr(p->mat, "hair") || strcasestr(p->mat, "lash") || strcasestr(p->mat, "brow") || strcasestr(p->mat, "beard"); }
ReviewMarks review_marks(Mem *m, const BodyOf *b, const ReviewStand *s) {
    static const char *const JOINTS[][2] = {{"shoulder_l", "upperarm_l"}, {"shoulder_r", "upperarm_r"}, {"elbow_l", "lowerarm_l"}, {"elbow_r", "lowerarm_r"}, {"wrist_l", "hand_l"}, {"wrist_r", "hand_r"}, {"pelvis", "pelvis"}, {"hip_l", "thigh_l"}, {"hip_r", "thigh_r"},
        {"knee_l", "calf_l"}, {"knee_r", "calf_r"}, {"ankle_l", "foot_l"}, {"ankle_r", "foot_r"}};
    static const char *const SOLES[][2] = {{"sole_l", "foot_l"}, {"sole_r", "foot_r"}};
    ReviewMarks out = {0};
    V3 head, neck, p;
    if (!b->figure) return out;
    const Words plains = moved_plains(m, b->figure);
    // What is of the head, by its own way up.
    if (bone_at(&plains, s, "head", &head) && bone_at(&plains, s, "neck_01", &neck)) {
        V3 up = unit(sub(head, neck)), top = {{0.f, 0.f, 0.f}};
        if (!(len(up) > 0.5f)) up = v3(0.f, 0.f, 1.f);
        V3s rest = {0}, now = {0};
        for (size_t i = 0; i < b->parts.n; i++) {
            const BodyPiece *q = &b->parts.p[i];
            if (q->kind != BODY_OWN || hairy(q)) continue;
            for (size_t t = 0; t < q->tris.n; t++) {
                if (!at_place(b, q->tris.p[t], "head")) continue;
                const Tri3 x = review_tri(b->mesh, q->tris.p[t]), y = review_tri(s->mesh, q->tris.p[t]);
                for (int k = 0; k < 3; k++) { PUSH(m, rest, x.p[k]); PUSH(m, now, y.p[k]); }
            }
        }
        for (size_t i = 0; i < now.n; i++) if (!i || rank(dot(now.p[i], up)) >= rank(dot(top, up))) top = now.p[i];
        if (now.n) {
            PUSH(m, out, ((ReviewMark){"head_top", top}));
            // The chin: the lowest point of the front half of the face, near the middle.
            float ahead = FLT_MAX, high = -FLT_MAX, behind = -FLT_MAX, mid = -0.f;
            for (size_t i = 0; i < rest.n; i++) { ahead = leastf(ahead, rest.p[i].c[1]); high = mostf(high, rest.p[i].c[2]); behind = mostf(behind, rest.p[i].c[1]); mid += rest.p[i].c[0]; }
            const float deep = behind - ahead;
            mid /= (float)rest.n;
            size_t chin = SIZE_MAX;
            for (size_t i = 0; i < rest.n; i++) {
                const V3 q = rest.p[i];
                if (q.c[1] < ahead + deep * 0.3f && fabsf(q.c[0] - mid) < 0.02f + deep * 0.1f && q.c[2] < high - deep * 0.5f && (chin == SIZE_MAX || rank(q.c[2]) < rank(rest.p[chin].c[2]))) chin = i;
            }
            if (chin != SIZE_MAX) PUSH(m, out, ((ReviewMark){"chin", now.p[chin]}));
        }
        PUSH(m, out, ((ReviewMark){"neck", neck}));
    }
    for (size_t i = 0; i < sizeof JOINTS / sizeof *JOINTS; i++) if (bone_at(&plains, s, JOINTS[i][1], &p)) PUSH(m, out, ((ReviewMark){JOINTS[i][0], p}));
    for (size_t i = 0; i < 2; i++) {
        V3 low = {{0.f, 0.f, 0.f}}, mid = low;
        float n = 0.f;
        for (size_t t = 0; t < b->part.n; t++) {
            if (!at_place(b, (uint32_t)t, SOLES[i][1])) continue;
            const Tri3 x = review_tri(s->mesh, t);
            for (int k = 0; k < 3; k++) { if (n == 0.f || x.p[k].c[2] < low.c[2]) low = x.p[k]; mid = add(mid, x.p[k]); n += 1.f; }
        }
        if (n > 0.f) PUSH(m, out, ((ReviewMark){SOLES[i][0], v3(mid.c[0] / n, mid.c[1] / n, low.c[2])}));
    }
    return out;
}
static int by_place(const void *a, const void *b) {
    const V2 *x = a, *y = b;
    for (int k = 0; k < 2; k++) { const int32_t p = rank(x->c[k]), q = rank(y->c[k]); if (p != q) return p < q ? -1 : 1; }
    return 0;
}
static float turn(V2 o, V2 a, V2 b) { return (a.c[0] - o.c[0]) * (b.c[1] - o.c[1]) - (a.c[1] - o.c[1]) * (b.c[0] - o.c[0]); }
/// The convex outline of some points, once round against the clock; empty of fewer than three. Puts them in order.
static V2s outline(Mem *m, V2s pts) {
    V2s hull = {0};
    if (pts.n) qsort(pts.p, pts.n, sizeof *pts.p, by_place);
    size_t many = 0;
    for (size_t i = 0; i < pts.n; i++) if (!many || !(pts.p[i].c[0] == pts.p[many - 1].c[0] && pts.p[i].c[1] == pts.p[many - 1].c[1])) pts.p[many++] = pts.p[i];
    if (many < 3) return hull;
    for (int half = 0; half < 2; half++) {
        const size_t from = hull.n;
        for (size_t i = 0; i < many; i++) {
            const V2 p = pts.p[half ? many - 1 - i : i];
            while (hull.n >= from + 2 && turn(hull.p[hull.n - 2], hull.p[hull.n - 1], p) <= 0.f) hull.n--;
            PUSH(m, hull, p);
        }
        hull.n--;
    }
    return hull;
}
static float once_round(const V2s *hull) {
    float all = -0.f;
    for (size_t i = 0; i < hull->n; i++) { const V2 a = hull->p[i], b = hull->p[(i + 1) % hull->n]; all += hypotf(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
    return all;
}
/// The tape round some triangles where a plane cuts them: metres round their convex outline.
static float girth(Mem *m, const Tri3s *tris, V3 at, V3 way) {
    const V3 n = unit(way), u = unit(cross(n, fabsf(n.c[2]) < 0.9f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(n, u);
    V2s pts = {0};
    for (size_t t = 0; t < tris->n; t++) {
        const V3 *p = tris->p[t].p;
        float d[3];
        for (int k = 0; k < 3; k++) d[k] = dot(sub(p[k], at), n);
        for (int a = 0; a < 3; a++) {
            const int b = (a + 1) % 3;
            if ((d[a] > 0.f) == (d[b] > 0.f)) continue;
            const V3 q = sub(add(p[a], mul(sub(p[b], p[a]), d[a] / (d[a] - d[b]))), at);
            PUSH(m, pts, ((V2){{dot(q, u), dot(q, v)}}));
        }
    }
    const V2s hull = outline(m, pts);
    return hull.n ? once_round(&hull) : 0.f;
}

// ---- a line right round it, to lay a strap or a collar on
bool review_place(Mem *m, const BodyOf *b, const ReviewStand *s, const char *said, V3 *at, V3 *way, const char **why) {
    const Figure *f = b->figure;
    const char *colon = strrchr(said, ':'), *name = colon ? ask_say(m, "%.*s", (int)(colon - said), said) : said;
    char *end = NULL;
    const float share_ = colon ? strtof(colon + 1, &end) : 0.f;
    if (!f) { *why = ask_say(m, "%s has no bones: round is a place [x, y, z] of it, and way=[x, y, z] what it goes round", b->name); return false; }
    size_t j = rig_joint(f, name), next = NO_BONE;
    if (j == NO_BONE) j = moved_find(moved_plains(m, f), name);
    if (j == NO_BONE || (colon && (end == colon + 1 || *end || !isfinite(share_)))) { *why = ask_say(m, "round is a bone, \"neck_01\" or \"neck_01:.3\" for that share along it, or a place [x, y, z]; %s", j == NO_BONE ? ask_say(m, "%s has no bone %s", b->name, name) : "after the colon goes a number"); return false; }
    // Along the bone is to the one on it that goes on the straightest, or as it came; from the middle no ear and no eye.
    const size_t up = f->joints.p[j].parent;
    const V3 here = AT(s->bones, j), came = up == NO_BONE ? v3(0.f, 0.f, 1.f) : unit(sub(here, AT(s->bones, up)));
    float best = -FLT_MAX;
    for (size_t i = j + 1; i < f->joints.n; i++) {
        const V3 to = sub(AT(s->bones, i), here);
        if (f->joints.p[i].parent != j || !(len(to) > 1e-4f) || (fabsf(here.c[0]) < 1e-3f && fabsf(to.c[0]) > 0.1f * len(to)) || dot(unit(to), came) <= best) continue;
        best = dot(unit(to), came);
        next = i;
    }
    *way = next == NO_BONE ? came : sub(AT(s->bones, next), here);
    *at = next == NO_BONE ? here : add(here, mul(*way, share_));
    return true;
}
/// Where the plane goes through an edge, by the edge alone, so that both its faces have the same place; and which face.
typedef struct { V3 at; uint32_t face; } Cut;
LIST(Cut, Cuts);
static int by_cut(const void *a, const void *b) {
    const Cut *x = a, *y = b;
    for (int k = 0; k < 3; k++) { const int32_t p = rank(x->at.c[k]), q = rank(y->at.c[k]); if (p != q) return p < q ? -1 : 1; }
    return (x->face > y->face) - (x->face < y->face);
}
static uint32_t root_of(Ids up, uint32_t x) { while (AT(up, x) != x) { up.p[x] = AT(up, up.p[x]); x = up.p[x]; } return x; }
static bool inside(const V2s *hull) { for (size_t i = 0; i < hull->n; i++) if (!(turn(hull->p[i], hull->p[(i + 1) % hull->n], (V2){{0.f, 0.f}}) > 0.f)) return false; return hull->n > 2; }
bool review_round(Mem *m, const BodyOf *b, const ReviewStand *s, const Ids *parts, V3 at, V3 way, size_t n, float off, V3s *out, float *tape) {
    Mem own;
    mem_open(&own);
    // Up in the plane, or ahead where it lies level; and from there to its left.
    const V3 w = unit(way), rough = fabsf(w.c[2]) < 0.99f ? v3(0.f, 0.f, 1.f) : v3(0.f, -1.f, 0.f), v = unit(sub(rough, mul(w, dot(rough, w))));
    V3 u = cross(v, w);
    if (u.c[0] < 0.f || (u.c[0] == 0.f && u.c[1] > 0.f)) u = mul(u, -1.f);
    Cuts cuts = {0};
    Ids up = {0}, roots = {0};
    for (size_t i = 0; i < parts->n; i++) {
        const Ids *tris = &AT(b->parts, parts->p[i]).tris;
        for (size_t t = 0; t < tris->n; t++) {
            const Tri3 x = review_tri(s->mesh, tris->p[t]);
            if (!isfinite(len(x.p[0]) + len(x.p[1]) + len(x.p[2]))) continue;
            bool any = false;
            for (int k = 0; k < 3; k++) {
                V3 p = x.p[k], q = x.p[(k + 1) % 3];
                if ((dot(sub(p, at), w) > 0.f) == (dot(sub(q, at), w) > 0.f)) continue;
                for (int c = 0; c < 3; c++) if (p.c[c] != q.c[c]) { if (p.c[c] > q.c[c]) { const V3 z = p; p = q; q = z; } break; }
                const float d = dot(sub(p, at), w), e = dot(sub(q, at), w);
                PUSH(&own, cuts, ((Cut){add(p, mul(sub(q, p), d / (d - e))), (uint32_t)up.n}));
                any = true;
            }
            if (any) PUSH(&own, up, (uint32_t)up.n);
        }
    }
    if (cuts.n) qsort(cuts.p, cuts.n, sizeof *cuts.p, by_cut);
    for (size_t i = 1; i < cuts.n; i++) {
        const Cut *a = &cuts.p[i - 1], *c = &cuts.p[i];
        if (rank(a->at.c[0]) != rank(c->at.c[0]) || rank(a->at.c[1]) != rank(c->at.c[1]) || rank(a->at.c[2]) != rank(c->at.c[2])) continue;
        const uint32_t x = root_of(up, a->face), y = root_of(up, c->face);
        up.p[x < y ? y : x] = x < y ? x : y;
    }
    // Of the lines the plane cuts, those that go round the place: a leg beside it, or a sleeve, does not.
    LIST(V2s, Lines);
    Lines lines = {0};
    V2s round_ = {0};
    SIZED(&own, roots, up.n);
    if (up.n) memset(roots.p, 0, up.n * sizeof *roots.p);
    for (size_t i = 0; i < cuts.n; i++) {
        const uint32_t r = root_of(up, cuts.p[i].face);
        if (!roots.p[r]) { PUSH(&own, lines, (V2s){0}); roots.p[r] = (uint32_t)lines.n; }
        const V3 q = sub(cuts.p[i].at, at);
        PUSH(&own, AT(lines, roots.p[r] - 1), ((V2){{dot(q, u), dot(q, v)}}));
    }
    for (size_t i = 0; i < lines.n; i++) {
        const V2s hull = outline(&own, lines.p[i]);
        if (inside(&hull)) for (size_t k = 0; k < hull.n; k++) PUSH(&own, round_, hull.p[k]);
    }
    const V2s hull = outline(&own, round_);
    // From the top, with the clock.
    size_t first = 0;
    while (first < hull.n && !(hull.p[first].c[0] > 0.f && hull.p[(first + 1) % hull.n].c[0] <= 0.f)) first++;
    const bool is = inside(&hull) && first < hull.n;
    if (is) {
        *tape = once_round(&hull);
        const V2 a = AT(hull, first), c = hull.p[(first + 1) % hull.n];
        V2s line = {0}, even = {0};
        const V2 top = {{0.f, a.c[1] + (c.c[1] - a.c[1]) * (a.c[0] / (a.c[0] - c.c[0]))}};
        PUSH(&own, line, top);
        for (size_t i = 0; i < hull.n; i++) PUSH(&own, line, hull.p[(first + hull.n - i) % hull.n]);
        PUSH(&own, line, top);
        float gone = 0.f;
        for (size_t i = 1; i < line.n; i++) {
            const V2 p = line.p[i - 1], q = line.p[i];
            const float long_ = hypotf(q.c[0] - p.c[0], q.c[1] - p.c[1]);
            while (even.n < n && (float)even.n * *tape / (float)n <= gone + long_) {
                const float x = long_ > 0.f ? withinf(((float)even.n * *tape / (float)n - gone) / long_, 0.f, 1.f) : 0.f;
                PUSH(&own, even, ((V2){{p.c[0] + (q.c[0] - p.c[0]) * x, p.c[1] + (q.c[1] - p.c[1]) * x}}));
            }
            gone += long_;
        }
        while (even.n < n) PUSH(&own, even, top);
        for (size_t i = 0; i < n; i++) {
            const V2 p = even.p[(i + n - 1) % n], q = even.p[(i + 1) % n];
            const float x = p.c[1] - q.c[1], y = q.c[0] - p.c[0], l = hypotf(x, y), by = l > 0.f ? off / l : 0.f;
            PUSH(m, *out, add(at, add(mul(u, even.p[i].c[0] + x * by), mul(v, even.p[i].c[1] + y * by))));
        }
    }
    mem_close(&own);
    return is;
}
bool review_hair(const BodyPiece *p) { return hairy(p) || strcasestr(p->mat, "fur") || strcasestr(p->mat, "mane") || strcasestr(p->mat, "whisker"); }
static const V3 *mark(const ReviewMarks *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return &l->p[i].at; return NULL; }
static void put(Mem *m, Doc *d, const char *k, bool is, float x) { if (is && isfinite(x) && x > 0.f) stuff_doc_set(m, d, k, stuff_doc_real(m, measure_cm(x))); }
static void far(Mem *m, Doc *d, const char *k, const ReviewMarks *l, const char *a, const char *b) { const V3 *p = mark(l, a), *q = mark(l, b); put(m, d, k, p && q, p && q ? len(sub(*p, *q)) : 0.f); }
Doc *review_sizes(Mem *m, Star *star, const BodyOf *b, unsigned threads) {
    static const char *const UP[][2] = {{"chin_up", "chin"}, {"shoulder_up", "shoulder_l"}, {"hip_up", "hip_l"}, {"knee_up", "knee_l"}, {"ankle_up", "ankle_l"}};
    static const struct { const char *name, *from, *to; float at; const char *limb; } TAPES[] = {{"neck", "neck_01", "head", 0.5f, ""}, {"chest", "spine_03", "neck_01", 0.35f, ""}, {"waist", "spine_01", "spine_03", 0.35f, ""}, {"hips", "pelvis", "spine_01", -0.6f, ""},
        {"upper_arm", "upperarm_l", "lowerarm_l", 0.5f, "upperarm_l"}, {"forearm", "lowerarm_l", "hand_l", 0.3f, "forearm_l"}, {"wrist", "lowerarm_l", "hand_l", 0.93f, "forearm_l"}, {"thigh", "thigh_l", "calf_l", 0.3f, "thigh_l"}, {"calf", "calf_l", "foot_l", 0.3f, "shin_l"}, {"ankle", "calf_l", "foot_l", 0.88f, "shin_l"}};
    ReviewStand s;
    Ids skin = {0}, tris = {0};
    const char *why;
    if (!review_stand(m, star, b, (ReviewWhen){0}, threads, &s, &why)) return NULL;
    const ReviewMarks l = review_marks(m, b, &s);
    if (review_find(m, star, b, "body", &skin, &why)) for (size_t i = 0; i < skin.n; i++) { const Ids *t = &AT(b->parts, skin.p[i]).tris; for (size_t k = 0; k < t->n; k++) PUSH(m, tris, t->p[k]); }
    if (!tris.n) for (size_t t = 0; t < b->part.n; t++) PUSH(m, tris, (uint32_t)t);
    const Box3 box = measure_box(s.mesh, &tris);
    const float tall = box.hi.c[2] - box.lo.c[2];
    Doc *out = stuff_doc_object(m), *v = stuff_doc_object(m), *round_ = stuff_doc_object(m);
    stuff_doc_set(m, out, "sizes_cm", v);
    stuff_doc_set(m, out, "round_cm", round_);
    put(m, v, "height", true, tall);
    const V3 *top = mark(&l, "head_top"), *chin = mark(&l, "chin");
    const float head = top && chin ? top->c[2] - chin->c[2] : 0.f;
    put(m, v, "head", top && chin, head);
    for (size_t i = 0; i < 5; i++) { const V3 *p = mark(&l, UP[i][1]); put(m, v, UP[i][0], p, p ? p->c[2] - box.lo.c[2] : 0.f); }
    far(m, v, "shoulders_apart", &l, "shoulder_l", "shoulder_r");
    far(m, v, "hips_apart", &l, "hip_l", "hip_r");
    far(m, v, "upper_arm", &l, "shoulder_l", "elbow_l");
    far(m, v, "forearm", &l, "elbow_l", "wrist_l");
    far(m, v, "thigh", &l, "hip_l", "knee_l");
    far(m, v, "shin", &l, "knee_l", "ankle_l");
    // Tape measures, across each bone at its middle. Skin under a garment is not there to be measured: the tape goes over the clothes.
    bool over = false;
    for (size_t i = 0; i < b->parts.n; i++) if (b->parts.p[i].kind == BODY_CLOTH) for (size_t k = 0; k < b->parts.p[i].tris.n; k++) { over = true; PUSH(m, tris, b->parts.p[i].tris.p[k]); }
    const Words plains = moved_plains(m, b->figure);
    for (size_t i = 0; i < sizeof TAPES / sizeof *TAPES; i++) {
        V3 a, c;
        Tri3s mine = {0};
        const char *limb = TAPES[i].limb;
        if (!bone_at(&plains, &s, TAPES[i].from, &a) || !bone_at(&plains, &s, TAPES[i].to, &c)) continue;
        const V3 way = sub(c, a);
        for (size_t k = 0; k < tris.n; k++) {
            const char *r = AT(b->regions, AT(b->region, tris.p[k]));
            const size_t n = strlen(r);
            if (!*limb ? !(begins(r, "upperarm") || begins(r, "forearm") || begins(r, "hand") || begins(r, "shoulder")) : !strcmp(r, limb) || (begins(limb, "upper") && begins(r, "shoulder") && n > 1 && !strcmp(r + n - 2, "_l"))) PUSH(m, mine, review_tri(s.mesh, tris.p[k]));
        }
        const float x = girth(m, &mine, add(a, mul(way, TAPES[i].at)), way);
        if (x > 0.f) stuff_doc_set(m, round_, TAPES[i].name, stuff_doc_real(m, measure_cm(x)));
    }
    if (over) stuff_doc_set(m, out, "round_is", stuff_doc_text(m, "over the clothes"));
    if (head > 0.f) stuff_doc_set(m, out, "heads_tall", stuff_doc_real(m, measure_near(tall / head, 100.)));
    return out;
}

// ---- over a clip
static bool among(const Ids *l, uint32_t x) { for (size_t i = 0; i < l->n; i++) if (l->p[i] == x) return true; return false; }
typedef struct { bool is; MeasureGap gap; } At1;
LIST(At1, At1s);
typedef struct { const Figure *few; const Clip *clip; const Floats *times; const Ids *ta, *tb; size_t points; At1 *out; } Sweeps;
static void sweeps(void *of, size_t from, size_t to) {
    const Sweeps *s = of;
    for (size_t i = from; i < to; i++) {
        Mem own;
        mem_open(&own);
        const Mesh now = {.at = there(&own, s->few, s->clip, s->times->p[i], 1), .corners = s->few->mesh.corners};
        const MeasureSide a = measure_side(&own, &now, *s->ta, s->points, 1), d = measure_side(&own, &now, *s->tb, s->points, 1);
        MeasureGap x, y;
        s->out[i].is = measure_gap(&own, &a, &d, 1, &x);
        // Whichever is deeper in the other, or comes closer to it.
        if (s->out[i].is && measure_gap(&own, &d, &a, 1, &y) && y.least < x.least) { x = y; x.tris[0] = y.tris[1]; x.tris[1] = y.tris[0]; }
        if (s->out[i].is) s->out[i].gap = x;
        mem_close(&own);
    }
}
bool review_swept(Mem *m, const BodyOf *b, size_t clip, const Ids *pa, const Ids *pb, size_t most_, size_t points, unsigned threads, ReviewSwept *out) {
    const Figure *f = b->figure;
    *out = (ReviewSwept){0};
    if (!f) return false;
    // The figure with only those of its faces, for posing many times.
    Figure few = {.name = f->name, .joints = f->joints};
    Ids was = {0}, to = {0}, ta = {0}, tb = {0};
    SIZED(m, to, f->mesh.at.n);
    FILL(to, UINT32_MAX);
    for (size_t t = 0; t < b->part.n; t++) {
        const bool a = among(pa, b->part.p[t]);
        if (!a && !among(pb, b->part.p[t])) continue;
        if (a) PUSH(m, ta, (uint32_t)was.n); else PUSH(m, tb, (uint32_t)was.n);
        PUSH(m, was, (uint32_t)t);
        for (size_t k = 0; k < 3; k++) {
            const uint32_t v = AT(f->mesh.corners, t * 3 + k);
            if (AT(to, v) == UINT32_MAX) { to.p[v] = (uint32_t)few.mesh.at.n; PUSH(m, few.mesh.at, f->mesh.at.p[v]); PUSH(m, few.skin, AT(f->skin, v)); }
            PUSH(m, few.mesh.corners, to.p[v]);
        }
    }
    for (size_t i = 0; i < f->morphs.n; i++) {
        Morph x = {.name = f->morphs.p[i].name};
        const MoveList *l = &f->morphs.p[i].moves;
        for (size_t k = 0; k < l->n; k++) if (AT(to, l->p[k].v) != UINT32_MAX) PUSH(m, x.moves, ((Move){to.p[l->p[k].v], l->p[k].by}));
        PUSH(m, few.morphs, x);
    }
    const Floats times = review_times(m, b, clip, most_);
    At1s all = {0};
    SIZED(m, all, times.n);
    FILL(all, ((At1){0}));
    share(times.n, 1, threads, sweeps, &(Sweeps){&few, &f->clips.p[clip], &times, &ta, &tb, points, all.p});
    const At1 *best = NULL;
    for (size_t i = 0; i < all.n; i++) {
        const At1 *x = &all.p[i];
        if (!x->is) continue;
        PUSH(m, out->times, times.p[i]);
        PUSH(m, out->track, x->gap.least);
        if (!best || rank(x->gap.least) < rank(best->gap.least)) { best = x; out->time = times.p[i]; }
    }
    if (!best) return false;
    out->gap = best->gap;
    for (int k = 0; k < 2; k++) out->gap.tris[k] = AT(was, best->gap.tris[k]);
    return true;
}
