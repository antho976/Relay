// What is wrong with a finished asset, from numbers: src/check.rs and what of src/accept.rs sorts it. Budgets, slots, UVs, colours, faces turned over,
// holes, size, pivot, names and collision, by rules a project's art.toml gives each class of assets.
#pragma once
#include "built/built.h"
#include "mats/check.h"

/// Rules for one class. `matches`: names it covers, `*` anywhere.
typedef struct {
    Words matches;
    const char *name;
    uint64_t budget, max_materials, max_hull_verts;
    bool closed;
    float size_min[3], size_max[3];
    const char *pivot, *name_prefix, *collision;    // "base", "center" or "any"; "required", "optional" or "none"
    float texel, texels[2];
    uint32_t texture_max;
    float texture_mb;
    bool has_close, close;
} CheckRules;
LIST(CheckRules, CheckClasses);
/// A project's own program that makes a model of a picture (service/adopt.c); no `command`: it has none.
typedef struct { const char *command, *name, *licence; float seconds; uint32_t seeds; } CheckGenerate;
typedef struct { CheckRules defaults; CheckClasses classes; bool has_room; V3 room[2]; Words embed; bool has_gap; float gap; CheckGenerate generate;
                 const char *look;       // [look]: the call look(..) that every recipe of the project begins with; NULL: none
               } CheckConfig;
CheckRules check_usual(void);
CheckConfig check_plain(void);
/// A project's art.toml (rules.c); why it is none, or NULL.
const char *check_config(Mem *m, Text toml, CheckConfig *out);
/// What `[look]` of it says, as the call that every recipe of the project begins with; NULL: nothing, or it is no art.toml.
const char *check_look(Mem *m, Text toml);
const CheckRules *check_rules(const CheckConfig *c, const char *name);
bool check_glob(const char *pattern, const char *text);
bool check_embeds(const CheckConfig *c, const char *name);
/// The class as an answer has it, every key.
Tree *check_rules_tree(Mem *m, const CheckRules *r);

/// `at`: of the recipe; `put`: where on the model the worst of it is, metres, which `message` says too.
typedef struct { const char *check; bool error; const char *message, *fix; bool has_at; RSpan at; bool has_put; V3 put; } CheckFinding;
LIST(CheckFinding, CheckFindings);
typedef struct { const char *asset, *class_; bool ok; size_t tris; CheckFindings findings; } CheckSaid;
/// `recipe`: NULL for a file from elsewhere.
CheckSaid check_asset(Mem *m, const Built *b, const RAssetRecipe *recipe, const CheckRules *rules, unsigned threads);
/// The findings of a .glb's own pictures, of a tile's, as these are.
CheckFindings check_pictures(Mem *m, const MatsFindings *of);
CheckFindings check_file(Mem *m, const uint8_t *glb, size_t n, const CheckRules *rules);
/// Findings of Maps, with what was said of its materials.
CheckFindings check_maps(Mem *m, const Maps *maps, const CheckRules *rules, bool tile, const RStuffs *stuffs);
/// The first place that a finding's words name, `(0.1, -0.2, 1.5)` or `[..]`; false for none.
bool check_place(const char *message, V3 *out);
/// Puts to findings of a model's own pictures where on it the worst of that is. `mats`: of its layer "mat".
void check_drawn(Mem *m, CheckFindings *of, const Mesh *mesh, const Words *mats, const Maps *maps);
void check_sort(CheckFindings *of);                 // what fails an export first, then what a viewer sees first
unsigned check_seen(Text check);                    // 0: at once
Tree *check_span(Mem *m, const RSpan *at);
Tree *check_findings(Mem *m, const CheckFindings *of);
Tree *check_tree(Mem *m, const CheckSaid *c);       // `AssetCheck` as serde has it
