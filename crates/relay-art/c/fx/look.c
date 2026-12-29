// What an effect will cost a game to draw, and what is to be said of it before it goes there. The C of src/fx/look.rs, but for its calls of
// the service (`effect_named`, `effect_look`).
#include <stdio.h>
#include "fx/in.h"
#include "render/opts.h"

#define LAYERS 6.f        // more over each other than this, where it is thickest, is slow when it fills the screen
#define MANY 5000.f       // more particles at once than this are slow whatever their size
#define FLAKES 5000.f     // as many flakes as the import makes of one effect (art_fx.py)

void fx_cost(const FxAsk *a, float *particles, float *times_over) {
    float slow = mostf(a->speed, 0.05f), strike = a->strike ? 1.f : 0.f, many = 1.f, layers = 1.f;
    bool torn = a->like.churn > 0.f, smokes = a->smoke > 0.f;
    switch ((FxKind)a->kind) {
    // Its ball is on a card 4.4 of its half width a side, whose tongues a pixel looks for in 14 steps: as dear as two cards more. Wisps lie
    // over that.
    case FX_ORB: many = 1.f + 7.8f * a->wisps / slow + 190.f * a->sparks / slow; layers = 3.f + 1.1f * a->wisps / slow; break;
    case FX_BEAM: many = 20.f + (90.f * a->sparks) / slow + 48.f * strike; layers = 1.2f; break;
    case FX_STREAM: many = 35.f + (170.f * a->sparks) / slow + 20.f * strike; layers = 1.2f; break;
    case FX_LIGHTNING: many = 4.f + 0.45f * a->rate * slow + 40.f * strike; layers = 1.f + 0.45f * a->rate * slow; break;
    case FX_RING: many = 50.f + 100.f * a->sparks; layers = 1.6f; break;
    case FX_SHIELD: many = 2.f + 62.f * a->sparks; break;
    case FX_TRAIL: many = 120.f * a->seconds; break;
    // Over a body and as far round it as they rise: 1.6 square metres or so.
    case FX_AURA: many = 36.f * a->wisps / slow + 130.f * a->sparks / slow; layers = 1.f + 36.f * a->wisps / slow * 10.9f * a->size * a->size / 1.6f; break;
    case FX_FLAME: many = 4.f + (smokes ? torn ? 24.f : 27.f : 0.f) + 56.f * a->like.embers * a->sparks / slow; layers = smokes ? torn ? 5.4f : 4.f : 1.f; break;
    case FX_SPLASH: many = 4.f + 77.f * a->sparks; layers = 1.8f; break;
    // Its cloud on one card; the arms of its pieces and its dust lie over that.
    case FX_EXPLOSION: many = 5.f + 190.f * a->sparks + 195.f * a->many + 130.f * a->dust; layers = 1.4f + 1.2f * a->many + 1.5f * a->dust; break;
    case FX_MUZZLE: many = 8.f + 5.f * a->many + 26.f * a->sparks; layers = 2.5f; break;
    case FX_WATER: many = 66.f + 35.f * a->sparks / slow; layers = 1.1f; break;
    case FX_LEAVES: case FX_PETALS: case FX_FEATHERS: case FX_ASH: case FX_SNOW: case FX_RAIN: case FX_DUST:
        many = (float)(round((double)fx_flying_many(a) * 1e4) / 1e4) * 4.f; break;
    case FX_KINDS: break;
    }
    *particles = roundf(many);
    *times_over = layers;
}

static void finding(JsonOut *o, bool *any, const char *check, const char *message, const char *fix) {
    if (!*any) { json_key(o, "findings"); json_open(o, '['); *any = true; }
    json_open(o, '{');
    json_key(o, "check"); json_say(o, check);
    json_key(o, "severity"); json_say(o, "warning");
    json_key(o, "message"); json_say(o, message);
    json_key(o, "fix"); json_say(o, fix);
    json_close(o, '}');
}
void fx_put_said(JsonOut *o, const FxAsk *a) {
    float many, layers;
    fx_cost(a, &many, &layers);
    json_key(o, "loop_s"); json_real32(o, a->round);
    json_key(o, "in_a_game");
    json_open(o, '{');
    json_key(o, "particles"); json_real32(o, many);
    json_key(o, "times_over"); json_real32(o, roundf(layers * 10.f) / 10.f);
    json_close(o, '}');
    bool any = false;
    char words[200];
    if (fx_flies((FxKind)a->kind) && many > FLAKES) {
        snprintf(words, sizeof words, "%.0f of them round the camera in a game; the import makes %.0f", opts_short(many), (double)FLAKES);
        finding(o, &any, "fx_many", words, "a smaller many, or two effects with other sizes");
    } else if (many > MANY) {
        snprintf(words, sizeof words, "%.0f particles at once in a game", opts_short(many));
        finding(o, &any, "fx_many", words, "a smaller sparks");
    }
    if (layers > LAYERS) {
        snprintf(words, sizeof words, "a pixel of it is drawn %.0f times over in a game: slow where it fills the screen", (double)layers);
        finding(o, &any, "fx_overdraw", words, a->kind == FX_LIGHTNING ? "a smaller rate" : "a smaller wisps, or a higher speed, which has each gone sooner");
    }
    if (any) json_close(o, ']');
}
