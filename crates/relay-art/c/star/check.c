// What starlark-rust checks before a recipe runs: where break, return and * may stand (syntax/validate.rs, syntax/def.rs),
// and what every name means (eval/compiler/scope.rs). Here names become numbers of places, and calls get their arguments sorted.
#include <stdlib.h>
#include "star/in.h"

// ---- where things may stand
typedef struct { Star *s; bool top, loop, def; } Where;
static bool params_ok(Star *s, const Node *n) {
    enum { FREE, STAR, WORDS } at = FREE;
    bool optional = false; const Node *star = NULL, *next = NULL;
    Val seen = {0};
    #define NO_GOOD(p, why) return fail_at(s, (p)->from, (p)->to, why), false
    for (uint32_t i = 0; i < n->n; i++) if (n->kids[i]->kind == N_SLASH) NO_GOOD(n->kids[i], "/ positional-only-arguments is not allowed in this dialect");
    for (uint32_t i = 0; i < n->n; i++) {
        const Node *p = n->kids[i];
        if (star && !next) next = p;
        if (p->name) {
            if (!seen.kind) seen = star_dict(s);
            if (dict_set(s, seen.dict, val_of(V_TEXT, p->name), str_hash(p->name), star_none())) NO_GOOD(p, "duplicated parameter name");
        }
        if (p->kind == N_PARAM) {
            if (at == WORDS) NO_GOOD(p, "Parameter after kwargs");
            if (!p->a && optional && at == FREE) NO_GOOD(p, "positional parameter after non positional");
            if (p->a) optional = true;
        } else if (p->kind == N_KWARGS) {
            if (at == WORDS) NO_GOOD(p, "Multiple kwargs dictionary in parameters");
            at = WORDS;
        } else {
            if (at != FREE) NO_GOOD(p, "Args parameter after another args or kwargs parameter");
            at = STAR;
            if (p->kind == N_BARE_STAR) star = p;
        }
    }
    if (star && !next) NO_GOOD(star, "`*` parameter must not be last");
    if (star && next->kind != N_PARAM) NO_GOOD(next, "`*` must be followed by named parameter");
    return !s->failed;
}
static bool places(Star *s, const Node *n, bool top, bool loop, bool def) {
    if (!n) return true;
    if (low(s)) return false;
    switch (n->kind) {
        case N_DEF: return params_ok(s, n) && places(s, n->b, false, false, true);
        case N_FOR: return places(s, n->c, false, true, def);
        case N_BRANCH: return places(s, n->b, false, loop, def) && places(s, n->c, false, loop, def);
        case N_BREAK: if (!loop) NO_GOOD(n, "`break` cannot be used outside of a `for` loop"); return true;
        case N_CONTINUE: if (!loop) NO_GOOD(n, "`continue` cannot be used outside of a `for` loop"); return true;
        case N_RETURN: if (!def) NO_GOOD(n, "`return` cannot be used outside of a `def` function"); return true;
        case N_LOAD: if (!top) NO_GOOD(n, "`load` must only occur at the top of a module"); return true;
        case N_BLOCK: for (uint32_t i = 0; i < n->n; i++) if (!places(s, n->kids[i], top, loop, def)) return false; return true;
        default: return true;
    }
}
/// The lambdas, wherever they stand.
static bool lambdas(Star *s, const Node *n) {
    if (!n) return true;
    if (low(s) || (n->kind == N_LAMBDA && !params_ok(s, n))) return false;
    // In the order of the text, but a function's parameters come before its body, and what a loop sets before what it runs over.
    if (n->kind == N_DEF || n->kind == N_LAMBDA) {
        for (uint32_t i = 0; i < n->n; i++) if (!lambdas(s, n->kids[i]->b) || !lambdas(s, n->kids[i]->a)) return false;
        return lambdas(s, n->c) && lambdas(s, n->b);
    }
    if (n->kind == N_ASSIGN) return lambdas(s, n->a) && lambdas(s, n->c) && lambdas(s, n->b);
    bool first = n->kind == N_LISTS || n->kind == N_DICTS || n->kind == N_CALL;
    if (first && (!lambdas(s, n->a) || !lambdas(s, n->b))) return false;
    for (uint32_t i = 0; i < n->n; i++) if (!lambdas(s, n->kids[i])) return false;
    return first || (lambdas(s, n->a) && lambdas(s, n->b) && lambdas(s, n->c) && lambdas(s, n->d));
}

// ---- what names mean
typedef struct Scope { struct Scope *up; Def *def; Dict names; uint32_t cap_slots, cap_cells, cap_shared; } Scope;    // names: to their slot, none where a comprehension's is over
typedef struct { Star *s; Dict module; Scope *in; } Names;

static uint32_t slot_new(Star *s, Scope *c, Str *name) {
    Def *d = c->def;
    if (d->n_slots == c->cap_slots) {
        c->cap_slots = c->cap_slots ? c->cap_slots * 2 : 8;
        Str **q = star_in_room(s, c->cap_slots * sizeof *q);
        if (d->n_slots) memcpy(q, d->slot_names, d->n_slots * sizeof *q);
        d->slot_names = q;
    }
    d->slot_names[d->n_slots] = name;
    return d->n_slots++;
}
static bool slot_of(const Scope *c, Str *name, uint32_t *slot) {
    const Pair *p = dict_text(&c->names, name);
    if (!p || p->value.kind != V_INT) return false;
    *slot = (uint32_t)p->value.i;
    return true;
}
static void name_is(Star *s, Dict *d, Str *name, Val v) { dict_set(s, d, val_of(V_TEXT, name), str_hash(name), v); }
static void define(Names *w, Str *name) {
    uint32_t slot;
    if (!w->in) { if (!dict_text(&w->module, name)) name_is(w->s, &w->module, name, star_int((int64_t)w->module.n)); }
    else if (!slot_of(w->in, name, &slot)) { slot = slot_new(w->s, w->in, name); name_is(w->s, &w->in->names, name, star_int(slot)); }
}
static void defines(Names *w, const Node *n) {
    if (!n || low(w->s)) return;
    switch (n->kind) {
        case N_NAME: define(w, n->name); break;
        case N_TUPLE: case N_LIST: case N_BLOCK: case N_LOAD: for (uint32_t i = 0; i < n->n; i++) defines(w, n->kids[i]); break;
        case N_ASSIGN: case N_CHANGE: case N_DEF: defines(w, n->a); break;
        case N_FOR: defines(w, n->a); defines(w, n->c); break;
        case N_BRANCH: defines(w, n->b); defines(w, n->c); break;
        default: break;
    }
}
static void make_cell(Star *s, Scope *c, uint32_t slot) {
    Def *d = c->def;
    for (uint32_t i = 0; i < d->n_cells; i++) if (d->cells[i] == slot) return;
    for (uint32_t i = 0; i < d->n_outer; i++) if (d->shared[i].here == slot) return;
    if (d->n_cells == c->cap_cells) {
        c->cap_cells = c->cap_cells ? c->cap_cells * 2 : 4;
        uint32_t *q = star_in_room(s, c->cap_cells * 4);
        if (d->n_cells) memcpy(q, d->cells, d->n_cells * 4);
        d->cells = q;
    }
    d->cells[d->n_cells++] = slot;
}
/// The slot of a name of this function or one it stands in; those between take it over.
static bool find(Star *s, Scope *c, Str *name, uint32_t *slot) {
    if (!c) return false;
    if (slot_of(c, name, slot)) return true;
    uint32_t outer;
    if (!find(s, c->up, name, &outer)) return false;
    make_cell(s, c->up, outer);
    Def *d = c->def;
    *slot = slot_new(s, c, name);
    name_is(s, &c->names, name, star_int(*slot));
    if (d->n_outer == c->cap_shared) {
        c->cap_shared = c->cap_shared ? c->cap_shared * 2 : 4;
        void *q = star_in_room(s, c->cap_shared * sizeof *d->shared);
        if (d->n_outer) memcpy(q, d->shared, d->n_outer * sizeof *d->shared);
        d->shared = q;
    }
    d->shared[d->n_outer].outer = outer;
    d->shared[d->n_outer++].here = *slot;
    return true;
}
/// How many letters must change, up to `most`; more than that is most + 1.
static size_t far(Text a, Text b, size_t most) {
    if (a.n > b.n + most || b.n > a.n + most) return most + 1;
    if (a.n > 200) return same_text(a, b) ? 0 : most + 1;
    size_t row[208];
    for (size_t j = 0; j <= b.n; j++) row[j] = j;
    for (size_t i = 1; i <= a.n; i++) {
        size_t diag = row[0];
        row[0] = i;
        for (size_t j = 1; j <= b.n; j++) {
            size_t was = row[j], o = diag + (a.p[i - 1] != b.p[j - 1]);
            if (row[j - 1] + 1 < o) o = row[j - 1] + 1;
            if (was + 1 < o) o = was + 1;
            row[j] = o; diag = was;
        }
    }
    return row[b.n];
}
typedef struct { Text name, best; size_t most, d; } Near;
static void nearer(Near *n, Text t) {
    size_t d = far(n->name, t, n->most);
    if (d <= n->most && d < n->d) { n->d = d; n->best = t; }
}
static Near near_to(Str *name) { return (Near){.name = text_of(name), .most = name->n == 0 ? 0 : name->n <= 2 ? 1 : 2, .d = SIZE_MAX}; }
const char *near_name(Str *name, const char *const *names, size_t n) {
    Near o = near_to(name); const char *best = NULL;
    if (name->n) for (size_t i = 0; i < n; i++) { size_t was = o.d; nearer(&o, (Text){names[i], strlen(names[i])}); if (o.d != was) best = names[i]; }
    return best;
}
static bool ident(Names *w, Node *n, bool in_type) {
    Star *s = w->s; uint32_t slot;
    if (find(s, w->in, n->name, &slot)) {
        if (in_type) { fail_at(s, n->from, n->to, "Identifiers in type expressions can only refer globals or builtins: `%t`", text_of(n->name)); return false; }
        n->kind = N_LOCAL; n->slot = slot;
        return true;
    }
    const Pair *p = dict_text(&w->module, n->name);
    if (p) { n->kind = N_MODULE; n->slot = (uint32_t)p->value.i; return true; }
    p = dict_text(&s->globals, n->name);
    if (p) { n->kind = N_CONST; n->val = p->value; return true; }
    Near near = near_to(n->name);
    for (const Scope *c = w->in; c; c = c->up) for (size_t i = 0; i < c->names.n; i++) if (c->names.p[i].value.kind == V_INT) nearer(&near, text_of(c->names.p[i].key.text));
    for (size_t i = 0; i < w->module.n; i++) nearer(&near, text_of(w->module.p[i].key.text));
    for (size_t i = 0; i < s->globals.n; i++) nearer(&near, text_of(s->globals.p[i].key.text));
    if (near.best.n && near.name.n) fail_at(s, n->from, n->to, "Variable `%t` not found, did you mean `%t`?", near.name, near.best);
    else fail_at(s, n->from, n->to, "Variable `%t` not found", near.name);
    return false;
}
static bool meant(Names *w, Node *n, bool in_type);
static bool all(Names *w, Node *const *k, uint32_t n, bool in_type) { for (uint32_t i = 0; i < n; i++) if (!meant(w, k[i], in_type)) return false; return true; }

static bool function(Names *w, Node *n) {
    Star *s = w->s;
    Def *d = star_in_room(s, sizeof *d);
    Scope c = {.up = w->in, .def = d};
    n->def = d; d->node = n; d->lambda = n->kind == N_LAMBDA; d->rest = d->words = NO; d->ret = d->lambda ? NULL : n->c;
    d->name = d->lambda ? str_word(s, T("lambda")) : n->name;
    Buf b = {.s = s};
    star_in_put(&b, s->file->p, s->file->n); put_c(&b, '.'); star_in_put(&b, d->name->p, d->name->n);
    d->full = buf_text(&b);
    d->params = star_in_room(s, (n->n + 1) * sizeof *d->params);
    bool named = false;
    for (uint32_t i = 0; i < n->n; i++) {
        Node *p = n->kids[i];
        if (p->kind == N_BARE_STAR) { named = true; continue; }
        if (p->kind == N_ARGS) { d->rest = d->n_params; named = true; }
        else if (p->kind == N_KWARGS) d->words = d->n_params;
        else if (!named) d->n_places++;
        if (p->b) d->typed = true;
        d->params[d->n_params++] = (Slot){.name = p->name, .deflt = p->a, .type = p->b, .from = p->from, .named = named};
    }
    if (d->ret) d->typed = true;
    // What stands in the head is meant where the function is made.
    for (uint32_t i = 0; i < d->n_params; i++) if (!meant(w, d->params[i].type, true) || !meant(w, d->params[i].deflt, false)) return false;
    if (!meant(w, d->ret, true)) return false;
    w->in = &c;
    for (uint32_t i = 0; i < d->n_params; i++) define(w, d->params[i].name);
    d->body = n->b;
    if (!d->lambda) defines(w, n->b);
    bool ok = !s->failed && meant(w, n->b, false);
    w->in = c.up;
    return ok;
}
// The Rust works out beforehand what it can. It shows only in where a mistake is told, and in an empty text that it lets be walked over.
static bool simple(const Node *n) { return n->kind == N_CONST && (n->val.kind == V_INT || n->val.kind == V_NUM || n->val.kind == V_BOOL || n->val.kind == V_NONE || n->val.kind == V_TEXT); }
static void fold(Star *s, Node *n) {
    bool one = n->kind != N_OP;
    if (s->failed || !simple(n->a) || (!one && !simple(n->b))) return;
    Val v = one ? val_sign(s, n->kind == N_MINUS ? OP_MINUS : n->kind == N_PLUS ? OP_PLUS : OP_BNOT, n->a->val) : val_op(s, n->op, n->a->val, n->b->val);
    if (s->failed) { s->failed = s->used > s->rules.bytes; return; }
    if (wrong(v) || !(v.kind == V_INT || v.kind == V_NUM || v.kind == V_BOOL || v.kind == V_NONE || (v.kind == V_TEXT && v.text->n <= 1000))) return;
    n->kind = N_CONST; n->val = v;
}
/// Whether it can be left out, and whether it is known what it is worth.
static bool harmless(const Node *n) {
    if (n->kind == N_CONST) return true;
    if (n->kind == N_NOT) return harmless(n->a);
    if (n->kind == N_OP) return (n->op == OP_AND || n->op == OP_OR) && harmless(n->a) && harmless(n->b);
    if (n->kind != N_LIST && n->kind != N_TUPLE) return n->kind == N_DICT && !n->n;
    for (uint32_t i = 0; i < n->n; i++) if (!harmless(n->kids[i])) return false;
    return true;
}
static bool known(const Node *n, bool *is) {
    bool a;
    if (n->kind == N_CONST) { *is = star_in_truth(n->val); return true; }
    if (n->kind == N_NOT && known(n->a, &a)) { *is = !a; return true; }
    if (n->kind == N_OP && (n->op == OP_AND || n->op == OP_OR) && known(n->a, &a)) { if (a == (n->op == OP_OR)) { *is = a; return true; } return known(n->b, is); }
    if ((n->kind == N_LIST || n->kind == N_TUPLE || n->kind == N_DICT) && harmless(n)) { *is = n->n != 0; return true; }
    return false;
}
/// An empty text cannot be walked over, but the Rust sees no call for walking over this one.
static void nothing_in(Node *n) { if (n->kind == N_CONST && n->val.kind == V_TEXT && !n->val.text->n) { static Tuple NONE; n->val = val_of(V_TUPLE, &NONE); } }
/// The loops of a comprehension: their variables are new ones, which end with it.
static bool loops(Names *w, Node *n, Scope *top) {
    Star *s = w->s; Scope *c = w->in ? w->in : top;
    if (!meant(w, n->kids[0]->b, false)) return false;
    nothing_in(n->kids[0]->b);
    Scope *was_in = w->in;
    Dict fresh = {0};
    Names v = {.s = s, .in = &(Scope){.def = &(Def){0}}};
    for (uint32_t i = 0; i < n->n; i++) if (n->kids[i]->kind == N_FOR_IN) defines(&v, n->kids[i]->a);
    fresh = v.in->names;
    Val *was = star_in_room(s, (fresh.n + 1) * sizeof *was);
    for (size_t i = 0; i < fresh.n; i++) {
        Str *name = fresh.p[i].key.text;
        const Pair *p = dict_text(&c->names, name);
        was[i] = p ? p->value : star_none();
        name_is(s, &c->names, name, star_int(slot_new(s, c, name)));
    }
    w->in = c;
    bool ok = !s->failed && meant(w, n->kids[0]->a, false);
    for (uint32_t i = 1; ok && i < n->n; i++) {
        Node *k = n->kids[i];
        ok = k->kind == N_FOR_IN ? meant(w, k->b, false) && meant(w, k->a, false) : meant(w, k->a, false);
    }
    ok = ok && meant(w, n->a, false) && meant(w, n->b, false);
    for (size_t i = 0; i < fresh.n; i++) name_is(s, &c->names, fresh.p[i].key.text, was[i]);
    w->in = was_in;
    return ok;
}
/// The arguments in the order they are worked out, those by place first.
static void sort_args(Star *s, Node *n) {
    Node **k = n->kids; uint32_t m = n->n;
    n->kids = star_in_room(s, (m + 1) * sizeof *k); n->names = star_in_room(s, (m + 1) * sizeof *n->names);
    n->n = n->slot = 0;
    for (uint32_t i = 0; i < m; i++) {
        if (k[i]->kind == N_STAR) { n->c = k[i]->a; continue; }
        if (k[i]->kind == N_WORDS) { n->d = k[i]->a; continue; }
        if (k[i]->kind == N_POS) n->slot++; else n->names[n->n] = k[i]->name;
        n->kids[n->n++] = k[i]->a;
    }
}
static void wide(Node *c, const Node *n) {
    bool is = false;
    while (c->kind == N_NOT || (c->kind == N_OP && (c->op == OP_AND || c->op == OP_OR) && known(c->b, &is) && is == (c->op == OP_AND))) c = c->a;
    if (c->kind != N_CALL) { c->from = n->from; c->to = n->to; }
}
static Scope *TOP(Names *w);
static bool meant(Names *w, Node *n, bool in_type) {
    Star *s = w->s;
    if (!n) return true;
    if (low(s) || !tick(s)) return false;
    if (n->kind == N_DOT) n->op = in_type;
    bool is = false;
    switch (n->kind) {
        case N_NAME: return ident(w, n, in_type);
        case N_DEF: return function(w, n) && meant(w, n->a, false);
        case N_LAMBDA: return function(w, n);
        case N_LISTS: case N_DICTS: return loops(w, n, TOP(w));
        case N_ASSIGN: return meant(w, n->a, false) && meant(w, n->c, true) && meant(w, n->b, false);
        case N_CALL: sort_args(s, n); return meant(w, n->a, in_type) && all(w, n->kids, n->n, in_type) && meant(w, n->c, in_type) && meant(w, n->d, in_type);
        case N_BRANCH: {
            if (!meant(w, n->a, false) || !meant(w, n->b, false) || !meant(w, n->c, false)) return false;
            // The Rust's own quirk: what fails in an if's condition is told at the whole of the if.
            wide(n->a, n);
            return true;
        }
        case N_LOAD: return true;
        case N_FOR: if (!meant(w, n->a, false) || !meant(w, n->b, false) || !meant(w, n->c, false)) return false; nothing_in(n->b); return true;
        case N_NOT: if (!meant(w, n->a, in_type)) return false; if (n->a->kind == N_CONST) { n->val = star_bool(!star_in_truth(n->a->val)); n->kind = N_CONST; } return true;
        case N_MINUS: case N_PLUS: case N_BNOT: if (!meant(w, n->a, in_type)) return false; fold(s, n); return !s->failed;
        // What is known beforehand is not there any more when a mistake is told: its place is that of what is left.
        case N_IF: if (!meant(w, n->a, false) || !meant(w, n->b, false) || !meant(w, n->c, false)) return false; if (known(n->a, &is)) *n = is ? *n->b : *n->c; return true;
        case N_OP:
            if (!meant(w, n->a, in_type) || !meant(w, n->b, in_type)) return false;
            if (n->op != OP_AND && n->op != OP_OR) fold(s, n); else if (known(n->a, &is)) *n = is == (n->op == OP_OR) ? *n->a : *n->b;
            return !s->failed;
        default: return all(w, n->kids, n->n, in_type) && meant(w, n->a, in_type) && meant(w, n->b, in_type) && meant(w, n->c, in_type) && meant(w, n->d, in_type);
    }
}
typedef struct { Names w; Scope top; } Whole;                    // `top`: the comprehensions outside every function have their variables there
static Scope *TOP(Names *w) { return &((Whole *)(void *)w)->top; }
bool star_in_check(Star *s, Node *tree, Def *module) {
    if (!places(s, tree, true, false, false) || !lambdas(s, tree)) return false;
    Whole all_ = {.w = {.s = s}, .top = {.def = module}};
    defines(&all_.w, tree);
    if (s->failed || !meant(&all_.w, tree, false)) return false;
    s->n_module = all_.w.module.n;
    s->module = star_in_room(s, (s->n_module + 1) * sizeof(Val)); s->module_names = star_in_room(s, (s->n_module + 1) * sizeof(Str *));
    for (size_t i = 0; i < s->n_module; i++) s->module_names[i] = all_.w.module.p[i].key.text;
    return true;
}
