// Models from outside taken in, by themselves for the checkers (check.sh), on one made here: a ball in two halves that share no point, of two
// materials and one picture, a hole in it and a smaller ball inside.
//   test body             what is mended and said, how it stands, and that every place of the body finds its own look again; one thread and eight alike
//   test light            light painted into a picture is found and goes; a pattern with none is left
//   test full             a picture that thousands of faces show whole
//   test card             a picture alone is taken in as two triangles that show it the right way up, and one cut short is refused
//   test spoilt <n>       n such files with bytes spoilt: refused with a reason or taken in, and no memory touched but their own
//   test race <n>         n threads that ask one file for its light
// run: body
// run: light
// run: full
// run: card
// run: spoilt 150
// threads: race 4
#include "adopt/in.h"
#include "file/png.h"

#define SAY(...) do { printf(__VA_ARGS__); fflush(stdout); exit(1); } while (0)
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static float real(uint32_t *s) { return (float)next(s) / 16777216.f; }
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }

enum { ROUND = 48, HIGH = 24, WIDE = 128 };
static const float TURN = 6.2831853f;
static float seen(float x) { return x <= .0031308f ? 12.92f * x : 1.055f * powf(x, 1.f / 2.4f) - .055f; }          // as a screen has it
typedef enum { PLAIN, LIT, SPOTTED, DARK } Skin;
static void putf(Mem *m, Bytes *b, float x) { bytes_put(m, b, &x, 4); }
/// Where a ball's place is in the file's ways (y up), and there one long.
static V3 on_ball(int i, int j) { const float a = (float)(i % ROUND) * TURN / (float)ROUND, b = (float)j * TURN / 2.f / (float)HIGH; return v3(sinf(b) * cosf(a), cosf(b), sinf(b) * sinf(a)); }
static Bytes picture(Mem *m, Skin skin) {
    Bytes px = {0}, out = {0};
    for (int y = 0; y < WIDE; y++) for (int x = 0; x < WIDE; x++) {
        const float a = ((float)x + .5f) / (float)WIDE * TURN, b = ((float)y + .5f) / (float)WIDE * TURN / 2.f, up = cosf(b), side = sinf(b) * cosf(a);
        float by = .3f;
        if (skin == LIT || skin == DARK) by = .3f * expf(.8f * up + .5f * side);
        // As light and dark, but by no way it looks: small squares.
        if (skin == SPOTTED) by = ((x / 8 + y / 8) & 1) ? .5f : .1f;
        const float c[3] = {by, by * .8f, by * .5f};
        for (int k = 0; k < 3; k++) { uint8_t v = (uint8_t)lroundf(255.f * withinf(seen(c[k]), 0.f, 1.f));
            // Here and there as good as black, and red by one step of the picture's noise.
            if (skin == DARK && (x / 4 * 7 + y / 4 * 13) % 11 == 0) v = k == 0;
            bytes_put(m, &px, &v, 1);
        }
    }
    Wrong w;
    if (!png_write(m, &(PngAsk){.wide = WIDE, .high = WIDE, .kind = PNG_RGB, .bits = 8, .how = PNG_QUICK}, px.p, px.n, &out, &w)) SAY("no picture: %s\n", w.why);
    return out;
}
static Bytes model(Mem *m, Skin skin, bool whole_) {
    Bytes data = {0}, js = {0}, out = {0};
    size_t from[3][5];
    for (int half = 0; half < 3; half++) {
        const int lo = half == 1 ? HIGH / 2 : 0, hi = half == 0 ? HIGH / 2 : HIGH;
        const float size = half == 2 ? .3f : 1.f;
        uint32_t n = 0;
        from[half][0] = data.n;
        for (int j = lo; j <= hi; j++) for (int i = 0; i <= ROUND; i++, n++) { const V3 p = on_ball(i, j); for (int k = 0; k < 3; k++) putf(m, &data, p.c[k] * size); }
        from[half][1] = data.n;
        for (int j = lo; j <= hi; j++) for (int i = 0; i <= ROUND; i++) { putf(m, &data, (float)i / (float)ROUND); putf(m, &data, (float)j / (float)HIGH); }
        from[half][2] = data.n;
        uint32_t many = 0;
        for (int j = lo; j < hi; j++) for (int i = 0; i < ROUND; i++) {
            const uint32_t a = (uint32_t)((j - lo) * (ROUND + 1) + i), c = a + ROUND + 1, q[2][3] = {{a, a + 1, c + 1}, {a, c + 1, c}};
            for (int t = 0; t < 2; t++) {
                if ((t == 0 && j == 0) || (t == 1 && j == HIGH - 1)) continue;
                if (!whole_ && half == 0 && j == 6 && i == 5) continue;
                for (int k = 0; k < 3; k++) bytes_put(m, &data, &q[t][k], 4);
                many += 3;
            }
        }
        from[half][3] = n;
        from[half][4] = many;
    }
    const size_t pic = data.n;
    const Bytes px = picture(m, skin);
    bytes_put(m, &data, px.p, px.n);
    while (data.n % 4) bytes_put(m, &data, "", 1);
#define PUT(...) do { const char *t_ = ask_say(m, __VA_ARGS__); bytes_put(m, &js, t_, strlen(t_)); } while (0)
    PUT("{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":%zu}],\"images\":[{\"mimeType\":\"image/png\",\"bufferView\":9}],\"textures\":[{\"source\":0}],\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],", data.n);
    PUT("\"nodes\":[{\"mesh\":0},{\"mesh\":1}],\"materials\":[{\"name\":\"Upper\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":0,\"roughnessFactor\":0.4}},"
        "{\"name\":\"Lower\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0},\"metallicFactor\":1,\"roughnessFactor\":0.2}}],\"bufferViews\":[");
    for (int h = 0; h < 3; h++) PUT("{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu},{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu},",
        from[h][0], from[h][3] * 12, from[h][1], from[h][3] * 8, from[h][2], from[h][4] * 4);
    PUT("{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu}],\"accessors\":[", pic, px.n);
    for (int h = 0; h < 3; h++) { const char *r = h == 2 ? "0.3" : "1"; PUT("%s{\"bufferView\":%d,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC3\",\"min\":[-%s,-%s,-%s],\"max\":[%s,%s,%s]},{\"bufferView\":%d,\"componentType\":5126,\"count\":%zu,\"type\":\"VEC2\"},{\"bufferView\":%d,\"componentType\":5125,\"count\":%zu,\"type\":\"SCALAR\"}",
        h ? "," : "", h * 3, from[h][3], r, r, r, r, r, r, h * 3 + 1, from[h][3], h * 3 + 2, from[h][4]); }
    PUT("],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"TEXCOORD_0\":1},\"indices\":2,\"material\":0}]},{\"primitives\":[{\"attributes\":{\"POSITION\":3,\"TEXCOORD_0\":4},\"indices\":5,\"material\":1},{\"attributes\":{\"POSITION\":6,\"TEXCOORD_0\":7},\"indices\":8,\"material\":1}]}]}");
#undef PUT
    while (js.n % 4) bytes_put(m, &js, " ", 1);
    const uint32_t head[5] = {0x46546c67u, 2, (uint32_t)(12 + 8 + js.n + 8 + data.n), (uint32_t)js.n, 0x4e4f534au}, second[2] = {(uint32_t)data.n, 0x004e4942u};
    bytes_put(m, &out, head, sizeof head);
    bytes_put(m, &out, js.p, js.n);
    bytes_put(m, &out, second, sizeof second);
    bytes_put(m, &out, data.p, data.n);
    return out;
}
static const AdoptAsk PLAIN_ASK = {.path = "ball.glb", .height = 3., .up = "z", .front = "-y", .loose = .001, .skin = -1};

static uint64_t body(unsigned threads) {
    Mem m;
    mem_open(&m);
    const Bytes b = model(&m, PLAIN, false);
    Why why = NULL;
    const AdoptFile *f = adopt_read(&m, b.p, b.n, "ball", threads, &why);
    if (!f) SAY("not read: %s\n", why);
    AdoptTold told;
    Mesh mesh;
    if ((why = adopt_body(&m, f, &PLAIN_ASK, threads, &mesh, &told))) SAY("not taken in: %s\n", why);
    if (told.open != 4 || told.hidden != 1 || told.left || told.skinned) SAY("a hole of 4 edges and 1 piece inside, not %zu and %zu, %zu left\n", told.open, told.hidden, told.left);
    Box3 box;
    if (!mesh_box(&mesh, &box) || fabsf(box.lo.c[2]) > 1e-4f || fabsf(box.hi.c[2] - 3.f) > 1e-3f || fabsf(box.lo.c[0] + box.hi.c[0]) > .02f) SAY("it does not stand 3 m high over the middle: %g to %g\n", (double)box.lo.c[2], (double)box.hi.c[2]);
    const Report r = mesh_report(&mesh, threads);
    if (r.open || r.crowded || r.flipped || r.inside_out) SAY("not closed: %zu open\n", (size_t)r.open);
    // Each point is told where it was, and finds there what the file has: the upper half rough .4 and no metal, the lower .2 and all metal.
    const AdoptMarks names = adopt_marks("ball.glb");
    const Layer *at[4];
    for (int k = 0; k < 4; k++) if (!(at[k] = mesh_layer(&mesh, ask_say(&m, "mark:%s", names.is[k])))) SAY("a point has no mark %s\n", names.is[k]);
    uint64_t h = hashed(14695981039346656037u, mesh.at.p, mesh.at.n * sizeof *mesh.at.p);
    for (size_t i = 0; i < mesh.at.n; i++) {
        const V3 p = mesh.at.p[i], raw = v3(AT(at[1]->data.f32, i), AT(at[2]->data.f32, i), AT(at[3]->data.f32, i));
        if (fabsf(raw.c[2] * 3.f - p.c[2]) > 1e-3f) SAY("a point at %g m says it was at %g\n", (double)p.c[2], (double)raw.c[2] * 3.);
        AdoptSpot s;
        adopt_spot(f, raw, AT(at[0]->data.f32, i), v3(0.f, 0.f, 0.f), &s);
        const V3 c = adopt_color(f, &s, 0.f, 0.f), o = adopt_orm(f, &s, 0.f);
        if (!(s.is > .99f) || fabsf(c.c[0] - .3f) > .01f || fabsf(c.c[2] - .15f) > .01f) SAY("another colour than its own: %g %g %g\n", (double)c.c[0], (double)c.c[1], (double)c.c[2]);
        if (fabsf(p.c[2] - 1.5f) > .1f && (fabsf(o.c[0] - (p.c[2] > 1.5f ? .4f : .2f)) > .01f || fabsf(o.c[1] - (p.c[2] > 1.5f ? 0.f : 1.f)) > .01f)) SAY("at %g m rough %g metal %g\n", (double)p.c[2], (double)o.c[0], (double)o.c[1]);
        h = hashed(hashed(h, &s, sizeof s), &c, sizeof c);
    }
    // A hollow shut in it goes, and only that; a body with none stays as it is.
    Mesh two = mesh_copy(&m, &mesh);
    const uint32_t n = (uint32_t)mesh.at.n, corners = (uint32_t)mesh.corners.n;
    two.layers.n = 0;
    for (size_t i = 0; i < n; i++) PUSH(&m, two.at, add(mul(mesh.at.p[i], .5f), v3(0.f, 0.f, .75f)));
    for (size_t i = 0; i < faces_of(&mesh); i++) {
        for (uint32_t k = mesh.from.p[i + 1]; k-- > mesh.from.p[i];) PUSH(&m, two.corners, mesh.corners.p[k] + n);
        PUSH(&m, two.from, corners + mesh.from.p[i + 1]);
    }
    if (adopt_hollows(&m, &two, threads) != 1 || faces_of(&two) != faces_of(&mesh) || mesh_report(&two, threads).inside_out) SAY("the hollow in it is still there: %zu faces of %zu\n", faces_of(&two), faces_of(&mesh));
    if (adopt_hollows(&m, &two, threads)) SAY("a body without a hollow has one\n");
    // What is not of the skin says so, and new skin finds a colour all the same.
    AdoptSpot in;
    adopt_spot(f, v3(.7f, .5f, .5f), 1.f, v3(0.f, 0.f, 0.f), &in);
    const V3 c = adopt_color(f, &in, 0.f, 0.f);
    if (in.is > 0.f || !(c.c[0] > .2f && c.c[0] < .4f)) SAY("a place inside is taken for its skin\n");
    // One material alone, and one that is not there.
    AdoptAsk one = PLAIN_ASK;
    one.only = "Upper";
    if ((why = adopt_body(&m, f, &one, threads, &mesh, &told)) || !(told.tris > 0 && told.tris < faces_of(&f->mesh) / 2)) SAY("not the upper half alone: %s, %zu\n", why ? why : "", told.tris);
    one.only = "Wood";
    if (!(why = adopt_body(&m, f, &one, threads, &mesh, &told)) || !strstr(why, "Upper")) SAY("a material that is not there: %s\n", why ? why : "taken");
    mem_close(&m);
    return h;
}
static void light(void) {
    for (int k = 0; k < 2; k++) {
        Mem m;
        mem_open(&m);
        const Bytes b = model(&m, k ? SPOTTED : LIT, true);
        Why why = NULL;
        const AdoptFile *f = adopt_read(&m, b.p, b.n, "ball", 4, &why);
        if (!f) SAY("not read: %s\n", why);
        const float share_ = adopt_lit(f, 4);
        double spread[2] = {0., 0.};
        for (int flat = 0; flat < 2; flat++) {
            double s = 0., q = 0., n = 0.;
            for (size_t t = 0; t < faces_of(&f->mesh); t += 7) {
                const AdoptSpot at = {(uint32_t)t, {1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, 1.f};
                const double y = log((double)adopt_color(f, &at, 0.f, (float)flat).c[1] + 1e-4);
                s += y; q += y * y; n += 1.;
            }
            spread[flat] = sqrt(most(q / n - s * s / n / n, 0.));
        }
        printf("%s: %.0f%% found, spread %.2f to %.2f\n", k ? "spots" : "light", (double)share_ * 100., spread[0], spread[1]);
        if (!k && (share_ < .7f || spread[1] > spread[0] * .35)) SAY("the light painted in stays\n");
        V3 has[ADOPT_COLOURS];
        float shares[ADOPT_COLOURS];
        const size_t many = adopt_colours(f, 1.f, has, shares);
        if (k ? many != 2 || fabsf(shares[0] - .5f) > .1f || fabsf(has[0].c[0] + has[1].c[0] - .6f) > .05f : many != 1) SAY("%zu colours, the first %g of %g\n", many, (double)shares[0], (double)has[0].c[0]);
        if (k && share_ > 0.f) SAY("a pattern is taken for light\n");
        mem_close(&m);
    }
}
/// Taking light out makes nothing more than five times as bright, so that noise in the black stays unseen.
static void dark(void) {
    Mem m;
    mem_open(&m);
    const Bytes b = model(&m, DARK, true);
    Why why = NULL;
    const AdoptFile *f = adopt_read(&m, b.p, b.n, "ball", 4, &why);
    if (!f) SAY("not read: %s\n", why);
    const float share_ = adopt_lit(f, 4);
    float worst = 0.f;
    size_t black = 0;
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        const AdoptSpot at = {(uint32_t)t, {1.f / 3.f, 1.f / 3.f, 1.f / 3.f}, 1.f};
        const V3 was = adopt_color(f, &at, 0.f, 0.f), is = adopt_color(f, &at, 0.f, 1.f);
        if (was.c[0] > 0.f && was.c[0] < 1e-3f) { black++; worst = mostf(worst, is.c[0] / was.c[0]); }
    }
    printf("dark: %.0f%% found, %zu places as good as black, at most %.1f times as bright\n", (double)share_ * 100., black, (double)worst);
    if (!(share_ > 0.f) || black < 20 || worst > 5.01f) SAY("noise in the black is made a colour\n");
    mem_close(&m);
}
static void spoilt(int n) {
    Mem all;
    mem_open(&all);
    const Bytes b = model(&all, LIT, false);
    uint32_t seed = 11;
    int taken = 0;
    for (int i = 0; i < n; i++) {
        Mem m;
        mem_open(&m);
        Bytes x = {0};
        bytes_put(&m, &x, b.p, b.n);
        // Its words, its numbers or its picture, and now and then an end cut off.
        const size_t json = 2600;
        for (uint32_t k = 0, many = 1 + next(&seed) % 6; k < many; k++) {
            const size_t at = i % 3 ? 20 + next(&seed) % json : next(&seed) % x.n;
            x.p[at] = i % 3 == 1 ? (uint8_t)('0' + next(&seed) % 10) : (uint8_t)next(&seed);
        }
        if (i % 11 == 0) x.n = next(&seed) % x.n;
        Why why = NULL;
        const AdoptFile *f = adopt_read(&m, x.p, x.n, "x", 1, &why);
        if (!f && !(why && *why)) SAY("refused without a reason\n");
        if (f) {
            Mesh mesh;
            AdoptAsk ask = PLAIN_ASK;
            ask.skin = 0;
            why = adopt_body(&m, f, &ask, 1, &mesh, NULL);
            if (why && !*why) SAY("refused without a reason\n");
            taken += !why;
            (void)adopt_lit(f, 1);
            for (int k = 0; k < 40; k++) {
                AdoptSpot s;
                adopt_spot(f, v3(real(&seed), real(&seed), real(&seed)), 1.f, v3(0.f, 0.f, 1.f), &s);
                const V3 c = adopt_color(f, &s, real(&seed), 1.f), l = adopt_lean(f, &s, 0.f), g = adopt_glow(f, &s, 0.f);
                if (!isfinite(dot(c, c)) || !isfinite(dot(l, l)) || !isfinite(dot(g, g))) SAY("a colour that is no number\n");
            }
            pthread_mutex_destroy(f->lock);
        }
        mem_close(&m);
    }
    printf("%d of %d taken in\n", taken, n);
    mem_close(&all);
}
/// A wall whose every brick shows all of one picture: what its faces show is known long before all of them are looked at.
static void full(void) {
    enum { MANY = 4000, SIDE = 1024 };
    Mem m;
    mem_open(&m);
    Mesh wall = {0};
    V3s at = {0};
    Tris tris = {0};
    V2s uv = {0};
    Ids mat = {0};
    Flags uses = {0};
    Rgbas px = {0};
    for (uint32_t i = 0; i < MANY; i++) {
        static const V2 ON[2][3] = {{{{0.f, 0.f}}, {{1.f, 0.f}}, {{1.f, 1.f}}}, {{{0.f, 0.f}}, {{1.f, 1.f}}, {{0.f, 1.f}}}};
        for (int k = 0; k < 3; k++) { PUSH(&m, at, v3((float)i, ON[i % 2][k].c[0], ON[i % 2][k].c[1])); PUSH(&m, uv, ON[i % 2][k]); }
        PUSH(&m, tris, ((Tri){{i * 3, i * 3 + 1, i * 3 + 2}}));
        PUSH(&m, mat, 0);
    }
    wall = mesh_of_tris(&m, at, tris);
    PUSH(&m, uses, 1);
    SIZED(&m, px, SIDE * SIDE);
    FILL(px, ((Rgba){{90, 120, 30, 255}}));
    static const float BY[2][3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}};
    const Picture p = {.wide = SIDE, .high = SIDE, .px = px.p};
    const AdoptSteps *o = adopt_steps(&m, &p, false, &(AdoptUses){.mesh = &wall, .uv = &uv, .mat = &mat, .by = BY, .uses = &uses}, 1);
    const AdoptPic last = AT(o->of, o->of.n - 1);
    if (last.wide != 1 || last.px[0].c[1] != 120) SAY("another picture than it was\n");
    mem_close(&m);
    printf("a wall of one picture\n");
}
static void *ask_lit(void *f) { static _Thread_local float is; is = adopt_lit(f, 2); return is > .5f ? f : NULL; }
// ---- a picture alone
static void card(void) {
    Mem m;
    mem_open(&m);
    enum { ACROSS = 64, UP = 32 };
    // Red above and blue below, and its right half as clear as air.
    static uint8_t px[UP][ACROSS][4];
    for (int y = 0; y < UP; y++) for (int x = 0; x < ACROSS; x++) { const bool top = y < UP / 2; px[y][x][0] = top ? 255 : 0; px[y][x][1] = 0; px[y][x][2] = top ? 0 : 255; px[y][x][3] = x < ACROSS / 2 ? 255 : 0; }
    Bytes b = {0};
    Wrong w;
    if (!png_write(&m, &(PngAsk){.wide = ACROSS, .high = UP, .kind = PNG_RGBA, .bits = 8, .how = PNG_QUICK}, px, sizeof px, &b, &w)) SAY("no picture: %s\n", w.why);
    Why why = NULL;
    const AdoptFile *f = adopt_read(&m, b.p, b.n, "poster", 2, &why);
    if (!f) SAY("a picture is not taken in: %s\n", why);
    if (faces_of(&f->mesh) != 2 || fabsf(f->box.hi.c[0] - 2.f) > 1e-5f || fabsf(f->box.hi.c[2] - 1.f) > 1e-5f) SAY("it is no sheet twice as wide as high\n");
    static const struct { float x, z, red, blue, there; } AT_[] = {{.4f, .8f, 1.f, 0.f, 1.f}, {.4f, .2f, 0.f, 1.f, 1.f}, {1.6f, .8f, 1.f, 0.f, 0.f}};
    for (size_t i = 0; i < sizeof AT_ / sizeof *AT_; i++) {
        AdoptSpot s;
        adopt_spot(f, v3(AT_[i].x, 0.f, AT_[i].z), 1.f, v3(0.f, -1.f, 0.f), &s);
        const V3 c = adopt_color(f, &s, 0.f, 0.f);
        const float there = adopt_there(f, &s, 0.f);
        if (fabsf(there - AT_[i].there) > .02f) SAY("at %zu it is there by %g\n", i, (double)there);
        if (AT_[i].there > 0.f && (fabsf(c.c[0] - AT_[i].red) > .02f || fabsf(c.c[2] - AT_[i].blue) > .02f)) SAY("at %zu it is red %g, blue %g\n", i, (double)c.c[0], (double)c.c[2]);
    }
    for (size_t n = 1; n < b.n; n += n < 64 ? 1 : 37) if (adopt_read(&m, b.p, n, "poster", 1, &why) && n < b.n / 2) SAY("%zu bytes of %zu are taken for a picture\n", n, b.n);
    printf("a sheet that shows it\n");
    mem_close(&m);
}

int main(int argc, char **argv) {
    const int n = argc > 2 ? atoi(argv[2]) : 1;
    if (argc < 2) SAY("test body|light|spoilt <n>|race <n>\n");
    if (!strcmp(argv[1], "body")) { const uint64_t a = body(1), b = body(8); if (a != b) SAY("eight threads make another\n"); printf("%016llx\n", (unsigned long long)a); }
    else if (!strcmp(argv[1], "light")) { light(); dark(); }
    else if (!strcmp(argv[1], "full")) full();
    else if (!strcmp(argv[1], "card")) card();
    else if (!strcmp(argv[1], "spoilt")) spoilt(n);
    else {
        Mem m;
        mem_open(&m);
        const Bytes b = model(&m, LIT, true);
        Why why = NULL;
        const AdoptFile *f = adopt_read(&m, b.p, b.n, "ball", 4, &why);
        pthread_t all[16];
        if (!f || n > 16) SAY("not read\n");
        for (int i = 0; i < n; i++) if (pthread_create(&all[i], NULL, ask_lit, (void *)(uintptr_t)f)) SAY("no thread\n");
        for (int i = 0; i < n; i++) { void *is; pthread_join(all[i], &is); if (!is) SAY("one of them found none\n"); }
        printf("alike\n");
        mem_close(&m);
    }
    return 0;
}
