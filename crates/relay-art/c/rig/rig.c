// src/rig/mod.rs in C: the figure, its clips and its skin in a pose.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "rig/rig.h"
#include "rig/spots.h"

const char *rig_words(Mem *m, const char *how, ...) {
    va_list a, again;
    va_start(a, how);
    va_copy(again, a);
    int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    size_t cap = 0;
    char *to = mem_grow(m, NULL, &cap, n < 0 ? 1 : (size_t)n + 1, 1);
    if (n >= 0) vsnprintf(to, (size_t)n + 1, how, again);
    va_end(again);
    return to;
}

const char *rig_num(Mem *m, float x) {
    if (x != x) return "NaN";
    if (isinf(x)) return x < 0.f ? "-inf" : "inf";
    char t[REAL_ROOM];
    size_t n = real32_text(x, t);
    if (memchr(t, 'e', n)) return rig_words(m, fabsf(x) < 1.f ? "%.12f" : "%.0f", (double)x);     // none of what is said here is so large or small
    if (n > 2 && t[n - 1] == '0' && t[n - 2] == '.') n -= 2;
    // Halfway between two of so few digits Rust's own printing takes the farther from 0, and serde the even.
    const char *point = memchr(t, '.', n);
    if (point && n < REAL_ROOM) {
        int after = (int)(t + n - point) - 1;
        double off = fabs((double)x) * pow(10., after);
        t[n] = 0;
        if (off - floor(off) == 0.5) return rig_words(m, "%.*f", after, (double)x * (1. + 1e-12));
    }
    return rig_words(m, "%.*s", (int)n, t);
}
const char *rig_quoted(Mem *m, const char *s) {
    Bytes o = {0};
    bytes_put(m, &o, "\"", 1);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        const char *how = c == '"' ? "\\\"" : c == '\\' ? "\\\\" : c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c < 32 || c == 127 ? rig_words(m, "\\u{%x}", c) : NULL;
        if (how) bytes_put(m, &o, how, strlen(how)); else bytes_put(m, &o, s, 1);
    }
    bytes_put(m, &o, "\"", 2);
    return (const char *)o.p;
}

// ---- where the bones are
Pose rig_rest(Mem *m, const Figure *f) {
    Pose p = {0};
    SIZED(m, p, f->joints.n);
    for (size_t j = 0; j < p.n; j++) p.p[j] = f->joints.p[j].rest;
    return p;
}
void rig_globals(Mem *m, const Joints *j, Pose pose, Pose *out) {
    size_t n = j->n < pose.n ? j->n : pose.n;
    SIZED(m, *out, n);
    for (size_t i = 0; i < n; i++) {
        size_t up = j->p[i].parent;
        if (up != NO_BONE && up >= i) give_up("a bone before the one it hangs on");
        out->p[i] = up == NO_BONE ? pose.p[i] : trs_then(&out->p[up], &pose.p[i]);
    }
}
void rig_locals(Mem *m, const Joints *j, Pose g, Pose *out) {
    SIZED(m, *out, j->n);
    for (size_t i = 0; i < j->n; i++) out->p[i] = j->p[i].parent == NO_BONE ? AT(g, i) : trs_from(&AT(g, i), &AT(g, j->p[i].parent));
}
Pose rig_where(Mem *m, const Figure *f, Pose pose) { Pose g = {0}; rig_globals(m, &f->joints, pose, &g); return g; }
Pose rig_stands(Mem *m, const Figure *f) { return rig_where(m, f, rig_rest(m, f)); }

const char *rig_bones_said(Mem *m, const Figure *f) {
    enum { MOST = 24 };
    const char *has = "";
    size_t n = 0;
    for (size_t j = 0; j < f->joints.n && n <= MOST; j++) {
        const char *name = f->joints.p[j].name;
        if (strstr(name, "_tip") || strstr(name, "_half")) continue;
        has = n < MOST ? rig_words(m, "%s%s%s", has, n ? ", " : "", name) : rig_words(m, "%s ..", has);
        n++;
    }
    return n ? has : "none at all";
}
size_t rig_joint(const Figure *f, const char *name) {
    for (size_t j = 0; j < f->joints.n; j++) if (!strcmp(f->joints.p[j].name, name)) return j;
    for (size_t i = 0; i < f->also.n; i++) if (!strcmp(f->also.p[i].said, name)) for (size_t j = 0; j < f->joints.n; j++) if (!strcmp(f->joints.p[j].name, f->also.p[i].is)) return j;
    return NO_BONE;
}
Clip *rig_clip(const Figure *f, const char *name) {
    for (size_t j = 0; j < f->clips.n; j++) if (!strcmp(f->clips.p[j].name, name)) return &f->clips.p[j];
    return NULL;
}
bool rig_under(const Figure *f, size_t j, size_t top) {
    for (; j != NO_BONE; j = AT(f->joints, j).parent) if (j == top) return true;
    return false;
}

// ---- the skin
Hang rig_hang_on(Shares w, size_t many) {
    size_t n = 0;
    for (size_t i = 0; i < w.n; i++) if (w.p[i].by > 0.f && w.p[i].by <= 3.40282347e+38f) w.p[n++] = w.p[i];
    // Few as a rule: put in order one by one, what is alike by its bone, and what is alike in that too as it stood.
    for (size_t i = 1; i < n; i++) {
        Share x = w.p[i];
        size_t k = i;
        for (; k > 0 && (w.p[k - 1].by < x.by || (w.p[k - 1].by == x.by && w.p[k - 1].bone > x.bone)); k--) w.p[k] = w.p[k - 1];
        w.p[k] = x;
    }
    if (many > HANGS) many = HANGS;
    if (n > many) n = many;
    float sum = 0.f;
    for (size_t i = 0; i < n; i++) sum += w.p[i].by;
    Hang o = {0};
    if (!(sum > 0.f)) { o.c[0].by = 1.f; return o; }
    for (size_t i = 0; i < n; i++) o.c[i] = (Share){w.p[i].bone, w.p[i].by / sum};
    return o;
}

void rig_moves(Mem *m, const Figure *f, Pose pose, Xfs *out) {
    Mem own;
    mem_open(&own);
    Pose rest = rig_stands(&own, f), g = rig_where(&own, f, pose);
    SIZED(m, *out, g.n);
    for (size_t i = 0; i < g.n; i++) {
        Xf a = trs_xf(&g.p[i]), b = trs_xf(&rest.p[i]);
        b = trs_invert(&b);
        out->p[i] = xf_after(&a, &b);
    }
    mem_close(&own);
}
Xf rig_blend(Xfs by, const Hang *h) {
    if (h->c[0].by > 0.9999f) return AT(by, h->c[0].bone);
    Xf o = {0};
    for (int k = 0; k < HANGS && h->c[k].by > 0.f; k++) {
        const Xf *x = &AT(by, h->c[k].bone);
        double w = (double)h->c[k].by;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) o.m[r][c] += x->m[r][c] * w;
    }
    return o;
}
V3 rig_there(Mem *m, const Figure *f, Pose pose, size_t v) {
    Xfs by = {0};
    rig_moves(m, f, pose, &by);
    Xf x = rig_blend(by, &AT(f->skin, v));
    return xf_point(&x, AT(f->mesh.at, v));
}
typedef struct { const Figure *f; Xfs by; V3s at; } Posing;
static void posed_some(void *of, size_t from, size_t to) {
    Posing *p = of;
    for (size_t v = from; v < to; v++) { Xf x = rig_blend(p->by, &AT(p->f->skin, v)); p->at.p[v] = xf_point(&x, p->at.p[v]); }
}
V3s rig_posed(Mem *m, const Figure *f, Pose pose, Floats amounts, unsigned threads) {
    Posing p = {.f = f};
    SIZED(m, p.at, f->mesh.at.n);
    copy(p.at.p, f->mesh.at.p, p.at.n * sizeof *p.at.p);
    for (size_t i = 0; i < f->morphs.n && i < amounts.n; i++) {
        if (!(fabsf(amounts.p[i]) > 1e-6f)) continue;
        const MoveList *l = &f->morphs.p[i].moves;
        for (size_t k = 0; k < l->n; k++) { V3 *q = &AT(p.at, l->p[k].v); *q = add(*q, mul(l->p[k].by, amounts.p[i])); }
    }
    rig_moves(m, f, pose, &p.by);
    share(f->skin.n < p.at.n ? f->skin.n : p.at.n, 4096, threads, posed_some, &p);
    return p.at;
}
V3s rig_points(Mem *m, const Figure *f, Pose pose, Ids some) {
    Xfs by = {0};
    V3s o = {0};
    rig_moves(m, f, pose, &by);
    SIZED(m, o, some.n);
    for (size_t i = 0; i < some.n; i++) { Xf x = rig_blend(by, &AT(f->skin, some.p[i])); o.p[i] = xf_point(&x, AT(f->mesh.at, some.p[i])); }
    return o;
}

Leans rig_leans(Mem *m, const Figure *f, V3s moved, Flags is, Flags *leant) {
    const V3s at = f->mesh.at;
    const Ids c = f->mesh.corners;
    Leans out = {0};
    SIZED(m, out, at.n);
    SIZED(m, *leant, at.n);
    FILL(*leant, 0);
    bool any = false;
    for (size_t i = 0; i < is.n; i++) any |= is.p[i];
    if (!any) return out;
    // The points of two pieces sewn together lie in one place, and look one way.
    size_t n = c.n / 3;
    SpotTable spots = spots_new(m, at.n);
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = c.p + 3 * t;
        if (AT(is, v[0]) || AT(is, v[1]) || AT(is, v[2])) for (int k = 0; k < 3; k++) spots_of(m, &spots, AT(at, v[k]));
    }
    Leans sum = {0};
    SIZED(m, sum, spots.at.n);
    FILL(sum, (Lean){0});
    for (size_t t = 0; t < n; t++) {
        const uint32_t *v = c.p + 3 * t;
        uint32_t s[3];
        V3 was[3], now[3];
        for (int k = 0; k < 3; k++) { was[k] = AT(at, v[k]); s[k] = spots_of(NULL, &spots, was[k]); now[k] = AT(is, v[k]) ? add(was[k], AT(moved, v[k])) : was[k]; }
        if (s[0] == UINT32_MAX && s[1] == UINT32_MAX && s[2] == UINT32_MAX) continue;
        V3 a = cross(sub(was[1], was[0]), sub(was[2], was[0])), b = cross(sub(now[1], now[0]), sub(now[2], now[0]));
        for (int k = 0; k < 3; k++) if (s[k] != UINT32_MAX) { Lean *e = &AT(sum, s[k]); e->was = add(e->was, a); e->now = add(e->now, b); }
    }
    for (size_t i = 0; i < sum.n; i++) sum.p[i] = (Lean){unit(sum.p[i].was), unit(sum.p[i].now)};
    for (size_t i = 0; i < c.n; i++) {
        uint32_t s = spots_of(NULL, &spots, AT(at, c.p[i]));
        if (s == UINT32_MAX || !(dot(AT(sum, s).was, AT(sum, s).now) < 0.99999f)) continue;
        AT(*leant, c.p[i]) = 1;
        out.p[c.p[i]] = AT(sum, s);
    }
    return out;
}

typedef struct { const Figure *f; Xfs by; Leans leans; Flags leant; const V3s *from; V3s to; } Facing;
static void facing_some(void *of, size_t from, size_t to) {
    Facing *p = of;
    for (size_t i = from; i < to; i++) {
        uint32_t v = AT(p->f->mesh.corners, i);
        V3 n = AT(*p->from, i), o;
        if (AT(p->leant, v)) n = quat_leant(p->leans.p[v].was, p->leans.p[v].now, n);
        Xf x = rig_blend(p->by, &AT(p->f->skin, v));
        double w[3][3];
        xf_ways(&x, w);
        for (int r = 0; r < 3; r++) o.c[r] = (float)(w[r][0] * (double)n.c[0] + w[r][1] * (double)n.c[1] + w[r][2] * (double)n.c[2]);
        p->to.p[i] = unit(o);
    }
}
Mesh rig_posed_mesh(Mem *m, const Figure *f, Pose pose, Floats amounts, unsigned threads) {
    Mesh o = mesh_copy(m, &f->mesh);
    const Layer *l = mesh_layer(&f->mesh, "normal");
    if (l && l->data.kind == OF_V3) {
        Facing p = {.f = f, .from = &l->data.v3};
        rig_moves(m, f, pose, &p.by);
        V3s moved = {0};
        Flags is = {0};
        SIZED(m, moved, f->mesh.at.n);
        FILL(moved, v3(0.f, 0.f, 0.f));
        SIZED(m, is, f->mesh.at.n);
        FILL(is, 0);
        for (size_t i = 0; i < f->morphs.n && i < amounts.n; i++) {
            if (!(fabsf(amounts.p[i]) > 1e-6f)) continue;
            const MoveList *w = &f->morphs.p[i].moves;
            for (size_t k = 0; k < w->n; k++) { V3 *q = &AT(moved, w->p[k].v); *q = add(*q, mul(w->p[k].by, amounts.p[i])); AT(is, w->p[k].v) = 1; }
        }
        p.leans = rig_leans(m, f, moved, is, &p.leant);
        SIZED(m, p.to, l->data.v3.n);
        share(p.to.n, 4096, threads, facing_some, &p);
        Data d = {.kind = OF_V3, .v3 = p.to};
        mesh_set(m, &o, "normal", BY_CORNER, &d);
    }
    o.at = rig_posed(m, f, pose, amounts, threads);
    return o;
}

V3s rig_smooth_normals(Mem *m, const Mesh *mesh) {
    V3s n = {0};
    SIZED(m, n, mesh->at.n);
    FILL(n, v3(0.f, 0.f, 0.f));
    for (size_t f = 0; f < faces_of(mesh); f++) {
        V3 d = face_way(mesh, f);
        for (uint32_t c = AT(mesh->from, f); c < AT(mesh->from, f + 1); c++) { V3 *q = &AT(n, AT(mesh->corners, c)); *q = add(*q, d); }
    }
    for (size_t v = 0; v < n.n; v++) n.p[v] = unit(n.p[v]);
    return n;
}

// ---- what its pictures are told of it
static const Ids *u32s(const Mesh *m, const char *name) { const Layer *l = mesh_layer(m, name); return l && l->data.kind == OF_U32 ? &l->data.u32 : NULL; }

static bool starts(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }
void rig_close(Mem *m, const Figure *f, Mesh *mesh, const CoatAsk *coat) {
    static const char *const word[] = {"hand", "foot", "ball", "thumb", "index", "middle", "ring", "pinky"};
    Words names = moved_plains(m, f);
    Flags near = {0}, held = {0};
    bool any = false;
    SIZED(m, near, names.n);
    for (size_t j = 0; j < names.n; j++) {
        near.p[j] = 0;
        for (size_t k = 0; k < 8; k++) if (starts(names.p[j], word[k]) && names.p[j][strlen(word[k])] == '_') near.p[j] = 1;
        any |= near.p[j];
    }
    if (!any || f->skin.n != mesh->at.n) return;
    SIZED(m, held, f->skin.n);
    for (size_t v = 0; v < held.n; v++) {
        float sum = 0.f;
        for (int k = 0; k < HANGS; k++) sum += AT(near, f->skin.p[v].c[k].bone) ? f->skin.p[v].c[k].by : 0.f;
        held.p[v] = sum > 0.5f;
    }
    const Ids *part = u32s(mesh, "part");
    Data on = {.kind = OF_U32};
    SIZED(m, on.u32, faces_of(mesh));
    for (size_t t = 0; t < on.u32.n; t++) {
        uint32_t from = AT(mesh->from, t), to = AT(mesh->from, t + 1), is = 0;
        bool all = true, hidden = true, low = true;
        if (!(part && t < part->n && part->p[t])) {
            for (uint32_t c = from; c < to; c++) all &= AT(held, AT(mesh->corners, c)) != 0;
            if (all) is = 1;
            else if (coat) {
                for (uint32_t c = from; c < to; c++) { V3 p = AT(mesh->at, AT(mesh->corners, c)); hidden = hidden && coat->long_(coat->of, p) > 0.045f * coat->size; low &= p.c[2] < 0.52f * coat->size; }
                is = hidden ? 2 : low ? 3 : 0;
            }
        }
        on.u32.p[t] = is;
    }
    mesh_set(m, mesh, "close", BY_FACE, &on);
}

typedef struct { uint32_t part, leaf; float area; } LameArea;
LIST(LameArea, LameAreas);
typedef struct { const Mesh *m; const Ids *plate; Bvh tree; Flags faced; V3 ways[24]; Ids lame; LameAreas large; Floats on; } Seeing;
static void seen_some(void *of, size_t from, size_t to) {
    Seeing *s = of;
    const Mesh *m = s->m;
    for (size_t t = from; t < to; t++) {
        const uint32_t *v = &AT(m->corners, AT(m->from, t));
        size_t many = AT(m->from, t + 1) - AT(m->from, t);
        V3 n = unit(face_way(m, t)), c = v3(0.f, 0.f, 0.f);
        bool face = true;
        for (size_t k = 0; k < many; k++) { c = add(c, AT(m->at, v[k])); face = face && v[k] < s->faced.n && s->faced.p[v[k]]; }
        c = mul(c, 1.f / (float)many);
        V3 e = unit(sub(AT(m->at, v[0]), c)), b = cross(n, e), o = add(c, mul(n, 0.0004f));
        int free = 0;
        for (int k = 0; k < 24; k++) { const float *w = s->ways[k].c; free += !bvh_meets(&s->tree, o, add(add(mul(e, w[0]), mul(b, w[1])), mul(n, w[2])), 0.12f); }
        float open = (float)free / 24.f, low = AT(*s->plate, t) == 0 && face ? 0.6f : 0.3f, x = leastf(open / 0.4f, 1.f);
        float by = AT(*s->plate, t) ? withinf(powf(0.024f / mostf(AT(s->large, AT(s->lame, t)).area, 1e-5f), 0.25f), 1.2f, 2.f) : 1.f;
        s->on.p[t] = (low + (1.f - low) * x * x * (3.f - 2.f * x)) * by;
    }
}
void rig_seen(Mem *m, const Figure *f, Mesh *mesh, unsigned threads) {
    Seeing s = {.m = mesh, .plate = u32s(mesh, "plate")};
    bool any = false;
    for (size_t t = 0; s.plate && t < s.plate->n; t++) any |= s.plate->p[t] != 0;
    if (!any) return;
    Mesh tri = mesh_triangulate(m, mesh);
    s.tree = bvh_new(m, mesh_tri3s(m, mesh->at, tri.corners), threads);
    // A face in a helmet is there still when its visor goes up.
    size_t head = NO_BONE;
    Words names = moved_plains(m, f);
    for (size_t j = names.n; j-- > 0;) if (!strcmp(names.p[j], "head")) head = j;
    if (f->skin.n == mesh->at.n) {
        SIZED(m, s.faced, f->skin.n);
        for (size_t v = 0; v < s.faced.n; v++) { s.faced.p[v] = 0; for (int k = 0; k < HANGS; k++) s.faced.p[v] |= f->skin.p[v].c[k].bone == head && f->skin.p[v].c[k].by > 0.5f; }
    }
    for (int i = 0; i < 24; i++) { float r = sqrtf(((float)i + 0.5f) / 24.f), a = (float)i * 2.399963f; s.ways[i] = v3(r * cosf(a), r * sinf(a), sqrtf(1.f - r * r)); }
    // A finger's scale is looked at from as near as a breastplate, and has as much drawn on it.
    const Ids *part = u32s(mesh, "part"), *leaf = u32s(mesh, "leaf");
    size_t n = faces_of(mesh), last = 0;
    SIZED(m, s.lame, n);
    for (size_t t = 0; t < n; t++) {
        s.lame.p[t] = 0;
        if (!AT(*s.plate, t)) continue;
        uint32_t p = part && t < part->n ? part->p[t] : 0, l = leaf && t < leaf->n ? leaf->p[t] : 0;
        // Those of one lame lie together: the last one asked for is asked first.
        size_t i = last < s.large.n && s.large.p[last].part == p && s.large.p[last].leaf == l ? last : 0;
        while (i < s.large.n && (s.large.p[i].part != p || s.large.p[i].leaf != l)) i++;
        if (i == s.large.n) PUSH(m, s.large, (LameArea){p, l, 0.f});
        s.large.p[i].area += len(face_way(mesh, t));
        s.lame.p[t] = (uint32_t)i;
        last = i;
    }
    SIZED(m, s.on, n);
    share(n, 256, threads, seen_some, &s);
    Data d = {.kind = OF_F32, .f32 = s.on};
    mesh_set(m, mesh, "seen", BY_FACE, &d);
}

bool rig_number(const char *s, size_t n, float *out) {
    while (n && (*s == ' ' || (*s >= '\t' && *s <= '\r'))) s++, n--;
    while (n && (s[n - 1] == ' ' || (s[n - 1] >= '\t' && s[n - 1] <= '\r'))) n--;
    char few[64], *to = few;
    if (!n || n > 4000) return false;
    size_t i = *s == '+' || *s == '-', digits = 0;
    char low[9] = {0};
    if (n - i <= 8) for (size_t k = i; k < n; k++) low[k - i] = (char)(s[k] >= 'A' && s[k] <= 'Z' ? s[k] + 32 : s[k]);
    if (!strcmp(low, "inf") || !strcmp(low, "infinity")) { *out = *s == '-' ? -INFINITY : INFINITY; return true; }
    if (!strcmp(low, "nan")) { *out = *s == '-' ? -NAN : NAN; return true; }
    for (; i < n && s[i] >= '0' && s[i] <= '9'; i++) digits++;
    if (i < n && s[i] == '.') for (i++; i < n && s[i] >= '0' && s[i] <= '9'; i++) digits++;
    if (!digits) return false;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        i++;
        if (i < n && (s[i] == '+' || s[i] == '-')) i++;
        if (i == n) return false;
        for (; i < n && s[i] >= '0' && s[i] <= '9'; i++);
    }
    if (i != n) return false;
    Mem m;
    mem_open(&m);
    size_t cap = 0;
    if (n >= sizeof few) to = mem_grow(&m, NULL, &cap, n + 1, 1);
    memcpy(to, s, n);
    to[n] = 0;
    *out = strtof(to, NULL);
    mem_close(&m);
    return true;
}
bool rig_upright(const char *off, V3 *out) {
    for (int k = 0;; k++) {
        size_t n = strcspn(off, ",");
        float x;
        if (k == 3 || !rig_number(off, n, &x)) return false;
        out->c[k] = x;
        if (!off[n]) return k == 2;
        off += n + 1;
    }
}

// ---- a clip
static float when(const Clip *c, size_t i) { return (float)i / c->fps; }
bool clip_tossed(const Clip *c, size_t i) {
    float t = when(c, i);
    for (size_t k = 0; k < c->tossed.n; k++) if (c->tossed.p[k].c[0] <= t && t <= c->tossed.p[k].c[1]) return true;
    // Or it says so itself, by a cue that lasts: it falls over, or its wings still bear it.
    for (size_t k = 0; k < c->events.n; k++) { const Event *e = &c->events.p[k]; if (e->long_ > 0.f && (!strcmp(e->name, "falling") || !strcmp(e->name, "alighting")) && e->t <= t && t <= e->t + e->long_ + .5f / c->fps) return true; }
    return false;
}
Borne clip_borne(const Clip *c, size_t i) {
    float t = when(c, i);
    for (size_t k = 0; k < c->roam.borne.n; k++) { const BorneTime *b = &c->roam.borne.p[k]; if (b->from - 1e-3f <= t && t <= b->to + 0.6f / c->fps) return b->by; }
    return BORNE_NONE;
}
bool clip_leans(const Clip *c, size_t i) {
    float t = when(c, i);
    for (size_t k = 0; k < c->events.n; k++) {
        const Event *e = &c->events.p[k];
        if ((!strcmp(e->name, "push") || !strcmp(e->name, "pull")) && e->t - 0.3f <= t && t <= e->t + (e->long_ < 0.f ? 0.f : e->long_) + 0.3f) return true;
    }
    return false;
}
static size_t place32(float x) { return place((double)x); }
void clip_at(Mem *m, const Clip *c, float time, Pose *out) {
    if (!c->frames.n) give_up("a clip of no frames");
    float f = withinf(time * c->fps, 0.f, (float)(c->frames.n - 1));
    size_t i = place32(floorf(f)), j = i + 1 < c->frames.n ? i + 1 : c->frames.n - 1;
    Pose a = AT(c->frames, i), b = AT(c->frames, j);
    SIZED(m, *out, a.n < b.n ? a.n : b.n);
    for (size_t k = 0; k < out->n; k++) out->p[k] = trs_mix(&a.p[k], &b.p[k], f - (float)i);
}
bool clip_round(const Clip *c) {
    if (!c->frames.n) return false;
    if (c->looped) return true;
    if (c->frames.n < 3) return false;
    Pose a = c->frames.p[0], b = c->frames.p[c->frames.n - 1];
    for (size_t k = 0; k < a.n && k < b.n; k++) if (!(len(sub(a.p[k].t, b.p[k].t)) < 2e-3f && fabsf(quat_dot(a.p[k].r, b.p[k].r)) > 0.9998f)) return false;
    return true;
}
float clip_near(Mem *m, const Clip *c, float time, float off, Pose *out) {
    float t = time + off, long_ = clip_length(c);
    int32_t laps = 0;
    if (off != 0.f && long_ > 0.f && clip_round(c)) {
        double x = (double)(t > long_ ? ceilf(t / long_) : leastf(floorf(t / long_), 0.f));
        laps = x >= 2147483647. ? INT32_MAX : x <= -2147483648. ? INT32_MIN : x == x ? (int32_t)x : 0;
        if (t > long_) laps -= 1;
    }
    t = withinf(t - (float)laps * long_, 0.f, long_);
    clip_at(m, c, t, out);
    if (laps) {
        Pose first = c->frames.p[0], last = c->frames.p[c->frames.n - 1], from = laps > 0 ? first : last, to = laps > 0 ? last : first;
        for (size_t k = 0; k < out->n && k < from.n && k < to.n; k++) for (int32_t i = 0; i < (laps < 0 ? -laps : laps); i++) { Trs in = trs_from(&out->p[k], &from.p[k]); out->p[k] = trs_then(&to.p[k], &in); }
    }
    return t;
}
bool clip_travelled(Mem *m, const Clip *c, Clip *out) {
    if (!c->things) return false;
    V3 goes = c->roam.goes;
    if (goes.c[0] == 0.f && goes.c[1] == 0.f && goes.c[2] == 0.f) {
        // One whose own root goes on past things is a round of it in the file, and none among them.
        if (!c->looped || c->roam.under != UNDER_SCENE || !c->frames.n) return false;
        if (!(len(sub(AT(c->frames.p[0], 0).t, AT(c->frames.p[c->frames.n - 1], 0).t)) > 1e-3f)) return false;
        *out = *c;
        out->looped = false;
        return true;
    }
    *out = *c;
    out->frames = (Poses){0};
    SIZED(m, out->frames, c->frames.n);
    float last = (float)(c->frames.n > 2 ? c->frames.n - 1 : 1);
    for (size_t i = 0; i < c->frames.n; i++) {
        Pose p = {0};
        SIZED(m, p, c->frames.p[i].n);
        copy(p.p, c->frames.p[i].p, p.n * sizeof *p.p);
        V3 by;
        for (int k = 0; k < 3; k++) by.c[k] = goes.c[k] * (float)i / last;
        AT(p, 0).t = add(AT(p, 0).t, by);
        out->frames.p[i] = p;
    }
    // What goes on goes round no more.
    out->looped = false;
    out->roam.goes = v3(0.f, 0.f, 0.f);
    return true;
}

// ---- check.rs
static const char *swap_word(Mem *m, const char *s, const char *a, const char *b) {
    // Every one of them, as `replace` does.
    Bytes o = {0};
    size_t n = strlen(a);
    while (*s) if (!strncmp(s, a, n)) { bytes_put(m, &o, b, strlen(b)); s += n; } else { bytes_put(m, &o, s, 1); s++; }
    bytes_put(m, &o, "", 1);
    return (const char *)o.p;
}
const char *rig_twin(Mem *m, const char *name) {
    static const char *const ends[5][2] = {{"_l", "_r"}, {"_L", "_R"}, {".l", ".r"}, {".L", ".R"}, {"-L", "-R"}};
    size_t n = strlen(name);
    for (int i = 0; i < 10; i++) {
        const char *a = ends[i / 2][i % 2], *b = ends[i / 2][1 - i % 2];
        if (n >= 2 && !strcmp(name + n - 2, a)) return rig_words(m, "%.*s%s", (int)(n - 2), name, b);
        // A side in the middle: `ball_l_02`.
        char mid[4] = {a[0], a[1], '_', 0};
        const char *at = strstr(name, mid);
        if (at) return rig_words(m, "%.*s%s_%s", (int)(at - name), name, b, at + 3);
    }
    if (strstr(name, "Left")) return swap_word(m, name, "Left", "Right");
    return strstr(name, "Right") ? swap_word(m, name, "Right", "Left") : NULL;
}
bool rig_is_left(const char *name) {
    Mem m;
    mem_open(&m);
    const char *t = rig_twin(&m, name);
    size_t n = t ? strlen(t) : 0, k = strlen(name);
    bool r = n && (t[n - 1] == 'r' || t[n - 1] == 'R'), own = k && (name[k - 1] == 'r' || name[k - 1] == 'R');
    bool left = t && ((r && !own) || strstr(t, "_r_") || strstr(t, "Right"));
    mem_close(&m);
    return left;
}
