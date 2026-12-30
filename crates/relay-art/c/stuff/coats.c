#include "stuff/asks.h"
#include "stuff/own.h"
#include "stuff/scans.h"
#include "paint/shore.h"
#include "call/call.h"

static const char *word_of(Mem *m, Text t) { size_t cap = 0; char *p = mem_grow(m, NULL, &cap, t.n + 1, 1); copy(p, t.p, t.n); return p; }
static void *room(Mem *m, size_t bytes) { size_t cap = 0; return mem_grow(m, NULL, &cap, 1, bytes); }
#define NEW(m, T, ...) ({ T *new_ = room(m, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })
static Field *kept(Mem *m, Field f) { Field *p = room(m, sizeof *p); *p = f; return p; }

PaintWay stuff_way(Mem *m, const RLines *of) {
    PaintWay out = {{0}};
    for (size_t i = 0; i < of->a.n; i++) {
        Strand one = {0};
        for (size_t k = 0; k < of->a.p[i].n; k++) {
            const RLineOn *p = &of->a.p[i].p[k];
            PUSH(m, one, p->is == LINE_ON_SEEN ? (On){.seen = true, .at = p->seen.from, .dir = p->seen.to, .px = p->seen.px} : p->is == LINE_ON_OUT ? (On){.out = true, .at = p->out.a, .dir = p->out.b} : (On){.at = p->near});
        }
        PUSH(m, out.of, one);
    }
    return out;
}

static Pattern pattern(const RPattern *p) {
    return (Pattern){.kind = (PatternKind)p->kind, .size = p->size, .stretch = {p->stretch.c[0], p->stretch.c[1], p->stretch.c[2]}, .octaves = p->octaves, .rough = p->rough, .warp = p->warp, .seed = p->seed,
        .share = p->share, .wide = p->wide, .shift = p->shift, .fine = p->fine, .boards = p->boards, .laid = (Lie)p->laid,
        .way = p->way.is ? p->way.v : (D3){{0., 0., 0.}}};
}
_Static_assert((int)PATTERN_KIND_SMOOTH == (int)P_SMOOTH && (int)PATTERN_KIND_WOOD == (int)P_WOOD && (int)PATTERN_KIND_BRICKS == (int)P_BRICKS && (int)PATTERN_KIND_JOINT == (int)P_JOINT && (int)PATTERN_KIND_VEINS == (int)P_VEINS && (int)PATTERN_KIND_PITS == (int)P_PITS
    && (int)RLIE_MODEL == (int)LIE_MODEL && (int)RLIE_COMBED == (int)LIE_COMBED && (int)RLIE_ROUND == (int)LIE_ROUND && (int)FIELD_HOW_ADD == (int)ADD && (int)FIELD_HOW_MAX == (int)MAX && (int)LINE_IS_OFF == (int)LINE_OFF && (int)LINE_IS_ALONG == (int)LINE_ALONG
    && (int)ORN_IS_MASK == (int)GILD_MASK && (int)ORN_IS_CREST == (int)GILD_CREST && (int)ORN_IS_OFF == (int)GILD_OFF && (int)ORN_IS_GROUND == (int)GILD_GROUND && (int)SEWN_KIND_HEM == (int)SEWN_HEM && (int)SEWN_KIND_EDGE == (int)SEWN_EDGE
    && (int)SCAN_IS_HEIGHT == (int)SCAN_HEIGHT && (int)SCAN_IS_ROUGH == (int)SCAN_ROUGH, "the words of a recipe are in another order than what they are painted by");

static Field above(const What *what, uint32_t dear) { return paint_above(what, dear); }
static Field stamp(Mem *m, const RFieldStamp *s) {
    Stamp *t = NEW(m, Stamp, {.at = s->at, .up = s->up, .has = s->dir.is, .size = s->size, .ring = s->ring, .soft = s->soft, .deep = s->deep});
    if (s->dir.is) t->dir = s->dir.v;
    if (s->out.is) { t->rayed = true; t->out = s->out.v; }
    for (size_t i = 0; i < s->loops.n; i++) PUSH(m, t->loops, s->loops.p[i]);
    return (Field){.is = F_STAMP, .stamp = t};
}
static Field sewn(Mem *m, const RFieldSewn *s, const char *said) {
    SewnAsk a = {.what = {STUFF_SEWN, said}, .kind = (SewnKind)s->kind};
    switch (s->is_.is) {
        case SEWN_IS_CLOTH: a.is = SEWN_CLOTH; break;
        case SEWN_IS_OFF: a.is = SEWN_OFF; break;
        case SEWN_IS_IN: a.is = SEWN_IN; break;
        case SEWN_IS_THREAD: a.is = SEWN_THREAD; a.by = s->is_.thread.by; a.length = s->is_.thread.long_; a.gap = s->is_.thread.gap; a.wide = s->is_.thread.wide; break;
        case SEWN_IS_PUCKER: a.is = SEWN_PUCKER; a.size = s->is_.pucker.size; a.by = s->is_.pucker.by; break;
        default: give_up("a seam asked for what it has not");
    }
    return above(&NEW(m, SewnAsk, a)->what, 12);
}
static Field ornament(Mem *m, const RFieldOrnament *o, const char *said, const StuffKit *kit) {
    OrnAsk a = {.what = {STUFF_ORNAMENT, said}, .kit = kit, .of = o->of, .is = (GildIs)o->is_, .set = word_of(m, call_json_text(m, recipe_way_ROrnSet(), o->of))};
    if (o->of->place.is == ORN_PLACE_ALONG) { PaintWay w = stuff_way(m, &o->of->place.along); a.along = NEW(m, PaintWay, w); }
    return above(&NEW(m, OrnAsk, a)->what, 12);
}
static const Field *may(Mem *m, const RField *of, const StuffKit *kit) { return of && !(of->is == FIELD_OWN && own_lacks(kit->owns, &of->own.of, of->own.is_)) ? kept(m, stuff_field(m, of, kit)) : NULL; }

/// What is said of a file, and the file's own sum: another by that name is painted anew.
static const char *keyed(Mem *m, const char *said, const char *path, const StuffKit *kit) {
    char key[17] = "";
    if (kit->adopts) adopt_key(kit->adopts, path, key);
    const size_t n = strlen(said), k = strlen(key);
    char *o = room(m, n + k + 1);
    copy(o, said, n); copy(o + n, key, k + 1);
    return o;
}

static Field own_field(Mem *m, const RFieldOwn *of, const char *said, const StuffKit *kit) {
    OwnAsk a = {.what = {STUFF_OWN, NULL}, .of = NEW(m, ROwnPaint, of->of), .is = of->is_};
    char key[17] = "";
    a.file = own_find(kit->owns, &of->of, key, &a.why);
    const size_t n = strlen(said);
    char *o = room(m, n + 17);
    copy(o, said, n); copy(o + n, key, 17);
    a.what.said = o;
    return above(&NEW(m, OwnAsk, a)->what, 12);
}

/// Whether it is how far an edge is: a step of that is no finer than the pixels, or they are seen along it.
static bool by_metres(const RField *f) {
    while (f->is == FIELD_OP && (f->op.how == FIELD_HOW_ADD || f->op.how == FIELD_HOW_SUB) && f->op.of.n) f = &f->op.of.p[0];
    return f->is == FIELD_MARGIN;
}
/// A recipe is refused what cannot be asked where no pixel is yet; one that came another way goes without it.
static const Field *there(Mem *m, const RField *f, const StuffKit *kit) { return f && call_known_there(f) ? may(m, f, kit) : NULL; }
static Field strokes(Mem *m, const RStrokes *of, RStrokesIs is, const RPaintStrokes *paint_, const char *said, const StuffKit *kit) {
    StrokesAsk a = {.what = {STUFF_STROKES, said}, .of = of, .is = is, .set = word_of(m, call_json_text(m, recipe_way_RStrokes(), of)), .on = there(m, of->on, kit), .tone = there(m, of->tone, kit), .paint = paint_};
    if (of->along.a.n) { PaintWay w = stuff_way(m, &of->along); a.along = NEW(m, PaintWay, w); }
    Field all = above(&NEW(m, StrokesAsk, a)->what, 12);
    // As marks have theirs: what they are asked by is looked through with all other fields.
    if (a.on) PUSH(m, all.of, *a.on);
    if (a.tone) PUSH(m, all.of, *a.tone);
    return all;
}

Field stuff_field(Mem *m, const RField *f, const StuffKit *kit) {
#define SAID word_of(m, call_json_text(m, recipe_way_RField(), f))
#define ONE_IN(of_) Fields in = {0}; Field one = stuff_field(m, of_, kit); PUSH(m, in, one)
    switch (f->is) {
        case FIELD_NUM: return field_num(f->num);
        case FIELD_NOISE: return (Field){.is = F_NOISE, .noise = pattern(&f->noise)};
        case FIELD_AO: return (Field){.is = F_AO, .a = f->ao};
        case FIELD_EDGE: return (Field){.is = F_EDGE, .a = f->edge};
        case FIELD_CAVITY: return (Field){.is = F_CAVITY, .a = f->cavity};
        case FIELD_THIN: return (Field){.is = F_THIN, .a = f->thin};
        case FIELD_PROUD: return (Field){.is = F_PROUD, .a = f->proud};
        case FIELD_BESIDE: return (Field){.is = F_BESIDE, .a = f->beside.r, .mats = f->beside.of};
        case FIELD_RIM: return rim_field(m, f->rim, false);
        case FIELD_CREASE: return rim_field(m, f->crease, true);
        case FIELD_RAISED: return (Field){.is = F_RAISED, .a = f->raised.wide, .b = f->raised.by};
        case FIELD_SUNK: return (Field){.is = F_SUNK, .a = f->sunk.wide, .b = f->sunk.by};
        case FIELD_AXIS: return (Field){.is = F_AXIS, .k = f->axis};
        case FIELD_FLAT: return (Field){.is = F_FLAT, .k = f->flat};
        case FIELD_FACING: return (Field){.is = F_FACING, .p = f->facing};
        case FIELD_TOWARD: return (Field){.is = F_TOWARD, .p = f->toward.a, .q = f->toward.b};
        case FIELD_THERE: return (Field){.is = F_THERE, .k = f->there.k, .p = f->there.at, .q = f->there.rot};
        case FIELD_BALL: return (Field){.is = F_BALL, .p = f->ball.at, .q = f->ball.r};
        case FIELD_ROOM: return (Field){.is = F_ROOM, .p = f->room.a, .q = f->room.b};
        case FIELD_LINE: { PaintWay w = stuff_way(m, &f->line.points); return (Field){.is = F_LINE, .k = f->line.is_, .line = NEW(m, PaintWay, w)}; }
        case FIELD_STITCH: { PaintWay w = stuff_way(m, &f->stitch.points); return (Field){.is = F_STITCH, .line = NEW(m, PaintWay, w), .stitch = {.length = f->stitch.long_, .gap = f->stitch.gap, .wide = f->stitch.wide, .off = f->stitch.off}}; }
        case FIELD_FACE: return above(&NEW(m, FaceAsk, {.what = {STUFF_FACE, SAID}, .kit = kit, .of = f->face.of, .is = (RFaceIs)f->face.is_})->what, 12);
        case FIELD_HAIRS: return above(&NEW(m, HairsAsk, {.what = {STUFF_HAIRS, SAID}, .kit = kit, .of = f->hairs.of, .much = (float)f->hairs.much, .length = (float)f->hairs.long_, .seed = f->hairs.seed})->what, 12);
        case FIELD_VISAGE: return above(&NEW(m, VisageAsk, {.what = {STUFF_VISAGE, SAID}, .kit = kit, .of = f->visage})->what, 12);
        case FIELD_HIDE: return above(&NEW(m, HideAsk, {.what = {STUFF_HIDE, SAID}, .kit = kit, .of = f->hide.of, .is = f->hide.is_})->what, 12);
        case FIELD_PELT: return above(&NEW(m, PeltAsk, {.what = {STUFF_PELT, SAID}, .kit = kit, .of = &f->pelt.of, .is = f->pelt.is_, .beast = word_of(m, call_json_text(m, recipe_way_RBeast(), &f->pelt.of))})->what, 12);
        case FIELD_PLUME: {
            RFieldPlume one = f->plume;
            one.is_ = PLUME_IS_TONE;
            const RField all = {.is = FIELD_PLUME, .plume = one};
            return above(&NEW(m, PlumeAsk, {.what = {STUFF_PLUME, SAID}, .kit = kit, .of = &f->plume, .bird = word_of(m, call_json_text(m, recipe_way_RField(), &all))})->what, 12);
        }
        case FIELD_UNDER: return above(&NEW(m, UnderAsk, {.what = {STUFF_UNDER, SAID}, .kit = kit, .of = f->under.of})->what, 1);
        case FIELD_NEAR: return (Field){.is = F_NEAR, .points = f->near.points, .a = f->near.r};
        case FIELD_STAMP: return stamp(m, &f->stamp);
        case FIELD_ORNAMENT: return ornament(m, &f->ornament, SAID, kit);
        case FIELD_SEWN: return sewn(m, &f->sewn, SAID);
        case FIELD_PART: return (Field){.is = F_PART};
        case FIELD_SCAN: return above(&NEW(m, ScanAsk, {.what = {STUFF_SCAN, SAID}, .kit = kit, .number = scan_number(word_of(m, f->scan.of)), .scale = f->scan.scale, .is = (ScanIs)f->scan.is_})->what, 1);
        case FIELD_TALL: return (Field){.is = F_TALL};
        case FIELD_MARK: return field_mark(word_of(m, f->mark));
        case FIELD_OP: {
            Field all = {.is = F_OP, .k = (How)f->op.how};
            for (size_t i = 0; i < f->op.of.n; i++) { Field one = stuff_field(m, &f->op.of.p[i], kit); PUSH(m, all.of, one); }
            return all;
        }
        case FIELD_STEP: { Field o = field_step(m, stuff_field(m, f->step.of, kit), f->step.a, f->step.b); o.k = by_metres(f->step.of); return o; }
        case FIELD_PIXEL: return (Field){.is = F_PIXEL, .a = f->pixel};
        case FIELD_CURVE: return field_curve(m, stuff_field(m, f->curve.of, kit), f->curve.points);
        case FIELD_WAVE: { ONE_IN(f->wave.of); return (Field){.is = F_WAVE, .a = f->wave.period, .of = in}; }
        case FIELD_POW: return field_pow(m, stuff_field(m, f->pow.of, kit), f->pow.by);
        case FIELD_MARGIN: {
            Field o = above(&NEW(m, MarginAsk, {.what = {WHAT_MARGIN, SAID}, .reach = f->margin.reach})->what, 1);
            const Field in = stuff_field(m, f->margin.of, kit);
            PUSH(m, o.of, in);
            return o;
        }
        case FIELD_RUNS: {
            RunsAsk *a = NEW(m, RunsAsk, {.what = {WHAT_RUNS, SAID}, .length = f->runs.long_, .wide = f->runs.wide, .share = f->runs.share, .seed = f->runs.seed});
            if (f->runs.at.n) { RLines l = {0}; PUSH(m, l.a, f->runs.at); a->at = stuff_way(m, &l).of.p[0]; }
            Field o = above(&a->what, 1);
            if (f->runs.of) { const Field in = stuff_field(m, f->runs.of, kit); PUSH(m, o.of, in); }
            return o;
        }
        case FIELD_PUNCH: {
            PunchAsk a = {.what = {STUFF_PUNCH, SAID}, .of = f->punch.of, .is = f->punch.is_, .set = word_of(m, call_json_text(m, recipe_way_RPunches(), f->punch.of)), .on = may(m, f->punch.of->on, kit)};
            if (f->punch.of->along.a.n) { PaintWay w = stuff_way(m, &f->punch.of->along); a.along = NEW(m, PaintWay, w); }
            Field all = above(&NEW(m, PunchAsk, a)->what, 12);
            // Where they lie is found as all other fields are, by those who look through a field for what is in it.
            if (a.on) PUSH(m, all.of, *a.on);
            return all;
        }
        case FIELD_STROKES: return strokes(m, f->strokes.of, f->strokes.is_, NULL, SAID, kit);
        case FIELD_BETWEEN: return above(&NEW(m, BetweenAsk, {.what = {STUFF_BETWEEN, SAID}, .at = &f->between.at, .of = f->between.is_.p, .many = f->between.is_.n, .each = 1, .sharp = f->between.sharp})->what, 1);
        case FIELD_JOINT: return above(&NEW(m, JointAsk, {.what = {STUFF_JOINT, SAID}, .r = f->joint})->what, 12);
        case FIELD_OWN: return own_field(m, &f->own, SAID, kit);
        case FIELD_SEEN: return above(&NEW(m, SeenAsk, {.what = {STUFF_SEEN, SAID}, .of = &f->seen})->what, 12);
        case FIELD_SERPENT: return above(&NEW(m, SerpentAsk, {.what = {STUFF_SERPENT, SAID}, .lore = serpent_lore(m, &f->serpent.of), .whose = word_of(m, call_json_text(m, recipe_way_RSerpents(), &f->serpent.of)), .is = f->serpent.is_, .drawn = f->serpent.drawn})->what, 12);
        case FIELD_ADOPT: {
            const char *path = word_of(m, f->adopt.of);
            const bool near = f->adopt.is_ == ADOPT_IS_NEAR;
            return above(&NEW(m, AdoptedAsk, {.what = {STUFF_ADOPT, keyed(m, SAID, path, kit)}, .kit = kit, .path = path, .is = f->adopt.is_, .to = {near, f->adopt.to}, .by = (float)f->adopt.by, .laid = f->adopt.laid})->what, 12);
        }
        case FIELD_SCALES: return above(&NEW(m, ScalesAsk, {.what = {STUFF_SCALES, SAID}, .of = f->scales})->what, 1);
        case FIELD_PRINT: return above(&NEW(m, PrintAsk, {.what = {STUFF_PRINT, word_of(m, call_json_text(m, recipe_way_RPrint(), &f->print))}, .kit = kit, .of = &f->print})->what, 1);
        case FIELD_GLOBE: return above(&NEW(m, GlobeAsk, {.what = {STUFF_GLOBE, SAID}, .of = &f->globe.of, .is = f->globe.is_})->what, 1);
        default: give_up("a field of a kind there is not");
    }
}

static Paint paint(Mem *m, const RPaint *p, const StuffKit *kit) {
    // What the maker's own paint has nothing of stays as what is under it has it.
    if (!p || (p->is == PAINT_OWN && own_lacks(kit->owns, &p->own, OWN_IS_COLOR))) return (Paint){.is = PAINT_NONE};
    switch (p->is) {
        case RPAINT_ONE: return (Paint){.is = PAINT_ONE, .one = p->one};
        case RPAINT_RAMP: return (Paint){.is = PAINT_RAMP, .field = stuff_field(m, &p->ramp.a, kit), .colours = p->ramp.b};
        case RPAINT_ADOPT: {
            const RPaintAdopt *a = &p->adopt;
            const char *path = word_of(m, a->of);
            return (Paint){.is = PAINT_SCAN, .scan = NEW(m, AdoptedAsk, {.what = {STUFF_ADOPT, keyed(m, word_of(m, call_json_text(m, recipe_way_RPaint(), p)), path, kit)}, .kit = kit, .path = path, .by = (float)a->by, .flat = (float)a->flat, .swap = a->swap, .glow = a->glow, .color = true, .laid = a->laid})};
        }
        case PAINT_OWN: return (Paint){.is = PAINT_SCAN, .scan = own_field(m, &(RFieldOwn){p->own, OWN_IS_COLOR}, word_of(m, call_json_text(m, recipe_way_RPaint(), p)), kit).what};
        case RPAINT_PRINT: return (Paint){.is = PAINT_SCAN, .scan = NEW(m, PrintAsk, {.what = {STUFF_PRINT, word_of(m, call_json_text(m, recipe_way_RPrint(), &p->print))}, .kit = kit, .of = &p->print, .color = true})};
        case PAINT_GLOBE: return (Paint){.is = PAINT_SCAN, .scan = NEW(m, GlobeAsk, {.what = {STUFF_GLOBE, word_of(m, call_json_text(m, recipe_way_RPaint(), p))}, .of = &p->globe})};
        case PAINT_STROKES: return (Paint){.is = PAINT_SCAN, .scan = strokes(m, p->strokes.of, STROKES_IS_PAINT, &p->strokes, word_of(m, call_json_text(m, recipe_way_RPaint(), p)), kit).what};
        case PAINT_BETWEEN: return (Paint){.is = PAINT_SCAN, .scan = NEW(m, BetweenAsk, {.what = {STUFF_BETWEEN, word_of(m, call_json_text(m, recipe_way_RPaint(), p))}, .at = &p->between.at, .of = p->between.is_.n ? p->between.is_.p->c : NULL, .many = p->between.is_.n, .each = 3, .sharp = p->between.sharp})};
        default: break;
    }
    const RPaintScan *s = &p->scan;
    ScanAsk a = {.what = {STUFF_SCAN, word_of(m, call_json_text(m, recipe_way_RPaint(), p))}, .kit = kit, .number = scan_number(word_of(m, s->of)), .scale = s->scale, .tint = {.has = s->tint.to.is, .grows = s->tint.earth.is}};
    if (a.tint.has) a.tint.to = s->tint.to.v;
    if (a.tint.grows) a.tint.earth = s->tint.earth.v;
    return (Paint){.is = PAINT_SCAN, .scan = NEW(m, ScanAsk, a)};
}
Coats stuff_coats(Mem *m, const RLayers *of, const StuffKit *kit) {
    Coats out = {0};
    for (size_t i = 0; i < of->n; i++) {
        const RLayer *l = &of->p[i];
        Coat c = {.level = l->level, .fill = l->fill, .wet = l->wet, .multiply = l->multiply};
        c.color = paint(m, l->color, kit);
        c.glow = paint(m, l->glow, kit);
        c.rough = may(m, l->rough, kit);
        c.metal = may(m, l->metal, kit);
        c.height = may(m, l->height, kit);
        c.mask = may(m, l->mask, kit);
        c.alpha = may(m, l->alpha, kit);
        c.clear = may(m, l->clear, kit);
        if (l->grain.is) { c.grain = l->grain.v.a; c.grain_scale = l->grain.v.b; }
        if (l->like.is) c.like = word_of(m, l->like.v);
        if (l->lean) {
            Field *three = room(m, 3 * sizeof *three);
            for (int k = 0; k < 3; k++) three[k] = stuff_field(m, &l->lean->c[k], kit);
            c.lean = three;
        }
        PUSH(m, out, c);
    }
    return out;
}
