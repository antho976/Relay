// Clothes cut from the body's own skin: the part over some bones, moved out a little, its hems straight and turned in. src/rig/wear.rs in C.
#include "dress/in.h"
#include "dress/wear.h"

bool wear_bones(Mem *m, const Figure *f, Words names, NearAsk near, Floats *out, const char **why) {
    *out = (Floats){0};
    SIZED(m, *out, f->joints.n);
    FILL(*out, WEAR_NOT);
    for (size_t i = 0; i < names.n; i++) {
        const char *n = AT(names, i), *colon = strchr(n, ':');
        size_t long_ = colon ? (size_t)(colon - n) : strlen(n);
        float part = INFINITY;
        if (colon) {
            const char *b = colon + 1;
            size_t k = strlen(b);
            // No blanks round it: the Rust reads it as it stands.
            #define BLANK(c) ((c) == ' ' || ((c) >= '\t' && (c) <= '\r'))
            if (!k || BLANK(b[0]) || BLANK(b[k - 1]) || !rig_number(b, k, &part) || !(part >= 0.f && part <= 1.f)) { *why = rig_words(m, "%s: after the : goes how much of the bone, 0 to 1", rig_quoted(m, n)); return false; }
        }
        while (long_ && n[long_ - 1] == '*') long_--;
        while (long_ && strchr("_.-", n[long_ - 1])) long_--;
        bool hit = false;
        for (size_t j = 0; j < f->joints.n; j++) {
            const char *of = AT(f->joints, j).name;
            if (!strncmp(of, n, long_) && (!of[long_] || strchr("_.-", of[long_]))) { AT(*out, j) = part; hit = true; }
        }
        // One our back has and that of a body from elsewhere has not: what stands in for it.
        const size_t other = hit ? NO_BONE : rig_joint(f, rig_words(m, "%.*s", (int)long_, n));
        if (other != NO_BONE) { AT(*out, other) = part; hit = true; }
        if (hit) continue;
        Words all = {0};
        for (size_t j = 0; j < f->joints.n; j++) {
            const char *of = AT(f->joints, j).name;
            PUSH(m, all, of);
            PUSH(m, all, rig_words(m, "%.*s", (int)strcspn(of, "_."), of));
        }
        const char *name = rig_words(m, "%.*s", (int)long_, n), *is = near.near ? near.near(near.of, name, all.p, all.n) : NULL;
        *why = is ? rig_words(m, "no bone named %s; did you mean %s?", name, is) : rig_words(m, "no bone named %s", name);
        return false;
    }
    return true;
}

bool wear_clothed(Mem *m, const Figure *f, Words names, NearAsk near, Floats *out, const char **why) {
    if (!wear_bones(m, f, names, near, out, why)) return false;
    Flags hand = {0};
    SIZED(m, hand, f->joints.n);
    for (size_t j = 0; j < hand.n; j++) { const char *n = moved_plain(m, AT(f->joints, j).name); hand.p[j] = !strcmp(n, "hand_l") || !strcmp(n, "hand_r"); }
    for (size_t j = 0; j < hand.n; j++) {
        if (AT(*out, j) >= 0.f) continue;
        for (size_t p = AT(f->joints, j).parent; p != NO_BONE; p = AT(f->joints, p).parent) if (AT(hand, p) && isinf(AT(*out, p))) { AT(*out, j) = INFINITY; break; }
    }
    return true;
}

Floats wear_inside(Mem *m, const Figure *f, Pose g, const Mesh *mesh, Hangs skin, Floats on) {
    Ats ends = {0};
    SIZED(m, ends, f->joints.n);
    FILL(ends, NO_BONE);
    for (size_t k = 0; k < ends.n; k++) {
        size_t j = AT(f->joints, k).parent;
        if (j == NO_BONE) continue;
        size_t e = AT(ends, j);
        if (e == NO_BONE || rank(len(sub(AT(g, k).t, AT(g, j).t))) >= rank(len(sub(AT(g, e).t, AT(g, j).t)))) AT(ends, j) = k;
    }
    size_t n = mesh->at.n < skin.n ? mesh->at.n : skin.n;
    Floats out = {0};
    SIZED(m, out, n);
    for (size_t v = 0; v < n; v++) {
        float s = -0.f;
        for (int i = 0; i < HANGS; i++) {
            Share h = skin.p[v].c[i];
            if (!(h.by > 0.f)) continue;
            float part = AT(on, h.bone);
            if (part < 0.f) continue;
            if (isinf(part)) { s += h.by; continue; }
            size_t e = AT(ends, h.bone);
            if (e == NO_BONE) continue;
            V3 from = AT(g, h.bone).t, way = sub(AT(g, e).t, from);
            float long_ = mostf(sqrtf(dot(way, way)), 1e-4f), along = dot(sub(mesh->at.p[v], from), way) / long_;
            // Straight well past the hem, so it is cut straight whatever the size of the triangles.
            s += h.by * withinf(0.5f + (part * long_ - along) / 0.04f, -2.f, 3.f);
        }
        out.p[v] = s - 0.5f;
    }
    return out;
}

/// Clothes that stand off the skin by more than this are padded.
#define PADDED 0.014f

static uint32_t point_of(Mem *m, WearSheet *o, Book *made, const Mesh *mesh, V3s normal, Floats s, uint32_t a, uint32_t b) {
    uint32_t *at = book_at(made, side_key(a, b));
    if (*at != UINT32_MAX) return *at;
    if (a > b) { uint32_t x = a; a = b; b = x; }
    float x = a == b ? 0.f : withinf(AT(s, a) / (AT(s, a) - AT(s, b)), 0.02f, 0.98f);
    PUSH(m, o->at, lerp(AT(mesh->at, a), AT(mesh->at, b), x));
    PUSH(m, o->up, unit(lerp(AT(normal, a), AT(normal, b), x)));
    PUSH(m, o->of, (WearOf){a, b, x});
    return *at = (uint32_t)o->at.n - 1;
}

WearSheet wear_sheet(Mem *m, const Mesh *mesh, Floats s, float out, uint32_t soft) {
    V3s normal = rig_smooth_normals(m, mesh);
    WearSheet o = {0};
    Book made = book_of(m, mesh->at.n);
    // Each point is one of the skin's, or on an edge the hem crosses.
    for (size_t t = 0; t + 2 < mesh->corners.n; t += 3) {
        const uint32_t *v = mesh->corners.p + t;
        uint32_t poly[6];
        size_t n = 0;
        for (int k = 0; k < 3; k++) {
            uint32_t a = v[k], b = v[(k + 1) % 3];
            bool in = AT(s, a) > 0.f;
            if (in) SPOT(poly, n++) = point_of(m, &o, &made, mesh, normal, s, a, a);
            if (in != (AT(s, b) > 0.f)) SPOT(poly, n++) = point_of(m, &o, &made, mesh, normal, s, a, b);
        }
        for (size_t k = 2; k < n; k++) PUSH(m, o.tris, (Tri){{poly[0], poly[k - 1], poly[k]}});
    }
    size_t n = o.at.n;
    // Hems are evened along themselves, or they would draw up.
    Edges hems = dress_hems(m, o.tris);
    IdsList near = {0}, rim = {0};
    ZEROES(m, near, n);
    ZEROES(m, rim, n);
    Book edges = book_of(m, o.tris.n * 2);
    for (size_t t = 0; t < o.tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t a = o.tris.p[t].v[k], b = o.tris.p[t].v[(k + 1) % 3], *is = book_at(&edges, side_key(a, b));
        if (*is == UINT32_MAX) { *is = 1; PUSH(m, AT(near, a), b); PUSH(m, AT(near, b), a); }
    }
    for (size_t i = 0; i < hems.n; i++) { Edge e = hems.p[i]; PUSH(m, AT(rim, e.v[0]), e.v[1]); PUSH(m, AT(rim, e.v[1]), e.v[0]); }
    for (size_t i = 0; i < n; i++) { if (rim.p[i].n) near.p[i] = rim.p[i]; if (near.p[i].n) qsort(near.p[i].p, near.p[i].n, 4, by_id_); }
    SIZED(m, o.pos, n);
    for (size_t i = 0; i < n; i++) o.pos.p[i] = add(o.at.p[i], mul(o.up.p[i], out));
    // What is thick goes straight over what is hollow under it: a padded suit is as smooth as it is thick.
    float step = -0.f;
    for (size_t t = 0; t < o.tris.n; t++) step += len(sub(AT(o.at, o.tris.p[t].v[0]), AT(o.at, o.tris.p[t].v[1])));
    step /= (float)(o.tris.n ? o.tris.n : 1);
    if (out > PADDED) {
        float x = 2.2f * out / mostf(step, 1e-4f);
        size_t more = place((double)(x * x));
        soft += (uint32_t)((more < 240 ? more : 240) * (soft < 4 ? soft : 4) / 2);
    }
    V3s even = {0};
    SIZED(m, even, n);
    for (uint32_t r = 0; r < soft; r++) {
        for (size_t i = 0; i < n; i++) {
            V3 p = o.pos.p[i], sum = v3(0.f, 0.f, 0.f), q = p;
            const Ids *by = &near.p[i];
            for (size_t k = 0; k < by->n; k++) sum = add(sum, AT(o.pos, by->p[k]));
            if (by->n) q = lerp(p, mul(sum, 1.f / (float)by->n), 0.5f);
            // Never nearer the skin than most of the way out.
            float d = dot(sub(q, o.at.p[i]), o.up.p[i]);
            even.p[i] = d < out * 0.7f ? add(q, mul(o.up.p[i], out * 0.7f - d)) : q;
        }
        V3s x = o.pos; o.pos = even; even = x;
    }
    return o;
}

Mesh wear_hemmed(Mem *m, const WearSheet *l, Edges hems, float out) {
    V3s pos = SAME_OF(m, l->pos);
    Tris tris = SAME_OF(m, l->tris);
    Ids turned = {0};
    SIZED(m, turned, pos.n);
    FILL(turned, NO_POINT);
    for (size_t i = 0; i < hems.n; i++) {
        uint32_t c[2];
        for (int k = 0; k < 2; k++) {
            uint32_t v = hems.p[i].v[k], *to = &AT(turned, v);
            if (*to == NO_POINT) { PUSH(m, pos, add(AT(l->at, v), mul(AT(l->up, v), out * 0.1f))); *to = (uint32_t)pos.n - 1; }
            c[k] = *to;
        }
        uint32_t a = hems.p[i].v[0], b = hems.p[i].v[1];
        PUSH(m, tris, (Tri){{b, a, c[0]}});
        PUSH(m, tris, (Tri){{b, c[0], c[1]}});
    }
    return mesh_of_tris(m, pos, tris);
}

Mesh wear_cut(Mem *m, const Mesh *mesh, Floats s, float out, uint32_t soft) {
    WearSheet l = wear_sheet(m, mesh, s, out, soft);
    return wear_hemmed(m, &l, dress_hems(m, l.tris), out);
}

void wear_creased(Mem *m, const Mesh *mesh, Hangs skin, Floats s, float out, uint32_t soft, const Figure *f, const CreaseAsk *ask, unsigned threads, Mesh *light, Mesh *fine, Ats *beside) {
    WearSheet l = wear_sheet(m, mesh, s, out, soft);
    Creased made = crease_of(m, &l, f, mesh, skin, ask, threads);
    *light = wear_hemmed(m, &made.light, dress_hems(m, made.light.tris), out);
    size_t n = made.fine.tris.n;
    *fine = wear_hemmed(m, &made.fine, dress_hems(m, made.fine.tris), out);
    // Smooth over the sheet; a hem's turned side by itself.
    Mesh flat = mesh_of_tris(m, made.fine.pos, made.fine.tris);
    V3s round_ = rig_smooth_normals(m, &flat);
    Data d = {.kind = OF_V3};
    d.v3 = (V3s){0};
    SIZED(m, d.v3, fine->corners.n);
    for (size_t c = 0; c < d.v3.n; c++) d.v3.p[c] = c / 3 < n ? AT(round_, fine->corners.p[c]) : unit(face_way(fine, c / 3));
    mesh_set(m, fine, "normal", BY_CORNER, &d);
    *beside = made.beside;
}
