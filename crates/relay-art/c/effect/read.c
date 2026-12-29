// What an effect for a game is asked for with: `Ask::read` of src/effect/mod.rs.
#include "effect/effect.h"
#include "render/opts.h"
#include "tex/vec.h"

static bool one_bit(uint32_t n) { return n && !(n & (n - 1)); }
static const Json *at(const Opts *o, const char *k) { return star_failed(o->s) ? NULL : opts_get(o, k); }
bool effect_read(Star *s, const Json *v, EffectAsk *ask, Text *out) {
    static const char *const top[] = {"kind", "size", "frames", "cols", "fps", "loop", "color", "fire", "glow", "thick", "wind", "seed", "speed", "sixway", "vectors", "normal", "out", "video"};
    if (star_failed(s)) return false;
    Opts o = opts_of(s, v, T("effect"), top, sizeof top / sizeof *top);
    Text kind = T("smoke"), to = {0};
    Plume p;
    opts_text(&o, "kind", &kind);
    if (star_failed(s)) return false;
    if (!plume_named(kind, &p)) {
        const char *near = star_nearest(s, kind, plume_kinds, PLUME_KINDS);
        if (near) star_fail(s, "no effect named %q; did you mean %q?", kind, (Text){near, strlen(near)});
        else star_fail(s, "no effect named %q; there are %t", kind, opts_listed(s, plume_kinds, PLUME_KINDS));
        return false;
    }
    EffectAsk a = effect_plain(kind);
    a.frames = to_u32(opts_part(&o, "frames", 64.f, 1.f, 256.f));
    if (at(&o, "cols")) {
        a.cols = to_u32(opts_part(&o, "cols", 8.f, 1.f, 256.f));
        if (!star_failed(s) && !one_bit(a.cols)) star_fail(s, "effect `cols` is a power of two (4, 8, 16), so that a frame is a whole number of pixels");
    }
    const Json *fire = at(&o, "fire");
    if (fire && fire->kind == JSON_LIST && fire->n == 2 && fire->list[0].kind != JSON_NUMBER) for (size_t i = 0; i < 2; i++) a.fire[i] = opts_a_color(s, &fire->list[i], T("effect `fire`"));
    else if (fire) {
        // One colour: its edge is darker and further from white.
        V3 c = a.fire[0] = opts_a_color(s, fire, T("effect `fire` (one colour, or [hot, cool])"));
        a.fire[1] = v3(c.c[0] * c.c[0] * 0.6f, c.c[1] * c.c[1] * 0.6f, c.c[2] * c.c[2] * 0.6f);
    }
    if (!opts_text(&o, "out", &to)) to = opts_say(s, ".relay-art/effects/T_%c%.*s.png", kind.p[0] >= 'a' && kind.p[0] <= 'z' ? kind.p[0] - 32 : kind.p[0], (int)kind.n - 1, kind.p + 1);
    else if (to.n < 4 || memcmp(to.p + to.n - 4, ".png", 4)) star_fail(s, "effect `out` is a .png inside the worktree, not %q: the other pictures and the .json go beside it", to);
    a.size = to_u32(opts_part(&o, "size", 2048.f, 128.f, 8192.f));
    if (!star_failed(s) && !one_bit(a.size)) {
        int64_t up = 128;
        while (up < (int64_t)a.size) up *= 2;
        star_fail(s, "effect `size` is a power of two from 128 to 8192, as a graphics card wants it; %i is the nearest to %i", up < 8192 ? up : (int64_t)8192, (int64_t)a.size);
    }
    a.fps = opts_part(&o, "fps", 30.f, 1.f, 120.f);
    a.looped = opts_flag(&o, "loop", a.looped);
    opts_color(&o, "color", &a.color);
    a.glow = opts_part(&o, "glow", a.glow, 0.f, 100.f);
    a.thick = opts_part(&o, "thick", 1.f, 0.05f, 10.f) * a.thick;
    a.wind = opts_part(&o, "wind", 0.f, -1.f, 1.f);
    a.seed = to_u32(opts_part(&o, "seed", 1.f, 0.f, 1e6f));
    a.pace = opts_part(&o, "speed", 1.f, 0.1f, 4.f) * a.pace;
    // What goes off once is on its sheet from its flash to its last smoke, however few frames it has: they lie farther apart, and go by as much slower.
    if (!a.looped && a.frames < 64) {
        uint32_t n = 1;
        while (n < a.frames) n *= 2;
        float apart = 64.f / (float)n;
        a.pace *= apart;
        if (!at(&o, "fps")) a.fps = mostf(a.fps / apart, 1.f);
    }
    a.sixway = opts_flag(&o, "sixway", true);
    a.vectors = opts_flag(&o, "vectors", true);
    a.normal = opts_flag(&o, "normal", false);
    a.video = opts_flag(&o, "video", false);
    *ask = a;
    *out = to;
    return !star_failed(s);
}
