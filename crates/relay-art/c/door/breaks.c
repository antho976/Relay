// A maker's own wall, coat, board or pot broken off (crack/torn.h). One file: the parts one after another, as `each` cuts them.
#include "door/door.h"
#include "crack/torn.h"

static const char *places(Mem *m, const Tree *l, const char *what, D3s *out) {
    if (jot_none(l)) return NULL;
    for (size_t i = 0; l->kind == JSON_LIST && i < l->n; i++) {
        const Tree *p = jot_at(l, i); D3 x;
        for (size_t k = 0; k < 3; k++) if (p->kind != JSON_LIST || p->n != 3 || !jot_f64(jot_at(p, k), &x.c[k]) || !(fabs(x.c[k]) < 1e6)) return jot_fmt(m, "%s[%zu] is a place (x, y, z) in metres", what, i);
        PUSH(m, *out, x);
    }
    return out->n && out->n <= 4096 ? NULL : jot_fmt(m, "%s is a list of places (x, y, z)", what);
}
const char *door_broken(Door *d) {
    Mem *m = d->m; DoorMeshes each = {0}; const char *why; Text of; D3s keep = {0}, out_ = {0}, brick = {0};
    Torn_ how = {.bite = door_real(d, "bite", 0.5), .much = door_real(d, "much", 0.), .band = door_real(d, "band", 0.), .joint = door_real(d, "joint", 0.01), .mortar = jot_yes(jot_get(d->req, "mortar")), .seed = (uint64_t)within(door_real(d, "seed", 1.), 0., 4e9),
        .most_ = (size_t)within(door_real(d, "most", 400.), 0., 4000.), .slot = (uint32_t)within(door_real(d, "slot", 0.), 0., 4095.), .mortar_slot = (uint32_t)within(door_real(d, "mortar_slot", 0.), 0., 4095.), .threads = d->threads};
    if ((why = door_each(d, &d->in.p[0], &each))) return why;
    if (!jot_word(jot_get(d->req, "stuff"), &of) || !crack_stuff(of.p, of.n, &how.of) || how.of == CRACK_SHEET) return "broken(of=) is \"brick\", \"plaster\", \"wood\", \"stone\" or \"glass\"";
    if ((why = places(m, jot_get(d->req, "along"), "along", &how.along)) || (why = places(m, jot_get(d->req, "at"), "at", &how.at)) || (why = places(m, jot_get(d->req, "keep"), "keep", &keep)) || (why = places(m, jot_get(d->req, "out"), "out", &out_)) || (why = places(m, jot_get(d->req, "brick"), "brick", &brick))) return why;
    if (how.along.n == 1) return "along is a line of two places or more";
    if (how.at.n > 64) return "at is up to 64 places";
    if (!(how.bite > 1e-3 && how.bite < 1e3)) return "bite is how large the largest bites are, in metres";
    if (!(how.much >= 0. && how.much < 1.)) return "much is how much of it is gone, 0 to 1";
    if (!(how.band >= 0. && how.band < 1e3)) return "band is how much farther the outer coat is gone than the one under it, in metres";
    if (!(how.joint >= 0. && how.joint < 1.)) return "joint is how thick the mortar is, in metres";
    if (keep.n) { how.keeps = true; how.keep = keep.p[0]; }
    if (out_.n) { how.faces = true; how.out = out_.p[0]; }
    if (brick.n) { how.brick = brick.p[0]; for (int k = 0; k < 3; k++) if (!(how.brick.c[k] > 0.005 && how.brick.c[k] < 100. && how.brick.c[k] > how.joint)) return "brick is how long, how high and how deep one is with its joint, in metres"; }
    if (how.of == CRACK_PLASTER && !how.along.n && !how.at.n && !(how.much > 0.)) return "broken(of=\"plaster\") is told how much comes off, much=.3, or where, along= or at=";
    if (d->in.n > 1) { const Mesh *on = &d->in.p[1].mesh; for (size_t i = 0; i < faces_of(on); i++) { Tri3 t; for (size_t k = 0; k < 3; k++) t.p[k] = AT(on->at, AT(on->corners, i * 3 + k)); PUSH(m, how.on, t); } }
    LIST(const Mesh *, Parts_); Parts_ parts = {0};
    for (size_t i = 0; i < each.n; i++) PUSH(m, parts, &each.p[i]);
    TornPieces got = {0}; TornParts became = {0};
    if ((why = torn_off(m, parts.p, parts.n, &how, &got, &became))) return why;
    V3s v = {0}; Ids f = {0}, mat = {0}, cut = {0}, from = {0}, lump = {0}, fell = {0}; V2s uv = {0};
    for (size_t i = 0; i < got.n; i++) {
        const TornPiece *p = &got.p[i]; const Layer *l = mesh_layer(&p->mesh, "mat"), *u = mesh_layer(&p->mesh, "uv"); const uint32_t base = (uint32_t)v.n; const size_t faces = faces_of(&p->mesh);
        for (size_t k = 0; k < p->mesh.at.n; k++) PUSH(m, v, p->mesh.at.p[k]);
        for (size_t k = 0; k < faces * 3; k++) { PUSH(m, f, AT(p->mesh.corners, k) + base); PUSH(m, uv, u && u->data.kind == OF_V2 ? AT(u->data.v2, k) : ((V2){{0.f, 0.f}})); }
        for (size_t k = 0; k < faces; k++) PUSH(m, mat, l && l->data.kind == OF_U32 ? AT(l->data.u32, k) : 0u);
        PUSH(m, cut, (uint32_t)p->mesh.at.n); PUSH(m, cut, (uint32_t)faces); PUSH(m, from, p->from); PUSH(m, lump, p->lump); PUSH(m, fell, p->fell ? 1u : 0u);
    }
    door_give(d, "v", v.p, v.n, 1, 3, 'f', 4); door_give(d, "f", f.p, mat.n, 1, 3, 'u', 4); door_give(d, "uv", uv.p, mat.n, 3, 2, 'f', 4); door_give(d, "mat", mat.p, mat.n, 1, 1, 'u', 4);
    door_give(d, "each", cut.p, got.n, 1, 2, 'u', 4); door_give(d, "from", from.p, got.n, 1, 1, 'u', 4); door_give(d, "lump", lump.p, got.n, 1, 1, 'u', 4); door_give(d, "fell", fell.p, got.n, 1, 1, 'u', 4);
    Floats by = {0}, turn = {0}; Ids is = {0}, of_ = {0}, near = {0};
    for (size_t i = 0; i < became.n; i++) { const TornPart *p = &became.p[i]; PUSH(m, is, (uint32_t)p->is); PUSH(m, of_, p->lump); PUSH(m, near, p->near_); for (int k = 0; k < 3; k++) { PUSH(m, by, (float)p->by.c[k]); PUSH(m, turn, (float)p->turn.c[k]); } }
    if (became.n) { door_give(d, "is", is.p, is.n, 1, 1, 'u', 4); door_give(d, "near", near.p, is.n, 1, 1, 'u', 4); door_give(d, "part_lump", of_.p, is.n, 1, 1, 'u', 4); door_give(d, "by", by.p, is.n, 1, 3, 'f', 4); door_give(d, "turn", turn.p, is.n, 1, 3, 'f', 4); }
    return NULL;
}
