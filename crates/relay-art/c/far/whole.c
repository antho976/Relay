// Cards crossed for what has leaves, a closed skin for what is solid, and many of both as one mesh. Each thing lies once on the sheet, however often it stands
// there; its pictures lie as they fit (paint/uv.h), and each pixel looks along the way out of the surface at what is really there.
#include "far/in.h"
#include <float.h>

typedef struct { const AfarScene *scene; bool cards, crown; float reach, start; V3 mid; } Sort_;
LIST(Sort_, Sorts);
typedef struct { const Model *model; const Sorts *kinds; Ids faces; AfarPics *p; float glow, px; } Baking;
enum { ACROSS = 3, OPEN_RAYS = 8 };
static void bake_some(void *of, size_t from, size_t to) {
    const Baking *w = of;
    const uint32_t side = w->p->side;
    for (size_t at = from; at < to; at++) {
        const uint32_t face = AT(w->faces, at);
        if (face == NONE) continue;
        const Sort_ *k = &AT(*w->kinds, w->model->part[face]);
        const float x = (float)(at % side), y = (float)(at / side);
        uint32_t dice = (uint32_t)at * 0x9e3779b9u ^ 0x2545f491u;
        AfarSum sum = {.all = (float)(ACROSS * ACROSS)};
        AfarMet first = {0};
        for (uint32_t i = 0; i < ACROSS * ACROSS; i++) {
            const float jx = afar_unit(&dice), jy = afar_unit(&dice), luck = afar_unit(&dice), px = x + ((float)(i % ACROSS) + jx) / (float)ACROSS, py = y + ((float)(i / ACROSS) + jy) / (float)ACROSS;
            V3 out, f[3];
            const Spot s = bake_spot(w->model, face, side, px, py, false, &out);
            if (k->cards) out = unit(face_way(w->model->mesh, face));
            const V3 o = add(s.p, mul(out, k->start)), d = mul(out, -1.f);
            AfarMet met;
            // Near the skin first; where nothing is there, what one sees through it.
            if (!afar_look(k->scene, o, d, k->start * 2.f + (k->cards ? 0.f : k->reach * .1f), w->px, luck, &met) && (k->cards || !afar_look(k->scene, o, d, k->reach * 2.f, w->px, luck, &met))) continue;
            bake_frame(w->model, face, side, px, py, f);
            if (sum.n == 0.f) first = met;
            if (k->cards) met.n = unit(add(mul(met.n, .8f), f[2]));
            afar_add(&sum, &met, unit(v3(dot(met.n, unit(f[0])), dot(met.n, unit(f[1])), mostf(dot(met.n, unit(f[2])), .05f))), 1.f);
        }
        if (sum.n == 0.f) continue;
        sum.shade = afar_open(k->scene, first.at, first.n, k->reach * .4f, dice, OPEN_RAYS, &sum.lit);
        if (k->cards) sum.lit *= .4f + .6f * sum.shade;        // flat, it has no depth for the crown's own shade
        afar_dot(w->p, at, &sum, w->glow);
    }
}
/// The cards of one: `n` round its upright, and one from above.
static Mesh crossed(Mem *m, const Box3 *box, uint32_t n, bool top) {
    const V3 mid = mul(add(box->lo, box->hi), .5f), half = mul(sub(box->hi, box->lo), .5f);
    AfarCards all = {0};
    for (uint32_t i = 0; i < n; i++) {
        const float a = PI_F * (float)i / (float)n, c = cosf(a), s = sinf(a);
        PUSH(m, all, ((AfarCard){.mid = mid, .right = v3(c, s, 0.f), .up = v3(0.f, 0.f, 1.f), .half = {fabsf(c) * half.c[0] + fabsf(s) * half.c[1], half.c[2]}, .hi = {{1.f, 1.f}}, .cell = {{1.f, 1.f}}}));
    }
    // Where a crown is widest, about.
    if (top) PUSH(m, all, ((AfarCard){.mid = add(mid, v3(0.f, 0.f, half.c[2] * .15f)), .right = v3(1.f, 0.f, 0.f), .up = v3(0.f, 1.f, 0.f), .half = {half.c[0], half.c[1]}, .hi = {{1.f, 1.f}}, .cell = {{1.f, 1.f}}}));
    return afar_cards(m, &all);
}
/// The way out at each corner: smooth where faces meet by less than 40 degrees.
static V3s smooth(Mem *m, const Mesh *of) {
    V3s out = {0};
    Ids start = {0}, corner = {0};
    SIZED(m, start, of->at.n + 1);
    SIZED(m, corner, of->corners.n);
    FILL(start, 0);
    for (size_t i = 0; i < of->corners.n; i++) start.p[AT(of->corners, i) + 1]++;
    for (size_t i = 1; i < start.n; i++) start.p[i] += start.p[i - 1];
    Ids next = {0};
    SIZED(m, next, of->at.n + 1);
    copy(next.p, start.p, start.n * sizeof *start.p);
    for (size_t i = 0; i < of->corners.n; i++) corner.p[next.p[of->corners.p[i]]++] = (uint32_t)i;
    for (size_t i = 0; i < of->corners.n; i++) {
        const V3 own = unit(face_way(of, i / 3));
        V3 sum = {{0.f, 0.f, 0.f}};
        for (uint32_t k = start.p[of->corners.p[i]]; k < start.p[of->corners.p[i] + 1]; k++) { const V3 n = face_way(of, corner.p[k] / 3); if (dot(unit(n), own) > .766f) sum = add(sum, n); }
        PUSH(m, out, len(sum) > 1e-12f ? unit(sum) : own);
    }
    return out;
}
/// The way out at each corner of a card, as a crown there would have it: out from its middle, up, and a little to the side that is seen. So all cards of one are
/// lit alike, and nobody sees by the light how they cross.
static V3s domed(Mem *m, const Mesh *of, V3 mid) {
    V3s out = {0};
    for (size_t i = 0; i < of->corners.n; i++) PUSH(m, out, unit(add(add(mul(unit(sub(AT(of->at, of->corners.p[i]), mid)), .6f), mul(unit(face_way(of, i / 3)), .5f)), v3(0.f, 0.f, .2f))));
    return out;
}
static Flags solid(Mem *m, const AfarThing *t, bool all) {
    const Layer *l = mesh_layer(&t->mesh, "mat");
    Flags o = {0};
    for (size_t f = 0; f < faces_of(&t->mesh); f++) { const uint32_t k = l && l->data.kind == OF_U32 ? AT(l->data.u32, f) : 0; PUSH(m, o, all || k >= t->mats.n || t->mats.p[k].holes == HOLES_NONE); }
    return o;
}

Why afar_whole(Mem *m, const SceneTables *tables, const RStand *st, const AfarKinds *of, const AfarPuts *puts, const char *material, unsigned threads, Mesh *mesh, Maps *maps, AfarFacts *f) {
    Mem own;
    mem_open(&own);
    Sorts kinds = {0};
    Mesh all = {0};
    V3s normal = {0};
    Ids part = {0};
    Floats dense = {0}, share_ = {0};
    float glow = 0.f, largest = 0.f, coarse = 0.f, sum = 0.f;
    // Of so many triangles as are asked for each has its share, by how large it is and how often it stands there.
    for (size_t i = 0; i < of->n; i++) {
        Box3 b;
        size_t many = 0;
        for (size_t k = 0; k < puts->n; k++) many += puts->p[k].of == of->p[i].of;
        if (!mesh_box(&of->p[i].of->mesh, &b)) b = (Box3){0};
        PUSH(&own, share_, of->p[i].cards ? 0.f : powf(len(sub(b.hi, b.lo)), 1.2f));
        sum += share_.p[i] * (float)many;
    }
    for (size_t i = 0; i < of->n; i++) {
        const AfarThing *t = of->p[i].of;
        AfarPuts one = {0};
        PUSH(&own, one, ((AfarPut){t, xf_none()}));
        Sort_ k = {.scene = afar_scene(&own, tables, one, threads), .cards = of->p[i].cards, .crown = of->p[i].crown};
        const Box3 b = k.scene->box;
        const V3 size = sub(b.hi, b.lo);
        k.reach = len(size) / 2.f;
        k.mid = mul(add(b.lo, b.hi), .5f);
        glow = mostf(glow, k.scene->glow);
        largest = mostf(largest, k.reach);
        Mesh mine;
        if (k.cards) { mine = crossed(&own, &b, st->views, st->is == RSTAND_CARDS ? st->all : true); k.start = k.reach * 1.02f; }
        else {
            const float long_ = mostf(size.c[0], mostf(size.c[1], size.c[2])), cell = long_ / (k.crown ? 40.f : 88.f), shut = leastf(1.1f, long_ * .12f);
            const uint32_t tris = st->tris.is ? (uint32_t)mostf((float)st->tris.v * share_.p[i] / mostf(sum, 1e-9f), 12.f) : 0;
            const Why why = afar_skin(&own, &t->mesh, solid(&own, t, k.crown), cell, shut, tris ? tris : k.crown ? 300 : 0, cell * .75f, !k.crown, threads, &mine);
            if (why) { const Why w = make_say(m, "%s: %s", t->name, why); mem_close(&own); return w; }
            k.start = cell * 2.f;
            if (!k.crown) coarse = mostf(coarse, cell);
        }
        const V3s ways = k.cards ? domed(&own, &mine, k.mid) : smooth(&own, &mine);
        mine.layers = (Layers){0};
        for (size_t c = 0; c < ways.n; c++) PUSH(&own, normal, ways.p[c]);
        for (size_t c = 0; c < faces_of(&mine); c++) { PUSH(&own, part, (uint32_t)i); PUSH(&own, dense, k.cards ? 1.35f : 1.f); }
        mesh_add(&own, &all, &mine);
        PUSH(&own, kinds, k);
    }
    Data d = {.kind = OF_V3};
    d.v3 = normal;
    if (!mesh_set(&own, &all, "normal", BY_CORNER, &d)) give_up("a way for each corner that is not");
    d = (Data){.kind = OF_U32};
    d.u32 = part;
    if (!mesh_set(&own, &all, "part", BY_FACE, &d)) give_up("a thing for each face that is not");
    Flags on = {0};
    SIZED(&own, on, faces_of(&all));
    FILL(on, 1);
    const uint32_t margin = st->size / 256 > 2 ? st->size / 256 : 2;
    const Layout lay = uv_unwrap(&own, &all, on, (UvAsk){.size = st->size, .margin = margin}, dense, threads);
    const V4s tangent = bake_tangents(&own, &all, lay.uv);
    const Model model = bake_model(&own, &all, &lay, tangent);
    AfarPics pics = afar_pics(&own, st->size, glow > 0.f);
    size_t twice = 0;
    Baking w = {&model, &kinds, bake_raster(&own, &lay, st->size, margin / 2, threads, &twice), &pics, glow, 1.f / mostf(lay.said.density, 1e-6f)};
    share(w.faces.n, 512, threads, bake_some, &w);
    *maps = afar_maps(m, material, &pics, threads);
    maps->said.pieces = lay.said.pieces;
    maps->said.coverage = lay.said.coverage;
    maps->said.stretch = lay.said.stretch;
    maps->said.px_per_m = lay.said.density;
    maps->said.overlaps = twice;
    // Each where it stands.
    V3s at = {0}, ways = {0};
    V2s uv = {0};
    V4s along = {0};
    Tris tris = {0};
    for (size_t i = 0; i < puts->n; i++) {
        const AfarPut *p = &puts->p[i];
        size_t kind = 0;
        while (of->p[kind].of != p->of) kind++;
        double turn[3][3];
        xf_ways(&p->at, turn);
        for (size_t c = 0; c < faces_of(&all); c++) {
            if (part.p[c] != kind) continue;
            Tri t;
            for (size_t q = 0; q < 3; q++) {
                const size_t k = c * 3 + q;
                const V3 n = normal.p[k];
                const V4 g = tangent.p[k];
                V3 to, by;
                for (int r = 0; r < 3; r++) {
                    to.c[r] = (float)(turn[r][0] * (double)n.c[0] + turn[r][1] * (double)n.c[1] + turn[r][2] * (double)n.c[2]);
                    by.c[r] = (float)(p->at.m[r][0] * (double)g.c[0] + p->at.m[r][1] * (double)g.c[1] + p->at.m[r][2] * (double)g.c[2]);
                }
                by = unit(by);
                t.v[q] = (uint32_t)at.n;
                PUSH(&own, at, xf_point(&p->at, AT(all.at, all.corners.p[k])));
                PUSH(&own, ways, unit(to));
                PUSH(&own, uv, lay.uv.p[k]);
                PUSH(&own, along, ((V4){{by.c[0], by.c[1], by.c[2], g.c[3]}}));
            }
            PUSH(&own, tris, t);
            if (!of->p[kind].cards) continue;
            // Its other side, with the same picture: a side of its own, for an engine turns the light round on the back of a face.
            const V3 a = at.p[t.v[0]], out_ = unit(cross(sub(at.p[t.v[1]], a), sub(at.p[t.v[2]], a)));
            Tri back;
            for (size_t q = 0; q < 3; q++) {
                const uint32_t from = t.v[2 - q];
                const V3 p_ = at.p[from], n = ways.p[from];
                const V2 u = uv.p[from];
                V4 g = along.p[from];
                g.c[3] = -g.c[3];
                back.v[q] = (uint32_t)at.n;
                PUSH(&own, at, p_); PUSH(&own, uv, u); PUSH(&own, along, g);
                PUSH(&own, ways, sub(n, mul(out_, 2.f * dot(n, out_))));
            }
            PUSH(&own, tris, back);
        }
    }
    Mesh out = mesh_of_tris(&own, at, tris);
    afar_layers(&own, &out, &uv, NULL, &ways, &along);
    *mesh = mesh_weld(m, &out, 1e-6f, threads);
    f->glow = glow;
    // From where on neither its pixels nor the edges it lost are seen; and never from within it.
    f->metres = st->from.is ? (float)st->from.v : mostf(mostf(AFAR_EVEN * w.px, AFAR_EVEN * coarse * .5f), largest * (st->is == RSTAND_CARDS ? 8.f : 4.f));
    afar_held(afar_scene(&own, tables, *puts, threads), mesh, &pics, f, threads);
    mem_close(&own);
    return NULL;
}
