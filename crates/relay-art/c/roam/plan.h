// What go.c and belly.c share, for nobody else: a body's sizes and the plan of its moves.
#pragma once
#include "roam/roam.h"

/// What of a body its moves are sized by; go.rs says what each is.
typedef struct {
    float whole; double slow;
    float thigh, shin, ankle, knee, seat, front, trunk, wide, arm, palm, lap[2], half, high, pull, heels, tucked;
    Sole soles[2];
} GoSize;
typedef struct {
    const Figure *f; Pose rest; GoSize size;
    size_t pelvis, legs[2][3], toes[2], arms[2][3], many;     // many: how many arms there are, those there are first
    Ats spine, neck;
} GoBody;
typedef enum { DOWN_STAND, DOWN_KNEE, DOWN_KNEEL, DOWN_HEELS, DOWN_FOURS, DOWN_FRONT, DOWN_SIT, DOWN_FLOOR, DOWN_BACK, DOWN_ALL } Down;
/// How a foot is held: where its ankle is, how far it is tipped, heel up above zero, and its toes.
typedef struct { float c[5]; } FootLies;
typedef struct { const char *part; double from, to; } GoRest;
LIST(GoRest, GoRests);
/// Where everything goes, and what rests when. The body faces -Y from where it began. `trunk`: hips leant forward, turned and tipped to its left, the
/// back bent forward besides and wrung to its left. `hands`: a place, how much the hand is there, how much on its own thigh and how far along that,
/// and how much it is laid down flat there. `out`: how far out along the floor each knee is drawn. The rest is told in go.rs.
typedef struct {
    Mem *m; const GoSize *b;
    double now; Down at;
    Keys hips, trunk, look, feet[2], hands[2], out[2], belly;
    GoRests rests, open;
    float spot[2][2]; V3 knee[2];
    int down;
    float fore[2], seat, wide[2], shift;
    bool help;
} GoPlan;
void intent_hip(GoPlan *p, double t, float x, float y, float z);
void intent_trunk(GoPlan *p, double t, float lean, float turned, float tip, float back, float wrung);
void intent_see(GoPlan *p, double t, float down);
void intent_foot(GoPlan *p, int k, double t, FootLies v);
void intent_hand(GoPlan *p, int k, double t, V3 at);
Key intent_last(const GoPlan *p, int k);
void intent_put(GoPlan *p, const char *part, int k, double t);
void intent_free(GoPlan *p, const char *part, int k, double t);
void intent_rest(GoPlan *p, const char *part, double t);
void intent_lift(GoPlan *p, const char *part, double t);
void intent_stay_from(GoPlan *p, double t);
Quat go_lay(V3 a, V3 b, V3 to_a, V3 to_b);                                  // the turn that takes one way and another across it to two others
static inline V3 last3(Keys k, V3 or_) { const Key *l = k.n ? &k.p[k.n - 1] : NULL; return l ? v3(l->c[0], l->c[1], l->c[2]) : or_; }
static inline FootLies last_foot(Keys k) { FootLies o = {{0.f}}; if (k.n) memcpy(&o, k.p[k.n - 1].c, sizeof o); return o; }

// ---- belly.c
void belly_plan(GoPlan *p, float speed, uint32_t cycles);
void belly_drawn(const GoBody *b, Pose o, int k, V3 thigh, V3 shin, float much);
void belly_edge(const GoBody *b, Pose o, int k, Quat yaw, float much);
