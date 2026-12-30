// What looks there are, what each is when nothing more is said, and a thing given one.
#include "look/in.h"

const char *const guise_names[GUISE_KINDS] = {"real", "lowpoly", "painted", "toon", "clay", "paper", "voxel", "retro"};
GuiseIs guise_is(const RGuise *l) {
    if (l) for (int k = 0; k < GUISE_KINDS; k++) if (recipe_is(l->kind, guise_names[k])) return (GuiseIs)k;
    return GUISE_REAL;
}
bool guise_usual(Text kind, RGuise *out) {
    *out = (RGuise){.kind = kind, .detail = 1.};
    int k = 0;
    while (k < GUISE_KINDS && !recipe_is(kind, guise_names[k])) k++;
    switch (k) {
        case GUISE_REAL: return true;
        case GUISE_LOWPOLY: out->chunky = .40; return true;
        case GUISE_PAINTED: out->chunky = .40; return true;
        case GUISE_TOON: out->chunky = .45; out->ink = .007; out->steps = 3; return true;
        case GUISE_CLAY: out->chunky = .65; out->fps = 12; return true;
        case GUISE_PAPER: out->chunky = .40; out->fps = 12; return true;
        case GUISE_VOXEL: out->chunky = .85; out->cell = .05; return true;
        case GUISE_RETRO: out->chunky = .25; out->fps = 15; return true;
        default: return false;
    }
}
bool guise_swatched(GuiseIs is) { return is == GUISE_LOWPOLY || is == GUISE_VOXEL; }
double guise_held(const RGuise *l) { return l ? (double)l->fps : 0.; }

// Palettes of sixteen, written as a screen has them; each in this tool's own hand.
const char *const guise_palettes[GUISE_PALETTES] = {"meadow", "autumn", "candy", "dusk", "desert", "frost", "gameboy", "noir"};
static const uint32_t PALETTE[GUISE_PALETTES][16] = {
    {0x2e3b34, 0x4b6b3c, 0x6f9a46, 0xa4c85a, 0xdfe39a, 0xf6efd2, 0xc9a26b, 0x8f6440, 0x573c2c, 0x5d6b73, 0x93a3a6, 0xcfd8d3, 0x4f8fb5, 0x8fc9dd, 0xd9603f, 0xf0b541},
    {0x2b2024, 0x54302b, 0x8a3f2c, 0xc25a2f, 0xe58b3a, 0xf3bd5c, 0xf8e3b0, 0x7b6a3a, 0x565f38, 0x3a4a3c, 0x6d7a78, 0xa9ada0, 0xe0d8c8, 0x7c4a5c, 0xb0697a, 0x4a5a78},
    {0x3b2a4a, 0x6a4b8c, 0xa06cc8, 0xe08fd8, 0xffc2dc, 0xfff0f2, 0xff7f9c, 0xf24f6b, 0xffb06a, 0xffe08a, 0xbfe88a, 0x6fd0a0, 0x5fc4dc, 0x8ea8f0, 0xc8d8ff, 0x8a6a78},
    {0x14152b, 0x262a50, 0x40417a, 0x66559c, 0x9a68a8, 0xd07c98, 0xf09a80, 0xfcc98c, 0xfff0c8, 0x2c4a5e, 0x47788a, 0x84b0ae, 0x5a3a4a, 0x8c5450, 0x6e6a80, 0xb0a8b8},
    {0x33231f, 0x5e3c2c, 0x8e5a38, 0xbc7f48, 0xdca866, 0xf0d098, 0xfaeed0, 0xa8482e, 0x74302a, 0x6f7a4a, 0x9aa868, 0x3f5c58, 0x5f9a98, 0xa8d0c8, 0x6a5a5a, 0xa8988c},
    {0x18222e, 0x2f4256, 0x4c6a84, 0x7496b0, 0xa6c4d6, 0xd4e6ee, 0xf6fbfc, 0x4a4650, 0x76707c, 0xa8a4b0, 0x2f5a50, 0x5c8a78, 0x8a5a44, 0xc08c66, 0xc04a4a, 0xf0c070},
    {0x0f2818, 0x163420, 0x1f4428, 0x2c5630, 0x3a6a38, 0x4c7e40, 0x5f9248, 0x76a450, 0x8cb458, 0xa0c262, 0xb2ce70, 0xc2d880, 0xd0e090, 0xdce8a4, 0xe6eeb8, 0xf0f4cc},
    {0x0c0c10, 0x1a1a20, 0x2a2a32, 0x3c3c46, 0x50505a, 0x666670, 0x7e7e86, 0x96969c, 0xaeaeb2, 0xc6c6c8, 0xdededc, 0xf4f4f0, 0x5a1418, 0x9a2024, 0xd83a34, 0xf0b090},
};
bool guise_palette(Mem *m, Text name, D3s *out) {
    for (int k = 0; k < GUISE_PALETTES; k++) {
        if (!recipe_is(name, SPOT(guise_palettes, k))) continue;
        *out = (D3s){0};
        for (int i = 0; i < 16; i++) { const uint32_t c = SPOT(PALETTE, k)[i]; PUSH(m, *out, d3((double)guise_hue_linear((float)(c >> 16 & 255) / 255.f), (double)guise_hue_linear((float)(c >> 8 & 255) / 255.f), (double)guise_hue_linear((float)(c & 255) / 255.f))); }
        return true;
    }
    return false;
}

// ---- a thing
static bool slots_of(const Skin *s, SlotIs is) { for (uint32_t f = 0; f < faces_of(&s->g->mesh); f++) if (AT(s->slots, guise_tone_slot(s, f)).is == is) return true; return false; }
static Guised copied(Mem *m, const Guised *g) {
    Guised o = *g;
    o.mesh = mesh_copy(m, &g->mesh);
    o.mats = (GuiseWords){0}; o.sheets = (GuiseSheets){0}; o.worn = (RStuffs){0}; o.hangs = (GuiseHangs){0}; o.morphs = (GuiseMorphs){0};
    for (size_t i = 0; i < g->mats.n; i++) PUSH(m, o.mats, g->mats.p[i]);
    for (size_t i = 0; i < g->worn.n; i++) PUSH(m, o.worn, g->worn.p[i]);
    for (size_t i = 0; i < g->hangs.n; i++) PUSH(m, o.hangs, g->hangs.p[i]);
    for (size_t k = 0; k < g->morphs.n; k++) { GuiseMoves one = {0}; for (size_t i = 0; i < g->morphs.p[k].n; i++) PUSH(m, one, g->morphs.p[k].p[i]); PUSH(m, o.morphs, one); }
    return o;
}
static float budget(const Guised *g, float large, double detail) {
    // As many as a hand would put there: a cup sixty, a crate a hundred, a house a thousand; a body more than its size says.
    const float of = g->hangs.n ? 1500.f * withinf(sqrtf(large / 1.7f), .7f, 1.8f) : 340.f * withinf(sqrtf(large), .45f, 4.5f);
    return of * (float)detail;
}
/// Leaves as clumps, and what is seen through, put to the rest.
static void also(Mem *m, const Skin *s, bool leaves, size_t many, unsigned round, float rough, Mesh *io) {
    if (leaves && slots_of(s, SLOT_LEAF)) { Mesh l; guise_leaf_clumps(m, s, many, round, rough, &l); if (faces_of(&l)) mesh_add(m, io, &l); }
    if (!slots_of(s, SLOT_CLEAR)) return;
    Mesh c = guise_form_solid(m, s, SLOT_CLEAR, 0.f), low;
    if (faces_of(&c) > 48 && guise_form_fewer(m, &c, faces_of(&c) / 3 > 48 ? faces_of(&c) / 3 : 48, &low)) c = low;
    mesh_add(m, io, &c);
}
static void slotted(Mem *m, const Skin *s, Mesh *io) {
    // All one lump: of the first stuff there is that is not seen through.
    uint32_t to = 0;
    for (uint32_t i = 0; i < s->slots.n; i++) if (s->slots.p[i].is == SLOT_SOLID) { to = i; break; }
    Data d = {.kind = OF_U32};
    d.u32 = (Ids){0};
    SIZED(m, d.u32, faces_of(io));
    FILL(d.u32, to);
    if (!mesh_set(m, io, "mat", BY_FACE, &d)) give_up("a material for each face that is not");
}
/// Materials that no face has any more.
static void unused(Mem *m, Guised *io) {
    const Layer *l = mesh_layer(&io->mesh, "mat");
    if (!l) return;
    Ids to = {0};
    GuiseWords mats = {0};
    SIZED(m, to, io->mats.n);
    FILL(to, UINT32_MAX);
    for (size_t f = 0; f < l->data.u32.n; f++) {
        const uint32_t k = l->data.u32.p[f];
        if (k >= to.n) return;
        if (to.p[k] == UINT32_MAX) to.p[k] = 0;
    }
    for (size_t k = 0; k < to.n; k++) if (!to.p[k]) { to.p[k] = (uint32_t)mats.n; PUSH(m, mats, io->mats.p[k]); }
    if (mats.n == io->mats.n) return;
    for (size_t f = 0; f < l->data.u32.n; f++) l->data.u32.p[f] = AT(to, l->data.u32.p[f]);
    size_t n = 0;
    for (size_t i = 0; i < io->sheets.n; i++) for (size_t k = 0; k < mats.n; k++) if (!strcmp(mats.p[k], io->sheets.p[i].material)) { io->sheets.p[n++] = io->sheets.p[i]; break; }
    io->sheets.n = n;
    n = 0;
    for (size_t i = 0; i < io->worn.n; i++) for (size_t k = 0; k < mats.n; k++) if (recipe_is(io->worn.p[i].name, mats.p[k])) { io->worn.p[n++] = io->worn.p[i]; break; }
    io->worn.n = n;
    io->mats = mats;
}
void guise_dressed(Mem *m, const RGuise *look, Guised *io) {
    const GuiseIs is = guise_is(look);
    if (is != GUISE_TOON && is != GUISE_RETRO) return;
    for (size_t i = 0; i < io->mats.n; i++) {
        size_t k = 0;
        while (k < io->worn.n && !recipe_is(io->worn.p[k].name, io->mats.p[i])) k++;
        if (k == io->worn.n) PUSH(m, io->worn, ((RStuff){.name = recipe_words(io->mats.p[i])}));
        RStuff *x = &io->worn.p[k];
        if (x->ink || x->glass > .3) continue;
        if (is == GUISE_TOON) { x->bands = look->steps; x->soft = 0.; x->coat = 0.; x->sheen = 0.; } else x->crisp = true;
    }
}
size_t guise_shares(GuiseIs is, size_t tris, float out[4], bool *again) {
    *again = guise_swatched(is);
    size_t n = 0;
    if (is == GUISE_VOXEL) { for (float s = .25f; n < 3 && (float)tris * s > 60.f; s *= .25f) out[n++] = s; return n; }
    const float first = *again ? .45f : .40f;
    for (float s = first; n < 3 && (float)tris * s > (*again ? 80.f : 150.f); s *= .42f) out[n++] = s;
    return n;
}
void guise_shorn(Mem *m, Guised *io) {
    Mem own;
    mem_open(&own);
    const size_t n = faces_of(&io->mesh);
    Box3 box;
    if (!n || !mesh_box(&io->mesh, &box)) { mem_close(&own); return; }
    Ids piece = {0};
    const size_t many = guise_form_pieces(&own, &io->mesh, &piece);
    Floats area = {0}, far = {0};
    SIZED(&own, area, many); SIZED(&own, far, many);
    FILL(area, 0.f); FILL(far, 0.f);
    for (size_t f = 0; f < n; f++) AT(area, AT(piece, f)) += len(face_way(&io->mesh, f));
    size_t main_ = 0;
    for (size_t i = 0; i < many; i++) if (area.p[i] > area.p[main_]) main_ = i;
    Tri3s skin = {0};
    for (uint32_t f = 0; f < n; f++) if (piece.p[f] == main_) PUSH(&own, skin, guise_tone_tri(&io->mesh, f));
    const Bvh tree = bvh_new(&own, skin, 1);
    const float large = len(sub(box.hi, box.lo));
    for (uint32_t f = 0; f < n; f++) {
        const uint32_t p = piece.p[f];
        if (p == main_) continue;
        const Tri3 t = guise_tone_tri(&io->mesh, f);
        // Claws, eyes and teeth are no coat.
        if (t.p[0].c[2] < box.lo.c[2] + .16f * (box.hi.c[2] - box.lo.c[2]) || guise_tone_fine(io, AT(io->mesh.corners, (size_t)f * 3)) > .5f) { AT(far, p) = HUGE_VALF; continue; }
        Near near;
        // Only what lies outside the skin counts: roots are deep in it.
        for (int k = 0; k < 3; k++) if (bvh_nearest(&tree, t.p[k], large, &near) && dot(sub(t.p[k], near.at), cross(sub(AT(skin, near.tri).p[1], AT(skin, near.tri).p[0]), sub(AT(skin, near.tri).p[2], AT(skin, near.tri).p[0]))) > 0.f) AT(far, p) = mostf(AT(far, p), near.d);
    }
    Flags keep = {0};
    SIZED(&own, keep, n);
    bool any = false;
    for (size_t f = 0; f < n; f++) { keep.p[f] = piece.p[f] == main_ || AT(far, piece.p[f]) > .022f * large; any |= !keep.p[f]; }
    if (any) {
        Data from = {.kind = OF_U32};
        from.u32 = (Ids){0};
        for (uint32_t i = 0; i < io->mesh.at.n; i++) PUSH(&own, from.u32, i);
        Mesh with = mesh_copy(&own, &io->mesh);
        if (!mesh_set(&own, &with, "from", BY_POINT, &from)) give_up("points that do not know themselves");
        Mesh less = mesh_keep(m, &with, keep);
        const Ids whose = mesh_layer(&less, "from")->data.u32;
        Ids to = {0};
        SIZED(&own, to, io->mesh.at.n);
        FILL(to, UINT32_MAX);
        GuiseHangs hangs = {0};
        for (uint32_t i = 0; i < whose.n; i++) { AT(to, whose.p[i]) = i; if (io->hangs.n) PUSH(m, hangs, AT(io->hangs, whose.p[i])); }
        for (size_t k = 0; k < io->morphs.n; k++) { GuiseMoves *l = &io->morphs.p[k]; size_t left = 0; for (size_t i = 0; i < l->n; i++) if (AT(to, l->p[i].v) != UINT32_MAX) l->p[left++] = (GuiseMove){AT(to, l->p[i].v), l->p[i].by}; l->n = left; }
        size_t left = 0;
        for (size_t i = 0; i < less.layers.n; i++) if (strcmp(less.layers.p[i].name, "from")) less.layers.p[left++] = less.layers.p[i];
        less.layers.n = left;
        io->hangs = hangs;
        io->mesh = less;
    }
    mem_close(&own);
}
/// The inside of a shirt drawn away from its outside: with few faces each lies a little beside the other, and moving, one would come through. Only
/// where nobody sees it: at a hem and a cuff the two meet as they were. `deep`: how far what lies under a shirt draws back from it.
static void lining(Mesh *io, Floats deep) {
    Mem own;
    mem_open(&own);
    Tri3s all = {0};
    for (uint32_t f = 0; f < faces_of(io); f++) PUSH(&own, all, guise_tone_tri(io, f));
    const Bvh tree = bvh_new(&own, all, 1);
    const V3s way = guise_form_ways(&own, io);
    Floats by = {0};
    SIZED(&own, by, io->at.n);
    for (size_t i = 0; i < io->at.n; i++) {
        AT(by, i) = 0.f;
        const V3 w = AT(way, i), p = io->at.p[i];
        Hit h;
        // Thin, with its own outside close behind it ..
        if (len(w) < .5f || !bvh_ray(&tree, add(p, mul(w, -4e-4f)), mul(w, -1.f), .02f, &h) || dot(cross(sub(AT(all, h.tri).p[1], AT(all, h.tri).p[0]), sub(AT(all, h.tri).p[2], AT(all, h.tri).p[0])), w) > 0.f) continue;
        // .. and shut in before.
        const V3 u = unit(cross(w, fabsf(w.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(w, u);
        int in = 0;
        float room = HUGE_VALF;
        for (int k = 0; k < 24; k++) {
            const float up = 1.f - ((float)k + .5f) / 24.f * .85f, out = sqrtf(1.f - up * up), turn = 2.3999632f * (float)k;
            const V3 d = add(mul(w, up), add(mul(u, out * cosf(turn)), mul(v, out * sinf(turn))));
            if (!bvh_ray(&tree, add(p, mul(w, 1e-3f)), d, 2.f, &h)) continue;
            in++;
            if (k < 8) room = leastf(room, h.t);
        }
        AT(by, i) = leastf(.014f, .5f * room) * withinf(((float)in / 24.f - .80f) / .15f, 0.f, 1.f);
    }
    for (size_t i = 0; i < io->at.n; i++) io->at.p[i] = add(io->at.p[i], mul(AT(way, i), by.p[i] > 0.f ? by.p[i] : -AT(deep, i)));
    mem_close(&own);
}
/// The faces that are `open` once more, turned round and a hair behind themselves: more than a hair, and along a rim one sees between the two.
static void with_backs(Mem *m, Guised *io, Flags open) {
    Mem own;
    mem_open(&own);
    const uint32_t points = (uint32_t)io->mesh.at.n;
    Mesh back = mesh_keep(&own, &io->mesh, open);
    // Each has points of its own, along its own way: one moved between two faces that fold would come out on the wrong side of one.
    Ids was = {0}, corners = {0};
    V3s at = {0};
    for (uint32_t f = 0, k = 0; k < open.n; k++) {
        if (!open.p[k]) continue;
        const V3 by = mul(unit(face_way(&io->mesh, k)), -1e-4f);
        for (size_t c = 0; c < 3; c++) { const uint32_t v = AT(io->mesh.corners, (size_t)k * 3 + c); PUSH(&own, was, v); PUSH(&own, corners, f * 3 + (uint32_t)c); PUSH(&own, at, add(AT(io->mesh.at, v), by)); }
        f++;
    }
    size_t left = 0;
    for (size_t i = 0; i < back.layers.n; i++) if (back.layers.p[i].by != BY_POINT) back.layers.p[left++] = back.layers.p[i];
    back.layers.n = left;
    back.at = at;
    back.corners = corners;
    for (size_t i = 0; i < was.n && io->hangs.n; i++) { const GuiseHang h = AT(io->hangs, was.p[i]); PUSH(m, io->hangs, h); }
    V3s moved = {0};
    SIZED(&own, moved, points);
    for (size_t k = 0; k < io->morphs.n; k++) {
        GuiseMoves *l = &io->morphs.p[k];
        const size_t many = l->n;
        FILL(moved, v3(0.f, 0.f, 0.f));
        for (size_t i = 0; i < many; i++) AT(moved, l->p[i].v) = l->p[i].by;
        for (uint32_t i = 0; i < was.n; i++) if (len(AT(moved, was.p[i])) > 0.f) PUSH(m, *l, ((GuiseMove){points + i, AT(moved, was.p[i])}));
    }
    mesh_flip(&own, &back);
    mesh_add(m, &io->mesh, &back);
    mem_close(&own);
}
/// Where one sees the back of a face, up a sleeve or down a collar, it is given a face of its own there: with few faces an edge that was tucked in
/// lies open, and an engine draws no backs.
static void backed(Mem *m, Guised *io) {
    Mem own;
    mem_open(&own);
    const size_t n = faces_of(&io->mesh);
    Tri3s all = {0};
    for (uint32_t f = 0; f < n; f++) PUSH(&own, all, guise_tone_tri(&io->mesh, f));
    const Bvh tree = bvh_new(&own, all, 1);
    Box3 box;
    if (!mesh_box(&io->mesh, &box)) { mem_close(&own); return; }
    const float far = 2.f * len(sub(box.hi, box.lo));
    // Where it ends, the neck of a skin whose rest was left out under the clothes: what is tucked in there comes to light as it moves.
    V3s rim = {0};
    Mesh bare = mesh_of_tris(&own, io->mesh.at, (Tris){0});
    bare.from = io->mesh.from; bare.corners = io->mesh.corners;
    bare = mesh_weld(&own, &bare, 1e-5f, 1);
    const EdgeMap e = edges_of(&own, &bare, 1);
    for (size_t i = 0; i < e.ends.n; i++) if (AT(e.start, i + 1) - AT(e.start, i) == 1) PUSH(&own, rim, mul(add(AT(bare.at, e.ends.p[i].v[0]), AT(bare.at, e.ends.p[i].v[1])), .5f));
    Flags open = {0};
    size_t some = 0;
    for (uint32_t f = 0; f < n; f++) {
        const Tri3 *t = &all.p[f];
        const V3 w = mul(unit(face_way(&io->mesh, f)), -1.f), u = unit(cross(w, fabsf(w.c[2]) < .8f ? v3(0.f, 0.f, 1.f) : v3(1.f, 0.f, 0.f))), v = cross(w, u);
        bool out = false;
        const V3 middle = mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f);
        for (int c = 0; c < 7 && !out; c++) {
            const V3 p = c < 3 ? SPOT(t->p, c) : c < 6 ? mul(add(SPOT(t->p, c - 3), SPOT(t->p, (c - 2) % 3)), .5f) : middle;
            for (size_t i = 0; i < rim.n && !out; i++) out = len(sub(rim.p[i], p)) < .08f;
        }
        for (int c = 0; c < 7 && !out; c++) {
            // From its middle, near each of its corners and near each of its sides.
            const V3 mid = middle, p = add(mul(mid, c < 6 ? .15f : 1.f), mul(c < 3 ? SPOT(t->p, c) : c < 6 ? mul(add(SPOT(t->p, c - 3), SPOT(t->p, (c - 2) % 3)), .5f) : mid, c < 6 ? .85f : 0.f));
            for (int k = 0; k < 32 && !out; k++) {
                const float up = 1.f - ((float)k + .5f) / 32.f * .94f, side = sqrtf(1.f - up * up), turn = 2.3999632f * (float)k;
                Hit h;
                out = !bvh_ray(&tree, add(p, mul(w, 2e-4f)), add(mul(w, up), add(mul(u, side * cosf(turn)), mul(v, side * sinf(turn)))), far, &h);
            }
            // And to where those stand who look at it: all round, level and from a little above.
            for (int k = 0; k < 24 && !out; k++) {
                const float turn = .2617994f * (float)k, tilt = k & 1 ? .44f : .14f;
                const V3 d = v3(cosf(turn) * cosf(tilt), sinf(turn) * cosf(tilt), sinf(tilt));
                Hit h;
                out = dot(d, w) > .02f && !bvh_ray(&tree, add(p, mul(w, 2e-4f)), d, far, &h);
            }
        }
        PUSH(&own, open, out);
        some += out;
    }
    if (some) with_backs(m, io, open);
    mem_close(&own);
}
typedef struct { const Mesh *of; const V3s *at; size_t many; Flags *open; const Flags *pair; } Turning;
static void turned_some(void *of, size_t from, size_t to) {
    const Turning *q = of;
    for (size_t i = from; i < to; i++) {
        // One pose: who stands round it, level and from a little above, sees the back of a face or does not.
        Mem own;
        mem_open(&own);
        Mesh one = *q->of;
        one.at = q->at[i];
        Tri3s all = {0};
        for (uint32_t f = 0; f < faces_of(&one); f++) PUSH(&own, all, guise_tone_tri(&one, f));
        const Bvh tree = bvh_new(&own, all, 1);
        for (uint32_t f = 0; f < all.n; f++) {
            if (AT(*q->pair, f)) continue;
            const Tri3 *t = &all.p[f];
            const V3 w = mul(unit(face_way(&one, f)), -1.f);
            bool out = false;
            // Enough places that no more than a few millimetres of it are seen from behind unnoticed.
            const int fine = (int)withinf(sqrtf(len(w) * len(face_way(&one, f))) / .004f, 2.f, 9.f);
            for (int c = 0; c < fine * fine && !out; c++) {
                float u = ((float)(c % fine) + .5f) / (float)fine, v = ((float)(c / fine) + .5f) / (float)fine;
                if (u + v > 1.f) { u = 1.f - u; v = 1.f - v; }
                u = .0133f + .96f * u; v = .0133f + .96f * v;           // never on a side of it, which is of the next one too
                const V3 p = add(add(mul(t->p[0], 1.f - u - v), mul(t->p[1], u)), mul(t->p[2], v));
                for (int k = 0; k < 24 && !out; k++) {
                    const float turn = k < 8 ? .78539816f * (float)k + .0137f : .39269908f * (float)k + .1f, tilt = k < 8 ? .0021f : k & 1 ? .44f : .15f;
                    const V3 d = v3(cosf(turn) * cosf(tilt), sinf(turn) * cosf(tilt), sinf(tilt));
                    Hit h;
                    out = dot(d, w) > .02f && !bvh_ray(&tree, add(p, mul(w, 2e-4f)), d, 50.f, &h);
                }
            }
            if (out) __atomic_store_n(&AT(*q->open, f), 1, __ATOMIC_RELAXED);
        }
        mem_close(&own);
    }
}
void guise_turned(Mem *m, const RGuise *look, Guised *io, const V3s *at, size_t many, unsigned threads) {
    if (!many) return;
    Mem own;
    mem_open(&own);
    const size_t n = faces_of(&io->mesh);
    Flags open = {0}, pair = {0};
    SIZED(&own, open, n);
    SIZED(&own, pair, n);
    FILL(open, 0);
    FILL(pair, 0);
    // What has a back already is left as it is.
    for (uint32_t a = 0; a < n; a++) for (uint32_t b = 0; b < a && !pair.p[a]; b++) {
        const Tri3 x = guise_tone_tri(&io->mesh, a), y = guise_tone_tri(&io->mesh, b);
        const V3 d = sub(add(x.p[0], add(x.p[1], x.p[2])), add(y.p[0], add(y.p[1], y.p[2])));
        if (dot(d, d) < 3e-5f && dot(unit(face_way(&io->mesh, a)), unit(face_way(&io->mesh, b))) < -.9f) pair.p[a] = pair.p[b] = 1;
    }
    Turning q = {&io->mesh, at, many, &open, &pair};
    share(many, 1, threads, turned_some, &q);
    size_t some = 0;
    for (size_t f = 0; f < n; f++) some += open.p[f];
    if (some) { with_backs(m, io, open); guise_onto_normals(m, &io->mesh, guise_is(look) == GUISE_RETRO ? 75.f : 0.f); }
    mem_close(&own);
}
/// Closed pieces that face inward turned over: shade, lines and new forms all go by which side is out.
static bool outward(Mem *m, const Guised *g, Mesh *out) {
    if (g->hangs.n) return false;
    Ids piece = {0};
    const size_t n = faces_of(&g->mesh), many = guise_form_pieces(m, &g->mesh, &piece);
    V3s mid = {0}, way = {0};
    Floats area = {0};
    Reals room = {0};
    SIZED(m, mid, many); SIZED(m, way, many); SIZED(m, area, many); SIZED(m, room, many);
    FILL(mid, v3(0.f, 0.f, 0.f)); FILL(way, v3(0.f, 0.f, 0.f)); FILL(area, 0.f); FILL(room, 0.);
    for (uint32_t f = 0; f < n; f++) {
        const uint32_t p = AT(piece, f);
        const Tri3 t = guise_tone_tri(&g->mesh, f);
        const V3 w = face_way(&g->mesh, f);
        AT(mid, p) = add(AT(mid, p), mul(add(add(t.p[0], t.p[1]), t.p[2]), len(w) / 3.f));
        AT(way, p) = add(AT(way, p), w);
        AT(area, p) += len(w);
    }
    for (uint32_t f = 0; f < n; f++) { const uint32_t p = AT(piece, f); const Tri3 t = guise_tone_tri(&g->mesh, f); AT(room, p) += (double)dot(face_way(&g->mesh, f), sub(t.p[0], mul(AT(mid, p), 1.f / mostf(AT(area, p), 1e-20f)))); }
    Flags in = {0}, rest = {0};
    SIZED(m, in, n); SIZED(m, rest, n);
    bool any = false;
    for (size_t f = 0; f < n; f++) { const uint32_t p = AT(piece, f); in.p[f] = AT(room, p) < 0. && len(AT(way, p)) < .02f * AT(area, p); rest.p[f] = !in.p[f]; any |= in.p[f]; }
    if (!any) return false;
    *out = mesh_keep(m, &g->mesh, rest);
    Mesh turned_ = mesh_keep(m, &g->mesh, in);
    mesh_flip(m, &turned_);
    mesh_add(m, out, &turned_);
    return true;
}
const char *guise_onto(Mem *m, const RGuise *look, const Guised *g, float share_, const GuiseHelp *help, unsigned threads, Guised *out) {
    const GuiseIs is = guise_is(look);
    Mem own;
    mem_open(&own);
    Guised now = *g;
    if (outward(&own, g, &now.mesh)) g = &now;
    Skin s = guise_tone_skin(&own, g, help, true, threads);
    const Hues h = guise_hue_all(look);
    Box3 box;
    const char *why = NULL;
    *out = (Guised){.name = g->name, .joints = g->joints, .parents = g->parents, .stiff = g->stiff, .fine = g->fine};
    if (!mesh_box(&g->mesh, &box) || !faces_of(&g->mesh)) { mem_close(&own); return "there is nothing of it to give a look"; }
    const float large = len(sub(box.hi, box.lo));
    const bool body = g->hangs.n > 0;
    if (is == GUISE_VOXEL) why = guise_voxel(m, look, g, &s, &h, share_, threads, out);
    else if (is == GUISE_LOWPOLY || is == GUISE_PAPER || is == GUISE_RETRO || (is == GUISE_CLAY && !body)) {
        Mesh form = {0};
        PUSH(m, form.from, 0);
        const float many = budget(g, large, look->detail) * share_;
        if (is == GUISE_CLAY) {
            const float cell = mostf(look->cell > 0. ? (float)look->cell : large / (large > 3.f ? 190.f : 130.f), .0015f);
            why = guise_form_clay(m, &s, cell, cell * 2.6f, (size_t)(5200.f * withinf(sqrtf(large), .6f, 3.5f) * (float)look->detail * share_), cell * .35f, (uint32_t)look->seed + 1, threads, &form);
            if (!why && faces_of(&form)) slotted(m, &s, &form);
        } else why = guise_form_low(m, &s, is == GUISE_PAPER ? many * 1.4f : many, body ? .01f : large * (is == GUISE_RETRO ? .03f : .022f), 0.f, threads, &form);
        if (!why) {
            if (!body && !form.from.n) PUSH(m, form.from, 0);
            also(m, &s, true, 0, is == GUISE_CLAY ? 2 : 1, is == GUISE_CLAY ? .16f : .30f, &form);
            if (!body) guise_leaf_fewer(m, &form, 1400);
            out->mesh = form;
            if (!faces_of(&form)) why = "nothing is left of it in this look";
        }
        if (!why) {
            guise_onto_normals(m, &out->mesh, is == GUISE_CLAY ? 75.f : is == GUISE_RETRO ? 40.f : 0.f);
            guise_onto_hangs(m, g, &s, out, threads);
            Floats deep = {0};
            if (body) guise_form_covered(&own, &s, &out->mesh, threads, &deep);
            bool tint = false;
            for (size_t i = 0; i < g->sheets.n; i++) tint |= g->sheets.p[i].tint;
            if (is == GUISE_LOWPOLY) guise_onto_swatches(m, look, g, &s, &h, out, threads); else if (tint) (is == GUISE_RETRO ? guise_onto_pixels : guise_onto_cards)(m, look, g, &s, &h, out, threads); else guise_onto_pictures(m, look, g, &s, &h, out, threads);
            // A crowd's material is drawn on both its sides, but for the palette, and from afar nobody looks up a sleeve.
            if (body) { lining(&out->mesh, deep); if (!tint || (is == GUISE_LOWPOLY && share_ > .3f)) backed(m, out); guise_onto_normals(m, &out->mesh, is == GUISE_RETRO ? 75.f : 0.f); }
        }
    } else {
        *out = copied(m, g);
        if (is == GUISE_TOON && slots_of(&s, SLOT_LEAF)) {
            // Leaves drawn one by one would be a scribble: a crown is a few round lumps with a line round them.
            Flags keep = {0};
            SIZED(&own, keep, faces_of(&g->mesh));
            for (uint32_t f = 0; f < keep.n; f++) keep.p[f] = AT(s.slots, guise_tone_slot(&s, f)).is != SLOT_LEAF;
            Mesh of = mesh_keep(m, &out->mesh, keep), lumps;
            guise_leaf_clumps(m, &s, 0, 3, .20f, &lumps);
            guise_leaf_fewer(m, &lumps, 3000);
            guise_onto_normals(m, &lumps, 80.f);
            mesh_add(m, &of, &lumps);
            out->mesh = of;
            now.mesh = of;
            s = guise_tone_skin(&own, &now, help, false, threads);
            g = &now;
        }
        if (is == GUISE_CLAY) {
            Mesh of = out->mesh;
            GuiseWords mats = {0};
            out->mats = mats; out->worn = (RStuffs){0};
            out->mesh = of;
            guise_onto_pictures(m, look, g, &s, &h, out, threads);
        } else guise_paint_over(m, look, g, &s, &h, out, threads);
        unused(m, out);
        const Layer *leafy = mesh_layer(&out->mesh, "normal");
        if (leafy && slots_of(&s, SLOT_LEAF)) guise_leaf_round(m, &s, &out->mesh);
    }
    if (why) why = guise_say(m, "%s", why);
    mem_close(&own);
    return why;
}
