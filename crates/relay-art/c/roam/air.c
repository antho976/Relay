#include "roam/aloft.h"

// In the air: hanging in it, going through it, gliding, falling out of control or spread to the wind, under a parachute, and on wings. Nothing holds
// still in it: the whole body rides up and down, what is light trails, and each limb moves in a time of its own, so that no two of them come round
// together but at the loop's end.
static bool is(Text a, const char *b) { size_t n = strlen(b); return a.n == n && !memcmp(a.p, b, n); }
static float wave(float x) { return sinf(x * TAUf); }

/// Hung in the air at `u` of the loop, so high over standing: what "hover" is all through, and take_off ends in.
static void hover(Mem *m, const Doll *d, Feat *p, double t, float u, float up) {
    const float size = d->size;
    KEY(p->hips, t, 0.012f * size * wave(u + 0.2f), d->mid.c[1] + 0.012f * size * wave(2.f * u + 0.3f), d->mid.c[2] + up + 0.032f * size * wave(u));
    KEY(p->pelvis, t, 9.f + 2.f * wave(u + 0.62f), 1.5f * wave(u + 0.1f), 1.5f * wave(u + 0.45f));
    KEY(p->chest, t, -5.f + 2.5f * wave(u + 0.78f), -2.f * wave(u + 0.2f), -1.5f * wave(u + 0.55f));
    KEY(p->head, t, 7.f + 2.f * wave(u + 0.9f), 2.5f * wave(u + 0.35f), 0.f);
    for (int k = 0; k < 2; k++) {
        // The arms lag behind the rise and fall as a bird's wings do, a little; so do the legs.
        const float v = u + (k == 0 ? 0.70f : 0.64f), flex = k == 1 ? 31.f : 4.f, knee = k == 1 ? 62.f : 20.f;
        KEY(p->arm[k], t, 6.f + 4.f * wave(v + 0.1f), 31.f + 5.f * wave(v), 0.90f + 0.02f * wave(v + 0.2f), 16.f);
        KEY(p->wrist[k], t, -14.f - 9.f * wave(v + 0.85f), 0.f, -34.f);
        KEY(p->shoulder[k], t, 3.f + 2.5f * wave(v), 0.f);
        KEY(p->leg[k], t, flex + 4.f * wave(v + 0.12f), 5.f, 4.f, knee + 6.f * wave(v + 0.95f), 34.f + 5.f * wave(v + 0.8f));
    }
}
/// Wings, from the shoulder out, of one side.
static Ats wings_of(Mem *m, const Doll *d, const char *side) {
    Ats o = {0};
    for (size_t j = 0; j < d->f->joints.n; j++) {
        // Bones are called in plain letters; others stay as they are in either.
        char name[256];
        const char *n = d->f->joints.p[j].name;
        size_t l = strlen(n);
        if (l < 2 || l >= sizeof name) continue;
        for (size_t i = 0; i <= l; i++) name[i] = n[i] >= 'A' && n[i] <= 'Z' ? (char)(n[i] + 32) : n[i];
        if (strstr(name, "wing") && !strcmp(name + l - 2, side)) PUSH(m, o, j);
    }
    return o;
}
typedef enum { HOVER, FORWARD, GLIDE, FLAP, FALL, SKYDIVE, PARACHUTE } Flies;
#define HIPS(x, y, z) KEY(p->hips, t, d->mid.c[0] + (x) * size, d->mid.c[1] + (y) * size + on, d->mid.c[2] + (z) * size)
static void moment(Mem *m, const Doll *d, Feat *p, Flies what, const RRoam *r, double t, float u, float on, float bank, bool winged) {
    const float size = d->size;
    if (what == HOVER) hover(m, d, p, t, u, 0.f);
    else if (what == FORWARD) {
        // Long and hard into the wind, the chest up, the legs trailing; it only trembles.
        HIPS(0.02f * wave(u + 0.25f), 0.01f * wave(2.f * u), 0.035f * wave(u));
        KEY(p->pelvis, t, 80.f + 2.5f * wave(u + 0.3f), 0.f, bank + 2.5f * wave(u + 0.1f));
        // Into a turn the back bends and the shoulders go first.
        KEY(p->chest, t, -13.f + 1.8f * wave(u + 0.45f), bank * -0.16f, bank * 0.10f + 1.2f * wave(u));
        KEY(p->head, t, 22.f + 1.5f * wave(u + 0.6f), bank * 0.45f, bank * 0.55f);
        for (int a = 0; a < 2; a++) {
            const float v = 2.f * u + 0.13f * (float)a, inner = clamp01f(bank * SIDE_OF(a) / 60.f), bent = a == 1 ? 17.f : 3.f;
            // The inner arm comes out a little in a turn, to steer.
            const bool first = is(r->way, "ahead") && a == 1;
            if (first) KEY(p->arm[a], t, 168.f + 1.2f * wave(v), 5.f, 0.97f, 8.f); else KEY(p->arm[a], t, -7.f + 1.5f * wave(v + 0.3f), 15.f + 14.f * inner + 1.5f * wave(v), 0.965f, 8.f);
            if (first) KEY(p->wrist[a], t, 0.f, 0.f, -30.f); else KEY(p->wrist[a], t, -6.f + 3.f * wave(v + 0.5f), 0.f, 6.f);
            if (first) KEY(p->shoulder[a], t, 18.f, 10.f); else KEY(p->shoulder[a], t, -3.f, -6.f);
            KEY(p->leg[a], t, -5.f + bent * 0.7f + 1.5f * wave(v + 0.15f), 2.5f, 0.f, 7.f + bent * 1.6f + 2.5f * wave(v + 0.55f), 46.f + 2.f * wave(v));
        }
    } else if (what == GLIDE) {
        HIPS(0.035f * wave(u + 0.3f), 0.f, 0.05f * wave(u));
        KEY(p->pelvis, t, 77.f + 3.f * wave(u + 0.27f), 0.f, bank + 5.f * wave(u + 0.05f));
        KEY(p->chest, t, -15.f + 2.f * wave(u + 0.5f), bank * -0.12f, bank * 0.10f + 2.f * wave(u + 0.2f));
        KEY(p->head, t, 26.f + 2.f * wave(u + 0.4f), bank * 0.45f + 3.f * wave(u + 0.7f), bank * 0.45f);
        for (int a = 0; a < 2; a++) {
            // One hand down as the other is up, to keep its balance on the air.
            const float v = u + 0.5f * (float)a, b = bank * SIDE_OF(a) / 12.f, late = 0.1f * (float)a;
            if (winged) KEY(p->arm[a], t, -6.f, 16.f + 2.f * wave(v), 0.95f, 8.f); else KEY(p->arm[a], t, -32.f + 6.f * wave(v + 0.1f) - b, 82.f + 4.f * wave(v + 0.3f), 0.965f + 0.01f * wave(v), 10.f);
            if (winged) KEY(p->wrist[a], t, -4.f, 0.f, 8.f); else KEY(p->wrist[a], t, -5.f + 7.f * wave(v + 0.85f), 0.f, -62.f);
            KEY(p->shoulder[a], t, (winged ? 0.f : 7.f) + 2.f * wave(v), 0.f);
            KEY(p->leg[a], t, -7.f + 2.5f * wave(u + 0.4f + late), 3.5f, 0.f, 8.f + 3.f * wave(u + 0.62f + late), 44.f);
        }
    } else if (what == FLAP) {
        // The body goes up as the wings come down, and sinks as they are drawn up again.
        const float lift = wave(u + 0.02f);
        HIPS(0.f, 0.03f * wave(u + 0.25f), 0.075f * lift);
        KEY(p->pelvis, t, 58.f + 5.f * wave(u + 0.80f), 0.f, bank);
        KEY(p->chest, t, -14.f + 5.f * wave(u + 0.55f), bank * -0.12f, bank * 0.1f);
        KEY(p->head, t, 18.f + 2.f * wave(u + 0.3f), bank * 0.4f, bank * 0.45f);
        for (int a = 0; a < 2; a++) {
            const float v = u + 0.04f * (float)a;
            KEY(p->arm[a], t, 2.f + 5.f * wave(v + 0.7f), 17.f + 4.f * wave(v + 0.55f), 0.90f, 14.f);
            KEY(p->wrist[a], t, -6.f + 6.f * wave(v + 0.4f), 0.f, 10.f);
            KEY(p->shoulder[a], t, 5.f * wave(v + 0.5f), 0.f);
            KEY(p->leg[a], t, 8.f + 7.f * wave(v + 0.62f), 3.f, 0.f, 24.f + 9.f * wave(v + 0.42f), 42.f);
        }
    } else if (what == FALL) {
        // On its back or nearly, clawing for hold that is not there: big slow circles of the arms, legs that run.
        const float f = (float)r->power;
        HIPS(0.03f * wave(u + 0.2f), 0.f, 0.03f * wave(2.f * u));
        KEY(p->pelvis, t, -26.f + 11.f * f * wave(u + 0.1f), 9.f * f * wave(u + 0.4f), 11.f * f * wave(u + 0.65f));
        KEY(p->chest, t, 12.f + 11.f * f * wave(u + 0.42f), 15.f * f * wave(u + 0.62f), 6.f * f * wave(u + 0.2f));
        KEY(p->head, t, 8.f + 9.f * wave(u + 0.55f), 12.f * wave(u + 0.75f), 6.f * wave(u + 0.3f));
        for (int a = 0; a < 2; a++) {
            float v = u + (a == 0 ? 0.f : 0.42f);
            KEY(p->arm[a], t, 96.f + 46.f * f * wave(v), 48.f + 30.f * f * wave(v + 0.27f), 0.80f + 0.12f * wave(v + 0.6f), 26.f);
            KEY(p->wrist[a], t, -10.f + 26.f * wave(v + 0.8f), 0.f, -34.f + 20.f * wave(v + 0.3f));
            KEY(p->shoulder[a], t, 8.f + 7.f * wave(v + 0.05f), 4.f);
            v = u + (a == 0 ? 0.30f : 0.84f);
            KEY(p->leg[a], t, 48.f + 36.f * f * wave(v), 14.f + 7.f * wave(v + 0.4f), 5.f, 66.f + 36.f * f * wave(v + 0.70f), 18.f + 12.f * wave(v + 0.2f));
        }
    } else if (what == SKYDIVE) {
        // Arched over its hips with all four held up by the wind.
        HIPS(0.035f * wave(u + 0.2f), 0.02f * wave(u + 0.6f), 0.03f * wave(u));
        KEY(p->pelvis, t, 83.f + 2.5f * wave(u + 0.3f), 0.f, bank + 3.5f * wave(u + 0.12f));
        KEY(p->chest, t, -24.f + 2.f * wave(u + 0.4f), 2.f * wave(u + 0.3f) - bank * 0.1f, 1.5f * wave(u + 0.7f));
        KEY(p->head, t, 28.f + 3.f * wave(u + 0.5f), 7.f * wave(u + 0.8f) + bank * 0.4f, 0.f);
        for (int a = 0; a < 2; a++) {
            const float v = 2.f * u + 0.23f * (float)a;
            KEY(p->arm[a], t, 212.f + 3.f * wave(v), 60.f + 2.5f * wave(v + 0.3f), 0.76f + 0.015f * wave(v + 0.5f), 0.f);
            KEY(p->elbow[a], t, 0.62f * SIDE_OF(a), -0.25f, -0.75f, 1.f);
            KEY(p->wrist[a], t, -12.f + 7.f * wave(v + 0.6f), 0.f, -20.f);
            KEY(p->shoulder[a], t, 9.f, -7.f);
            KEY(p->leg[a], t, -13.f + 2.5f * wave(v + 0.2f), 17.f, -6.f, 47.f + 4.f * wave(v + 0.7f), 30.f + 5.f * wave(v + 0.4f));
        }
    } else {
        // It hangs in the harness and swings under it, legs a little behind.
        const float a = wave(u);
        HIPS(0.05f * wave(u + 0.1f) - bank * 0.0035f, -0.085f * a, 0.018f * wave(2.f * u + 0.25f));
        KEY(p->pelvis, t, 4.f + 6.f * a, 3.f * wave(u + 0.35f), bank * 0.6f + 2.5f * wave(u + 0.1f));
        KEY(p->chest, t, 4.f - 2.f * a, -2.f * wave(u + 0.4f), -bank * 0.15f);
        KEY(p->head, t, 17.f + 3.f * wave(u + 0.6f), 9.f * wave(u + 0.8f) + bank * 0.5f, 0.f);
        for (int h = 0; h < 2; h++) {
            const float pull = clamp01f(bank * SIDE_OF(h) / 40.f), n = (float)h, v = u + 0.80f + 0.07f * n;
            KEY(p->arm[h], t, 166.f - 26.f * pull + 2.f * wave(u + 0.3f), 12.f + 1.5f * wave(u + 0.15f * n), 0.80f - 0.26f * pull, 22.f);
            KEY(p->wrist[h], t, 6.f, 0.f, -40.f);
            KEY(p->shoulder[h], t, 12.f, 0.f);
            KEY(p->leg[h], t, 15.f + 6.f * wave(v) + 6.f * n, 6.f, 4.f, 24.f + 7.f * wave(v + 0.85f) + 7.f * n, 27.f + 4.f * wave(v));
        }
    }
}
/// Off the ground into the air, or out of it onto the ground.
static bool rises(const Perch *s, const RRoam *r, bool land, Made *o) {
    Mem *m = s->m;
    const Doll *d = s->d;
    const float size = d->size, high = (float)(r->high.is ? r->high.v : 1.2 * (double)size), stand = d->mid.c[2] * 0.985f, mid = d->mid.c[1];
    const double w = d->slow;
    Feat *p = &o->part;
    *p = FEAT(0.);
    p->calm = 0.08 * w;
    Trs foot[2], ball[2];
    for (int k = 0; k < 2; k++) {
        const Heel *h = &s->feet[land][k];
        const float tip = land ? 32.f : 44.f;
        Foothold f = foothold_new(0., 1., h->at);
        f.yaw = h->yaw;
        foot[k] = foothold_flat(&f, d, k);
        V2 by = sole_roll(&d->soles[k], (double)tip);
        ball[k] = (Trs){add(foot[k].t, quat_turn(foot[k].r, v3(0.f, by.c[0], by.c[1] - sole_roll(&d->soles[k], 0.).c[1]))), quat_norm(quat_mul(foot[k].r, turn_by(XWAY, tip))), {{1.f, 1.f, 1.f}}};
    }
    double end, off;
    if (!land) {
        // Down, a push through to the toes, fast at first and slower as it comes to hang there, a little past.
        const double crouch = 0.45 * w, up = (double)((0.75f + 0.35f * sqrtf(high / size)) * (float)w);
        off = 0.70 * w;
        end = off + up + 0.35 * w;
        ledge_quiet(m, p, 0.);
        KEY(p->hips, 0., 0.f, mid, stand);
        KEY(p->hips, crouch, 0.f, mid + 0.03f * size, stand - 0.24f * size);
        KEY(p->hips, off, 0.f, mid - 0.01f * size, stand + 0.05f * size);
        KEY(p->hips, off + 0.18 * up, 0.f, mid, d->mid.c[2] + high * 0.40f + 0.f);
        KEY(p->hips, off + 0.42 * up, 0.f, mid, d->mid.c[2] + high * 0.76f + 0.f);
        KEY(p->hips, off + 0.78 * up, 0.f, mid, d->mid.c[2] + high * 1.0f + 0.05f * size);
        const struct { double t; float v, c, h; } BACK[4] = {{crouch, 27.f, 17.f, 12.f}, {off, -3.f, -9.f, -16.f}, {off + 0.35 * up, -2.f, -8.f, -14.f}, {off + 0.8 * up, 6.f, -4.f, 4.f}};
        for (int i = 0; i < 4; i++) { KEY(p->pelvis, BACK[i].t, BACK[i].v, 0.f, 0.f); KEY(p->chest, BACK[i].t, BACK[i].c, 0.f, 0.f); KEY(p->head, BACK[i].t, BACK[i].h, 0.f, 0.f); }
        for (int k = 0; k < 2; k++) {
            PUSH(m, p->holds[2 + k], cling_new(-1., off - 0.18 * w, foot[k], v3(0.2f * SIDE_OF(k), -1.f, 0.f)));
            Cling h = cling_new(off, off, ball[k], v3(0.1f * SIDE_OF(k), -1.f, 0.f));
            h.loose = true;
            h.near = 0.18 * w;
            h.bent = 38.f;
            PUSH(m, p->holds[2 + k], h);
            KEYS(p->leg[k], 5, {off, {-3.f, 3.f, 2.f, 6.f, 48.f}}, {off + 0.35 * up, {-4.f, 3.f, 2.f, 8.f, 52.f}}, {off + 0.7 * up, {k == 1 ? 18.f : 0.f, 4.f, 3.f, k == 1 ? 36.f : 14.f, 42.f}});
            // Drawn back in the crouch, thrown down past the hips and trailing as it goes up.
            KEYS(p->arm[k], 4, {crouch, {-34.f, 24.f, 0.86f, 14.f}}, {off, {16.f, 16.f, 0.92f, 12.f}}, {off + 0.3 * up, {-4.f, 12.f, 0.97f, 8.f}}, {off + 0.75 * up, {4.f, 35.f, 0.90f, 16.f}});
        }
        hover(m, d, p, end, 0.f, high);
        made_event(m, &o->events, "jump", off, d, NO_BONE);
        KEY(p->root, off, 0.f, 0.f, 0.f);
        KEY(p->root, end - 0.2 * w, 0.f, 0.f, high);
    } else {
        // It comes down slower and slower, feet first, a leg ahead to meet the ground, and gives in the knees.
        off = (0.70 + 0.45 * sqrt((double)(high / size))) * w;
        const double give = off + 0.24 * w;
        end = give + 0.72 * w;
        hover(m, d, p, 0., 0.f, high);
        KEY(p->hips, 0.12 * w, 0.f, mid, d->mid.c[2] + high);
        KEY(p->hips, off * 0.62, 0.f, mid, d->mid.c[2] + high * 0.42f);
        KEY(p->hips, off, 0.f, mid, stand + 0.035f * size);
        KEY(p->hips, give, 0.f, mid + 0.015f * size, stand - 0.17f * size);
        KEY(p->hips, end - 0.18 * w, 0.f, mid, stand * 1.001f);
        KEY(p->hips, end, 0.f, mid, stand);
        const struct { double t; float v, c, h; } BACK[4] = {{off * 0.6, 2.f, -3.f, 24.f}, {off, 3.f, 2.f, 26.f}, {give + 0.03 * w, 17.f, 13.f, 20.f}, {end - 0.25 * w, 1.f, 0.f, 2.f}};
        for (int i = 0; i < 4; i++) { KEY(p->pelvis, BACK[i].t, BACK[i].v, 0.f, 0.f); KEY(p->chest, BACK[i].t + 0.03 * w, BACK[i].c, 0.f, 0.f); KEY(p->head, BACK[i].t, BACK[i].h, 0.f, 0.f); }
        for (int k = 0; k < 2; k++) {
            const double at = off + (k == 0 ? 0. : 0.07 * w);
            Cling h = cling_new(at, at, ball[k], v3(0.15f * SIDE_OF(k), -1.f, 0.f));
            h.near = 0.30 * w;
            h.bent = 28.f;
            PUSH(m, p->holds[2 + k], h);
            PUSH(m, p->holds[2 + k], cling_new(at + 0.12 * w, end + 1., foot[k], v3(0.22f * SIDE_OF(k), -1.f, 0.f)));
            KEYS(p->leg[k], 5, {off * 0.55, {k == 1 ? 16.f : 2.f, 4.f, 3.f, k == 1 ? 34.f : 16.f, 38.f}}, {off, {10.f, 3.f, 2.f, 18.f, 32.f}});
            KEYS(p->arm[k], 4, {off * 0.55, {10.f, 46.f, 0.92f, 14.f}}, {off, {16.f, 50.f, 0.90f, 16.f}}, {give, {22.f, 32.f, 0.86f, 18.f}});
            made_event(m, &o->events, "footstep", at, d, d->legs[k][2]);
        }
        ledge_quiet(m, p, end);
        KEY(p->root, 0., 0.f, 0.f, high);
        KEY(p->root, off, 0.f, 0.f, 0.f);
    }
    p->seconds = end;
    member_tell(m, &o->did, "fly", limb_said(member_text(m, r->part)));
    member_tell(m, &o->did, "high", member_real32(m, high));
    PUSH(m, o->roam.borne, land ? (BorneTime){0.f, (float)off, BORNE_AIR} : (BorneTime){(float)off, (float)end + 0.1f, BORNE_AIR});
    return true;
}
bool glide_go(const Perch *s, const RRoam *r, Made *o, const char **why) {
    static const char *const NAMES[6] = {"hover", "forward", "glide", "flap", "fall", "skydive"};
    static const double USUAL[7] = {3.2, 2.4, 4., 0.95, 1.5, 3., 3.6};
    Mem *m = s->m;
    const Doll *d = s->d;
    const double w = d->slow;
    const char *word = member_text(m, r->part), *quoted = rig_quoted(m, word);
    const bool land = is(r->part, "land"), once = land || is(r->part, "take_off");
    if (once && s->looped) { *why = rig_words(m, "fly(%s) is done once: clip(…) without loop=True", quoted); return false; }
    if (!once && !s->looped) { *why = rig_words(m, "fly(%s) goes round and round: clip(…, loop=True); \"take_off\" and \"land\" are done once", quoted); return false; }
    if (once) return rises(s, r, land, o);
    Flies what = PARACHUTE;
    for (int i = 0; i < 6; i++) if (is(r->part, NAMES[i])) what = (Flies)i;
    const Ats own[2] = {wings_of(m, d, "_l"), wings_of(m, d, "_r")};
    const bool winged = own[0].n && own[1].n;
    if (what == FLAP && !winged) { *why = "fly(\"flap\") beats wings: this body has no bones named wing…_l and wing…_r (f.bone(\"wing_01_l\", at=…, parent=\"spine_05\"), a chain of two or three a side); \"forward\" and \"glide\" need none"; return false; }
    const double end = r->seconds.is ? r->seconds.v : USUAL[what] * w;
    if (!(end >= 0.4 * w && end <= 20.)) { *why = rig_words(m, "fly(%s) takes %.1f to 20 seconds a loop, not %.2f", quoted, 0.4 * w, end); return false; }
    const float speed = what == FORWARD || what == GLIDE || what == FLAP ? (float)(r->speed.is ? r->speed.v : what == FORWARD ? 12. : what == GLIDE ? 9. : 7.) : 0.f, bank = r->bank.is ? (float)r->bank.v : 0.f;
    Feat *p = &o->part;
    *p = FEAT(end);
    p->round = true;
    p->goes = v3(0.f, -speed * (float)end, 0.f);
    PUSH(m, p->root, (Key){.ease = EASE_SMOOTH});
    for (int i = 0; i < 16; i++) {
        const float u = (float)i / 16.f;
        const double t = (double)u * end;
        moment(m, d, p, what, r, t, u, -speed * (float)t, bank, winged);
        if (!winged || !(what == FLAP || what == GLIDE || what == HOVER || what == FORWARD)) continue;
        for (int a = 0; a < 2; a++)
            for (size_t n = 0; n < own[a].n; n++) {
                // Down with it all spread, up folded; each joint out comes after the one before it.
                const float g = SIDE_OF(a), lag = 0.075f * (float)n, beat = what == HOVER ? 2.f : 1.f, high = what == FLAP ? 1.f : what == HOVER ? 0.62f : 0.10f;
                const float much = (n == 0 ? 40.f : 17.f) * high, half = 0.5f + 0.5f * wave(beat * u + 0.02f - lag), fold = (n == 0 ? 9.f : 24.f) * high * (half * half), up = wave(beat * u + 0.27f - lag) * much + (n == 0 ? 6.f : 0.f);
                // Raised is tipped away from its own side; folded is drawn back.
                size_t at = 0;
                if (i == 0) PUSH(m, p->more, (Beats1){.bone = own[a].p[n]});
                while (at < p->more.n && p->more.p[at].bone != own[a].p[n]) at++;
                KEY(AT(p->more, at).by, t, 0.f, -g * fold, -g * up);
            }
    }
    const char *open[2] = {NULL, NULL};
    if (what == FORWARD) { open[0] = "flat"; open[1] = is(r->way, "ahead") ? "fist" : "flat"; }
    else if (what == PARACHUTE && is(r->part, "parachute")) open[0] = open[1] = "fist";
    else if (what == FALL) open[0] = open[1] = "spread";
    else if (what == GLIDE || what == SKYDIVE) open[0] = open[1] = "open";
    for (int k = 0; k < 2; k++) if (open[k]) p->has_open[k] = fingers_ready(open[k], &p->open[k]);
    if (what == FLAP) made_event(m, &o->events, "flap", 0.02, d, own[0].p[0]);
    member_tell(m, &o->did, "fly", limb_said(word));
    member_tell(m, &o->did, "speed", member_real32(m, speed));
    member_tell(m, &o->did, "bank", member_real32(m, bank));
    member_tell(m, &o->did, "wings", limb_flag(winged));
    o->floor = FLOOR_NONE;
    made_borne(m, o, 0., end, BORNE_AIR);
    return true;
}
