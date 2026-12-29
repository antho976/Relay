// What a finished mesh is put together of: its shells, what each is made of, and which stand by themselves.
#include "stages/in.h"
#include "physics/stuff.h"

const StagesWord stages_words[STAGES_KINDS] = {
    [STAGES_DAMAGE] = {"damage", {"Hurt", "Broken", "Ruined"}, {0}, true},
    [STAGES_BUILD] = {"build", {"Built1", "Built2", "Built3", "Built4"}, {0}, true},
    [STAGES_AGE] = {"age", {"Old", "Overgrown"}, {true, true}, false},
    [STAGES_FIRE] = {"fire", {"Burning", "Burnt"}, {true, true}, false},
    [STAGES_SEASON] = {"season", {"Autumn", "Snow"}, {0}, false},
    [STAGES_OPEN] = {"open", {"Open"}, {0}, true},
    [STAGES_FILL] = {"fill", {"Half", "Empty"}, {0}, false},
};

StagesStuff stages_stuff(const char *mat) {
    static const char *const WOOD[] = {"wood", "oak", "pine", "cork", "bamboo", "paper"}, *const PANE[] = {"glass", "ice", "ceramic"},
        *const METAL[] = {"steel", "iron", "aluminium", "copper", "brass", "gold", "silver", "lead", "tin", "bronze", "metal", "titanium"},
        *const SOFT[] = {"cloth", "leather", "rubber", "flesh", "skin", "straw", "foam", "rope", "leaf", "leaves", "plastic", "hay", "snow", "water", "hair", "fur", "wax"};
    Mem own;
    mem_open(&own);
    const PhStuff *is = phys_stuff_of(&own, mat);
    StagesStuff out = STAGES_MASS;
#define AMONG_(l, as) for (size_t i = 0; is && i < sizeof l / sizeof *l; i++) if (!strcmp(is->name, l[i])) out = as
    AMONG_(WOOD, STAGES_WOOD);
    AMONG_(PANE, STAGES_PANE);
    AMONG_(METAL, STAGES_METAL);
    AMONG_(SOFT, STAGES_SOFT);
#undef AMONG_
    // Names that say what a part is and not what it is of: of a vehicle, a machine, a window.
    static const struct { const char *in; StagesStuff as; } PARTS[] = {{"paint", STAGES_METAL}, {"trim", STAGES_METAL}, {"metal", STAGES_METAL}, {"second", STAGES_METAL}, {"plate", STAGES_METAL}, {"chassis", STAGES_METAL}, {"armor", STAGES_METAL}, {"armour", STAGES_METAL},
        {"hull", STAGES_METAL}, {"engine", STAGES_METAL}, {"pipe", STAGES_METAL}, {"gun", STAGES_METAL}, {"cabin", STAGES_SOFT}, {"seat", STAGES_SOFT}, {"sail", STAGES_SOFT}, {"pane", STAGES_PANE}, {"lamp", STAGES_SOFT}, {"glow", STAGES_SOFT}, {"light", STAGES_SOFT}, {"lens", STAGES_PANE}, {"screen", STAGES_PANE},
        {"plank", STAGES_WOOD}, {"board", STAGES_WOOD}, {"beam", STAGES_WOOD}, {"timber", STAGES_WOOD}, {"crate", STAGES_WOOD}, {"door", STAGES_WOOD}, {"shutter", STAGES_WOOD}, {"lid", STAGES_WOOD}, {"deck", STAGES_WOOD}, {"rafter", STAGES_WOOD}};
    for (size_t i = 0; !is && i < sizeof PARTS / sizeof *PARTS; i++) if (strcasestr(mat, PARTS[i].in)) { out = PARTS[i].as; break; }
    mem_close(&own);
    return out;
}

static uint32_t top_of(Ids *of, uint32_t i) {
    while (AT(*of, i) != i) { of->p[i] = AT(*of, of->p[i]); i = of->p[i]; }
    return i;
}
StagesLot stages_shells(Mem *m, const Mesh *of) {
    Mem own;
    mem_open(&own);
    StagesLot out = {0};
    const size_t faces = faces_of(of);
    const Ids *part = u32s(of, "part"), *mat = u32s(of, "mat");
    Ids up = {0}, place_ = {0}, which = {0}, next = {0};
    // Two parts that touch have points in common, and are two all the same.
    Ids node = {0};
    Seen seen;
    seen_open(&seen, &own, of->at.n);
    SIZED(&own, node, of->corners.n);
    for (size_t f = 0; f < faces; f++) for (size_t c = AT(of->from, f); c < AT(of->from, f + 1); c++) {
        uint32_t *at = solid_seen(&seen, two(AT(of->corners, c), part ? AT(*part, f) : 0));
        if (*at == UINT32_MAX) { *at = (uint32_t)up.n; PUSH(&own, up, *at); }
        AT(node, c) = *at;
    }
    for (size_t f = 0; f < faces; f++) for (size_t c = AT(of->from, f) + 1; c < AT(of->from, f + 1); c++) {
        uint32_t a = top_of(&up, node.p[c - 1]), b = top_of(&up, node.p[c]);
        if (a != b) AT(up, a < b ? b : a) = a < b ? a : b;
    }
    SIZED(&own, place_, up.n);
    FILL(place_, UINT32_MAX);
    SIZED(&own, which, faces);
    for (size_t f = 0; f < faces; f++) {
        const uint32_t t = top_of(&up, AT(node, AT(of->from, f)));
        if (AT(place_, t) == UINT32_MAX) {
            place_.p[t] = (uint32_t)out.all.n;
            PUSH(m, out.all, ((StagesShell){.lo = v3(INFINITY, INFINITY, INFINITY), .hi = v3(-INFINITY, -INFINITY, -INFINITY), .part = part ? AT(*part, f) : 0, .slot = mat ? AT(*mat, f) : 0}));
        }
        StagesShell *s = &AT(out.all, which.p[f] = place_.p[t]);
        s->n++;
        for (size_t c = AT(of->from, f); c < AT(of->from, f + 1); c++) { const V3 p = AT(of->at, AT(of->corners, c)); s->lo = lower(s->lo, p); s->hi = upper(s->hi, p); }
    }
    uint32_t from = 0;
    for (size_t i = 0; i < out.all.n; i++) { out.all.p[i].from = from; PUSH(&own, next, from); from += out.all.p[i].n; }
    SIZED(m, out.faces, faces);
    for (size_t f = 0; f < faces; f++) AT(out.faces, AT(next, which.p[f])++) = (uint32_t)f;
    mem_close(&own);
    return out;
}
Mesh stages_shell(Mem *m, const Mesh *of, const uint32_t *faces, size_t n, Ids *used) {
    Mem own;
    mem_open(&own);
    Mesh out = {0};
    Ids points = {0}, corners = {0}, which = {0};
    PUSH(m, out.from, 0);
    for (size_t i = 0; i < n; i++) {
        const size_t f = faces[i];
        PUSH(&own, which, (uint32_t)f);
        for (size_t c = AT(of->from, f); c < AT(of->from, f + 1); c++) {
            const uint32_t p = AT(of->corners, c);
            uint32_t *at = &AT(*used, p);
            if (*at == UINT32_MAX) { *at = (uint32_t)points.n; PUSH(&own, points, p); PUSH(m, out.at, AT(of->at, p)); }
            PUSH(m, out.corners, *at);
            PUSH(&own, corners, (uint32_t)c);
        }
        PUSH(m, out.from, (uint32_t)out.corners.n);
    }
    out.layers = layers_pick(m, of, points, which, corners);
    for (size_t i = 0; i < points.n; i++) AT(*used, points.p[i]) = UINT32_MAX;
    mem_close(&own);
    return out;
}
static bool meet(const Box3 *a, const Box3 *b, float near) {
    for (int k = 0; k < 3; k++) if (a->lo.c[k] - near > b->hi.c[k] || b->lo.c[k] - near > a->hi.c[k]) return false;
    return true;
}
Flags stages_held(Mem *m, const Box3 *of, size_t n, const Flags *there, float ground, float near) {
    Flags out = {0};
    Ids look = {0};
    Mem own;
    mem_open(&own);
    SIZED(m, out, n);
    for (uint32_t i = 0; i < n; i++) if ((out.p[i] = AT(*there, i) && of[i].lo.c[2] <= ground + near)) PUSH(&own, look, i);
    for (size_t at = 0; at < look.n; at++) for (uint32_t i = 0; i < n; i++) if (!out.p[i] && there->p[i] && meet(&of[look.p[at]], &of[i], near)) { out.p[i] = 1; PUSH(&own, look, i); }
    mem_close(&own);
    return out;
}
static bool kept(const char *name) { return !strcmp(name, "uv") || !strcmp(name, "wear") || !strcmp(name, "mat") || !strcmp(name, "part"); }
void stages_bare(Mem *m, Mesh *of) {
    (void)m;
    solid_layers(of, kept);
}
size_t stages_face(const StagesOf *of, const StagesBit *b) {
    const Ids *part = u32s(&b->mesh, "part");
    uint32_t last = UINT32_MAX;
    for (size_t f = 0; part && f < part->n; f++) {
        if (part->p[f] == last) continue;
        last = part->p[f];
        if (last < of->parts.n && stages_stuff(of->parts.p[last]) == b->is) return f;
    }
    return 0;
}
