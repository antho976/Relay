// A performance as it is planned (acting/mod.rs's Show): what gesture.c, fight.c and show.c share, for nobody else.
#pragma once
#include "act/act.h"

// ---- written.c: acts written as poses at times (blows.txt, scores.txt, recorded.txt), read as they are asked for
typedef struct { char key[12]; float v[6]; size_t n; } Say;
LIST(Say, Says);
typedef struct { DollSet set; double at; } BlowPose;
LIST(BlowPose, BlowPoses);
/// A blow of this body; blows.rs says what each is.
typedef struct { BlowPoses ups; DollSet wind, top; BlowPoses mids; DollSet hit, past, over; BlowPoses backs; double long_[5]; float lunge; bool drive; } Blow;
Blow written_blow(Mem *m, const char *kind, const DollSet *guard, bool two);
void written_lay(DollSet *s, Says says, bool two);
typedef struct { double at; DollSet off; float arm[4]; V3 blade; } Parry;
LIST(Parry, Parries);
Parries written_parry(Mem *m, const char *kind);                            // none: nobody was recorded in that
DollSet written_parried(const Parry *p, const DollSet *g, float far);
typedef struct { int k; const char *pose; float much; } SaidFingers;
LIST(SaidFingers, SaidFingerses);
typedef struct { const char *name; double long_; } SaidEvent;               // long_: below 0 for a moment
LIST(SaidEvent, SaidEvents);
typedef struct { int k; bool home; float to[3]; double long_; float high; } SaidStep;
LIST(SaidStep, SaidSteps);
typedef struct { int k; float v[6]; } SaidFoot;                             // a foot in the air, or (its first number) a heel
LIST(SaidFoot, SaidFeet);
typedef struct {
    double at; bool guard, again, hold; Says says;
    bool reaches[2], swings[2]; V3 reach[2]; float swing[2];
    SaidFingerses fingers; SaidEvents events; SaidSteps steps; SaidFeet heels, air;
    bool has_low, has_lie; float low, lie; const Lag *lag;
} SaidLine;
LIST(SaidLine, SaidLines);
typedef struct { double long_; const Lag *lag; bool laid; size_t again; double each; SaidLines lines; } Written;
bool written_of(Mem *m, const char *name, Written *out);
void written_blend(Mem *m, const DollSet *g, const char *kind, const char *const names[3], const float much[3], const bool free[2], DollSet out[3]);

// ---- lying.c: a body on the ground by its skin
typedef struct { const Figure *f; SkinAts body, arms[2], feet[2]; } Lying;
Lying lying_new(Mem *m, const Figure *f, const Doll *d);
void lying_put(const Lying *l, const Doll *d, Pose p, float floor, float much);
void lying_legs(const Lying *l, const Doll *d, Pose p, float floor);
void lying_arms(const Lying *l, const Doll *d, Pose p, float floor);

// ---- show.c
typedef struct { double from, to; int k; V3 at; } HeldAt;
LIST(HeldAt, HeldAts);
/// What a blow that is not over yet still has to do before anything else but the like of it.
typedef struct { bool is; double long_; DollBase to; float home[2][3]; bool foot; BlowPoses backs; } After;
/// How what both hands hold is to be turned at a time of a blow: as the blow has it told, not as one arm by itself came to it.
typedef struct { double t; Quat turn; } Led;
LIST(Led, Leds);
typedef struct Show {
    Mem *m, *keep;                              // keep: of what the clip has afterwards
    const PlayHelp *help;
    float up; bool has_hill; Quat hill;         // how high its feet stand, and how the hill it stands on is turned
    Doll d; Score s; double now;
    DollBase base; Stance stance; bool other;   // other: its left does what is told of its right
    DollSet set;                                // the pose it last had
    Events events; Words notes; Jsons did; bool parried;
    Keys breath, drift, lying;
    HeldAts held;
    After after;
    Leds led; bool leads;                                                   // of a blow with a thing in both hands, by time
    bool started; DollBase start; float start_spot[2][3];
    Chance dice; const char *style;
    float spot[2][3];                           // a flat foot's ankle, and the way it points
    bool looped;
    D2s blows, strikes, tossed;
    bool has_along; DollSet along;
} Show;
static inline float quick(float x) { return soft01f(clamp01f(x)); }
static inline double show_s(const Show *s, double seconds) { return seconds * s->d.slow; }
static inline int show_side(const Show *s, int k) { return s->other ? 1 - k : k; }
static inline void key1(Mem *m, Keys *k, double t, float v, REase e) { PUSH(m, *k, (Key){.t = t, .ease = e, .c = {v}}); }
static inline void window(Mem *m, D2s *l, double a, double z) { PUSH(m, *l, (D2){{a, z}}); }
static inline float hypot2(float a, float b) { return hypotf(a, b); }
DollSet show_own(const Show *s, const DollSet *set);
void show_led(Show *s, double t, const DollSet *own);
void show_key(Show *s, double t, const DollSet *set, const Lag *lag, REase e);
void show_stood(const Show *s, int k, const float v[3], float out[3]);
void show_plant(Show *s, int k, double t);
void show_step(Show *s, int k, double from, double to, const float spot[3], float high);
void show_foot(Show *s, int k, double t, float x, float y, float z, float tip, float with, float yaw, float off, REase e);
void show_pivot(Show *s, int k, double t, float yaw, float tip, REase e);
void show_fingers(Show *s, int k, double t, const char *pose, float much);
void show_event(Show *s, const char *name, double t, double long_, size_t bone);       // long_ below 0: a moment
size_t show_hand(const Show *s, int k);                                     // the bone of that hand, or NO_BONE
void show_finish(Show *s);
float show_hand_at(const Show *s, int k, DollSet *set, V3 p);
V3 show_hand_of(const Show *s, int k, const DollSet *set);
void show_home(Show *s, double long_);
void show_close(Show *s, double t);
bool show_place(Show *s, const RSpot *at, const char *what, V3 *out, const char **why);
/// An act that is written down, played from now on; when it ends, and in what pose.
double show_written(Show *s, const Written *w, double pace, double hold, size_t count, float much, DollSet *last);
static inline bool eq(const char *a, const char *b) { return !strcmp(a, b); }
#define ONE_OF(name, ...) one_of((name), (const char *const[]){__VA_ARGS__}, sizeof((const char *const[]){__VA_ARGS__}) / sizeof(char *))
static inline bool one_of(const char *s, const char *const *all, size_t n) { for (size_t i = 0; i < n; i++) if (eq(s, all[i])) return true; return false; }
#define PUTS(to, ...) do { const float v_[] = {__VA_ARGS__}; _Static_assert(sizeof v_ == sizeof(to), "as many numbers"); memcpy(to, v_, sizeof v_); } while (0)
#define PUTS2(to, ...) do { PUTS((to)[0], __VA_ARGS__); PUTS((to)[1], __VA_ARGS__); } while (0)

// ---- gesture.c
void gesture_idle(Show *s, const RPlay *p);
bool gesture_look(Show *s, const RPlay *p, const char **why);
float gesture_reach(const Show *s, DollSet *set, int k, V3 p);
bool gesture_play(Show *s, const RPlay *p, const char **why);

// ---- fight.c
void fight_face(Show *s, float yaw, double long_);
bool fight_strike(Show *s, const RPlay *p, const char **why);
void fight_recover(Show *s, const After *a);
void fight_puff(Show *s, double from, double to, float much);
void fight_block(Show *s, const RPlay *p);
void fight_dodge(Show *s, const RPlay *p);
void fight_jump(Show *s, const RPlay *p);
void fight_hurt(Show *s, const RPlay *p);
void fight_fall(Show *s, const RPlay *p);
