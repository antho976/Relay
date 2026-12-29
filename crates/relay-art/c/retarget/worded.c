// What a game is told beside the file, a foot that lands, a body for a fall, what swings, names bones as the file has them: theirs.
#include "retarget/in.h"
#include "tree/tree.h"

static bool of_bones(Text key) {
    static const char *const KEYS[] = {"bone", "on", "parent", "bones", "pass", "root_motion", "sockets"};
    for (size_t i = 0; i < sizeof KEYS / sizeof *KEYS; i++) if (key.n == strlen(KEYS[i]) && !memcmp(key.p, KEYS[i], key.n)) return true;
    return false;
}
static void worded(const Figure *f, Tree *v, bool bones) {
    if (v->kind == JSON_TEXT && bones) {
        for (size_t j = 0; j < f->guest.n && j < f->joints.n; j++) {
            const char *is = f->joints.p[j].name, *was = f->guest.p[j].name;
            if (v->text.n == strlen(is) && !memcmp(v->text.p, is, v->text.n)) { v->text = (Text){was, strlen(was)}; return; }
        }
        return;
    }
    if (v->kind == JSON_LIST) for (size_t i = 0; i < v->n; i++) worded(f, v->p[i].is, bones);
    if (v->kind == JSON_OBJECT) for (size_t i = 0; i < v->n; i++) worded(f, v->p[i].is, of_bones(v->p[i].key));
}
void retarget_worded(const Figure *f, struct Tree *v) { if (f->guest.n && v) worded(f, v, false); }
