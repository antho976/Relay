// Small files for phones and the web, as `export` and `convert` write them (c/small): what is asked of them, what goes in, and what is told of what came out.
#include "ask/look.h"
#include "probe/pack.h"
#include "service/figure.h"
#include "service/small.h"

const char *service_small_ask(Mem *m, const Tree *req, bool web, unsigned threads, ServiceSmall *out) {
    const Tree *class = jot_get(req, "small");
    double x;
    Text t;
    *out = (ServiceSmall){.is = web || !jot_none(class), .want = {.plain = !web, .threads = threads}};
    if (jot_word(class, &t)) {
        size_t i = 0;
        while (i < SLIM_CLASSES && !jot_alike(t, jot_t(slim_BUDGETS[i].name))) i++;
        if (i == SLIM_CLASSES) return jot_fmt(m, "small is \"far\", \"prop\", \"hero\" or \"figure\", not %s", jot_quoted(m, t));
        out->want.class = (SlimClass)i;
    } else if (!jot_none(class) && !jot_yes(class)) return "small is \"far\", \"prop\", \"hero\" or \"figure\"";
    if (jot_f64(jot_get(req, "kb"), &x)) { if (!(x >= 4. && x <= 100000.)) return "kb is how many kilobytes a file may have: 4 to 100000"; out->want.kb = (size_t)x; }
    if (jot_f64(jot_get(req, "tris"), &x)) { if (!(x >= 12. && x <= 1000000.)) return "tris is how many triangles each model may have: 12 to 1000000"; out->want.tris = (size_t)x; }
    if (jot_f64(jot_get(req, "side"), &x)) { if (x != 128. && x != 256. && x != 512. && x != 1024. && x != 2048. && x != 4096.) return "side is how wide its sheet is in pixels: 128, 256, 512, 1024, 2048 or 4096"; out->want.side = (uint32_t)x; }
    if (jot_word(jot_get(req, "together"), &t)) out->together = jot_word_of(m, t);
    if (!out->is && (out->want.kb || out->want.tris || out->want.side || out->together)) return "kb, tris, side and together are for small files: say small=\"prop\" too, or engine=\"web\"";
    if (out->together) for (const char *p = out->together; *p; p++) if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '-')) return "together is the name of one file for all of it: letters, digits, _ and -";
    out->want.name = out->together;
    return NULL;
}
static double kb(size_t n) { return round((double)n / 1024. * 10.) / 10.; }
Tree *service_small_said(Mem *m, const SlimReport *r) {
    Tree *v = jot_object(m), *things = jot_list(m), *pics = jot_list(m), *notes = jot_list(m);
    const bool one = r->things.n == 1;
    jot_set(m, v, "class", jot_words(m, jot_t(slim_BUDGETS[r->class].name)));
    jot_set(m, v, "kb", jot_real(m, kb(r->bytes)));
    jot_set(m, v, "of_kb", jot_whole(m, (int64_t)r->kb));
    jot_set(m, v, "was_kb", jot_real(m, kb(r->before)));
    jot_set(m, v, "card_kb", jot_real(m, kb(r->card)));
    jot_set(m, v, "draws", jot_whole(m, (int64_t)r->draws));
    for (size_t i = 0; i < r->things.n; i++) {
        const SlimThing *t = &r->things.p[i];
        Tree *o = one ? v : jot_object(m), *far = jot_list(m);
        if (!one) jot_set(m, o, "asset", jot_words(m, jot_t(t->name)));
        jot_set(m, o, "tris", jot_whole(m, (int64_t)t->tris));
        if (t->tris_before != t->tris) jot_set(m, o, "tris_were", jot_whole(m, (int64_t)t->tris_before));
        for (int k = 0; k < 2; k++) if (t->far[k]) jot_push(m, far, jot_whole(m, (int64_t)t->far[k]));
        if (far->n) jot_set(m, o, "lods", far);
        if (!one) { if (t->draws != 1) jot_set(m, o, "draws", jot_whole(m, (int64_t)t->draws)); jot_push(m, things, o); }
    }
    if (!one) jot_set(m, v, "models", things);
    if (r->clips) jot_set(m, v, "clips_kb", jot_real(m, kb(r->clips)));
    for (size_t i = 0; i < r->pictures.n; i++) { const SlimPicture *p = &r->pictures.p[i]; jot_push(m, pics, jot_say(m, "%s %s %ux%u %.1f KB", p->is, p->how, p->wide, p->high, (double)p->bytes / 1024.)); }
    if (pics->n) jot_set(m, v, "pictures", pics);
    for (size_t i = 0; i < r->notes.n; i++) { bool had = false; for (size_t k = 0; k < notes->n; k++) had |= jot_is(notes->p[k].is, r->notes.p[i]); if (!had) jot_push(m, notes, jot_words(m, jot_t(r->notes.p[i]))); }
    if (r->kb && !r->pictures.n && r->bytes > r->kb * 1024) jot_push(m, notes, jot_words(m, jot_t("its mesh alone is more than that: fewer tris")));
    if (notes->n) jot_set(m, v, "notes", notes);
    return v;
}
const char *service_small_of(Mem *m, const ServiceSmall *how, const char *const *names, const Bytes *files, size_t n, ServiceMade *out) {
    LIST(SlimFile, Files);
    Mem own;
    mem_open(&own);
    Files l = {0};
    const char *why = NULL;
    SlimReport r = {0};
    *out = (ServiceMade){0};
    for (size_t i = 0; i < n && !why; i++) {
        Bytes b = {0};
        bytes_put(&own, &b, files[i].p, files[i].n);
        why = probe_plain(&own, &b, false);
        PUSH(&own, l, ((SlimFile){names[i], b.p, b.n}));
    }
    if (!why) why = slim_glb(&own, l.p, n, &how->want, &out->glb, out->far, &r);
    if (!why) { out->said = service_small_said(&own, &r); for (int k = 0; k < 2; k++) out->tris[k + 1] = r.things.p[0].far[k]; out->tris[0] = r.things.p[0].tris; }
    MEM_KEEP(m, &own, MEM_ROOT(*out), MEM_ROOT(why));
    return why;
}

const char *service_ktx(Mem *m, const uint8_t *file, size_t n, const char *how, const char *name, double fine, unsigned threads, Bytes *out, Tree **said) {
    static const struct { const char *is; SlimHow how; int side; } HOW[] = {{"etc1s", SLIM_ETC1S, 0}, {"uastc", SLIM_UASTC, 0}, {"astc4", SLIM_ASTC, 4}, {"astc5", SLIM_ASTC, 5}, {"astc6", SLIM_ASTC, 6}, {"astc8", SLIM_ASTC, 8}};
    Picture p;
    const char *why, *stem = strrchr(name, '/') ? strrchr(name, '/') + 1 : name;
    // Its name says what it is of, as this tool names its own: T_Crate_N, T_Crate_ORM.
    const char *dot = strrchr(stem, '.');
    const Text base = {stem, dot ? (size_t)(dot - stem) : strlen(stem)};
    const bool ways = jot_ends(base, "_N") || jot_ends(base, "_normal"), numbers = jot_ends(base, "_ORM") || jot_ends(base, "_rough") || jot_ends(base, "_metal") || jot_ends(base, "_ao") || jot_ends(base, "_height");
    size_t at = 0;
    if (!how) how = ways ? "uastc" : "etc1s";
    while (at < sizeof HOW / sizeof *HOW && strcmp(HOW[at].is, how)) at++;
    if (at == sizeof HOW / sizeof *HOW) return jot_fmt(m, "pictures is \"etc1s\" (smallest), \"uastc\" (near to what it was), or for phones alone \"astc4\", \"astc5\", \"astc6\", \"astc8\", not \"%s\"", how);
    if (!look_picture(m, file, n, &p, &why)) return why;
    if (p.wide % 4 || p.high % 4) return jot_fmt(m, "a .ktx2 has sides of whole fours, and this is %zu x %zu", p.wide, p.high);
    SlimPic of = {.wide = (uint32_t)p.wide, .high = (uint32_t)p.high};
    bool clear = false;
    bytes_put(m, &of.px, p.px, p.wide * p.high * 4);
    for (size_t i = 3; i < of.px.n; i += 4) clear |= of.px.p[i] != 255;
    if ((why = slim_ktx(m, &of, &(SlimAsk){.how = HOW[at].how, .side = HOW[at].side, .is = ways ? SLIM_NORMAL : numbers ? SLIM_DATA : SLIM_COLOR, .clear = clear, .fine = (int)fine, .threads = threads}, out))) return why;
    SlimPic back;
    SlimTold told;
    if ((why = slim_unktx(m, out->p, out->n, 0, &back, &told))) return why;
    double off = 0.;
    for (size_t i = 0; i < of.px.n; i++) if (i % 4 < 3 || clear) { const double d = (double)of.px.p[i] - (double)back.px.p[i]; off += d * d; }
    Tree *v = jot_object(m);
    jot_set(m, v, "pictures", jot_words(m, jot_t(how)));
    jot_set(m, v, "of", jot_words(m, jot_t(ways ? "normal" : numbers ? "numbers" : "color")));
    jot_set(m, v, "size", jot_say(m, "%zux%zu, %u sizes", p.wide, p.high, told.levels));
    jot_set(m, v, "kb", jot_real(m, kb(out->n)));
    jot_set(m, v, "was_kb", jot_real(m, kb(n)));
    jot_set(m, v, "card_kb", jot_real(m, kb(told.card)));
    // As others tell it; 35 is good, 40 one does not see.
    jot_set(m, v, "db", jot_real(m, off > 0. ? round(100. * log10(65025. * (double)of.px.n * (clear ? 1. : .75) / off)) / 10. : 99.));
    *said = v;
    return NULL;
}
