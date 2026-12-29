// What was made last, kept: the parts of a castle are asked for one by one, and each time all of it would be made. The C of
// src/world/last.rs and of `coarser` of src/world/mod.rs.
#include "world/built.h"

void wild_keep(WorldKept *k) { *k = (WorldKept){0}; pthread_mutex_init(&k->lock, NULL); pthread_cond_init(&k->done, NULL); }
void wild_forget(WorldKept *k) {
    for (int i = 0; i < 2; i++) if (k->had[i].open) mem_close(&k->had[i].mem);
    for (int i = 0; i < 6; i++) if (k->built[i].open) mem_close(&k->built[i].mem);
    pthread_cond_destroy(&k->done);
    pthread_mutex_destroy(&k->lock);
}
static Why part_of(Mem *m, const Meshes *all, uint8_t part, Mesh *out) { if (part >= all->n) return "it has not so many parts"; *out = mesh_copy(m, &all->p[part]); return NULL; }
Why last_part(Mem *m, const WorldNeeds *needs, Text name, uint8_t part, uint8_t level, Whole make, const void *of, Mesh *out) {
    WorldKept *k = needs->kept; Meshes all = {0}; int at; Why why;
    if (!k) return (why = make(m, of, level, needs, &all)) ? why : part_of(m, &all, part, out);
    pthread_mutex_lock(&k->lock);
    for (;;) {
        at = -1;
        for (int i = 0; i < 6; i++) if (k->built[i].open && recipe_alike(k->built[i].name, name)) at = i;
        if (at < 0 || !k->built[at].making) break;
        pthread_cond_wait(&k->done, &k->lock);
    }
    if (at < 0) {
        // The one asked for longest ago goes first, and none that is being made or looked at.
        for (int i = 0; i < 6; i++) if (!k->built[i].held && (at < 0 || k->built[i].when < k->built[at].when)) at = i;
        if (at < 0) { pthread_mutex_unlock(&k->lock); return (why = make(m, of, level, needs, &all)) ? why : part_of(m, &all, part, out); }
        Mem *own = &k->built[at].mem; size_t cap = 0;
        if (k->built[at].open) mem_close(own);
        mem_open(own);
        char *text = mem_grow(own, NULL, &cap, name.n + 1, 1);
        copy(text, name.p, name.n);
        k->built[at].open = k->built[at].making = true;
        k->built[at].held = 1;
        k->built[at].name = (Text){text, name.n};
        pthread_mutex_unlock(&k->lock);
        cap = 0;
        Meshes *made = mem_grow(own, NULL, &cap, 1, sizeof *made);
        *made = (Meshes){0};
        why = make(own, of, level, needs, made);
        if (why) why = wild_why(m, "%s", why);
        pthread_mutex_lock(&k->lock);
        k->built[at].making = false;
        k->built[at].parts = made;
        pthread_cond_broadcast(&k->done);
        if (why) {
            k->built[at].held = 0;
            k->built[at].when = 0;
            k->built[at].open = false;
            mem_close(own);
            pthread_mutex_unlock(&k->lock);
            return why;
        }
    } else k->built[at].held++;
    k->built[at].when = ++k->asked;
    pthread_mutex_unlock(&k->lock);
    why = part_of(m, k->built[at].parts, part, out);
    pthread_mutex_lock(&k->lock);
    k->built[at].held--;
    pthread_mutex_unlock(&k->lock);
    return why;
}

static RShape solid_of(Mem *m, const RShape *s, RSolid **o) { size_t cap = 0; RShape out = *s; *o = mem_grow(m, NULL, &cap, 1, sizeof **o); **o = *s->solid; out.solid = *o; return out; }
static ROp *op_of(Mem *m, const ROp *of) { size_t cap = 0; ROp *o = mem_grow(m, NULL, &cap, 1, sizeof *o); *o = *of; return o; }
RShape last_coarser(Mem *m, const RShape *s, uint8_t by) {
    if (s->is != SHAPE_SOLID || (s->solid->is != SOLID_MOVED && !(s->solid->is == SOLID_MODEL && s->solid->model->is == OP_GROWN))) return *s;
    RSolid *o; RShape out = solid_of(m, s, &o);
    if (o->is == SOLID_MOVED) { o->moved.of = last_coarser(m, &s->solid->moved.of, by); return out; }
    o->model = op_of(m, o->model);
    o->model->grown.level = (uint8_t)(o->model->grown.level + by);
    return out;
}
bool last_at_level(Mem *m, const RShape *s, uint8_t level, RShape *out) {
    RSolid *o; RShape in; bool any = false;
    if (s->is != SHAPE_SOLID) return false;
    if (s->solid->is == SOLID_MOVED) {
        if (!last_at_level(m, &s->solid->moved.of, level, &in)) return false;
        *out = solid_of(m, s, &o);
        o->moved.of = in;
        return true;
    }
    if (s->solid->is != SOLID_MODEL) return false;
    const ROp *was = s->solid->model;
    if (was->is == OP_GROWN) {
        if (was->grown.what.is == GROWN_KIND_ROCK || was->grown.what.is == GROWN_KIND_MASSIF || (was->grown.what.is == GROWN_KIND_GROUND && was->grown.what.ground->fine)) return false;
        *out = solid_of(m, s, &o);
        o->model = op_of(m, was);
        o->model->grown.level = level;
        return true;
    }
    if (was->is != OP_COPIES) return false;
    RShapes of = {0};
    for (size_t i = 0; i < was->copies.of.n; i++) { if (last_at_level(m, &was->copies.of.p[i], level, &in)) any = true; else in = was->copies.of.p[i]; PUSH(m, of, in); }
    if (!any) return false;
    *out = solid_of(m, s, &o);
    o->model = op_of(m, was);
    o->model->copies.of = of;
    return true;
}
