// A figure in a look: between the words of c/rig and those of c/look. What it hangs on, how its face moves and what its clips do stay as they were.
#include "look/body.h"
#include "look/guise.h"
#include "fig/copy.h"

_Static_assert((int)GUISE_HANGS == (int)HANGS, "a point hangs on as many bones here as there");

/// Which bones a stiff body has as one: those with enough skin of their own to be a block that is told from the next. A finger is its hand's.
static void stiffened(Mem *m, const Figure *f, float cell, Ids *out) {
    const size_t n = f->joints.n;
    Floats by = {0}; V3s lo = {0}, hi = {0};
    SIZED(m, by, n); SIZED(m, lo, n); SIZED(m, hi, n); SIZED(m, *out, n);
    FILL(by, 0.f); FILL(lo, v3(HUGE_VALF, HUGE_VALF, HUGE_VALF)); FILL(hi, v3(-HUGE_VALF, -HUGE_VALF, -HUGE_VALF));
    FILL(*out, 0);
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        const float area = len(face_way(&f->mesh, t));
        for (size_t k = 0; k < 3; k++) {
            const uint32_t v = AT(f->mesh.corners, t * 3 + k);
            const Share *s = &AT(f->skin, v).c[0];
            if (s->by <= .4f || s->bone >= n) continue;
            const V3 p = AT(f->mesh.at, v);
            AT(by, s->bone) += area; AT(lo, s->bone) = lower(AT(lo, s->bone), p); AT(hi, s->bone) = upper(AT(hi, s->bone), p);
        }
    }
    for (size_t i = 0; i < n; i++) {
        const V3 d = sub(hi.p[i], lo.p[i]);
        const float a = mostf(d.c[0], mostf(d.c[1], d.c[2])), c = leastf(d.c[0], leastf(d.c[1], d.c[2]));
        out->p[i] = by.p[i] > 0.f && a > 1.8f * cell && a + c > 2.6f * cell && !strstr(f->joints.p[i].name, "twist") && !strstr(f->joints.p[i].name, "clavicle");
    }
    // A back bends in many places; one of blocks in one, or its slices would show.
    size_t chest = n;
    for (size_t i = 0; i < n; i++) if (strstr(f->joints.p[i].name, "spine") && (chest == n || by.p[i] > by.p[chest])) chest = i;
    for (size_t i = 0; i < n; i++) if (strstr(f->joints.p[i].name, "spine") || strstr(f->joints.p[i].name, "neck")) out->p[i] = i == chest;
    if (n) out->p[0] = 1;
}
static void guised(Mem *m, const RGuise *look, Figure *f, const FigMaps *maps, const RStuffs *worn, Guised *g) {
    *g = (Guised){.name = f->name, .mesh = f->mesh};
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, g->mats, f->mats.p[i]);
    for (size_t i = 0; i < worn->n; i++) PUSH(m, g->worn, worn->p[i]);
    static const FigMapIs IS[GUISE_PICS] = {[GUISE_COLOR] = FIG_COLOR, [GUISE_NORMAL] = FIG_NORMAL, [GUISE_ORM] = FIG_ORM, [GUISE_GLOW] = FIG_GLOW};
    for (size_t i = 0; i < maps->n; i++) {
        const FigMap *x = &maps->p[i];
        // Pictures no set was painted for are of strands of hair.
        if (!x->made) PUSH(m, g->threads, x->material);
        GuiseSheet s = {.material = x->material, .size = x->size};
        for (int k = 0; k < GUISE_PICS; k++) s.pic[k] = x->file[IS[k]];
        PUSH(m, g->sheets, s);
    }
    SIZED(m, g->hangs, f->skin.n);
    for (size_t i = 0; i < f->skin.n; i++) for (int k = 0; k < GUISE_HANGS; k++) { g->hangs.p[i].c[k].bone = f->skin.p[i].c[k].bone; g->hangs.p[i].c[k].by = f->skin.p[i].c[k].by; }
    for (size_t i = 0; i < f->morphs.n; i++) { GuiseMoves one = {0}; const MoveList *l = &f->morphs.p[i].moves; for (size_t k = 0; k < l->n; k++) PUSH(m, one, ((GuiseMove){l->p[k].v, l->p[k].by})); PUSH(m, g->morphs, one); }
    const Pose at = rig_stands(m, f);
    for (size_t i = 0; i < f->joints.n; i++) { PUSH(m, g->joints, AT(at, i).t); PUSH(m, g->parents, f->joints.p[i].parent == NO_BONE ? UINT32_MAX : (uint32_t)f->joints.p[i].parent); }
    for (size_t i = 0; i < f->joints.n; i++) { const Joint *j = &f->joints.p[i]; const bool is = strstr(j->name, "head") || strstr(j->name, "hand") || (j->parent != NO_BONE && AT(g->fine, j->parent)); PUSH(m, g->fine, is); }
    if (guise_is(look) == GUISE_VOXEL) stiffened(m, f, (float)look->cell * .5f, &g->stiff);
}
static void back(Mem *m, const Guised *g, Figure *f) {
    f->mesh = g->mesh;
    f->mats = (Words){0};
    for (size_t i = 0; i < g->mats.n; i++) PUSH(m, f->mats, g->mats.p[i]);
    f->skin = (Hangs){0};
    SIZED(m, f->skin, g->hangs.n);
    for (size_t i = 0; i < g->hangs.n; i++) for (int k = 0; k < GUISE_HANGS; k++) f->skin.p[i].c[k] = (Share){g->hangs.p[i].c[k].bone, g->hangs.p[i].c[k].by};
    Morphs all = {0};
    for (size_t i = 0; i < f->morphs.n && i < g->morphs.n; i++) { Morph x = {.name = f->morphs.p[i].name}; const GuiseMoves *l = &g->morphs.p[i]; for (size_t k = 0; k < l->n; k++) PUSH(m, x.moves, ((Move){l->p[k].v, l->p[k].by})); PUSH(m, all, x); }
    f->morphs = all;
    f->look.materials = (Jsons){0};
    f->grooms = (Grooms){0};
    f->fine = (FineParts){0};
}
/// Each pose kept for as long as one of a film shot by hand is; where it stands goes on as smoothly as before.
static void held(Mem *m, Clips *all, double fps) {
    for (size_t i = 0; i < all->n; i++) {
        Clip *c = &all->p[i];
        // Whole frames, or a foot that stands would go now a little farther and now a little less.
        const size_t each = place(round((double)c->fps / fps));
        if (each < 2 || c->frames.n < 2 * each) continue;
        Poses frames = {0}; FloatsList morphs = {0};
        for (size_t k = 0; k < c->frames.n; k++) {
            const size_t from = k - k % each;
            Pose p = {0};
            const Pose *was = &AT(c->frames, from);
            for (size_t j = 0; j < was->n; j++) PUSH(m, p, was->p[j]);
            if (p.n) p.p[0].t = AT(c->frames.p[k], 0).t;
            PUSH(m, frames, p);
            if (c->morphs.n) PUSH(m, morphs, AT(c->morphs, from));
        }
        // The last is the first again of one that goes round.
        if (c->looped) { frames.p[frames.n - 1] = c->frames.p[c->frames.n - 1]; if (morphs.n) morphs.p[morphs.n - 1] = c->morphs.p[c->morphs.n - 1]; }
        c->frames = frames; c->morphs = morphs;
        c->held = (float)each;
    }
}
/// `bare`: what stands in `io`, as a figure.
static void posed_over(Mem *m, const RGuise *look, const Figure *bare, Clips clips, Guised *io, unsigned threads) {
    enum { MOST = 12 }; V3s at[MOST]; size_t n = 0;
    for (size_t i = 0; i < clips.n && n < MOST; i++) {
        const Poses *all_ = &clips.p[i].frames;
        const size_t want = clips.n > 4 ? 2 : 4;
        for (size_t k = 0; k < want && all_->n && n < MOST; k++) SPOT(at, n++) = rig_posed(m, bare, AT(*all_, all_->n * k / want), (Floats){0}, threads);
    }
    guise_turned(m, look, io, at, n, threads);
}
bool guise_body(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigMade *made, const char **why) {
    const RGuise *look = r->look;
    const GuiseIs is = guise_is(look);
    if (is == GUISE_REAL || r->folk) return true;                    // one of a crowd was made in it (guise_crowd)
    const GuiseHelp help = {ask->stuffs, guise_tint};
    Figure *f = &made->figure;
    Guised g, o;
    guised(m, look, f, &made->maps, &made->worn, &g);
    if (r->beast) guise_shorn(m, &g);
    *why = guise_onto(m, look, &g, 1.f, &help, ask->threads, &o);
    if (*why) { *why = rig_words(m, "look(%.*s): %s", (int)look->kind.n, look->kind.p, *why); return false; }
    if (made->figure.grooms.n && g.threads.n && is != GUISE_PAINTED && is != GUISE_TOON && is != GUISE_RETRO) PUSH(m, f->notes, "its strands of hair have no place in this look and are left away: hair(solid=True) stays");
    // Farther away: made anew where the look is a form of its own, else what it is with less of it.
    const size_t many = made->many;
    Figure *lods = made->lods;
    const double all = (double)faces_of(&f->mesh);
    const Figure was = *f;
    Figure bare = was;
    back(m, &o, &bare);
    if (is == GUISE_LOWPOLY || is == GUISE_PAPER || is == GUISE_RETRO) {
        posed_over(m, look, &bare, f->clips, &o, ask->threads);
        back(m, &o, &bare);
    }
    for (size_t i = 0; i < many; i++) {
        Guised far; Figure low = was;
        const float share_ = (float)(r->done && i < r->done->lods.n ? r->done->lods.p[i] : (double)faces_of(&lods[i].mesh) / most(all, 1.));
        if (guise_swatched(is)) {
            if (guise_onto(m, look, &g, withinf(share_ * 1.3f, .02f, .8f), &help, ask->threads, &far)) far = o;
        } else {
            const size_t tris = place((double)faces_of(&bare.mesh) * (double)share_);
            Figure less;
            if (!fig_fewer(m, &bare, bare.clips, tris > 200 ? tris : 200, ask->threads, &less, why)) return false;
            guised(m, look, &less, &(FigMaps){0}, &o.worn, &far);
        }
        guise_dressed(m, look, &far);
        if (!i) guise_inked(m, look, &far, ask->threads);
        back(m, &far, &low);
        low.clips = (Clips){0};
        lods[i] = low;
    }
    guise_dressed(m, look, &o);
    guise_inked(m, look, &o, ask->threads);
    back(m, &o, f);
    f->blocks = is == GUISE_VOXEL;
    f->backs = is == GUISE_LOWPOLY || is == GUISE_PAPER || is == GUISE_RETRO;
    if (guise_held(look) > 0.) held(m, &f->clips, guise_held(look));
    made->worn = (RStuffs){0};
    for (size_t i = 0; i < o.worn.n; i++) PUSH(m, made->worn, o.worn.p[i]);
    // Its pictures are its own now, and none are lent to what is farther off.
    made->lent = NULL;
    FigMaps maps = {0};
    const bool gl = r->texture && r->texture->green == GREEN_GODOT;
    if (o.sheets.n) ask->pictures(ask->of, m, &o.sheets, &made->maps, gl, &maps);
    made->maps = maps;
    made->px = r->texture && o.sheets.n ? o.sheets.p[0].size : 0;
    return true;
}

// ---- one of a crowd
/// A material as a file has it: coloured by the points, or the line round things.
static Json material(Mem *m, const RGuise *look, const char *name, bool ink) {
    const GuiseIs is = guise_is(look);
    JsonOut o = json_out(m, false); Json out; JsonWrong w;
    json_open(&o, '{'); json_key(&o, "name"); json_say(&o, name);
    if (ink) {
        json_key(&o, "pbrMetallicRoughness"); json_open(&o, '{'); json_key(&o, "baseColorFactor"); json_open(&o, '[');
        json_real(&o, .012); json_real(&o, .010); json_real(&o, .014); json_real(&o, 1.);
        json_close(&o, ']'); json_key(&o, "metallicFactor"); json_real(&o, 0.); json_key(&o, "roughnessFactor"); json_real(&o, 1.); json_close(&o, '}');
    } else { json_key(&o, "doubleSided"); json_word(&o, "true"); }
    json_key(&o, "extras"); json_open(&o, '{'); json_key(&o, "relay"); json_open(&o, '{');
    json_key(&o, ink ? "ink" : "tint"); json_word(&o, "true");
    if (!ink && is == GUISE_TOON) { json_key(&o, "bands"); json_whole(&o, look->steps); }
    if (!ink && is == GUISE_RETRO) { json_key(&o, "crisp"); json_word(&o, "true"); }
    json_close(&o, '}'); json_close(&o, '}'); json_close(&o, '}');
    if (!json_read(m, o.to.p, o.to.n, &out, &w)) give_up("a material that was written cannot be read");
    return out;
}
/// The light a painting stands in, laid into the colours of the points: from above and a little from before (paint.c, over_rows).
static void shone(Mem *m, Mesh *io) {
    Layer *color = mesh_layer(io, "color"); const Layer *normal = mesh_layer(io, "normal"); Box3 box; const V3 light = unit(v3(-.25f, -.45f, .86f));
    if (!color || !normal || !mesh_box(io, &box)) return;
    color->data.rgba = COPY_OF(m, color->data.rgba);
    for (size_t c = 0; c < io->corners.n; c++) {
        const float up = (AT(io->at, io->corners.p[c]).c[2] - box.lo.c[2]) / mostf(box.hi.c[2] - box.lo.c[2], 1e-4f), l = (1.f + .10f * dot(AT(normal->data.v3, c), light)) * (.90f + .13f * up), by = l * l * l;       // as light as an eye has it, and three times over as a lamp has it
        Rgba *x = &AT(color->data.rgba, c);
        for (int k = 0; k < 3; k++) x->c[k] = (uint8_t)(withinf((float)x->c[k] * by, 0.f, 255.f) + .5f);
    }
}
/// What lies under something else he wears is left out: cubes of a leg would stand among those of the skirt over it, and be seen where it bends away.
static Figure bared(Mem *m, const Figure *f) {
    const Mesh *g = &f->mesh; const Layer *part = mesh_layer(g, "part"); Mem own; Tri3s all = {0}; Flags keep = {0}; size_t left = 0; const size_t n = faces_of(g); Figure o = *f;
    if (!part || part->data.kind != OF_U32 || !n) return o;
    mem_open(&own);
    for (size_t i = 0; i < n; i++) PUSH(&own, all, ((Tri3){{AT(g->at, AT(g->corners, i * 3)), AT(g->at, AT(g->corners, i * 3 + 1)), AT(g->at, AT(g->corners, i * 3 + 2))}}));
    const Bvh tree = bvh_new(&own, all, 1);
    for (size_t i = 0; i < n; i++) {
        const Tri3 *t = &all.p[i]; const uint32_t me = AT(part->data.u32, i); const V3 w = unit(face_way(g, (uint32_t)i));
        // From a little inside: hair lies on a scalp, and here and there in it. Under a skirt there is more room than under a coat.
        float room = me ? .06f : .35f; V3 p = add(mul(add(add(t->p[0], t->p[1]), t->p[2]), 1.f / 3.f), mul(w, me ? 1e-4f : -.015f)); bool under = false;
        for (int k = 0; k < 8 && room > 0.f && !under; k++) {
            Hit h;
            if (!bvh_ray(&tree, p, w, room, &h)) break;
            const bool away = dot(face_way(g, h.tri), w) > 0.f;
            under = away && AT(part->data.u32, h.tri) != me;
            // Another's inner side: that is an arm beside him, and not what is over it.
            if (!away && me && AT(part->data.u32, h.tri) != me) break;
            p = add(p, mul(w, h.t + 1e-4f)); room -= h.t + 1e-4f;
        }
        PUSH(&own, keep, !under); left += !under;
    }
    if (left && left < n) o = fig_with(m, f, keep);
    mem_close(&own);
    return o;
}
/// Soles of cubes are lower here and higher there than his were: in each frame he stands as high as he did.
static void stood(Mem *m, const Figure *was, Figure *is, unsigned threads) {
    size_t hips = 0;
    while (hips < is->joints.n && strcmp(is->joints.p[hips].name, "pelvis")) hips++;
    if (hips == is->joints.n) return;
    is->clips = COPY_OF(m, is->clips);
    for (size_t i = 0; i < is->clips.n; i++) {
        Clip *c = &is->clips.p[i];
        c->frames = COPY_OF(m, c->frames);
        for (size_t k = 0; k < c->frames.n; k++) {
            Mem own; float low[2] = {HUGE_VALF, HUGE_VALF};
            mem_open(&own);
            for (int q = 0; q < 2; q++) { const V3s at = rig_posed(&own, q ? is : was, c->frames.p[k], (Floats){0}, threads); for (size_t v = 0; v < at.n; v++) SPOT(low, q) = leastf(SPOT(low, q), at.p[v].c[2]); }
            mem_close(&own);
            c->frames.p[k] = COPY_OF(m, c->frames.p[k]);
            AT(c->frames.p[k], hips).t.c[2] += low[0] - low[1];
        }
    }
}
bool guise_crowd(Mem *m, const RGuise *look, const GuiseSheet *sheet, Figure *f, Figure *lods, size_t many, unsigned threads, const char **why) {
    const GuiseIs is = guise_is(look);
    if (guise_crowd_formed(is)) {
        Guised g, o; const Figure was = *f; const double all = (double)faces_of(&f->mesh);
        Figure seen = is == GUISE_VOXEL ? bared(m, f) : *f;
        guised(m, look, &seen, &(FigMaps){0}, &(RStuffs){0}, &g);
        PUSH(m, g.sheets, *sheet);
        const Layer *eyes = mesh_layer(&seen.mesh, "eyes"); Layer *part = mesh_layer(&g.mesh, "part");
        if (eyes && part) { g.mesh.layers = COPY_OF(m, g.mesh.layers); part = mesh_layer(&g.mesh, "part"); part->data.u32 = COPY_OF(m, part->data.u32); for (size_t k = 0; k < eyes->data.u32.n; k++) if (AT(eyes->data.u32, k)) part->data.u32.p[k] = 63; }
        for (size_t i = 0; i <= many; i++) {
            // Cubes are laid anew out of the nearest at each level; what has few faces already is drawn out of one that has fewer.
            if (i && is != GUISE_VOXEL) { GuiseSheets sheets = g.sheets; guised(m, look, &lods[i - 1], &(FigMaps){0}, &(RStuffs){0}, &g); g.sheets = sheets; }
            const float share_ = i ? withinf((float)((double)faces_of(&lods[i - 1].mesh) / most(all, 1.)) * 1.3f, .02f, .8f) : 1.f;
            *why = guise_onto(m, look, &g, share_, NULL, threads, &o);
            if (*why) { *why = rig_words(m, "look(%.*s): %s", (int)look->kind.n, look->kind.p, *why); return false; }
            Figure bare = was;
            back(m, &o, &bare);
            if (!i && is != GUISE_VOXEL) { posed_over(m, look, &bare, f->clips, &o, threads); back(m, &o, &bare); }
            if (is == GUISE_PAPER || is == GUISE_RETRO) for (size_t k = 0; k < bare.mats.n; k++) PUSH(m, bare.look.materials, material(m, look, bare.mats.p[k], false));
            if (!i && is == GUISE_VOXEL) stood(m, &was, &bare, threads);
            bare.blocks = is == GUISE_VOXEL; bare.backs = is != GUISE_VOXEL;
            if (i) { bare.clips = (Clips){0}; lods[i - 1] = bare; } else *f = bare;
        }
    } else {
        for (size_t i = 0; i <= many; i++) {
            Figure *x = i ? &lods[i - 1] : f; const Json own = material(m, look, AT(x->mats, 0), false);
            if (is == GUISE_PAINTED) shone(m, &x->mesh);
            x->look = (Figure){0}.look;
            if (is == GUISE_TOON && i < 2 && look->ink > 0.) {
                Guised g;
                const Clips clips = x->clips;
                guised(m, look, x, &(FigMaps){0}, &(RStuffs){0}, &g);
                guise_inked(m, look, &g, threads);
                back(m, &g, x);
                x->clips = clips;
            }
            PUSH(m, x->look.materials, own);
            for (size_t k = 1; k < x->mats.n; k++) PUSH(m, x->look.materials, material(m, look, x->mats.p[k], true));
        }
    }
    if (guise_held(look) > 0.) held(m, &f->clips, guise_held(look));
    return true;
}
