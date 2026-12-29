// What `spec` answers, topic by topic, and the tools as MCP lists them: src/spec.rs, start.rs and the `tools` of mcp.rs, whose texts
// tests/c_told.rs writes into this folder and holds against the Rust. In a file of its own: nothing else is read again when they are.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "told/told.h"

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
static const char acting_[] = {
#embed "acting.txt"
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
static const char forge_[] = {
#embed "forge.txt"
};
static const char guns_[] = {
#embed "guns.txt"
};
static const char robots_[] = {
#embed "robots.txt"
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
static const char water_[] = {
#embed "water.txt"
};
static const char buildings_[] = {
#embed "buildings.txt"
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
static const char effects_[] = {
#embed "effects.txt"
};
static const char perf_[] = {
#embed "perf.txt"
};
static const char photo_[] = {
#embed "photo.txt"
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
    {"hair", {hair_, sizeof hair_}}, {"fur", {hair_, sizeof hair_}}, {"beard", {hair_, sizeof hair_}}, {"groom", {hair_, sizeof hair_}},
    {"armour", {armour_, sizeof armour_}}, {"armor", {armour_, sizeof armour_}}, {"plates", {armour_, sizeof armour_}}, {"ornament", {armour_, sizeof armour_}},
    {"show", {show_, sizeof show_}}, {"viewport", {show_, sizeof show_}},
    {"clips", {clips_, sizeof clips_}}, {"clip", {clips_, sizeof clips_}},
    {"acting", {acting_, sizeof acting_}}, {"act", {acting_, sizeof acting_}},
    {"moving", {moving_, sizeof moving_}}, {"move", {moving_, sizeof moving_}}, {"climbing", {moving_, sizeof moving_}}, {"swimming", {moving_, sizeof moving_}}, {"flying", {moving_, sizeof moving_}}, {"stairs", {moving_, sizeof moving_}},
    {"checks", {checks_, sizeof checks_}},
    {"textures", {textures_, sizeof textures_}},
    {"cloth", {cloth_, sizeof cloth_}},
    {"sewing", {sewing_, sizeof sewing_}}, {"dressmaking", {sewing_, sizeof sewing_}}, {"pleats", {sewing_, sizeof sewing_}}, {"ruffles", {sewing_, sizeof sewing_}},
    {"physics", {physics_, sizeof physics_}},
    {"weapons", {weapons_, sizeof weapons_}}, {"weapon", {weapons_, sizeof weapons_}}, {"axe", {weapons_, sizeof weapons_}}, {"mace", {weapons_, sizeof weapons_}}, {"hammer", {weapons_, sizeof weapons_}}, {"spear", {weapons_, sizeof weapons_}}, {"halberd", {weapons_, sizeof weapons_}}, {"dagger", {weapons_, sizeof weapons_}}, {"bow", {weapons_, sizeof weapons_}}, {"arrow", {weapons_, sizeof weapons_}}, {"crossbow", {weapons_, sizeof weapons_}}, {"staff", {weapons_, sizeof weapons_}}, {"shield", {weapons_, sizeof weapons_}},
    {"vehicles", {vehicles_, sizeof vehicles_}}, {"vehicle", {vehicles_, sizeof vehicles_}}, {"cars", {vehicles_, sizeof vehicles_}}, {"ships", {vehicles_, sizeof vehicles_}},
    {"forge", {forge_, sizeof forge_}}, {"swords", {forge_, sizeof forge_}}, {"sword", {forge_, sizeof forge_}}, {"scabbard", {forge_, sizeof forge_}}, {"hinge", {forge_, sizeof forge_}}, {"fasten", {forge_, sizeof forge_}}, {"rivets", {forge_, sizeof forge_}}, {"fittings", {forge_, sizeof forge_}},
    {"guns", {guns_, sizeof guns_}}, {"gun", {guns_, sizeof guns_}}, {"firearms", {guns_, sizeof guns_}},
    {"robots", {robots_, sizeof robots_}}, {"robot", {robots_, sizeof robots_}}, {"drone", {robots_, sizeof robots_}}, {"mech", {robots_, sizeof robots_}},
    {"rooms", {rooms_, sizeof rooms_}}, {"room", {rooms_, sizeof rooms_}}, {"furniture", {rooms_, sizeof rooms_}}, {"chair", {rooms_, sizeof rooms_}}, {"table", {rooms_, sizeof rooms_}}, {"interior", {rooms_, sizeof rooms_}},
    {"adopt", {adopt_, sizeof adopt_}}, {"adopted", {adopt_, sizeof adopt_}}, {"scan", {adopt_, sizeof adopt_}},
    {"layout", {layout_, sizeof layout_}},
    {"render", {render_, sizeof render_}},
    {"review", {review_, sizeof review_}},
    {"materials", {materials_, sizeof materials_}}, {"material", {materials_, sizeof materials_}}, {"look", {materials_, sizeof materials_}}, {"looks", {materials_, sizeof materials_}},
    {"covers", {covers_, sizeof covers_}}, {"cover", {covers_, sizeof covers_}},
    {"water", {water_, sizeof water_}}, {"falls", {water_, sizeof water_}}, {"streams", {water_, sizeof water_}},
    {"buildings", {buildings_, sizeof buildings_}}, {"building", {buildings_, sizeof buildings_}}, {"ruins", {buildings_, sizeof buildings_}}, {"gothic", {buildings_, sizeof buildings_}},
    {"places", {places_, sizeof places_}}, {"place", {places_, sizeof places_}}, {"scene", {places_, sizeof places_}}, {"scenery", {places_, sizeof places_}},
    {"sky", {sky_, sizeof sky_}}, {"skies", {sky_, sizeof sky_}}, {"air", {sky_, sizeof sky_}}, {"clouds", {sky_, sizeof sky_}},
    {"atmosphere", {atmosphere_, sizeof atmosphere_}}, {"smoke", {atmosphere_, sizeof atmosphere_}}, {"fire", {atmosphere_, sizeof atmosphere_}},
    {"effects", {effects_, sizeof effects_}}, {"effect", {effects_, sizeof effects_}}, {"orb", {effects_, sizeof effects_}}, {"beam", {effects_, sizeof effects_}}, {"lightning", {effects_, sizeof effects_}},
    {"perf", {perf_, sizeof perf_}},
};
bool told_topic(Text name, Text *out) {
    for (size_t i = 0; i < sizeof ALL / sizeof *ALL; i++) if (strlen(ALL[i].name) == name.n && !strncmp(ALL[i].name, name.n ? name.p : "", name.n)) { *out = ALL[i].text; return true; }
    return false;
}
Text told_topics(void) { return (Text){topics_, sizeof topics_}; }
Text told_tools(void) { return (Text){tools_, sizeof tools_}; }
Text told_usage(void) { return (Text){usage_, sizeof usage_}; }
