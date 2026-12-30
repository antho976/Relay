// What is forged made: src/model/mod.rs, `work`, where it asks forge::make and mech.
#include "forge/in.h"
#include "forge/helm.h"
#include "make/forged.h"
#include "forge/forge.h"
#include "mech/mech.h"
#include "insect/insect.h"
#include "beast/back.h"
const char *forge_written(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out);     // forge/write.h

/// An insect, built once for all its parts as a robot is.
static const char *hatched(Mem *m, const RInsectPiece *p, MakeRobots *kept, Mem *long_, pthread_mutex_t *lock, unsigned threads, Mesh *out) {
    const InsectBuilt *b = NULL; const char *why = NULL;
    pthread_mutex_lock(lock);
    for (size_t i = 0; i < kept->n && !b; i++) if (kept->p[i].insect && recipe_same(recipe_way_RInsect(), kept->p[i].insect, &p->insect)) b = kept->p[i].built;
    if (!b) { b = insect_built(long_, &p->insect); PUSH(long_, *kept, (MakeRobot){.built = b, .insect = &p->insect}); }
    pthread_mutex_unlock(lock);
    return insect_make(m, p->piece, b, threads, out, &why) ? NULL : why;
}
const char *make_forged(void *writer, Mem *m, const RForged *f, MakeRobots *kept, Mem *long_, pthread_mutex_t *lock, unsigned threads, Mesh *out) {
    const ForgeNeeds needs = {.threads = threads, .of = writer, .written = forge_written};
    if (f->what.is == FORGED_THING_INSECT) return hatched(m, f->what.insect, kept, long_, lock, threads, out);
    if (f->what.is != FORGED_THING_ROBOT) return forge_make(m, f, &needs, out);
    const RRobotPiece *p = f->what.robot; const MechBuilt *b = NULL; const char *why = NULL;
    pthread_mutex_lock(lock);
    for (size_t i = 0; i < kept->n && !b; i++) if (!kept->p[i].insect && recipe_same(recipe_way_RRobot(), &kept->p[i].of, &p->robot)) b = kept->p[i].built;
    if (!b) { b = mech_built(long_, &p->robot, &needs); PUSH(long_, *kept, (MakeRobot){p->robot, b, NULL}); }
    pthread_mutex_unlock(lock);
    return mech_make(m, p->piece, b, threads, out, &why) ? NULL : why;
}
const char *make_hatted(Mem *m, const RHat *h, V3s pts, V3 neck, const Mesh *with, unsigned threads, Mesh *out) {
    Skull s;
    if (helm_skull(m, pts, neck, &s)) return "a hat needs a head: skin that hangs on the bone `head`";
    return !out ? NULL : hat_make(m, h, &s, pts, with, threads, out);
}
const char *make_saddled(Mem *m, const RSaddle *s, unsigned threads, Mesh *out) {
    size_t cap = 0;
    TackBack *back = mem_grow(m, NULL, &cap, 1, sizeof *back);
    const char *why = NULL;
    return beast_back_of(m, &s->on, threads, back, &why) ? tack_make(m, s, back, threads, out) : why;
}
const char *make_tied(void *writer, Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh *out) {
    return forge_tied(m, t, on, &(ForgeNeeds){.threads = threads, .of = writer, .written = forge_written}, out);
}
const char *make_strapped(Mem *m, const RTie *t, const Mesh *on, unsigned threads, Mesh out[4], bool has[4]) { return tie_laid(m, &t->what, on, threads, out, has); }
const char *make_fastened(void *writer, Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, unsigned threads, Mesh *out) {
    return forge_fastened(m, f, a, b, &(ForgeNeeds){.threads = threads, .of = writer, .written = forge_written}, out);
}
