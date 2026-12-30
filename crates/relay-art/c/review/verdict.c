// See verdict.h.
#include "review/verdict.h"
#include "ask/look.h"
#include "view/folder.h"
#include "view/view.h"

enum { MOST = 10, CELL = 210, BAR = 9 };          // findings an answer has; a picture of the sheet, and the line of words over it
static bool one_of(const char *w, const char *all) {
    size_t n = strlen(w);
    for (const char *p = all; *p; ) { size_t k = strcspn(p, " "); if (k == n && !memcmp(p, w, n)) return true; p += k; p += *p == ' '; }
    return false;
}
/// How much of a finding of `check` a player sees.
static float worth(const char *check, bool error) {
    float w = one_of(check, "torn shows plate inside_out flipped poke clip held hinge facing") ? 85.f
        : one_of(check, "loose through cloth jump slide ground floats open loop expect stretch") ? 65.f
        : one_of(check, "balance coarse untouched unfastened buried loose_end off_centre") ? 35.f
        : one_of(check, "uv_overlap uv_stretch black white weights weight lifeless bake_miss size") ? 30.f
        : one_of(check, "unbaked texel materials pivot") ? 14.f
        : one_of(check, "name collision hull budget") ? 12.f : 10.f;
    return error ? w + 20.f : w * 0.6f;
}
static const char *text_at(Mem *m, const Json *j) { return j && j->kind == JSON_TEXT ? ask_say(m, "%.*s", (int)j->n, j->text) : ""; }
void verdict_known(Mem *m, const Json *found, const char *clip, Faults *out) {
    if (!found || found->kind != JSON_LIST) return;
    for (size_t i = 0; i < found->n; i++) {
        const Json *f = &found->list[i], *of = json_get(f, "of");
        bool error = !strcmp(text_at(m, json_get(f, "severity")), "error");
        const char *check = text_at(m, json_get(f, "check"));
        const char *text = text_at(m, json_get(f, "message"));
        Fault x = {.check = check, .worth = worth(check, error), .stops = error, .part = text_at(m, of ? json_at(of, 0) : NULL), .text = clip ? ask_say(m, "%s: %s", clip, text) : text, .fix = text_at(m, json_get(f, "fix"))};
        const Json *time = json_get(f, "time");
        double t;
        if (clip && time && json_f64(time, &t)) { x.clip = clip; x.time = (float)t; }
        PUSH(m, *out, x);
    }
}

typedef struct { size_t of; Fault found; } Row;
LIST(Row, Rows);
/// A finding of the answer: whose, the worst of its kind, and the others of that kind.
typedef struct { size_t of; Fault found; Rows also; } Said;
LIST(Said, Saids);
static bool before(const Row *a, const Row *b) {
    if (a->found.stops != b->found.stops) return a->found.stops;
    if (rank(a->found.worth) != rank(b->found.worth)) return rank(a->found.worth) > rank(b->found.worth);
    return a->of < b->of;
}
/// Those that are alike stay in the order they came in.
static void sorted(Mem *m, Rows *r) {
    Rows spare = {0};
    if (!r->n) return;
    SIZED(m, spare, r->n);
    for (size_t w = 1; w < r->n; w *= 2) {
        for (size_t a = 0; a < r->n; a += 2 * w) {
            size_t mid = a + w < r->n ? a + w : r->n, end = a + 2 * w < r->n ? a + 2 * w : r->n, i = a, j = mid;
            for (size_t k = a; k < end; k++) spare.p[k] = j < end && (i == mid || before(&r->p[j], &r->p[i])) ? r->p[j++] : r->p[i++];
        }
        Rows t = *r;
        *r = spare;
        spare = t;
    }
}

/// A cell of the sheet: its name, its picture, and the place in it that is meant.
typedef struct { const char *name; SeePhoto shot; bool marked; V2 mark; } Celled;
LIST(Celled, Celleds);
static const char *large(Mem *m, const char *s) {
    char to[256];
    size_t n = 0;
    for (size_t many = 0; s[n] && n < sizeof to - 1; n++) {
        if ((s[n] & 0xc0) != 0x80 && many++ == CELL / 4 - 1) break;
        to[n] = s[n] >= 'a' && s[n] <= 'z' ? (char)(s[n] - 32) : s[n];
    }
    return ask_say(m, "%.*s", (int)n, to);
}
static Celled shot(Mem *m, const BodyOf *b, const char *name, float turn, float tilt, const size_t size[2], float fill, size_t fine, unsigned threads) {
    SeeCam c = see_eye(m, b->mesh, turn, tilt, size, fill);
    return (Celled){.name = name, .shot = see_photo(m, b, b->mesh, &c, size, fine, SEE_LIGHT, threads)};
}
/// One sheet: a thing from four sides, close where it is worst, and as small as in the game; or many things, each once, and close where the
/// worst is.
static SeePaper sheet(Mem *m, Star *star, const VerdictOf *all, size_t n, const Saids *said, unsigned threads) {
    static const size_t SQUARE[2] = {CELL, CELL}, SMALL[2] = {96, 96};
    Celleds top = {0}, last = {0};
    size_t high = CELL;
    if (n == 1) {
        const BodyOf *b = all[0].body;
        Box3 box = {0};
        mesh_box(b->mesh, &box);
        float wide_ = mostf(hypotf(box.hi.c[0] - box.lo.c[0], box.hi.c[1] - box.lo.c[1]), 1e-6f);
        high = place((double)((float)CELL * withinf((box.hi.c[2] - box.lo.c[2]) / wide_ * 1.05f, 0.7f, 1.75f)));
        if (high < 120) high = 120;
        const size_t size[2] = {CELL, high};
        PUSH(m, top, shot(m, b, "FRONT", 0.f, 8.f, size, 0.92f, 2, threads));
        PUSH(m, top, shot(m, b, "3/4", 40.f, 8.f, size, 0.92f, 2, threads));
        PUSH(m, top, shot(m, b, "SIDE", 90.f, 8.f, size, 0.92f, 2, threads));
        PUSH(m, top, shot(m, b, "BACK", 180.f, 8.f, size, 0.92f, 2, threads));
    } else {
        // The worst first, then the rest in the recipe's order.
        Ids order = {0};
        Flags seen = {0};
        SIZED(m, seen, n);
        FILL(seen, 0);
        for (size_t i = 0; i < said->n; i++) for (size_t k = 0; k <= said->p[i].also.n; k++) {
            size_t of = k ? said->p[i].also.p[k - 1].of : said->p[i].of;
            if (!AT(seen, of)) { seen.p[of] = 1; PUSH(m, order, (uint32_t)of); }
        }
        for (size_t i = 0; i < n; i++) if (!seen.p[i]) PUSH(m, order, (uint32_t)i);
        for (size_t i = 0; i < order.n && i < 12; i++) { const BodyOf *b = all[order.p[i]].body; PUSH(m, top, shot(m, b, b->name, 35.f, 18.f, SQUARE, 0.9f, 2, threads)); }
    }
    for (size_t i = 0, k = 0; i < said->n && k < (n == 1 ? 3 : 4); i++) {
        const Fault *f = &said->p[i].found;
        Celled s = {.marked = true};
        if (!f->at.is) continue;
        k++;
        if (!fault_close(m, star, all[said->p[i].of].body, f, CELL, threads, &s.shot, &s.mark)) continue;
        s.name = ask_say(m, "%zu %s", i + 1, *f->part ? f->part : f->check);
        PUSH(m, last, s);
    }
    // As it is met in the game: a figure as high as a tenth of the screen, on a middle ground.
    if (n == 1) PUSH(m, last, shot(m, all[0].body, "IN THE GAME", 40.f, 8.f, SMALL, 0.9f, 3, threads));
    size_t rows = (top.n + 3) / 4, cols = top.n < 4 ? top.n : 4, y = 0;
    if (last.n > cols) cols = last.n;
    SeePaper p = see_paper(m, (cols ? cols : 1) * (CELL + 3) - 3, rows * (high + BAR + 3) + (last.n ? CELL + BAR + 3 : 0) - 3);
    for (size_t r = 0; r < rows + (last.n > 0); r++) {
        const Celleds *of = r < rows ? &top : &last;
        size_t from = r < rows ? r * 4 : 0, h = r < rows ? high : CELL;
        for (size_t i = 0; from + i < of->n && (r == rows || i < 4); i++) {
            const Celled *s = &of->p[from + i];
            size_t x = i * (CELL + 3), w = s->shot.w < CELL ? s->shot.w : CELL, t = s->shot.h < h ? s->shot.h : h;
            see_fill(&p, x, y + BAR, CELL, h, (Rgba){{58, 60, 66, 255}});
            see_put(&p, &s->shot, x + (CELL - w) / 2, y + BAR + (h - t) / 2);
            see_say(&p, large(m, s->name), (int64_t)x + 1, (int64_t)y + 1, 1, (Rgba){{232, 234, 238, 255}});
            if (s->marked) see_frame(&p, (int64_t)x + whole((double)(s->mark.c[0] * (float)CELL)) - 14, (int64_t)(y + BAR) + whole((double)(s->mark.c[1] * (float)h)) - 14, 29, 29, (Rgba){{255, 90, 70, 255}});
        }
        y += h + BAR + 3;
    }
    return p;
}

static double number(const Doc *d, const char *k) {
    const Doc *x = stuff_doc_get(d, k);
    double out = 0.;
    if (x && x->kind == JSON_NUMBER) { Json j = {.kind = JSON_NUMBER, .n = x->n, .text = x->text}; json_f64(&j, &out); }
    return out;
}
static const char *stem(Mem *m, const char *rel) {
    const char *slash = strrchr(rel, '/'), *name = slash ? slash + 1 : rel, *dot_ = strrchr(name, '.');
    size_t n = dot_ && dot_ != name ? (size_t)(dot_ - name) : strlen(name);
    return n ? ask_say(m, "%.*s", (int)n, name) : "review";
}
Doc *verdict_of(Mem *m, const char *root, const char *rel, bool file, const VerdictOf *all, size_t n, const Leaves *leaves, const VerdictBrief *brief, bool inline_, unsigned threads) {
    Rows rows = {0};
    Saids said = {0};
    size_t waived = 0, stops = 0, unmet = brief ? brief->unmet : 0;
    if (!n) return folder_fail(m, ask_say(m, "%s makes nothing to review: no asset has done()", rel));
    for (size_t i = 0; i < n; i++) for (size_t k = 0; k < all[i].found.n; k++) {
        const Fault *f = &all[i].found.p[k];
        if (f->stops && leave_stands(leaves, all[i].body->name, f->check, f->part, f->text)) { waived++; continue; }
        if (f->worth > 0.f) PUSH(m, rows, ((Row){i, *f}));
    }
    sorted(m, &rows);
    // The same fault of many things and parts is one finding: the worst, and where else.
    for (size_t i = 0; i < rows.n; i++) {
        size_t k = 0;
        while (k < said.n && (strcmp(said.p[k].found.check, rows.p[i].found.check) || said.p[k].found.stops != rows.p[i].found.stops)) k++;
        if (k < said.n) PUSH(m, said.p[k].also, rows.p[i]);
        else { PUSH(m, said, ((Said){rows.p[i].of, rows.p[i].found, {0}})); stops += rows.p[i].found.stops; }
    }
    size_t many = said.n, better = many - stops, first = stops + unmet;
    if (said.n > MOST) said.n = MOST;
    SeePaper paper = sheet(m, star_open(m, NULL), all, n, &said, threads);
    Bytes png = see_png(m, &paper);
    const char *out = ask_say(m, ".relay-art/review/%s.png", stem(m, rel)), *why;
    if (!folder_write(m, root, out, png.p, png.n, &why)) return folder_fail(m, why);
    Doc *list = stuff_doc_list(m), *v = stuff_doc_object(m);
    for (size_t k = 0; k < said.n; k++) {
        const Said *r = &said.p[k];
        const Fault *f = &r->found;
        Doc *d = stuff_doc_object(m);
        stuff_doc_set(m, d, "n", stuff_doc_whole(m, k + 1));
        stuff_doc_set(m, d, "check", stuff_doc_text(m, f->check));
        if (n > 1) stuff_doc_set(m, d, "of", stuff_doc_text(m, all[r->of].body->name));
        if (*f->part) stuff_doc_set(m, d, "part", stuff_doc_text(m, f->part));
        stuff_doc_set(m, d, "sees", stuff_doc_text(m, f->text));
        if (*f->fix) stuff_doc_set(m, d, "fix", stuff_doc_text(m, f->fix));
        if (f->stops) stuff_doc_set(m, d, "stops", stuff_doc_true(m, true));
        BodyNames also = {0};
        for (size_t i = 0; i < r->also.n; i++) {
            const Row *o = &r->also.p[i];
            const char *of = o->of != r->of ? all[o->of].body->name : "", *part = o->found.part, *clip = o->found.clip ? o->found.clip : "", *x = ask_say(m, "%s%s%s%s%s", of, *of && *part ? " " : "", part, (*of || *part) && *clip ? " " : "", clip);
            size_t j = 0;
            while (j < also.n && strcmp(also.p[j], x)) j++;
            if (*x && j == also.n) PUSH(m, also, x);
        }
        if (also.n > 5) { also.p[4] = ask_say(m, "%zu more", also.n - 4); also.n = 5; }
        const char *joined = "";
        for (size_t i = 0; i < also.n; i++) joined = ask_say(m, "%s%s%s", joined, i ? ", " : "", also.p[i]);
        if (also.n) stuff_doc_set(m, d, "also", stuff_doc_text(m, joined));
        stuff_doc_add(m, list, d);
    }
    const char *verdict = first ? (first == 1 ? "not done: 1 thing to put right first" : ask_say(m, "not done: %zu things to put right first", first))
        : better ? ask_say(m, "fit to use; %zu thing%s would make it better", better, better == 1 ? "" : "s") : "nothing found: look at the sheet, and it is done";
    // Of a file nobody knows what it was to be: a raw shape has no fault either.
    if (file && !first) verdict = better ? ask_say(m, "nothing broken; %zu thing%s would make it better; whether it looks finished only the sheet shows", better, better == 1 ? "" : "s") : "nothing broken; whether it looks finished only the sheet shows";
    stuff_doc_set(m, v, "verdict", stuff_doc_text(m, verdict));
    stuff_doc_set(m, v, "done", stuff_doc_true(m, !first));
    stuff_doc_set(m, v, "findings", list);
    if (many > MOST) stuff_doc_set(m, v, "more", stuff_doc_whole(m, many - MOST));
    if (waived) stuff_doc_set(m, v, "accepted", stuff_doc_whole(m, waived));
    if (brief) stuff_doc_set(m, v, "brief", brief->said);
    else if (!file) stuff_doc_set(m, v, "brief", stuff_doc_text(m, "none: art_brief says what this must be, and holds art_export to it"));
    if (n > 1) {
        double tris = 0., draws = 0., mb = 0.;
        for (size_t i = 0; i < n; i++) { tris += number(all[i].cost, "tris"); draws += number(all[i].cost, "draw_calls"); mb += number(all[i].cost, "texture_mb"); }
        Doc *c = stuff_doc_in(m, v, "cost");
        stuff_doc_set(m, c, "things", stuff_doc_whole(m, n));
        stuff_doc_set(m, c, "tris", stuff_doc_real(m, tris));
        stuff_doc_set(m, c, "draw_calls", stuff_doc_real(m, draws));
        stuff_doc_set(m, c, "texture_mb", stuff_doc_real(m, round(mb * 10.) / 10.));
    } else stuff_doc_set(m, v, "cost", stuff_doc_copy(m, all[0].cost));
    stuff_doc_set(m, v, "path", stuff_doc_text(m, out));
    stuff_doc_set(m, v, "tokens", stuff_doc_whole(m, see_tokens(&paper)));
    if (inline_) stuff_doc_set(m, v, "png_base64", view_base64(m, &png));
    return v;
}
