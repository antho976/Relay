// What the language brings with it: its functions, the methods of lists and dicts, its types, and json.
#include "star/in.h"

#define FN(name) static Val name(Star *s, Val self, const Val *a, const Native *of)
#define UNUSED (void)s, (void)self, (void)a, (void)of
static bool some(Val v) { return given(v) && v.kind != V_NONE; }
static bool may_change(Star *s, uint32_t held) { if (held) star_fail(s, "This operation mutates an iterable for an iterator while iterating."); return !held; }

// ---- lists
FN(l_append) { UNUSED; return may_change(s, self.list->held) && list_push(s, self.list, a[0]) ? star_none() : WRONG; }
FN(l_clear) { UNUSED; if (!may_change(s, self.list->held)) return WRONG; self.list->n = 0; return star_none(); }
FN(l_extend) { UNUSED; return wrong(val_change(s, OP_ADD, self, a[0])) ? WRONG : star_none(); }
static size_t near_end(int64_t i, int64_t n) { if (i < 0) i += n; return (size_t)(i < 0 ? 0 : i > n ? n : i); }
/// The list as its own words have it: that it is being printed is not known inside it, so that one in itself is seen twice.
static Text list_text(Star *s, const List *l) { Buf b = {.s = s}; put_c(&b, '['); for (size_t i = 0; i < l->n; i++) { if (i) put_s(&b, ", "); put_val(&b, l->p[i]); } put_c(&b, ']'); return buf_text(&b); }
FN(l_index) {
    UNUSED;
    const List *l = self.list;
    size_t from = some(a[1]) ? near_end(a[1].i, (int64_t)l->n) : 0, to = some(a[2]) ? near_end(a[2].i, (int64_t)l->n) : l->n;
    for (size_t i = from; i < to; i++) { int r = star_in_same(s, l->p[i], a[0]); if (r < 0) return WRONG; if (r) return star_int((int64_t)i); }
    return star_fail(s, "Element '%v' not found in '%t'", a[0], list_text(s, l));
}
static bool put_in(Star *s, List *l, size_t at, Val v) {
    if (!list_push(s, l, v) || !star_in_tock(s, 1 + l->n / 64)) return false;
    memmove(l->p + at + 1, l->p + at, (l->n - 1 - at) * sizeof(Val));
    l->p[at] = v;
    return true;
}
static Val take_out(Star *s, List *l, size_t at) {
    Val v = l->p[at];
    memmove(l->p + at, l->p + at + 1, (l->n - at - 1) * sizeof(Val));
    l->n--;
    return star_in_tock(s, 1 + l->n / 64) ? v : WRONG;
}
FN(l_insert) { UNUSED; return may_change(s, self.list->held) && put_in(s, self.list, near_end(a[0].i, (int64_t)self.list->n), a[1]) ? star_none() : WRONG; }
FN(l_pop) {
    UNUSED;
    List *l = self.list;
    if (!may_change(s, l->held)) return WRONG;
    int64_t i = given(a[0]) ? a[0].i : (int64_t)l->n - 1;
    return i < 0 || i >= (int64_t)l->n ? star_fail(s, "Index `%i` is out of bound", i) : take_out(s, l, (size_t)i);
}
FN(l_remove) {
    UNUSED;
    List *l = self.list;
    for (size_t i = 0; i < l->n; i++) { int r = star_in_same(s, l->p[i], a[0]); if (r < 0) return WRONG; if (r) return !may_change(s, l->held) || wrong(take_out(s, l, i)) ? WRONG : star_none(); }
    return star_fail(s, "Element '%v' not found in list '%t'", a[0], list_text(s, l));
}

// ---- dicts
FN(d_clear) { UNUSED; if (!may_change(s, self.dict->held)) return WRONG; *self.dict = (Dict){0}; return star_none(); }
FN(d_get) { UNUSED; uint32_t h; if (!hash_of(s, a[0], &h)) return WRONG; const Pair *p = dict_get(s, self.dict, a[0], h); return p ? p->value : given(a[1]) ? a[1] : star_none(); }
FN(d_list) {
    UNUSED;
    const Dict *d = self.dict; char what = of->name[0];
    if (!star_in_afford(s, d->n, 64)) return WRONG;
    Val o = star_list(s, NULL, 0);
    for (size_t i = 0; i < d->n; i++) if (!list_push(s, o.list, what == 'k' ? d->p[i].key : what == 'v' ? d->p[i].value : star_tuple(s, (const Val[]){d->p[i].key, d->p[i].value}, 2))) return WRONG;
    return o;
}
FN(d_pop) {
    UNUSED;
    uint32_t h; Dict *d = self.dict;
    if (!may_change(s, d->held) || !hash_of(s, a[0], &h)) return WRONG;
    Pair *p = dict_get(s, d, a[0], h);
    if (!p) return given(a[1]) ? a[1] : star_fail(s, "Key `%v` not found in dictionary `%v`", a[0], self);
    Val v = p->value;
    dict_drop(s, d, (size_t)(p - d->p));
    return v;
}
FN(d_popitem) {
    UNUSED;
    Dict *d = self.dict;
    if (!may_change(s, d->held)) return WRONG;
    if (!d->n) return star_fail(s, "Cannot .popitem() on an empty dictionary");
    Val v = star_tuple(s, (const Val[]){d->p[0].key, d->p[0].value}, 2);
    dict_drop(s, d, 0);
    return v;
}
FN(d_setdefault) {
    UNUSED;
    uint32_t h;
    if (!may_change(s, self.dict->held) || !hash_of(s, a[0], &h)) return WRONG;
    const Pair *p = dict_get(s, self.dict, a[0], h);
    if (p) return p->value;
    Val v = given(a[1]) ? a[1] : star_none();
    dict_set(s, self.dict, a[0], h, v);
    return v;
}
static bool put_pairs(Star *s, Dict *d, Val pairs, bool update) {
    if (pairs.kind == V_DICT) { dict_copy(s, d, pairs.dict); return !s->failed; }
    Walk w; Val v; const Val *p; size_t n; uint32_t h;
    if (!star_in_walk(s, &w, pairs)) return false;
    while (!s->failed && walk_next(s, &w, &v)) {
        if (!star_items(s, v, &p, &n)) break;
        if (n != 2) {
            if (update) star_fail(s, "dict.update expect a list of pairs or a dictionary as first argument, got a list of non-pairs.");
            else star_fail(s, "Found a non-pair element in the positional argument of dict(): %v", v);
        } else if (hash_of(s, p[0], &h)) dict_set(s, d, p[0], h, p[1]);
    }
    walk_end(&w);
    return !s->failed;
}
FN(d_update) {
    UNUSED;
    if (!may_change(s, self.dict->held)) return WRONG;
    if (given(a[0]) && !(a[0].kind == V_DICT && a[0].dict == self.dict) && !put_pairs(s, self.dict, a[0], true)) return WRONG;
    dict_copy(s, self.dict, a[1].dict);
    return star_none();
}
FN(b_elems) {
    UNUSED;
    size_t n = self.text->n;
    if (!star_in_afford(s, n, 64)) return WRONG;
    Val *p = star_in_room(s, (n + 1) * sizeof *p);
    for (size_t i = 0; i < n; i++) { Str *t = str_new(s, 1); t->p[0] = self.text->p[i]; p[i] = val_of(V_BYTES, t); }
    return star_tuple(s, p, n);
}

// ---- types
static const Type ANY = {.what = TY_ANY}, BOOL = {.what = TY_BOOL}, INT = {.what = TY_INT}, FLOAT = {.what = TY_FLOAT}, STR = {.what = TY_STR}, NONE = {.what = TY_NONE}, STRUCT = {.what = TY_STRUCT}, TYPE = {.what = TY_TYPE},
    LISTS = {.what = TY_LIST, .n = 1, .of = (const Type *const[]){&ANY}}, DICTS = {.what = TY_DICT, .n = 2, .of = (const Type *const[]){&ANY, &ANY}}, TUPLES = {.what = TY_TUPLE_OF, .n = 1, .of = (const Type *const[]){&ANY}};
/// Room for so many types.
static const Type **types(Star *s, size_t n) { return star_in_room(s, (n + 1) * sizeof(const Type *)); }
/// What a value is as a type. NULL: told.
const Type *type_new(Star *s, Val v) {
    if (low(s)) return NULL;
    if (v.kind == V_TYPE) return v.any;
    if (v.kind == V_NONE) return &NONE;
    if (v.kind == V_NATIVE && ((const Native *)v.any)->type) {
        const char *t = ((const Native *)v.any)->type;
        static const struct { const char *name; const Type *t; } BY[] = {{"bool", &BOOL}, {"int", &INT}, {"float", &FLOAT}, {"string", &STR}, {"list", &LISTS}, {"dict", &DICTS}, {"tuple", &TUPLES}, {"struct", &STRUCT}, {"type", &TYPE}};
        for (size_t i = 0; i < sizeof BY / sizeof *BY; i++) if (!strcmp(BY[i].name, t)) return BY[i].t;
        Type *o = star_in_room(s, sizeof *o);
        o->what = TY_OTHER; o->name = t;
        return o;
    }
    if (v.kind == V_TUPLE) {
        Type *o = star_in_room(s, sizeof *o); const Type **of = types(s, tuple_of(v)->n);
        o->what = TY_TUPLE; o->n = tuple_of(v)->n; o->of = of;
        for (size_t i = 0; i < o->n; i++) { of[i] = type_new(s, tuple_of(v)->p[i]); if (!of[i]) return NULL; }
        return o;
    }
    // `[A, B]` is `A | B`.
    if (v.kind == V_LIST && v.list->n > 1) {
        const Type *t = type_new(s, v.list->p[0]);
        for (size_t i = 1; t && i < v.list->n; i++) { const Type *b = type_new(s, v.list->p[i]); t = b ? type_either(s, t, b) : NULL; }
        return s->failed ? NULL : t;
    }
    if (v.kind == V_TEXT) star_fail(s, "String literals are not allowed in type expressions: `%v`", v);
    else if (v.kind == V_LIST) star_fail(s, "`[X]` cannot be used as type, perhaps you meant `list[X]`");
    else if (v.kind == V_DICT) star_fail(s, "`{A: B}` cannot be used as type, perhaps you meant `dict[A, B]`");
    else {
        const Native *m = NULL; Val said = v.kind == V_STRUCT || v.kind == V_SPACE ? get_attr(s, v, star_text(s, (Text){"type", 4}).text, &m) : UNSET;
        if (said.kind == V_TEXT) star_fail(s, "Found `%v` instead of a valid type annotation. Perhaps you meant `\"%t\"`?", v, text_of(said.text));
        else star_fail(s, "Type `%v` is not a valid type annotation", v);
    }
    return NULL;
}
static bool is_type(Val v) { return v.kind == V_TYPE || (v.kind == V_NATIVE && ((const Native *)v.any)->type); }
bool type_check(Star *s, const Type *t, Val v) {
    if (low(s) || !tick(s)) return false;
    switch (t->what) {
        case TY_ANY: return true;
        case TY_BOOL: return v.kind == V_BOOL;
        case TY_INT: return is_int(v);
        case TY_FLOAT: return v.kind == V_NUM;
        case TY_STR: return v.kind == V_TEXT;
        case TY_NONE: return v.kind == V_NONE;
        case TY_STRUCT: return v.kind == V_STRUCT;
        case TY_TYPE: return v.kind == V_NONE || v.kind == V_TYPE || v.kind == V_NATIVE;
        case TY_FN: return v.kind == V_DEF || v.kind == V_NATIVE || v.kind == V_BOUND || v.kind == V_PARTIAL;
        case TY_OTHER: return !strcmp(star_type(v), t->name);
        case TY_UNION: for (size_t i = 0; i < t->n; i++) if (type_check(s, t->of[i], v)) return true; return false;
        case TY_LIST: if (v.kind != V_LIST) return false; for (size_t i = 0; t->of[0]->what != TY_ANY && i < v.list->n; i++) if (!type_check(s, t->of[0], v.list->p[i])) return false; return true;
        case TY_DICT:
            if (v.kind != V_DICT) return false;
            if (t->of[0]->what != TY_ANY || t->of[1]->what != TY_ANY) for (size_t i = 0; i < v.dict->n; i++) if (!type_check(s, t->of[0], v.dict->p[i].key) || !type_check(s, t->of[1], v.dict->p[i].value)) return false;
            return true;
        case TY_TUPLE_OF: if (v.kind != V_TUPLE) return false; for (size_t i = 0; t->of[0]->what != TY_ANY && i < tuple_of(v)->n; i++) if (!type_check(s, t->of[0], tuple_of(v)->p[i])) return false; return true;
        case TY_TUPLE: if (v.kind != V_TUPLE || tuple_of(v)->n != t->n) return false; for (size_t i = 0; i < t->n; i++) if (!type_check(s, t->of[i], tuple_of(v)->p[i])) return false; return true;
    }
    return false;
}
void put_type(Buf *b, const Type *t) {
    static const char *const NAME[] = {[TY_ANY] = "typing.Any", [TY_BOOL] = "bool", [TY_INT] = "int", [TY_FLOAT] = "float", [TY_STR] = "str", [TY_NONE] = "None", [TY_LIST] = "list", [TY_DICT] = "dict", [TY_TUPLE] = "(", [TY_TUPLE_OF] = "tuple",
        [TY_FN] = "typing.Callable", [TY_OTHER] = "", [TY_UNION] = "", [TY_STRUCT] = "struct(..)", [TY_TYPE] = "type"};
    if (low(b->s)) return;
    if (t->what == TY_OTHER) { put_s(b, t->name); return; }
    put_s(b, NAME[t->what]);
    if (!t->n) { if (t->what == TY_TUPLE) put_c(b, ')'); return; }
    if (t->what == TY_LIST || t->what == TY_DICT || t->what == TY_TUPLE_OF) { bool any = true; for (size_t i = 0; i < t->n; i++) any &= t->of[i]->what == TY_ANY; if (any) return; }
    if (t->what != TY_UNION && t->what != TY_TUPLE) put_c(b, '[');
    for (size_t i = 0; i < t->n; i++) { if (i) put_s(b, t->what == TY_UNION ? " | " : ", "); put_type(b, t->of[i]); }
    if (t->what == TY_TUPLE_OF) put_s(b, ", ...");
    if (t->what == TY_TUPLE) put_s(b, t->n == 1 ? ",)" : ")"); else if (t->what != TY_UNION) put_c(b, ']');
}
/// Where a type stands in `A | B`, which is always told in the same order.
static int rank(const Type *t) { static const int AT[] = {[TY_ANY] = 0, [TY_NONE] = 1, [TY_BOOL] = 1, [TY_FLOAT] = 1, [TY_INT] = 1, [TY_STR] = 1, [TY_OTHER] = 1, [TY_FN] = 7, [TY_TYPE] = 8, [TY_LIST] = 9, [TY_TUPLE_OF] = 10, [TY_TUPLE] = 10, [TY_DICT] = 11, [TY_STRUCT] = 12, [TY_UNION] = 13}; return AT[t->what]; }
static int in_order(Star *s, const Type *a, const Type *b);
/// Lists of types, one beside the other: `cmp` of two slices.
static int all_in_order(Star *s, const Type *const *a, size_t n, const Type *const *b, size_t m) {
    for (size_t i = 0; i < n && i < m; i++) { int is = in_order(s, a[i], b[i]); if (is) return is; }
    return (n > m) - (n < m);
}
/// Within a list, a dict or a tuple of any length some come before all others.
static int within(const Type *t) { static const int AT[] = {[TY_ANY] = 1, [TY_STR] = 2, [TY_INT] = 3, [TY_BOOL] = 4, [TY_NONE] = 5}; int at = (size_t)t->what < sizeof AT / sizeof *AT ? AT[t->what] : 0; return at ? at : 6; }
/// Which of two types is told first; 0: they are the same.
static int in_order(Star *s, const Type *a, const Type *b) {
    static const char *const NAME[] = {[TY_NONE] = "NoneType", [TY_BOOL] = "bool", [TY_FLOAT] = "float", [TY_INT] = "int", [TY_STR] = "string", [TY_OTHER] = NULL};
    if (a == b || low(s)) return 0;
    if (a->what == TY_UNION || b->what == TY_UNION) return all_in_order(s, a->what == TY_UNION ? a->of : &a, a->what == TY_UNION ? a->n : 1, b->what == TY_UNION ? b->of : &b, b->what == TY_UNION ? b->n : 1);
    if (rank(a) != rank(b)) return rank(a) - rank(b);
    if (rank(a) == 1) return strcmp(a->what == TY_OTHER ? a->name : NAME[a->what], b->what == TY_OTHER ? b->name : NAME[b->what]);
    if (a->what != b->what) return a->what == TY_TUPLE ? -1 : 1;
    for (size_t i = 0; a->what != TY_TUPLE && i < a->n; i++) {
        int is = within(a->of[i]) - within(b->of[i]);
        if (is || (is = in_order(s, a->of[i], b->of[i]))) return is;
    }
    return a->what == TY_TUPLE ? all_in_order(s, a->of, a->n, b->of, b->n) : 0;
}
/// `A | B`: each kind once, in order; two lists, and two dicts, are one of what either holds.
const Type *type_either(Star *s, const Type *x, const Type *y) {
    if (low(s) || !tick(s)) return &ANY;
    if (x->what == TY_ANY || y->what == TY_ANY) return &ANY;
    if (!in_order(s, x, y)) return x;
    const Type *const by[] = {x, y}; size_t n = 0, k = 0;
    const Type **all = types(s, (x->what == TY_UNION ? x->n : 1) + (y->what == TY_UNION ? y->n : 1));
    for (size_t j = 0; j < 2; j++) for (size_t i = 0; i < (by[j]->what == TY_UNION ? by[j]->n : 1); i++) {
        const Type *t = by[j]->what == TY_UNION ? by[j]->of[i] : by[j]; size_t at = n; int is = 1;
        while (at && (is = in_order(s, all[at - 1], t)) > 0) at--;
        if (at && !is) continue;
        for (size_t m = n; m > at; m--) all[m] = all[m - 1];
        all[at] = t; n++;
    }
    for (size_t i = 0; i < n; i++) {
        const Type *t = all[i], *had = k ? all[k - 1] : NULL;
        if (!had || had->what != t->what || (t->what != TY_LIST && t->what != TY_DICT)) { all[k++] = t; continue; }
        Type *o = star_in_room(s, sizeof *o); const Type **of = types(s, t->n);
        *o = (Type){.what = t->what, .n = t->n, .of = of};
        for (size_t j = 0; j < t->n; j++) of[j] = type_either(s, had->of[j], t->of[j]);
        all[k - 1] = o;
    }
    if (k == 1) return all[0];
    Type *u = star_in_room(s, sizeof *u);
    *u = (Type){.what = TY_UNION, .n = k, .of = all};
    return u;
}
Val type_or(Star *s, Val a, Val b) {
    if (!is_type(a) && a.kind != V_NONE) return UNSET;
    const Type *x = type_new(s, a), *y = x ? type_new(s, b) : NULL;
    if (!y) return WRONG;
    const Type *u = type_either(s, x, y);
    return s->failed ? WRONG : val_of(V_TYPE, (void *)(uintptr_t)u);
}
Val type_index(Star *s, Val of, Val a, Val b) {
    if (of.kind != V_NATIVE || !((const Native *)of.any)->type) return UNSET;
    const char *n = ((const Native *)of.any)->type;
    Type *o = star_in_room(s, sizeof *o); const Type **of_ = types(s, 2);
    o->of = of_;
    if (!strcmp(n, "list") && !given(b)) { o->what = TY_LIST; o->n = 1; of_[0] = type_new(s, a); }
    else if (!strcmp(n, "dict") && given(b)) { o->what = TY_DICT; o->n = 2; of_[0] = type_new(s, a); of_[1] = of_[0] ? type_new(s, b) : NULL; }
    else if (!strcmp(n, "tuple") && given(b)) {
        if (b.kind != V_ELLIPSIS) return star_fail(s, "`tuple[]` is implemented only for `tuple[T, ...]`");
        o->what = TY_TUPLE_OF; o->n = 1; of_[0] = type_new(s, a);
    } else return UNSET;
    return s->failed ? WRONG : val_of(V_TYPE, o);
}
static const Native SAYS = {.name = "says"};                            // `more` of the one that says what does not match
FN(y_matches) {
    UNUSED;
    bool is = type_check(s, self.any, a[0]);
    if (is || of->more == NULL) return star_bool(is);
    Buf b = {.s = s};
    put_type(&b, self.any);
    return star_fail(s, "Value of type `%y` does not match type `%t`: %v", a[0], buf_text(&b), a[0]);
}

// ---- functions
FN(f_fail) { UNUSED; Buf b = {.s = s}; const Tuple *t = tuple_of(a[0]); put_s(&b, "fail:"); for (size_t i = 0; i < t->n; i++) { put_c(&b, ' '); put_str(&b, t->p[i]); } return star_fail(s, "%t", buf_text(&b)); }
FN(f_any) {
    UNUSED;
    Walk w; Val v; bool all = of->name[1] == 'l', o = all;
    if (!star_in_walk(s, &w, a[0])) return WRONG;
    while (walk_next(s, &w, &v)) if (star_in_truth(v) != all) { o = !all; break; }
    walk_end(&w);
    return star_bool(o);
}
FN(f_dir) {
    UNUSED;
    size_t n; const Native *m = type_methods(a[0], &n); Val o = star_list(s, NULL, 0); List *l = o.list;
    for (size_t i = 0; i < n; i++) list_push(s, l, star_text(s, (Text){m[i].name, strlen(m[i].name)}));
    if (a[0].kind == V_STRUCT) for (size_t i = 0; i < ((const Struct *)a[0].any)->n; i++) list_push(s, l, ((const Struct *)a[0].any)->p[i].key);
    if (a[0].kind == V_SPACE) for (size_t i = 0; i < ((const Space *)a[0].any)->names.n; i++) list_push(s, l, ((const Space *)a[0].any)->names.p[i].key);
    for (size_t i = 1; i < l->n; i++) { Val x = l->p[i]; size_t j = i; int is = 0; for (; j && star_in_order(s, l->p[j - 1], x, &is) && is > 0; j--) l->p[j] = l->p[j - 1]; l->p[j] = x; if (!star_in_tock(s, 1 + (i - j) / 4)) return WRONG; }
    return o;
}
FN(f_enumerate) {
    UNUSED;
    Walk w; Val v, o = star_list(s, NULL, 0); int64_t i = given(a[1]) ? a[1].i : 0;
    if (!star_in_walk(s, &w, a[0])) return WRONG;
    while (walk_next(s, &w, &v) && list_push(s, o.list, star_tuple(s, (const Val[]){star_int((int32_t)(uint32_t)(uint64_t)i++), v}, 2))) {}
    walk_end(&w);
    return o;
}
FN(f_getattr) {
    UNUSED;
    const Native *m; Val v = get_attr(s, a[0], a[1].text, &m);
    if (m) { BoundTo *b = star_in_room(s, sizeof *b); b->of = m; b->self = a[0]; return val_of(V_BOUND, b); }
    if (given(v)) return v;
    return given(a[2]) ? a[2] : star_fail(s, "Operation `.%t` not supported on type `%y`", text_of(a[1].text), a[0]);
}
FN(f_hasattr) { UNUSED; const Native *m; Val v = get_attr(s, a[0], a[1].text, &m); return star_bool(m || given(v)); }
FN(f_hash) {
    UNUSED;
    uint32_t h = 0;
    for (const char *p = a[0].text->p, *end = p + a[0].text->n; p < end;) {
        uint32_t c = star_in_letter(&p, end);
        if (c >= 0x10000) { c -= 0x10000; h = h * 31 + (0xD800 | c >> 10); c = 0xDC00 | (c & 1023); }
        h = h * 31 + c;
    }
    return star_int((int32_t)h);
}
FN(f_len) { UNUSED; return star_in_length(s, a[0]); }
FN(f_reversed) {
    UNUSED;
    const Val *p; size_t n;
    if (!star_items(s, a[0], &p, &n)) return WRONG;
    Val o = star_list(s, p, n);
    if (!wrong(o)) for (size_t i = 0; i < n; i++) o.list->p[i] = p[n - 1 - i];
    return o;
}
FN(l_reverse) {
    UNUSED;
    List *l = self.list;
    if (!may_change(s, l->held)) return WRONG;
    for (size_t i = 0, k = l->n; i + 1 < k; i++) { const Val x = l->p[i]; l->p[i] = l->p[--k]; l->p[k] = x; }
    return star_none();
}
/// Numbers, or lists put behind one another when it begins with one.
FN(f_sum) {
    UNUSED;
    Walk w; Val v, all = given(a[1]) ? a[1] : star_int(0);
    if (all.kind == V_TEXT) return star_fail(s, "sum() adds numbers; texts: \"\".join(..)");
    if (!star_in_walk(s, &w, a[0])) return WRONG;
    while (walk_next(s, &w, &v) && !wrong(all = val_op(s, OP_ADD, all, v))) {}
    walk_end(&w);
    return s->failed ? WRONG : all;
}
/// As Python's: a half goes to the even one; whole without digits.
FN(f_round) {
    UNUSED;
    const bool cut = given(a[1]) && a[1].kind != V_NONE;
    if (a[0].kind != V_NUM && (!cut || a[1].i >= 0)) return a[0];
    double x;
    if (!num_of(a[0], &x)) return WRONG;
    if (!cut) { const Val v = num_whole(s, rint(x)); return given(v) ? v : star_fail(s, "round(): `%g` is no whole number", x); }
    if (a[1].i < -300 || a[1].i > 300 || !isfinite(x)) return a[0];
    const double by = pow(10., (double)a[1].i), o = rint(x * by) / by;
    if (a[0].kind != V_NUM) return num_whole(s, o);
    return star_num(isfinite(o) ? o : x);
}
typedef struct { Star *s; bool back, had; StarWrong last; } Sort;
/// Whether x comes before y. What cannot be compared is told after all, and of several the last: as the Rust's sort does it. Time or room that is used up ends
/// it: forgiven here, each of a million comparisons would go on until it was told once more.
static bool before(Sort *o, const Pair *x, const Pair *y) {
    int is = 0;
    if (o->s->spent) return false;
    if (x->value.kind == V_INT && y->value.kind == V_INT) return o->back ? x->value.i > y->value.i : x->value.i < y->value.i;
    if (!star_in_order(o->s, x->value, y->value, &is)) { if (!o->s->spent) { o->had = true; o->last = o->s->wrong; o->s->failed = false; } return false; }
    return o->back ? is > 0 : is < 0;
}
FN(f_sorted) {
    UNUSED;
    // The list is held while its things are asked for their keys: what asks cannot change it.
    Walk w; Val v; size_t n = 0; List keys = {0}, all = {0};
    if (!star_in_walk(s, &w, a[0])) return WRONG;
    while (walk_next(s, &w, &v)) { Val k = given(a[1]) ? star_call(s, a[1], &v, 1) : v; if (wrong(k) || !list_push(s, &all, v) || !list_push(s, &keys, k)) break; }
    walk_end(&w);
    n = keys.n;
    if (s->failed || !star_in_afford(s, n + 1, 2 * sizeof(Pair))) return WRONG;
    Pair *x = star_in_room(s, (n + 1) * sizeof *x), *y = star_in_room(s, (n + 1) * sizeof *y);
    for (size_t i = 0; i < n; i++) { x[i].key = all.p[i]; x[i].value = keys.p[i]; }
    Sort o = {.s = s, .back = given(a[2]) && a[2].b};
    for (size_t from = 0; from < n; from += 20) {
        size_t to = from + 20 < n ? from + 20 : n;
        for (size_t i = from + 1; i < to; i++) { Pair v = x[i]; size_t j = i; for (; j > from && before(&o, &v, &x[j - 1]); j--) x[j] = x[j - 1]; x[j] = v; }
        if (!star_in_tock(s, 1 + (to - from) / 4)) return WRONG;
    }
    for (size_t w = 20; w < n && !o.had; w *= 2) {
        for (size_t from = 0; from < n; from += 2 * w) {
            size_t i = from, mid = from + w < n ? from + w : n, j = mid, to = from + 2 * w < n ? from + 2 * w : n;
            for (size_t k = from; k < to; k++) y[k] = i < mid && (j >= to || !before(&o, &x[j], &x[i])) ? x[i++] : x[j++];
            if (!star_in_tock(s, 1 + (to - from) / 4)) return WRONG;
        }
        Pair *t = x; x = y; y = t;
    }
    if (o.had) { s->failed = true; s->wrong = o.last; return WRONG; }
    v = star_list(s, NULL, 0);
    for (size_t i = 0; i < n; i++) if (!list_push(s, v.list, x[i].key)) return WRONG;
    return v;
}
FN(f_type) { UNUSED; const char *t = star_type(a[0]); return star_text(s, (Text){t, strlen(t)}); }
FN(f_max) {
    UNUSED;
    const Tuple *t = tuple_of(a[0]); int want = of->name[1] == 'i' ? 1 : -1, is = 0; Walk w; Val v, best = UNSET, key = UNSET;
    if (!star_in_walk(s, &w, t->n == 1 ? t->p[0] : a[0])) return WRONG;
    while (walk_next(s, &w, &v)) {
        Val k = given(a[1]) ? star_call(s, a[1], &v, 1) : v;
        if (wrong(k) || (given(best) && !star_in_order(s, key, k, &is))) break;
        if (!given(best) || is == want) { best = v; key = k; }
    }
    walk_end(&w);
    if (s->failed) return WRONG;
    return given(best) ? best : star_fail(s, "Argument is an empty iterable, max() expect a non empty iterable");
}
FN(f_zip) {
    UNUSED;
    const Tuple *t = tuple_of(a[0]); size_t least = SIZE_MAX;
    Val o = star_list(s, NULL, 0);
    if (!t->n) return o;
    const Val **p = star_in_room(s, t->n * sizeof *p); Val *row = star_in_room(s, t->n * sizeof *row);
    for (size_t i = 0; i < t->n; i++) { size_t n; if (!star_items(s, t->p[i], &p[i], &n)) return WRONG; if (n < least) least = n; }
    for (size_t k = 0; k < least; k++) { for (size_t i = 0; i < t->n; i++) row[i] = p[i][k]; if (!list_push(s, o.list, star_tuple(s, row, t->n)) || !tick(s)) return WRONG; }
    return o;
}
FN(f_map) {
    UNUSED;
    Walk w; Val v, o = star_list(s, NULL, 0); bool filter = of->name[0] == 'f';
    if (!star_in_walk(s, &w, a[1])) return WRONG;
    while (!s->failed && walk_next(s, &w, &v)) {
        Val r = filter && a[0].kind == V_NONE ? star_bool(v.kind != V_NONE) : star_call(s, a[0], &v, 1);
        if (wrong(r)) break;
        if (!filter) list_push(s, o.list, r); else if (star_in_truth(r)) list_push(s, o.list, v);
    }
    walk_end(&w);
    return s->failed ? WRONG : o;
}
FN(f_range) {
    UNUSED;
    Range *r = star_in_room(s, sizeof *r);
    *r = (Range){.from = given(a[1]) ? (int32_t)a[0].i : 0, .to = (int32_t)(given(a[1]) ? a[1].i : a[0].i), .step = given(a[2]) ? (int32_t)a[2].i : 1};
    return r->step ? val_of(V_RANGE, r) : star_fail(s, "Third argument of range (step) cannot be zero");
}
FN(f_abs) { UNUSED; return a[0].kind == V_NUM ? star_num(fabs(a[0].d)) : num_cmp(a[0], star_int(0)) < 0 ? num_minus(s, a[0]) : a[0]; }
FN(f_bool) { UNUSED; return star_bool(given(a[0]) && star_in_truth(a[0])); }
FN(f_int) {
    UNUSED;
    if (!given(a[0])) return star_int(0);
    if (a[0].kind != V_TEXT) {
        if (given(a[1])) return star_fail(s, "int() cannot convert non-string with explicit base '%i'", a[1].i);
        if (a[0].kind == V_BOOL) return star_int(a[0].b);
        if (a[0].kind != V_NUM) return a[0];
        Val v = num_whole(s, a[0].d);
        return given(v) ? v : star_fail(s, "Float `%g` cannot be represented as exact integer", trunc(a[0].d));
    }
    int64_t base = given(a[1]) ? a[1].i : 0;
    if (base == 1 || base < 0 || base > 36) return star_fail(s, "%i is not a valid base, int() base must be >= 2 and <= 36", base);
    Text t = text_of(a[0].text); bool minus = t.n && t.p[0] == '-';
    if (t.n && (t.p[0] == '-' || t.p[0] == '+')) { t.p++; t.n--; }
    int64_t k = t.n >= 2 && t.p[0] == '0' ? (t.p[1] | 32) == 'x' ? 16 : (t.p[1] | 32) == 'o' ? 8 : (t.p[1] | 32) == 'b' ? 2 : 0 : 0;
    if (!base) base = k ? k : 10;
    if (k == base) { t.p += 2; t.n -= 2; }
    if (t.n && (t.p[0] == '-' || t.p[0] == '+')) return star_fail(s, "Cannot parse `%t` as an integer", t);
    Val v = num_read(s, t, (uint32_t)base);
    if (!given(v)) return star_fail(s, "Cannot parse `%t` as an integer in base %i", t, base);
    return minus && !wrong(v) ? num_minus(s, v) : v;
}
FN(f_float) {
    UNUSED;
    double d;
    if (!given(a[0])) return star_num(0.);
    if (a[0].kind == V_BOOL) return star_num(a[0].b ? 1. : 0.);
    if (num_of(a[0], &d)) return star_num(d);
    Text t = text_of(a[0].text); bool said = false;
    if (!read_num(s, t, &d)) return star_fail(s, "%v is not a valid number: %s", a[0], t.n ? "invalid float literal" : "cannot parse float from empty string");
    for (size_t i = 0; i < t.n; i++) said |= (t.p[i] | 32) == 'n';
    return isinf(d) && !said ? star_fail(s, "float() floating-point number too large: %t", t) : star_num(d);
}
FN(f_str) { UNUSED; if (a[0].kind == V_TEXT && of->name[0] == 's') return a[0]; Buf b = {.s = s}; if (of->name[0] == 's') put_str(&b, a[0]); else put_val(&b, a[0]); return s->failed ? WRONG : star_text(s, buf_text(&b)); }
FN(f_chr) {
    UNUSED;
    if (a[0].i < 0) return star_fail(s, "chr() parameter value negative integer %i", a[0].i);
    Buf b = {.s = s};
    if (a[0].i > 0x10FFFF || (a[0].i >= 0xD800 && a[0].i < 0xE000)) { put_int(&b, a[0], 16, false); return star_fail(s, "chr() parameter value is 0x%t which is not a valid UTF-8 codepoint", buf_text(&b)); }
    put_letter(&b, (uint32_t)a[0].i);
    return star_text(s, buf_text(&b));
}
FN(f_ord) {
    UNUSED;
    if (a[0].kind == V_TEXT) { const char *p = a[0].text->p; return str_chars(a[0].text) == 1 ? star_int(star_in_letter(&p, p + a[0].text->n)) : star_fail(s, "ord(): %v is not a single character string", a[0]); }
    if (a[0].kind == V_BYTES) return a[0].text->n == 1 ? star_int((uint8_t)a[0].text->p[0]) : star_fail(s, "ord(): bytes argument must have length 1, not %i", (int64_t)a[0].text->n);
    return star_fail(s, "ord(): expected string or bytes, got '%y'", a[0]);
}
FN(f_list) {
    UNUSED;
    const Val *p = NULL; size_t n = 0; bool tuple = of->name[0] == 't';
    if (tuple && a[0].kind == V_TUPLE) return a[0];
    if (given(a[0]) && !star_items(s, a[0], &p, &n)) return WRONG;
    return tuple ? star_tuple(s, p, n) : star_list(s, p, n);
}
FN(f_dict) {
    UNUSED;
    const Given *g = a[0].any; Val from[1] = {UNSET}; Dict *named; Val o = dict_new(s, 0);
    if (!given_places(s, g, 0, 1, from) || !given_words(s, g, &named)) return WRONG;
    if (given(from[0]) && !put_pairs(s, o.dict, from[0], false)) return WRONG;
    dict_copy(s, o.dict, named);
    return s->failed ? WRONG : o;
}
FN(f_struct) {
    UNUSED;
    Dict *d; Val none;
    if (!given_places(s, a[0].any, 0, 0, &none) || !given_words(s, a[0].any, &d)) return WRONG;
    Struct *t = star_in_room(s, sizeof *t + d->n * sizeof *t->p);
    t->n = d->n;
    if (d->n) memcpy(t->p, d->p, d->n * sizeof *t->p);
    return val_of(V_STRUCT, t);
}
FN(f_bytes) {
    UNUSED;
    if (a[0].kind == V_BYTES) return a[0];
    if (a[0].kind == V_TEXT) return val_of(V_BYTES, a[0].text);
    const Val *p; size_t n;
    if (!star_items(s, a[0], &p, &n)) { s->failed = false; return star_fail(s, "bytes() argument must be bytes, str, or iterable of int, not '%y'", a[0]); }
    Str *t = str_new(s, n);
    for (size_t i = 0; i < n && !s->failed; i++) {
        if (!in_32(p[i])) return star_fail(s, "bytes() iterable must contain integers, not '%y'", p[i]);
        if (p[i].i < 0 || p[i].i > 255) return star_fail(s, "bytes() integer %i is out of range 0..=255", p[i].i);
        t->p[i] = (char)p[i].i;
    }
    return s->failed ? WRONG : val_of(V_BYTES, t);
}
FN(f_partial) { UNUSED; Partial *p = star_in_room(s, sizeof *p); p->f = a[0]; p->pos = tuple_of(a[1]); p->named = a[2].dict; return val_of(V_PARTIAL, p); }

// ---- json
typedef struct Above { const void *of; const struct Above *up; size_t deep; } Above;
/// `up`: what this one stands in, so that what holds itself is told. A round of more than a thousand ends where the stack does.
static bool put_json(Buf *b, Val v, const Above *up) {
    Star *s = b->s;
    if (s->failed || low(s) || !tick(s)) return false;       // failed: there is no room for more of it
    const bool holds = v.kind == V_LIST || v.kind == V_TUPLE || v.kind == V_DICT || v.kind == V_STRUCT;
    const Above me = {holds ? v.any : NULL, up, up ? up->deep + 1 : 0};
    if (holds && me.deep <= 1000) for (const Above *a = up; a; a = a->up) if (a->of == v.any) { star_fail(s, "Cycle detected when serializing value of type `%y` to JSON", v); return false; }
    switch (v.kind) {
        case V_NONE: put_s(b, "null"); return true;
        case V_BOOL: put_s(b, v.b ? "true" : "false"); return true;
        case V_INT: case V_BIG: put_int(b, v, 10, false); return true;
        case V_NUM: {
            // As serde_json has it: 1.0, 0.00001, 1e-6, 1e+16.
            if (!isfinite(v.d)) { put_s(b, "null"); return true; }
            double x = fabs(v.d);
            if (x == 0. || (x >= 1e-5 && x < 1e16)) { put_digits(b, v.d, false); if (floor(x) == x) put_s(b, ".0"); return true; }
            Buf t = {.s = s}; char d[1100]; size_t n = 0, lead = 0;
            put_short(&t, x);
            size_t point = t.n;
            for (size_t i = 0; i < t.n && n < sizeof d; i++) if (t.p[i] == '.') point = i; else d[n++] = t.p[i];
            while (lead + 1 < n && d[lead] == '0') lead++;
            int64_t ex = (int64_t)point - 1 - (int64_t)lead;
            while (n > lead + 1 && d[n - 1] == '0') n--;
            if (v.d < 0.) put_c(b, '-');
            put_c(b, d[lead]);
            if (n > lead + 1) { put_c(b, '.'); star_in_put(b, d + lead + 1, n - lead - 1); }
            put_s(b, ex < 0 ? "e" : "e+"); put_int(b, star_int(ex), 10, false);
            return true;
        }
        case V_TEXT: {
            put_c(b, '"');
            for (size_t i = 0; i < v.text->n; i++) {
                char c = v.text->p[i]; const char *from = "\"\\\n\r\t\b\f", *q = c ? strchr(from, c) : NULL;
                if (q) { put_c(b, '\\'); put_c(b, "\"\\nrtbf"[q - from]); }
                else if ((uint8_t)c < 0x20) { put_s(b, "\\u00"); put_c(b, c >> 4 ? '1' : '0'); put_c(b, "0123456789abcdef"[c & 15]); }
                else put_c(b, c);
            }
            put_c(b, '"'); return true;
        }
        case V_LIST: case V_TUPLE: {
            const Val *p; size_t n;
            if (!star_items(s, v, &p, &n)) return false;
            put_c(b, '[');
            for (size_t i = 0; i < n; i++) { if (i) put_c(b, ','); if (!put_json(b, p[i], &me)) return false; }
            put_c(b, ']'); return true;
        }
        case V_DICT: case V_STRUCT: case V_SPACE: {
            const Dict *d = v.kind == V_DICT ? v.dict : v.kind == V_SPACE ? &((const Space *)v.any)->names : NULL; const Struct *t = v.any;
            const Pair *p = d ? d->p : t->p; size_t n = d ? d->n : t->n;
            put_c(b, '{');
            for (size_t i = 0; i < n; i++) {
                if (i) put_c(b, ',');
                bool bare = is_num(p[i].key) || p[i].key.kind == V_BOOL;
                if (p[i].key.kind != V_TEXT && !bare) { star_fail(s, "key must be a string"); return false; }
                if (bare) put_c(b, '"');
                if (!put_json(b, p[i].key, &me)) return false;
                if (bare) put_c(b, '"');
                put_c(b, ':');
                if (!put_json(b, p[i].value, &me)) return false;
            }
            put_c(b, '}'); return true;
        }
        case V_BYTES: put_c(b, '['); for (size_t i = 0; i < v.text->n; i++) { if (i) put_c(b, ','); put_int(b, star_int((uint8_t)v.text->p[i]), 10, false); } put_c(b, ']'); return true;
        default: star_fail(s, "Operation `serde::serialize` not supported on type `%y`", v); return false;
    }
}
bool star_json(Star *s, Val v, Text *out) { Buf b = {.s = s}; if (!put_json(&b, v, NULL) || s->failed) return false; *out = buf_text(&b); return true; }
FN(f_encode) { UNUSED; Buf b = {.s = s}; return put_json(&b, a[0], NULL) && !s->failed ? star_text(s, buf_text(&b)) : WRONG; }
typedef struct { Star *s; Text t; size_t at; uint32_t deep; } Json;
static Val json_wrong(Json *j, const char *why, size_t at) {
    int64_t line = 1, col = 0;
    for (size_t i = 0; i < at && i < j->t.n; i++) if (j->t.p[i] == '\n') { line++; col = 0; } else col++;
    return star_fail(j->s, "%s at line %i column %i", why, line, col);
}
static char json_next(Json *j) { while (j->at < j->t.n && (j->t.p[j->at] == ' ' || j->t.p[j->at] == '\n' || j->t.p[j->at] == '\t' || j->t.p[j->at] == '\r')) j->at++; return j->at < j->t.n ? j->t.p[j->at] : 0; }
static bool json_hex(Json *j, uint32_t *c) {
    *c = 0;
    if (j->t.n - j->at < 4) { json_wrong(j, "EOF while parsing a string", j->t.n); return false; }
    size_t to = j->at + 4;
    for (; j->at < to; j->at++) {
        char h = j->t.p[j->at]; uint32_t v = h >= '0' && h <= '9' ? (uint32_t)(h - '0') : (h | 32) >= 'a' && (h | 32) <= 'f' ? (uint32_t)((h | 32) - 'a') + 10 : 16;
        if (v > 15) { json_wrong(j, "invalid escape", to); return false; }
        *c = *c * 16 + v;
    }
    return true;
}
static Val json_text(Json *j) {
    Buf b = {.s = j->s};
    for (j->at++; j->at < j->t.n;) {
        char c = j->t.p[j->at++];
        if (c == '"') return star_text(j->s, buf_text(&b));
        if ((uint8_t)c < 0x20) return json_wrong(j, "control character (\\u0000-\\u001F) found while parsing a string", j->at);
        if (c != '\\') { put_c(&b, c); continue; }
        if (j->at >= j->t.n) break;
        c = j->t.p[j->at++];
        const char *from = "\"\\/bfnrt", *q = c ? strchr(from, c) : NULL;
        if (q) { put_c(&b, "\"\\/\b\f\n\r\t"[q - from]); continue; }
        uint32_t u, v;
        if (c != 'u') return json_wrong(j, "invalid escape", j->at);
        if (!json_hex(j, &u)) return WRONG;
        if (u >= 0xDC00 && u < 0xE000) return json_wrong(j, "lone leading surrogate in hex escape", j->at);
        if (u >= 0xD800 && u < 0xDC00) {
            if (j->at + 1 >= j->t.n || j->t.p[j->at] != '\\' || j->t.p[j->at + 1] != 'u') return json_wrong(j, "unexpected end of hex escape", j->at + 1);
            j->at += 2;
            if (!json_hex(j, &v)) return WRONG;
            if (v < 0xDC00 || v > 0xDFFF) return json_wrong(j, "lone leading surrogate in hex escape", j->at);
            u = 0x10000 + ((u - 0xD800) << 10 | (v - 0xDC00));
        }
        put_letter(&b, u);
    }
    return json_wrong(j, "EOF while parsing a string", j->t.n);
}
static Val json_value(Json *j) {
    Star *s = j->s; char c = json_next(j);
    if (j->at >= j->t.n) return json_wrong(j, "EOF while parsing a value", j->t.n);
    if (!tick(s)) return WRONG;
    if (c == '"') return json_text(j);
    if (c == '[' || c == '{') {
        Val o = c == '[' ? star_list(s, NULL, 0) : dict_new(s, 0); char end = c == '[' ? ']' : '}'; bool first = true; uint32_t h;
        if (++j->deep > 127 || low(s)) return json_wrong(j, "recursion limit exceeded", j->at + 1);
        for (j->at++;; first = false) {
            c = json_next(j);
            if (j->at >= j->t.n) return json_wrong(j, end == ']' ? "EOF while parsing a list" : "EOF while parsing an object", j->t.n);
            if (c == end) { j->at++; j->deep--; return o; }
            if (!first) {
                if (c != ',') return json_wrong(j, end == ']' ? "expected `,` or `]`" : "expected `,` or `}`", j->at + 1);
                j->at++; c = json_next(j);
                if (j->at >= j->t.n) return json_wrong(j, "EOF while parsing a value", j->t.n);
                if (c == end) return json_wrong(j, "trailing comma", j->at + 1);
            }
            if (end == ']') { Val v = json_value(j); if (wrong(v) || !list_push(s, o.list, v)) return WRONG; continue; }
            if (c != '"') return json_wrong(j, "key must be a string", j->at + 1);
            Val k = json_text(j);
            if (wrong(k)) return k;
            c = json_next(j);
            if (j->at >= j->t.n) return json_wrong(j, "EOF while parsing an object", j->t.n);
            if (c != ':') return json_wrong(j, "expected `:`", j->at + 1);
            j->at++;
            Val v = json_value(j);
            if (wrong(v) || !hash_of(s, k, &h)) return WRONG;
            dict_set(s, o.dict, k, h, v);
        }
    }
    static const struct { const char *w; Val v; } WORDS[] = {{"null", {.kind = V_NONE}}, {"true", {.kind = V_BOOL, .i = 1}}, {"false", {.kind = V_BOOL}}};
    for (int i = 0; i < 3; i++) if (WORDS[i].w[0] == c) {
        for (const char *w = WORDS[i].w; *w; w++, j->at++) {
            if (j->at >= j->t.n) return json_wrong(j, "EOF while parsing a value", j->t.n);
            if (j->t.p[j->at] != *w) return json_wrong(j, "expected ident", j->at + 1);
        }
        return WORDS[i].v;
    }
    size_t from = j->at; bool whole = true;
    #define DIGIT (j->at < j->t.n && j->t.p[j->at] >= '0' && j->t.p[j->at] <= '9')
    if (c == '-') j->at++;
    if (!DIGIT) return c != '-' ? json_wrong(j, "expected value", j->at + 1) : j->at < j->t.n ? json_wrong(j, "invalid number", j->at + 1) : json_wrong(j, "EOF while parsing a value", j->t.n);
    if (j->t.p[j->at] == '0') { j->at++; if (DIGIT) return json_wrong(j, "invalid number", j->at + 1); }
    while (DIGIT) j->at++;
    for (int part = 0; part < 2; part++) {
        if (j->at >= j->t.n || (part ? (j->t.p[j->at] | 32) != 'e' : j->t.p[j->at] != '.')) continue;
        whole = false; j->at++;
        if (part && j->at < j->t.n && (j->t.p[j->at] == '+' || j->t.p[j->at] == '-')) j->at++;
        if (!DIGIT) return j->at < j->t.n ? json_wrong(j, "invalid number", j->at + 1) : json_wrong(j, "EOF while parsing a value", j->t.n);
        while (DIGIT) j->at++;
    }
    #undef DIGIT
    Text t = {j->t.p + from, j->at - from}; double d;
    if (whole) {
        Val v = num_read(s, c == '-' ? (Text){t.p + 1, t.n - 1} : t, 10);
        if (wrong(v)) return v;
        if (c == '-') v = num_minus(s, v);
        if (v.kind == V_INT || (!v.big->minus && v.big->n <= 2)) return v;
    }
    if (!read_num(s, t, &d)) return WRONG;
    return isfinite(d) ? star_num(d) : json_wrong(j, "number out of range", j->at);
}
FN(f_decode) {
    UNUSED;
    Json j = {.s = s, .t = text_of(a[0].text)};
    Val v = json_value(&j);
    if (wrong(v)) return v;
    json_next(&j);
    return j.at < j.t.n ? json_wrong(&j, "trailing characters", j.at + 1) : v;
}

// ---- the lists of them
#define ONE(what, name, how) static const Param what[] = {{name, how}}
ONE(EL, "el", P_ANY | P_POS); ONE(OTHER, "other", P_ANY | P_POS); ONE(NEEDLE, "needle", P_ANY | P_POS); ONE(X, "x", P_ANY | P_POS); ONE(MAYBE_X, "x", P_ANY | P_OPT | P_POS); ONE(A, "a", P_ANY | P_POS); ONE(MAYBE_A, "a", P_ANY | P_OPT | P_POS);
ONE(POP, "index", P_INT | P_OPT | P_POS); ONE(ARGS, "args", P_REST); ONE(ITER, "args", P_REST | P_POS); ONE(TEXT_A, "a", P_TEXT | P_POS); ONE(TEXT_X, "x", P_TEXT | P_POS); ONE(NUM_X, "x", P_NUM | P_POS); ONE(CHR, "i", P_INT | P_POS); ONE(VALUE, "value", P_ANY | P_POS);
ONE(FLOATS, "a", P_NUM | P_BOOL | P_TEXT | P_OPT | P_POS);
static const Param SUM[] = {{"x", P_ANY | P_POS}, {"start", P_ANY | P_OPT}}, ROUND[] = {{"x", P_NUM | P_POS}, {"digits", P_INT | P_NONE | P_OPT}};
static const Param FIND[] = {{"needle", P_ANY | P_POS}, {"start", P_INT | P_NONE | P_OPT | P_POS}, {"end", P_INT | P_NONE | P_OPT | P_POS}}, INSERT[] = {{"index", P_INT | P_POS}, {"el", P_ANY | P_POS}},
    KEY[] = {{"key", P_ANY | P_POS}, {"default", P_ANY | P_OPT | P_POS}}, DPOP[] = {{"key", P_ANY | P_POS}, {"default", P_ANY | P_OPT}}, UPDATE[] = {{"pairs", P_ANY | P_OPT | P_POS}, {"kwargs", P_WORDS}},
    ENUM[] = {{"it", P_ANY | P_POS}, {"start", P_INT | P_OPT}}, GETATTR[] = {{"a", P_ANY | P_POS}, {"attr", P_TEXT | P_POS}, {"default", P_ANY | P_OPT | P_POS}}, HASATTR[] = {{"a", P_ANY | P_POS}, {"attr", P_TEXT | P_POS}},
    SORTED[] = {{"x", P_ANY | P_POS}, {"key", P_ANY | P_OPT | P_NAMED}, {"reverse", P_BOOL | P_OPT | P_NAMED}}, MAX[] = {{"args", P_REST}, {"key", P_ANY | P_OPT | P_NAMED}}, MAP[] = {{"func", P_CALL | P_POS}, {"seq", P_ANY | P_POS}},
    FILTER[] = {{"func", P_CALL | P_NONE | P_POS}, {"seq", P_ANY | P_POS}}, RANGE[] = {{"a1", P_INT | P_POS}, {"a2", P_INT | P_OPT | P_POS}, {"step", P_INT | P_OPT | P_POS}},
    INTS[] = {{"a", P_NUM | P_BOOL | P_TEXT | P_OPT | P_POS}, {"base", P_INT | P_OPT}}, PARTIAL[] = {{"func", P_ANY | P_POS}, {"args", P_REST}, {"kwargs", P_WORDS}};
const Native LIST_METHODS[] = {{"append", l_append, PARAMS(EL), NULL, NULL}, {"clear", l_clear, NULL, 0, NULL, NULL}, {"extend", l_extend, PARAMS(OTHER), NULL, NULL}, {"index", l_index, PARAMS(FIND), NULL, NULL}, {"insert", l_insert, PARAMS(INSERT), NULL, NULL},
    {"pop", l_pop, PARAMS(POP), NULL, NULL}, {"remove", l_remove, PARAMS(NEEDLE), NULL, NULL}, {"reverse", l_reverse, NULL, 0, NULL, NULL}};
const Native DICT_METHODS[] = {{"clear", d_clear, NULL, 0, NULL, NULL}, {"get", d_get, PARAMS(KEY), NULL, NULL}, {"items", d_list, NULL, 0, NULL, NULL}, {"keys", d_list, NULL, 0, NULL, NULL}, {"pop", d_pop, PARAMS(DPOP), NULL, NULL},
    {"popitem", d_popitem, NULL, 0, NULL, NULL}, {"setdefault", d_setdefault, PARAMS(KEY), NULL, NULL}, {"update", d_update, PARAMS(UPDATE), NULL, NULL}, {"values", d_list, NULL, 0, NULL, NULL}};
const Native BYTES_METHODS[] = {{"elems", b_elems, NULL, 0, NULL, NULL}};
const Native TYPE_METHODS[] = {{"check_matches", y_matches, PARAMS(VALUE), &SAYS, NULL}, {"matches", y_matches, PARAMS(VALUE), NULL, NULL}};
#define COUNT(a) sizeof a / sizeof *a
const size_t N_LIST_METHODS = COUNT(LIST_METHODS), N_DICT_METHODS = COUNT(DICT_METHODS), N_BYTES_METHODS = COUNT(BYTES_METHODS), N_TYPE_METHODS = COUNT(TYPE_METHODS);
static const Native FUNCTIONS[] = {
    {"fail", f_fail, PARAMS(ARGS), NULL, NULL}, {"any", f_any, PARAMS(X), NULL, NULL}, {"all", f_any, PARAMS(X), NULL, NULL}, {"dir", f_dir, PARAMS(X), NULL, NULL}, {"enumerate", f_enumerate, PARAMS(ENUM), NULL, NULL},
    {"getattr", f_getattr, PARAMS(GETATTR), NULL, NULL}, {"hasattr", f_hasattr, PARAMS(HASATTR), NULL, NULL}, {"hash", f_hash, PARAMS(TEXT_A), NULL, NULL}, {"len", f_len, PARAMS(A), &star_in_LEN, NULL}, {"reversed", f_reversed, PARAMS(A), NULL, NULL},
    {"sorted", f_sorted, PARAMS(SORTED), NULL, NULL}, {"type", f_type, PARAMS(A), NULL, "type"}, {"max", f_max, PARAMS(MAX), NULL, NULL}, {"min", f_max, PARAMS(MAX), NULL, NULL}, {"zip", f_zip, PARAMS(ITER), NULL, NULL},
    {"range", f_range, PARAMS(RANGE), NULL, "range"}, {"abs", f_abs, PARAMS(NUM_X), NULL, NULL}, {"bool", f_bool, PARAMS(MAYBE_X), NULL, "bool"}, {"int", f_int, PARAMS(INTS), NULL, "int"}, {"float", f_float, PARAMS(FLOATS), NULL, "float"},
    {"str", f_str, PARAMS(A), NULL, "string"}, {"repr", f_str, PARAMS(A), NULL, NULL}, {"chr", f_chr, PARAMS(CHR), NULL, NULL}, {"ord", f_ord, PARAMS(A), NULL, NULL}, {"tuple", f_list, PARAMS(MAYBE_A), NULL, "tuple"},
    {"list", f_list, PARAMS(MAYBE_A), NULL, "list"}, {"dict", f_dict, NULL, 0, &star_in_RAW, "dict"}, {"bytes", f_bytes, PARAMS(X), NULL, "bytes"}, {"struct", f_struct, NULL, 0, &star_in_RAW, "struct"}, {"map", f_map, PARAMS(MAP), NULL, NULL},
    {"sum", f_sum, PARAMS(SUM), NULL, NULL}, {"round", f_round, PARAMS(ROUND), NULL, NULL}, {"filter", f_map, PARAMS(FILTER), NULL, NULL}, {"partial", f_partial, PARAMS(PARTIAL), NULL, NULL}};
static const Native ENCODE = {"encode", f_encode, PARAMS(X), NULL, NULL}, DECODE = {"decode", f_decode, PARAMS(TEXT_X), NULL, NULL};
void lib_give(Star *s) {
    star_give(s, "None", star_none()); star_give(s, "True", star_bool(true)); star_give(s, "False", star_bool(false));
    for (size_t i = 0; i < COUNT(FUNCTIONS); i++) star_give(s, FUNCTIONS[i].name, star_native(s, &FUNCTIONS[i]));
    Val json = star_space(s, "json");
    star_give_in(s, json, "encode", star_native(s, &ENCODE)); star_give_in(s, json, "decode", star_native(s, &DECODE));
    star_give(s, "json", json);
}
