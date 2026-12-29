#include "motion/move.h"

// How a gun lies to who holds it: low and ready, at the shoulder, across the chest at a run. What of it goes where is told once, here, for the
// stances a body walks in and for all that hands do with it (moves/wield.c). No Rust has these.

bool armed_of(const Doll *d, ArmedGun *out) {
    const Figure *f = d->f;
    const size_t tip = rig_joint(f, "muzzle");
    *out = (ArmedGun){.k = 1, .socket = rig_joint(f, "grip_r")};
    if (tip == NO_BONE || out->socket == NO_BONE || !d->has_arm[1] || !rig_under(f, tip, d->arms[1][2]) || !rig_under(f, out->socket, d->arms[1][2])) return false;
    const Trs own = out->own = AT(d->rest, out->socket);
    out->in = (Trs){sub(own.t, AT(d->rest, d->arms[1][2]).t), own.r, v3(1.f, 1.f, 1.f)};
    out->muzzle = trs_from(&AT(d->rest, tip), &own).t;
    const size_t aim = rig_joint(f, "aim"), butt = rig_joint(f, "butt");
    out->aim = aim != NO_BONE ? trs_from(&AT(d->rest, aim), &own).t : v3(0.f, 0.1f, out->muzzle.c[2] + 0.03f);
    out->has_butt = butt != NO_BONE;
    if (out->has_butt) out->butt = trs_from(&AT(d->rest, butt), &own).t;
    // What is long and goes to no shoulder is held as long guns are, before the chest.
    out->is_long = out->has_butt || -out->muzzle.c[1] > 0.32f;
    return true;
}
void armed_hands(const Doll *d, int k, ArmedGun *out) {
    const DollHand *h = &d->hands[k];
    *out = (ArmedGun){.k = k, .socket = NO_BONE};
    out->in = (Trs){h->grip, quat_norm(quat_mul(doll_aimed(h->blade, h->edge), turn_by(XWAY, -90.f))), v3(1.f, 1.f, 1.f)};
    out->own = out->in;
    if (d->has_arm[k]) out->own.t = add(out->own.t, AT(d->rest, d->arms[k][2]).t);
}
ArmedLie armed_pose(const ArmedGun *a, ArmedHow how) {
    static const ArmedLie LONG[3] = {{{{-0.03f, -0.20f, -0.17f}}, -34.f, 20.f, 6.f, 1.f}, {{{-0.10f, -0.26f, 0.02f}}, 0.f, 0.f, 0.f, 1.f}, {{{-0.10f, -0.23f, -0.24f}}, 26.f, 52.f, -8.f, 0.f}};
    static const ArmedLie SHORT[3] = {{{{-0.025f, -0.33f, -0.26f}}, -30.f, 4.f, 0.f, 0.f}, {{{-0.045f, -0.52f, 0.075f}}, 0.f, 0.f, 0.f, 0.f}, {{{-0.06f, -0.25f, -0.12f}}, 48.f, 14.f, 0.f, 0.f}};
    ArmedLie o = (a->is_long ? LONG : SHORT)[how];
    if (!a->has_butt) o.seat = 0.f;
    return o;
}
/// Where in a shoulder a stock goes: from its joint in toward the neck and ahead, as the chest is turned.
V3 armed_pocket(V3 joint, Quat chest, int k, float size) { return add(joint, quat_turn(chest, v3(-0.030f * SIDE_OF(k) * size, -0.085f * size, 0.012f * size))); }
Quat armed_turned(const ArmedLie *l, Quat yaw) { return quat_norm(quat_mul(yaw, quat_mul(turn_by(ZWAY, l->yaw), quat_mul(turn_by(XWAY, -l->pitch), turn_by(YWAY, l->roll))))); }
/// Where the gun is: `from` is the middle between the shoulders, `yaw` the way the body looks.
Trs armed_lies(const ArmedGun *a, const ArmedLie *l, V3 from, Quat yaw, V3 pocket, float size) {
    const Quat r = armed_turned(l, yaw);
    V3 at = add(from, quat_turn(yaw, mul(l->at, size)));
    if (l->seat != 0.f) at = lerp(at, sub(pocket, quat_turn(r, a->butt)), l->seat);
    return (Trs){at, r, v3(1.f, 1.f, 1.f)};
}
/// Where the bone of the hand is that holds what lies so, `in` it; and how that is turned since rest.
Trs armed_hand(const Trs *in, const Trs *thing) {
    const Quat q = quat_norm(quat_mul(thing->r, quat_inv(in->r)));
    return (Trs){sub(thing->t, quat_turn(q, in->t)), q, v3(1.f, 1.f, 1.f)};
}
/// The same for the hand that is on it besides: false where none is.
bool armed_other(const Doll *d, const ArmedGun *a, const Trs *thing, const Pose *p, Trs *out) {
    const Hold *h = NULL;
    for (size_t i = 0; i < d->f->holds.n; i++) if (d->f->holds.p[i]->has_on && d->f->holds.p[i]->follows && d->f->holds.p[i]->hand->side != (size_t)a->k) h = d->f->holds.p[i];
    if (!h || !d->has_arm[1 - a->k]) return false;
    // It is on a bone of it, which stands to the rest of it as it does at rest, or as it was moved.
    Trs on = trs_from(&AT(d->rest, h->joint), &a->own);
    if (p && a->socket != NO_BONE && rig_under(d->f, h->joint, a->socket)) { const Trs j = member_at(d->f, *p, h->joint), s = member_at(d->f, *p, a->socket); on = trs_from(&j, &s); }
    Trs now = trs_then(thing, &on), was = trs_from(&TRS_HERE, &AT(d->rest, h->joint));
    now = trs_then(&now, &was);
    Trs hand = trs_from(&TRS_HERE, &h->grip.held);
    *out = trs_then(&now, &hand);
    return true;
}
/// The arms of a stance put to a gun that lies so.
void armed_set(const Doll *d, DollSet *s, const ArmedGun *a, const ArmedLie *l) {
    const DollBase here = {0};
    const V3 at[2] = {doll_shoulder(d, 0, s, &here), doll_shoulder(d, 1, s, &here)};
    const Quat chest = quat_mul(turn_by(ZWAY, s->pelvis[1] + s->chest[1]), turn_by(XWAY, s->pelvis[0] + s->chest[0]));
    const Trs thing = armed_lies(a, l, lerp(at[0], at[1], 0.5f), STILL, armed_pocket(at[1], chest, 1, d->size), d->size);
    Trs hand[2] = {TRS_HERE, TRS_HERE};
    bool is[2] = {armed_other(d, a, &thing, NULL, &hand[0]), true};
    hand[1] = armed_hand(&a->in, &thing);
    for (int k = 0; k < 2; k++) {
        if (!is[k]) continue;
        const V3 v = sub(hand[k].t, at[k]);
        float to[2];
        doll_told(k, v, to);
        s->arm[k][0] = to[0];
        s->arm[k][1] = to[1];
        s->arm[k][3] = a->is_long ? (k ? 22.f : -6.f) : -14.f;
        s->arm[k][2] = withinf(len(v) / doll_long(d, k), 0.3f, 0.985f);
        V3 blade = quat_turn(hand[k].r, d->hands[k].blade), edge = quat_turn(hand[k].r, d->hands[k].edge);
        blade.c[0] *= -SIDE_OF(k);
        edge.c[0] *= -SIDE_OF(k);
        doll_aim(s, k, blade, edge);
    }
}
