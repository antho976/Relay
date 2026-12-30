// A recipe's shapes (RShape) as c/solid and c/model know them: the same numbers under the other names. Lists stay the recipe's.
#include "make/in.h"
#include "crack/stuff.h"

typedef struct { Mem *m; const StuffKit *kit; } Walk;
static Shape shape(const Walk *w, const RShape *s);
static const Shape *kept(const Walk *w, const RShape *s) { Shape o = shape(w, s); return NEW(w->m, Shape, o); }
static Shapes many(const Walk *w, const RShapes *l) { Shapes out = {0}; for (size_t i = 0; i < l->n; i++) { Shape o = shape(w, &l->p[i]); PUSH(w->m, out, o); } return out; }
static const struct Field *field(const Walk *w, const RField *f) { if (!f) return NULL; Field o = stuff_field(w->m, f, w->kit); return NEW(w->m, Field, o); }
static Maybe maybe(RRealOpt o) { return (Maybe){o.is, o.is ? o.v : 0.}; }
static Flats flats(const Walk *w, const RD2sList *l) { Flats out = {0}; for (size_t i = 0; i < l->n; i++) PUSH(w->m, out, l->p[i]); return out; }

static void grain(Step *o, RU8Opt g) { o->has_grain = g.is; o->grain = g.is ? g.v : 0; }
static void number(Step *o, RU32Opt n) { o->has_n = n.is; o->n = n.is ? n.v : 0; }
static Step step(const Walk *w, const RStep *s) {
    Step o = {0};
    switch (s->is) {
        case R_STEP_PUSH:
            o.is = STEP_PUSH; o.by = field(w, &s->push.by);
            for (size_t i = 0; i < s->push.marks.n; i++) { const RTextField *k = &s->push.marks.p[i]; StepMark one = {make_word(w->m, k->a), field(w, &k->b)}; PUSH(w->m, o.marks, one); }
            break;
        case R_STEP_MARK: o.is = STEP_MARK; o.name = make_word(w->m, s->mark.name); o.by = field(w, &s->mark.by); break;
        case R_STEP_WORN: o.is = STEP_WORN; o.r = maybe(s->worn.r); o.uneven = s->worn.uneven; o.seed = s->worn.seed; break;
        case R_STEP_CHIPS: o.is = STEP_CHIPS; number(&o, s->chips.n); o.size = maybe(s->chips.size); o.seed = s->chips.seed; break;
        case R_STEP_SNAP: o.is = STEP_SNAP; o.at = s->snap.at; o.way = s->snap.way; o.rough = maybe(s->snap.rough); grain(&o, s->snap.grain); o.seed = s->snap.seed; break;
        case R_STEP_DRIPS: o.is = STEP_DRIPS; number(&o, s->drips.n); o.r = maybe(s->drips.r); o.length = s->drips.long_; o.pool = s->drips.pool; o.seed = s->drips.seed; break;
        case R_STEP_TOOLED: o.is = STEP_TOOLED; o.deep = maybe(s->tooled.deep); o.wide = maybe(s->tooled.wide); o.seed = s->tooled.seed; break;
        case R_STEP_PITS: o.is = STEP_PITS; o.size = maybe(s->pits.size); o.deep = maybe(s->pits.deep); o.share = s->pits.share; o.seed = s->pits.seed; break;
        case R_STEP_CRACKS: o.is = STEP_CRACKS; o.size = maybe(s->cracks.size); o.deep = maybe(s->cracks.deep); o.share = s->cracks.share; grain(&o, s->cracks.grain); o.seed = s->cracks.seed; break;
        case R_STEP_DENTS: o.is = STEP_DENTS; o.size = maybe(s->dents.size); o.deep = maybe(s->dents.deep); o.share = s->dents.share; o.seed = s->dents.seed; break;
        case R_STEP_WEATHER:
            o.is = STEP_WEATHER; o.age = s->weather.age; o.scale = s->weather.scale; grain(&o, s->weather.grain); o.seed = s->weather.seed;
            o.what = recipe_is(s->weather.what, "wood") ? WEATHER_WOOD : recipe_is(s->weather.what, "metal") ? WEATHER_METAL : recipe_is(s->weather.what, "clay") ? WEATHER_CLAY : WEATHER_STONE;
            break;
        case R_STEP_BRUSH: {
            const RStepBrush *b = &s->brush;
            Brush k = {.is = (SculptIs)b->how, .ends = b->ends, .flat = b->flat, .to = narrow(b->to), .eyed = b->eye.is, .has_way = b->way.is, .mirror = b->mirror.n == 2, .r = {(float)b->r.c[0], (float)b->r.c[1]}, .by = (float)b->by, .fall = (float)b->fall, .taper = (float)b->taper,
                .every = (float)b->every, .turn = (float)b->turn, .fine = (float)b->fine, .n = b->n, .times = b->times, .seed = b->seed, .line = b->line, .row = b->row, .where = b->where.n ? field(w, b->where.p) : NULL, .relief = b->relief.n ? field(w, b->relief.p) : NULL, .mark = b->mark.n ? make_word(w->m, b->mark) : NULL};
            for (size_t i = 0; i < b->at.n; i++) PUSH(w->m, k.at, narrow(b->at.p[i]));
            if (k.eyed) k.eye = narrow(b->eye.v);
            if (k.has_way) k.way = unit(narrow(b->way.v));
            if (k.mirror) { k.mirror_at = narrow(b->mirror.p[0]); k.mirror_way = unit(narrow(b->mirror.p[1])); }
            o.is = STEP_BRUSH; o.brush = NEW(w->m, Brush, k);
            break;
        }
        default: give_up("a step of a sculpting of a kind there is not");
    }
    return o;
}

static FaceSide side(const RSide *s) { return (FaceSide){s->is == R_SIDE_WAY ? SIDE_WAY : s->is == R_SIDE_SIDES ? SIDE_SIDES : SIDE_ALL, s->is == R_SIDE_WAY ? s->way : v3(0.f, 0.f, 0.f)}; }
static In box(RD32Opt b) { return b.is ? (In){true, b.v.c[0], b.v.c[1]} : (In){0}; }
static Shape model(const Walk *w, const ROp *o) {
    Op k = {0};
    #define OF(field_) k.of = kept(w, &o->field_.of)
    #define ON(field_) k.on = kept(w, &o->field_.on)
    switch (o->is) {
        case R_OP_COPIES:
            k.is = OP_COPIES; k.many = many(w, &o->copies.of);
            for (size_t i = 0; i < o->copies.at.n; i++) PUSH(w->m, k.copies, (Put){o->copies.at.p[i].a, o->copies.at.p[i].b});
            break;
        case R_OP_SCATTER: {
            const RScatter *s = &o->scatter;
            k.is = OP_SCATTER; ON(scatter); k.many = many(w, &s->of);
            k.scatter = (Scatter){.density = maybe(s->density), .gap = maybe(s->gap), .has_n = s->n.is, .n = s->n.is ? s->n.v : 0, .by = field(w, s->by), .seed = s->seed, .align = s->align, .turn = s->turn, .lean = s->lean,
                .scale = {s->scale.c[0], s->scale.c[1]}, .sink = s->sink, .slope = {s->slope.c[0], s->slope.c[1]}, .overlap = s->overlap};
            break;
        }
        case R_OP_STUDS: k.is = OP_STUDS; OF(studs); ON(studs); k.studs = (Studs){side(&o->studs.side), o->studs.every, o->studs.inset, o->studs.fill, o->studs.corners, box(o->studs.within)}; break;
        case R_OP_SWEEP: {
            const RSweep *s = &o->sweep;
            k.is = OP_SWEEP; k.sweep = (Sweep){.path = s->path, .sections = flats(w, &s->sections), .scale = s->scale, .twist = s->twist, .closed = s->closed, .cap = {s->cap.c[0], s->cap.c[1]}, .has_up = s->up.is};
            if (s->up.is) k.sweep.up = s->up.v;
            break;
        }
        case R_OP_ROPE: k.is = OP_ROPE; k.rope = (Rope){o->rope.path, o->rope.r, o->rope.strands, recipe_is(o->rope.how, "flat") ? ROPE_FLAT : recipe_is(o->rope.how, "round") ? ROPE_ROUND : ROPE_LAID, o->rope.pitch, o->rope.closed, o->rope.seg, o->rope.bound}; break;
        case R_OP_CHAIN: {
            const RChain *s = &o->chain;
            k.is = OP_CHAIN; k.chain = (Chain){s->path, s->wire, {s->link.c[0], s->link.c[1]}, recipe_is(s->how, "round") ? LINK_ROUND : recipe_is(s->how, "square") ? LINK_SQUARE : recipe_is(s->how, "stud") ? LINK_STUD : LINK_OVAL, s->turn, s->closed, s->seg};
            break;
        }
        case R_OP_THREAD: k.is = OP_THREAD; k.thread = (Thread){o->thread.r, o->thread.h, o->thread.pitch, o->thread.deep, o->thread.seg, o->thread.inside}; break;
        case R_OP_LATTICE: k.is = OP_LATTICE; OF(lattice); k.lattice = (Lattice){{o->lattice.n.v[0], o->lattice.n.v[1], o->lattice.n.v[2]}, o->lattice.push}; break;
        case R_OP_FOLLOW: k.is = OP_FOLLOW; OF(follow); k.follow = (Follow){.path = o->follow.path, .axis = o->follow.axis, .closed = o->follow.closed, .has_up = o->follow.up.is, .fit = o->follow.fit}; if (o->follow.up.is) k.follow.up = o->follow.up.v; break;
        case R_OP_WRAP: k.is = OP_WRAP; OF(wrap); ON(wrap); k.wrap = (Wrap){.has_way = o->wrap.way.is, .off = o->wrap.off}; if (o->wrap.way.is) k.wrap.way = o->wrap.way.v; break;
        case R_OP_PANEL: k.is = OP_PANEL; OF(panel); k.panel = (SetIn){side(&o->panel.side), o->panel.inset, o->panel.deep, o->panel.bev, box(o->panel.within)}; break;
        case R_OP_GROOVES: k.is = OP_GROOVES; OF(grooves); k.grooves = (Grooves){o->grooves.axis, o->grooves.at, maybe(o->grooves.every), o->grooves.w, o->grooves.deep}; break;
        case R_OP_GREEBLE: k.is = OP_GREEBLE; ON(greeble); k.greeble = (Greeble){side(&o->greeble.side), o->greeble.size, o->greeble.high, o->greeble.inset, o->greeble.share, o->greeble.seed, box(o->greeble.within)}; break;
        case R_OP_FUSE: k.is = OP_FUSE; k.many = many(w, &o->fuse.of); k.fuse = (Fuse){o->fuse.r, o->fuse.grow, maybe(o->fuse.cell), o->fuse.tris.is, o->fuse.tris.is ? o->fuse.tris.v : 0}; break;
        case R_OP_HALVES: k.is = OP_HALVES; OF(halves); k.halves.axis = o->halves.axis; k.halves.above = o->halves.keep >= 0; break;
        case R_OP_REMESH: k.is = OP_REMESH; OF(remesh); k.remesh.edge = o->remesh.edge; k.remesh.sharp = o->remesh.sharp; break;
        case R_OP_MEND: k.is = OP_MEND; OF(mend); k.mend = (Mend){o->mend.weld, o->mend.loose, o->mend.close}; break;
        case R_OP_FIT: k.is = OP_FIT; OF(fit); k.fit = (Fit){maybe(o->fit.size), maybe(o->fit.height), make_word(w->m, o->fit.pivot), make_word(w->m, o->fit.up)}; break;
        case R_OP_TRIM: k.is = OP_TRIM; OF(trim); k.trim = (Trim){{o->trim.band.c[0], o->trim.band.c[1]}, o->trim.along}; break;
        case R_OP_FLAT: k.is = OP_FLAT; k.of = kept(w, &o->flat); break;
        default: {
            RSolid one = {.is = SOLID_MODEL, .model = (ROp *)(uintptr_t)o}; RShape me = {.is = R_SHAPE_SOLID, .solid = &one};
            k.is = OP_OTHER; k.other = (OpOther){.what = o, .keeps_uv = recipe_uv(&me) == UV_KEPT, .fine = recipe_is_fine(&me), .usual = recipe_usual(&me).is ? recipe_usual(&me).v : 0,
                // What is far finer than a game wants is thinned; the rest grows anew with less on it.
                .levels = (o->is == R_OP_GROWN && o->grown.what.is != GROWN_KIND_ROCK && o->grown.what.is != GROWN_KIND_MASSIF && !(o->grown.what.is == GROWN_KIND_GROUND && o->grown.what.ground->fine)) || (o->is == OP_FISH && o->fish.shoal) || o->is == OP_COMB};
        }
    }
    #undef OF
    #undef ON
    return model_shape(NEW(w->m, Op, k));
}

static const ShapeRows *rows(const Walk *w, const RRows *r) {
    if (!r) return NULL;
    ShapeRows o = {.halves = r->halves, .sharp = r->sharp, .curve = r->curve};
    for (size_t i = 0; i < r->loops.n; i++) { PUSH(w->m, o.at, r->loops.p[i].at); PUSH(w->m, o.r, r->loops.p[i].r); }
    return NEW(w->m, ShapeRows, o);
}
static Shape solid(const Walk *w, const RSolid *s) {
    #define ON(kind, field_, ...) (Shape){.is = kind, .of = kept(w, &s->field_.of), __VA_ARGS__}
    switch (s->is) {
        case SOLID_MIX: { Shapes with = many(w, &s->mix.with); return ON(SHAPE_MIX, mix, .mix = {recipe_is(s->mix.how, "cut") ? MIX_CUT : recipe_is(s->mix.how, "keep") ? MIX_KEEP : MIX_JOIN, with}); }
        case SOLID_MOVED: return ON(SHAPE_MOVED, moved, .moved = s->moved.xf);
        case SOLID_BEVEL: { In b = box(s->bevel.within); return ON(SHAPE_BEVEL, bevel, .bevel = {s->bevel.r, s->bevel.seg, s->bevel.sharp, b.is, b.lo, b.hi}); }
        case SOLID_THICKEN: return ON(SHAPE_THICKEN, thicken, .thicken = s->thicken.t);
        case SOLID_SMOOTH: return ON(SHAPE_SMOOTH, smooth, .smooth = {s->smooth.steps, s->smooth.sharp});
        case SOLID_FEWER: return ON(SHAPE_FEWER, fewer, .fewer = {s->fewer.tris, s->fewer.error, rows(w, s->fewer.rows)});
        case SOLID_DENSE: return ON(SHAPE_DENSE, dense, .dense = s->dense.edge);
        case SOLID_WARP: return ON(SHAPE_WARP, warp, .warp = {recipe_is(s->warp.how, "bend") ? WARP_BEND : recipe_is(s->warp.how, "twist") ? WARP_TWIST : WARP_TAPER, s->warp.amount, s->warp.axis, s->warp.from.is, s->warp.to.is, s->warp.from.is ? s->warp.from.v : 0., s->warp.to.is ? s->warp.to.v : 0.});
        case SOLID_ROUGH: return ON(SHAPE_ROUGH, rough, .rough = {s->rough.amount, s->rough.size, s->rough.seed});
        case SOLID_STRUCK: {
            Dented o = {.of = CRACK_SHEET, .r = s->struck.r.is ? s->struck.r.v : 0., .deep = s->struck.deep.is ? s->struck.deep.v : 0., .seed = s->struck.seed}; CrackStuff of;
            if (crack_stuff(s->struck.stuff.p, s->struck.stuff.n, &of)) o.of = of;
            for (size_t i = 0; i < s->struck.at.n; i++) PUSH(w->m, o.at, s->struck.at.p[i]);
            if (s->struck.way.is) o.way = s->struck.way.v;
            if (s->struck.grain.is && s->struck.grain.v < 3) o.grain.c[s->struck.grain.v] = 1.;
            return ON(SHAPE_STRUCK, struck, .struck = o);
        }
        case SOLID_BURST: return ON(SHAPE_BURST, burst, .burst = {s->burst.torn.open, s->burst.torn.petals, s->burst.torn.start, s->burst.torn.seed, s->burst.torn.piece});
        case SOLID_SPILL: { const RSpill *h = &s->spill.how; Shapes on = many(w, &s->spill.on); return (Shape){.is = SHAPE_SPILL, .spill = {on, {h->at, h->runs, h->wide, h->long_, h->pool, h->seed}}}; }
        case SOLID_SCULPT: {
            Sculpt o = {.fine = maybe(s->sculpt->fine), .share = s->sculpt->share};
            for (size_t i = 0; i < s->sculpt->steps.n; i++) { Step one = step(w, &s->sculpt->steps.p[i]); PUSH(w->m, o.steps, one); }
            return (Shape){.is = SHAPE_SCULPT, .of = kept(w, &s->sculpt->of), .sculpt = NEW(w->m, Sculpt, o)};
        }
        case SOLID_FILE: return (Shape){.is = SHAPE_FILE, .file = {make_word(w->m, s->file.path), s->file.only.is ? make_word(w->m, s->file.only.v) : NULL}};
        case SOLID_CLOTH: return (Shape){.is = SHAPE_CLOTH, .other = s->cloth};
        case SOLID_BODY: return (Shape){.is = SHAPE_BODY, .other = s->body};
        case SOLID_OPENWORK: return (Shape){.is = SHAPE_OPENWORK, .other = s->openwork};
        case SOLID_MODEL: return model(w, s->model);
        default: give_up("a solid of a kind there is not");
    }
    #undef ON
}

static Shape shape(const Walk *w, const RShape *s) {
    switch (s->is) {
        case R_SHAPE_BOX: return (Shape){.is = SHAPE_BOX, .box = {s->box.size, s->box.bev, s->box.seg}};
        case R_SHAPE_SHEET: return (Shape){.is = SHAPE_SHEET, .sheet = {s->sheet.outer, flats(w, &s->sheet.holes), s->sheet.t, s->sheet.bev, s->sheet.seg}};
        case R_SHAPE_LATHE: return (Shape){.is = SHAPE_LATHE, .lathe = {s->lathe.prof, s->lathe.seg, s->lathe.rim, s->lathe.inside}};
        case R_SHAPE_TUBE: return (Shape){.is = SHAPE_TUBE, .tube = {s->tube.pts, s->tube.radii, s->tube.seg, s->tube.cap, s->tube.closed}};
        case R_SHAPE_LOFT: {
            Rings l = {0};
            for (size_t i = 0; i < s->loft.loops.n; i++) PUSH(w->m, l, s->loft.loops.p[i]);
            return (Shape){.is = SHAPE_LOFT, .loft = {l, {s->loft.cap.c[0], s->loft.cap.c[1]}, s->loft.wear}};
        }
        case R_SHAPE_MESH: { ShapeMesh o = {.at = s->mesh.positions, .tris = s->mesh.tris, .has_uvs = s->mesh.uvs.is}; if (o.has_uvs) o.uvs = s->mesh.uvs.v; return (Shape){.is = SHAPE_MESH, .mesh = o}; }
        case R_SHAPE_SOLID: { Shape o = solid(w, s->solid); o.line = s->solid->line; return o; }
        default: give_up("a shape of a kind there is not");
    }
}
Shape make_shape(Mem *m, const RShape *s, const StuffKit *kit) { return shape(&(Walk){m, kit}, s); }
