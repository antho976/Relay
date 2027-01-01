// What `spec` answers, topic by topic, and the tools as MCP lists them: src/spec.rs, start.rs and the `tools` of mcp.rs, whose texts
// tests/c_told.rs writes into this folder and holds against the Rust. In a file of its own: nothing else is read again when they are.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "skin_of/skin_of.h"
#include "told/told.h"
#include "tree/tree.h"

static const char core_[] = {
#embed "core.txt"
};
static const char start_[] = {
#embed "start.txt"
};
static const char person_[] = {
#embed "person.txt"
};
static const char solids_[] = {
#embed "solids.txt"
};
static const char modelling_[] = {
#embed "modelling.txt"
};
static const char generators_[] = {
#embed "generators.txt"
};
static const char sculpt_[] = {
#embed "sculpt.txt"
};
static const char brushes_[] = {
#embed "brushes.txt"
};
static const char clay_[] = {
#embed "clay.txt"
};
static const char forms_[] = {
#embed "forms.txt"
};
static const char figures_[] = {
#embed "figures.txt"
};
static const char beasts_[] = {
#embed "beasts.txt"
};
static const char ways_[] = {
#embed "ways.txt"
};
static const char birds_[] = {
#embed "birds.txt"
};
static const char hair_[] = {
#embed "hair.txt"
};
static const char armour_[] = {
#embed "armour.txt"
};
static const char show_[] = {
#embed "show.txt"
};
static const char clips_[] = {
#embed "clips.txt"
};
static const char bones_[] = {
#embed "bones.txt"
};
static const char bought_[] = {
#embed "bought.txt"
};
static const char acting_[] = {
#embed "acting.txt"
};
static const char moves_[] = {
#embed "moves.txt"
};
static const char moving_[] = {
#embed "moving.txt"
};
static const char checks_[] = {
#embed "checks.txt"
};
static const char textures_[] = {
#embed "textures.txt"
};
static const char coats_[] = {
#embed "coats.txt"
};
static const char cloth_[] = {
#embed "cloth.txt"
};
static const char sewing_[] = {
#embed "sewing.txt"
};
static const char physics_[] = {
#embed "physics.txt"
};
static const char weapons_[] = {
#embed "weapons.txt"
};
static const char vehicles_[] = {
#embed "vehicles.txt"
};
static const char eyes_[] = {
#embed "eyes.txt"
};
static const char forge_[] = {
#embed "forge.txt"
};
static const char keys_[] = {
#embed "keys.txt"
};
static const char comb_[] = {
#embed "comb.txt"
};
static const char rooms_[] = {
#embed "rooms.txt"
};
static const char look_[] = {
#embed "look.txt"
};
static const char adopt_[] = {
#embed "adopt.txt"
};
static const char settle_[] = {
#embed "settle.txt"
};
static const char layout_[] = {
#embed "layout.txt"
};
static const char render_[] = {
#embed "render.txt"
};
static const char review_[] = {
#embed "review.txt"
};
static const char materials_[] = {
#embed "materials.txt"
};
static const char covers_[] = {
#embed "covers.txt"
};
static const char painting_[] = {
#embed "painting.txt"
};
static const char decals_[] = {
#embed "decals.txt"
};
static const char water_[] = {
#embed "water.txt"
};
static const char stages_[] = {
#embed "stages.txt"
};
static const char open_[] = {
#embed "open.txt"
};
static const char python_[] = {
#embed "python.txt"
};
static const char places_[] = {
#embed "places.txt"
};
static const char sky_[] = {
#embed "sky.txt"
};
static const char atmosphere_[] = {
#embed "atmosphere.txt"
};
static const char sets_[] = {
#embed "sets.txt"
};
static const char far_[] = {
#embed "far.txt"
};
static const char effects_[] = {
#embed "effects.txt"
};
static const char ready_[] = {
#embed "ready.txt"
};
static const char fine_[] = {
#embed "fine.txt"
};
static const char small_[] = {
#embed "small.txt"
};
static const char heaps_[] = {
#embed "heaps.txt"
};
static const char perf_[] = {
#embed "perf.txt"
};
static const char photo_[] = {
#embed "photo.txt"
};
static const char looks_[] = {
#embed "looks.txt"
};
static const char edit_[] = {
#embed "edit.txt"
};
static const char topics_[] = {
#embed "topics.txt"
};
static const char usage_[] = {
#embed "usage.txt"
};
static const char tools_[] = {
#embed "tools.json"
};

/// By every name each is asked for with.
static const struct { const char *name; Text text; } ALL[] = {
    {"", {start_, sizeof start_}}, {"start", {start_, sizeof start_}}, {"own", {start_, sizeof start_}}, {"own code", {start_, sizeof start_}}, {"code", {start_, sizeof start_}}, {"mesh", {start_, sizeof start_}}, {"glb", {start_, sizeof start_}}, {"view", {start_, sizeof start_}},
    {"core", {core_, sizeof core_}}, {"recipe", {core_, sizeof core_}}, {"recipes", {core_, sizeof core_}}, {"starlark", {core_, sizeof core_}},
    {"person", {person_, sizeof person_}}, {"first", {person_, sizeof person_}},
    {"solids", {solids_, sizeof solids_}}, {"solid", {solids_, sizeof solids_}},
    {"modelling", {modelling_, sizeof modelling_}}, {"modeling", {modelling_, sizeof modelling_}}, {"model", {modelling_, sizeof modelling_}},
    {"generators", {generators_, sizeof generators_}}, {"generator", {generators_, sizeof generators_}}, {"world", {generators_, sizeof generators_}},
    {"edit", {edit_, sizeof edit_}}, {"edges", {edit_, sizeof edit_}}, {"edge", {edit_, sizeof edit_}}, {"face", {edit_, sizeof edit_}}, {"extrude", {edit_, sizeof edit_}}, {"blender", {edit_, sizeof edit_}},
    {"sculpt", {sculpt_, sizeof sculpt_}}, {"sculpting", {sculpt_, sizeof sculpt_}}, {"brushes", {brushes_, sizeof brushes_}}, {"brush", {brushes_, sizeof brushes_}}, {"carving", {brushes_, sizeof brushes_}},
    {"photo", {photo_, sizeof photo_}}, {"photos", {photo_, sizeof photo_}}, {"photograph", {photo_, sizeof photo_}}, {"photographs", {photo_, sizeof photo_}},
    {"clay", {clay_, sizeof clay_}}, {"statue", {clay_, sizeof clay_}}, {"carving", {clay_, sizeof clay_}},
    {"forms", {forms_, sizeof forms_}}, {"form", {forms_, sizeof forms_}}, {"anatomy", {forms_, sizeof forms_}}, {"animals", {forms_, sizeof forms_}}, {"animal", {forms_, sizeof forms_}}, {"skull", {forms_, sizeof forms_}},
    {"figures", {figures_, sizeof figures_}}, {"figure", {figures_, sizeof figures_}},
    {"rust", {coats_, sizeof coats_}}, {"rusty", {coats_, sizeof coats_}}, {"rusted", {coats_, sizeof coats_}}, {"peeling", {coats_, sizeof coats_}}, {"chipped", {coats_, sizeof coats_}},
    {"beasts", {beasts_, sizeof beasts_}}, {"beast", {beasts_, sizeof beasts_}}, {"horse", {beasts_, sizeof beasts_}}, {"wolf", {beasts_, sizeof beasts_}}, {"dog", {beasts_, sizeof beasts_}}, {"cat", {beasts_, sizeof beasts_}}, {"dragon", {beasts_, sizeof beasts_}}, {"saddle", {beasts_, sizeof beasts_}}, {"mount", {beasts_, sizeof beasts_}}, {"quadruped", {beasts_, sizeof beasts_}},
    {"birds", {birds_, sizeof birds_}}, {"bird", {birds_, sizeof birds_}}, {"feathers", {birds_, sizeof birds_}}, {"wings", {birds_, sizeof birds_}},
    {"hair", {hair_, sizeof hair_}}, {"fur", {hair_, sizeof hair_}}, {"beard", {hair_, sizeof hair_}}, {"groom", {hair_, sizeof hair_}},
    {"armour", {armour_, sizeof armour_}}, {"armor", {armour_, sizeof armour_}}, {"plates", {armour_, sizeof armour_}}, {"ornament", {armour_, sizeof armour_}},
    {"show", {show_, sizeof show_}}, {"viewport", {show_, sizeof show_}},
    {"clips", {clips_, sizeof clips_}}, {"clip", {clips_, sizeof clips_}}, {"animation", {clips_, sizeof clips_}},
    {"bones", {bones_, sizeof bones_}}, {"rig", {bones_, sizeof bones_}}, {"bone", {bones_, sizeof bones_}}, {"weights", {bones_, sizeof bones_}}, {"skinning", {bones_, sizeof bones_}},
    {"bought", {bought_, sizeof bought_}}, {"retarget", {bought_, sizeof bought_}}, {"mixamo", {bought_, sizeof bought_}}, {"metahuman", {bought_, sizeof bought_}}, {"mannequin", {bought_, sizeof bought_}}, {"vrm", {bought_, sizeof bought_}},
    {"acting", {acting_, sizeof acting_}}, {"act", {acting_, sizeof acting_}},
    {"moves", {moves_, sizeof moves_}}, {"moveset", {moves_, sizeof moves_}}, {"wield", {moves_, sizeof moves_}}, {"first person", {moves_, sizeof moves_}},
    {"moving", {moving_, sizeof moving_}}, {"move", {moving_, sizeof moving_}}, {"climbing", {moving_, sizeof moving_}}, {"swimming", {moving_, sizeof moving_}}, {"flying", {moving_, sizeof moving_}}, {"stairs", {moving_, sizeof moving_}},
    {"keys", {keys_, sizeof keys_}}, {"animating", {keys_, sizeof keys_}}, {"posing", {keys_, sizeof keys_}}, {"gait", {keys_, sizeof keys_}},
    {"checks", {checks_, sizeof checks_}},
    {"textures", {textures_, sizeof textures_}},
    {"coats", {coats_, sizeof coats_}}, {"coat", {coats_, sizeof coats_}}, {"paint", {coats_, sizeof coats_}}, {"painted", {coats_, sizeof coats_}}, {"peeled", {coats_, sizeof coats_}}, {"flaking", {coats_, sizeof coats_}}, {"chips", {coats_, sizeof coats_}}, {"streaks", {coats_, sizeof coats_}}, {"streak", {coats_, sizeof coats_}}, {"runs", {coats_, sizeof coats_}}, {"stains", {coats_, sizeof coats_}}, {"enamel", {coats_, sizeof coats_}}, {"worn paint", {coats_, sizeof coats_}}, {"weathered", {coats_, sizeof coats_}},
    {"cloth", {cloth_, sizeof cloth_}},
    {"settle", {settle_, sizeof settle_}}, {"settled", {settle_, sizeof settle_}}, {"taut", {settle_, sizeof settle_}}, {"rays", {settle_, sizeof settle_}},
    {"sewing", {sewing_, sizeof sewing_}}, {"dressmaking", {sewing_, sizeof sewing_}}, {"pleats", {sewing_, sizeof sewing_}}, {"ruffles", {sewing_, sizeof sewing_}},
    {"physics", {physics_, sizeof physics_}},
    {"weapons", {weapons_, sizeof weapons_}}, {"weapon", {weapons_, sizeof weapons_}}, {"swords", {weapons_, sizeof weapons_}}, {"sword", {weapons_, sizeof weapons_}}, {"scabbard", {weapons_, sizeof weapons_}}, {"axe", {weapons_, sizeof weapons_}}, {"mace", {weapons_, sizeof weapons_}}, {"hammer", {weapons_, sizeof weapons_}}, {"spear", {weapons_, sizeof weapons_}}, {"halberd", {weapons_, sizeof weapons_}}, {"dagger", {weapons_, sizeof weapons_}}, {"bow", {weapons_, sizeof weapons_}}, {"arrow", {weapons_, sizeof weapons_}}, {"crossbow", {weapons_, sizeof weapons_}}, {"staff", {weapons_, sizeof weapons_}}, {"shield", {weapons_, sizeof weapons_}},
    {"vehicles", {vehicles_, sizeof vehicles_}}, {"vehicle", {vehicles_, sizeof vehicles_}}, {"cars", {vehicles_, sizeof vehicles_}}, {"ships", {vehicles_, sizeof vehicles_}},
    {"eyes", {eyes_, sizeof eyes_}}, {"eye", {eyes_, sizeof eyes_}}, {"rolling", {vehicles_, sizeof vehicles_}}, {"rails", {vehicles_, sizeof vehicles_}}, {"trains", {vehicles_, sizeof vehicles_}}, {"tanks", {vehicles_, sizeof vehicles_}},
    {"forge", {forge_, sizeof forge_}}, {"hinge", {forge_, sizeof forge_}}, {"fasten", {forge_, sizeof forge_}}, {"rivets", {forge_, sizeof forge_}}, {"fittings", {forge_, sizeof forge_}},
    {"guns", {weapons_, sizeof weapons_}}, {"gun", {weapons_, sizeof weapons_}}, {"firearms", {weapons_, sizeof weapons_}},
    {"fish", {birds_, sizeof birds_}}, {"shark", {birds_, sizeof birds_}}, {"whale", {birds_, sizeof birds_}}, {"octopus", {birds_, sizeof birds_}}, {"jellyfish", {birds_, sizeof birds_}}, {"shoal", {birds_, sizeof birds_}}, {"sea", {birds_, sizeof birds_}},
    {"insects", {birds_, sizeof birds_}}, {"insect", {birds_, sizeof birds_}}, {"spider", {birds_, sizeof birds_}}, {"crab", {birds_, sizeof birds_}}, {"scorpion", {birds_, sizeof birds_}}, {"beetle", {birds_, sizeof birds_}},
    {"robots", {vehicles_, sizeof vehicles_}}, {"robot", {vehicles_, sizeof vehicles_}}, {"drone", {vehicles_, sizeof vehicles_}}, {"mech", {vehicles_, sizeof vehicles_}},
    {"serpents", {birds_, sizeof birds_}}, {"serpent", {birds_, sizeof birds_}}, {"snake", {birds_, sizeof birds_}}, {"snakes", {birds_, sizeof birds_}}, {"worm", {birds_, sizeof birds_}}, {"tentacle", {birds_, sizeof birds_}}, {"tentacles", {birds_, sizeof birds_}}, {"slime", {birds_, sizeof birds_}}, {"kraken", {birds_, sizeof birds_}}, {"tail", {birds_, sizeof birds_}},
    {"caves", {rooms_, sizeof rooms_}}, {"cave", {rooms_, sizeof rooms_}}, {"mine", {rooms_, sizeof rooms_}}, {"tunnel", {rooms_, sizeof rooms_}}, {"dungeon", {rooms_, sizeof rooms_}}, {"walk", {rooms_, sizeof rooms_}},
    {"rooms", {rooms_, sizeof rooms_}}, {"room", {rooms_, sizeof rooms_}}, {"furniture", {rooms_, sizeof rooms_}}, {"chair", {rooms_, sizeof rooms_}}, {"table", {rooms_, sizeof rooms_}}, {"interior", {rooms_, sizeof rooms_}},
    {"comb", {comb_, sizeof comb_}}, {"rug", {comb_, sizeof comb_}}, {"carpet", {comb_, sizeof comb_}}, {"brush", {comb_, sizeof comb_}}, {"braid", {comb_, sizeof comb_}}, {"mane", {comb_, sizeof comb_}}, {"bristles", {comb_, sizeof comb_}}, {"fringe", {comb_, sizeof comb_}},
    {"goods", {rooms_, sizeof rooms_}}, {"food", {rooms_, sizeof rooms_}}, {"shop", {rooms_, sizeof rooms_}}, {"labels", {rooms_, sizeof rooms_}},
    {"look", {look_, sizeof look_}}, {"adopt", {adopt_, sizeof adopt_}}, {"adopted", {adopt_, sizeof adopt_}}, {"scan", {adopt_, sizeof adopt_}},
    {"crowds", {rooms_, sizeof rooms_}}, {"crowd", {rooms_, sizeof rooms_}}, {"folk", {rooms_, sizeof rooms_}}, {"army", {rooms_, sizeof rooms_}},
    {"layout", {layout_, sizeof layout_}},
    {"render", {render_, sizeof render_}},
    {"review", {review_, sizeof review_}},
    {"materials", {materials_, sizeof materials_}}, {"material", {materials_, sizeof materials_}}, 
    {"looks", {looks_, sizeof looks_}}, {"look", {looks_, sizeof looks_}}, {"style", {looks_, sizeof looks_}}, {"lowpoly", {looks_, sizeof looks_}}, {"toon", {looks_, sizeof looks_}}, {"voxel", {looks_, sizeof looks_}},
    {"covers", {covers_, sizeof covers_}}, {"cover", {covers_, sizeof covers_}},
    {"painting", {painting_, sizeof painting_}}, {"strokes", {painting_, sizeof painting_}}, {"stroke", {painting_, sizeof painting_}}, {"brush", {painting_, sizeof painting_}}, {"dabs", {painting_, sizeof painting_}}, {"gradient", {painting_, sizeof painting_}}, {"stencil", {painting_, sizeof painting_}}, {"drips", {painting_, sizeof painting_}}, {"wear", {painting_, sizeof painting_}}, {"layers", {painting_, sizeof painting_}},
    {"decals", {decals_, sizeof decals_}}, {"decal", {decals_, sizeof decals_}}, {"marks", {decals_, sizeof decals_}}, {"blood", {decals_, sizeof decals_}}, {"posters", {decals_, sizeof decals_}}, {"graffiti", {decals_, sizeof decals_}}, {"footprints", {decals_, sizeof decals_}}, {"puddles", {decals_, sizeof decals_}},
    {"water", {water_, sizeof water_}}, {"falls", {water_, sizeof water_}}, {"streams", {water_, sizeof water_}},
    {"open", {open_, sizeof open_}}, {"apart", {open_, sizeof open_}}, {"take", {open_, sizeof open_}}, {"detach", {open_, sizeof open_}}, {"part", {open_, sizeof open_}},
    {"python", {python_, sizeof python_}}, {"own mesh", {python_, sizeof python_}}, {"cords", {python_, sizeof python_}}, {"lashing", {python_, sizeof python_}}, {"my own mesh", {python_, sizeof python_}}, {"my mesh", {python_, sizeof python_}}, {"your own mesh", {python_, sizeof python_}}, {"a mesh of my own", {python_, sizeof python_}}, {"mesh of my own", {python_, sizeof python_}}, {"eyelids", {python_, sizeof python_}}, {"eyelid", {python_, sizeof python_}}, {"eye lids", {python_, sizeof python_}}, {"lids", {python_, sizeof python_}}, {"numpy", {python_, sizeof python_}}, {"bake", {python_, sizeof python_}}, {"baking", {python_, sizeof python_}}, {"unwrap", {python_, sizeof python_}}, {"uv", {python_, sizeof python_}}, {"blend", {python_, sizeof python_}}, {"arrays", {python_, sizeof python_}},
    {"heaps", {heaps_, sizeof heaps_}}, {"heap", {heaps_, sizeof heaps_}}, {"rubble", {heaps_, sizeof heaps_}}, {"debris", {heaps_, sizeof heaps_}}, {"broken", {heaps_, sizeof heaps_}},
    {"stages", {stages_, sizeof stages_}}, {"states", {stages_, sizeof stages_}}, {"damage", {stages_, sizeof stages_}}, {"season", {stages_, sizeof stages_}},
    {"roads", {rooms_, sizeof rooms_}}, {"road", {rooms_, sizeof rooms_}}, {"bridge", {rooms_, sizeof rooms_}}, {"bridges", {rooms_, sizeof rooms_}}, {"town", {rooms_, sizeof rooms_}}, {"towns", {rooms_, sizeof rooms_}}, {"railway", {rooms_, sizeof rooms_}},
    {"kits", {rooms_, sizeof rooms_}}, {"kit", {rooms_, sizeof rooms_}}, {"pieces", {rooms_, sizeof rooms_}}, {"modular", {rooms_, sizeof rooms_}}, {"snap", {rooms_, sizeof rooms_}},
    {"buildings", {rooms_, sizeof rooms_}}, {"building", {rooms_, sizeof rooms_}}, {"ruins", {rooms_, sizeof rooms_}}, {"gothic", {rooms_, sizeof rooms_}},
    {"places", {places_, sizeof places_}}, {"place", {places_, sizeof places_}}, {"scene", {places_, sizeof places_}}, {"scenery", {places_, sizeof places_}},
    {"sky", {sky_, sizeof sky_}}, {"skies", {sky_, sizeof sky_}}, {"air", {sky_, sizeof sky_}}, {"clouds", {sky_, sizeof sky_}},
    {"atmosphere", {atmosphere_, sizeof atmosphere_}}, {"smoke", {atmosphere_, sizeof atmosphere_}}, {"fire", {atmosphere_, sizeof atmosphere_}},
    {"far", {far_, sizeof far_}}, {"impostor", {far_, sizeof far_}}, {"billboard", {far_, sizeof far_}}, {"crowd", {far_, sizeof far_}}, {"hlod", {far_, sizeof far_}},
    {"effects", {effects_, sizeof effects_}}, {"effect", {effects_, sizeof effects_}}, {"orb", {effects_, sizeof effects_}}, {"beam", {effects_, sizeof effects_}}, {"lightning", {effects_, sizeof effects_}},
    {"sets", {sets_, sizeof sets_}}, {"set", {sets_, sizeof sets_}}, {"icons", {sets_, sizeof sets_}}, {"icon", {sets_, sizeof sets_}}, {"sprites", {sets_, sizeof sets_}}, {"sprite", {sets_, sizeof sets_}}, {"tiles", {sets_, sizeof sets_}}, {"portraits", {sets_, sizeof sets_}}, {"cards", {sets_, sizeof sets_}}, {"doll", {sets_, sizeof sets_}}, {"map", {sets_, sizeof sets_}}, {"pixel", {sets_, sizeof sets_}},
    {"perf", {perf_, sizeof perf_}},
    {"fine", {fine_, sizeof fine_}}, {"stitches", {fine_, sizeof fine_}}, {"weave", {fine_, sizeof fine_}},
    {"small", {small_, sizeof small_}},
    {"ready", {ready_, sizeof ready_}}, {"collision", {ready_, sizeof ready_}},
};
static char small(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool letter(char c) { c = small(c); return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }
/// A topic has a first page, down to its line `More: art_spec("clay more"): ..`, and what is behind that line; `more` alone is said where there is none.
static Text page(Text all, bool more) {
    size_t at = 0;
    for (; at < all.n; at++) if ((!at || all.p[at - 1] == '\n') && jot_starts((Text){all.p + at, all.n - at}, "More: art_spec(\"")) break;
    const char *nl = at < all.n ? memchr(all.p + at, '\n', all.n - at) : NULL;
    const size_t end = nl ? (size_t)(nl - all.p) + 1 : all.n;
    return more ? (Text){all.p + end, all.n - end} : (Text){all.p, end};
}
static bool alike(Text a, Text b) { if (a.n != b.n) return false; for (size_t i = 0; i < a.n; i++) if (small(a.p[i]) != small(b.p[i])) return false; return true; }
bool told_topic(Text name, Text *out) {
    const bool more = jot_ends(name, " more");
    if (more) name.n -= 5;
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (alike(jot_t(ALL[i].name), name)) { *out = page(ALL[i].text, more); return out->n; }
    return false;
}
#define GENERAL "Not told of by name; any thing is made by a general way. Hard and made: art_spec(\"solids modelling\"). Grown, soft, carved: clay, sculpt. Begun from an animal, " \
    "a person, a head: forms. From a sheet: cloth. After photographs: photo. Its paint: textures, materials."
const char *told_none(Mem *m) { return jot_fmt(m, GENERAL " Topics: %.*s", (int)sizeof topics_, topics_); }
Text told_topics(void) { return (Text){topics_, sizeof topics_}; }

// ---- a word that is no topic
enum { FOUND_MOST = 12, FOUND_WIDE = 230, FOUND_WORDS = 8, FOUND_BESIDE = 5, WAYS_MOST = 3, ENTRY_WIDE = 2600, TOPICS_MOST = 8 };
typedef struct { const char *topic; const char *owner; Text line; int good; bool shown; } Found;
LIST(Found, Founds);
/// Where `w` is in the line, and how good a place that is: 4 a call of that name, 3 an option, 2 the word, 1 the beginning of one. 0: nowhere.
static int fits(Text line, Text w, size_t *at) {
    int best = 0;
    for (size_t i = 0; i + w.n <= line.n; i++) {
        size_t k = 0;
        while (k < w.n && small(line.p[i + k]) == small(w.p[k])) k++;
        if (k < w.n || (i && letter(w.p[0]) && letter(line.p[i - 1]))) continue;
        const size_t end = i + w.n;
        const char next = end < line.n ? line.p[end] : ' ';
        const int good = next == '(' ? 4 : next == '=' && !(end + 1 < line.n && line.p[end + 1] == '=') ? 3 : letter(next) && letter(w.p[w.n - 1]) ? 1 : 2;
        if (good > best) { best = good; *at = i; }
    }
    return best;
}
static size_t indent(Text line) { size_t n = 0; while (n < line.n && line.p[n] == ' ') n++; return n; }
/// `a.sheet(` of the line that one further in goes on with: what its options are of.
static const char *owner_of(Mem *m, Text above) {
    Text t = jot_trim(above);
    size_t n = 0;
    while (n < t.n && n < 40 && (letter(t.p[n]) || t.p[n] == '.')) n++;
    return n && n < t.n && t.p[n] == '(' ? jot_fmt(m, "%.*s()", (int)n, t.p) : NULL;
}
static void look(Mem *m, const char *topic, Text all, const Text *words, size_t many, Founds *out) {
    Text above = {0};
    bool code = false;
    for (size_t from = 0; from < all.n;) {
        const char *nl = memchr(all.p + from, '\n', all.n - from);
        const Text line = {all.p + from, nl ? (size_t)(nl - all.p) - from : all.n - from};
        from += line.n + 1;
        if (jot_starts(line, "```")) { code = !code; continue; }
        const size_t in = indent(line);
        if (!in) above = line;
        int good = 9;
        size_t at = 0;
        for (size_t k = 0; k < many && good; k++) { size_t here = 0; const int g = fits(line, words[k], &here); if (g < good) { good = g; at = here; } }
        if (!good) continue;
        Text t = {line.p + in, line.n - in};
        at -= at < in ? at : in;
        // A long one: what is round the word, from a gap between two things on.
        const char *before = "", *after = "";
        if (t.n > FOUND_WIDE) {
            size_t a = at > FOUND_WIDE / 3 ? at - FOUND_WIDE / 3 : 0, b;
            while (a && a < at && t.p[a - 1] != ' ') a++;
            b = a + FOUND_WIDE < t.n ? a + FOUND_WIDE : t.n;
            while (b < t.n && b > at + 1 && t.p[b] != ' ') b--;
            if (a) before = ".. ";
            if (b < t.n) after = " ..";
            t = (Text){t.p + a, b - a};
        }
        const char *of = in && !code ? owner_of(m, above) : NULL;
        PUSH(m, *out, ((Found){.topic = topic, .owner = of ? of : "", .line = jot_t(jot_fmt(m, "%s%.*s%s", before, (int)t.n, t.p, after)), .good = 2 * good - code}));
    }
}
/// Words that say nothing of what is asked.
static bool idle(Text w) {
    static const char *const OF[] = {"a", "an", "the", "of", "with", "and", "or", "in", "on", "at", "to", "for", "from", "by", "is", "are", "it", "its", "that", "how", "do", "i", "make", "making", "made", "my", "some", "something", "thing", "into", "full", "like", "want", "need", "one", "very", "over", "all"};
    for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) if (alike(w, jot_t(OF[i]))) return true;
    return false;
}
/// What is asked, word by word; without the idle ones, unless there are no others.
static size_t words_of(Text said, Text *words) {
    for (int keep = 0; keep < 2; keep++) {
        size_t many = 0;
        for (size_t i = 0; i < said.n && many < FOUND_WORDS;) {
            size_t n = 0;
            while (i + n < said.n && said.p[i + n] != ' ' && said.p[i + n] != ',') n++;
            Text w = {said.p + i, n};
            while (w.n > 1 && strchr("?!.:;'\"", w.p[w.n - 1])) w.n--;
            while (w.n > 1 && strchr("'\"", *w.p)) w.p++, w.n--;
            if (w.n && (keep || !idle(w))) words[many++] = w;
            i += n + 1;
        }
        if (many) return many;
    }
    return 0;
}
/// A word of ways.txt is meant: itself, or grown out of it (`curtains`, `tattooed`, `rusty`).
static bool meant(Text key, Text w) {
    if (w.n < key.n || !alike(key, (Text){w.p, key.n})) return false;
    const Text rest = {w.p + key.n, w.n - key.n};
    static const char *const OF[] = {"s", "es", "ed", "d", "y", "ing", "en", "ish", "'s"};
    bool is = !rest.n;
    for (size_t i = 0; i < sizeof OF / sizeof *OF && !is; i++) is = key.n > 2 && alike(rest, jot_t(OF[i]));
    return is;
}
static Text line_at(Text all, size_t from) { const char *nl = memchr(all.p + from, '\n', all.n - from); return (Text){all.p + from, nl ? (size_t)(nl - all.p) - from : all.n - from}; }
/// How a subject is gone about (ways.txt: its words, a colon, the way): the three lines that know most of the words.
static const char *ways_to(Mem *m, const Text *words, size_t many, size_t *lines) {
    const Text all = {ways_, sizeof ways_};
    const char *o = "";
    for (size_t good = many; good && *lines < WAYS_MOST; good = *lines && good > 1 ? 0 : good - 1) for (size_t from = 0; from < all.n && *lines < WAYS_MOST;) {
        const Text line = line_at(all, from);
        from += line.n + 1;
        const size_t end = jot_find(line, ": ");
        if (end == SIZE_MAX) continue;
        size_t has = 0;
        for (size_t k = 0; k < many; k++) for (size_t i = 0; i < end;) {
            size_t n = 0;
            while (i + n < end && line.p[i + n] != ' ') n++;
            const Text key = {line.p + i, n};
            i += n + 1;
            if (meant(key, words[k])) { has++; break; }
        }
        if (has != good) continue;
        size_t first = 0;
        while (first < end && line.p[first] != ' ') first++;
        o = jot_fmt(m, "%sWay (%.*s ..): %.*s\n", o, (int)first, line.p, (int)(line.n - end - 2), line.p + end + 2);
        ++*lines;
    }
    return o;
}
/// All that is told of a call by its whole name, `tex.skin`: its line and what is set in under it.
static const char *entry_of(Mem *m, const char *topic, Text all, Text name) {
    bool code = false;
    for (size_t from = 0; from < all.n;) {
        const Text line = line_at(all, from);
        if (jot_starts(line, "```")) code = !code;
        const size_t in = indent(line);
        size_t end = from + line.n + 1;
        if (!code && line.n > in + name.n && line.p[in + name.n] == '(' && alike((Text){line.p + in, name.n}, name)) {
            while (end < all.n) { const Text next = line_at(all, end); if (!next.n || indent(next) <= in || end + next.n - from > ENTRY_WIDE) break; end += next.n + 1; }
            if (end > all.n) end = all.n;
            const Text t = jot_trim((Text){all.p + from, end - from});
            return jot_fmt(m, "%s: %.*s\n", topic, (int)t.n, t.p);
        }
        from = end;
    }
    return NULL;
}
static bool next_page(size_t *i, int *more, Text *t) {      // of every topic once
    for (; *i < sizeof ALL / sizeof *ALL; ++*i, *more = 0) {
        if (*i && ALL[*i].text.p != ALL[*i - 1].text.p) while (*more < 2) if ((*t = page(ALL[*i].text, (*more)++)).n) return true;
    }
    return false;
}
static void look_all(Mem *m, const Text *words, size_t many, Founds *all) {
    Text t;
    int more = 0;
    for (size_t i = 1; next_page(&i, &more, &t);) look(m, more == 2 ? jot_fmt(m, "%s more", ALL[i].name) : ALL[i].name, t, words, many, all);
}
Text told_lines(Mem *m, Text said) {
    Text words[FOUND_WORDS], t;
    const size_t many = words_of(said, words);
    size_t left = 0, shown = 0, ways = 0;
    if (!many) return (Text){0};
    const char *o = ways_to(m, words, many, &ways);
    if (many == 1 && memchr(words[0].p, '.', words[0].n)) {
        int more = 0;
        for (size_t i = 1; next_page(&i, &more, &t);) { const char *e = entry_of(m, more == 2 ? jot_fmt(m, "%s more", ALL[i].name) : ALL[i].name, t, words[0]); if (e) return jot_t(e); }
    }
    Founds all = {0};
    look_all(m, words, many, &all);
    // `straps` where only `strap` is told: once more without its s.
    if (!all.n && words[many - 1].n >= 4 && small(words[many - 1].p[words[many - 1].n - 1]) == 's') { words[many - 1].n--; look_all(m, words, many, &all); }
    // No line has them all: those of each by itself, unless a way is told.
    const bool apart = !all.n && !ways && many > 1;
    for (size_t k = 0; apart && k < many; k++) if (words[k].n > 2) look_all(m, words + k, 1, &all);
    if (apart && all.n) o = GENERAL "\n";
    const size_t most = ways || apart ? FOUND_BESIDE : FOUND_MOST;
    for (int good = 8; good > (apart ? 2 : 0); good--) for (size_t i = 0; i < all.n && shown < most; i++) if (all.p[i].good == good) { all.p[i].shown = true; shown++; }
    for (size_t i = 0; i < all.n; i++) if (all.p[i].shown) o = jot_fmt(m, "%s%s%s%s: %.*s\n", o, all.p[i].topic, *all.p[i].owner ? ", " : "", all.p[i].owner, (int)all.p[i].line.n, all.p[i].line.p);
    size_t topics = 0;
    for (size_t i = 0; i < all.n && !apart;) {
        size_t n = 0, k = i;
        for (; k < all.n && !strcmp(all.p[k].topic, all.p[i].topic); k++) n += !all.p[k].shown;
        if (n && topics < TOPICS_MOST) o = jot_fmt(m, "%s%s%s %zu", o, topics ? ", " : "More lines: ", all.p[i].topic, n);
        else left += n;
        topics += n > 0;
        i = k;
    }
    if (left) o = jot_fmt(m, "%s, elsewhere %zu", o, left);
    return jot_t(o);
}
Text told_answer(Mem *m, Text said) {
    Text t, words[FOUND_WORDS * 2];
    said = jot_trim(said);
    if (told_topic(said, &t)) return t;
    if (jot_starts(said, "real") && (said.n == 4 || said.p[4] == ' ')) { const char *real = dyed_real(m, (Text){said.p + 4, said.n - 4}); if (real) return jot_t(real); }
    if (jot_ends(said, " more") && told_topic((Text){said.p, said.n - 5}, &t)) return jot_t(jot_fmt(m, "%.*s has one page: all of it", (int)said.n - 5, said.p));
    // Several topics at once, each one time.
    const char *o = "", *no = "";
    size_t many = 0, none = 0;
    for (size_t i = 0; i < said.n;) {
        size_t n = 0;
        while (i + n < said.n && said.p[i + n] != ' ' && said.p[i + n] != ',') n++;
        Text w = {said.p + i, n};
        i += n + 1;
        if (!n) continue;
        if (i + 4 <= said.n && jot_starts((Text){said.p + i, said.n - i}, "more") && (i + 4 == said.n || said.p[i + 4] == ' ' || said.p[i + 4] == ',')) { w.n += 5; i += 5; }
        if (many == FOUND_WORDS * 2) return told_lines(m, said);
        const char *real = alike(w, jot_t("real")) ? dyed_real(m, (Text){0}) : NULL;
        if (real) t = jot_t(real);
        else if (!told_topic(w, &t)) { none++; no = jot_fmt(m, "%s%s%.*s", no, *no ? ", " : "", TREE_T(w)); continue; }
        bool had = false;
        for (size_t k = 0; k < many; k++) had |= words[k].p == t.p;
        if (had) continue;
        words[many++] = t;
        o = jot_fmt(m, "%s%s== %.*s\n%.*s", o, many > 1 ? "\n" : "", (int)w.n, w.p, (int)t.n, t.p);
    }
    // A word that is none among several that are is said, and does not cost their pages; of a few words that name a thing every one is asked.
    // Stuffs by their names, as `real` has them: what they are in numbers first.
    if (none * 3 > many && dyed_all_real(said)) return jot_t(jot_fmt(m, "%s\n%.*s", dyed_real(m, said), TREE_T(told_lines(m, said))));
    if (none * 3 > many) return told_lines(m, said);
    return many ? jot_t(none ? jot_fmt(m, "%s\nNo topic: %s", o, no) : o) : (Text){0};
}
Text told_tools(void) { return (Text){tools_, sizeof tools_}; }
Text told_usage(void) { return (Text){usage_, sizeof usage_}; }
