#pragma GCC diagnostic ignored "-Wpragmas"
#include "start/made.h"
#include "start/seen.h"
#define KEY(v, word) star_get(s, v, star_text(s, T(word)))

static Star *run_of(const CallStore *run) { Star *s = run->run; star_keep(s, (void *)(uintptr_t)run); return s; }
static const char *ended(Star *s, Text t) { return call_say(s, "%.*s", (int)t.n, t.p); }
static double number(Val v) { return v.kind == V_INT ? (double)v.i : v.kind == V_BOOL ? (double)v.b : v.kind == V_NUM ? v.d : 0.; }

const StartMadeKind *start_seen_kinds(const CallStore *run, size_t *n) {
    Star *s = run_of(run); const char *const *names = start_made_kinds(s, n); StartMadeKind *all = star_room(s, (*n + 1) * sizeof *all);
    for (size_t i = 0; i < *n && !BAD; i++) {
        const Val k = star_get(s, star_book_has(store(s)->starts, "KINDS"), star_text(s, recipe_words(names[i]))), *l, *q, *w; size_t many = 0, m = 0, nw = 0;
        all[i] = (StartMadeKind){names[i], vec3(s, KEY(k, "size"), "size"), number(KEY(k, "wall")), star_true(KEY(k, "loose")), 0, NULL};
        if (!star_a_list(s, KEY(k, "s"), "start", &l, &many)) break;
        StartMadeSlider *to = star_room(s, (many + 1) * sizeof *to);
        for (size_t c = 0; c < many && star_a_list(s, l[c], "start", &q, &m); c++) {
            if (m == 3 && star_a_list(s, q[2], "start", &w, &nw)) {
                const char **words = star_room(s, (nw + 1) * sizeof *words);
                for (size_t j = 0; j < nw; j++) words[j] = ended(s, said(w[j]));
                to[c] = (StartMadeSlider){.name = ended(s, said(q[0])), .n_words = nw, .words = words};
            } else if (m == 4) to[c] = (StartMadeSlider){.name = ended(s, said(q[0])), .usual = number(q[1]), .lo = number(q[2]), .hi = number(q[3]), .count = q[1].kind == V_INT};
        }
        all[i].n = many; all[i].sliders = to;
    }
    if (BAD) *n = 0;
    return all;
}
const StartMadePlace *start_seen_places(const CallStore *run, const RShape *of, size_t *n) {
    Star *s = run_of(run); RTexts names = {0};
    call_seat_names(s, of, &names);
    StartMadePlace *all = star_room(s, (names.n + 1) * sizeof *all); *n = 0;
    for (size_t i = 0; i < names.n && !BAD; i++) { CallSeat o; if (call_seat(s, of, names.p[i], "start", &o)) all[(*n)++] = (StartMadePlace){names.p[i], o.at, o.wide}; }
    return all;
}
bool start_seen_place(const CallStore *run, const RShape *of, const char *name, StartMadePlace *to, Text *why) {
    Star *s = run_of(run); CallSeat o;
    if (!call_seat(s, of, recipe_words(name), "start", &o)) { *why = star_wrong(s)->why; return false; }
    *to = (StartMadePlace){recipe_words(name), o.at, o.wide};
    return true;
}
