// The kinds there are, each as it is usually built. Snakes after photographs and measured ones: how long a head is beside the body, where its
// eye sits, how many rows of scales go round.
#include "serpent/serpent.h"

const SerpentKind serpent_KINDS[SERPENT_KINDS] = {
    {.name = "snake", .form = SERPENT_SNAKE, .long_ = 1.4, .thick = 0.034, .bones = 32, .tris = 11000,
        .body = {{0.f, .02f}, {.04f, .09f}, {.12f, .22f}, {.22f, .42f}, {.34f, .72f}, {.55f, 1.f}, {.78f, .92f}, {.90f, .72f}, {.96f, .57f}, {1.f, .52f}}, .flat = .80f,
        .head = 1.10f, .corner = .30f, .eye = {.665f, .42f, .072f},
        .skull = {{0.f, .243f, .229f, .189f, 2.f}, {.10f, .254f, .226f, .182f, 2.f}, {.22f, .280f, .222f, .165f, 2.1f}, {.36f, .288f, .220f, .150f, 2.3f}, {.52f, .262f, .222f, .130f, 2.6f}, {.66f, .222f, .214f, .110f, 2.9f}, {.80f, .180f, .176f, .092f, 2.8f}, {.92f, .146f, .142f, .078f, 2.5f}, {1.f, .122f, .118f, .066f, 2.3f}},
        .columns = 17, .keel = 0.f, .plated = true, .coats = {"green", "garter", "corn", "coral", "black", "brown"}},
    {.name = "python", .form = SERPENT_SNAKE, .long_ = 3.6, .thick = 0.125, .bones = 40, .tris = 14000,
        .body = {{0.f, .03f}, {.04f, .14f}, {.10f, .30f}, {.20f, .60f}, {.34f, .90f}, {.52f, 1.f}, {.70f, .92f}, {.84f, .70f}, {.93f, .52f}, {.97f, .46f}, {1.f, .45f}}, .flat = .76f,
        .head = 1.02f, .corner = .26f, .eye = {.700f, .46f, .046f},
        .skull = {{0.f, .227f, .214f, .168f, 2.f}, {.09f, .240f, .206f, .162f, 2.f}, {.20f, .292f, .200f, .152f, 2.1f}, {.32f, .335f, .200f, .138f, 2.3f}, {.44f, .326f, .198f, .124f, 2.6f}, {.58f, .280f, .190f, .108f, 2.9f}, {.72f, .230f, .168f, .094f, 3.0f}, {.86f, .190f, .140f, .082f, 2.8f}, {.95f, .166f, .122f, .072f, 2.5f}, {1.f, .150f, .110f, .064f, 2.3f}},
        .columns = 45, .keel = 0.f, .slit = true, .coats = {"python", "albino", "green", "black", "sand"}},
    {.name = "viper", .form = SERPENT_SNAKE, .long_ = 1.1, .thick = 0.056, .bones = 32, .tris = 12000,
        .body = {{0.f, .04f}, {.05f, .16f}, {.12f, .30f}, {.20f, .52f}, {.34f, .86f}, {.52f, 1.f}, {.72f, .92f}, {.85f, .70f}, {.93f, .45f}, {.97f, .37f}, {1.f, .36f}}, .flat = .74f,
        .head = .98f, .corner = .24f, .eye = {.660f, .56f, .054f}, .fang = .27f,
        .skull = {{0.f, .184f, .176f, .136f, 2.f}, {.07f, .190f, .176f, .138f, 2.f}, {.17f, .310f, .186f, .144f, 2.1f}, {.27f, .392f, .198f, .142f, 2.3f}, {.38f, .388f, .206f, .134f, 2.6f}, {.52f, .312f, .208f, .118f, 3.0f}, {.66f, .244f, .200f, .102f, 3.4f}, {.80f, .204f, .176f, .090f, 3.4f}, {.92f, .180f, .154f, .080f, 3.0f}, {1.f, .164f, .140f, .070f, 2.7f}},
        .columns = 25, .keel = .8f, .slit = true, .coats = {"adder", "gaboon", "green", "sand", "black"}},
    {.name = "rattler", .form = SERPENT_SNAKE, .long_ = 1.5, .thick = 0.066, .bones = 34, .tris = 13000,
        .body = {{0.f, .22f}, {.04f, .28f}, {.10f, .38f}, {.20f, .62f}, {.34f, .90f}, {.52f, 1.f}, {.72f, .92f}, {.85f, .70f}, {.93f, .45f}, {.97f, .36f}, {1.f, .35f}}, .flat = .74f, .rattle = 1.f,
        .head = .92f, .corner = .24f, .eye = {.660f, .56f, .052f}, .fang = .27f,
        .skull = {{0.f, .190f, .184f, .140f, 2.f}, {.07f, .196f, .182f, .142f, 2.f}, {.17f, .306f, .190f, .146f, 2.1f}, {.27f, .380f, .200f, .144f, 2.3f}, {.38f, .376f, .208f, .136f, 2.6f}, {.52f, .310f, .210f, .120f, 3.0f}, {.66f, .252f, .202f, .104f, 3.4f}, {.80f, .216f, .178f, .092f, 3.3f}, {.92f, .192f, .156f, .082f, 2.9f}, {1.f, .174f, .140f, .072f, 2.6f}},
        .columns = 27, .keel = .7f, .slit = true, .coats = {"diamond", "sand", "black", "adder"}},
    {.name = "cobra", .form = SERPENT_SNAKE, .long_ = 1.9, .thick = 0.052, .bones = 38, .tris = 14000,
        .body = {{0.f, .02f}, {.05f, .14f}, {.14f, .32f}, {.26f, .66f}, {.45f, 1.f}, {.66f, .98f}, {.80f, .86f}, {.90f, .74f}, {.96f, .62f}, {1.f, .56f}}, .flat = .80f, .hood = 1.f,
        .head = 1.05f, .corner = .28f, .eye = {.640f, .44f, .054f}, .fang = .09f,
        .skull = {{0.f, .275f, .259f, .213f, 2.f}, {.10f, .284f, .250f, .202f, 2.f}, {.22f, .305f, .236f, .180f, 2.1f}, {.36f, .316f, .222f, .160f, 2.3f}, {.52f, .290f, .218f, .140f, 2.6f}, {.66f, .250f, .206f, .118f, 2.9f}, {.80f, .212f, .174f, .098f, 2.8f}, {.92f, .180f, .146f, .082f, 2.5f}, {1.f, .154f, .124f, .070f, 2.3f}},
        .columns = 21, .keel = 0.f, .plated = true, .coats = {"olive", "king", "black", "sand"}},
    {.name = "worm", .form = SERPENT_WORM, .long_ = 0.18, .thick = 0.0085, .bones = 20, .tris = 4000,
        .body = {{0.f, .30f}, {.02f, .62f}, {.06f, .82f}, {.15f, .92f}, {.45f, .94f}, {.62f, .96f}, {.66f, 1.12f}, {.74f, 1.12f}, {.78f, 1.f}, {.88f, .92f}, {.95f, .72f}, {.985f, .42f}, {1.f, .20f}}, .flat = .86f, .coats = {"earth", "pink", "black", "leech"}},
    {.name = "sandworm", .form = SERPENT_MAW, .long_ = 16., .thick = 1.8, .bones = 28, .tris = 18000,
        .body = {{0.f, .06f}, {.03f, .24f}, {.10f, .46f}, {.22f, .72f}, {.40f, .92f}, {.62f, 1.f}, {.82f, .98f}, {.93f, .96f}, {1.f, 1.f}}, .flat = .92f, .coats = {"sand", "flesh", "ash", "jungle"}},
    {.name = "tentacle", .form = SERPENT_TENTACLE, .long_ = 2.4, .thick = 0.26, .bones = 24, .tris = 9000,
        .body = {{0.f, 1.16f}, {.03f, 1.04f}, {.10f, .92f}, {.25f, .72f}, {.50f, .46f}, {.75f, .235f}, {.90f, .115f}, {.97f, .055f}, {1.f, .02f}}, .flat = .86f, .coats = {"red", "purple", "green", "grey", "black", "pale"}},
    {.name = "slime", .form = SERPENT_SLIME, .long_ = 0.62, .thick = 0.95, .bones = 9, .tris = 5000, .flat = 1.f, .coats = {"green", "blue", "pink", "purple", "amber", "tar"}},
    {.name = "row", .form = SERPENT_ROW, .long_ = 1., .thick = 0.06, .bones = 12, .tris = 3000, .flat = 1.f},
};
const SerpentKind *serpent_kind(Text name) {
    for (size_t i = 0; i < SERPENT_KINDS; i++) if (recipe_is(name, serpent_KINDS[i].name)) return &serpent_KINDS[i];
    return NULL;
}
bool serpent_usual(Text kind, RSerpent *out) {
    const SerpentKind *k = serpent_kind(kind);
    if (!k) return false;
    *out = (RSerpent){.kind = recipe_words(k->name), .name = recipe_words("body"), .up = d3(0., 0., 1.), .thick = k->thick, .head = 1., .hood = k->hood > 0.f, .rattle = k->rattle > 0.f, .suckers = k->form == SERPENT_TENTACLE ? 2 : 0, .bones = k->bones, .tris = k->tris, .seed = 1};
    return true;
}
/// How thick a kind is there, of its thickest: through its stops, smoothly and never past them.
float serpent_stops(const SerpentStop *p, float t) {
    size_t n = 1;
    while (n < SERPENT_STOPS && p[n].at > p[n - 1].at) n++;
    if (t <= p[0].at) return p[0].r;
    size_t i = 1;
    while (i < n && p[i].at < t) i++;
    if (i == n) return p[n - 1].r;
#define SLOPE(k) ((k) == 0 || (k) + 1 == n ? 0.f : ({ float a_ = (p[k].r - p[(k) - 1].r) / (p[k].at - p[(k) - 1].at), b_ = (p[(k) + 1].r - p[k].r) / (p[(k) + 1].at - p[k].at); a_ * b_ <= 0.f ? 0.f : 2.f * a_ * b_ / (a_ + b_); }))
    const float w = p[i].at - p[i - 1].at, x = (t - p[i - 1].at) / w, a = i == 1 ? (p[1].r - p[0].r) / w * 1.5f : SLOPE(i - 1), b = i + 1 == n ? (p[i].r - p[i - 1].r) / w * .5f : SLOPE(i), y = x * x, z = y * x;
#undef SLOPE
    return (2.f * z - 3.f * y + 1.f) * p[i - 1].r + (z - 2.f * y + x) * w * a + (3.f * y - 2.f * z) * p[i].r + (z - y) * w * b;
}
void serpent_laid(Mem *m, RSerpent *r, double long_) {
    const SerpentKind *k = serpent_kind(r->kind);
    if (!k) give_up("a serpent of no kind");
    if (!(long_ > 0.)) long_ = k->long_;
    r->line = (D3s){0};
    if (k->form == SERPENT_TENTACLE || k->form == SERPENT_SLIME) {                  // stands, its suckers to the front
        for (int i = 0; i < 9; i++) PUSH(m, r->line, d3(0., 0., long_ * i / 8.));
        r->up = d3(0., 1., 0.);
        return;
    }
    // On its belly, its nose to the front, as much ahead of the middle as behind it.
    const double half = r->thick * .5 * (double)k->flat;
    enum { N = 32 };
    const double head = k->form == SERPENT_SNAKE ? r->thick * (double)k->head * r->head / long_ : 0.;
    for (int i = 0; i <= N; i++) {
        const double t = (double)i / (double)N;
        double z = half * (double)(k->form == SERPENT_ROW ? 1.f : serpent_stops(k->body, leastf((float)(t / (1. - head)), 1.f)));
        PUSH(m, r->line, d3(0., long_ * (.5 - t), z));
    }
    r->up = d3(0., 0., 1.);
}
