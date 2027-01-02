// Runs a recipe: walks its tree (what eval/ of starlark-rust compiles to steps of a machine, to the same effect).
#include "star/in.h"

typedef enum { GO, BROKE, NEXT, BACK, FAILED } Flow;
static Val ev(Star *s, const Node *n, Val *f);
static Flow run(Star *s, const Node *n, Val *f, Val *out);

// ---- the values of the calls that run: one after another, given back in turn
typedef struct { Val *at, *end; } Mark;
static Val *take(Star *s, size_t n) {
    if (n > (size_t)(s->stack_end - s->stack)) {
        if (n > (size_t)(s->spare_end - s->spare) || (s->stack >= s->spare && s->stack <= s->spare_end)) {
            size_t want = n > 4096 ? n * 2 : 8192;
            if (!star_in_afford(s, want, sizeof(Val))) return NULL;
            s->spare = star_in_room(s, want * sizeof(Val)); s->spare_end = s->spare + want;
        }
        s->stack = s->spare; s->stack_end = s->spare_end;
    }
    Val *p = s->stack;
    s->stack += n;
    return p;
}
static Mark mark(const Star *s) { return (Mark){s->stack, s->stack_end}; }
static void give_back(Star *s, Mark m) { s->stack = m.at; s->stack_end = m.end; }
static Val told(Star *s, const Node *n) { tell_at(s, n->from, n->to); return WRONG; }

// ---- variables
static inline Val *cell_or(Val *slot) { return __builtin_expect(slot->kind == V_CELL, 0) ? slot->any : slot; }
static Val never_set(Star *s, const Node *n, Str *name) { star_fail(s, "Local variable `%t` referenced before assignment", text_of(name)); return told(s, n); }
/// Half by half: a value that was just made is still on its way to memory in halves, and to read it whole would wait for that.
static inline void put_at(Val *at, Val v) { at->kind = v.kind; at->i = v.i; }
static bool set_slow(Star *s, const Node *to, Val v, Val *f);
static inline bool set(Star *s, const Node *to, Val v, Val *f) {
    if (to->kind != N_LOCAL) return set_slow(s, to, v, f);
    put_at(cell_or(&f[to->slot]), v);
    return true;
}
static bool set_slow(Star *s, const Node *to, Val v, Val *f) {
    switch (to->kind) {
        case N_LOCAL: *cell_or(&f[to->slot]) = v; return true;
        case N_MODULE: put_at(&s->module[to->slot], v); return true;
        case N_INDEX: {
            Val a = ev(s, to->a, f), i;
            if (wrong(a) || wrong(i = ev(s, to->b, f))) return false;
            return set_at(s, a, i, v) || (told(s, to), false);
        }
        case N_DOT: {
            Val a = ev(s, to->a, f);
            if (!wrong(a)) { star_fail(s, "Operation `.%t=` not supported on type `%y`", text_of(to->name), a); told(s, to); }
            return false;
        }
        default: {
            Val n = star_in_length(s, v); const Val *p;
            if (wrong(n)) { told(s, to); return false; }
            if (n.i != to->n) { star_fail(s, "Unpacked %i values but expected %i", n.i, (int64_t)to->n); told(s, to); return false; }
            size_t m;
            if (!star_items(s, v, &p, &m)) { told(s, to); return false; }
            for (uint32_t i = 0; i < to->n && i < m; i++) if (!set(s, to->kids[i], p[i], f)) return false;
            return true;
        }
    }
}

// ---- functions
static Val wrong_type(Star *s, const Type *t, Val v, Str *name) {
    Buf b = {.s = s};
    put_type(&b, t);
    if (name) return star_fail(s, "Value `%t` of type `%y` does not match the type annotation `%t` for argument `%t`", star_str(s, v), v, buf_text(&b), text_of(name));
    return star_fail(s, "Value `%t` of type `%y` does not match the type annotation `%t` for return type", star_str(s, v), v, buf_text(&b));
}
static const Type *type_at(Star *s, const Node *n, Val *f);
/// What stands in a type is read by rules of its own: `|` joins types whatever stands beside it, as `[int, str]` does, and each place of
/// a tuple is a type.
static Val in_type(Star *s, const Node *n, Val *f) {
    const Type *t = NULL;
    if (n->kind == N_OP && n->op == OP_BOR) {
        const Type *a = type_at(s, n->a, f), *b = a ? type_at(s, n->b, f) : NULL;
        if (b) t = type_either(s, a, b);
    } else if (n->kind == N_LIST && n->n > 1) {
        t = type_at(s, n->kids[0], f);
        for (uint32_t i = 1; t && i < n->n; i++) { const Type *b = type_at(s, n->kids[i], f); t = b ? type_either(s, t, b) : NULL; }
    } else if (n->kind == N_TUPLE) {
        Type *o = star_in_room(s, sizeof *o); const Type **of = star_in_room(s, (n->n + 1) * sizeof(const Type *));
        o->what = TY_TUPLE; o->n = n->n; o->of = of; t = o;
        for (uint32_t i = 0; t && i < n->n; i++) if (!(of[i] = type_at(s, n->kids[i], f))) t = NULL;
    } else if (n->kind == N_INDEX) {
        Val a = ev(s, n->a, f), v;
        if (wrong(a) || !(t = type_at(s, n->b, f))) return WRONG;
        v = get_at(s, a, val_of(V_TYPE, (void *)(uintptr_t)t));
        return wrong(v) ? told(s, n) : v;
    } else if (n->kind == N_INDEX2) {
        Val a = ev(s, n->a, f), b, c;
        if (wrong(a)) return a;
        const char *of = a.kind == V_NATIVE ? ((const Native *)a.any)->type : NULL;
        if (!of || (strcmp(of, "dict") && strcmp(of, "tuple"))) { star_fail(s, "[,] can only be applied to dict or tuple functions in type expression"); return told(s, n); }
        if (wrong(b = in_type(s, n->b, f)) || wrong(c = in_type(s, n->c, f))) return WRONG;
        Val v = type_index(s, a, b, c);
        return wrong(v) ? told(s, n) : v;
    } else return ev(s, n, f);
    return !t || s->failed ? WRONG : val_of(V_TYPE, (void *)(uintptr_t)t);
}
/// The type that a text's `: list[int]` says.
static const Type *type_at(Star *s, const Node *n, Val *f) {
    if (low(s)) return NULL;
    Val v = in_type(s, n, f);
    const Type *t = wrong(v) ? NULL : type_new(s, v);
    if (!t) told(s, n);
    return t;
}
static bool def_at(Star *s, const Node *n, Val *f, Val *out) {
    Def *d = n->def;
    Fun *fun = star_in_room(s, sizeof *fun);
    fun->def = d;
    fun->deflt = star_in_room(s, (d->n_params + 1) * sizeof(Val));
    if (d->typed) {
        fun->types = star_in_room(s, (d->n_params + 1) * sizeof *fun->types);
        for (uint32_t i = 0; i < d->n_params; i++) if (d->params[i].type && !(fun->types[i] = type_at(s, d->params[i].type, f))) return false;
        if (d->ret && !(fun->ret = type_at(s, d->ret, f))) return false;
    }
    for (uint32_t i = 0; i < d->n_params; i++) {
        const Slot *p = &d->params[i];
        if (p->deflt) {
            Val v = ev(s, p->deflt, f);
            if (wrong(v)) return false;
            if (p->type && !type_check(s, fun->types[i], v)) { wrong_type(s, fun->types[i], v, p->name); tell_at(s, p->from, p->deflt->to); return false; }
            fun->deflt[i] = v;
        }
    }
    if (d->n_outer) {
        fun->outer = star_in_room(s, d->n_outer * sizeof(Val));
        for (uint32_t i = 0; i < d->n_outer; i++) fun->outer[i] = f[d->shared[i].outer];
    }
    *out = val_of(V_DEF, fun);
    return true;
}
static const char *as_ended(Star *s, Text t) { char *p = star_in_room(s, t.n + 1); memcpy(p, t.p, t.n); return p; }
/// An option there is none of: with what the call takes, and the nearest of it.
static bool no_option(Star *s, Text call, Text name, const char *const *has, size_t n) {
    const char *near = star_nearest(s, name, has, n); Buf all = {.s = s};
    for (size_t i = 0; i < n; i++) { if (i) put_s(&all, ", "); put_s(&all, has[i]); }
    if (!n) star_fail(s, "%t() has no option `%t`: it takes none by a name", call, name);
    else if (near) star_fail(s, "%t() has no option `%t`; it takes %t; did you mean `%s`?", call, name, buf_text(&all), near);
    else star_fail(s, "%t() has no option `%t`; it takes %t", call, name, buf_text(&all));
    return false;
}
/// The arguments of a call put where the parameters are. Same steps as `collect_slow` of the Rust, so that of two mistakes the same one is told.
static bool bind(Star *s, const Fun *fun, const Given *g, Val *f) {
    const Def *d = fun->def;
    Text name = d->full;
    List rest = {0}; Dict *words = NULL; uint32_t next = 0; size_t lowest = SIZE_MAX;
    for (size_t i = 0; i < g->n; i++) { if (next < d->n_places) f[next++] = g->pos[i]; else if (!list_push(s, &rest, g->pos[i])) return false; }
    for (size_t i = 0; i < g->n_named; i++) {
        uint32_t k = 0;
        while (k < d->n_params && (k == d->rest || k == d->words || d->params[k].name != g->names[i])) k++;
        if (k < d->n_params) { f[k] = g->named[i]; if (k < lowest) lowest = k; continue; }
        if (!words) words = dict_new(s, 4).dict;
        dict_set(s, words, val_of(V_TEXT, g->names[i]), str_hash(g->names[i]), g->named[i]);
    }
    if (given(g->star)) {
        Walk w; Val v;
        if (!star_in_walk(s, &w, g->star)) { s->failed = false; star_fail(s, "The argument provided for *args is not iterable"); return false; }
        while (walk_next(s, &w, &v)) { if (next < d->n_places) f[next++] = v; else if (!list_push(s, &rest, v)) break; }
        walk_end(&w);
        if (s->failed) return false;
    }
    if (next > lowest) { star_fail(s, "Argument `%t` occurs more than once", text_of(d->params[lowest].name)); return false; }
    if (given(g->words)) {
        if (g->words.kind != V_DICT) { star_fail(s, "The argument provided for **kwargs is not a dictionary"); return false; }
        for (size_t i = 0; i < g->words.dict->n; i++) {
            const Pair *p = &g->words.dict->p[i];
            if (p->key.kind != V_TEXT) { star_fail(s, "The argument provided for *args is not an identifier"); return false; }
            uint32_t k = 0;
            while (k < d->n_params && (k == d->rest || k == d->words || !same_text(text_of(d->params[k].name), text_of(p->key.text)))) k++;
            bool twice = k < d->n_params && given(f[k]);
            if (k < d->n_params) f[k] = p->value;
            else { if (!words) words = dict_new(s, 4).dict; twice = dict_set(s, words, p->key, p->hash, p->value); }
            if (twice) { star_fail(s, "Argument `%t` occurs more than once", text_of(p->key.text)); return false; }
        }
    }
    for (uint32_t k = next; k < d->n_params; k++) {
        if (k == d->rest || k == d->words || given(f[k])) continue;
        if (d->params[k].deflt) { f[k] = fun->deflt[k]; continue; }
        star_fail(s, d->params[k].named ? "Missing named-only parameter `%t` for call to `%t`" : "Missing parameter `%t` for call to `%t`", text_of(d->params[k].name), name);
        return false;
    }
    if (d->rest != NO) f[d->rest] = star_tuple(s, rest.p, rest.n);
    else if (rest.n) { star_fail(s, "Found %i extra positional argument(s) for call to %t", (int64_t)rest.n, name); return false; }
    if (d->words != NO) f[d->words] = words ? val_of(V_DICT, words) : dict_new(s, 0);
    else if (words) {
        const char **has = star_in_room(s, (d->n_params + 1) * sizeof *has); size_t many = 0;
        for (uint32_t k = 0; k < d->n_params; k++) if (k != d->rest && k != d->words) has[many++] = as_ended(s, text_of(d->params[k].name));
        return no_option(s, name, text_of(words->p[0].key.text), has, many);
    }
    return !s->failed;
}
static bool enter(Star *s) {
    if (s->calls >= s->rules.calls) { star_fail(s, "Starlark call stack overflow"); return false; }
    if (low(s)) return false;
    s->calls++;
    return true;
}
static bool may_go(Star *s, const Node *n);
/// Runs a function whose parameters are in place at `f`, the rest of its frame unset.
static Val body(Star *s, const Fun *fun, Val *f) {
    const Def *d = fun->def; Val out = star_none();
    if (d->typed) for (uint32_t i = 0; i < d->n_params; i++) if (fun->types[i] && !type_check(s, fun->types[i], f[i])) return wrong_type(s, fun->types[i], f[i], d->params[i].name);
    for (uint32_t i = 0; i < d->n_cells; i++) {
        Val *c = star_in_room(s, sizeof *c);
        *c = f[d->cells[i]];
        f[d->cells[i]] = val_of(V_CELL, c);
    }
    for (uint32_t i = 0; i < d->n_outer; i++) f[d->shared[i].here] = fun->outer[i];
    if (d->lambda) return !may_go(s, d->node) ? WRONG : ev(s, d->body, f);
    Flow how = run(s, d->body, f, &out);
    if (how == FAILED) return WRONG;
    if (how != BACK) out = star_none();
    if (fun->ret && !type_check(s, fun->ret, out)) { wrong_type(s, fun->ret, out, NULL); return how == BACK && s->back ? told(s, s->back) : WRONG; }
    return out;
}
static Val call_def(Star *s, const Fun *fun, const Given *g) {
    const Def *d = fun->def;
    if (!enter(s)) return WRONG;
    const bool first = !s->led;
    if (first) s->led = s->now;
    Mark m = mark(s);
    Val v = WRONG, *f = take(s, d->n_slots);
    if (f) {
        for (uint32_t i = 0; i < d->n_slots; i++) f[i] = UNSET;
        if (g->n == d->n_params && d->n_places == g->n && !g->n_named && !given(g->star) && !given(g->words)) { for (size_t i = 0; i < g->n; i++) put_at(&f[i], g->pos[i]); v = body(s, fun, f); }
        else if (bind(s, fun, g, f)) v = body(s, fun, f);
    }
    give_back(s, m);
    if (first) s->led = NULL;
    s->calls--;
    return v;
}
bool given_words(Star *s, const Given *g, Dict **out) {
    Dict *d = *out = dict_new(s, 0).dict;
    for (size_t i = 0; i < g->n_named; i++) dict_set(s, d, val_of(V_TEXT, g->names[i]), str_hash(g->names[i]), g->named[i]);
    if (!given(g->words)) return !s->failed;
    if (g->words.kind != V_DICT) { star_fail(s, "The argument provided for **kwargs is not a dictionary"); return false; }
    const Dict *w = g->words.dict;
    for (size_t i = 0; i < w->n; i++) {
        if (w->p[i].key.kind != V_TEXT) { star_fail(s, "The argument provided for *args is not an identifier"); return false; }
        if (dict_set(s, d, w->p[i].key, w->p[i].hash, w->p[i].value)) { star_fail(s, "Argument `%t` occurs more than once", text_of(w->p[i].key.text)); return false; }
    }
    return !s->failed;
}
bool given_places(Star *s, const Given *g, size_t least, size_t most, Val *out) {
    const Val *p = NULL; size_t n = 0;
    if (given(g->star) && !star_items(s, g->star, &p, &n)) return false;
    n += g->n;
    if (n < least || n > most) {
        if (least == most) star_fail(s, "Wrong number of positional arguments, expected %i, got %i", (int64_t)least, (int64_t)n);
        else star_fail(s, "Wrong number of positional arguments, expected between %i and %i, got %i", (int64_t)least, (int64_t)most, (int64_t)n);
        return false;
    }
    for (size_t i = 0; i < n; i++) put_at(&out[i], i < g->n ? g->pos[i] : p[i - g->n]);
    return true;
}
const Native star_in_RAW = {.name = "raw"}, star_in_LEN = {.name = "len"};
static void put_kinds(Buf *b, uint32_t how) {
    static const struct { uint32_t k; const char *name; } K[] = {{P_NONE, "None"}, {P_BOOL, "bool"}, {P_NUM, "float"}, {P_INT, "int"}, {P_NUM, "int"}, {P_TEXT, "str"}, {P_TEXTS, "tuple[str, ...]"}, {P_CALL, "typing.Callable"}};
    bool any = false;
    for (size_t i = 0; i < sizeof K / sizeof *K; i++) if ((how & K[i].k) && !(K[i].k == P_NUM && K[i].name[0] == 'i' && (how & P_INT))) { if (any) put_s(b, " | "); put_s(b, K[i].name); any = true; }
}
static bool allowed(Star *s, const Param *p, Val v) {
    uint32_t how = p->how & P_KINDS;
    if (!how) return true;
    switch (v.kind) {
        case V_TEXT: if (how & P_TEXT) return true; break;
        case V_INT: case V_BIG:
            if ((how & P_NUM) || ((how & P_INT) && in_32(v))) return true;
            if (how & P_INT) { star_fail(s, "Error unpacking value for parameter `%s` of type `%s", p->name, how & P_NONE ? "None | int" : "int"); return false; }
            break;
        case V_NUM: if (how & P_NUM) return true; break;
        case V_BOOL: if (how & P_BOOL) return true; break;
        case V_NONE: if (how & P_NONE) return true; break;
        case V_TUPLE: if (how & P_TEXTS) { bool ok = true; for (size_t i = 0; i < tuple_of(v)->n; i++) ok &= tuple_of(v)->p[i].kind == V_TEXT; if (ok) return true; } break;
        case V_DEF: case V_NATIVE: case V_BOUND: case V_PARTIAL: if (how & P_CALL) return true; break;
        case V_HOST: if ((how & P_CALL) && v.host->type->call) return true; break;
        default: break;
    }
    Buf b = {.s = s};
    put_kinds(&b, how);
    star_fail(s, "Type of parameter `%s` doesn't match, expected `%t`, actual `%e`", p->name, buf_text(&b), v);
    return false;
}
/// The arguments of the tool's own function, each where its Param is. The Rust has two ways, each with its own words.
static bool bind_native(Star *s, const Native *n, const Given *g, Val *a) {
    uint32_t places = 0, least = 0, rest = NO, words = NO, total = n->n; bool plain = true;
    for (uint32_t i = 0; i < total; i++) {
        uint32_t how = n->params[i].how;
        if (how & P_REST) rest = i;
        else if (how & P_WORDS) words = i;
        else if (!(how & P_NAMED)) { places++; if (!(how & P_OPT)) least = places; }
        if (!(how & (P_POS | P_WORDS)) || (how & P_REST)) plain = false;
    }
    if (plain) {
        if (words == NO) {
            if (g->n_named || (given(g->words) && !(g->words.kind == V_DICT && !g->words.dict->n))) {
                Dict *d;
                if (!given_words(s, g, &d)) return false;
                star_fail(s, "%s() has no option `%t`: what it takes is given by its place, with no name", n->name, text_of(d->p[0].key.text));
                return false;
            }
        }
        if (!given_places(s, g, least, places, a)) return false;
        if (words != NO) { Dict *d; if (!given_words(s, g, &d)) return false; a[words] = val_of(V_DICT, d); }
        return true;
    }
    List over = {0}; Dict *named = NULL; uint32_t next = 0; size_t lowest = SIZE_MAX;
    Text name = {n->name, strlen(n->name)};
    for (size_t i = 0; i < g->n; i++) { if (next < places) a[next++] = g->pos[i]; else if (!list_push(s, &over, g->pos[i])) return false; }
    #define FIND(text, k) for (k = 0; k < total && (k == rest || k == words || (n->params[k].how & P_POS) || !same_text((Text){n->params[k].name, strlen(n->params[k].name)}, text)); k++) {}
    for (size_t i = 0; i < g->n_named; i++) {
        uint32_t k;
        FIND(text_of(g->names[i]), k)
        if (k < total) { a[k] = g->named[i]; if (k < lowest) lowest = k; continue; }
        if (!named) named = dict_new(s, 0).dict;
        dict_set(s, named, val_of(V_TEXT, g->names[i]), str_hash(g->names[i]), g->named[i]);
    }
    if (given(g->star)) {
        const Val *p; size_t m;
        if (!star_items(s, g->star, &p, &m)) { s->failed = false; star_fail(s, "The argument provided for *args is not iterable"); return false; }
        for (size_t i = 0; i < m; i++) { if (next < places) a[next++] = p[i]; else if (!list_push(s, &over, p[i])) return false; }
    }
    if (next > lowest) { star_fail(s, "Argument `%s` occurs more than once", n->params[lowest].name); return false; }
    if (given(g->words)) {
        if (g->words.kind != V_DICT) { star_fail(s, "The argument provided for **kwargs is not a dictionary"); return false; }
        for (size_t i = 0; i < g->words.dict->n; i++) {
            const Pair *p = &g->words.dict->p[i]; uint32_t k; bool twice;
            if (p->key.kind != V_TEXT) { star_fail(s, "The argument provided for *args is not an identifier"); return false; }
            FIND(text_of(p->key.text), k)
            if (k < total) { twice = given(a[k]); a[k] = p->value; }
            else { if (!named) named = dict_new(s, 0).dict; twice = dict_set(s, named, p->key, p->hash, p->value); }
            if (twice) { star_fail(s, "Argument `%t` occurs more than once", text_of(p->key.text)); return false; }
        }
    }
    for (uint32_t k = next; k < total; k++) {
        uint32_t how = n->params[k].how;
        if (given(a[k]) || (how & (P_OPT | P_REST | P_WORDS))) continue;
        star_fail(s, how & P_NAMED ? "Missing named-only parameter `%s` for call to `%t`" : how & P_POS ? "Missing positional-only parameter `%s` for call to `%t`" : "Missing parameter `%s` for call to `%t`", n->params[k].name, name);
        return false;
    }
    if (rest != NO) a[rest] = star_tuple(s, over.p, over.n);
    else if (over.n) { star_fail(s, "Found %i extra positional argument(s) for call to %t", (int64_t)over.n, name); return false; }
    if (words != NO) a[words] = named ? val_of(V_DICT, named) : dict_new(s, 0);
    else if (named) {
        const char **has = star_in_room(s, (total + 1) * sizeof *has); size_t many = 0;
        for (uint32_t k = 0; k < total; k++) if (!(n->params[k].how & (P_REST | P_WORDS | P_POS))) has[many++] = n->params[k].name;
        return no_option(s, name, text_of(named->p[0].key.text), has, many);
    }
    return !s->failed;
}
/// The common call: arguments by place, as many as there are places for, and none missing. False is no mistake, only not this case.
static bool bind_quickly(const Native *n, const Given *g, Val *a) {
    if (g->n > n->n || g->n_named || given(g->star) || given(g->words)) return false;
    for (uint32_t i = 0; i < n->n; i++) {
        uint32_t how = n->params[i].how;
        if (how & (P_REST | P_WORDS) || (i < g->n ? how & P_NAMED : !(how & P_OPT))) return false;
        put_at(&a[i], i < g->n ? g->pos[i] : UNSET);
    }
    put_at(&a[n->n], UNSET);
    return true;
}
Val star_in_native(Star *s, const Native *n, Val self, const Given *g) {
    if (!enter(s)) return WRONG;
    Mark m = mark(s);
    Val v = WRONG;
    if (n->more == &star_in_RAW) { Val a = {.kind = V_UNSET, .any = (void *)(uintptr_t)g}; v = n->fn(s, self, &a, n); }
    else {
        Val *a = take(s, n->n + 1);
        if (a) {
            bool ok = bind_quickly(n, g, a);
            if (!ok) { for (uint32_t i = 0; i <= n->n; i++) a[i] = UNSET; ok = bind_native(s, n, g, a); }
            for (uint32_t i = 0; ok && i < n->n; i++) if (given(a[i]) && (n->params[i].how & P_KINDS) && !(n->params[i].how & (P_REST | P_WORDS))) ok = allowed(s, &n->params[i], a[i]);
            if (ok) v = n->fn(s, self, a, n);
            if (s->failed) v = WRONG;
        }
    }
    give_back(s, m);
    s->calls--;
    return v;
}
Val star_in_call(Star *s, Val f, const Given *g) {
    switch (f.kind) {
        case V_DEF: return call_def(s, f.any, g);
        case V_NATIVE: return star_in_native(s, f.any, UNSET, g);
        case V_BOUND: { const BoundTo *b = f.any; return star_in_native(s, b->of, b->self, g); }
        case V_PARTIAL: {
            // What was given first, then what is given now; a name given again counts.
            const Partial *p = f.any; Given o = {0}; Dict *d, *all = dict_new(s, 0).dict; const Val *rest = NULL; size_t m = 0;
            if (given(g->star) && !star_items(s, g->star, &rest, &m)) return WRONG;
            if (!given_words(s, g, &d) || !star_in_afford(s, p->pos->n + g->n + m, sizeof(Val))) return WRONG;
            for (size_t i = 0; i < d->n; i++) if (dict_get(s, p->named, d->p[i].key, d->p[i].hash)) return star_fail(s, "partial() got multiple values for argument `%t`", text_of(d->p[i].key.text));
            Val *q = star_in_room(s, (p->pos->n + g->n + m + 1) * sizeof *q);
            memcpy(q, p->pos->p, p->pos->n * sizeof *q);
            if (g->n) memcpy(q + p->pos->n, g->pos, g->n * sizeof *q);
            if (m) memcpy(q + p->pos->n + g->n, rest, m * sizeof *q);
            dict_copy(s, all, p->named);
            for (size_t i = 0; i < d->n; i++) dict_set(s, all, d->p[i].key, d->p[i].hash, d->p[i].value);
            o.pos = q; o.n = p->pos->n + g->n + m;
            if (all->n) o.words = val_of(V_DICT, all);
            if (!enter(s)) return WRONG;
            Val v = star_in_call(s, p->f, &o);
            s->calls--;
            return v;
        }
        case V_HOST:
            if (f.host->type->call) {
                Dict *d; const Val *rest = NULL; size_t m = 0;
                if (given(g->star) && !star_items(s, g->star, &rest, &m)) return WRONG;
                if (!given_words(s, g, &d) || !star_in_afford(s, g->n + m, sizeof(Val)) || !enter(s)) return WRONG;
                Val *q = star_in_room(s, (g->n + m + 1) * sizeof *q);
                if (g->n) memcpy(q, g->pos, g->n * sizeof *q);
                if (m) memcpy(q + g->n, rest, m * sizeof *q);
                Val v = f.host->type->call(s, f, q, g->n + m, val_of(V_DICT, d));
                s->calls--;
                return s->failed ? WRONG : v;
            }
            break;
        default: break;
    }
    return no_op(s, "call()", f, UNSET);
}
Val star_call(Star *s, Val f, const Val *args, size_t n) {
    // What is called back stands one call deeper, as in the Rust.
    if (s->failed || !enter(s)) return WRONG;
    Given g = {.pos = args, .n = n};
    Val v = star_in_call(s, f, &g);
    s->calls--;
    return v;
}

// ---- what gives a value
static Val ev_call(Star *s, const Node *n, Val *f) {
    Mark m = mark(s); Val v = WRONG, self = UNSET, fn = UNSET;
    const Node *to = n->a, *was = s->now;
    bool dot = to->kind == N_DOT;
    if (dot) { self = ev(s, to->a, f); if (wrong(self)) return self; }
    else {
        fn = ev(s, to, f);
        if (wrong(fn)) return fn;
        // len() is no call: it is asked for more than anything else, and stands no deeper.
        if (to->kind == N_CONST && fn.kind == V_NATIVE && ((const Native *)fn.any)->more == &star_in_LEN && n->n == 1 && n->slot == 1 && !n->c && !n->d) {
            v = ev(s, n->kids[0], f);
            if (wrong(v)) return v;
            v = star_in_length(s, v);
            return wrong(v) ? told(s, n) : v;
        }
    }
    Val *a = take(s, n->n);
    if (!a) return told(s, n);
    Given g = {.pos = a, .n = n->slot, .named = a + n->slot, .names = n->names + n->slot, .n_named = n->n - n->slot};
    for (uint32_t i = 0; i < n->n; i++) { a[i] = ev(s, n->kids[i], f); if (wrong(a[i])) goto end; }
    if (n->c) { g.star = ev(s, n->c, f); if (wrong(g.star)) goto end; }
    if (n->d) { g.words = ev(s, n->d, f); if (wrong(g.words)) goto end; }
    s->now = n;
    if (dot) {
        const Native *method; size_t k;
        const void *kind = type_methods(self, &k);
        if (kind && kind == n->seen) method = n->method;
        else {
            fn = get_attr(s, self, to->name, &method);
            if (method) { Node *w = (Node *)(uintptr_t)n; w->seen = kind; w->method = method; }
        }
        if (method) { v = star_in_native(s, method, self, &g); goto end; }
        if (!given(fn)) { no_attr(s, self, to->name); goto end; }
        if (wrong(fn)) goto end;
    }
    v = star_in_call(s, fn, &g);
end:
    if (wrong(v) || s->failed) v = told(s, n);
    else if (dot && v.kind == V_HOST && v.host->type->alone && (self.kind == V_SPACE || (self.kind == V_HOST && self.host != v.host && self.host->type->alone))) { s->made = n; s->made_of = self; }
    s->now = was;
    give_back(s, m);
    return v;
}
/// The loops of a comprehension from the i-th on.
static bool loops(Star *s, const Node *n, uint32_t i, Val *f, Val out) {
    if (i == n->n) {
        Val k = ev(s, n->a, f);
        if (wrong(k)) return false;
        if (n->kind == N_LISTS) return list_push(s, out.list, k);
        Val v = ev(s, n->b, f); uint32_t h;
        if (wrong(v)) return false;
        if (!hash_of(s, k, &h)) { told(s, n->a); return false; }
        dict_set(s, out.dict, k, h, v);
        return !s->failed;
    }
    const Node *c = n->kids[i];
    if (c->kind == N_WHERE) { Val v = ev(s, c->a, f); return !wrong(v) && (!star_in_truth(v) || loops(s, n, i + 1, f, out)); }
    Val over = ev(s, c->b, f), v; Walk w; bool ok = true;
    if (wrong(over)) return false;
    if (low(s) || !star_in_walk(s, &w, over)) { told(s, c->b); return false; }
    while (ok && walk_next(s, &w, &v)) ok = set(s, c->a, v, f) && loops(s, n, i + 1, f, out);
    walk_end(&w);
    if (ok && s->failed) told(s, c->b);
    return ok && !s->failed;
}
static Val ev_op(Star *s, const Node *n, Val *f) {
    Val a = ev(s, n->a, f);
    if (wrong(a)) return a;
    if (n->op == OP_AND) return star_in_truth(a) ? ev(s, n->b, f) : a;
    if (n->op == OP_OR) return star_in_truth(a) ? a : ev(s, n->b, f);
    Val b = ev(s, n->b, f);
    if (wrong(b)) return b;
    if (a.kind == V_INT && b.kind == V_INT) {
        int64_t o;
        switch (n->op) {
            case OP_ADD: if (!__builtin_add_overflow(a.i, b.i, &o)) return star_int(o); break;
            case OP_SUB: if (!__builtin_sub_overflow(a.i, b.i, &o)) return star_int(o); break;
            case OP_MUL: if (!__builtin_mul_overflow(a.i, b.i, &o)) return star_int(o); break;
            case OP_LT: return star_bool(a.i < b.i);
            case OP_GT: return star_bool(a.i > b.i);
            case OP_LE: return star_bool(a.i <= b.i);
            case OP_GE: return star_bool(a.i >= b.i);
            case OP_EQ: return star_bool(a.i == b.i);
            case OP_NE: return star_bool(a.i != b.i);
            default: break;
        }
    } else if (a.kind == V_NUM && b.kind == V_NUM) {
        switch (n->op) {
            case OP_ADD: return star_num(a.d + b.d);
            case OP_SUB: return star_num(a.d - b.d);
            case OP_MUL: return star_num(a.d * b.d);
            default: break;
        }
    }
    Val v = val_op(s, n->op, a, b);
    return wrong(v) ? told(s, n) : v;
}
static Val ev_slow(Star *s, const Node *n, Val *f) {
    if (low(s)) return told(s, n);
    switch (n->kind) {
        case N_TUPLE: case N_LIST: {
            Tuple *t = NULL; List *l = NULL; Val *p, v;
            if (n->kind == N_TUPLE) { t = star_in_room(s, sizeof *t + n->n * sizeof(Val)); t->n = n->n; p = t->p; v = val_of(V_TUPLE, t); }
            else { l = star_in_room(s, sizeof *l); l->p = p = n->n ? star_in_room(s, n->n * sizeof(Val)) : NULL; l->n = l->cap = n->n; v = val_of(V_LIST, l); }
            for (uint32_t i = 0; i < n->n; i++) { p[i] = ev(s, n->kids[i], f); if (wrong(p[i])) return p[i]; }
            return v;
        }
        case N_DICT: {
            Mark m = mark(s); Val *p = take(s, n->n), o = dict_new(s, n->n / 2);
            if (!p) return told(s, n);
            for (uint32_t i = 0; i < n->n; i++) { p[i] = ev(s, n->kids[i], f); if (wrong(p[i])) { give_back(s, m); return WRONG; } }
            for (uint32_t i = 0; i < n->n && !wrong(o); i += 2) {
                uint32_t h;
                if (!hash_of(s, p[i], &h) || (dict_set(s, o.dict, p[i], h, p[i + 1]) && !wrong(star_fail(s, "Dictionary key repeated for `%v`", p[i]))) || s->failed) o = told(s, n->kids[i]);
            }
            give_back(s, m);
            return o;
        }
        case N_LISTS: case N_DICTS: {
            Val o = n->kind == N_LISTS ? star_list(s, NULL, 0) : dict_new(s, 0);
            return loops(s, n, 0, f, o) ? o : told(s, n);
        }
        case N_LAMBDA: { Val o; return def_at(s, n, f, &o) ? o : WRONG; }
        case N_DOT: {
            Val a = ev(s, n->a, f); const Native *m;
            if (wrong(a)) return a;
            Val v = get_attr(s, a, n->name, &m);
            if (m) { BoundTo *b = star_in_room(s, sizeof *b); b->of = m; b->self = a; return val_of(V_BOUND, b); }
            // `op`: it stands in a type.
            if (!given(v) && n->op) { star_fail(s, "Operation `.%t` not supported on type `%y`", text_of(n->name), a); tell_at(s, n->to - (uint32_t)n->name->n, n->to); return WRONG; }
            if (!given(v)) v = no_attr(s, a, n->name);
            return wrong(v) ? told(s, n) : v;
        }
        case N_INDEX2: {
            Val a = ev(s, n->a, f), b, c;
            if (wrong(a) || wrong(b = ev(s, n->b, f)) || wrong(c = ev(s, n->c, f))) return WRONG;
            Val v = type_index(s, a, b, c);
            if (!given(v)) v = no_op(s, "[,]", a, UNSET);
            return wrong(v) ? told(s, n) : v;
        }
        case N_SLICE: {
            Val a = ev(s, n->a, f), b = UNSET, c = UNSET, d = UNSET;
            if (wrong(a) || (n->b && wrong(b = ev(s, n->b, f))) || (n->c && wrong(c = ev(s, n->c, f))) || (n->d && wrong(d = ev(s, n->d, f)))) return WRONG;
            Val v = get_slice(s, a, b, c, d);
            return wrong(v) ? told(s, n) : v;
        }
        case N_MINUS: case N_PLUS: case N_BNOT: {
            Val a = ev(s, n->a, f);
            if (wrong(a)) return a;
            Val v = val_sign(s, n->kind == N_MINUS ? OP_MINUS : n->kind == N_PLUS ? OP_PLUS : OP_BNOT, a);
            return wrong(v) ? told(s, n) : v;
        }
        case N_ELLIPSIS: return (Val){.kind = V_ELLIPSIS};
        default: give_up("a part of a recipe's tree that gives no value");
    }
}
static Val ev(Star *s, const Node *n, Val *f) {
    switch (n->kind) {
        case N_CONST: return n->val;
        case N_LOCAL: {
            Val v = f[n->slot];
            if (__builtin_expect(v.kind == V_CELL, 0)) v = *(const Val *)v.any;
            return __builtin_expect(v.kind != V_UNSET, 1) ? v : never_set(s, n, n->name);
        }
        case N_MODULE: { Val v = s->module[n->slot]; return __builtin_expect(v.kind != V_UNSET, 1) ? v : never_set(s, n, n->name); }
        case N_OP: return low(s) ? told(s, n) : ev_op(s, n, f);
        case N_CALL: return low(s) ? told(s, n) : ev_call(s, n, f);
        case N_INDEX: {
            Val a = ev(s, n->a, f), i;
            if (wrong(a) || wrong(i = ev(s, n->b, f))) return WRONG;
            if (a.kind == V_LIST && i.kind == V_INT && i.i >= 0 && (uint64_t)i.i < a.list->n) return a.list->p[i.i];
            Val v = get_at(s, a, i);
            return wrong(v) ? told(s, n) : v;
        }
        case N_NOT: { Val a = ev(s, n->a, f); return wrong(a) ? a : star_bool(!star_in_truth(a)); }
        case N_IF: { Val a = ev(s, n->a, f); return wrong(a) ? a : ev(s, star_in_truth(a) ? n->b : n->c, f); }
        default: return ev_slow(s, n, f);
    }
}

// ---- what does something
static bool change(Star *s, const Node *n, Val *f) {
    const Node *to = n->a; Val a, i, was, b, v;
    switch (to->kind) {
        case N_INDEX:
            if (wrong(a = ev(s, to->a, f)) || wrong(i = ev(s, to->b, f))) return false;
            if (wrong(was = get_at(s, a, i))) return told(s, n), false;
            if (wrong(b = ev(s, n->b, f))) return false;
            if (wrong(v = val_change(s, n->op, was, b)) || !set_at(s, a, i, v)) return told(s, n), false;
            return true;
        case N_DOT: {
            const Native *m;
            if (wrong(a = ev(s, to->a, f))) return false;
            was = get_attr(s, a, to->name, &m);
            if (!given(was) && !m) was = no_attr(s, a, to->name);
            if (wrong(was)) return told(s, n), false;
            if (m) { BoundTo *q = star_in_room(s, sizeof *q); q->of = m; q->self = a; was = val_of(V_BOUND, q); }
            if (wrong(b = ev(s, n->b, f))) return false;
            if (!wrong(val_change(s, n->op, was, b))) star_fail(s, "Operation `.%t=` not supported on type `%y`", text_of(to->name), a);
            return told(s, n), false;
        }
        default: {
            Val *at = to->kind == N_LOCAL ? cell_or(&f[to->slot]) : &s->module[to->slot];
            if (at->kind == V_UNSET) return never_set(s, n, to->name), false;
            was = *at;
            if (wrong(b = ev(s, n->b, f))) return false;
            if (was.kind == V_INT && b.kind == V_INT && n->op == OP_ADD) { int64_t o; if (!__builtin_add_overflow(was.i, b.i, &o)) { at->i = o; at->kind = V_INT; return true; } }
            if (wrong(v = val_change(s, n->op, was, b))) return told(s, n), false;
            *at = v;
            return true;
        }
    }
}
static bool may_go(Star *s, const Node *n) {
    if (__builtin_expect(s->unread_call != NULL, 0)) { star_fail(s, STAR_STOPPED); told(s, n); return false; }
    s->ran[s->n_ran % RAN].from = n->from; s->ran[s->n_ran++ % RAN].to = n->to;
    s->steps++;
    if (s->steps > s->rules.steps)
        star_fail(s, "the recipe ran %i statements without finishing; a loop is too long or never ends (RELAY_ART_EVAL_STEPS raises the limit)", (int64_t)s->rules.steps);
    if (s->steps <= s->rules.steps && tick(s)) return true;
    told(s, n);
    return false;
}
static Flow run(Star *s, const Node *n, Val *f, Val *out) {
    if (n->kind == N_BLOCK) {
        for (uint32_t i = 0; i < n->n; i++) { Flow w = run(s, n->kids[i], f, out); if (w != GO) return w; }
        return GO;
    }
    if (n->kind == N_PASS) return GO;
    if (!may_go(s, n) || (low(s) && wrong(told(s, n)))) return FAILED;
    switch (n->kind) {
        case N_EXPR:
            s->made = NULL;
            if (wrong(ev(s, n->a, f))) return FAILED;
            // `s.bevel(.02)` by itself, where `s = s.bevel(.02)` was meant.
            if (s->lost && !s->book && s->made && s->made == n->a) { const Node *was = s->now; s->now = n->a; s->lost(s, text_of(n->a->a->name), s->made_of); s->now = was; }
            return GO;
        case N_ASSIGN: {
            Val v = ev(s, n->b, f);
            if (wrong(v)) return FAILED;
            if (n->c) {
                const Type *ty = type_at(s, n->c, f);
                if (ty && !type_check(s, ty, v)) { wrong_type(s, ty, v, NULL); ty = NULL; }
                if (!ty) { told(s, n->c); return FAILED; }
            }
            return set(s, n->a, v, f) ? GO : FAILED;
        }
        case N_CHANGE: return change(s, n, f) ? GO : FAILED;
        case N_BRANCH: {
            Val v = ev(s, n->a, f);
            if (wrong(v)) return FAILED;
            return star_in_truth(v) ? run(s, n->b, f, out) : n->c ? run(s, n->c, f, out) : GO;
        }
        case N_FOR: {
            Val over = ev(s, n->b, f), v; Walk w; Flow how = GO;
            if (wrong(over)) return FAILED;
            if (!star_in_walk(s, &w, over)) { told(s, n); return FAILED; }
            while (walk_next(s, &w, &v)) {
                if (!set(s, n->a, v, f)) { how = FAILED; break; }
                how = run(s, n->c, f, out);
                if (how == NEXT || how == GO) { how = GO; continue; }
                if (how == BROKE) how = GO;
                break;
            }
            walk_end(&w);
            if (s->failed) { told(s, n); return FAILED; }
            return how;
        }
        case N_DEF: { Val v; return def_at(s, n, f, &v) && set(s, n->a, v, f) ? GO : FAILED; }
        case N_RETURN: s->back = n; *out = n->a ? ev(s, n->a, f) : star_none(); return wrong(*out) ? FAILED : BACK;
        case N_BREAK: return BROKE;
        case N_CONTINUE: return NEXT;
        case N_LOAD: star_fail(s, "No imports are available, you tried `%t` (no call to `Evaluator.set_loader`)", text_of(n->a->val.text)); told(s, n); return FAILED;
        default: give_up("a part of a recipe's tree that does nothing");
    }
}

// ---- a run
StarRules star_rules(void) { return (StarRules){.steps = 50000000, .seconds = 60., .bytes = (size_t)2 << 30, .calls = 200, .deep = 3000, .nest = 200, .stack = 1 << 20, .file = "recipe.star"}; }
Star *star_open(Mem *mem, const StarRules *rules) {
    size_t cap = 0;
    Star *s = mem_grow(mem, NULL, &cap, 1, sizeof *s);
    s->mem = mem; s->rules = rules ? *rules : star_rules();
    s->empty = star_in_room(s, sizeof *s->empty);
    for (int i = 0; i < 128; i++) { Str *t = star_in_room(s, sizeof *t + 1); t->n = t->chars = 1; t->p[0] = (char)i; s->letters[i] = t; }
    s->file = str_make(s, (Text){s->rules.file, strlen(s->rules.file)});
    lib_give(s);
    return s;
}
static void lines(Star *s) {
    StarWrong *w = &s->wrong;
    if (w->at) { w->line = w->col = 1; for (uint32_t i = 0; i < w->from && i < s->text.n; i++) if (s->text.p[i] == '\n') { w->line++; w->col = 1; } else w->col += ((uint8_t)s->text.p[i] & 0xC0) != 0x80; }
}
static bool begin(Star *s, const char *text, size_t n, Node **tree, Def *module) {
    StarWrong too = {0};
    s->text = (Text){text, n}; s->failed = s->spent = false; s->wrong = (StarWrong){0}; s->steps = 0; s->until = 0.; s->now = s->led = NULL;
    s->floor = (const char *)__builtin_frame_address(0) - s->rules.stack;
    s->line_n = 1;
    for (size_t i = 0; i < n; i++) s->line_n += text[i] == '\n';
    s->line_at = star_in_room(s, s->line_n * sizeof *s->line_at);
    s->line_at[0] = 0;
    for (size_t i = 0, k = 1; i < n && k < s->line_n; i++) if (text[i] == '\n') s->line_at[k++] = (uint32_t)i + 1;
    *tree = star_in_parse(s, &too);
    if (*tree && too.wrong) { s->wrong = too; s->failed = true; }
    return *tree && !s->failed && star_in_check(s, *tree, module);
}
bool star_reads(Star *s, const char *text, size_t n) {
    Node *tree; Def module = {0};
    bool ok = begin(s, text, n, &tree, &module);
    lines(s);
    return ok;
}
bool star_run(Star *s, const char *text, size_t n) {
    Node *tree; Def module = {0}; Val out;
    if (begin(s, text, n, &tree, &module)) {
        s->calls = 1;
        Val *f = take(s, module.n_slots + 1);
        if (f) {
            memset(f, 0, (module.n_slots + 1) * sizeof *f);
            for (uint32_t i = 0; i < module.n_cells; i++) f[module.cells[i]] = val_of(V_CELL, star_in_room(s, sizeof(Val)));
            run(s, tree, f, &out);
        }
        s->calls = 0;
    }
    lines(s);
    return !s->failed;
}

// ---- texts of the tool's own
/// What of a run is of the text it runs; `s->text` and its lines stay the recipe's all the while, so that every place told is in it.
typedef struct { Val *module; Str **module_names; size_t n_module, n_ran; const Node *now, *led, *back; const StarBook *book; char ran[sizeof ((Star *)0)->ran]; } Page;
static Page opened(Star *s, StarBook *b) {
    Page p = {s->module, s->module_names, s->n_module, s->n_ran, s->now, s->led, s->back, s->book, {0}};
    memcpy(p.ran, s->ran, sizeof p.ran);
    s->module = b->module; s->module_names = b->module_names; s->n_module = b->n_module;
    if (!s->book) { b->now = s->now; b->led = s->led; s->book = b; }
    s->led = NULL;
    return p;
}
static void closed(Star *s, StarBook *b, const Page *p) {
    if (s->unread_call && !s->failed) star_fail(s, STAR_STOPPED);
    if (s->failed) {
        StarWrong *w = &s->wrong; uint32_t line = 1;
        for (uint32_t i = 0; w->at && i < w->from && i < b->text.n; i++) line += b->text.p[i] == '\n';
        Buf o = {.s = s};
        put_s(&o, b->name); put_s(&o, ", line "); put_int(&o, star_int(line), 10, false); put_s(&o, ": "); star_in_put(&o, w->why.p, w->why.n);
        // Whoever runs the recipe looks for an option of its own to tell of, and this one is the book's.
        if (s->unread_call) { put_s(&o, ": "); put_s(&o, s->unread_call); put_s(&o, "() "); put_s(&o, s->unread_option); }
        s->unread_call = NULL;
        w->why = buf_text(&o);
        w->at = p->now != NULL;
        if (p->now) { w->from = p->now->from; w->to = p->now->to; }
    }
    s->module = p->module; s->module_names = p->module_names; s->n_module = p->n_module; s->n_ran = p->n_ran; s->now = p->now; s->led = p->led; s->back = p->back; s->book = p->book;
    memcpy(s->ran, p->ran, sizeof p->ran);
}
StarBook *star_book(Star *s, const char *name, const char *text, size_t n) {
    if (s->failed) return NULL;
    StarBook *b = star_in_room(s, sizeof *b);
    const Text was = s->text; uint32_t *const line_at = s->line_at; const size_t line_n = s->line_n;
    Node *tree; Def module = {0}; StarWrong too = {0}; Val out;
    *b = (StarBook){.name = name, .text = {text, n}};
    Page p = opened(s, b);
    s->text = b->text;
    tree = star_in_parse(s, &too);
    if (tree && too.wrong) { s->wrong = too; s->failed = true; }
    const bool ok = tree && !s->failed && star_in_check(s, tree, &module);
    s->text = was; s->line_at = line_at; s->line_n = line_n;
    if (ok) {
        b->module = s->module; b->module_names = s->module_names; b->n_module = s->n_module;
        Mark m = mark(s);
        Val *f = take(s, module.n_slots + 1);
        if (f) {
            for (uint32_t i = 0; i <= module.n_slots; i++) f[i] = UNSET;
            for (uint32_t i = 0; i < module.n_cells; i++) f[module.cells[i]] = val_of(V_CELL, star_in_room(s, sizeof(Val)));
            run(s, tree, f, &out);
        }
        give_back(s, m);
    }
    closed(s, b, &p);
    return s->failed ? NULL : b;
}
Val star_book_has(const StarBook *b, const char *name) {
    const Text t = {name, strlen(name)};
    for (size_t i = 0; i < b->n_module; i++) if (same_text(text_of(b->module_names[i]), t)) return b->module[i];
    return UNSET;
}
bool star_book_runs(const Star *s) { return s->book != NULL; }
Val star_book_call(Star *s, StarBook *b, const char *name, const Val *args, size_t n) {
    if (s->failed) return WRONG;
    Val f = star_book_has(b, name);
    if (!given(f)) return star_fail(s, "%s has no %s()", b->name, name);
    Page p = opened(s, b);
    Val v = star_call(s, f, args, n);
    closed(s, b, &p);
    return s->failed ? WRONG : v;
}
const StarWrong *star_wrong(const Star *s) { return &s->wrong; }
/// The line, from 0, that a place in the text is on: the last that begins no later.
static size_t line_of(const Star *s, uint32_t at) {
    size_t lo = 0, hi = s->line_n;
    while (hi - lo > 1) { size_t mid = lo + (hi - lo) / 2; if (s->line_at[mid] <= at) lo = mid; else hi = mid; }
    return lo;
}
void star_here(const Star *s, uint32_t *line, uint32_t *col) {
    const Node *now = s->book ? s->book->now : s->now;
    *line = *col = 0;
    if (!now) return;
    size_t lo = line_of(s, now->from);
    *line = (uint32_t)lo + 1; *col = 1;
    for (uint32_t i = s->line_at[lo]; i < now->from; i++) *col += ((uint8_t)s->text.p[i] & 0xC0) != 0x80;
}
uint32_t star_led(const Star *s) { const Node *led = s->book ? s->book->led : s->led; return led ? (uint32_t)line_of(s, led->from) + 1 : 0; }
size_t star_steps(const Star *s) { return s->steps; }
void *star_of(Star *s) { return s->of; }
void star_keep(Star *s, void *of) { s->of = of; }
void star_told_lost(Star *s, void (*lost)(Star *s, Text call, Val of)) { s->lost = lost; }
