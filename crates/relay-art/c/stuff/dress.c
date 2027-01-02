// What a stuff says in a .glb (stuff.h).
#include "stuff/stuff.h"
#include "stuff/leafage.h"
#include "comb/made.h"
#include "stuff/made.h"

#define THROUGH 0.45                    // how much of the light a sheer cloth stops goes on through it
static double r4(double x) { return round(x * 1e4) / 1e4; }
static Doc *real(Mem *m, double x) { return stuff_doc_real(m, r4(x)); }
static Doc *reals(Mem *m, const double *x, size_t n) { Doc *d = stuff_doc_list(m); for (size_t i = 0; i < n; i++) stuff_doc_add(m, d, stuff_doc_real(m, x[i])); return d; }
static D3 three(D3 c) { return d3(r4(c.c[0]), r4(c.c[1]), r4(c.c[2])); }
static Doc *color3(Mem *m, D3 c) { c = three(c); return reals(m, c.c, 3); }
static Doc *one(Mem *m, const char *key, Doc *is) { Doc *d = stuff_doc_object(m); stuff_doc_set(m, d, key, is); return d; }
#define SET(d, key, is) stuff_doc_set(m, d, key, is)
static Doc *path2(const Doc *d, const char *a, const char *b) { return stuff_doc_get(stuff_doc_get(d, a), b); }
static bool object(const Doc *d) { return stuff_doc_is(d, JSON_OBJECT); }
static bool pictured(const Doc *mat) { return object(path2(mat, "pbrMetallicRoughness", "baseColorTexture")); }
static bool white(D3 c) { return c.c[0] == 1. && c.c[1] == 1. && c.c[2] == 1.; }
static const D3 WHITE = {{1., 1., 1.}};

/// The colour of its nap: its own, lighter; velvet is not grey at its edge.
static D3 nap_of(const RStuff *s) {
    if (s->sheen_color.is) return s->sheen_color.v;
    D3 c = s->color.is ? s->color.v : d3(0.6, 0.6, 0.6);
    return d3(stuff_nap(c.c[0]), stuff_nap(c.c[1]), stuff_nap(c.c[2]));
}
/// How its light changes, for this program's own pictures, for what goes to Godot, and for whoever sets it in another engine.
static Doc *living(Mem *m, const RLive *l) {
    Doc *d = one(m, "how", stuff_doc_word(m, l->how.p, l->how.n));
    SET(d, "every", real(m, l->every));
    if (l->late > 0.) SET(d, "late", real(m, l->late));
    if (l->steps.n) {
        Doc *all = stuff_doc_list(m);
        for (size_t i = 0; i < l->steps.n; i++) stuff_doc_add(m, all, reals(m, (double[]){r4(l->steps.p[i].c[0]), r4(l->steps.p[i].c[1])}, 2));
        SET(d, "steps", all);
    }
    return d;
}
void stuff_onto(Mem *m, const RStuff *s, const StuffHelp *h, Doc *mat) {
    bool painted = pictured(mat);
    double there = s->sheer > 0. ? r4(1. - s->sheer) : 1.;
    StuffPlain plain = stuff_guess(s, h);
    if (painted) {
        if (there < 1.) SET(stuff_doc_in(m, mat, "pbrMetallicRoughness"), "baseColorFactor", reals(m, (double[]){1., 1., 1., there}, 4));
    } else {
        // Glass that has its colour by depth is clear at its face.
        D3 c = three(s->glass > 0. && s->depth.is && s->depth.v > 0. ? WHITE : plain.color);
        Doc *p = stuff_doc_object(m);
        SET(p, "baseColorFactor", reals(m, (double[]){c.c[0], c.c[1], c.c[2], there}, 4));
        SET(p, "metallicFactor", real(m, plain.metal));
        SET(p, "roughnessFactor", real(m, plain.rough));
        SET(mat, "pbrMetallicRoughness", p);
    }
    Doc *ext = object(stuff_doc_get(mat, "extensions")) ? stuff_doc_copy(m, stuff_doc_get(mat, "extensions")) : stuff_doc_object(m);
    if (s->glow.is || s->power.is) {
        if (!object(stuff_doc_get(mat, "emissiveTexture"))) {
            D3 c = three(s->glow.is ? s->glow.v : s->color.is ? s->color.v : WHITE);
            SET(mat, "emissiveFactor", reals(m, (double[]){least(c.c[0], 1.), least(c.c[1], 1.), least(c.c[2], 1.)}, 3));
        }
        if (s->power.is && s->power.v != 1.) SET(ext, "KHR_materials_emissive_strength", one(m, "emissiveStrength", real(m, s->power.v)));
    }
    if (there < 1.) {
        SET(mat, "alphaMode", stuff_doc_text(m, "BLEND"));
        // Light that falls on one side of it is seen from the other.
        SET(ext, "KHR_materials_diffuse_transmission", one(m, "diffuseTransmissionFactor", stuff_doc_real(m, THROUGH)));
    } else if (s->cut.is) {
        SET(mat, "alphaMode", stuff_doc_text(m, "MASK"));
        SET(mat, "alphaCutoff", real(m, s->cut.v));
    }
    if (there >= 1. && s->through > 0.) {
        Doc *d = one(m, "diffuseTransmissionFactor", real(m, s->through));
        SET(d, "diffuseTransmissionColorFactor", color3(m, plain.color));
        SET(ext, "KHR_materials_diffuse_transmission", d);
    }
    if (stuff_two_sided(s)) SET(mat, "doubleSided", stuff_doc_true(m, true));
    if (s->glass > 0.) {
        // Where it is painted how clear it is, its paint has put the picture there.
        const Doc *had = stuff_doc_get(ext, "KHR_materials_transmission");
        Doc *d = one(m, "transmissionFactor", real(m, s->glass));
        if (object(stuff_doc_get(had, "transmissionTexture"))) SET(d, "transmissionTexture", stuff_doc_copy(m, stuff_doc_get(had, "transmissionTexture")));
        SET(ext, "KHR_materials_transmission", d);
        // Of no depth it is a pane: light goes straight through.
        if (s->depth.is && s->depth.v != 0.) {
            Doc *d = one(m, "thicknessFactor", real(m, least(s->depth.v, 0.05)));
            SET(d, "attenuationDistance", real(m, s->depth.v));
            SET(d, "attenuationColor", color3(m, s->color.is ? s->color.v : WHITE));
            SET(ext, "KHR_materials_volume", d);
        } else if (!s->depth.is) {
            // Clear glass is green along its edge, where the eye goes through a hand's breadth of it.
            bool clear = (!s->ior.is || s->ior.v == 1.5) && (!s->color.is || white(s->color.v)) && (s->rough.is ? s->rough.v : 0.) < 0.2;
            Doc *d = one(m, "thicknessFactor", stuff_doc_real(m, 0.01));
            if (clear) {
                SET(d, "attenuationDistance", stuff_doc_real(m, 0.08));
                SET(d, "attenuationColor", reals(m, (double[]){0.60, 0.80, 0.72}, 3));
            }
            SET(ext, "KHR_materials_volume", d);
        }
    }
    if (s->ior.is) SET(ext, "KHR_materials_ior", one(m, "ior", real(m, s->ior.v)));
    if (s->coat > 0.) {
        Doc *d = one(m, "clearcoatFactor", real(m, s->coat));
        SET(d, "clearcoatRoughnessFactor", real(m, s->coat_rough.is ? s->coat_rough.v : 0.04));
        SET(ext, "KHR_materials_clearcoat", d);
    }
    if (s->sheen > 0.) {
        D3 c = nap_of(s);
        Doc *d = one(m, "sheenColorFactor", color3(m, d3(c.c[0] * s->sheen, c.c[1] * s->sheen, c.c[2] * s->sheen)));
        SET(d, "sheenRoughnessFactor", stuff_doc_real(m, 0.4));
        SET(ext, "KHR_materials_sheen", d);
    }
    if (s->strips) {
        // Hair is a bundle of rods: light off it is wide across them and narrow along them, a band that wanders with the light. Across a strip's picture is its tangent.
        Doc *d = one(m, "anisotropyStrength", stuff_doc_real(m, 0.85));
        SET(d, "anisotropyRotation", stuff_doc_real(m, 0.));
        SET(ext, "KHR_materials_anisotropy", d);
        // A hair has two lights: a narrow white one off its face, the coat, and a wider one that was inside it and has its colour (sheen_color here, as light as that light is strong, which
        // a stuff without a sheen has no other use for). All of it white was a grey-mauve film over a brown coat. How much of each is the door's to say, by how rough the hair is
        // (door/relay_art.py, _gleam); here the white one only follows each hair's own way.
        if (s->sheen_color.is && !(s->sheen > 0.)) {
            const D3 c = s->sheen_color.v;
            const double top = most(most(c.c[0], c.c[1]), most(c.c[2], 1e-6));
            d = one(m, "specularFactor", stuff_doc_real(m, round(top * 1e3) / 1e3));
            SET(d, "specularColorFactor", color3(m, d3(c.c[0] / top, c.c[1] / top, c.c[2] / top)));
            SET(ext, "KHR_materials_specular", d);
            const Doc *way = stuff_doc_get(mat, "normalTexture");
            d = stuff_doc_get(ext, "KHR_materials_clearcoat");
            if (object(way) && object(d)) SET(d, "clearcoatNormalTexture", stuff_doc_copy(m, way));
        }
    }
    if (s->ink) SET(ext, "KHR_materials_unlit", stuff_doc_object(m));
    if (ext->of.n) SET(mat, "extensions", ext);
    // glTF has no word yet for light under a surface; this program and its importers read it here.
    Doc *own = stuff_doc_object(m);
    if (s->sheer > 0.) SET(own, "sheer", real(m, s->sheer));
    if (s->soft > 0.) {
        SET(own, "soft", real(m, s->soft));
        if (s->soft_on.is) SET(own, "soft_on", stuff_doc_whole(m, s->soft_on.v));
        // The colour light takes on under it: a picture of the face says it too late.
        SET(own, "under", color3(m, plain.color));
    }
    if (s->live.is) SET(own, "live", living(m, &s->live.v));
    if (s->marks || s->through > 0. || s->other.is) SET(own, "marks", stuff_doc_true(m, true));
    if (s->through > 0.) SET(own, "through", real(m, s->through));
    // One with a picture of its leaves has its own colour in that, and says how much of it the other one is.
    bool leaves = (s->leaf.is || s->combed) && painted;
    if (s->other.is) {
        D3 o = s->other.v, c = plain.color;
        if (leaves) o = d3(o.c[0] / most(c.c[0], 1e-3), o.c[1] / most(c.c[1], 1e-3), o.c[2] / most(c.c[2], 1e-3));
        SET(own, "other", color3(m, o));
    }
    if (leaves) SET(own, "leaf", stuff_doc_true(m, true));
    if (s->combed && s->combed->hair && painted) {
        // What a groom's own strips say of themselves (groom/cards.c), so that whoever lights hair lights this so.
        const RCombLook *l = s->combed; Doc *d = stuff_doc_object(m);
        SET(d, "wet", real(m, l->wet)); SET(d, "shine", stuff_doc_real(m, 1.)); SET(d, "dense", stuff_doc_real(m, 1.6)); SET(d, "thin", stuff_doc_real(m, 0.1)); SET(d, "rough", stuff_doc_real(m, l->wet > 0.3 ? 0.22 : 0.34));
        SET(d, "open", stuff_doc_true(m, false)); SET(d, "coils", stuff_doc_true(m, l->curl > 0.5)); SET(d, "fair", real(m, most(most(l->color.c[0], l->color.c[1]), l->color.c[2])));
        SET(own, "hair", d);
    }
    if (s->swims) {
        const RSwims *w = s->swims; Doc *d = stuff_doc_object(m);
        SET(d, "beat", real(m, w->beat)); SET(d, "waves", real(m, w->waves)); SET(d, "out", reals(m, w->out.c, 3)); SET(d, "wing", real(m, w->wing)); SET(d, "long", real(m, w->long_));
        SET(d, "around", real(m, w->around)); SET(d, "drift", real(m, w->drift)); SET(d, "up", stuff_doc_true(m, w->up));
        SET(own, "swims", d);
    }
    // Of a look (look/guise.h).
    if (s->bands) SET(own, "bands", stuff_doc_whole(m, s->bands));
    if (s->ink) SET(own, "ink", stuff_doc_true(m, true));
    if (s->crisp) SET(own, "crisp", stuff_doc_true(m, true));
    if (s->back.is) SET(own, "back", color3(m, s->back.v));
    if (s->strips) SET(own, "strips", stuff_doc_whole(m, s->strips));
    if (s->dyed) SET(own, "tint", stuff_doc_true(m, true));
    if (!object(stuff_doc_get(mat, "extras"))) SET(mat, "extras", stuff_doc_object(m));
    SET(stuff_doc_get(mat, "extras"), "relay", own);
}

// A strip's coat is a hair's white light and no lacquer: an engine's fur has its own (M_Art_Fur), by the same rough.
Doc *stuff_needs(Mem *m, const RStuff *s) {
    Doc *v = one(m, "blend", stuff_doc_text(m, s->sheer > 0. || s->glass > 0. ? "translucent" : s->cut.is ? "masked" : "opaque"));
    if (stuff_two_sided(s)) SET(v, "two_sided", stuff_doc_true(m, true));
    if (s->sheer > 0.) SET(v, "opacity", real(m, 1. - s->sheer));
    if (s->power.is || s->glow.is) SET(v, "emissive_strength", real(m, s->power.is ? s->power.v : 1.));
    if (s->live.is) SET(v, "live", living(m, &s->live.v));
    if (s->cut.is) SET(v, "cutoff", real(m, s->cut.v));
    SET(v, "shading", stuff_doc_text(m, s->sheer > 0. ? "sheer" : s->glass > 0. ? "glass" : s->through > 0. ? "foliage" : s->soft > 0. ? "subsurface" : s->coat > 0. && !s->strips ? "clear_coat" : s->sheen > 0. ? "cloth" : "lit"));
    if (s->soft > 0.) SET(v, "scatter_cm", real(m, s->soft * 100.));
    if (s->soft_on.is) SET(v, "scatter_on_tile", stuff_doc_whole(m, s->soft_on.v));
    if (s->through > 0.) SET(v, "through", real(m, s->through));
    if (s->other.is) SET(v, "other_color", color3(m, s->other.v));
    if (s->coat > 0. && !s->strips) SET(v, "coat", reals(m, (double[]){r4(s->coat), r4(s->coat_rough.is ? s->coat_rough.v : 0.04)}, 2));
    if (s->sheen > 0.) SET(v, "sheen", real(m, s->sheen));
    if (s->glass > 0.) SET(v, "ior", stuff_doc_real(m, s->ior.is ? s->ior.v : 1.5));
    if (s->bands) SET(v, "bands", stuff_doc_whole(m, s->bands));
    if (s->ink) SET(v, "shading", stuff_doc_text(m, "ink"));
    if (s->crisp) SET(v, "crisp", stuff_doc_true(m, true));
    return v;
}
bool stuff_is_said(const Doc *mat) { return object(path2(mat, "extras", "relay")); }
/// src/groom/pelt.rs, `is_pelt`: a coat's layers are coloured by their points alone.
static bool pelt(const Doc *mat) { return object(stuff_doc_get(path2(mat, "extras", "relay"), "fur")); }
/// A crowd's (c/folk): its picture is light, and its points have the colours.
static bool tinted(const Doc *mat) { return stuff_doc_is(stuff_doc_get(path2(mat, "extras", "relay"), "tint"), JSON_TRUE); }
static Doc *or_none(Mem *m, const Doc *d) { return d ? stuff_doc_copy(m, d) : stuff_doc_none(m); }

Doc *stuff_over(Mem *m, Doc *said, Doc *painted) {
    if (!stuff_is_said(said)) return painted;
    Doc *out = stuff_doc_copy(m, said);
    const Doc *there = stuff_doc_at(path2(said, "pbrMetallicRoughness", "baseColorFactor"), 3);
    // Hair is no metal, and says in that channel which hair is which.
    bool hair = object(stuff_doc_get(path2(said, "extras", "relay"), "hair"));
    if (object(painted)) for (size_t i = 0; i < painted->of.n; i++) {
        const DocPart *p = &AT(painted->of, i);
        size_t cap = 0;
        char *key = mem_grow(m, NULL, &cap, p->len + 1, 1);
        copy(key, p->key, p->len);
        if (!strcmp(key, "extras") && object(p->is) && object(stuff_doc_get(out, "extras"))) {
            // Each says its own: this one how light goes through it, that one its fine tiles.
            for (size_t k = 0; k < p->is->of.n; k++) {
                const DocPart *q = &AT(p->is->of, k);
                size_t c2 = 0;
                char *in = mem_grow(m, NULL, &c2, q->len + 1, 1);
                copy(in, q->key, q->len);
                SET(stuff_doc_get(out, "extras"), in, stuff_doc_copy(m, q->is));
            }
            continue;
        }
        // The same of what light goes through: how much of it is said, and where it is painted.
        const Doc *see = path2(p->is, "KHR_materials_transmission", "transmissionTexture");
        if (!strcmp(key, "extensions") && object(see) && object(stuff_doc_get(out, "extensions"))) { SET(stuff_doc_in(m, stuff_doc_get(out, "extensions"), "KHR_materials_transmission"), "transmissionTexture", stuff_doc_copy(m, see)); continue; }
        SET(out, key, stuff_doc_copy(m, p->is));
    }
    double a;
    if (stuff_doc_f64(there, &a) && a < 1.) {
        Doc *four = reals(m, (double[]){1., 1., 1.}, 3);
        stuff_doc_add(m, four, stuff_doc_copy(m, there));
        SET(stuff_doc_in(m, out, "pbrMetallicRoughness"), "baseColorFactor", four);
        // A picture with alpha says that it is cut out. What is seen through fades by it.
        SET(out, "alphaMode", stuff_doc_text(m, "BLEND"));
    }
    if (pelt(said)) {
        SET(out, "doubleSided", or_none(m, stuff_doc_get(said, "doubleSided")));
        SET(stuff_doc_in(m, out, "pbrMetallicRoughness"), "baseColorFactor", or_none(m, path2(said, "pbrMetallicRoughness", "baseColorFactor")));
    }
    if (hair) SET(stuff_doc_in(m, out, "pbrMetallicRoughness"), "metallicFactor", stuff_doc_real(m, 0.));
    return out;
}

// ---- a whole file
static Doc *list_of(Mem *m, Doc *d, const char *key) { Doc *l = stuff_doc_get(d, key); if (stuff_doc_is(l, JSON_LIST)) return l; l = stuff_doc_list(m); SET(d, key, l); return l; }
static bool named(const Doc *mat, Text name) { const Doc *n = stuff_doc_get(mat, "name"); return stuff_doc_is(n, JSON_TEXT) && n->n == name.n && (!name.n || !memcmp(n->text, name.p, name.n)); }
static const RStuff *stuff_of(const RStuffs *of, const Doc *mat) { for (size_t i = 0; i < of->n; i++) if (named(mat, AT(*of, i).name)) return &AT(*of, i); return NULL; }

static Doc *picture(Mem *m, Doc *file, const Bytes *png, size_t had, Bytes *more, Text name, const char *end) {
    Doc *views = list_of(m, file, "bufferViews"), *images = list_of(m, file, "images"), *textures = list_of(m, file, "textures");
    Doc *view = one(m, "buffer", stuff_doc_whole(m, 0));
    SET(view, "byteOffset", stuff_doc_whole(m, had + more->n));
    SET(view, "byteLength", stuff_doc_whole(m, png->n));
    stuff_doc_add(m, views, view);
    const size_t had_ = more->n;
    SIZED(m, *more, had_ + png->n);
    copy(more->p + had_, png->p, png->n);
    while (more->n % 4) PUSH(m, *more, 0);
    Bytes full = {0};
    Text bare = stuff_bare(name);
    bytes_put(m, &full, "T_", 2);
    bytes_put(m, &full, bare.p, bare.n);
    bytes_put(m, &full, "_", 1);
    bytes_put(m, &full, end, strlen(end));
    Doc *image = one(m, "mimeType", stuff_doc_text(m, "image/png"));
    SET(image, "name", stuff_doc_word(m, (const char *)full.p, full.n));
    SET(image, "bufferView", stuff_doc_whole(m, views->of.n - 1));
    stuff_doc_add(m, images, image);
    stuff_doc_add(m, textures, one(m, "source", stuff_doc_whole(m, images->of.n - 1)));
    return one(m, "index", stuff_doc_whole(m, textures->of.n - 1));
}
/// Lays the pictures of their leaves on the materials that have some and are not painted: put after what the file holds, `had` bytes.
static void leafed(Mem *m, Doc *file, const RStuffs *of, const StuffHelp *h, size_t had, Bytes *more) {
    const Doc *mats = stuff_doc_get(file, "materials");
    if (!stuff_doc_is(mats, JSON_LIST)) return;
    for (size_t i = 0; i < mats->of.n; i++) {
        Doc *mat = AT(mats->of, i).is;
        const RStuff *s = stuff_of(of, mat);
        if (!s || (!s->leaf.is && !s->combed) || pictured(mat)) continue;
        StuffPlain c = stuff_guess(s, h);
        if (s->combed) {
            const CombDraw d = comb_drawn(s->combed);
            CombPictures own;
            comb_draw(m, &d, 1, &own);
            Doc *p = one(m, "baseColorTexture", picture(m, file, &own.color, had, more, s->name, "BC"));
            SET(p, "metallicRoughnessTexture", picture(m, file, &own.orm, had, more, s->name, "ORM"));
            SET(p, "metallicFactor", stuff_doc_real(m, 0.));
            SET(p, "roughnessFactor", real(m, c.rough));
            SET(mat, "pbrMetallicRoughness", p);
            SET(mat, "normalTexture", picture(m, file, &own.way, had, more, s->name, "N"));
            continue;
        }
        Bytes made[2] = {{0}, {0}};
        leaf_pictures(m, (Leafage)s->leaf.v, c.color, s->other.is ? s->other.v : c.color, made);
        Doc *color = picture(m, file, &made[0], had, more, s->name, "BC");
        Doc *way = picture(m, file, &made[1], had, more, s->name, "N");
        Doc *p = one(m, "baseColorTexture", color);
        SET(p, "metallicFactor", stuff_doc_real(m, 0.));
        SET(p, "roughnessFactor", real(m, c.rough));
        SET(mat, "pbrMetallicRoughness", p);
        SET(mat, "normalTexture", way);
    }
    if (!more->n) return;
    Doc *buffer = stuff_doc_at(stuff_doc_get(file, "buffers"), 0);
    if (!buffer) give_up("a file of ours without a buffer");
    SET(buffer, "byteLength", stuff_doc_whole(m, had + more->n));
}

typedef struct { uint64_t color; size_t first; } Two;
LIST(Two, Twos);
void stuff_uncoloured(Mem *m, Doc *file, Doc *accessors, Doc *views) {
    static const char *const MARKS[] = {"TEXCOORD_1", "TEXCOORD_2"};
    Twos twos = {0};
    const Doc *mats = stuff_doc_get(file, "materials"), *meshes = stuff_doc_in(m, file, "meshes");
    if (!stuff_doc_is(meshes, JSON_LIST)) return;
    for (size_t i = 0; i < meshes->of.n; i++) {
        const Doc *all = stuff_doc_in(m, AT(meshes->of, i).is, "primitives");
        for (size_t k = 0; stuff_doc_is(all, JSON_LIST) && k < all->of.n; k++) {
            Doc *p = AT(all->of, k).is;
            uint64_t mat, color;
            if (!stuff_doc_u64(stuff_doc_get(p, "material"), &mat)) continue;
            const Doc *x = stuff_doc_at(mats, mat);
            if (!stuff_is_said(x) || pelt(x) || tinted(x)) continue;
            Doc *a = stuff_doc_in(m, p, "attributes");
            const Doc *had = stuff_doc_take(a, "COLOR_0");              // nothing where it is no object
            if (!stuff_doc_u64(had, &color) || !stuff_doc_is(stuff_doc_get(path2(x, "extras", "relay"), "marks"), JSON_TRUE)) continue;
            size_t t = 0;
            while (t < twos.n && AT(twos, t).color != color) t++;
            if (t == twos.n) {
                const Doc *of = stuff_doc_at(accessors, color);
                uint64_t view = 0, from = 0;
                stuff_doc_u64(stuff_doc_get(of, "bufferView"), &view);
                stuff_doc_u64(stuff_doc_get(of, "byteOffset"), &from);
                Doc *v = stuff_doc_at(views, view);
                if (!of || !v) give_up("a file of ours whose colours are nowhere");
                SET(v, "byteStride", stuff_doc_whole(m, 4));
                // Within a view each value of a point begins at a multiple of four (glTF 2.0, 3.6.2.4): the second two have a view of their own over the same bytes.
                uint64_t at = 0, long_ = 0;
                stuff_doc_u64(stuff_doc_get(v, "byteOffset"), &at);
                stuff_doc_u64(stuff_doc_get(v, "byteLength"), &long_);
                Doc *second = stuff_doc_copy(m, v);
                SET(second, "byteOffset", stuff_doc_whole(m, at + 2));
                SET(second, "byteLength", stuff_doc_whole(m, long_ > 2 ? long_ - 2 : 0));
                stuff_doc_add(m, views, second);
                size_t first = accessors->of.n;
                for (int j = 0; j < 2; j++) {
                    Doc *two = stuff_doc_copy(m, of);
                    SET(two, "type", stuff_doc_text(m, "VEC2"));
                    if (j) SET(two, "bufferView", stuff_doc_whole(m, views->of.n - 1));
                    stuff_doc_add(m, accessors, two);
                }
                PUSH(m, twos, ((Two){color, first}));
            }
            for (size_t j = 0; j < 2; j++) SET(a, MARKS[j], stuff_doc_whole(m, AT(twos, t).first + j));
        }
    }
}

static void unsaid(Doc *d, unsigned deep) {
    if (!object(d) || deep > 20) return;
    size_t to = 0;
    for (size_t i = 0; i < d->of.n; i++) {
        const DocPart p = AT(d->of, i);
        if (p.is->kind == JSON_NULL) continue;
        if (p.len != 6 || memcmp(p.key, "extras", 6)) unsaid(p.is, deep + 1);
        AT(d->of, to) = p;
        to++;
    }
    d->of.n = to;
}
void stuff_unsaid(Doc *file) {
    Doc *mats = stuff_doc_get(file, "materials");
    for (size_t i = 0; stuff_doc_is(mats, JSON_LIST) && i < mats->of.n; i++) unsaid(AT(mats->of, i).is, 0);
}

static bool there_is(const RTexts *of, Text t) { for (size_t i = 0; i < of->n; i++) if (recipe_alike(AT(*of, i), t)) return true; return false; }
void stuff_listed(Mem *m, Doc *file) {
    RTexts all = {0};
    const Doc *there = stuff_doc_get(file, "extensionsUsed"), *mats = stuff_doc_get(file, "materials");
    for (size_t i = 0; stuff_doc_is(there, JSON_LIST) && i < there->of.n; i++) { const Doc *w = AT(there->of, i).is; if (w->kind == JSON_TEXT) PUSH(m, all, ((Text){w->text, w->n})); }
    size_t had = all.n;
    for (size_t i = 0; stuff_doc_is(mats, JSON_LIST) && i < mats->of.n; i++) {
        const Doc *x = AT(mats->of, i).is;
        const Doc *in[] = {x, path2(x, "pbrMetallicRoughness", "baseColorTexture"), path2(x, "pbrMetallicRoughness", "metallicRoughnessTexture"), stuff_doc_get(x, "normalTexture"), stuff_doc_get(x, "occlusionTexture"), stuff_doc_get(x, "emissiveTexture")};
        for (size_t k = 0; k < 6; k++) {
            const Doc *e = stuff_doc_get(SPOT(in, k), "extensions");
            for (size_t j = 0; object(e) && j < e->of.n; j++) { Text t = {AT(e->of, j).key, AT(e->of, j).len}; if (!there_is(&all, t)) PUSH(m, all, t); }
        }
    }
    if (all.n <= had) return;
    Doc *l = stuff_doc_list(m);
    for (size_t i = 0; i < all.n; i++) stuff_doc_add(m, l, stuff_doc_word(m, AT(all, i).p, AT(all, i).n));
    SET(file, "extensionsUsed", l);
}

/// Pictures of hard pixels say so, for whoever reads the file: one sampler, for each picture such a material has.
static void crisped(Mem *m, Doc *file, const RStuffs *of) {
    const Doc *mats = stuff_doc_get(file, "materials"), *textures = stuff_doc_get(file, "textures");
    uint64_t sampler = UINT64_MAX;
    for (size_t i = 0; stuff_doc_is(mats, JSON_LIST) && i < mats->of.n; i++) {
        const Doc *x = AT(mats->of, i).is;
        const RStuff *s = stuff_of(of, x);
        if (!s || !s->crisp) continue;
        const Doc *in[] = {path2(x, "pbrMetallicRoughness", "baseColorTexture"), path2(x, "pbrMetallicRoughness", "metallicRoughnessTexture"), stuff_doc_get(x, "emissiveTexture")};
        for (size_t k = 0; k < 3; k++) {
            uint64_t at;
            Doc *t = object(SPOT(in, k)) && stuff_doc_u64(stuff_doc_get(in[k], "index"), &at) ? stuff_doc_at(textures, at) : NULL;
            if (!t) continue;
            if (sampler == UINT64_MAX) {
                Doc *all = list_of(m, file, "samplers"), *hard = one(m, "magFilter", stuff_doc_whole(m, 9728));
                SET(hard, "minFilter", stuff_doc_whole(m, 9984));
                sampler = all->of.n;
                stuff_doc_add(m, all, hard);
            }
            SET(t, "sampler", stuff_doc_whole(m, sampler));
        }
    }
}

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
void stuff_dressed(Mem *m, const uint8_t *glb, size_t n, const RStuffs *of, const StuffHelp *h, Bytes *out) {
    *out = (Bytes){0};
    Json read;
    JsonWrong wrong;
    size_t end = n < 20 ? 0 : 20 + (size_t)u32(glb + 12);
    if (!of->n || n < 20 || end > n || !json_read(m, glb + 20, end - 20, &read, &wrong)) { bytes_put(m, out, glb, n); return; }
    Doc *file = stuff_doc(m, &read);
    Bytes more = {0};
    leafed(m, file, of, h, n - (end + 8 < n ? end + 8 : n), &more);
    const Doc *mats = stuff_doc_get(file, "materials");
    bool said = false;
    for (size_t i = 0; stuff_doc_is(mats, JSON_LIST) && i < mats->of.n; i++) {
        const RStuff *s = stuff_of(of, AT(mats->of, i).is);
        if (!s) continue;
        stuff_onto(m, s, h, AT(mats->of, i).is);
        said = true;
    }
    if (!said) { bytes_put(m, out, glb, n); return; }
    Doc *accessors = list_of(m, file, "accessors"), *views = list_of(m, file, "bufferViews");
    stuff_uncoloured(m, file, accessors, views);
    stuff_listed(m, file);
    stuff_unsaid(file);
    crisped(m, file, of);
    JsonOut text = json_out(m, false);
    stuff_doc_put(&text, file);
    while (text.to.n % 4) PUSH(m, text.to, ' ');
    bytes_put(m, out, glb, 8);
    bytes_u32(m, out, (uint32_t)(20 + text.to.n + n - end + more.n));
    bytes_u32(m, out, (uint32_t)text.to.n);
    bytes_put(m, out, "JSON", 4);
    bytes_put(m, out, text.to.p, text.to.n);
    size_t bin = out->n;
    bytes_put(m, out, glb + end, n - end);
    if (!more.n) return;
    if (n - end < 8) give_up("a file of ours without a body");
    bytes_put(m, out, more.p, more.n);
    uint32_t long_ = (uint32_t)(out->n - bin - 8);
    for (size_t i = 0; i < 4; i++) AT(*out, bin + i) = (uint8_t)(long_ >> 8 * i);
}
