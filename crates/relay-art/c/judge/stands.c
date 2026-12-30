// A body of a file that lies, stands on its head or is a giant: what a wrong way up, or centimetres for metres, make of it. Told by its legs, whose bones say
// in most files that they are ones.
#include "judge/judge.h"

/// Whether a name has a word in it, large or small.
static bool has_word(const char *name, const char *word) {
    const size_t n = strlen(word);
    for (const char *c = name; *c; c++) { size_t k = 0; while (k < n && c[k] && (c[k] | 32) == word[k]) k++; if (k == n) return true; }
    return false;
}
bool judge_is_leg(const char *name) { return has_word(name, "thigh") || has_word(name, "leg") || has_word(name, "calf") || has_word(name, "shin"); }
#define SAY(check_, message_, fix_) PUSH(m, *out, (RigFinding){.check = check_, .message = message_, .fix = fix_})
void judge_stands(Mem *m, const Figure *f, Pose g, float tall, RigFindings *out) {
    const size_t bones = f->joints.n;
    size_t legs = 0, arms = 0, tails = 0;
    float down = 0.f, along[2] = {0.f, 0.f}, all = 0.f;
    V3 one_way = v3(0.f, 0.f, 0.f);
    if (bones < 6 || g.n < bones) return;
    for (size_t j = 0; j < bones; j++) {
        const Joint *b = &f->joints.p[j];
        arms += has_word(b->name, "arm") || has_word(b->name, "hand");
        tails += has_word(b->name, "tail") || has_word(b->name, "wing") || has_word(b->name, "paw") || has_word(b->name, "hoof");
        // The first bone of a leg, and the last that hangs on it in a line: where it goes from there.
        if (!judge_is_leg(b->name) || (b->parent != NO_BONE && judge_is_leg(AT(f->joints, b->parent).name))) continue;
        float far = 0.f;
        V3 way = v3(0.f, 0.f, 0.f);
        for (size_t k = j + 1; k < bones; k++) {
            size_t up = k;
            for (size_t n = 0; n < bones && up != NO_BONE && up != j; n++) up = AT(f->joints, up).parent;
            const V3 d = sub(AT(g, k).t, AT(g, j).t);
            if (up == j && len(d) > far) { far = len(d); way = d; }
        }
        if (far < .1f * tall && far < .1f) continue;
        legs++;
        down -= way.c[2];
        for (int k = 0; k < 2; k++) along[k] += fabsf(way.c[k]);
        one_way = add(one_way, way);
        all += far;
    }
    if (legs < 2 || legs > 4 || !(all > 0.f)) return;
    if (down < -.7f * all) SAY("up", "it stands on its head: its legs go up from its hips", "turn it over where it was made; glTF has +Y up and an export from Z up has to say so");
    // Legs that go apart to all sides are those of one that squats or crawls, a toad or a spider: one that was laid down has them side by side.
    else if (fabsf(down) < .3f * all && len(one_way) > .7f * all) SAY("up", rig_words(m, "it lies down: its legs run along %s and not down", along[1] > along[0] ? "Y" : "X"), "turn it a quarter up where it was made (glTF has +Y up, and an export from Z up has to say so), unless it is to lie");
    // Two legs and arms: a person, or near one.
    else if (down > .5f * all && legs == 2 && arms > 1 && !tails && tall <= 30.f && (tall > 6.f || tall < .1f)) SAY("size", rig_words(m, "it has a person's bones and is %.3g m tall", (double)tall), "check the units it was exported in, and what scale the import adds; a person is about 1.8 m");
}
