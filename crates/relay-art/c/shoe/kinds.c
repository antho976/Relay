// The kinds of shoes, as src/rig/shoe/mod.rs has them.
#include "shoe/kinds.h"
#include <string.h>

const ShoeKind shoe_KINDS[SHOE_KINDS] = {
    {"ankle", {"boot", "chelsea"}, 0.20f, 0.009f, 0.027f, "round", {0.0055f, 0.0075f}, 0.f, 0.f, 0.0034f, false, 0, false, false, SHOE_GUSSET, SHOE_STACKED, 0.f, 0.f, {"BlackRubber", "BlackCloth", "Brass"}},
    {"riding", {"knee", "tall"}, 0.80f, 0.008f, 0.030f, "round", {0.0075f, 0.0065f}, 0.001f, 0.f, 0.0036f, false, 0, false, false, SHOE_TALL, SHOE_STACKED, 0.f, 0.f, {"BlackLeather", "BlackCloth", "Brass"}},
    {"combat", {"work", "army"}, 0.42f, 0.0165f, 0.036f, "round", {0.0065f, 0.008f}, 0.f, 0.f, 0.0052f, true, 0, true, true, SHOE_LACED, SHOE_STACKED, 0.f, 0.f, {"BlackRubber", "BlackCloth", "Steel"}},
    {"shoe", {"low", "derby"}, -0.05f, 0.0085f, 0.025f, "round", {0.0045f, 0.006f}, 0.f, 0.f, 0.0036f, true, 0, true, false, SHOE_LACED, SHOE_STACKED, 0.f, 0.f, {"BlackLeather", "BlackCloth", "Brass"}},
    {"turnshoe", {"medieval", "poulaine"}, 0.10f, 0.0045f, 0.0055f, "pointed", {0.0060f, 0.008f}, 0.001f, 0.12f, 0.0006f, false, 1, false, false, SHOE_TURNED, SHOE_STACKED, 0.f, 0.f, {NULL, NULL, "Brass"}},
    {"sandal", {"strapped"}, 0.16f, 0.012f, 0.012f, "round", {0.0045f, 0.006f}, 0.f, 0.f, 0.0018f, false, 3, false, false, SHOE_OPEN, SHOE_STACKED, 0.f, 0.f, {NULL, NULL, "Brass"}},
    {"pump", {"court", "stiletto", "heels"}, 0.f, 0.0042f, 0.095f, "pointed", {0.0030f, 0.0030f}, 0.f, 0.f, 0.f, false, 0, false, false, SHOE_COURT, SHOE_STILETTO, 0.f, 1.f, {"BlackLeather", "BlackCloth", "Brass"}},
    {"bootie", {"heeled", "heeled_ankle"}, 0.24f, 0.0050f, 0.085f, "almond", {0.0032f, 0.0045f}, 0.f, 0.f, 0.f, false, 0, false, false, SHOE_SLEEK, SHOE_BLOCK, 0.f, 0.85f, {"BlackRubber", "BlackCloth", "Steel"}},
    {"dress_boot", {"heeled_knee"}, 0.88f, 0.0050f, 0.090f, "almond", {0.0032f, 0.0040f}, 0.f, 0.f, 0.f, false, 0, false, false, SHOE_SLEEK, SHOE_CONE, 0.f, 0.85f, {"BlackRubber", "BlackCloth", "Steel"}},
    {"thigh_boot", {"thigh", "overknee"}, 1.5f, 0.0050f, 0.100f, "almond", {0.0030f, 0.0030f}, 0.f, 0.f, 0.f, false, 0, false, false, SHOE_SLEEK, SHOE_STILETTO, 0.f, 0.9f, {"BlackRubber", "BlackCloth", "Steel"}},
    {"heeled_sandal", {"strappy", "high_sandal"}, 0.16f, 0.0055f, 0.095f, "almond", {0.0030f, 0.0030f}, 0.f, 0.f, 0.0004f, false, 3, false, false, SHOE_OPEN, SHOE_STILETTO, 0.f, 0.7f, {"BlackLeather", NULL, "Brass"}},
    {"wedge", {"wedges"}, 0.f, 0.0050f, 0.085f, "almond", {0.0032f, 0.0035f}, 0.f, 0.f, 0.0010f, false, 0, false, false, SHOE_COURT, SHOE_WEDGE, 0.018f, 0.8f, {"BlackRubber", "BlackCloth", "Brass"}},
};
const char *const shoe_SHAPES[SHOE_SHAPES] = {"block", "stacked", "stiletto", "cone", "wedge"}, *const shoe_TOES[SHOE_TOES] = {"round", "almond", "pointed", "square"};

const ShoeKind *shoe_kind(const char *name) {
    for (size_t i = 0; i < SHOE_KINDS; i++) {
        const ShoeKind *k = &shoe_KINDS[i];
        if (!strcmp(k->name, name)) return k;
        for (size_t j = 0; j < 3; j++) if (k->also[j] && !strcmp(k->also[j], name)) return k;
    }
    return NULL;
}
