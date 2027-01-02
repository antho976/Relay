// The few faults that whoever made a file has to hear of at the first look at it, since the picture is wrong by them or an engine will show what the picture does not:
// faces wound against their normals, backs that one sees, no UVs under a picture, a picture that cannot be read, a normal picture that is none or is turned over, normals that
// are nothing, all metal because nobody said it is not, a size no thing has. All is measured elsewhere (form.c, skin.c, skin_of/); here is only from how much on it is told.
// What a model may well have on purpose is `check`'s to tell, and so is what is small: a word that is not true costs more here than one that is missing.
#include "probe/great.h"

#define F(...) jot_fmt(m, __VA_ARGS__)
// Of the 114 sound models of Khronos and Poly Haven and the 32 of round 7, the most that any has: HANDOVER-lookfirst.md.
static const double AGAINST = .02, NOTHING = .02, STUFF = .05;
static const float BACKS[PROBE_BACKS] = {[PROBE_HOLE] = .05f, [PROBE_SHEET] = .05f, [PROBE_INSIDE] = .02f, [PROBE_TURNED] = .02f, [PROBE_THROUGH] = .05f};
static const float WIDE = .15f;             // of its length: a hole so far round
static const float HUGE_ = 2000.f, TINY = .001f;

static const char *share_(Mem *m, double x) { x *= 100.; return x >= 10. ? F("%.0f %%", x) : F("%.2g %%", x); }
static void told(Mem *m, ProbeGreats *l, const char *check, const char *text, const ProbeSpots *at, double worth) {
    PUSH(m, *l, ((ProbeGreat){.check = check, .text = text, .at = at && at->n ? at->p[0].at : v3(0.f, 0.f, 0.f), .placed = at && at->n, .worth = worth}));
}
/// Where most of them lie: not between two places, but at the one nearest to the middle of the largest heap.
static ProbeSpots heaped(Mem *m, const ProbeSpots *l, float big) {
    ProbeSpots o = {0};
    const ProbeSpots g = probe_grouped(m, l, .08f * big);
    if (!g.n) return o;
    size_t best = 0;
    for (size_t i = 1; i < l->n; i++) if (len(sub(l->p[i].at, g.p[0].at)) < len(sub(AT(*l, best).at, g.p[0].at))) best = i;
    PUSH(m, o, AT(*l, best));
    return o;
}
static const ProbeFind *found(const ProbeFinds *l, const char *check) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].check, check)) return &l->p[i]; return NULL; }
static const ProbeMat *mat_of(const ProbeFile *f, size_t part) { const uint32_t i = AT(f->parts, part).mat; return i < f->mats.n ? &f->mats.p[i] : NULL; }
/// What a part is called by who made it: its stuff where the node is one of many of it, or has no name.
static const char *called(const ProbeFile *f, size_t part) { const ProbeMat *x = mat_of(f, part); return x && x->name && *x->name ? x->name : AT(f->parts, part).name; }

/// Faces wound against their normals. True: they are of what is drawn from one side only, so that the backs one sees are these.
static bool against(Mem *m, const ProbeFile *f, const ProbeForm *s, ProbeGreats *out) {
    const ProbeWays w = probe_ways(m, f);
    Reals seen = {0};
    double all = 0., much = 0., none = 0.;
    size_t faces = 0, of = 0, parts = 0;
    ProbeSpots at = {0};
    const char *names = "", *bare = NULL;
    bool one = false, inward = true, outward = true;
    // As one sees it: a lining nobody looks at is no matter of a first look.
    SIZED(m, seen, f->parts.n);
    FILL(seen, 0.);
    for (size_t t = 0; t < s->seen.looks.n; t++) { const uint32_t own = AT(s->tri, t); if (AT(w.wrong, own)) AT(seen, AT(f->part, own)) += (double)s->seen.looks.p[t]; }
    for (size_t i = 0; i < s->seen.wrong.n; i++) { const uint32_t own = AT(s->tri, s->seen.wrong.p[i].tri); if (AT(w.wrong, own)) AT(seen, AT(f->part, own)) += 1.; }
    for (size_t i = 0; i < f->parts.n; i++) all += w.p[i].area;
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbeWay *x = &w.p[i];
        const double shown = seen.p[i] / most((double)s->seen.shown, 1.);
        const ProbeMat *mat = mat_of(f, i);
        if (x->none * x->area > NOTHING * all) { none += x->none * x->area / all; if (!bare) bare = called(f, i); }
        // Much of a part, or much of the whole: a few crumpled places of a cloth are check's.
        if (x->meant || !(x->turned > .15) || !(shown > .25 * AGAINST) || !(x->turned * x->area > .25 * AGAINST * all)) continue;
        much += most(shown, x->turned * x->area / all);
        faces += x->many;
        of += x->faces;
        if (++parts <= 3) names = F("%s%s%s", names, *names ? ", " : "", called(f, i));
        one |= !(mat && mat->both);
        inward &= x->out < 0.;
        outward &= x->out > 0.;
        for (size_t k = 0; k < x->at.n; k++) PUSH(m, at, x->at.p[k]);
    }
    // One is enough: an engine's glow spreads it over the whole screen, and a smoothed normal takes it to the next.
    size_t nan[2] = {0, 0}, all_ = 0;
    const char *whose[2] = {NULL, NULL};
    for (size_t i = 0; i < f->parts.n; i++) {
        const ProbePart *p = &f->parts.p[i];
        all_ += p->points;
        nan[0] += p->nan_way; nan[1] += p->nan_uv;
        if (p->nan_way && !whose[0]) whose[0] = called(f, i);
        if (p->nan_uv && !whose[1]) whose[1] = called(f, i);
    }
    if (nan[0]) told(m, out, "nan", F("the normals of %zu of %zu points (%s) are no number (NaN): black or glaring spots in an engine. Mostly a face without area, whose length of 0 was divided by: leave such faces out of the sum", nan[0], all_, whose[0]), NULL, .9);
    if (nan[1]) told(m, out, "nan_uv", F("the UVs of %zu of %zu points (%s) are no number (NaN): their faces show no picture. Give them a place in it", nan[1], all_, whose[1]), NULL, .8);
    if (none > 0. && !nan[0]) told(m, out, "normals", F("%s of the surface (%s) has normals that are 0 or no number: black, or gone, in an engine; make each point's normal anew and one long", share_(m, none), bare), NULL, none);
    if (!(much > AGAINST)) return false;
    const ProbeSpots where = heaped(m, &at, s->big);
    told(m, out, "against", F("%zu of the %zu faces of %s%s look the other way than their own normals: %s. %s", faces, of, names, parts > 3 ? F(" and %zu more", parts - 3) : "",
        one ? "a game draws nothing there, or black" : "a game lights them from behind, so they are dark where they should be bright",
        inward ? "They are wound backwards: swap two corners of each (a, b, c to a, c, b)" : outward ? "The faces look outward and the normals inward: turn the normals over (-n)" : "Swap two corners of each (a, b, c to a, c, b), or turn those normals over"), &where, much);
    return one && much > AGAINST;
}
/// Where the others of a list lie, but for the one at the place that is told of: so many that one need not look again for the next. " (others at ..)", or nothing.
static const char *others_(Mem *m, const ProbeSpots *at, V3 told_) {
    const char *t = "";
    size_t near = 0, n = 0;
    for (size_t i = 1; i < at->n; i++) if (len(sub(at->p[i].at, told_)) < len(sub(AT(*at, near).at, told_))) near = i;
    for (size_t i = 0; i < at->n && n < 3; i++) if (i != near) { t = F("%s%s%s", t, n ? ", " : "", probe_at(m, at->p[i].at)); n++; }
    return n ? F(" (others at %s)", t) : "";
}
/// Backs that one sees, of what is drawn from one side only.
static void backs(Mem *m, const ProbeFile *f, const ProbeForm *s, const ProbeFinds *l, ProbeGreats *out) {
    static const char *const CHECK[PROBE_BACKS] = {"hole", "one_sided", "inside_out", "turned", "through"};
    static const char *const SAYS[PROBE_BACKS] = {"through an open edge at the inside of it", "at the back of open sheets", "at pieces that are inside out", "at faces wound the other way than those beside them", "at an inner wall that comes out through the outer one"};
    static const char *const MEND[PROBE_BACKS] = {NULL, NULL, "Swap two corners of each of its faces (a, b, c to a, c, b)", "Wind them as those beside them (a, b, c to a, c, b)", "Make the wall thicker, or push the inner one less far out"};
    int best = -1;
    for (int k = 0; k < PROBE_BACKS; k++) if (SPOT(s->back, k) > SPOT(BACKS, k) && found(l, CHECK[k]) && (best < 0 || s->back[k] > SPOT(s->back, best))) best = k;
    // Of a closed piece that is inside out there is no doubt, however small it is beside the rest.
    const ProbeFind *shut = best < 0 && s->turned > .001f ? found(l, CHECK[PROBE_INSIDE]) : NULL;
    if (shut) {
        const ProbeSpots at = heaped(m, &shut->at, s->big);
        const bool one = shut->at.n == 1;
        told(m, out, CHECK[PROBE_INSIDE], F("%s closed piece%s of %s%s inside out: a game shows the far side and not the near one. %s", one ? "a" : F("%zu", shut->at.n), one ? "" : "s", at.n ? called(f, at.p[0].part) : "it", one ? " is" : F("%s are", others_(m, &shut->at, at.n ? at.p[0].at : v3(0.f, 0.f, 0.f))), MEND[PROBE_INSIDE]), &at, (double)s->turned);
    }
    // A wide one is a fault however little of it one sees from where one goes round: of a figure whose neck was open 59 cm round under its collar that was .04 %.
    const ProbeSpots wide_ = {.p = (ProbeSpot *)&s->gapes, .n = 1, .cap = 1};
    if (best < 0 && s->gapes.much > WIDE * s->big) {
        const char *name = called(f, s->gapes.part);
        told(m, out, CHECK[PROBE_HOLE], F("%s is open there, %s round, and one looks into it: a game draws no face from behind. Close it, or make %s doubleSided if one is meant to see in", name, probe_mm(m, (double)s->gapes.much), name), &wide_, (double)s->back[PROBE_HOLE]);
    }
    if (best < 0) return;
    // The place where most of them are seen, and whose they are.
    ProbeSpots at = {0};
    for (size_t i = 0; i < s->seen.wrong.n; i++) PUSH(m, at, ((ProbeSpot){s->seen.wrong.p[i].at, 1.f, 1, AT(f->part, AT(s->tri, s->seen.wrong.p[i].tri)), NULL}));
    const ProbeSpots where = heaped(m, &at, s->big);
    const char *name = where.n ? called(f, where.p[0].part) : "it";
    const ProbeFind none = {0}, *all = best == PROBE_INSIDE ? found(l, CHECK[PROBE_INSIDE]) : &none;
    told(m, out, SPOT(CHECK, best), F("from one side %s of what one sees is backs, which a game leaves out: one looks %s (%s). %s", share_(m, (double)s->back[best]), all->at.n > 1 ? F("at one of %zu pieces that are inside out%s", all->at.n, others_(m, &all->at, where.n ? where.p[0].at : v3(0.f, 0.f, 0.f))) : SPOT(SAYS, best), name, best == PROBE_HOLE ? F("Close it, or make %s doubleSided", name) : best == PROBE_SHEET ? F("Make %s doubleSided", name) : SPOT(MEND, best)), &where, (double)s->back[best]);
}
static void worn(Mem *m, const ProbeFile *f, const ProbeForm *s, const Picture *const *pictures, bool turned_, unsigned threads, ProbeGreats *out) {
    ProbeFinds l = {0};
    probe_worn(m, f, s, pictures, STUFF, threads, &l);
    for (size_t i = 0; i < l.n; i++) {
        const ProbeFind *x = &l.p[i];
        // Fine and coarse that disagree may be two weaves laid over each other, which is no fault: check's to tell.
        if (!strcmp(x->check, "normal_mixed")) continue;
        // Where faces are turned or their normals are, a sound picture reads the other way too: that is mended first.
        if (turned_ && !strncmp(x->check, "normal_", 7)) continue;
        const uint32_t part = x->at.n ? x->at.p[0].part : PROBE_NONE;
        const char *name = part < f->parts.n ? called(f, part) : "it", *text = F("%s. To mend it: %s", x->message, x->fix);
        // Those that say places say them as `check` has them, z up.
        if (!strcmp(x->check, "uv")) text = F("%s has a picture and no UVs, so none of it lies there: unwrap it, or write TEXCOORD_0", name);
        else if (!strcmp(x->check, "normal_mirrored")) text = F("%s: its normal picture is wrong on the mirrored UV pieces or on the others, so dents read as bumps there: turn green over on those (check says which)", name);
        // One fault in several stuffs is one line.
        bool had = false;
        for (size_t k = 0; k < out->n && !had; k++) if (!strcmp(out->p[k].check, x->check)) { had = true; if (!strstr(out->p[k].text, " (so too ")) out->p[k].text = F("%s (so too %s)", out->p[k].text, name); }
        const bool shape = !strcmp(x->check, "uv") || !strcmp(x->check, "picture");
        if (!had) told(m, out, x->check, text, NULL, shape ? .5 : !strcmp(x->check, "metal_unsaid") ? .3 : .1);
    }
}
ProbeGreats probe_great(Mem *to, const ProbeFile *f, const Picture *const *pictures, unsigned threads) {
    ProbeGreats out = {0}, best = {0};
    if (!f->tris.n) return out;
    Mem own, *m = &own;
    mem_open(m);
    ProbeFinds l = {0};
    const ProbeForm s = probe_sides(m, f, threads, &l);
    if (!against(m, f, &s, &out)) backs(m, f, &s, &l, &out);
    bool turned_ = false;
    for (size_t i = 0; i < out.n; i++) turned_ |= !strcmp(out.p[i].check, "against") || !strcmp(out.p[i].check, "inside_out") || !strcmp(out.p[i].check, "one_sided") || !strcmp(out.p[i].check, "turned") || !strcmp(out.p[i].check, "nan");
    worn(m, f, &s, pictures, turned_, threads, &out);
    if (s.big > HUGE_ || s.big < TINY) told(m, &out, "size", F("it is %s long: a .glb is in metres. Was it made in %s? Scale its points", probe_mm(m, (double)s.big), s.big > HUGE_ ? "millimetres or centimetres" : "kilometres"), NULL, .4);
    while (best.n < out.n) {
        size_t k = 0;
        for (size_t i = 1; i < out.n; i++) if (out.p[i].worth > out.p[k].worth) k = i;
        PUSH(m, best, out.p[k]);
        out.p[k].worth = -1.;
    }
    MEM_KEEP(to, &own, MEM_ROOT(best));
    return best;
}
