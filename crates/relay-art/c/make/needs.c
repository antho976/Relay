// What a solid asks of the parts above it: a model's step, letters' flat work, openwork, a vehicle's part, a model that was read, and
// fields worked out on a body that is being sculpted.
#include "make/in.h"
#include "stuff/own.h"
#include "make/forged.h"
#include "forge/write.h"
#include "serpent/line.h"
#include "fish/kept.h"

typedef struct { const RVehicleSpec *of; const Craft *craft; } Kept1;
LIST(Kept1, Kepts1);
/// A strap that was laid over something, all its parts.
typedef struct { const RTie *of; Mesh parts[4]; bool has[4]; Why why; } Laid1;
LIST(Laid1, Laids1);
struct MakeCrafts { Mem mem; pthread_mutex_t lock; Kepts1 all; MakeRobots robots; FishKepts fish; Laids1 laid; };

/// Of a step the recipe's words have no name for: none of ROp's is left out below that c/model does not make itself.
static Why not_yet(Mem *m, const char *what) { return make_say(m, "%s%s", CALL_LATER, what); }

// ---- vehicles
static bool fewer(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out) { (void)of; return !solid_fewer(mem, m, tris, 0.f, out); }
/// Each part of a vehicle asks for all of it: it is put together once.
static const Craft *craft(struct MakeCrafts *c, const RVehicleSpec *of) {
    const Craft *found = NULL;
    pthread_mutex_lock(&c->lock);
    for (size_t i = 0; i < c->all.n && !found; i++) if (c->all.p[i].of == of || recipe_same(recipe_way_RVehicleSpec(), c->all.p[i].of, of)) found = c->all.p[i].craft;
    if (!found) { found = vehicle_built(&c->mem, of); PUSH(&c->mem, c->all, (Kept1){of, found}); }
    pthread_mutex_unlock(&c->lock);
    return found;
}
/// A part of a strap, a cord or a wrap: laid once for all its parts, and once for what is laid over it in its turn.
static bool laid_already(struct MakeCrafts *c, const RTie *t, Mem *mem, Mesh *out, Why *why) {
    for (size_t i = 0; i < c->laid.n; i++) {
        const Laid1 l = c->laid.p[i];
        if (l.of != t && !(recipe_same(recipe_way_RLine(), &l.of->what, &t->what) && recipe_same(recipe_way_RShape(), &l.of->on, &t->on))) continue;
        *why = l.why ? make_say(mem, "%s", l.why) : t->part >= 4 || !l.has[t->part] ? "there is nothing of it in that stuff" : NULL;
        if (!*why) *out = mesh_copy(mem, &l.parts[t->part]);
        return true;
    }
    return false;
}
static Why laid(MakeNeeds *n, Mem *mem, const RTie *t, const Makers *by, Mesh *out) {
    struct MakeCrafts *c = n->crafts; Why why = NULL; Mesh on;
    pthread_mutex_lock(&c->lock); bool is = laid_already(c, t, mem, out, &why); pthread_mutex_unlock(&c->lock);
    if (is) return why;
    // What it lies on may have straps on it itself: made with the lock open.
    const Shape of_ = make_shape(mem, &t->on, &n->kit); why = model_thinned(mem, &of_, by, 0, &on);
    if (why) return why;
    pthread_mutex_lock(&c->lock);
    if (!laid_already(c, t, mem, out, &why)) {
        Laid1 l = {.of = t}; l.why = make_strapped(&c->mem, t, &on, by->threads, l.parts, l.has);
        PUSH(&c->mem, c->laid, l);
        laid_already(c, t, mem, out, &why);
    }
    pthread_mutex_unlock(&c->lock);
    return why;
}
// ---- what grows
static const Mesh *no_file(void *of, const char *path, const char *const **mats, size_t *n) { (void)of; (void)path; (void)mats; (void)n; return NULL; }
/// What ivy climbs, a castle stands on, a ruin was. As in the Rust, no model that was read is had here.
static Why climbed(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) {
    const MakeNeeds *n = of;
    Makers by = n->by;
    by.file = no_file;
    Shape shape = make_shape(m, s, &n->kit);
    return model_thinned(m, &shape, &by, most_, out);
}
WorldNeeds make_world(MakeNeeds *n, unsigned threads) { return (WorldNeeds){.of = n, .threads = threads, .kept = &n->tool->grown, .thinned = climbed}; }
static Why other(void *of, Mem *mem, const Op *op, const Makers *by, Mesh *out) {
    MakeNeeds *n = of;
    const ROp *o = op->other.what;
    ForgeWriter writer = {&n->tool->fonts, &n->tool->flat};
    switch (o->is) {
        case R_OP_VEHICLE: {
            const Craft *c = craft(n->crafts, &o->vehicle.of);
            return vehicle_mesh(mem, c, o->vehicle.part, fewer, NULL, out);
        }
        case OP_SERPENT: return serpent_mesh(mem, &o->serpent.of, o->serpent.piece, out);
        case R_OP_GROWN: {
            RGrown g = o->grown;
            if (op->other.level) g.level = op->other.level;
            WorldNeeds world = make_world(n, by->threads);
            return g.what.is == GROWN_KIND_GROUND ? trod_grow(mem, &g, &world, out) : room_grow(mem, &g, &world, out);
        }
        case R_OP_FORGED: return make_forged(&writer, mem, &o->forged, &n->crafts->robots, &n->crafts->mem, &n->crafts->lock, by->threads, out);
        case R_OP_TIED: {
            if (o->tied.what.is == LINE_BELAY || o->tied.what.is == LINE_SWATHE) return laid(n, mem, &o->tied, by, out);
            Mesh on;
            Shape of_ = make_shape(mem, &o->tied.on, &n->kit);
            Why why = model_thinned(mem, &of_, by, 0, &on);
            return why ? why : make_tied(&writer, mem, &o->tied, &on, by->threads, out);
        }
        case R_OP_FASTEN: {
            Mesh a, b;
            Shape of_[2] = {make_shape(mem, &o->fasten.a, &n->kit), make_shape(mem, &o->fasten.b, &n->kit)};
            Why why = model_thinned(mem, &of_[0], by, 0, &a);
            if (!why) why = model_thinned(mem, &of_[1], by, 0, &b);
            return why ? why : make_fastened(&writer, mem, &o->fasten, &a, &b, by->threads, out);
        }
        case OP_ADOPT: {
            Why why;
            const RAdopt *a = &o->adopt;
            const AdoptFile *f = adopt_find(n->kit.adopts, make_word(mem, a->path), &why);
            if (!f) return why ? make_say(mem, "%s: %s", make_word(mem, a->path), why) : "the model it is of was not read";
            const AdoptAsk ask = {.path = make_word(mem, a->path), .height = a->height, .size = a->size, .up = make_word(mem, a->up), .front = make_word(mem, a->front), .only = a->only.is ? make_word(mem, a->only.v) : NULL, .loose = a->loose, .skin = (int)a->skin, .cell = a->cell, .own = a->own, .whole = a->whole};
            why = adopt_body(mem, f, &ask, by->threads, out, NULL);
            return why ? make_say(mem, "%s: %s", ask.path, why) : NULL;
        }
        case R_OP_CLAY: return make_clay(n, mem, &o->clay, by, out);
        case OP_FORM: return make_form(n, mem, &o->form, by, out);
        case OP_FISH: {
            // Farther off a shoal is as many, each plainer; where a point of one is in the picture stays.
            RFishPiece f = o->fish; static const double LEVEL[4] = {1., 0.4, 0.15, 0.045};
            f.fish.tris = (uint32_t)((double)f.fish.tris * SPOT(LEVEL, op->other.level < 3 ? op->other.level : 3));
            return fish_asked(mem, &f, &n->crafts->fish, &n->crafts->mem, &n->crafts->lock, by->threads, out);
        }
        case R_OP_SADDLE: return make_saddled(mem, o->saddle, by->threads, out);
        case R_OP_HAT: return make_hat(n, mem, o->hat, by->threads, out);
        default: return not_yet(mem, "a step of a solid");
    }
}

// ---- openwork
static bool thinned(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out, OrnWrong *w) {
    Mesh low;
    Why why = solid_fewer(mem, m, tris, 0.f, &low);
    if (why) { snprintf(w->why, sizeof w->why, "%s", why); return false; }
    *out = mesh_weld(mem, &low, 1e-7f, ((const Makers *)of)->threads);
    return true;
}
static Why openwork(Mem *mem, const ROpenwork *o, const Makers *by, Mesh *out) {
    OrnLoops loops = {0};
    for (size_t i = 0; i < o->loops.n; i++) {
        V2s l = {0};
        for (size_t k = 0; k < o->loops.p[i].n; k++) PUSH(mem, l, (V2){{(float)o->loops.p[i].p[k].c[0], (float)o->loops.p[i].p[k].c[1]}});
        PUSH(mem, loops, l);
    }
    Panel panel;
    OrnWrong w = {{0}};
    if (!panel_outline(mem, loops, &panel)) return "the outline has no inside";
    Design d = gild_design(mem, &o->design);
    return openwork_made(mem, &d, &panel, (float)o->t, o->tris, thinned, (void *)(uintptr_t)by, by->threads, out, &w) ? NULL : make_say(mem, "%s", w.why);
}

// ---- what c/solid asks
static Why made_in(MakeNeeds *n, Mem *mem, const Shape *s, const Makers *by, Mesh *out) {
    switch (s->is) {
        case SHAPE_OPENWORK: return openwork(mem, s->other, by, out);
        case SHAPE_MODEL: return model_work(mem, s->other, &n->model, by, out);
        default: return make_cloth(n, mem, s, out);
    }
}
/// So much more than the body it made may a step leave behind: to look through less is not worth the time.
static const size_t LEFT_MOST = (size_t)16 << 20;
/// What a step works with goes when it is done: a rock's field alone is some hundred megabytes, and `mem` most often stays till the asset is whole.
static Why make(void *of, Mem *mem, const Shape *s, const Makers *by, Mesh *out) {
    Mem own;
    mem_open(&own);
    Why why = made_in(of, &own, s, by, out);
    if (why) *out = (Mesh){0};
    if (mem_held(&own) > LEFT_MOST + mesh_bytes(out)) MEM_KEEP(mem, &own, MEM_ROOT(*out), MEM_ROOT(why));
    else { mem_over(mem, &own); mem_close(&own); }
    return why;
}
static bool fine(void *of, const Shape *s) { (void)of; return model_is_fine(s); }
static uint32_t usual(void *of, const Shape *s) { (void)of; return model_usual(s); }
static const Mesh *file(void *of, const char *path, const char *const **mats, size_t *n) {
    const MakeReads *l = &((const MakeNeeds *)of)->files;
    for (size_t i = 0; i < l->n; i++) if (recipe_is(l->p[i].path, path)) { *mats = l->p[i].mats; *n = l->p[i].n; return &l->p[i].mesh; }
    return NULL;
}

// ---- fields at a body's points: src/sculpt/mod.rs, `numbers`
static bool of_rays(const Field *f) { return f->is >= F_AO && f->is <= F_BESIDE; }
/// The fields that take rays, each once.
static void rays_in(Mem *m, const Field *f, Fields *out) {
    if (of_rays(f)) {
        for (size_t i = 0; i < out->n; i++) if (field_same(&out->p[i], f)) return;
        PUSH(m, *out, *f);
    }
    for (size_t i = 0; i < f->of.n; i++) rays_in(m, &f->of.p[i], out);
}
/// No mark a recipe can name begins so.
static const char *ray_name(Mem *m, size_t k) { return make_say(m, "\x01rays %zu", k); }
static Field read_back(Mem *m, const Field *f, const Fields *rays) {
    if (of_rays(f)) for (size_t i = 0; i < rays->n; i++) if (field_same(&rays->p[i], f)) return field_mark(ray_name(m, i));
    Field o = *f;
    o.of = (Fields){0};
    for (size_t i = 0; i < f->of.n; i++) PUSH(m, o.of, read_back(m, &f->of.p[i], rays));
    return o;
}
typedef struct { const Net *n; const Around *a; const Floats *got; size_t many, k; FieldIs is; Floats out; } Even;
static void even_some(void *of, size_t from, size_t to) {
    Even *w = of;
    for (size_t v = from; v < to; v++) {
        float s = AT(*w->got, v * w->many + w->k), all = 1.f;
        for (uint32_t i = AT(w->a->start, v), end = AT(w->a->start, v + 1); i < end; i++) {
            uint32_t c = AT(w->a->corners, i);
            s += AT(*w->got, (size_t)AT(w->n->tris, c / 3).v[(c + 1) % 3] * w->many + w->k);
            all += 1.f;
        }
        AT(w->out, v) = bake_told(w->is, s / all);
    }
}
static Why numbers(void *of, Mem *mem, const Net *n, V3s normals, const struct Field *const *fields, size_t many, float cell, unsigned threads, Floats *out) {
    Mem own;
    mem_open(&own);
    Mesh body = net_mesh(&own, n);
    Marks marks = {0};
    for (size_t i = 0; i < n->marks.n; i++) PUSH(&own, marks, (Mark){n->marks.p[i].name, n->marks.p[i].v});
    // What takes rays is found first, and read back as if it were a mark.
    Fields rays = {0};
    for (size_t i = 0; i < many; i++) rays_in(&own, fields[i], &rays);
    if (rays.n) {
        Floats got = bake_asked(&own, &body, rays, n->p, normals, threads);
        Around a = net_round(&own, n);
        for (size_t k = 0; k < rays.n; k++) {
            Even w = {.n = n, .a = &a, .got = &got, .many = rays.n, .k = k, .is = rays.p[k].is};
            SIZED(&own, w.out, n->p.n);
            share(n->p.n, 4096, threads, even_some, &w);
            PUSH(&own, marks, (Mark){ray_name(&own, k), w.out});
        }
    }
    LIST(const Field *, Runs_);
    Runs_ run = {0};
    for (size_t i = 0; i < many; i++) PUSH(&own, run, NEW(&own, Field, read_back(&own, fields[i], &rays)));
    paint_numbers(mem, &body, marks, normals, run.p, many, cell, &((const MakeNeeds *)of)->stuffs, threads, out);
    mem_close(&own);
    return NULL;
}

static bool file_bytes(void *of, const char *path, const void **p, size_t *n, uint8_t key[32]) {
    const MakeReads *l = &((const MakeNeeds *)of)->files;
    for (size_t i = 0; i < l->n; i++) if (recipe_is(l->p[i].path, path)) { *p = l->p[i].bytes.p; *n = l->p[i].bytes.n; memcpy(key, l->p[i].key.c, 32); return true; }
    return false;
}
void make_needs(MakeNeeds *n, MakeTool *t, unsigned threads) {
    *n = (MakeNeeds){.tool = t};
    mem_open(&n->mem);
    size_t cap = 0;
    n->crafts = mem_grow(&n->mem, NULL, &cap, 1, sizeof *n->crafts);
    n->crafts->robots = (MakeRobots){0};
    n->crafts->fish = (FishKepts){0};
    n->crafts->laid = (Laids1){0};
    mem_open(&n->crafts->mem);
    if (pthread_mutex_init(&n->crafts->lock, NULL)) give_up("no lock to be had");
    n->kit = t->kit;
    n->kit.prints = litho_open(&n->mem, &(const LithoFont){t->fonts.serif.p, t->fonts.serif.n}, &(const LithoFont){t->fonts.sans.p, t->fonts.sans.n});
    n->kit.adopts = adopt_open(&n->mem, file_bytes, n, threads);
    n->kit.owns = own_open(&n->mem, file_bytes, n, threads);
    n->stuffs = stuff_ways(&n->kit);
    n->model = (ModelNeeds){.flat = &t->flat, .of = n, .other = other};
    n->sculpt = (struct SculptNeeds){.of = n, .numbers = numbers};
    n->by = (Makers){.of = n, .threads = threads, .make = make, .fine = fine, .usual = usual, .file = file, .sculpt = &n->sculpt};
}
void make_needs_done(MakeNeeds *n) { make_cloths_done(n); adopt_close(n->kit.adopts); own_close(n->kit.owns); litho_close(n->kit.prints); pthread_mutex_destroy(&n->crafts->lock); mem_close(&n->crafts->mem); mem_close(&n->mem); }
