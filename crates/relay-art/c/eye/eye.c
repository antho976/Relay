// See eye.h: what was found, put in order, and the answer with its pictures.
#include "eye/in.h"
#include "caught/caught.h"
#include "fine/tell.h"
#include "review/bones.h"
#include "view/folder.h"
#include "view/view.h"

const char *const glance_words[GLANCE_KINDS] = {"blank", "blotches", "edge lines", "enters", "twins", "corners", "sharp", "ignores form", "dark", "one colour", "open", "in the air", "too fine", "stretched", "painted eye", "no seat", "feet", "drawn on", "strewn"};

void glance_number(Glance *e, GlanceKind kind, float is, float most_, const char *what) { if ((size_t)kind < GLANCE_KINDS) e->told[kind] = (GlanceNumber){is, most_, what}; }
void glance_found(Glance *e, GlanceKind kind, float is, float share_, const char *part, const char *text, V3 at, float near, size_t v) {
    if (!(is >= 1.f)) return;
    Fault f = {.check = glance_words[kind], .worth = leastf(is, 2.5f) * (0.5f + withinf(share_, 0.f, 1.f)), .part = part, .text = text, .fix = "", .at = {true, at}, .near = near};
    if (v < GLANCE_VIEWS) { f.sided = true; f.way[0] = e->view[v].turn; f.way[1] = e->view[v].tilt; }
    PUSH(e->m, e->out, f);
}
Faults glance_look(Mem *m, const BodyOf *b, unsigned threads, GlanceNumber numbers[GLANCE_KINDS]) { return glance_shown(m, b, threads, numbers, NULL); }
Faults glance_shown(Mem *m, const BodyOf *b, unsigned threads, GlanceNumber numbers[GLANCE_KINDS], GlanceShown *shown) {
    Faults out = {0};
    Mem own;
    Glance *e;
    mem_open(&own);
    size_t cap = 0; e = mem_grow(&own, NULL, &cap, 1, sizeof *e);
    for (int i = 0; i < GLANCE_KINDS; i++) numbers[i] = (GlanceNumber){0.f, 1.f, ""};
    glance_open(&own, b, threads, e);
    e->told = numbers;
    e->shown = shown;
    e->keep = m;
    if (shown) shown->n = shown->more = 0;
    if (e->all) { glance_form(e); glance_bodies(e); glance_paint(e); glance_made(e); glance_eyes(e); glance_seats(e); }
    // What other parts know of their own stuff: the weave of cloth.
    const Faults weave = weft_faults(&own, b, threads);
    for (size_t i = 0; i < weave.n; i++) if (weave.p[i].worth >= 1.f) PUSH(e->m, e->out, weave.p[i]);
    // And what the light does not catch.
    CaughtNumber caught[CAUGHT_KINDS];
    const Faults flat = caught_faults(&own, b, threads, caught);
    for (size_t i = 0; i < flat.n; i++) PUSH(e->m, e->out, flat.p[i]);
    for (int i = 0; i < CAUGHT_KINDS; i++) numbers[GLANCE_KINDS - CAUGHT_KINDS + i] = (GlanceNumber){caught[i].is, caught[i].most, caught[i].what};
    // The most first; of two alike the one that was looked for first. Of one kind only the worst, but of what goes through what each.
    for (size_t i = 0; i < e->out.n; i++) {
        Fault f = e->out.p[i];
        bool less = false;
        for (size_t k = 0; k < e->out.n && strcmp(f.check, glance_words[GLANCE_ENTERS]); k++) less |= k != i && !strcmp(e->out.p[k].check, f.check) && (e->out.p[k].worth > f.worth || (!(e->out.p[k].worth < f.worth) && k < i));
        if (less) continue;
        f.part = ask_say(m, "%s", f.part);
        f.text = ask_say(m, "%s", f.text);
        PUSH(m, out, f);
        for (size_t k = out.n - 1; k && out.p[k - 1].worth < out.p[k].worth; k--) { const Fault x = out.p[k]; out.p[k] = out.p[k - 1]; out.p[k - 1] = x; }
    }
    mem_close(&own);
    return out;
}

/// A picture of a place from the side its finding was made from, or the best one, and the place in it.
static bool close_up(Mem *m, Star *s, const BodyOf *b, const Fault *f, size_t w, unsigned threads, SeePhoto *out, V2 *on) {
    if (!f->sided) return fault_close(m, s, b, f, w, threads, out, on);
    const float size = review_size(b->mesh), r = withinf(f->near * 1.5f, size * 0.06f, size * 0.45f);
    V3 corners[8];
    View v = eye_view();
    v.turn = f->way[0];
    v.tilt = f->way[1];
    v.flat = true;
    v.fill = 1.f;
    for (int i = 0; i < 8; i++) for (int k = 0; k < 3; k++) corners[i].c[k] = f->at.at.c[k] + ((i >> k & 1) == 0 ? -r * 0.6f : r * 0.6f);
    const SeeCam cam = see_around(m, corners, 8, &v, (size_t[2]){w, w});
    *out = see_photo(m, b, b->mesh, &cam, (size_t[2]){w, w}, 2, SEE_LIGHT, threads);
    *on = see_at(&cam, f->at.at);
    return true;
}
static const char *stem(Mem *m, const char *rel) {
    const char *slash = strrchr(rel, '/'), *name = slash ? slash + 1 : rel, *dot_ = strrchr(name, '.');
    const size_t n = dot_ && dot_ != name ? (size_t)(dot_ - name) : strlen(name);
    return n ? ask_say(m, "%.*s", (int)n, name) : "model";
}
Doc *glance_call(Mem *m, Star *s, const char *root, const char *rel, const BodyOf *b, bool numbers, bool inline_, unsigned threads) {
    enum { CELL = 300, BAR = 10, TOLD = 3, ACROSS = 5 };
    GlanceNumber is[GLANCE_KINDS];
    if (!faces_of(b->mesh)) return folder_fail(m, ask_say(m, "%s has no triangles to look at", rel));
    GlanceShown shown = {.side = CELL};
    const Faults all_ = glance_shown(m, b, threads, is, &shown);
    // Three, and what goes through what is one of them, however often: each of those is told.
    Faults l = {0};
    Ids own = {0};            // which of its pictures, or SEE_NONE
    size_t kinds = 0, left = shown.more;
    for (size_t i = 0, through = 0; i < all_.n; i++) {
        const bool is_ = !strcmp(all_.p[i].check, glance_words[GLANCE_ENTERS]);
        if (is_ ? !through && kinds == TOLD : kinds == TOLD) { left++; continue; }
        if (!is_ || !through) kinds++;
        PUSH(m, own, is_ && through < shown.n ? (uint32_t)through : SEE_NONE);
        PUSH(m, l, all_.p[i]);
        through += is_;
    }
    const size_t n = l.n;
    Doc *v = stuff_doc_object(m), *list = stuff_doc_list(m);
    for (size_t i = 0; i < n; i++) {
        const Fault *f = &l.p[i];
        Doc *d = stuff_doc_object(m), *at = stuff_doc_list(m);
        for (int k = 0; k < 3; k++) stuff_doc_add(m, at, stuff_doc_real(m, measure_near(f->at.at.c[k], 1000.)));
        stuff_doc_set(m, d, "n", stuff_doc_whole(m, i + 1));
        stuff_doc_set(m, d, "wrong", stuff_doc_text(m, f->check));
        if (*f->part) stuff_doc_set(m, d, "part", stuff_doc_text(m, f->part));
        stuff_doc_set(m, d, "at", at);
        stuff_doc_set(m, d, "sees", stuff_doc_text(m, f->text));
        stuff_doc_add(m, list, d);
    }
    stuff_doc_set(m, v, "says", stuff_doc_text(m, !n ? "nothing stands out" : left ? ask_say(m, "the worst %zu of %zu; guesses from measures: look at each", n, n + left) : "guesses from measures: look at each"));
    stuff_doc_set(m, v, "finds", list);
    if (numbers) {
        Doc *all = stuff_doc_object(m);
        for (int i = 0; i < GLANCE_KINDS; i++) stuff_doc_set(m, all, glance_words[i], stuff_doc_text(m, ask_say(m, "%.3g %s; told from %.3g", (double)is[i].is, is[i].what, (double)is[i].most)));
        stuff_doc_set(m, v, "numbers", all);
    }
    if (!n) return v;
    // The whole of it first, each place marked; then each close by.
    SeePaper p = see_paper(m, (n < ACROSS ? n + 1 : ACROSS) * (CELL + 3) - 3, (n / ACROSS + 1) * (CELL + BAR));
    static const size_t SQUARE[2] = {CELL, CELL};
    const SeeCam whole_ = see_eye(m, b->mesh, l.p[0].sided ? l.p[0].way[0] : 40.f, l.p[0].sided ? l.p[0].way[1] : 14.f, SQUARE, 0.92f);
    for (size_t i = 0; i <= n; i++) {
        SeePhoto shot;
        V2 on;
        if (!i) shot = see_photo(m, b, b->mesh, &whole_, SQUARE, 2, SEE_LIGHT, threads);
        else if (AT(own, i - 1) != SEE_NONE) shot = SPOT(shown.photo, AT(own, i - 1));
        else if (!close_up(m, s, b, &l.p[i - 1], CELL, threads, &shot, &on)) continue;
        const size_t x = i % ACROSS * (CELL + 3), y = i / ACROSS * (CELL + BAR) + BAR;
        see_fill(&p, x, y, CELL, CELL, (Rgba){{58, 60, 66, 255}});
        see_put(&p, &shot, x, y);
        see_say(&p, i ? ask_say(m, "%zu %s", i, l.p[i - 1].check) : "whole", (int64_t)x + 1, (int64_t)y - BAR + 1, 1, (Rgba){{232, 234, 238, 255}});
        if (i && AT(own, i - 1) != SEE_NONE) continue;
        if (i) see_frame(&p, (int64_t)x + whole((double)(on.c[0] * (float)CELL)) - 16, (int64_t)y + whole((double)(on.c[1] * (float)CELL)) - 16, 33, 33, (Rgba){{255, 90, 70, 255}});
        else for (size_t k = 0; k < n; k++) {
            const V2 q = see_at(&whole_, l.p[k].at.at);
            see_say(&p, ask_say(m, "%zu", k + 1), (int64_t)x + whole((double)(q.c[0] * (float)CELL)) - 3, BAR + whole((double)(q.c[1] * (float)CELL)) - 4, 1, (Rgba){{255, 90, 70, 255}});
        }
    }
    const Bytes png = see_png(m, &p);
    const char *out = ask_say(m, ".relay-art/eye/%s.png", stem(m, rel)), *why;
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    stuff_doc_set(m, v, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&p)));
    if (inline_) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
