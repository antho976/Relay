// What `spec` answers, topic by topic, and the tools as MCP lists them: src/spec.rs, start.rs and the `tools` of mcp.rs, whose texts
// tests/c_told.rs writes into this folder and holds against the Rust. In a file of its own: nothing else is read again when they are.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "told/told.h"
#include "tree/tree.h"

static const char core_[] = {
#embed "core.txt"
};
static const char start_[] = {
#embed "start.txt"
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
static const char clay_[] = {
#embed "clay.txt"
};
static const char forms_[] = {
#embed "forms.txt"
};
static const char figures_[] = {
#embed "figures.txt"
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
static const char rolling_[] = {
#embed "rolling.txt"
};
static const char forge_[] = {
#embed "forge.txt"
};
static const char guns_[] = {
#embed "guns.txt"
};
static const char fish_[] = {
#embed "fish.txt"
};
static const char insects_[] = {
#embed "insects.txt"
};
static const char robots_[] = {
#embed "robots.txt"
};
static const char serpents_[] = {
#embed "serpents.txt"
};
static const char goods_[] = {
#embed "goods.txt"
};
static const char caves_[] = {
#embed "caves.txt"
};
static const char rooms_[] = {
#embed "rooms.txt"
};
static const char adopt_[] = {
#embed "adopt.txt"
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
static const char decals_[] = {
#embed "decals.txt"
};
static const char water_[] = {
#embed "water.txt"
};
static const char roads_[] = {
#embed "roads.txt"
};
static const char buildings_[] = {
#embed "buildings.txt"
};
static const char stages_[] = {
#embed "stages.txt"
};
static const char kits_[] = {
#embed "kits.txt"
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
static const char small_[] = {
#embed "small.txt"
};
static const char crowds_[] = {
#embed "crowds.txt"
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
    {"", {core_, sizeof core_}}, {"core", {core_, sizeof core_}},
    {"start", {start_, sizeof start_}}, {"first", {start_, sizeof start_}},
    {"solids", {solids_, sizeof solids_}}, {"solid", {solids_, sizeof solids_}},
    {"modelling", {modelling_, sizeof modelling_}}, {"modeling", {modelling_, sizeof modelling_}}, {"model", {modelling_, sizeof modelling_}},
    {"generators", {generators_, sizeof generators_}}, {"generator", {generators_, sizeof generators_}}, {"world", {generators_, sizeof generators_}},
    {"sculpt", {sculpt_, sizeof sculpt_}}, {"sculpting", {sculpt_, sizeof sculpt_}},
    {"photo", {photo_, sizeof photo_}}, {"photos", {photo_, sizeof photo_}}, {"photograph", {photo_, sizeof photo_}}, {"photographs", {photo_, sizeof photo_}},
    {"clay", {clay_, sizeof clay_}}, {"statue", {clay_, sizeof clay_}}, {"carving", {clay_, sizeof clay_}},
    {"forms", {forms_, sizeof forms_}}, {"form", {forms_, sizeof forms_}}, {"anatomy", {forms_, sizeof forms_}}, {"animals", {forms_, sizeof forms_}}, {"animal", {forms_, sizeof forms_}}, {"skull", {forms_, sizeof forms_}},
    {"figures", {figures_, sizeof figures_}}, {"figure", {figures_, sizeof figures_}},
    {"birds", {birds_, sizeof birds_}}, {"bird", {birds_, sizeof birds_}}, {"feathers", {birds_, sizeof birds_}}, {"wings", {birds_, sizeof birds_}},
    {"hair", {hair_, sizeof hair_}}, {"fur", {hair_, sizeof hair_}}, {"beard", {hair_, sizeof hair_}}, {"groom", {hair_, sizeof hair_}},
    {"armour", {armour_, sizeof armour_}}, {"armor", {armour_, sizeof armour_}}, {"plates", {armour_, sizeof armour_}}, {"ornament", {armour_, sizeof armour_}},
    {"show", {show_, sizeof show_}}, {"viewport", {show_, sizeof show_}},
    {"clips", {clips_, sizeof clips_}}, {"clip", {clips_, sizeof clips_}},
    {"bought", {bought_, sizeof bought_}}, {"retarget", {bought_, sizeof bought_}}, {"mixamo", {bought_, sizeof bought_}}, {"metahuman", {bought_, sizeof bought_}}, {"mannequin", {bought_, sizeof bought_}}, {"vrm", {bought_, sizeof bought_}},
    {"acting", {acting_, sizeof acting_}}, {"act", {acting_, sizeof acting_}},
    {"moves", {moves_, sizeof moves_}}, {"moveset", {moves_, sizeof moves_}}, {"wield", {moves_, sizeof moves_}}, {"first person", {moves_, sizeof moves_}},
    {"moving", {moving_, sizeof moving_}}, {"move", {moving_, sizeof moving_}}, {"climbing", {moving_, sizeof moving_}}, {"swimming", {moving_, sizeof moving_}}, {"flying", {moving_, sizeof moving_}}, {"stairs", {moving_, sizeof moving_}},
    {"checks", {checks_, sizeof checks_}},
    {"textures", {textures_, sizeof textures_}},
    {"coats", {coats_, sizeof coats_}}, {"coat", {coats_, sizeof coats_}}, {"paint", {coats_, sizeof coats_}}, {"painted", {coats_, sizeof coats_}}, {"rust", {coats_, sizeof coats_}}, {"rusty", {coats_, sizeof coats_}}, {"rusted", {coats_, sizeof coats_}}, {"peeling", {coats_, sizeof coats_}}, {"peeled", {coats_, sizeof coats_}}, {"flaking", {coats_, sizeof coats_}}, {"chipped", {coats_, sizeof coats_}}, {"chips", {coats_, sizeof coats_}}, {"streaks", {coats_, sizeof coats_}}, {"streak", {coats_, sizeof coats_}}, {"runs", {coats_, sizeof coats_}}, {"stains", {coats_, sizeof coats_}}, {"enamel", {coats_, sizeof coats_}}, {"worn paint", {coats_, sizeof coats_}}, {"weathered", {coats_, sizeof coats_}},
    {"cloth", {cloth_, sizeof cloth_}},
    {"sewing", {sewing_, sizeof sewing_}}, {"dressmaking", {sewing_, sizeof sewing_}}, {"pleats", {sewing_, sizeof sewing_}}, {"ruffles", {sewing_, sizeof sewing_}},
    {"physics", {physics_, sizeof physics_}},
    {"weapons", {weapons_, sizeof weapons_}}, {"weapon", {weapons_, sizeof weapons_}}, {"axe", {weapons_, sizeof weapons_}}, {"mace", {weapons_, sizeof weapons_}}, {"hammer", {weapons_, sizeof weapons_}}, {"spear", {weapons_, sizeof weapons_}}, {"halberd", {weapons_, sizeof weapons_}}, {"dagger", {weapons_, sizeof weapons_}}, {"bow", {weapons_, sizeof weapons_}}, {"arrow", {weapons_, sizeof weapons_}}, {"crossbow", {weapons_, sizeof weapons_}}, {"staff", {weapons_, sizeof weapons_}}, {"shield", {weapons_, sizeof weapons_}},
    {"vehicles", {vehicles_, sizeof vehicles_}}, {"vehicle", {vehicles_, sizeof vehicles_}}, {"cars", {vehicles_, sizeof vehicles_}}, {"ships", {vehicles_, sizeof vehicles_}},
    {"rolling", {rolling_, sizeof rolling_}}, {"rails", {rolling_, sizeof rolling_}}, {"trains", {rolling_, sizeof rolling_}}, {"tanks", {rolling_, sizeof rolling_}},
    {"forge", {forge_, sizeof forge_}}, {"swords", {forge_, sizeof forge_}}, {"sword", {forge_, sizeof forge_}}, {"scabbard", {forge_, sizeof forge_}}, {"hinge", {forge_, sizeof forge_}}, {"fasten", {forge_, sizeof forge_}}, {"rivets", {forge_, sizeof forge_}}, {"fittings", {forge_, sizeof forge_}},
    {"guns", {guns_, sizeof guns_}}, {"gun", {guns_, sizeof guns_}}, {"firearms", {guns_, sizeof guns_}},
    {"fish", {fish_, sizeof fish_}}, {"shark", {fish_, sizeof fish_}}, {"whale", {fish_, sizeof fish_}}, {"octopus", {fish_, sizeof fish_}}, {"jellyfish", {fish_, sizeof fish_}}, {"shoal", {fish_, sizeof fish_}}, {"sea", {fish_, sizeof fish_}},
    {"insects", {insects_, sizeof insects_}}, {"insect", {insects_, sizeof insects_}}, {"spider", {insects_, sizeof insects_}}, {"crab", {insects_, sizeof insects_}}, {"scorpion", {insects_, sizeof insects_}}, {"beetle", {insects_, sizeof insects_}},
    {"robots", {robots_, sizeof robots_}}, {"robot", {robots_, sizeof robots_}}, {"drone", {robots_, sizeof robots_}}, {"mech", {robots_, sizeof robots_}},
    {"serpents", {serpents_, sizeof serpents_}}, {"serpent", {serpents_, sizeof serpents_}}, {"snake", {serpents_, sizeof serpents_}}, {"snakes", {serpents_, sizeof serpents_}}, {"worm", {serpents_, sizeof serpents_}}, {"tentacle", {serpents_, sizeof serpents_}}, {"tentacles", {serpents_, sizeof serpents_}}, {"slime", {serpents_, sizeof serpents_}}, {"kraken", {serpents_, sizeof serpents_}}, {"tail", {serpents_, sizeof serpents_}},
    {"caves", {caves_, sizeof caves_}}, {"cave", {caves_, sizeof caves_}}, {"mine", {caves_, sizeof caves_}}, {"tunnel", {caves_, sizeof caves_}}, {"dungeon", {caves_, sizeof caves_}}, {"walk", {caves_, sizeof caves_}},
    {"rooms", {rooms_, sizeof rooms_}}, {"room", {rooms_, sizeof rooms_}}, {"furniture", {rooms_, sizeof rooms_}}, {"chair", {rooms_, sizeof rooms_}}, {"table", {rooms_, sizeof rooms_}}, {"interior", {rooms_, sizeof rooms_}},
    {"goods", {goods_, sizeof goods_}}, {"food", {goods_, sizeof goods_}}, {"shop", {goods_, sizeof goods_}}, {"labels", {goods_, sizeof goods_}},
    {"adopt", {adopt_, sizeof adopt_}}, {"adopted", {adopt_, sizeof adopt_}}, {"scan", {adopt_, sizeof adopt_}},
    {"crowds", {crowds_, sizeof crowds_}}, {"crowd", {crowds_, sizeof crowds_}}, {"folk", {crowds_, sizeof crowds_}}, {"army", {crowds_, sizeof crowds_}},
    {"layout", {layout_, sizeof layout_}},
    {"render", {render_, sizeof render_}},
    {"review", {review_, sizeof review_}},
    {"materials", {materials_, sizeof materials_}}, {"material", {materials_, sizeof materials_}}, 
    {"looks", {looks_, sizeof looks_}}, {"look", {looks_, sizeof looks_}}, {"style", {looks_, sizeof looks_}}, {"lowpoly", {looks_, sizeof looks_}}, {"toon", {looks_, sizeof looks_}}, {"voxel", {looks_, sizeof looks_}},
    {"covers", {covers_, sizeof covers_}}, {"cover", {covers_, sizeof covers_}},
    {"decals", {decals_, sizeof decals_}}, {"decal", {decals_, sizeof decals_}}, {"marks", {decals_, sizeof decals_}}, {"blood", {decals_, sizeof decals_}}, {"posters", {decals_, sizeof decals_}}, {"graffiti", {decals_, sizeof decals_}}, {"footprints", {decals_, sizeof decals_}}, {"puddles", {decals_, sizeof decals_}},
    {"water", {water_, sizeof water_}}, {"falls", {water_, sizeof water_}}, {"streams", {water_, sizeof water_}},
    {"stages", {stages_, sizeof stages_}}, {"states", {stages_, sizeof stages_}}, {"damage", {stages_, sizeof stages_}}, {"season", {stages_, sizeof stages_}},
    {"roads", {roads_, sizeof roads_}}, {"road", {roads_, sizeof roads_}}, {"bridge", {roads_, sizeof roads_}}, {"bridges", {roads_, sizeof roads_}}, {"town", {roads_, sizeof roads_}}, {"towns", {roads_, sizeof roads_}}, {"railway", {roads_, sizeof roads_}},
    {"kits", {kits_, sizeof kits_}}, {"kit", {kits_, sizeof kits_}}, {"pieces", {kits_, sizeof kits_}}, {"modular", {kits_, sizeof kits_}}, {"snap", {kits_, sizeof kits_}},
    {"buildings", {buildings_, sizeof buildings_}}, {"building", {buildings_, sizeof buildings_}}, {"ruins", {buildings_, sizeof buildings_}}, {"gothic", {buildings_, sizeof buildings_}},
    {"places", {places_, sizeof places_}}, {"place", {places_, sizeof places_}}, {"scene", {places_, sizeof places_}}, {"scenery", {places_, sizeof places_}},
    {"sky", {sky_, sizeof sky_}}, {"skies", {sky_, sizeof sky_}}, {"air", {sky_, sizeof sky_}}, {"clouds", {sky_, sizeof sky_}},
    {"atmosphere", {atmosphere_, sizeof atmosphere_}}, {"smoke", {atmosphere_, sizeof atmosphere_}}, {"fire", {atmosphere_, sizeof atmosphere_}},
    {"far", {far_, sizeof far_}}, {"impostor", {far_, sizeof far_}}, {"billboard", {far_, sizeof far_}}, {"crowd", {far_, sizeof far_}}, {"hlod", {far_, sizeof far_}},
    {"effects", {effects_, sizeof effects_}}, {"effect", {effects_, sizeof effects_}}, {"orb", {effects_, sizeof effects_}}, {"beam", {effects_, sizeof effects_}}, {"lightning", {effects_, sizeof effects_}},
    {"sets", {sets_, sizeof sets_}}, {"set", {sets_, sizeof sets_}}, {"icons", {sets_, sizeof sets_}}, {"icon", {sets_, sizeof sets_}}, {"sprites", {sets_, sizeof sets_}}, {"sprite", {sets_, sizeof sets_}}, {"tiles", {sets_, sizeof sets_}}, {"portraits", {sets_, sizeof sets_}}, {"cards", {sets_, sizeof sets_}}, {"doll", {sets_, sizeof sets_}}, {"map", {sets_, sizeof sets_}}, {"pixel", {sets_, sizeof sets_}},
    {"perf", {perf_, sizeof perf_}},
    {"small", {small_, sizeof small_}},
};
bool told_topic(Text name, Text *out) {
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (strlen(ALL[i].name) == name.n && !strncmp(ALL[i].name, name.n ? name.p : "", name.n)) { *out = ALL[i].text; return true; }
    return false;
}
Text told_topics(void) { return (Text){topics_, sizeof topics_}; }

// ---- a word that is no topic
enum { FOUND_MOST = 12, FOUND_WIDE = 230, FOUND_WORDS = 8 };
typedef struct { const char *topic; const char *owner; Text line; int good; bool shown; } Found;
LIST(Found, Founds);
static char small(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static bool letter(char c) { c = small(c); return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; }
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
Text told_lines(Mem *m, Text said) {
    Text words[FOUND_WORDS];
    size_t many = 0, left = 0;
    for (size_t i = 0; i < said.n && many < FOUND_WORDS;) {
        size_t n = 0;
        while (i + n < said.n && said.p[i + n] != ' ') n++;
        if (n) words[many++] = (Text){said.p + i, n};
        i += n + 1;
    }
    Founds all = {0};
    // `straps` where only `strap` is told: once more without its s.
    for (int round = 0; many && round < 2 && !all.n; round++) {
        if (round) { Text *w = &words[many - 1]; if (w->n < 4 || small(w->p[w->n - 1]) != 's') break; w->n--; }
        for (size_t i = 1; i < sizeof ALL / sizeof *ALL; i++) if (ALL[i].text.p != ALL[i - 1].text.p) look(m, ALL[i].name, ALL[i].text, words, many, &all);
    }
    if (!all.n) return (Text){0};
    size_t shown = 0;
    for (int good = 8; good; good--) for (size_t i = 0; i < all.n && shown < FOUND_MOST; i++) if (all.p[i].good == good) { all.p[i].shown = true; shown++; }
    const char *o = "";
    for (size_t i = 0; i < all.n; i++) if (all.p[i].shown) o = jot_fmt(m, "%s%s%s%s: %.*s\n", o, all.p[i].topic, *all.p[i].owner ? ", " : "", all.p[i].owner, (int)all.p[i].line.n, all.p[i].line.p);
    for (size_t i = 0; i < all.n;) {
        size_t n = 0, k = i;
        for (; k < all.n && all.p[k].topic == all.p[i].topic; k++) n += !all.p[k].shown;
        if (n) o = jot_fmt(m, "%s%s%s %zu", o, left ? ", " : "More lines: ", all.p[i].topic, n);
        left += n;
        i = k;
    }
    return jot_t(o);
}
Text told_tools(void) { return (Text){tools_, sizeof tools_}; }
Text told_usage(void) { return (Text){usage_, sizeof usage_}; }
