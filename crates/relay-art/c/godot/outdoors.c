// See outdoors.h.
#include "godot/outdoors.h"
#include "stuff/scan.h"

static double real(const Tree *v, double or) { double x; return jot_f64(v, &x) ? x : or; }
static double r4(double x) { double y = round(x * 1e4) / 1e4; return y == 0. ? 0. : y; }
static const char *num(Mem *m, double x) { return jot_r64(m, r4(x)); }
static const char *fine(Mem *m, double x) { double y = round(x * 1e6) / 1e6; return jot_r64(m, y == 0. ? 0. : y); }
static D3 three(const Tree *v, double or) { return d3(real(jot_at(v, 0), or), real(jot_at(v, 1), or), real(jot_at(v, 2), or)); }
static const char *v3_of(Mem *m, D3 v) { return jot_fmt(m, "Vector3(%s, %s, %s)", fine(m, v.c[0]), fine(m, v.c[1]), fine(m, v.c[2])); }
static D3 dunit(D3 v) { return dmul(v, 1. / most(dlen(v), 1e-12)); }
static double bright(D3 c) { return 0.2126 * c.c[0] + 0.7152 * c.c[1] + 0.0722 * c.c[2]; }

/// A material of a shader of ours, line by line: the files it is made of, and what it is given.
typedef struct { Mem *m; const char *top, *lines; size_t n; } LaidMat;
static LaidMat laid(Mem *m, const char *shader, const Tree *of) {
    Text name = {"", 0};
    jot_word(jot_get(of, "name"), &name);
    return (LaidMat){m, jot_fmt(m, "[gd_resource type=\"ShaderMaterial\" format=3]\n\n[ext_resource type=\"Shader\" path=\"%s\" id=\"1\"]\n", shader),
        jot_fmt(m, "resource_name = %s\nshader = ExtResource(\"1\")\n", jot_quoted(m, name)), 1};
}
#define GIVE(l, k, ...) ((l)->lines = jot_fmt((l)->m, "%sshader_parameter/%s = %s\n", (l)->lines, k, jot_fmt((l)->m, __VA_ARGS__)))
/// The picture of a tile that a word names: `tile`_BC.png.
static void wears(LaidMat *l, const char *k, const Tree *tile, const char *end) {
    Text t;
    if (!jot_word(tile, &t)) return;
    l->n++;
    l->top = jot_fmt(l->m, "%s[ext_resource type=\"Texture2D\" path=\"%.*s_%s.png\" id=\"%zu\"]\n", l->top, TREE_T(t), end, l->n);
    GIVE(l, k, "ExtResource(\"%zu\")", l->n);
}
static const char *said_all(const LaidMat *l) { return jot_fmt(l->m, "%s\n[resource]\n%s", l->top, l->lines); }

const char *outdoors_cover(Mem *m, const Tree *of) {
    static const char *const COATS[4] = {"base", "over1", "over2", "over3"}, *const REALS[][2] = {{"bands", "0"}, {"band", "6"}, {"streaks", "0"}, {"uneven", "0"}, {"wear", "0"}, {"dirt", "0"}, {"rain", "0"}};
    LaidMat l = laid(m, "relay_art_cover.gdshader", of);
    const Tree *coats = jot_get(of, "coats");
    for (size_t i = 0; coats->kind == JSON_LIST && i < coats->n && i < 4; i++) {
        const Tree *c = jot_at(coats, i), *up = jot_get(c, "up"), *high = jot_get(c, "height");
        const char *k = COATS[i];
#define OWN(what) jot_fmt(m, "%s_%s", k, what)
        wears(&l, OWN("color"), jot_get(c, "tile"), "BC");
        wears(&l, OWN("normal"), jot_get(c, "tile"), "N");
        wears(&l, OWN("orm"), jot_get(c, "tile"), "ORM");
        GIVE(&l, OWN("is"), "Vector4(%s, %s, %s, %d)", num(m, real(jot_get(c, "metres"), 1.)), num(m, real(jot_get(c, "dry"), 0.)), num(m, real(jot_get(c, "far"), 0.)), !i && jot_yes(jot_get(of, "along")));
        GIVE(&l, OWN("mean"), "%s", v3_of(m, three(jot_get(c, "mean"), 0.3)));
        if (!i) continue;
        GIVE(&l, OWN("lies"), "Vector4(%s, %s, %s, %s)", num(m, real(jot_at(up, 0), 0.)), num(m, real(jot_at(up, 1), 1.)), num(m, real(jot_get(c, "share"), 1.)), num(m, real(jot_get(c, "patch"), 6.)));
        GIVE(&l, OWN("goes"), "Vector4(%s, %s, %s, %s)", num(m, real(jot_get(c, "ragged"), 0.5)), num(m, real(jot_get(c, "low"), 0.)), num(m, real(jot_get(c, "bed"), 0.)), num(m, real(jot_get(c, "path"), 0.)));
        if (high->kind == JSON_LIST) GIVE(&l, OWN("high"), "Vector2(%s, %s)", num(m, real(jot_at(high, 0), 0.)), num(m, real(jot_at(high, 1), 0.)));
#undef OWN
    }
    for (size_t i = 0; i < sizeof REALS / sizeof *REALS; i++) GIVE(&l, REALS[i][0], "%s", num(m, real(jot_get(of, REALS[i][0]), REALS[i][1][0] - '0')));
    GIVE(&l, "stain", "%s", v3_of(m, three(jot_get(of, "stain"), 0.06)));
    GIVE(&l, "seed", "%d", (int)most(0., least(real(jot_get(of, "seed"), 1.), 1e9)));
    double wet;
    if (jot_f64(jot_get(of, "wet"), &wet)) { GIVE(&l, "wet_on", "true"); GIVE(&l, "wet", "%s", num(m, wet)); }
    return said_all(&l);
}

const char *outdoors_water(Mem *m, const Tree *of) {
    const bool falls = jot_yes(jot_get(of, "falls"));
    LaidMat l = laid(m, falls ? "relay_art_falls.gdshader" : "relay_art_water.gdshader", of);
    const Tree *metres = jot_get(of, "metres");
    wears(&l, "white", jot_get(of, "white"), "BC");
    wears(&l, falls ? "white_normal" : "ripples", jot_get(of, falls ? "white" : "ripples"), "N");
    GIVE(&l, "white_metres", "%s", num(m, most(real(jot_at(metres, 1), 2.5), 0.01)));
    GIVE(&l, "ripple", "%s", num(m, real(jot_get(of, "ripple"), 1.)));
    GIVE(&l, "foam", "%s", num(m, real(jot_get(of, "foam"), 1.)));
    GIVE(&l, "speed", "%s", num(m, real(jot_get(of, "speed"), 1.6)));
    if (falls) return said_all(&l);
    GIVE(&l, "ripple_metres", "%s", num(m, most(real(jot_at(metres, 0), 4.), 0.01)));
    // What white light is after `clear` metres, and how much light the water sends back itself (render/water.c): what one metre takes, and turns aside.
    const double clear = most(real(jot_get(of, "clear"), 1.), 0.01), cloudy = real(jot_get(of, "murk"), 0.) * 1.1 / clear;
    const D3 c = three(jot_get(of, "color"), 0.7);
    D3 takes, gives;
    for (int k = 0; k < 3; k++) {
        const double is = most(0.005, least(c.c[k], 1.)), own = pow(is, 0.7) * 0.85;
        takes.c[k] = -log(is) / clear + (1. - own) * cloudy;
        gives.c[k] = own * cloudy;
    }
    GIVE(&l, "absorb", "%s", v3_of(m, takes));
    GIVE(&l, "scatter", "%s", v3_of(m, gives));
    return said_all(&l);
}

// ---- the place

/// A colour of light as a resource has it, as seen and at its brightest 1, and how bright that is.
static const char *colored(Mem *m, D3 c, double *much) {
    const double top = most(most(c.c[0], c.c[1]), most(c.c[2], 1e-9));
    const char *t[3];
    for (int k = 0; k < 3; k++) t[k] = num(m, (double)scan_srgb((float)most(0., c.c[k] / top)));
    *much = top;
    return jot_fmt(m, "Color(%s, %s, %s, 1)", t[0], t[1], t[2]);
}
/// Unreal's place and way, centimetres with Y to the back, as Godot's.
static D3 there(D3 u) { return d3(u.c[0] / 100., u.c[2] / 100., u.c[1] / 100.); }
/// Where something stands that looks along -Z, as cameras and lamps of Godot's do: `way` is where it looks.
static const char *looking(Mem *m, D3 at, D3 way) {
    const D3 z = dunit(dmul(way, -1.)), up = fabs(z.c[1]) > 0.999 ? d3(1., 0., 0.) : d3(0., 1., 0.), x = dunit(dcross(up, z)), y = dcross(z, x);
    const char *t = "Transform3D(";
    for (int k = 0; k < 3; k++) t = jot_fmt(m, "%s%s, %s, %s, ", t, fine(m, x.c[k]), fine(m, y.c[k]), fine(m, z.c[k]));
    return jot_fmt(m, "%s%s, %s, %s)", t, fine(m, at.c[0]), fine(m, at.c[1]), fine(m, at.c[2]));
}
static void added(Mem *m, Bytes *to, const char *t) { bytes_put(m, to, t, strlen(t)); }
#define ADD(to, ...) added(m, to, jot_fmt(m, __VA_ARGS__))

/// Bytes as Godot reads them in a text: base64.
static void bytes_in(Mem *m, Bytes *to, const Bytes *b) {
    static const char OF[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (size_t i = 0; i < b->n; i += 3) {
        const size_t left = b->n - i;
        const uint32_t x = (uint32_t)b->p[i] << 16 | (left > 1 ? (uint32_t)b->p[i + 1] << 8 : 0u) | (left > 2 ? (uint32_t)b->p[i + 2] : 0u);
        const uint8_t four[4] = {(uint8_t)OF[x >> 18], (uint8_t)OF[x >> 12 & 63], left > 1 ? (uint8_t)OF[x >> 6 & 63] : '=', left > 2 ? (uint8_t)OF[x & 63] : '='};
        bytes_put(m, to, four, 4);
    }
}
/// Copies as ten floats each, Godot's way round: where, how it is turned, how large, and how much lighter and warmer it is than the next.
static Bytes copies_of(Mem *m, const Bytes *is) {
    Bytes out = {0};
    for (size_t i = 0; i + 40 <= is->n; i += 40) {
        float u[10], g[10];
        memcpy(u, is->p + i, sizeof u);
        g[0] = u[0] / 100.f; g[1] = u[2] / 100.f; g[2] = u[1] / 100.f;
        // The two spaces are each other's mirror: a turn goes the other way round, about the same line.
        g[3] = -u[3]; g[4] = -u[5]; g[5] = -u[4]; g[6] = u[6];
        g[7] = u[7]; g[8] = u[8]; g[9] = u[9];
        bytes_put(m, &out, g, sizeof g);
    }
    return out;
}

typedef struct { Mem *m; Words files; Bytes top, subs, nodes; } LaidScene;
/// The number under which a scene has a file.
static size_t file_no(LaidScene *s, const char *kind, const char *file) {
    Mem *m = s->m;
    for (size_t i = 0; i < s->files.n; i++) if (!strcmp(s->files.p[i], file)) return i + 1;
    PUSH(m, s->files, file);
    ADD(&s->top, "[ext_resource type=\"%s\" path=\"%s\" id=\"%zu\"]\n", kind, file, s->files.n);
    return s->files.n;
}
static bool among(const Words *l, Text w) { for (size_t i = 0; i < l->n; i++) if (recipe_is(w, l->p[i])) return true; return false; }

/// Its sun, its sky and its air. What is 1 bright in the telling is 1 in Godot too; the eye opens for it, as the tool's own does.
static void weather(GodotKit *k, LaidScene *s, const Tree *sky, const Tree *sprays, const LevelFiles *files) {
    Mem *m = s->m;
    Text file;
    double much = 0., fogged = 0.;
    if (!jot_word(jot_get(sky, "file"), &file)) return;
    const char *picture = jot_word_of(m, file);
    for (size_t i = 0; i < files->n; i++) if (!strcmp(files->p[i].name, picture)) {
        // As it is: packed for the card a sky has steps in it.
        static const char HOW[] = "[remap]\n\nimporter=\"texture\"\n\n[params]\n\ncompress/mode=3\nmipmaps/generate=false\ndetect_3d/compress_to=0\n";
        godot_beside(k, picture, files->p[i].b.p, files->p[i].b.n);
        godot_beside(k, jot_fmt(m, "%s.import", picture), HOW, sizeof HOW - 1);
    }
    const Tree *sun = jot_get(sky, "sun"), *fog = jot_get(sky, "fog");
    const D3 lux = three(jot_get(sun, "lux"), 0.), shade = three(jot_get(sky, "shade"), 0.1);
    // A white wall in full light and shade is the brightest there is; what is over it is eased in. The tool's own picture is evened out as an
    // eye does it, shade lighter than it is beside what is lit. Godot has nothing that does: the sky gives more there instead, held against it.
    const double open = 1.38 / most(bright(lux) / 3.14159265358979 * 0.8 + bright(shade), 1e-4);
    ADD(&s->subs, "\n[sub_resource type=\"PanoramaSkyMaterial\" id=\"round\"]\npanorama = ExtResource(\"%zu\")\n\n[sub_resource type=\"Sky\" id=\"sky\"]\nsky_material = SubResource(\"round\")\n", file_no(s, "Texture2D", picture));
    // Its middle column is the recipe's +Y, which is Godot's -Z; Godot has that at the picture's edge.
    ADD(&s->subs, "\n[sub_resource type=\"Environment\" id=\"air\"]\nbackground_mode = 2\nsky = SubResource(\"sky\")\nsky_rotation = Vector3(0, 3.141593, 0)\nambient_light_energy = 1.7\ntonemap_mode = 2\ntonemap_exposure = %s\ntonemap_white = 6.0\n", num(m, open));
    if (fog->kind == JSON_OBJECT) {
        const char *c = colored(m, three(jot_get(fog, "light"), 0.), &fogged);
        // Unreal's halves by a thousandth of a centimetre. The sky's picture has its own air in it.
        ADD(&s->subs, "fog_enabled = true\nfog_light_color = %s\nfog_light_energy = %s\nfog_sun_scatter = %s\nfog_density = %s\nfog_sky_affect = 0.0\n", c, num(m, fogged),
            num(m, least(bright(three(jot_get(fog, "sunward"), 0.)) / most(bright(lux), 1e-6), 1.)), fine(m, real(jot_get(fog, "density"), 0.) * 0.0693147));
    }
    // Only what stands in it is mist: the air between has none of its own.
    if (sprays->n) ADD(&s->subs, "volumetric_fog_enabled = true\nvolumetric_fog_density = 0.0\nvolumetric_fog_length = 200.0\n");
    for (size_t i = 0; i < sprays->n; i++) {
        const Tree *one = jot_at(sprays, i);
        const D3 at = there(three(jot_get(one, "location"), 0.));
        const double r = most(real(jot_get(one, "radius"), 100.) / 100., 0.1);
        // Thickest in its middle and nothing at its edge; a way through the middle is stopped as much there as in the recipe's picture (render/far.c).
        ADD(&s->subs, "\n[sub_resource type=\"FogMaterial\" id=\"mist_%zu\"]\ndensity = %s\nalbedo = Color(0.95, 0.97, 1, 1)\nedge_fade = 1.0\n", i + 1, fine(m, 1.2 * real(jot_get(one, "much"), 0.) / r));
        ADD(&s->nodes, "%s\n[node name=\"Mist_%zu\" type=\"FogVolume\" parent=\"Mist\"]\ntransform = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, %s, %s, %s)\nsize = Vector3(%s, %s, %s)\nshape = 0\nmaterial = SubResource(\"mist_%zu\")\n",
            i ? "" : "\n[node name=\"Mist\" type=\"Node3D\" parent=\".\"]\n", i + 1, fine(m, at.c[0]), fine(m, at.c[1]), fine(m, at.c[2]), num(m, 2. * r), num(m, 1.8 * r), num(m, 2. * r), i + 1);
    }
    ADD(&s->nodes, "\n[node name=\"Sky\" type=\"WorldEnvironment\" parent=\".\"]\nenvironment = SubResource(\"air\")\n");
    const char *c = colored(m, lux, &much);
    if (bright(lux) <= 0.) return;
    ADD(&s->nodes, "\n[node name=\"Sun\" type=\"DirectionalLight3D\" parent=\".\"]\ntransform = %s\nlight_color = %s\nlight_energy = %s\nlight_angular_distance = %s\nshadow_enabled = true\ndirectional_shadow_blend_splits = true\ndirectional_shadow_max_distance = 200.0\n",
        looking(m, d3(0., 0., 0.), there(three(jot_get(sun, "way"), -1.))), c, num(m, much / 3.14159265358979), num(m, real(jot_get(sun, "angle"), 0.6)));
}
static void lamps(LaidScene *s, const Tree *all) {
    Mem *m = s->m;
    for (size_t i = 0; all->kind == JSON_LIST && i < all->n; i++) {
        const Tree *l = jot_at(all, i), *way = jot_get(l, "way");
        const bool faces = way->kind == JSON_LIST;
        const D3 at = there(three(jot_get(l, "location"), 0.));
        double top;
        const char *c = colored(m, three(jot_get(l, "color"), 1.), &top);
        if (!i) ADD(&s->nodes, "\n[node name=\"Lamps\" type=\"Node3D\" parent=\".\"]\n");
        // Godot's lamp of energy 1 lights a white wall a metre off as bright as itself.
        ADD(&s->nodes, "\n[node name=\"Lamp_%zu\" type=\"%s\" parent=\"Lamps\"]\ntransform = %s\nlight_color = %s\nlight_energy = %s\nshadow_enabled = %s\n%s_range = %s\n%s_attenuation = 2.0\n%s", i + 1, faces ? "SpotLight3D" : "OmniLight3D",
            looking(m, at, faces ? there(three(way, 0.)) : d3(0., 0., -1.)), c, num(m, real(jot_get(l, "candela"), 0.) * top / 3.14159265358979), jot_yes(jot_get(l, "shadow")) ? "true" : "false",
            faces ? "spot" : "omni", num(m, real(jot_get(l, "reach"), 100.) / 100.), faces ? "spot" : "omni", faces ? "spot_angle = 75.0\n" : "");
    }
}

void outdoors_scene(GodotKit *k, Mem *m, const char *name, const RPlaceds *placed, const Words *made, const Tree *scene, const LevelFiles *files) {
    LaidScene s = {.m = m};
    size_t stands = 0;
    Bytes out = {0};
    Text word;
    for (size_t i = 0; i < placed->n; i++) {
        const RPlaced *p = &placed->p[i];
        if (!among(made, p->mesh)) continue;
        if (!stands++) ADD(&s.nodes, "\n[node name=\"Things\" type=\"Node3D\" parent=\".\"]\n");
        ADD(&s.nodes, "\n[node name=\"%.*s_%zu\" parent=\"Things\" instance=ExtResource(\"%zu\")]\ntransform = %s\n", TREE_T(p->mesh), i + 1, file_no(&s, "PackedScene", jot_fmt(m, "%.*s.glb", TREE_T(p->mesh))), godot_stands(m, p->at, p->rot, 1.));
    }
    const Tree *copies = scene ? jot_get(scene, "copies") : jot_null(m);
    size_t strewn = 0;
    for (size_t i = 0; copies->kind == JSON_LIST && i < copies->n; i++) {
        const Tree *c = jot_at(copies, i);
        const Bytes *is = NULL;
        Text file;
        if (!jot_word(jot_get(c, "asset"), &word) || !jot_word(jot_get(c, "file"), &file) || !among(made, word)) continue;
        for (size_t f = 0; f < files->n; f++) if (recipe_is(file, files->p[f].name)) is = &files->p[f].b;
        if (!is) continue;
        if (!strewn++) ADD(&s.nodes, "\n[node name=\"Copies\" type=\"Node3D\" parent=\".\"]\n");
        const Bytes ours = copies_of(m, is);
        ADD(&s.nodes, "\n[node name=\"%.*s_%zu\" type=\"Node3D\" parent=\"Copies\"]\nscript = ExtResource(\"%zu\")\nof = ExtResource(\"%zu\")\ncopies = PackedByteArray(\"", TREE_T(word), i + 1, file_no(&s, "Script", GODOT_COPIES), file_no(&s, "PackedScene", jot_fmt(m, "%.*s.glb", TREE_T(word))));
        bytes_in(m, &s.nodes, &ours);
        ADD(&s.nodes, "\")\n");
    }
    if (!stands && !strewn) return;
    if (scene) {
        const Tree *eye = jot_get(scene, "eye");
        weather(k, &s, jot_get(scene, "sky"), jot_get(scene, "mist"), files);
        lamps(&s, jot_get(scene, "lights"));
        if (eye->kind == JSON_OBJECT) {
            const D3 at = there(three(jot_get(eye, "location"), 0.)), to = there(three(jot_get(eye, "look"), 0.));
            ADD(&s.nodes, "\n[node name=\"Eye\" type=\"Camera3D\" parent=\".\"]\ntransform = %s\nkeep_aspect = 0\nfov = %s\nfar = 20000.0\n", looking(m, at, dsub(to, at)), num(m, real(jot_get(eye, "fov"), 60.)));
        }
    }
    ADD(&out, "[gd_scene format=4]\n\n");
    bytes_put(m, &out, s.top.p, s.top.n);
    bytes_put(m, &out, s.subs.p, s.subs.n);
    ADD(&out, "\n[node name=\"%s\" type=\"Node3D\"]\n", name);
    bytes_put(m, &out, s.nodes.p, s.nodes.n);
    godot_beside(k, jot_fmt(m, "%s.tscn", name), out.p, out.n);
}
