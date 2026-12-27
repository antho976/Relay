#include "roam/aloft.h"

// Hands that have hold of what a body climbs: closed round a bar until every finger touches it, hooked over an edge, or flat on a wall. Worked out
// once for each hand, from its own skin, and used wherever it is.

/// Which way a hand's fingers and the back of it go, for a bar that goes `along`.
static void ways(int k, V3 along, Lays lay, V3 *fingers, V3 *palm) {
    const float s = SIDE_OF(k);
    if (lay == LAY_OVER) {
        // Fingers across it: to the inside when it is ahead, and down over it.
        V3 out = v3(s, 0.f, 0.f), up = unit(cross(cross(along, ZWAY), along));
        *fingers = unit(add(mul(out, 0.75f), mul(up, -0.65f)));
        *palm = unit(add(mul(out, -0.65f), mul(up, -0.75f)));
    } else if (lay == LAY_UP) { *fingers = unit(v3(-0.42f * s, -0.78f, 0.46f)); *palm = unit(v3(-0.86f * s, 0.50f, 0.06f)); }
    else { *fingers = unit(v3(0.f, -0.25f, 0.97f)); *palm = unit(v3(0.f, -0.97f, -0.25f)); }
}
/// A hand round a bar that goes so and is so thick: where it is against it, and how its fingers close.
Clasp clasp_round(const Perch *s, int k, V3 along, float r, Lays lay) {
    const Hand *h = s->hands[k];
    Clasp o = {0};
    if (!h) return o;
    V3 fingers, palm;
    ways(k, along, lay, &fingers, &palm);
    // How the hand is turned from rest for its fingers to go so and its palm to face so.
    Quat q = airborne_framed(h->ahead, h->palm, fingers, palm), own = quat_inv(q);
    Mesh bar = roamed_bar(s->m, mul(along, -0.25f * s->d->size), mul(along, 0.25f * s->d->size), r);
    GripThing t;
    if (!grip_thing(s->m, &bar, &t)) return o;
    // Where the bar is seen from the wrist: across the palm, under the knuckles.
    V3 mid = add(mul(quat_turn(q, h->ahead), h->long_ * 0.92f), mul(quat_turn(q, h->palm), 0.012f * h->k + r));
    GripAsk ask = {.has_kind = true, .kind = GRIP_POWER, .has_axis = true, .axis = along, .has_up = true, .up = mul(along, dot(quat_turn(q, h->thumb), along) < 0.f ? -1.f : 1.f),
        .now = {quat_turn(own, mid), own, {{1.f, 1.f, 1.f}}}, .seat = true};
    Grip g = grip_close(s->m, h, &t, &ask);
    Trs here = TRS_HERE, hand = grip_hand_at(h, &g.held, &here);
    return (Clasp){true, hand.t, quat_norm(quat_mul(hand.r, quat_inv(h->rest.r))), g.digits, g.open};
}
/// A hand hooked over an edge that goes along the body's left, each finger bent until its end is on top: against the edge itself.
Clasp clasp_hooked(const Perch *s, int k) {
    const Hand *h = s->hands[k];
    Clasp o = {0};
    Digits d;
    if (!h || !fingers_ready("flat", &d)) return o;
    for (int i = 1; i < 5; i++) { d.c[i][0] = 14.f; d.c[i][2] = 40.f; d.c[i][3] = 12.f; }
    Quat q = airborne_framed(h->ahead, h->palm, unit(v3(0.f, -0.18f, 1.f)), v3(0.f, -1.f, -0.18f));
    // The middle joint of the shortest finger is just over the edge, the others arch over it.
    HandMoves bent = fingers_moves(h, &d);
    float low = 3.40282347e+38f, thick = 0.f, front = 3.40282347e+38f;
    for (int i = 1; i < 5; i++) {
        const Finger *f = &h->digits[i];
        if (!f->is) continue;
        thick = mostf(thick, f->thick);
        if (f->joints.n < 2) continue;
        V3 sum = v3(0.f, 0.f, 0.f);
        Ids v = f->skin[1];
        for (size_t j = 0; j < v.n; j++) sum = add(sum, quat_turn(q, fingers_point(h, v.p[j], &bent)));
        low = leastf(low, mul(sum, 1.f / (float)(v.n ? v.n : 1)).c[2]);
    }
    // The palm against the face.
    for (size_t i = 0; i < h->inside.n; i++) front = leastf(front, quat_turn(q, AT(h->skin, h->inside.p[i]).p).c[1]);
    V3 at = v3(0.f, -front + 0.001f * h->k, thick * 1.15f - low);
    for (int i = 1; i < 5; i++) {
        const Finger *f = &h->digits[i];
        if (!f->is) continue;
        for (int step = 0; step < 70; step++) {
            d.c[i][2] = 40.f + (float)step;
            d.c[i][3] = d.c[i][2] * 0.32f;
            HandMoves by = fingers_moves(h, &d);
            float end = 3.40282347e+38f;
            for (int l = 1; l < 3; l++) for (size_t j = 0; j < f->skin[l].n; j++) { V3 p = add(quat_turn(q, fingers_point(h, f->skin[l].p[j], &by)), at); if (p.c[1] < -0.004f * h->k) end = leastf(end, p.c[2]); }
            if (end < 0.001f * h->k) break;
        }
    }
    o = (Clasp){true, at, q, d, d};
    for (int i = 1; i < 5; i++) { o.open.c[i][0] = 2.f; o.open.c[i][2] = 14.f; o.open.c[i][3] = 6.f; }
    return o;
}
/// A hand flat on a top, its fingers ahead and in by so much.
Clasp clasp_flat(const Perch *s, int k, float inward) {
    const Hand *h = s->hands[k];
    Clasp o = {0};
    if (!h) return o;
    float a = to_radians(inward), low = 0.01f * h->k;
    o.q = airborne_framed(h->ahead, h->palm, unit(v3(-sinf(a) * SIDE_OF(k), -cosf(a), 0.f)), v3(0.f, 0.f, -1.f));
    for (size_t i = 0; i < h->inside.n; i++) low = mostf(low, dot(AT(h->skin, h->inside.p[i]).p, h->palm));
    o.at = mul(quat_turn(o.q, add(mul(h->ahead, h->long_ * 0.5f), mul(h->palm, low))), -1.f);
    o.is = fingers_ready("flat", &o.shut) && fingers_ready("open", &o.open);
    return o;
}
/// Where the ankle is with a rung or an edge under the ball of a foot: over and behind that place, the foot tipped heel up by `tip` degrees and its
/// toes out by `out`; and how the foot is turned.
Trs clasp_ball(const Perch *s, int k, V3 p, float tip, float out) {
    const Doll *d = s->d;
    size_t j = d->legs[k][2];
    V3 toe = d->toes[k] == NO_BONE ? v3(0.f, -0.12f * d->size, 0.f) : sub(AT(d->rest, d->toes[k]).t, AT(d->rest, j).t);
    float low = sole_clear(&d->soles[k], 0., 0.);
    Quat q = quat_norm(quat_mul(turn_by(ZWAY, out * SIDE_OF(k)), turn_by(XWAY, tip)));
    return (Trs){sub(p, quat_turn(q, v3(toe.c[0], toe.c[1] * 0.86f, -low))), q, {{1.f, 1.f, 1.f}}};
}
/// A foot against something upright whose face is at `y`: its ball there at a height, the toes up and the heel down by `tip` degrees, the toes out.
Trs clasp_wall(const Perch *s, int k, V3 p, float tip, float out) {
    Quat q = quat_norm(quat_mul(turn_by(ZWAY, out * SIDE_OF(k)), turn_by(XWAY, -tip)));
    // What of the sole is furthest ahead when it is held so is what touches.
    SolePoints rim = sole_rim(s->m, &s->d->soles[k]);
    V3 at = v3(0.f, 3.40282347e+38f, 0.f);
    for (size_t i = 0; i < rim.n; i++) { V3 v = quat_turn(q, rim.p[i].at); if (v.c[1] < at.c[1]) at = v; }
    return (Trs){v3(p.c[0], p.c[1] - at.c[1] + 0.002f * s->d->size, p.c[2] - at.c[2]), q, {{1.f, 1.f, 1.f}}};
}
