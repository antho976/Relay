// One clip through all of it, the worst first.
#include <float.h>
#include <stdarg.h>
#include <stdio.h>
#include "played/played.h"

const char *played_far(const Play *p, float d) {
    const float metres = d * p->b->unit, high = p->b->high * p->b->unit;
    if (high < 0.03f || high > 60.f) return rig_words(p->to, "%.1f %% of its height", (double)(d / p->b->high * 100.f));
    return metres < 0.01f ? rig_words(p->to, "%.1f mm", (double)(metres * 1000.f)) : metres < 2.f ? rig_words(p->to, "%.1f cm", (double)(metres * 100.f)) : rig_words(p->to, "%.1f m", (double)metres);
}
void played_tell(const Play *p, const PlayedFault *l, const char *check, bool error, const char *fix, const char *how, ...) {
    PlayedFault o = *l;
    o.floor_ = p->floor_;
    if (p->walks && fabsf(p->round) < 0.05f) o.way = p->way;
    va_list a;
    va_start(a, how);
    char text[1200];
    vsnprintf(text, sizeof text, how, a);
    va_end(a);
    o.is = (RigFinding){.check = check, .error = error, .message = rig_words(p->to, "%s", text), .fix = fix};
    PUSH(p->to, *p->out, o);
}

/// A film shot by hand, each pose of which stands still for so many frames: those poses, so many fewer a second. False: it is none.
static bool stepped(Mem *m, const Clip *c, Clip *out) {
    const size_t n = c->frames.n;
    Ats starts = {0};
    PUSH(m, starts, 0);
    for (size_t i = 1; i < n; i++) {
        bool same = true;
        for (size_t j = 0; j < c->frames.p[i].n && j < c->frames.p[i - 1].n && same; j++) {
            const Trs *a = &c->frames.p[i].p[j], *b = &c->frames.p[i - 1].p[j];
            const V3 d = sub(a->t, b->t);
            same = dot(d, d) <= 1e-10f * (1.f + dot(a->t, a->t)) && quat_degrees(quat_mul(a->r, quat_inv(b->r))) < 0.05f;
        }
        if (!same) PUSH(m, starts, i);
    }
    if (starts.n < 5) return false;
    // Most stand as long as each other, two frames or more.
    size_t each = 0, most_ = 0, count[9] = {0};
    for (size_t i = 1; i < starts.n; i++) { const size_t long_ = starts.p[i] - starts.p[i - 1]; if (long_ < 9 && ++SPOT(count, long_) > most_) { most_ = count[long_]; each = long_; } }
    if (each < 2 || most_ * 10 < (starts.n - 1) * 8) return false;
    *out = *c;
    out->frames = (Poses){0};
    out->morphs = (FloatsList){0};
    for (size_t i = starts.p[1] % each; i < n; i += each) PUSH(m, out->frames, c->frames.p[i]);
    out->fps = c->fps / (float)each;
    return true;
}
PlayedFaults played_clip(Mem *to, const PlayedBody *b, const Clip *c) {
    PlayedFaults out = {0};
    const Figure *f = b->f;
    if (c->frames.n < 2 || !(c->fps > 0.f)) return out;
    for (size_t i = 0; i < c->frames.n; i++) if (c->frames.p[i].n < f->joints.n) return out;
    Mem own, *m = &own;
    mem_open(m);
    Clip film;
    if (stepped(m, c, &film)) c = &film;
    Play p = {.m = m, .to = to, .b = b, .c = c, .n = c->frames.n, .fps = c->fps, .out = &out};
    p.airy = SAYS(c->name, "fly", "swim", "float", "hover", "fall", "jump", "leap", "climb", "hang", "glide", "dive", "flip", "ladder", "zip", "vault", "shimmy", "pull_up", "pullup", "mantle", "hoist", "mid_air", "in_air", "airborne");
    p.thrown = SAYS(c->name, "death", "die", "dead", "knock", "hit", "hurt", "stagger", "roll", "dodge", "stumble", "ragdoll", "slide", "skid", "dance", "skate");
    p.propped = SAYS(c->name, "sit", "lean", "ride", "drive", "push", "pull", "wall", "ledge", "wounded", "sleep", "lie", "lay", "cover", "carry", "drag", "slide", "crawl", "kick");
    for (size_t i = 0; i < p.n; i++) PUSH(m, p.g, rig_where(m, f, c->frames.p[i]));
    if (b->some.n) for (size_t i = 0; i < p.n; i++) { const V3s x = rig_points(m, f, c->frames.p[i], b->some); for (size_t q = 0; q < x.n; q++) PUSH(m, p.some, x.p[q]); }
    for (size_t k = 0; k < b->feet.n; k++) {
        V3s all = {0};
        for (size_t i = 0; i < p.n; i++) { const V3s x = rig_points(m, f, c->frames.p[i], b->soles.p[k]); for (size_t q = 0; q < x.n; q++) PUSH(m, all, x.p[q]); }
        PUSH(m, p.feet, all);
    }
    float stands = 0.f;
    for (size_t i = 0; i <= p.n; i++) {
        // The weight of each part by its middle; the last of them is how it stands.
        V3 at = v3(0.f, 0.f, 0.f);
        const Pose g = i < p.n ? p.g.p[i] : b->rest;
        for (size_t j = 0; j < b->weight.n; j++) if (b->weight.p[j] > 0.) at = add(at, mul(trs_point(&AT(g, j), b->middle.p[j]), (float)b->weight.p[j]));
        if (i < p.n) PUSH(m, p.mid, at); else stands = at.c[2] - b->low;
    }
    for (size_t i = 0; i < p.n; i++) PUSH(m, p.up, stands > 0.f ? (p.mid.p[i].c[2] - b->low) / stands : 1.f);
    // A number that is none says nothing of anything: whoever reads the file has said so.
    bool sound = true;
    for (size_t i = 0; i < p.some.n && sound; i++) sound = dot(p.some.p[i], p.some.p[i]) < 1e24f;
    if (sound) {
        played_ground(&p);
        played_joints(&p);
        played_meets(&p);
    }
    mem_close(m);
    for (size_t i = 1; i < out.n; i++) for (size_t k = i; k && out.p[k - 1].far < out.p[k].far; k--) { const PlayedFault x = out.p[k]; out.p[k] = out.p[k - 1]; out.p[k - 1] = x; }
    return out;
}
