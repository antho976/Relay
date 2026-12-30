#include "keys/keys.h"

// Poses told of the parts of a body, and the way between them. What a part is told at a time is all of it then; between two poses each bone, and each
// end that was told a place, goes its own smooth way. An end goes round the joint its limb hangs on, not straight through the air; a foot that goes
// from one place on the floor to another is lifted on the way; and legs nothing is said of stay where they stood, whatever the body does.

LIST(Keys, KeysList);
typedef struct { double t; REase ease; V3 off; float fold; const RSpot *to; bool free; } LeadAt;
LIST(LeadAt, LeadAts);
/// One end that is led somewhere. `slides`: a bone alone has no limb to be led by; it goes there itself.
typedef struct { KeysRow row; bool leg, slides; LeadAts at; const char *name; float short_; double when; } Lead;
LIST(Lead, Leads);
typedef struct {
    Mem *mem, *m; const KeysBody *b; NearAsk near;
    KeysList turns, moves;      // of each joint
    Leads leads;
    Flags told;                 // of each row: something is said of it
} Posing;

/// `from`: where the part hangs, from the middle of the body: with no side of its own, out is away from that.
static bool way_of(const char *w, int side, V3 from, float size, V3 *out) {
    static const struct { const char *w; V3 v; } ALL[] = {{"ahead", {{0.f, -1.f, 0.f}}}, {"back", {{0.f, 1.f, 0.f}}}, {"left", {{1.f, 0.f, 0.f}}}, {"right", {{-1.f, 0.f, 0.f}}}, {"up", {{0.f, 0.f, 1.f}}}, {"down", {{0.f, 0.f, -1.f}}}};
    for (size_t i = 0; i < 6; i++) if (!strcmp(w, ALL[i].w)) { *out = ALL[i].v; return true; }
    const V3 away = side ? v3((float)side, 0.f, 0.f) : v3(from.c[0], from.c[1], 0.f);
    if (!side && len(away) < 0.02f * size) return false;
    *out = mul(unit(away), strcmp(w, "in") ? 1.f : -1.f);
    return true;
}
/// What turns `d` toward a way; false: it already lies along it.
static bool hinge_of(V3 d, V3 way, V3 *out) { const V3 x = cross(d, way); if (len(x) < 0.17f) return false; *out = unit(x); return true; }
/// What is said of a part, laid on its bones: `now`: for each joint its turn in this pose, `is` whether it has one.
static bool said_of(Posing *s, const KeysRow *r, const RPosedPart *a, Quats now, Flags is, V3 *off, float *fold, bool *led, const char **why) {
    const size_t n = r->bones.n;
    for (size_t i = 0; i < a->says.n; i++) {
        const RPosedSay *q = &a->says.p[i];
        const char *how = member_text(s->m, q->how), *w = member_text(s->m, q->way);
        const bool lean = !strcmp(how, "lean"), curl = !strcmp(how, "curl"), twist = !strcmp(how, "twist");
        if (!strcmp(how, "rest")) { for (size_t k = r->from; k < n; k++) AT(is, AT(r->bones, k)) = 1; continue; }
        if (!strcmp(how, "fold")) { *fold *= (float)q->much; *led = true; continue; }
        V3 way = v3(0.f, 0.f, 0.f), about;
        if (*w && !way_of(w, r->side, sub(r->root, AT(s->b->rest, s->b->body).t), s->b->size, &way)) { *why = rig_words(s->m, "%s has no side to go %s of: say left or right", r->name, w); return false; }
        if (!strcmp(how, "move")) { *off = add(*off, mul(way, (float)q->much)); *led = true; continue; }
        const size_t many = curl || twist ? n - r->from : 1;
        const V3 d = lean && r->front ? v3(0.f, 0.f, 1.f) : curl && many > 1 ? r->line : curl && r->front ? v3(0.f, 0.f, 1.f) : r->way;
        if (twist) about = d;
        else if (!hinge_of(d, way, &about)) { *why = rig_words(s->m, "%s already points %s or straight away from it, so it cannot tell over which side to %s: say another way", r->name, w, how); return false; }
        const Quat one = turn_by(about, (float)q->much / (float)many);
        for (size_t k = r->from; k < r->from + many; k++) { const size_t j = AT(r->bones, k); AT(now, j) = quat_norm(quat_mul(one, AT(now, j))); AT(is, j) = 1; }
    }
    if (a->rot.is) { const size_t j = AT(r->bones, r->from); AT(now, j) = quat_norm(quat_mul(quat_euler(a->rot.v), AT(now, j))); AT(is, j) = 1; }
    return true;
}
static bool read_poses(Posing *s, const RPosed *a, double whole_, const char **why) {
    const Figure *f = s->b->f;
    const size_t n = f->joints.n;
    Mem *m = s->m;
    Quats now = {0};
    Flags is = {0};
    SIZED(m, now, n);
    SIZED(m, is, n);
    SIZED(m, s->turns, n);
    SIZED(m, s->moves, n);
    FILL(s->turns, (Keys){0});
    FILL(s->moves, (Keys){0});
    SIZED(m, s->told, s->b->rows.n);
    FILL(s->told, 0);
    LIST(const RPosedAt *, Order);
    Order order = {0};
    for (size_t i = 0; i < a->at.n; i++) {
        const double t = a->at.p[i].t;
        if (t < -1e-6 || t > whole_ + 1e-3) { *why = rig_words(m, "a pose at %.2f s is outside the clip's %.2f seconds", t, whole_); return false; }
        PUSH(m, order, &a->at.p[i]);
        for (size_t q = i; q && rank64(order.p[q - 1]->t) > rank64(order.p[q]->t); q--) { const RPosedAt *x = order.p[q]; order.p[q] = order.p[q - 1]; order.p[q - 1] = x; }
    }
    // What is turned in any of the poses: told of in another, but not that, it is as it rests there.
    Flags ever = {0};
    SIZED(m, ever, n);
    FILL(ever, 0);
    for (size_t i = 0; i < order.n; i++) for (size_t q = 0; q < order.p[i]->parts.n; q++) {
        KeysRows rows;
        if (!keys_find(m, s->b, member_text(m, order.p[i]->parts.p[q].part), &rows, why)) return false;
        for (size_t r = 0; r < rows.n; r++) { V3 off = {0}; float fold = 1.f; bool led = false; if (!said_of(s, &rows.p[r], &order.p[i]->parts.p[q], now, ever, &off, &fold, &led, why)) return false; }
    }
    for (size_t i = 0; i < order.n; i++) {
        const RPosedAt *at = order.p[i];
        FILL(now, STILL);
        FILL(is, 0);
        for (size_t q = 0; q < at->parts.n; q++) {
            const RPosedPart *part = &at->parts.p[q];
            const char *word = member_text(m, part->part);
            KeysRows rows;
            if (!keys_find(m, s->b, word, &rows, why)) return false;
            for (size_t r = 0; r < rows.n; r++) {
                const KeysRow *row = &rows.p[r];
                const size_t first = row->bones.p[0], own = row->bones.p[row->bones.n - 1];
                V3 off = v3(0.f, 0.f, 0.f);
                float fold = 1.f;
                bool led = part->to != NULL || part->free;
                if (!said_of(s, row, part, now, is, &off, &fold, &led, why)) return false;
                for (size_t k = row->from; k < row->bones.n; k++) if (AT(ever, row->bones.p[k])) is.p[row->bones.p[k]] = 1;
                bool leg = false;
                for (size_t k = 0; k < s->b->rows.n; k++) {
                    const KeysRow *o = &s->b->rows.p[k];
                    if (o->trunk != row->trunk || o->bones.p[0] != first) continue;
                    AT(s->told, k) = 1;
                    leg = !row->trunk && o->stands;
                }
                // One that was led in another pose is led in this: nowhere else than it is.
                size_t k = 0;
                while (k < s->leads.n && !(s->leads.p[k].row.bones.p[s->leads.p[k].row.bones.n - 1] == own && s->leads.p[k].row.bones.n == row->bones.n)) k++;
                if (k == s->leads.n) {
                    if (!led) continue;
                    Lead l = {.row = *row, .leg = leg, .slides = row->bones.n == 1, .name = word};
                    // A pose before this one that said something of it had its end where that left it.
                    for (size_t w = 0; w < i; w++) for (size_t x = 0; x < order.p[w]->parts.n; x++) {
                        if (!recipe_alike(order.p[w]->parts.p[x].part, part->part)) continue;
                        PUSH(m, l.at, (LeadAt){.t = order.p[w]->t, .ease = order.p[w]->ease, .fold = 1.f, .free = true});
                        break;
                    }
                    PUSH(m, s->leads, l);
                }
                Lead *l = &s->leads.p[k];
                if (l->slides && fold != 1.f) off.c[2] -= (1.f - fold) * mostf(row->root.c[2] - mostf(s->b->low, 0.f), 0.f);
                PUSH(m, l->at, (LeadAt){at->t, at->ease, off, fold, part->to, part->free || !led});
            }
        }
        for (size_t j = 0; j < n; j++) {
            if (!is.p[j]) continue;
            Keys *k = &s->turns.p[j];
            Quat q = now.p[j];
            if (k->n) { const float *was = k->p[k->n - 1].c; if (quat_dot((Quat){{was[0], was[1], was[2], was[3]}}, q) < 0.f) q = (Quat){{-q.c[0], -q.c[1], -q.c[2], -q.c[3]}}; }
            PUSH(m, *k, (Key){at->t, at->ease, {q.c[0], q.c[1], q.c[2], q.c[3]}});
        }
    }
    return true;
}
/// Where an end goes at a time, from where it is by itself: `base`; `root` where its limb hangs.
static bool led_to(Posing *s, const Lead *l, Pose g, V3 base, V3 root, double t, double round, float arc, V3 *out, const char **why) {
    Keys at = {0}, far = {0};
    Mem *m = s->m;
    const float floor_ = l->leg ? base.c[2] : 0.f, low = 0.02f * s->b->size;
    for (size_t i = 0; i < l->at.n; i++) {
        const LeadAt *k = &l->at.p[i];
        V3 p = base;
        if (k->to) {
            if (k->to->is == SPOT_AT) p = v3((float)k->to->at.c[0], (float)k->to->at.c[1], (float)k->to->at.c[2]);
            else if (!member_place(m, s->b->f, g, s->b->rest, member_text(m, k->to->on), s->near, &p, why)) return false;
        } else if (!k->free) p = add(l->slides ? base : add(root, mul(sub(base, root), k->fold)), k->off);
        PUSH(m, at, (Key){k->t, k->ease, {p.c[0], p.c[1], p.c[2]}});
        PUSH(m, far, (Key){k->t, k->ease, {len(sub(p, root))}});
    }
    V3 to = limb_along3(at, t, round);
    if (arc > 0.f && at.n > 1) {
        // The two it is between.
        size_t a = 0;
        while (a + 1 < at.n && at.p[a + 1].t <= t) a++;
        const size_t b = a + 1 < at.n ? a + 1 : 0;
        const V3 p = v3(at.p[a].c[0], at.p[a].c[1], at.p[a].c[2]), q = v3(at.p[b].c[0], at.p[b].c[1], at.p[b].c[2]);
        const bool on = t > at.p[a].t && (b > a || round > 0.);
        const double end = b > a ? at.p[b].t : at.p[b].t + round, x = on && end > at.p[a].t ? clamp01((t - at.p[a].t) / (end - at.p[a].t)) : 0.;
        if (l->leg && p.c[2] < floor_ + low && q.c[2] < floor_ + low) {
            const float d = hypotf(q.c[0] - p.c[0], q.c[1] - p.c[1]);
            if (d > low) to.c[2] += leastf(0.22f * d, 0.25f * len(sub(base, root))) * sinf(PIf * (float)x) * arc;
        } else if (!l->slides) {
            const float want = limb_along1(far, t, round), is = len(sub(to, root));
            // A way that goes through the joint itself has no side to go round.
            const float by = arc * soft01f(clamp01f((is / mostf(want, 1e-5f) - 0.25f) / 0.35f));
            if (is > 1e-5f) to = add(root, mul(sub(to, root), 1.f + (want / is - 1.f) * by));
            // Not into the floor on its way.
            if (l->leg) to.c[2] = mostf(to.c[2], leastf(mostf(s->b->low, 0.f), leastf(p.c[2], q.c[2])));
        }
    }
    *out = to;
    return true;
}
static double nearest_of(const Lead *l, double t) { double d = 1e9; for (size_t i = 0; i < l->at.n; i++) if (l->at.p[i].to) d = least(d, fabs(l->at.p[i].t - t)); return d; }
bool keys_pose(Mem *mem, const Figure *f, Clip *c, const RPosed *a, NearAsk near, const char **why) {
    Mem own, *m = &own;
    mem_open(m);
    const KeysBody b = keys_body(m, f);
    Posing s = {.mem = mem, .m = m, .b = &b, .near = near};
    const double whole_ = (double)clip_length(c), fps = (double)c->fps;
    const char *said = "";
    if (!read_poses(&s, a, whole_, &said)) { *why = rig_words(mem, "pose(): %s", said); mem_close(m); return false; }
    double round = c->looped ? whole_ : -1.;
    for (size_t i = 0; i < a->at.n; i++) if (!(a->at.p[i].t < whole_ - 1e-6)) round = -1.;
    Pose g = {0}, was = {0};
    float lifted = 0.f;
    const char *who = NULL;
    double when = 0.;
    for (size_t i = 0; i < c->frames.n; i++) {
        const double t = (double)i / fps;
        const Pose p = c->frames.p[i];
        rig_globals(m, &f->joints, p, &was);
        for (size_t j = 0; j < p.n; j++) {
            const Keys turns = AT(s.turns, j);
            if (!turns.n) continue;
            Quat q;
            const Quat r = b.rest.p[j].r;
            member_along(turns, 4, t, round, q.c);
            p.p[j].r = quat_norm(quat_mul(a->add ? p.p[j].r : f->joints.p[j].rest.r, quat_mul(quat_inv(r), quat_mul(quat_norm(q), r))));
        }
        rig_globals(m, &f->joints, p, &g);
        // What slides by itself goes first: it may carry the others.
        for (int pass = 0; pass < 2; pass++) for (size_t k = 0; k < s.leads.n; k++) {
            Lead *l = &s.leads.p[k];
            if (l->slides != !pass) continue;
            const KeysRow *r = &l->row;
            const size_t first = r->bones.p[0], last = r->bones.p[r->bones.n - 1];
            V3 to;
            if (l->slides) {
                const size_t up = f->joints.p[first].parent;
                // From where it rests, unless it is put on top of what it does.
                if (!a->add) { AT(p, first).t = f->joints.p[first].rest.t; keys_under(f, p, g, first); }
                const V3 base = trs_point(&AT(g, first), r->end);
                if (!led_to(&s, l, g, base, base, t, round, (float)a->arc, &to, &said)) { *why = rig_words(mem, "pose(): %s", said); mem_close(m); return false; }
                const V3 d = sub(to, base);
                p.p[first].t = add(p.p[first].t, up == NO_BONE ? d : quat_turn(quat_inv(AT(g, up).r), d));
                keys_under(f, p, g, first);
                continue;
            }
            const V3 root = AT(g, first).t, base = l->leg && a->hold ? trs_point(&AT(was, last), r->end) : trs_point(&AT(g, last), r->end);
            if (!led_to(&s, l, g, base, root, t, round, (float)a->arc, &to, &said)) { *why = rig_words(mem, "pose(): %s", said); mem_close(m); return false; }
            const Quat foot = r->foot < r->bones.n ? (a->hold ? AT(was, r->bones.p[r->foot]).r : AT(g, r->bones.p[r->foot]).r) : STILL;
            const float off = keys_put(f, r, p, g, l->leg && r->foot && r->foot < r->bones.n ? &foot : NULL, to);
            if (nearest_of(l, t) <= 0.5 / fps && off > l->short_) { l->short_ = off; l->when = t; }
            keys_under(f, p, g, first);
        }
        if (!a->hold) continue;
        for (size_t k = 0; k < b.legs.n; k++) {
            const KeysRow *r = &b.rows.p[b.legs.p[k]];
            if (AT(s.told, b.legs.p[k])) continue;
            const V3 to = keys_tip(r, was);
            const size_t j = r->foot < r->bones.n && r->foot ? r->bones.p[r->foot] : r->bones.p[r->bones.n - 1];
            if (len(sub(keys_tip(r, g), to)) < 1e-6f && len(sub(AT(g, j).t, AT(was, j).t)) < 1e-6f) continue;
            const float off = keys_put(f, r, p, g, r->foot && r->foot < r->bones.n ? &was.p[j].r : NULL, to);
            if (off > lifted) { lifted = off; who = r->name; when = t; }
        }
    }
    const float small = 0.012f * b.size;
    for (size_t k = 0; k < s.leads.n; k++) if (s.leads.p[k].short_ > small) ADDED(mem, c->notes, rig_words(mem, "%s stops %.1f cm short of its place at %.2f s", s.leads.p[k].name, (double)(s.leads.p[k].short_ * 100.f), s.leads.p[k].when));
    if (who && lifted > small) {
        JsonPairs o = {0};
        member_tell(mem, &o, "foot_off_the_floor", limb_said(rig_words(mem, "%s", who)));
        member_tell(mem, &o, "cm", member_real(mem, limb_near((double)lifted * 100., 10.)));
        member_tell(mem, &o, "at", member_real(mem, limb_near(when, 100.)));
        ADDED(mem, c->did, limb_object(o));
    }
    mem_close(m);
    return true;
}
