#include "godot/godot.h"
#include "decal/lie.h"
#include "stuff/scan.h"
#include "live/live.h"
#include <sys/stat.h>

#define IMPORT "relay_art_import.gd"
#define CLOTH "relay_art_cloth.gdshader"
#define LIVE "relay_art_live.gdshader"
#define LIVE_THROUGH "relay_art_live_through.gdshader"
#define FAR "relay_art_far.gdshader"
#define TURN "relay_art_turn.gdshader"
#define NEAR_FAR "relay_art_far.gd"
#define IMPORT_FAR "relay_art_import_far.gd"
#define SHOAL "relay_art_shoal.gdshader"
#define TOON "relay_art_toon.gdshader"
#define LEAF "relay_art_leaf.gdshader"
#define SHADES "relay_art_shades.gdshader"
#define GLASS "relay_art_glass.gdshader"
#define SHEER "relay_art_sheer.gdshader"
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wc23-extensions"
#else
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
static const uint8_t SCRIPT[] = {
#embed "../../src/godot/relay_art_import.gd"
}, EVENTS[] = {
#embed "../../src/godot/relay_art_events.gd"
}, SHADER[] = {
#embed "../../src/godot/relay_art_cloth.gdshader"
}, LIVING[] = {
#embed "../../src/godot/relay_art_live.gdshader"
}, SHADER_FAR[] = {
#embed "../../src/godot/relay_art_far.gdshader"
}, SHADER_TURN[] = {
#embed "../../src/godot/relay_art_turn.gdshader"
}, BOTH[] = {
#embed "../../src/godot/relay_art_far.gd"
}, SCRIPT_FAR[] = {
#embed "../../src/godot/relay_art_import_far.gd"
}, FISHES[] = {
#embed "../../src/godot/relay_art_shoal.gdshader"
}, DRAWN[] = {
#embed "../../src/godot/relay_art_toon.gdshader"
}, LEAVES[] = {
#embed "../../src/godot/relay_art_leaf.gdshader"
}, GROUND[] = {
#embed "../../src/godot/relay_art_cover.gdshader"
}, FLOWS[] = {
#embed "../../src/godot/relay_art_water.gdshader"
}, FALLING[] = {
#embed "../../src/godot/relay_art_falls.gdshader"
}, SHADED[] = {
#embed "../../src/godot/relay_art_shades.gdshader"
}, PANES[] = {
#embed "../../src/godot/relay_art_glass.gdshader"
}, GAUZE[] = {
#embed "../../src/godot/relay_art_sheer.gdshader"
}, MANY_OF[] = {
#embed "../../src/godot/relay_art_copies.gd"
};
/// What each of them is, for every export the same: the first two with every model, the rest where a material or a scene names them.
static const struct { const char *name; const uint8_t *p; size_t n; } OURS[13] = {{IMPORT, SCRIPT, sizeof SCRIPT}, {"relay_art_events.gd", EVENTS, sizeof EVENTS}, {CLOTH, SHADER, sizeof SHADER}, {SHOAL, FISHES, sizeof FISHES}, {TOON, DRAWN, sizeof DRAWN},
    {LEAF, LEAVES, sizeof LEAVES}, {"relay_art_cover.gdshader", GROUND, sizeof GROUND}, {"relay_art_water.gdshader", FLOWS, sizeof FLOWS}, {"relay_art_falls.gdshader", FALLING, sizeof FALLING}, {SHADES, SHADED, sizeof SHADED}, {GLASS, PANES, sizeof PANES}, {SHEER, GAUZE, sizeof GAUZE}, {GODOT_COPIES, MANY_OF, sizeof MANY_OF}};
/// The same, for what stands far away alone (c/far).
static const struct { const char *name; const uint8_t *p; size_t n; } THEIRS[4] = {{FAR, SHADER_FAR, sizeof SHADER_FAR}, {TURN, SHADER_TURN, sizeof SHADER_TURN}, {NEAR_FAR, BOTH, sizeof BOTH}, {IMPORT_FAR, SCRIPT_FAR, sizeof SCRIPT_FAR}};
/// How much of the light a sheer cloth stops goes on through it: src/tex/stuff.rs.
#define THROUGH 0.45

static const char *hex16(Mem *m, const uint8_t *b) { char t[17]; for (int i = 0; i < 8; i++) snprintf(t + 2 * i, 3, "%02x", b[i]); return jot_word_of(m, jot_t(t)); }
static const char *mark(Mem *m, const uint8_t *p, size_t n) { ShelfKey k = shelf_key(p, n); return hex16(m, k.b); }
static const char *six(Mem *m, double x) { double y = round(x * 1e6) / 1e6; return jot_r64(m, y == 0. ? 0. : y); }
static double r(double x) { double y = round(x * 1e4) / 1e4; return y == 0. ? 0. : y; }
static const char *num(Mem *m, double x) { return jot_r64(m, r(x)); }

// ---- materials

/// The pictures a material wears, by the names of their files, and how many metres one goes over (0: not said). `over`: of a sheet of marks, below 0, the later drawn over the earlier.
/// `came`: they came in the .glb, whose colour goes over them; `bare`: the shade in the third of them says nothing.
typedef struct { struct { PicIs is; const char *name; } file[4]; size_t n; double metres; int over; bool came, bare; } Worn;
static Worn worn_of(Mem *m, const char *stem, const Maps *of, double metres) {
    Worn w = {.metres = metres};
    for (size_t i = 0; i < of->files.n; i++) {
        PicIs is = of->files.p[i].is;
        const char *end = is == PIC_COLOR ? "BC" : is == PIC_NORMAL ? "N" : is == PIC_ORM ? "ORM" : is == PIC_GLOW ? "E" : NULL;
        if (!end || w.n == 4) continue;
        w.file[w.n].is = is;
        w.file[w.n++].name = jot_fmt(m, "%s_%s.%s", stem, end, of->out == OUT_DDS ? "dds" : "png");
    }
    return w;
}
static const char *picture(const Worn *w, PicIs is) { for (size_t i = 0; w && i < w->n; i++) if (w->file[i].is == is) return w->file[i].name; return NULL; }

/// A resource as Godot writes one: what kind, the files it is made of, and its properties.
typedef struct { Mem *m; const char *kind, *kinds[4], *paths[4], *lines; size_t n; } Res;
#define SET(o, k, ...) ((o)->lines = jot_fmt((o)->m, "%s%s%s = %s", (o)->lines, (o)->lines[0] ? "\n" : "", k, jot_fmt((o)->m, __VA_ARGS__)))
static void file(Res *o, const char *k, const char *kind, const char *path) {
    size_t i = 0;
    while (i < o->n && strcmp(o->paths[i], path)) i++;
    if (i == o->n && o->n < 4) { o->kinds[i] = kind; o->paths[o->n++] = path; }
    SET(o, k, "ExtResource(\"%zu\")", i + 1);
}
static const char *written(const Res *o) {
    const char *t = jot_fmt(o->m, "[gd_resource type=\"%s\" format=3]\n\n", o->kind);
    for (size_t i = 0; i < o->n; i++) t = jot_fmt(o->m, "%s[ext_resource type=\"%s\" path=\"%s\" id=\"%zu\"]\n", t, o->kinds[i], o->paths[i], i + 1);
    return jot_fmt(o->m, "%s%s[resource]\n%s\n", t, o->n ? "\n" : "", o->lines);
}

static double held(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
/// Our colours are light; Godot's in a resource are as seen.
static const char *color(Mem *m, D3 c, double a) {
    const char *t[3];
    for (int k = 0; k < 3; k++) t[k] = num(m, (double)scan_srgb((float)held(c.c[k], 0., 1.)));
    return jot_fmt(m, "Color(%s, %s, %s, %s)", t[0], t[1], t[2], num(m, a));
}
static bool three(const Tree *v, D3 *out) { return v->kind == JSON_LIST && jot_f64(jot_at(v, 0), &out->c[0]) && jot_f64(jot_at(v, 1), &out->c[1]) && jot_f64(jot_at(v, 2), &out->c[2]); }
static double real(const Tree *v, double or) { double x; return jot_f64(v, &x) ? x : or; }
static const Tree *ext(const Tree *m, const char *k) { return jot_get(jot_get(m, "extensions"), k); }
static bool said(const Tree *m) { return jot_get(jot_get(m, "extras"), "relay")->kind == JSON_OBJECT; }

/// A slot with only a name: what this crate's own pictures show for it.
static const Tree *guessed(Mem *m, const Tree *of, Text name) {
    StuffGuess g = make_guess(NULL, name);
    RStuff s = {.name = name, .color = {true, {{(double)g.color[0], (double)g.color[1], (double)g.color[2]}}}, .rough = {true, (double)g.rough}, .metal = {true, (double)g.metal}};
    s.glass = (double)g.glass;
    if (g.glass > 0.f) s.ior = (RRealOpt){true, (double)(make_guess_water(name) ? 1.33f : 1.5f)};
    s.soft = (double)make_guess_soft(name);
    const Tree *two = jot_get(of, "doubleSided");
    if (jot_yes(two) || jot_no(two)) s.two_sided = (RBoolOpt){true, jot_yes(two)};
    Json j;
    JsonWrong w;
    Text t = jot_text(m, of, false);
    if (!json_read(m, t.p, t.n, &j, &w)) return of;
    Doc *d = stuff_doc(m, &j);
    stuff_onto(m, &s, &make_stuffs, d);
    JsonOut o = json_out(m, false);
    stuff_doc_put(&o, d);
    const Tree *back = jot_read(m, (Text){(const char *)o.to.p, o.to.n}, &w);
    return back ? back : of;
}

/// A material that is a shader of ours, `kind`, with the pictures it wears; `more` says the rest.
typedef struct { Res o; const char *top; size_t n; } Shaded;
static Shaded wearing(Mem *m, const char *kind, Text name, const Worn *worn) {
    static const struct { PicIs is; const char *at; } PICS[] = {{PIC_COLOR, "albedo_texture"}, {PIC_ORM, "orm_texture"}, {PIC_NORMAL, "normal_texture"}, {PIC_GLOW, "emission_texture"}};
    // The shader and four pictures are five files, one more than any other has.
    Shaded x = {.o = {.m = m, .kind = "ShaderMaterial", .lines = ""}, .n = 1}; Res *o = &x.o;
    SET(o, "resource_name", "%s", jot_quoted(m, name));
    x.top = jot_fmt(m, "[gd_resource type=\"%s\" format=3]\n\n[ext_resource type=\"Shader\" path=\"%s\" id=\"1\"]\n", o->kind, kind);
    SET(o, "shader", "ExtResource(\"1\")");
    for (int i = 0; i < 4; i++) {
        const char *p = picture(worn, PICS[i].is);
        if (!p) continue;
        x.n++;
        x.top = jot_fmt(m, "%s[ext_resource type=\"Texture2D\" path=\"%s\" id=\"%zu\"]\n", x.top, p, x.n);
        SET(o, jot_fmt(m, "shader_parameter/%s", PICS[i].at), "ExtResource(\"%zu\")", x.n);
    }
    return x;
}
static Shaded shaded(Mem *m, const char *kind, const Tree *of, Text name, const Worn *worn, D3 base) {
    const Tree *pbr = jot_get(of, "pbrMetallicRoughness");
    Shaded x = wearing(m, kind, name, worn); Res *o = &x.o;
    SET(o, "shader_parameter/albedo", "%s", color(m, base, 1.));
    bool painted = picture(worn, PIC_ORM) != NULL;
    SET(o, "shader_parameter/roughness", "%s", num(m, painted ? 1. : real(jot_get(pbr, "roughnessFactor"), 1.)));
    SET(o, "shader_parameter/metallic", "%s", num(m, painted ? 1. : real(jot_get(pbr, "metallicFactor"), 0.)));
    return x;
}
/// A shoal: every fish of it is moved by the shader.
static const char *shoal(Mem *m, const Tree *of, const Tree *w, Text name, const Worn *worn, D3 base) {
    static const struct { const char *is, *at; } REALS[] = {{"beat", "beat"}, {"waves", "waves"}, {"wing", "wing"}, {"long", "body"}, {"around", "around"}, {"drift", "drift"}};
    Shaded x = shaded(m, SHOAL, of, name, worn, base); Res *o = &x.o; D3 out = d3(0., 0., 0.);
    for (int i = 0; i < 6; i++) SET(o, jot_fmt(m, "shader_parameter/%s", REALS[i].at), "%s", num(m, real(jot_get(w, REALS[i].is), 0.)));
    (void)three(jot_get(w, "out"), &out);
    SET(o, "shader_parameter/swing", "Vector3(%s, %s, %s)", num(m, out.c[0]), num(m, out.c[1]), num(m, out.c[2]));
    SET(o, "shader_parameter/upright", "%s", num(m, jot_yes(jot_get(w, "up")) ? 1. : 0.));
    return jot_fmt(m, "%s\n[resource]\n%s\n", x.top, o->lines);
}
/// Cloth with a nap, and nothing else that a small shader would have to do again.
static const char *napped(Mem *m, const Tree *of, Text name, const Worn *worn, D3 base, D3 sheen, bool glows, D3 glow, double power, const char *scale) {
    Shaded x = shaded(m, CLOTH, of, name, worn, base); Res o = x.o;
    SET(&o, "shader_parameter/sheen", "%s", color(m, sheen, 1.));
    SET(&o, "shader_parameter/sheen_roughness", "%s", num(m, real(jot_get(ext(of, "KHR_materials_sheen"), "sheenRoughnessFactor"), 0.4)));
    if (glows) {
        if (!picture(worn, PIC_GLOW)) SET(&o, "shader_parameter/emission", "%s", color(m, glow, 1.));
        SET(&o, "shader_parameter/emission_energy", "%s", num(m, power));
    }
    if (scale) SET(&o, "shader_parameter/uv1_scale", "Vector3(%s, %s, %s)", scale, scale, scale);
    return jot_fmt(m, "%s\n[resource]\n%s\n", x.top, o.lines);
}

/// What glows and changes, as no material of Godot's own does by itself.
static const char *alive(Mem *m, Text name, const Worn *worn, const Tree *of, const Tree *live, D3 base, double there, D3 glow, double power, const char *scale) {
    static const struct { PicIs is; const char *at; } PICS[] = {{PIC_COLOR, "albedo_texture"}, {PIC_ORM, "orm_texture"}, {PIC_NORMAL, "normal_texture"}, {PIC_GLOW, "emission_texture"}};
    const Tree *pbr = jot_get(of, "pbrMetallicRoughness"), *steps = jot_get(live, "steps");
    Text how = {0};
    jot_word(jot_get(live, "how"), &how);
    Res o = {.m = m, .kind = "ShaderMaterial", .lines = ""};
    SET(&o, "resource_name", "%s", jot_quoted(m, name));
    const char *top = jot_fmt(m, "[gd_resource type=\"%s\" format=3]\n\n[ext_resource type=\"Shader\" path=\"%s\" id=\"1\"]\n", o.kind, there < 1. ? LIVE_THROUGH : LIVE);
    size_t n = 1;
    SET(&o, "shader", "ExtResource(\"1\")");
    SET(&o, "shader_parameter/albedo", "%s", color(m, base, there));
    for (int i = 0; i < 4; i++) {
        const char *p = picture(worn, PICS[i].is);
        if (!p) continue;
        n++;
        top = jot_fmt(m, "%s[ext_resource type=\"Texture2D\" path=\"%s\" id=\"%zu\"]\n", top, p, n);
        SET(&o, jot_fmt(m, "shader_parameter/%s", PICS[i].at), "ExtResource(\"%zu\")", n);
    }
    const bool painted = picture(worn, PIC_ORM) != NULL;
    SET(&o, "shader_parameter/roughness", "%s", num(m, painted ? 1. : real(jot_get(pbr, "roughnessFactor"), 1.)));
    SET(&o, "shader_parameter/metallic", "%s", num(m, painted ? 1. : real(jot_get(pbr, "metallicFactor"), 0.)));
    if (!picture(worn, PIC_GLOW)) SET(&o, "shader_parameter/emission", "%s", color(m, glow, 1.));
    SET(&o, "shader_parameter/emission_energy", "%s", num(m, power));
    SET(&o, "shader_parameter/live", "%d", (int)live_how(how.p, how.n));
    SET(&o, "shader_parameter/every", "%s", num(m, real(jot_get(live, "every"), 1.)));
    SET(&o, "shader_parameter/late", "%s", num(m, real(jot_get(live, "late"), 0.)));
    if (steps->kind == JSON_LIST) {
        const char *all = "";
        for (size_t i = 0; i < steps->n; i++) all = jot_fmt(m, "%s%s%s, %s", all, i ? ", " : "", num(m, real(jot_at(jot_at(steps, i), 0), 0.)), num(m, real(jot_at(jot_at(steps, i), 1), 1.)));
        SET(&o, "shader_parameter/steps", "PackedVector2Array(%s)", all);
        SET(&o, "shader_parameter/step_count", "%zu", steps->n);
    }
    if (scale) SET(&o, "shader_parameter/uv1_scale", "Vector3(%s, %s, %s)", scale, scale, scale);
    return jot_fmt(m, "%s\n[resource]\n%s\n", top, o.lines);
}

/// A picture that stands for a thing far away: `far` is what far/said.h tells of it. NULL: it is a mesh as others are.
static const char *stood(Mem *m, const Tree *far, Text name, const Worn *worn) {
    static const struct { PicIs is; const char *at; } PICS[] = {{PIC_COLOR, "albedo_texture"}, {PIC_NORMAL, "normal_texture"}, {PIC_ORM, "orm_texture"}, {PIC_GLOW, "emission_texture"}};
    const bool turns = jot_is(jot_get(far, "is"), "turning");
    if (!worn || (!turns && !jot_is(jot_get(far, "is"), "impostor"))) return NULL;
    Res o = {.m = m, .kind = "ShaderMaterial", .lines = ""};
    const char *top = jot_fmt(m, "[gd_resource type=\"ShaderMaterial\" format=3]\n\n[ext_resource type=\"Shader\" path=\"%s\" id=\"1\"]\n", turns ? TURN : FAR);
    size_t n = 1;
    D3 mid = d3(0., 0., 0.);
    SET(&o, "resource_name", "%s", jot_quoted(m, name));
    SET(&o, "shader", "ExtResource(\"1\")");
    for (int i = 0; i < 4; i++) {
        const char *p = picture(worn, PICS[i].is);
        if (!p) continue;
        n++;
        top = jot_fmt(m, "%s[ext_resource type=\"Texture2D\" path=\"%s\" id=\"%zu\"]\n", top, p, n);
        SET(&o, jot_fmt(m, "shader_parameter/%s", PICS[i].at), "ExtResource(\"%zu\")", n);
    }
    (void)three(jot_get(far, "mid"), &mid);
    const Tree *cell = jot_get(far, "cell");
#define TOLD(k, key) SET(&o, "shader_parameter/" k, "%s", six(m, real(jot_get(far, key), 0.)))
#define MANY(k, key) SET(&o, "shader_parameter/" k, "%d", (int)held(real(jot_get(far, key), 1.), 1., 4096.))
    SET(&o, "shader_parameter/mid", "Vector3(%s, %s, %s)", six(m, mid.c[0]), six(m, mid.c[1]), six(m, mid.c[2]));
    TOLD("reach", "reach");
    TOLD("through", "through");
    TOLD("emission_energy", "glow");
    if (turns) {
        MANY("sides", "views");
        MANY("frames", "frames");
        MANY("wide", "wide");
        SET(&o, "shader_parameter/cell", "Vector2(%s, %s)", six(m, real(jot_at(cell, 0), 1.)), six(m, real(jot_at(cell, 1), 1.)));
        TOLD("seconds", "seconds");
        TOLD("high", "high");
        SET(&o, "shader_parameter/tilt", "%s", six(m, real(jot_get(far, "tilt"), 0.) * 3.14159265358979 / 180.));
    } else {
        MANY("views", "views");
        SET(&o, "shader_parameter/cell", "%s", six(m, real(jot_at(cell, 0), 1.)));
        SET(&o, "shader_parameter/all_round", "%s", jot_yes(jot_get(far, "all")) ? "true" : "false");
    }
#undef TOLD
#undef MANY
    return jot_fmt(m, "%s\n[resource]\n%s\n", top, o.lines);
}

/// Light in steps, for a drawn look.
static const char *stepped(Mem *m, const Tree *of, Text name, const Worn *worn, double steps, D3 base, bool glows, D3 glow, double power, const char *scale) {
    static const struct { PicIs is; const char *at; } PICS[] = {{PIC_COLOR, "albedo_texture"}, {PIC_NORMAL, "normal_texture"}, {PIC_GLOW, "emission_texture"}};
    Res o = {.m = m, .kind = "ShaderMaterial", .lines = ""};
    (void)of;
    SET(&o, "resource_name", "%s", jot_quoted(m, name));
    file(&o, "shader", "Shader", TOON);
    SET(&o, "shader_parameter/steps", "%s", num(m, steps));
    SET(&o, "shader_parameter/albedo", "%s", color(m, base, 1.));
    for (int i = 0; i < 3; i++) { const char *p = picture(worn, PICS[i].is); if (p) file(&o, jot_fmt(m, "shader_parameter/%s", PICS[i].at), "Texture2D", p); }
    if (glows) { SET(&o, "shader_parameter/emission", "%s", color(m, glow, 1.)); SET(&o, "shader_parameter/emission_energy", "%s", num(m, power)); }
    if (scale) SET(&o, "shader_parameter/uv1_scale", "Vector3(%s, %s, %s)", scale, scale, scale);
    return written(&o);
}

/// The other of its two colours, as so much of the first.
static void two_colors(Mem *m, Res *o, const Tree *of) {
    const Tree *own = jot_get(jot_get(of, "extras"), "relay");
    D3 other, base;
    if (!three(jot_get(own, "other"), &other)) return;
    // With a picture of its leaves it is told as that, else as a colour.
    if (!jot_yes(jot_get(own, "leaf")) && three(jot_get(jot_get(of, "pbrMetallicRoughness"), "baseColorFactor"), &base)) for (int k = 0; k < 3; k++) other.c[k] /= most(base.c[k], 1e-3);
    SET(o, "shader_parameter/other", "Vector3(%s, %s, %s)", num(m, other.c[0]), num(m, other.c[1]), num(m, other.c[2]));
}
/// Stones, slates, boards: each of a shade of its own.
static const char *shades(Mem *m, const Tree *of, Text name, const Worn *worn, D3 base, const char *scale) {
    Shaded x = shaded(m, SHADES, of, name, worn, base);
    two_colors(m, &x.o, of);
    if (scale) SET(&x.o, "shader_parameter/uv1_scale", "Vector3(%s, %s, %s)", scale, scale, scale);
    return jot_fmt(m, "%s\n[resource]\n%s\n", x.top, x.o.lines);
}
/// Glass, in the colour that white light has once it is through, and what is woven so thin that one sees through it: `there` is how much of it is.
static const char *seen_through(Mem *m, const Tree *of, Text name, const Worn *worn, D3 base, double there, bool glass, bool glows, D3 glow, double power, const char *scale) {
    Shaded x = wearing(m, glass ? GLASS : SHEER, name, worn); Res *o = &x.o;
    const Tree *v = ext(of, "KHR_materials_volume");
    D3 k;
    double far, i;
    if (glass && jot_f64(jot_get(v, "attenuationDistance"), &far) && three(jot_get(v, "attenuationColor"), &k)) {
        const double deep = real(jot_get(v, "thicknessFactor"), 0.01) / most(far, 1e-6);
        for (int c = 0; c < 3; c++) base.c[c] = pow(most(k.c[c], 1e-4), deep);
    }
    SET(o, glass ? "shader_parameter/tint" : "shader_parameter/albedo", "%s", color(m, base, glass ? 1. : there));
    SET(o, "shader_parameter/roughness", "%s", num(m, picture(worn, PIC_ORM) ? 1. : real(jot_get(jot_get(of, "pbrMetallicRoughness"), "roughnessFactor"), 1.)));
    if (glass) {
        i = real(jot_get(ext(of, "KHR_materials_ior"), "ior"), 1.5);
        SET(o, "shader_parameter/bends", "%s", num(m, (i - 1.) * 0.1));
        SET(o, "shader_parameter/shine", "%s", num(m, least(fabs((i - 1.) / (i + 1.)) / 0.4, 1.)));
    }
    if (glows) { SET(o, "shader_parameter/emission", "%s", color(m, glow, 1.)); SET(o, "shader_parameter/emission_energy", "%s", num(m, power)); }
    if (scale) SET(o, "shader_parameter/uv1_scale", "Vector3(%s, %s, %s)", scale, scale, scale);
    return jot_fmt(m, "%s\n[resource]\n%s\n", x.top, o->lines);
}
/// Leaves and needles: each between two colours, seen through against the light, and moved by the wind as far as so high a plant is, `high` metres.
static const char *leafy(Mem *m, const Tree *of, Text name, const Worn *worn, D3 base, double cut, double high) {
    const Tree *own = jot_get(jot_get(of, "extras"), "relay");
    Shaded x = shaded(m, LEAF, of, name, worn, base); Res *o = &x.o;
    two_colors(m, o, of);
    SET(o, "shader_parameter/cut", "%s", num(m, cut));
    SET(o, "shader_parameter/through", "%s", num(m, real(jot_get(own, "through"), 0.)));
    // A blade goes a good part of itself, a tree's leaves a hand's width; in steps, so that plants of nearly one height share a material.
    SET(o, "shader_parameter/sway", "%s", num(m, round(12. * (1. - exp(-high / .6))) / 100.));
    return jot_fmt(m, "%s\n[resource]\n%s\n", x.top, o->lines);
}
/// How high what wears a material is: of its points, which a .glb has with y up.
static double high_of(const Tree *doc, size_t material) {
    const Tree *all = jot_get(doc, "meshes"), *points = jot_get(doc, "accessors");
    double lo = 1e9, hi = -1e9;
    for (size_t i = 0; all->kind == JSON_LIST && i < all->n; i++) {
        const Tree *l = jot_get(all->p[i].is, "primitives");
        for (size_t k = 0; l->kind == JSON_LIST && k < l->n; k++) {
            uint64_t is, at;
            if (!jot_u64(jot_get(l->p[k].is, "material"), &is) || is != material || !jot_u64(jot_get(jot_get(l->p[k].is, "attributes"), "POSITION"), &at)) continue;
            const Tree *a = jot_at(points, at);
            lo = least(lo, real(jot_at(jot_get(a, "min"), 1), 0.));
            hi = most(hi, real(jot_at(jot_get(a, "max"), 1), 0.));
        }
    }
    return hi > lo ? hi - lo : 1.;
}

/// What a slot of a model is, as a Godot material: `of` as the .glb has it, `worn` its pictures or NULL. NULL is for one Godot had better read
/// itself: it came with a file made elsewhere, and what is known of it is in the .glb.
static const char *material(Mem *m, const Tree *of, const Worn *worn, double high, bool skin) {
    Text name;
    if (!jot_word(jot_get(of, "name"), &name)) return NULL;
    if (!said(of) && !worn) {
        if (jot_get(of, "pbrMetallicRoughness")->kind == JSON_OBJECT || jot_get(of, "extensions")->kind == JSON_OBJECT) return NULL;
        // A head beside a skin is of that skin.
        of = guessed(m, of, skin && recipe_is(name, "Head") ? jot_t("Skin") : name);
    }
    const Tree *own = jot_get(jot_get(of, "extras"), "relay"), *pbr = jot_get(of, "pbrMetallicRoughness");
    D3 base = d3(1., 1., 1.), sheen, glow = d3(1., 1., 1.), c;
    if (three(jot_get(pbr, "baseColorFactor"), &c) && (!picture(worn, PIC_COLOR) || worn->came)) base = c;
    double there = jot_is(jot_get(of, "alphaMode"), "BLEND") ? real(jot_at(jot_get(pbr, "baseColorFactor"), 3), 1.) : 1.;
    double glass = real(jot_get(ext(of, "KHR_materials_transmission"), "transmissionFactor"), 0.), soft = jot_none(jot_get(own, "soft_on")) ? real(jot_get(own, "soft"), 0.) : 0.;
    bool napping = three(jot_get(ext(of, "KHR_materials_sheen"), "sheenColorFactor"), &sheen), cut = jot_is(jot_get(of, "alphaMode"), "MASK"), glows = false;
    double coat = real(jot_get(ext(of, "KHR_materials_clearcoat"), "clearcoatFactor"), 0.), over = real(jot_get(of, "alphaCutoff"), 0.5);
    if (three(jot_get(of, "emissiveFactor"), &c) && (c.c[0] > 0. || c.c[1] > 0. || c.c[2] > 0.)) { glow = c; glows = true; } else glows = picture(worn, PIC_GLOW) != NULL;
    double power = real(jot_get(ext(of, "KHR_materials_emissive_strength"), "emissiveStrength"), 1.);
    // One picture goes over so many metres, and a UV over one.
    const char *scale = worn && worn->metres != 0. ? num(m, 1. / worn->metres) : NULL;
    const Tree *live = jot_get(own, "live");
    if (live->kind == JSON_OBJECT && glows && glass == 0. && !cut) return alive(m, name, worn, of, live, base, there, glow, power, scale);
    if (jot_get(own, "swims")->kind == JSON_OBJECT) return shoal(m, of, jot_get(own, "swims"), name, worn, base);
    if (real(jot_get(own, "through"), 0.) > 0. && cut && there == 1. && glass == 0. && !glows && jot_none(jot_get(own, "bands"))) return leafy(m, of, name, worn, base, over, high);
    const double steps = real(jot_get(own, "bands"), 0.);
    if (jot_get(own, "other")->kind == JSON_LIST && there == 1. && glass == 0. && soft == 0. && coat == 0. && !cut && !glows && !napping && steps < 1. && !(worn && worn->over)) return shades(m, of, name, worn, base, scale);
    const bool ink = jot_yes(jot_get(own, "ink")), crisp = jot_yes(jot_get(own, "crisp"));
    if (steps >= 1. && there == 1. && glass == 0. && !cut) return stepped(m, of, name, worn, steps, base, glows, glow, power, scale);
    if (napping && there == 1. && glass == 0. && soft == 0. && coat == 0. && !cut) return napped(m, of, name, worn, base, sheen, glows, glow, power, scale);
    if (glass > 0. || there < 1.) return seen_through(m, of, name, worn, base, there, glass > 0., glows, glow, power, scale);
    Res o = {.m = m, .kind = picture(worn, PIC_ORM) ? "ORMMaterial3D" : "StandardMaterial3D", .lines = ""};
    SET(&o, "resource_name", "%s", jot_quoted(m, name));
    if (worn && worn->over) {
        // Marks melt into what is under them. Godot writes no depth and casts no shadow for these, and draws them before all else that is seen through.
        SET(&o, "transparency", "1");
        SET(&o, "render_priority", "%d", worn->over);
    } else {
        const bool hair = jot_get(own, "hair")->kind == JSON_OBJECT;
        // Hair has no edge to cut at: what covers a pixel wholly is in the depth picture, and its ends melt. Of light it lets a part through,
        // and it is darker where it lies deep, as the tool's own picture has it (ask/look.c).
        if (hair) { SET(&o, "transparency", "4"); SET(&o, "ao_light_affect", "0.6"); for (int k = 0; k < 3; k++) base.c[k] *= 0.8; }
        else if (cut) { SET(&o, "transparency", "2"); SET(&o, "alpha_scissor_threshold", "%s", num(m, over)); }
        if (!picture(worn, PIC_COLOR) || base.c[0] < 1. || base.c[1] < 1. || base.c[2] < 1.) SET(&o, "albedo_color", "%s", color(m, base, 1.));
    }
    if (jot_yes(jot_get(of, "doubleSided")) && !(worn && worn->over)) SET(&o, "cull_mode", "2");
    const char *p;
    if ((p = picture(worn, PIC_COLOR))) file(&o, "albedo_texture", "Texture2D", p);
    if ((p = picture(worn, PIC_ORM))) {
        // Occlusion in red, roughness in green, metal in blue: what an ORMMaterial3D takes them for.
        if (!worn->bare) SET(&o, "ao_enabled", "true");
        file(&o, "orm_texture", "Texture2D", p);
    } else {
        SET(&o, "metallic", "%s", num(m, real(jot_get(pbr, "metallicFactor"), 0.)));
        SET(&o, "roughness", "%s", num(m, real(jot_get(pbr, "roughnessFactor"), 1.)));
    }
    // A crowd's and a coat's: the picture is light, and its points have the colours, a coat's also how high each layer of it is.
    if (jot_get(own, "tint")->kind == JSON_TRUE || jot_get(own, "fur")->kind == JSON_OBJECT) SET(&o, "vertex_color_use_as_albedo", "true");
    double i;
    // Godot's 0.5 is what an index of 1.5 throws back.
    const double shine = real(jot_get(ext(of, "KHR_materials_specular"), "specularFactor"), 1.);
    if (jot_f64(jot_get(ext(of, "KHR_materials_ior"), "ior"), &i) || shine < 1.) SET(&o, "metallic_specular", "%s", num(m, (jot_f64(jot_get(ext(of, "KHR_materials_ior"), "ior"), &i) ? fabs((i - 1.) / (i + 1.)) / 0.4 : 0.5) * sqrt(most(shine, 0.))));
    if ((p = picture(worn, PIC_NORMAL))) { SET(&o, "normal_enabled", "true"); file(&o, "normal_texture", "Texture2D", p); }
    if (glows) {
        SET(&o, "emission_enabled", "true");
        if ((p = picture(worn, PIC_GLOW))) file(&o, "emission_texture", "Texture2D", p); else SET(&o, "emission", "%s", color(m, glow, 1.));
        SET(&o, "emission_energy_multiplier", "%s", num(m, power));
    }
    if (coat > 0.) {
        SET(&o, "clearcoat_enabled", "true");
        SET(&o, "clearcoat", "%s", num(m, coat));
        SET(&o, "clearcoat_roughness", "%s", num(m, real(jot_get(ext(of, "KHR_materials_clearcoat"), "clearcoatRoughnessFactor"), 0.)));
    }
    if (napping) {
        // A nap on what is soft or cut out: its rim, which is bright in shadow too, so little of it. Godot's is three times what white cloth
        // in full light is.
        SET(&o, "rim_enabled", "true");
        SET(&o, "rim", "%s", num(m, most(most(most(0., sheen.c[0]), sheen.c[1]), sheen.c[2]) * 0.2));
        SET(&o, "rim_tint", "0.5");
    }
    if (soft > 0. && cut) {
        // Light that falls on the back of a sheet. Its colour goes on after.
        SET(&o, "backlight_enabled", "true");
        SET(&o, "backlight", "%s", color(m, d3(THROUGH, THROUGH, THROUGH), 1.));
    } else if (soft > 0.) {
        // Godot's spreads light over a share of the picture and not over metres: this is right for a thing the height of a face or a candle, seen
        // from under a metre.
        D3 under;
        if (!three(jot_get(own, "under"), &under)) under = d3(1., 1., 1.);
        SET(&o, "subsurf_scatter_enabled", "true");
        SET(&o, "subsurf_scatter_strength", "%s", num(m, least(soft * 40., 1.)));
        if (under.c[0] > under.c[1] * 1.4 && under.c[1] >= under.c[2]) SET(&o, "subsurf_scatter_skin_mode", "true");
        // What is thin lets light through from behind: a third of it is left after three times as far as it wanders.
        double most_ = most(most(most(1e-3, under.c[0]), under.c[1]), under.c[2]);
        SET(&o, "subsurf_scatter_transmittance_enabled", "true");
        SET(&o, "subsurf_scatter_transmittance_color", "%s", color(m, d3(under.c[0] / most_, under.c[1] / most_, under.c[2] / most_), 1.));
        SET(&o, "subsurf_scatter_transmittance_depth", "%s", num(m, soft * 25.));
    }
    if (scale) {
        SET(&o, "uv1_scale", "Vector3(%s, %s, %s)", scale, scale, scale);
        // Floors and walls go off into the distance.
        if (!crisp) SET(&o, "texture_filter", "5");
    }
    // Each pixel of a picture a square, as an old console drew it.
    if (crisp) SET(&o, "texture_filter", "2");
    if (steps >= 1.) { SET(&o, "diffuse_mode", "3"); SET(&o, "specular_mode", "2"); }
    // The line round a drawn thing is a shell turned inside out: only its far side is seen, and no light falls on it.
    if (ink) { SET(&o, "shading_mode", "0"); SET(&o, "disable_receive_shadows", "true"); }
    return written(&o);
}

// ---- the file

static uint32_t word_at(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put_word(Mem *m, Bytes *to, size_t x) { uint8_t b[4] = {(uint8_t)x, (uint8_t)(x >> 8), (uint8_t)(x >> 16), (uint8_t)(x >> 24)}; bytes_put(m, to, b, 4); }
/// The JSON of a .glb; NULL where it is none.
static Tree *doc_of(Mem *m, const Bytes *glb) {
    JsonWrong w;
    if (glb->n < 20 || word_at(glb->p + 12) > glb->n - 20) return NULL;
    return jot_read(m, (Text){(const char *)glb->p + 20, word_at(glb->p + 12)}, &w);
}
static Tree *under(Tree *of, size_t i) { return of->p[i].is; }
static bool in(const Words *l, const char *w) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i], w)) return true; return false; }

/// Views are named by accessors, by what is sparse in them, and by the pictures that stay.
static void renamed(Mem *m, Tree *v, const Ids *to, unsigned deep) {
    if ((v->kind != JSON_OBJECT && v->kind != JSON_LIST) || deep > 200) return;
    for (size_t i = 0; i < v->n; i++) {
        uint64_t k;
        if (v->kind == JSON_OBJECT && recipe_is(v->p[i].key, "bufferView")) { if (jot_u64(v->p[i].is, &k) && k < to->n && to->p[k] != UINT32_MAX) v->p[i].is = jot_whole(m, to->p[k]); }
        else renamed(m, under(v, i), to, deep + 1);
    }
}
/// The numbers of a file without the views in `gone`: what is left moves up, and is told so.
static Bytes lighter(Mem *m, Tree *doc, const uint8_t *bin, size_t n, const Ids *gone) {
    static const char *const OF[] = {"accessors", "images"};
    Bytes data = {0}, out = {0};
    Ids to = {0};
    Tree *kept = jot_list(m), *views = jot_there(doc, "bufferViews");
    for (size_t i = 0; views && views->kind == JSON_LIST && i < views->n; i++) {
        bool goes = false;
        for (size_t k = 0; k < gone->n; k++) goes |= gone->p[k] == i;
        PUSH(m, to, goes ? UINT32_MAX : (uint32_t)kept->n);
        if (goes) continue;
        Tree *v = under(views, i);
        uint64_t at = 0, long_ = 0;
        jot_u64(jot_get(v, "byteOffset"), &at);
        jot_u64(jot_get(v, "byteLength"), &long_);
        while (data.n % 4) PUSH(m, data, 0);
        jot_set(m, v, "byteOffset", jot_whole(m, (int64_t)data.n));
        if (at <= n && long_ <= n - at) bytes_put(m, &data, bin + at, long_);
        jot_push(m, kept, v);
    }
    for (int k = 0; k < 2; k++) { Tree *v = jot_there(doc, OF[k]); if (v) renamed(m, v, &to, 0); }
    while (data.n % 4) PUSH(m, data, 0);
    jot_set(m, doc, "bufferViews", kept);
    Tree *buffers = jot_there(doc, "buffers");
    if (buffers && buffers->kind == JSON_LIST && buffers->n) jot_set(m, under(buffers, 0), "byteLength", jot_whole(m, (int64_t)data.n));
    put_word(m, &out, data.n);
    bytes_put(m, &out, "BIN", 4);
    bytes_put(m, &out, data.p, data.n);
    return out;
}
/// A picture of a .glb by its name in there, and the file it is in beside it.
typedef struct { const char *image, *file; } PicNamed;
LIST(PicNamed, PicsNamed);
static bool named(const PicsNamed *l, const char *file) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].file, file)) return true; return false; }
/// A model's .glb as Godot's importer wants it, which reads names: a hull is a convex collision shape and not a thing to see, and the clips in `loops` go round. Its pictures that
/// lie beside it (`beside`) are named and not held twice, and `told` is for the script.
static Bytes file_of(Mem *m, const Bytes *glb, const FigNotes *loops, const Words *beside, const PicsNamed *files, const char *front, Tree *told) {
    static const char *const OF[] = {"nodes", "meshes"};
    Tree *doc = doc_of(m, glb), *l;
    if (!doc || doc->kind != JSON_OBJECT) return *glb;
    Text name;
    for (int k = 0; k < 2; k++) for (size_t i = 0; (l = jot_there(doc, OF[k])) && l->kind == JSON_LIST && i < l->n; i++)
        if (jot_word(jot_get(under(l, i), "name"), &name) && jot_starts(name, "UCX_")) jot_set(m, under(l, i), "name", jot_say(m, "%.*s-convcolonly", (int)(name.n - 4), name.p + 4));
    for (size_t i = 0; loops && (l = jot_there(doc, "animations")) && l->kind == JSON_LIST && i < l->n; i++) {
        if (!jot_word(jot_get(under(l, i), "name"), &name)) continue;
        bool round_ = false;
        for (size_t k = 0; k < loops->n; k++) round_ |= recipe_is(name, loops->p[k]);
        if (round_) jot_set(m, under(l, i), "name", jot_say(m, "%.*s-loop", TREE_T(name)));
    }
    Ids gone = {0};
    for (size_t i = 0; (l = jot_there(doc, "images")) && l->kind == JSON_LIST && i < l->n; i++) {
        uint64_t view;
        if (!jot_word(jot_get(under(l, i), "name"), &name)) continue;
        const char *f = *front && jot_starts(name, "T_") ? jot_fmt(m, "T_%s%.*s.png", front, (int)(name.n - 2), name.p + 2) : jot_fmt(m, "%.*s.png", TREE_T(name));
        for (size_t q = 0; q < files->n; q++) if (recipe_is(name, files->p[q].image)) f = files->p[q].file;
        if (!(in(beside, f) || named(files, f)) || !jot_u64(jot_get(under(l, i), "bufferView"), &view)) continue;
        PUSH(m, gone, (uint32_t)view);
        Tree *is = jot_object(m);
        jot_set(m, is, "name", jot_words(m, name));
        jot_set(m, is, "uri", jot_words(m, jot_t(f)));
        l->p[i].is = is;
    }
    if (!jot_there(doc, "extras")) jot_set(m, doc, "extras", jot_object(m));
    jot_set(m, jot_there(doc, "extras"), "relay", told);
    size_t n = word_at(glb->p + 12);
    Bytes rest = {0}, out = {0};
    bytes_put(m, &rest, glb->p + 20 + n, glb->n - 20 - n);
    if (gone.n && rest.n > 8) rest = lighter(m, doc, glb->p + 28 + n, glb->n - 28 - n, &gone);
    Text t = jot_text(m, doc, false);
    size_t long_ = (t.n + 3) / 4 * 4;
    bytes_put(m, &out, glb->p, 8);
    put_word(m, &out, 20 + long_ + rest.n);
    put_word(m, &out, long_);
    bytes_put(m, &out, glb->p + 16, 4);
    bytes_put(m, &out, t.p, t.n);
    for (size_t i = t.n; i < long_; i++) PUSH(m, out, ' ');
    bytes_put(m, &out, rest.p, rest.n);
    return out;
}

// ---- the folder

/// A file of the folder that was made here at some time: how it was when it was last written, the recipes that use it, and whether it is what a
/// slot's name alone says, which anything that knows better goes over.
typedef struct { const char *name, *mark; Words by; bool guess; } Mine;
LIST(Mine, Mines);
typedef struct { const char *name; Bytes b; bool guess, loose; } New;
LIST(New, News);
typedef struct { const char *slot; Worn worn; } Tiled;
LIST(Tiled, Tileds);
typedef struct { const char *slot, *text; } Laying;
LIST(Laying, Layings);
struct GodotKit {
    Mem *m;
    const char *dir, *recipe;
    Mines before;               // by name, as `fresh` is
    Tree *had;                  // by model, what file each slot had last time: names stay as they were
    News fresh;
    Tileds tiles;
    Layings laid;
    size_t models;
    bool stands;                // one of them stands for others far away
    Words kept, notes;
};
static bool load(Mem *m, const char *path, Bytes *b) { Wrong w; *b = (Bytes){0}; return file_load(m, path, (size_t)1 << 31, b, &w); }
static const char *beneath(const GodotKit *k, const char *name) { return jot_fmt(k->m, "%s/%s", k->dir, name); }
static bool a_file(const char *path) { struct stat s; return !stat(path, &s) && S_ISREG(s.st_mode); }
static New *fresh_of(GodotKit *k, const char *name) { for (size_t i = 0; i < k->fresh.n; i++) if (!strcmp(k->fresh.p[i].name, name)) return &k->fresh.p[i]; return NULL; }
static void freshen(GodotKit *k, const char *name, const void *p, size_t n, bool guess) {
    New *had = fresh_of(k, name), is = {.name = name, .guess = guess};
    bytes_put(k->m, &is.b, p, n);
    if (had) { *had = is; return; }
    size_t at = k->fresh.n;
    PUSH(k->m, k->fresh, is);
    for (; at && strcmp(k->fresh.p[at - 1].name, name) > 0; at--) k->fresh.p[at] = k->fresh.p[at - 1];
    k->fresh.p[at] = is;
}
static void remember(Mem *m, Mines *l, Mine is) {
    size_t at = l->n;
    for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, is.name)) { l->p[i] = is; return; }
    PUSH(m, *l, is);
    for (; at && strcmp(l->p[at - 1].name, is.name) > 0; at--) l->p[at] = l->p[at - 1];
    l->p[at] = is;
}

void godot_beside(GodotKit *k, const char *name, const void *p, size_t n) { freshen(k, name, p, n, false); }
void godot_laid(GodotKit *k, const char *slot, const char *text) { PUSH(k->m, k->laid, ((Laying){slot, text})); }

GodotKit *godot_kit(Mem *m, const char *dir, const char *recipe) {
    static const char *const OF[2][2] = {{"assets", "asset"}, {"figures", "figure"}};
    GodotKit *k = NEW(m, GodotKit, {.m = m, .dir = dir, .recipe = recipe, .had = jot_object(m)});
    Bytes b;
    JsonWrong w;
    Text t;
    const Tree *was = load(m, beneath(k, "manifest.json"), &b) ? jot_read(m, (Text){(const char *)b.p, b.n}, &w) : NULL;
    if (!was) return k;
    const Tree *l = jot_get(was, "beside");
    for (size_t i = 0; l->kind == JSON_OBJECT && i < l->n; i++) {
        const Tree *v = l->p[i].is, *by = jot_get(v, "by");
        Mine x = {.name = jot_word_of(m, l->p[i].key), .mark = jot_word(jot_get(v, "made"), &t) ? jot_word_of(m, t) : "", .guess = jot_yes(jot_get(v, "guess"))};
        for (size_t n = 0; by->kind == JSON_LIST && n < by->n; n++) if (jot_word(by->p[n].is, &t)) PUSH(m, x.by, jot_word_of(m, t));
        remember(m, &k->before, x);
    }
    for (int i = 0; i < 2; i++) {
        l = jot_get(was, OF[i][0]);
        for (size_t n = 0; l->kind == JSON_LIST && n < l->n; n++) if (jot_word(jot_get(l->p[n].is, OF[i][1]), &t)) jot_set_text(m, k->had, t, jot_copy(m, jot_get(l->p[n].is, "wears")));
    }
    return k;
}
/// Takes a text under a slot's name, or under a longer one where another has that name and is not the same.
static const char *put(GodotKit *k, Text slot, const char *model, const char *text, bool guess) {
    Mem *m = k->m;
    size_t n = strlen(text), step;
    char *safe = (char *)(uintptr_t)jot_word_of(m, slot);
    size_t to = 0;
    for (size_t at = 0; at < slot.n; at += step) {
        uint32_t c = jot_letter(slot, at, &step);
        if (star_plain_name((Text){slot.p + at, step}, "_-. ") && c) for (size_t i = 0; i < step; i++) safe[to++] = slot.p[at + i]; else safe[to++] = '_';
    }
    safe[to] = 0;
    const char *names[3], *first = jot_fmt(m, "%s.tres", safe), *second = jot_fmt(m, "%s_%s.tres", safe, sheet_bare(model));
    size_t many = 0;
    if (jot_is(jot_get_text(jot_get(k->had, model), slot), second)) names[many++] = second;
    names[many++] = first;
    names[many++] = second;
    for (size_t i = 0; i < many; i++) {
        New *is = fresh_of(k, names[i]);
        // A tile's own is there for what a game lays it on; the first that wears it with more told of it has the name.
        const bool loose = is && is->loose;
        if (is) is->loose = false;
        if (is && is->b.n == n && !memcmp(is->b.p, text, n)) return names[i];
        if (loose) { freshen(k, names[i], text, n, guess); return names[i]; }
        if (is) continue;
        // Another recipe's in the same folder: what has only a name wears it, and what has more goes beside it.
        const Mine *was = NULL;
        for (size_t q = 0; q < k->before.n; q++) if (!strcmp(k->before.p[q].name, names[i])) was = &k->before.p[q];
        if (was && strcmp(was->mark, mark(m, (const uint8_t *)text, n)) && !was->guess && was->by.n) {
            bool ours = in(&was->by, k->recipe);
            if (guess && !ours && a_file(beneath(k, names[i]))) return names[i];
            if (!ours) continue;
        }
        freshen(k, names[i], text, n, guess);
        return names[i];
    }
    freshen(k, second, text, n, guess);
    return second;
}
void godot_tile(GodotKit *k, const char *name, const Maps *maps, double metres, size_t nth) {
    const char *slot = !strncmp(name, "T_", 2) ? name + 2 : name;
    if (maps->over) slot = decal_mat(k->m, jot_t(name));
    Worn w = worn_of(k->m, name, maps, maps->over ? 0. : metres);
    // Godot counts from -128 to 127; what else is seen through is at 0.
    if (maps->over) w.over = nth < 120 ? (int)nth - 121 : -1;
    Tree *of = jot_object(k->m);
    jot_set(k->m, of, "name", jot_words(k->m, jot_t(slot)));
    PUSH(k->m, k->tiles, (Tiled){slot, w});
    const char *t = material(k->m, of, &w, 1., false);
    if (!t) return;
    New *is = fresh_of(k, put(k, jot_t(slot), slot, t, false));
    if (is) is->loose = true;
}
/// How Godot is to import a file: said where it was never imported. What a person set there stays.
static Text swapped(Mem *m, Text t, const char *was, const char *is) {
    const size_t at = jot_find(t, was), n = strlen(was);
    if (at == SIZE_MAX) return t;
    return jot_t(jot_fmt(m, "%.*s%s%.*s", (int)at, t.p, is, (int)(t.n - at - n), t.p + at + n));
}
static void told(GodotKit *k, const char *of, const GodotBody *body, bool stands) {
    Mem *m = k->m;
    const char *name = jot_fmt(m, "%s.import", of), *text;
    Bytes b;
#define ALL_KEYS "{\n\"nodes\": {\n\"PATH:AnimationPlayer\": {\n\"optimizer/enabled\": false\n}\n}\n}"
    const char *const ours = stands ? IMPORT_FAR : IMPORT, *const runs = jot_fmt(m, "import_script/path=\"%s\"", ours);
    const bool moves = body && body->fps > 0.;
    // Its root keeps its name, a figure's clips their own frames, and what moves is not lit as a wall. Clips have only the keys they need already: what Godot
    // would leave out of them besides, a hundredth of a radian a bone, comes to 8 mm at a foot that stands and 15 at one that falls.
    if (!load(m, beneath(k, name), &b) || utf8_good(b.p, b.n) != b.n) {
        text = jot_fmt(m, "[remap]\n\nimporter=\"scene\"\n\n[params]\n\n%s\ngltf/naming_version=2\n%s", runs, moves ? jot_fmt(m, "animation/fps=%s\nmeshes/light_baking=3\n_subresources=" ALL_KEYS "\n", num(m, body->fps)) : "");
        freshen(k, name, text, strlen(text), false);
        return;
    }
    Text t = {(const char *)b.p, b.n};
    if (jot_find(t, "importer=\"scene\"") == SIZE_MAX) return;
    size_t at = SIZE_MAX, end = 0;
    for (size_t i = 0; i < t.n && at == SIZE_MAX; i = end + 1) {
        const char *stop = memchr(t.p + i, '\n', t.n - i);
        end = stop ? (size_t)(stop - t.p) : t.n;
        if (jot_starts((Text){t.p + i, end - i}, "import_script/path=")) at = i;
    }
    size_t from, long_;
    const char *in_ = runs;
    if (at == SIZE_MAX) {
        if ((from = jot_find(t, "[params]\n")) == SIZE_MAX) return;
        long_ = strlen("[params]\n");
        in_ = jot_fmt(m, "[params]\n\n%s\n", runs);
    } else {
        Text line = {t.p + at, end - at};
        if (line.n && line.p[line.n - 1] == '\r') line.n--;
        // A name that stood for a thing itself and is now a stand-in's, or the other way, has the other of our two scripts.
        if (!recipe_is(line, "import_script/path=\"\"") && !recipe_is(line, stands ? "import_script/path=\"" IMPORT "\"" : "import_script/path=\"" IMPORT_FAR "\"")) {
            if (jot_find(line, ours) == SIZE_MAX) PUSH(m, k->notes, jot_fmt(m, "%s has an import script of its own, so ours does not run: begin it with `extends \"%s\"`, and _post_import with `super(scene)`", of, ours));
            return;
        }
        // Imported before there was a script for it, by what Godot does when it is told nothing.
        long_ = line.n;
        from = at;
    }
    Bytes out = {0};
    bytes_put(m, &out, t.p, from);
    bytes_put(m, &out, in_, strlen(in_));
    bytes_put(m, &out, t.p + from + long_, t.n - from - long_);
    Text now = {(const char *)out.p, out.n};
    if (moves && at != SIZE_MAX) now = swapped(m, swapped(m, swapped(m, now, "animation/fps=30\n", jot_fmt(m, "animation/fps=%s\n", num(m, body->fps))), "meshes/light_baking=1\n", "meshes/light_baking=3\n"), "_subresources={}\n", "_subresources=" ALL_KEYS "\n");
    freshen(k, name, now.p, now.n, false);
}
static void beside_of(Mem *m, const Maps *x, const char *front, Words *out) {
    Worn w = worn_of(m, jot_fmt(m, "T_%s%s", front, sheet_bare(x->material)), x, 0.);
    for (size_t i = 0; i < w.n; i++) PUSH(m, *out, w.file[i].name);
}
/// What stands near and what stands for it far away, as one scene to put in a level: `SM_Oak_Far.tscn`.
const char *godot_stands(Mem *m, D3 p, D3 r_, double size) {
    const Xf by = xf_at(p, r_);
    // Ours (x, y, z) is Godot's (x, z, -y).
    static const int WHICH[3] = {0, 2, 1};
    static const double SIGN[3] = {1., 1., -1.};
    const char *t = "Transform3D(";
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) t = jot_fmt(m, "%s%s, ", t, six(m, by.m[WHICH[i]][WHICH[j]] * SIGN[i] * SIGN[j] * size));
    for (int i = 0; i < 3; i++) t = jot_fmt(m, "%s%s%s", t, six(m, by.m[WHICH[i]][3] * SIGN[i]), i < 2 ? ", " : ")");
    return t;
}
static const char *place_of(Mem *m, const Tree *at, const Tree *rot, double size) {
    D3 p = d3(0., 0., 0.), r_ = p;
    (void)three(at, &p);
    (void)three(rot, &r_);
    return godot_stands(m, p, r_, size);
}
static void both(GodotKit *k, const GodotModel *of) {
    Mem *m = k->m;
    const Tree *all = jot_get(of->stands, "of");
    Words files = {0};
    const char *top = jot_fmt(m, "[gd_scene format=3]\n\n[ext_resource type=\"Script\" path=\"" NEAR_FAR "\" id=\"1\"]\n[ext_resource type=\"PackedScene\" path=\"%s.glb\" id=\"2\"]\n", of->name);
    Bytes nodes = {0};
#define ADD_(...) do { const char *t_ = jot_fmt(m, __VA_ARGS__); bytes_put(m, &nodes, t_, strlen(t_)); } while (0)
    ADD_("\n[node name=\"%s\" type=\"Node3D\"]\nscript = ExtResource(\"1\")\nmetres = %s\n\n[node name=\"Far\" parent=\".\" instance=ExtResource(\"2\")]\n\n[node name=\"Near\" type=\"Node3D\" parent=\".\"]\n", of->name, six(m, real(jot_get(of->stands, "metres"), 100.)));
    for (size_t i = 0; all->kind == JSON_LIST && i < all->n; i++) {
        const Tree *one = jot_at(all, i);
        Text name;
        if (!jot_word(one, &name) && !jot_word(jot_get(one, "asset"), &name)) continue;
        const char *file = jot_fmt(m, "%.*s.glb", TREE_T(name));
        size_t at = 0;
        while (at < files.n && strcmp(files.p[at], file)) at++;
        if (at == files.n) { PUSH(m, files, file); top = jot_fmt(m, "%s[ext_resource type=\"PackedScene\" path=\"%s\" id=\"%zu\"]\n", top, file, at + 3); }
        ADD_("\n[node name=\"%.*s%s\" parent=\"Near\" instance=ExtResource(\"%zu\")]\n", TREE_T(name), all->n > 1 ? jot_fmt(m, "_%zu", i + 1) : "", at + 3);
        if (one->kind == JSON_OBJECT) ADD_("transform = %s\n", place_of(m, jot_get(one, "at"), jot_get(one, "rot"), real(jot_get(one, "scale"), 1.)));
    }
#undef ADD_
    PUSH(m, nodes, 0);
    const char *text = jot_fmt(m, "%s%s", top, (const char *)nodes.p);
    freshen(k, jot_fmt(m, "%s.tscn", of->name), text, strlen(text), false);
    k->stands = true;
}
/// The pictures a material has in its .glb alone, as files beside it: no sheet painted them (a leaf's), and a material of ours can only wear a file. Two models may
/// call two pictures alike: then this one's is called after it.
static bool pulled(GodotKit *k, const Tree *doc, const Bytes *glb, const Tree *of, const char *model, Worn *w, PicsNamed *files) {
    static const struct { const char *a, *b; PicIs is; } OF[4] = {{"pbrMetallicRoughness", "baseColorTexture", PIC_COLOR}, {NULL, "normalTexture", PIC_NORMAL}, {NULL, "occlusionTexture", PIC_ORM}, {NULL, "emissiveTexture", PIC_GLOW}};
    Mem *m = k->m;
    const size_t json = word_at(glb->p + 12), from = 28 + (size_t)json;
    *w = (Worn){.came = true};
    if (from > glb->n) return false;
    // Laid otherwise than on its first UVs as they are: Godot reads that better itself.
    for (int i = 0; i < 4; i++) {
        const Tree *t = jot_get(OF[i].a ? jot_get(of, OF[i].a) : of, OF[i].b);
        if (!jot_none(jot_get(t, "extensions")) || real(jot_get(t, "texCoord"), 0.) != 0.) return false;
    }
    for (int i = 0; i < 4; i++) {
        const Tree *t = jot_get(OF[i].a ? jot_get(of, OF[i].a) : of, OF[i].b);
        uint64_t n, source, view, at = 0, long_ = 0;
        Text name;
        // Without a shade of its own the same picture's first colour says nothing.
        if (OF[i].is == PIC_ORM && t->kind != JSON_OBJECT) { t = jot_get(jot_get(of, "pbrMetallicRoughness"), "metallicRoughnessTexture"); w->bare = true; }
        if (!jot_u64(jot_get(t, "index"), &n) || !jot_u64(jot_get(jot_at(jot_get(doc, "textures"), n), "source"), &source)) continue;
        const Tree *image = jot_at(jot_get(doc, "images"), source);
        if (!jot_word(jot_get(image, "name"), &name) || !jot_u64(jot_get(image, "bufferView"), &view) || !jot_is(jot_get(image, "mimeType"), "image/png")) continue;
        const Tree *v = jot_at(jot_get(doc, "bufferViews"), view);
        jot_u64(jot_get(v, "byteOffset"), &at);
        jot_u64(jot_get(v, "byteLength"), &long_);
        if (at > glb->n - from || long_ > glb->n - from - at) continue;
        const char *image_ = jot_word_of(m, name), *file = jot_fmt(m, "%s.png", image_);
        const New *had = fresh_of(k, file);
        if (had && (had->b.n != long_ || memcmp(had->b.p, glb->p + from + at, long_))) file = jot_fmt(m, "T_%s_%s.png", sheet_bare(model), jot_starts(name, "T_") ? image_ + 2 : image_);
        freshen(k, file, glb->p + from + at, long_, false);
        godot_picture(k, file);
        PUSH(m, *files, ((PicNamed){image_, file}));
        w->file[w->n].is = OF[i].is;
        w->file[w->n++].name = file;
    }
    return w->n > 0;
}
Tree *godot_model(GodotKit *k, const GodotModel *of, GodotFiles *out) {
    Mem *m = k->m;
    PicsNamed files = {0};
    k->models++;
    Tree *wears = jot_object(m), *doc = doc_of(m, of->glb), *said_ = of->body ? jot_copy(m, of->body->said) : jot_object(m), *worn_ = jot_object(m);
    const Tree *all = doc ? jot_get(doc, "materials") : jot_null(m);
    const char *front = of->front ? of->front : "";
    Text slot, name;
    bool skin = false;
    for (size_t i = 0; all->kind == JSON_LIST && i < all->n; i++) skin |= jot_is(jot_get(all->p[i].is, "name"), "Skin");
    for (size_t i = 0; all->kind == JSON_LIST && i < all->n; i++) {
        const Tree *x = all->p[i].is;
        if (!jot_word(jot_get(x, "name"), &slot)) continue;
        // What the whole is painted with comes with the whole.
        if (of->whole && jot_word(jot_get_text(jot_get(k->had, of->whole), slot), &name)) { jot_set_text(m, wears, slot, jot_words(m, name)); continue; }
        const char *s = jot_word_of(m, slot);
        const Maps *own = of->maps ? sheet_of(of->maps, s) : NULL;
        Worn w;
        const Worn *worn = NULL;
        if (own) { w = worn_of(m, jot_fmt(m, "T_%s%s", front, sheet_bare(own->material)), own, 0.); worn = &w; }
        for (size_t t = 0; t < k->tiles.n && !worn; t++) if (!strcmp(k->tiles.p[t].slot, s) || !strcmp(k->tiles.p[t].slot, sheet_bare(s))) worn = &k->tiles.p[t].worn;
        const char *text = of->stands && own ? stood(m, of->stands, slot, worn) : NULL;
        if (!text) for (size_t t = 0; t < k->laid.n && !worn; t++) if (!strcmp(k->laid.p[t].slot, s)) text = k->laid.p[t].text;
        // One that nobody told anything of keeps what it came with, but its sparser versions hold no picture: they are to wear it too.
        if (!text && !worn && doc && (said(x) || of->far.n) && pulled(k, doc, of->glb, x, of->name, &w, &files)) worn = &w;
        if (!text) text = material(m, x, worn, high_of(doc, i), skin);
        if (text) jot_set_text(m, wears, slot, jot_words(m, jot_t(put(k, slot, of->name, text, !worn && !said(x)))));
    }
    jot_set(m, k->had, of->name, jot_copy(m, wears));
    // A script that is new makes the file new, and Godot imports what is new again.
    Bytes ours = {0};
    for (int i = 0; i < 3; i++) bytes_put(m, &ours, OURS[i].p, OURS[i].n);
    for (size_t i = 0; of->body && i < of->body->spaces.n; i++) freshen(k, of->body->spaces.p[i].name, of->body->spaces.p[i].b.p, of->body->spaces.p[i].b.n, false);
    jot_set(m, worn_, "materials", jot_copy(m, wears));
    if (of->stands) { jot_set(m, worn_, "far", jot_copy(m, of->stands)); both(k, of); }
    jot_set(m, worn_, "script", jot_words(m, jot_t(mark(m, ours.p, ours.n))));
    for (size_t i = 0; i < worn_->n; i++) jot_set_text(m, said_, worn_->p[i].key, jot_copy(m, worn_->p[i].is));
    Words beside = {0};
    if (of->maps) { beside_of(m, of->maps, front, &beside); for (size_t i = 0; i < of->maps->others.n; i++) beside_of(m, &of->maps->others.p[i], front, &beside); }
    size_t from = out->n;
    const FigNotes *loops = of->body ? &of->body->loops : NULL;
    // A sparser version of a body has no clips: it is a skin for the same bones, and only wears what it wears.
    PUSH(m, *out, (GodotFile){jot_fmt(m, "%s.glb", of->name), file_of(m, of->glb, loops, &beside, &files, front, said_)});
    for (size_t i = 0; i < of->far.n; i++) PUSH(m, *out, (GodotFile){of->far.p[i].name, file_of(m, &of->far.p[i].b, loops, &beside, &files, front, jot_copy(m, worn_))});
    for (size_t i = from; i < out->n; i++) told(k, out->p[i].name, of->body, of->stands != NULL);
    return wears;
}
/// Packed for the card in the better way, with smaller copies, from the first time on. Left to itself Godot holds it unpacked until someone looks
/// at it in the editor.
void godot_picture(GodotKit *k, const char *of) {
    const char *name = jot_fmt(k->m, "%s.import", of);
    struct stat s;
    if (!jot_ends(jot_t(of), ".png") || !stat(beneath(k, name), &s)) return;
    const char *t = jot_fmt(k->m, "[remap]\n\nimporter=\"texture\"\n\n[params]\n\ncompress/mode=2\ncompress/high_quality=true\n%smipmaps/generate=true\ndetect_3d/compress_to=0\n", jot_ends(jot_t(of), "_N.png") ? "compress/normal_map=1\n" : "");
    freshen(k, name, t, strlen(t), false);
}
Tree *godot_done(GodotKit *k, bool whole, GodotFiles *write, Words *gone) {
    Mem *m = k->m;
    Bytes b;
    bool living = false, through = false;
    for (size_t i = 0; i < k->fresh.n; i++) {
        const Text t = {(const char *)k->fresh.p[i].b.p, k->fresh.p[i].b.n};
        if (!jot_ends(jot_t(k->fresh.p[i].name), ".tres")) continue;
        living |= jot_find(t, LIVE) != SIZE_MAX;
        through |= jot_find(t, LIVE_THROUGH) != SIZE_MAX;
    }
    for (int i = 0; i < 4; i++) if (k->stands) freshen(k, THEIRS[i].name, THEIRS[i].p, THEIRS[i].n, false);
    // Those that every export has, and the shaders where a material is one.
    for (size_t i = 0; i < sizeof OURS / sizeof *OURS; i++) {
        bool is = i < 2 && k->models > 0;
        for (size_t j = 0; j < k->fresh.n && i > 1; j++) is |= (jot_ends(jot_t(k->fresh.p[j].name), ".tres") || jot_ends(jot_t(k->fresh.p[j].name), ".tscn")) && jot_find((Text){(const char *)k->fresh.p[j].b.p, k->fresh.p[j].b.n}, OURS[i].name) != SIZE_MAX;
        if (is) freshen(k, OURS[i].name, OURS[i].p, OURS[i].n, false);
    }
    if (living) freshen(k, LIVE, LIVING, sizeof LIVING, false);
    if (through) { const size_t first = (size_t)((const uint8_t *)memchr(LIVING, '\n', sizeof LIVING) - LIVING) + 1; const char *t = jot_fmt(m, "%.*s#define SEEN_THROUGH\n%.*s", (int)first, (const char *)LIVING, (int)(sizeof LIVING - first), (const char *)LIVING + first); freshen(k, LIVE_THROUGH, t, strlen(t), false); }
    Mines all = {0};
    for (size_t i = 0; i < k->before.n; i++) {
        Mine x = k->before.p[i];
        if (whole && !fresh_of(k, x.name)) {
            Words by = {0};
            for (size_t q = 0; q < x.by.n; q++) if (strcmp(x.by.p[q], k->recipe)) PUSH(m, by, x.by.p[q]);
            x.by = by;
            if (!by.n && load(m, beneath(k, x.name), &b)) { if (!strcmp(mark(m, b.p, b.n), x.mark)) PUSH(m, *gone, x.name); else PUSH(m, k->kept, x.name); }
        }
        if (x.by.n) PUSH(m, all, x);
    }
    for (size_t i = 0; i < k->fresh.n; i++) {
        const New *f = &k->fresh.p[i];
        // Godot writes these itself from here on: they are not ours to know again.
        if (jot_ends(jot_t(f->name), ".import")) { PUSH(m, *write, (GodotFile){f->name, f->b}); continue; }
        const Mine *old = NULL;
        for (size_t q = 0; q < all.n; q++) if (!strcmp(all.p[q].name, f->name)) old = &all.p[q];
        Mine is = {.name = f->name, .mark = mark(m, f->b.p, f->b.n), .guess = f->guess};
        for (size_t q = 0; old && q < old->by.n; q++) PUSH(m, is.by, old->by.p[q]);
        if (!in(&is.by, k->recipe)) PUSH(m, is.by, k->recipe);
        const char *there = load(m, beneath(k, f->name), &b) ? mark(m, b.p, b.n) : NULL;
        // Its mark stays the one last written, so that a change taken back is ours again.
        if (there && strcmp(there, is.mark) && (!old || strcmp(old->mark, there))) { PUSH(m, k->kept, f->name); if (old) is.mark = old->mark; }
        else if (!there || strcmp(there, is.mark)) PUSH(m, *write, (GodotFile){f->name, f->b});
        remember(m, &all, is);
    }
    for (size_t i = 1; i < k->kept.n; i++) for (size_t q = i; q && strcmp(k->kept.p[q - 1], k->kept.p[q]) > 0; q--) { const char *t = k->kept.p[q]; k->kept.p[q] = k->kept.p[q - 1]; k->kept.p[q - 1] = t; }
    Tree *list = jot_object(m);
    for (size_t i = 0; i < all.n; i++) {
        Tree *v = jot_object(m), *by = jot_list(m);
        for (size_t q = 0; q < all.p[i].by.n; q++) jot_push(m, by, jot_words(m, jot_t(all.p[i].by.p[q])));
        jot_set(m, v, "made", jot_words(m, jot_t(all.p[i].mark)));
        jot_set(m, v, "by", by);
        if (all.p[i].guess) jot_set(m, v, "guess", jot_bool(m, true));
        jot_set(m, list, all.p[i].name, v);
    }
    return list;
}
Words godot_kept(const GodotKit *k) { return k->kept; }
Words godot_notes(const GodotKit *k) { return k->notes; }
const char *godot_project(Mem *m, const char *root, const char *dir) {
    char *d = (char *)(uintptr_t)jot_word_of(m, jot_t(dir));
    size_t n = strlen(root);
    while (!strncmp(d, root, n) && (!d[n] || d[n] == '/' || n == 1)) {
        if (a_file(jot_fmt(m, "%s/project.godot", d))) return d;
        char *cut = strrchr(d, '/');
        if (!cut || cut == d) break;
        *cut = 0;
    }
    return NULL;
}
