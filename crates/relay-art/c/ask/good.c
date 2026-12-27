// See good.h.
#include "ask/good.h"
#include "ask/ask.h"
#include "stuff/doc.h"

/// A place on the map made one in the air, so that a camera can be read before there is a ground.
static void lift(Mem *m, Doc *camera) {
    static const char *const AT_[] = {"from", "to", "focus"};
    bool any = false;
    if (!stuff_doc_is(camera, JSON_OBJECT)) return;
    for (int i = 0; i < 3; i++) {
        Doc *a = stuff_doc_get(camera, AT_[i]);
        if (stuff_doc_is(a, JSON_LIST) && a->of.n == 2) { stuff_doc_add(m, a, stuff_doc_real(m, 0.)); any = true; }
    }
    if (any) stuff_doc_take(camera, "up");
}
bool ask_good(Star *s, Mem *m, Text ask) {
    Json j;
    JsonWrong w;
    Ask out;
    if (!json_read(m, ask.p, ask.n, &j, &w)) give_up("a recipe's own words that are no JSON");
    Doc *d = stuff_doc(m, &j), *camera = stuff_doc_get(d, "camera");
    if (stuff_doc_is(camera, JSON_LIST)) for (size_t i = 0; i < camera->of.n; i++) lift(m, camera->of.p[i].is);
    else lift(m, camera);
    JsonOut o = json_out(m, false);
    stuff_doc_put(&o, d);
    if (!json_read(m, o.to.p, o.to.n, &j, &w)) give_up("what was written is no JSON");
    return ask_read(s, &j, &out);
}
