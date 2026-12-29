// A figure in a look: between the words of c/rig and those of c/look. What it hangs on, how its face moves and what its clips do stay as they were.
#include "look/body.h"
#include "look/guise.h"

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
static void guised(Mem *m, const RFigureRecipe *r, Figure *f, const FigMaps *maps, const RStuffs *worn, Guised *g) {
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
    if (guise_is(r->look) == GUISE_VOXEL) stiffened(m, f, (float)r->look->cell * .5f, &g->stiff);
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
bool guise_body(Mem *m, const RFigureRecipe *r, const FigAsk *ask, FigMade *made, const char **why) {
    const RGuise *look = r->look;
    const GuiseIs is = guise_is(look);
    if (is == GUISE_REAL) return true;
    const GuiseHelp help = {ask->stuffs, guise_tint};
    Figure *f = &made->figure;
    Guised g, o;
    guised(m, r, f, &made->maps, &made->worn, &g);
    if (r->beast) guise_shorn(m, &g);
    *why = guise_onto(m, look, &g, 1.f, &help, ask->threads, &o);
    if (*why) { *why = rig_words(m, "look(%.*s): %s", (int)look->kind.n, look->kind.p, *why); return false; }
    if (made->figure.grooms.n && g.threads.n && is != GUISE_PAINTED && is != GUISE_TOON && is != GUISE_RETRO) PUSH(m, f->notes, "its strands of hair have no place in this look and are left away: hair(solid=True) stays");
    // Farther away: made anew where the look is a form of its own, else what it is with less of it.
    const size_t many = made->many;
    Figure *lods = made->lods;
    const double all = (double)faces_of(&f->mesh);
    Floats share_ = {0};
    for (size_t i = 0; i < many; i++) PUSH(m, share_, (float)(r->done && i < r->done->lods.n ? r->done->lods.p[i] : (double)faces_of(&lods[i].mesh) / most(all, 1.)));
    const Figure was = *f;
    Figure bare = was;
    back(m, &o, &bare);
    if (is == GUISE_LOWPOLY || is == GUISE_PAPER || is == GUISE_RETRO) {
        enum { MOST = 12 }; V3s at[MOST]; size_t n = 0;
        for (size_t i = 0; i < f->clips.n && n < MOST; i++) {
            const Poses *all_ = &f->clips.p[i].frames;
            const size_t want = f->clips.n > 4 ? 2 : 4;
            for (size_t k = 0; k < want && all_->n && n < MOST; k++) SPOT(at, n++) = rig_posed(m, &bare, AT(*all_, all_->n * k / want), (Floats){0}, ask->threads);
        }
        guise_turned(m, look, &o, at, n, ask->threads);
        back(m, &o, &bare);
    }
    for (size_t i = 0; i < many; i++) {
        Guised far; Figure low = was;
        if (guise_swatched(is)) {
            if (guise_onto(m, look, &g, withinf(share_.p[i] * 1.3f, .02f, .8f), &help, ask->threads, &far)) far = o;
        } else {
            const size_t tris = place((double)faces_of(&bare.mesh) * (double)share_.p[i]);
            Figure less;
            if (!fig_fewer(m, &bare, bare.clips, tris > 200 ? tris : 200, ask->threads, &less, why)) return false;
            guised(m, r, &less, &(FigMaps){0}, &o.worn, &far);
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
    made->px = o.sheets.n ? o.sheets.p[0].size : 0;
    return true;
}
