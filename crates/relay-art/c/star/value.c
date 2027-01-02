// What can be done with every value: compare, hash, print, reckon, index and walk over.
#include "star/in.h"

const char *star_type(Val v) {
    static const char *const NAME[] = {[V_UNSET] = "unset", [V_WRONG] = "wrong", [V_NONE] = "NoneType", [V_BOOL] = "bool", [V_INT] = "int", [V_NUM] = "float", [V_BIG] = "int", [V_TEXT] = "string",
        [V_BYTES] = "bytes", [V_LIST] = "list", [V_TUPLE] = "tuple", [V_DICT] = "dict", [V_RANGE] = "range", [V_STRUCT] = "struct", [V_DEF] = "function", [V_NATIVE] = "function", [V_BOUND] = "function",
        [V_PARTIAL] = "function", [V_SPACE] = "namespace", [V_ELLIPSIS] = "ellipsis", [V_TYPE] = "type", [V_CHARS] = "iterator", [V_HOST] = "", [V_CELL] = "cell"};
    return v.kind == V_HOST ? v.host->type->name : NAME[v.kind];
}
const char *op_name(uint32_t op) {
    static const char *const NAME[] = {[OP_OR] = "or", [OP_AND] = "and", [OP_EQ] = "==", [OP_NE] = "!=", [OP_LT] = "<", [OP_GT] = ">", [OP_LE] = "<=", [OP_GE] = ">=", [OP_IN] = "in", [OP_NOT_IN] = "not in",
        [OP_SUB] = "-", [OP_ADD] = "+", [OP_MUL] = "*", [OP_MOD] = "%", [OP_DIV] = "/", [OP_FLOOR] = "//", [OP_BAND] = "&", [OP_BOR] = "|", [OP_BXOR] = "^", [OP_SHL] = "<<", [OP_SHR] = ">>",
        [OP_PLUS] = "+", [OP_MINUS] = "-", [OP_BNOT] = "~"};
    return NAME[op];
}
Val no_op(Star *s, const char *op, Val a, Val b) {
    if (given(b)) return star_fail(s, "Operation `%s` not supported for types `%y` and `%y`", op, a, b);
    return star_fail(s, "Operation `%s` not supported on type `%y`", op, a);
}
bool as_32(Star *s, Val v, const char *how, int32_t *i) {
    if (in_32(v)) { *i = (int32_t)v.i; return true; }
    if (is_int(v)) star_fail(s, "Integer value is too big to fit in i32: %v", v);
    else star_fail(s, how, v);
    return false;
}

// ---- made
Val star_tuple(Star *s, const Val *of, size_t n) {
    if (n > 64 && !star_in_afford(s, n, sizeof(Val))) return WRONG;
    Tuple *t = star_in_room(s, sizeof *t + n * sizeof(Val));
    t->n = n;
    if (n) memcpy(t->p, of, n * sizeof(Val));
    return val_of(V_TUPLE, t);
}
Val star_list(Star *s, const Val *of, size_t n) {
    if (n > 64 && !star_in_afford(s, n, sizeof(Val))) return WRONG;
    List *l = star_in_room(s, sizeof *l);
    if (n) { l->p = star_in_room(s, n * sizeof(Val)); l->n = l->cap = n; memcpy(l->p, of, n * sizeof(Val)); }
    return val_of(V_LIST, l);
}
Val star_host(Star *s, const HostType *type, void *of) { Host *h = star_in_room(s, sizeof *h); h->type = type; h->of = of; return val_of(V_HOST, h); }
Val star_native(Star *s, const Native *n) { (void)s; return val_of(V_NATIVE, (void *)(uintptr_t)n); }
Val star_space(Star *s, const char *name) { Space *p = star_in_room(s, sizeof *p); p->name = name; return val_of(V_SPACE, p); }
static void give(Star *s, Dict *d, const char *name, Val v) { Str *k = str_word(s, (Text){name, strlen(name)}); dict_set(s, d, val_of(V_TEXT, k), str_hash(k), v); }
void star_give(Star *s, const char *name, Val v) { give(s, &s->globals, name, v); }
void star_give_in(Star *s, Val space, const char *name, Val v) { give(s, &((Space *)space.any)->names, name, v); }
bool list_push(Star *s, List *l, Val v) {
    if (l->n == l->cap) {
        size_t want = l->cap ? l->cap * 2 : 4;
        if (want > 256 && !star_in_afford(s, want, sizeof(Val))) return false;
        Val *p = star_in_room(s, want * sizeof(Val));
        if (l->n) memcpy(p, l->p, l->n * sizeof(Val));
        l->p = p; l->cap = want;
    }
    l->p[l->n++] = v;
    return true;
}

// ---- dicts: the pairs in the order they came, and from nine on a table of where each hash is
Val dict_new(Star *s, size_t want) {
    Dict *d = star_in_room(s, sizeof *d);
    if (want && star_in_afford(s, want, sizeof(Pair))) { d->p = star_in_room(s, want * sizeof(Pair)); d->cap = want; }
    return val_of(V_DICT, d);
}
Val star_dict(Star *s) { return dict_new(s, 0); }
static void dict_index(Star *s, Dict *d) {
    if (d->n <= 8) { d->slots = NULL; return; }
    if (!d->slots || d->n * 4 > (d->mask + 1) * 3) {
        size_t size = 32;
        while (size < d->n * 2) size *= 2;
        d->slots = star_in_room(s, size * 4); d->mask = size - 1;
    } else memset(d->slots, 0, (d->mask + 1) * 4);
    for (size_t i = 0; i < d->n; i++) {
        size_t k = d->p[i].hash & d->mask;
        while (d->slots[k]) k = (k + 1) & d->mask;
        d->slots[k] = (uint32_t)i + 1;
    }
}
static bool key_same(Star *s, Val a, Val b) {
    if (a.kind == V_TEXT && b.kind == V_TEXT) return a.text == b.text || same_text(text_of(a.text), text_of(b.text));
    return a.kind == b.kind || (is_num(a) && is_num(b)) ? star_in_same(s, a, b) == 1 : false;
}
Pair *dict_get(Star *s, const Dict *d, Val k, uint32_t h) {
    if (!d->slots) {
        for (size_t i = 0; i < d->n; i++) if (d->p[i].hash == h && key_same(s, d->p[i].key, k)) return &d->p[i];
        return NULL;
    }
    for (size_t at = h & d->mask; d->slots[at]; at = (at + 1) & d->mask) {
        Pair *p = &d->p[d->slots[at] - 1];
        if (p->hash == h && key_same(s, p->key, k)) return p;
    }
    return NULL;
}
Pair *dict_text(const Dict *d, Str *k) { return dict_get(NULL, d, val_of(V_TEXT, k), str_hash(k)); }
bool dict_set(Star *s, Dict *d, Val k, uint32_t h, Val v) {
    Pair *p = dict_get(s, d, k, h);
    if (p) { p->value = v; return true; }
    if (d->n == d->cap) {
        size_t want = d->cap ? d->cap * 2 : 4;
        if ((want > 256 && !star_in_afford(s, want, sizeof(Pair) + 8)) || want > UINT32_MAX) return false;
        Pair *q = star_in_room(s, want * sizeof(Pair));
        if (d->n) memcpy(q, d->p, d->n * sizeof(Pair));
        d->p = q; d->cap = want;
    }
    d->p[d->n++] = (Pair){k, v, h};
    if (d->n <= 8) return false;
    if (!d->slots || d->n * 4 > (d->mask + 1) * 3) { dict_index(s, d); return false; }
    size_t at = h & d->mask;
    while (d->slots[at]) at = (at + 1) & d->mask;
    d->slots[at] = (uint32_t)d->n;
    return false;
}
void dict_drop(Star *s, Dict *d, size_t at) {
    memmove(d->p + at, d->p + at + 1, (d->n - at - 1) * sizeof(Pair));
    d->n--;
    star_in_tock(s, 1 + d->n / 16);
    dict_index(s, d);
}
void dict_copy(Star *s, Dict *to, const Dict *from) {
    if (!to->n && from->n && star_in_afford(s, from->n, sizeof(Pair) + 8)) {
        to->p = star_in_room(s, from->n * sizeof(Pair)); to->n = to->cap = from->n; to->slots = NULL;
        memcpy(to->p, from->p, from->n * sizeof(Pair));
        dict_index(s, to);
    } else for (size_t i = 0; i < from->n && !s->failed; i++) dict_set(s, to, from->p[i].key, from->p[i].hash, from->p[i].value);
}
bool star_put(Star *s, Val dict, Val key, Val value) { uint32_t h; return hash_of(s, key, &h) && (dict_set(s, dict.dict, key, h, value), !s->failed); }

// ---- the same, and the order
bool star_in_truth(Val v) {
    switch (v.kind) {
        case V_NONE: return false;
        case V_BOOL: return v.b;
        case V_INT: return v.i != 0;
        case V_NUM: return v.d != 0.;
        case V_TEXT: case V_BYTES: return v.text->n != 0;
        case V_LIST: return v.list->n != 0;
        case V_TUPLE: return tuple_of(v)->n != 0;
        case V_DICT: return v.dict->n != 0;
        case V_RANGE: { const Range *r = v.any; return r->step > 0 ? r->from < r->to : r->from > r->to; }
        default: return true;
    }
}
int64_t range_len(const Range *r) {
    if (r->from == r->to || (r->to >= r->from) != (r->step > 0)) return 0;
    // As the Rust does it, whose 32 bits are full where the two ends lie further apart than an int says.
    uint64_t far = (uint64_t)(int64_t)(int32_t)(r->step > 0 ? (uint32_t)r->to - (uint32_t)r->from : (uint32_t)r->from - (uint32_t)r->to);
    uint64_t step = (uint64_t)(int64_t)(r->step > 0 ? r->step : (int32_t)(0 - (uint32_t)r->step));
    int32_t n = (int32_t)(uint32_t)((far - 1) / step + 1);
    return n >= 0 ? n : -1;
}
static bool guard(Star *s) {
    if (s->deep >= s->rules.deep) { star_fail(s, "Too many recursion levels"); return false; }
    if (low(s) || !tick(s)) return false;
    s->deep++;
    return true;
}
static int all_same(Star *s, const Val *a, const Val *b, size_t n) {
    for (size_t i = 0; i < n; i++) { if (!tick(s)) return -1; int r = star_in_same(s, a[i], b[i]); if (r != 1) return r; }
    return 1;
}
static Pair *struct_get(const Struct *t, Val k) { for (size_t i = 0; i < t->n; i++) if (same_text(text_of(t->p[i].key.text), text_of(k.text))) return (Pair *)(uintptr_t)&t->p[i]; return NULL; }
static int same_in(Star *s, Val a, Val b) {
    switch (a.kind) {
        case V_LIST: return a.list->n == b.list->n ? all_same(s, a.list->p, b.list->p, a.list->n) : 0;
        case V_TUPLE: return tuple_of(a)->n == tuple_of(b)->n ? all_same(s, tuple_of(a)->p, tuple_of(b)->p, tuple_of(a)->n) : 0;
        case V_DICT:
            if (a.dict->n != b.dict->n) return 0;
            for (size_t i = 0; i < a.dict->n; i++) {
                const Pair *p = &a.dict->p[i], *q = dict_get(s, b.dict, p->key, p->hash);
                int r = s->failed ? -1 : q ? star_in_same(s, p->value, q->value) : 0;
                if (r != 1) return r;
            }
            return 1;
        case V_STRUCT: {
            const Struct *x = a.any, *y = b.any;
            if (x->n != y->n) return 0;
            for (size_t i = 0; i < x->n; i++) {
                const Pair *q = struct_get(y, x->p[i].key);
                if (!star_in_tock(s, 1 + y->n / 16)) return -1;
                int r = q ? star_in_same(s, x->p[i].value, q->value) : 0;
                if (r != 1) return r;
            }
            return 1;
        }
        case V_RANGE: {
            const Range *x = a.any, *y = b.any;
            int64_t n = range_len(x), m = range_len(y);
            if (n < 0 || m < 0) { star_fail(s, "Integer overflow"); return -1; }
            if (!n || !m) return n == m;
            if (x->from != y->from) return 0;
            return n == m && (n == 1 || x->step == y->step);
        }
        default: return 0;
    }
}
int star_in_same(Star *s, Val a, Val b) {
    if (is_num(a) && is_num(b)) return num_same(a, b);
    if (a.kind != b.kind) return 0;
    switch (a.kind) {
        case V_NONE: case V_ELLIPSIS: return 1;
        case V_BOOL: return a.b == b.b;
        case V_TEXT: case V_BYTES: return a.text == b.text || same_text(text_of(a.text), text_of(b.text));
        case V_HOST: return a.host == b.host || (a.host->type == b.host->type && a.host->type->same && a.host->type->same(a, b));
        default: break;
    }
    if (a.any == b.any) return 1;
    if (!guard(s)) return -1;
    int r = same_in(s, a, b);
    s->deep--;
    return r;
}
static int bytes_cmp(Text a, Text b) {
    size_t n = a.n < b.n ? a.n : b.n;
    int c = n ? memcmp(a.p, b.p, n) : 0;
    return c ? (c > 0) - (c < 0) : (a.n > b.n) - (a.n < b.n);
}
static bool order_all(Star *s, const Val *a, size_t n, const Val *b, size_t m, int *is) {
    for (size_t i = 0; i < n && i < m; i++) { if (!tick(s) || !star_in_order(s, a[i], b[i], is)) return false; if (*is) return true; }
    *is = (n > m) - (n < m);
    return true;
}
static const Pair **by_name(Star *s, const Struct *t) {
    const Pair **o = star_in_room(s, t->n * sizeof *o);
    for (size_t i = 0; i < t->n; i++) {
        size_t k = i;
        for (; k && bytes_cmp(text_of(o[k - 1]->key.text), text_of(t->p[i].key.text)) > 0; k--) o[k] = o[k - 1];
        o[k] = &t->p[i];
        if (!star_in_tock(s, 1 + (i - k) / 4)) return NULL;
    }
    return o;
}
static bool order_in(Star *s, Val a, Val b, int *is) {
    if (a.kind == V_LIST) return order_all(s, a.list->p, a.list->n, b.list->p, b.list->n, is);
    if (a.kind == V_TUPLE) return order_all(s, tuple_of(a)->p, tuple_of(a)->n, tuple_of(b)->p, tuple_of(b)->n, is);
    const Struct *x = a.any, *y = b.any;
    *is = (x->n > y->n) - (x->n < y->n);
    if (*is) return true;
    const Pair **p = by_name(s, x), **q = p ? by_name(s, y) : NULL;
    if (!q) return false;
    for (size_t i = 0; i < x->n; i++) {
        *is = bytes_cmp(text_of(p[i]->key.text), text_of(q[i]->key.text));
        if (*is) return true;
        if (!star_in_order(s, p[i]->value, q[i]->value, is)) return false;
        if (*is) return true;
    }
    return true;
}
bool star_in_order(Star *s, Val a, Val b, int *is) {
    if (is_num(a) && is_num(b)) { *is = num_cmp(a, b); return true; }
    const char *op = "compare";
    switch (a.kind) {
        case V_BOOL: if (b.kind == V_BOOL) { *is = a.b - b.b; return true; } op = "<>"; break;
        case V_TEXT: case V_BYTES: if (a.kind == b.kind) { *is = bytes_cmp(text_of(a.text), text_of(b.text)); return (a.text->n | b.text->n) < 4096 || star_in_tock(s, a.text->n / 256 < b.text->n / 256 ? a.text->n / 256 : b.text->n / 256); } op = "cmp()"; break;
        case V_LIST: case V_TUPLE: case V_STRUCT: {
            if (a.kind != b.kind) { op = "cmp()"; break; }
            if (!guard(s)) return false;
            bool ok = order_in(s, a, b, is);
            s->deep--;
            return ok;
        }
        default: break;
    }
    no_op(s, op, a, b);
    return false;
}
static bool hash_in(Star *s, Val v, uint64_t *h) {
    uint32_t k;
    switch (v.kind) {
        case V_NONE: *h = 0xF9C2263D; return true;
        case V_BOOL: *h = v.b ? 0xA4ACBA08 : 0x71E8BA71; return true;
        case V_INT: case V_NUM: case V_BIG: *h = num_hash(v); return true;
        case V_TEXT: case V_BYTES: *h = str_hash(v.text); return true;
        case V_TUPLE: {
            uint64_t o = 7;
            if (low(s)) return false;
            for (size_t i = 0; i < tuple_of(v)->n; i++) { if (!tick(s) || !hash_of(s, tuple_of(v)->p[i], &k)) return false; o = o * 0x100000001B3 + k; }
            *h = o; return true;
        }
        case V_STRUCT: {
            const Struct *t = v.any; uint64_t o = t->n;
            if (low(s)) return false;
            for (size_t i = 0; i < t->n; i++) { if (!tick(s) || !hash_of(s, t->p[i].value, &k)) return false; o += ((uint64_t)str_hash(t->p[i].key.text) * 31 + k) * 0x9E3779B97F4A7C15; }
            *h = o; return true;
        }
        case V_DEF: case V_NATIVE: case V_TYPE: *h = 11; return true;
        case V_HOST: if (v.host->type->hash) return v.host->type->hash(v, h); break;
        default: break;
    }
    star_fail(s, "Value of type `%y` is not hashable", v);
    return false;
}
bool hash_of(Star *s, Val v, uint32_t *h) {
    if (v.kind == V_TEXT) { *h = str_hash(v.text); return true; }
    uint64_t o = 0;
    if (!hash_in(s, v, &o)) return false;
    o = (o ^ o >> 32) * 0x9E3779B97F4A7C15;
    *h = (uint32_t)(o >> 32);
    return true;
}

// ---- printed
static void put_pairs(Buf *b, const char *open, const Pair *p, size_t n, const char *is, bool plain, char close) {
    put_s(b, open);
    for (size_t i = 0; i < n && !b->s->failed; i++) {
        if (i) star_in_put(b, ", ", 2);
        if (plain) star_in_put(b, p[i].key.text->p, p[i].key.text->n); else put_val(b, p[i].key);
        put_s(b, is);
        put_val(b, p[i].value);
    }
    put_c(b, close);
}
static void put_all(Buf *b, const Val *p, size_t n) { for (size_t i = 0; i < n && !b->s->failed; i++) { if (i) star_in_put(b, ", ", 2); put_val(b, p[i]); } }
static void put_bytes(Buf *b, const Str *t) {
    star_in_put(b, "b\"", 2);
    for (const char *p = t->p, *end = t->p + t->n; p < end;) {
        uint8_t c = (uint8_t)*p; size_t n = 0;
        if (c >= 0x80) for (size_t k = 2; k <= 4 && k <= (size_t)(end - p) && !n; k++) if (good_text(p, k)) n = k;
        static const char HEX[] = "0123456789abcdef";
        if (n) {
            const char *q = p; uint32_t l = star_in_letter(&q, end);
            p = q;
            if (is_alpha(l) || is_numeric(l)) { put_letter(b, l); continue; }
            put_s(b, l < 0x10000 ? "\\u" : "\\U");
            for (int k = l < 0x10000 ? 4 : 8; k-- > 0;) put_c(b, HEX[l >> (4 * k) & 15]);
            continue;
        }
        p++;
        if (c == '"' || c == '\\') { put_c(b, '\\'); put_c(b, (char)c); }
        else if (c == '\n') star_in_put(b, "\\n", 2);
        else if (c == '\r') star_in_put(b, "\\r", 2);
        else if (c == '\t') star_in_put(b, "\\t", 2);
        else if (c >= 0x20 && c < 0x7f) put_c(b, (char)c);
        else { star_in_put(b, "\\x", 2); put_c(b, HEX[c >> 4]); put_c(b, HEX[c & 15]); }
    }
    put_c(b, '"');
}
static void put_in(Buf *b, Val v) {
    switch (v.kind) {
        case V_LIST: put_c(b, '['); put_all(b, v.list->p, v.list->n); put_c(b, ']'); break;
        case V_TUPLE: put_c(b, '('); put_all(b, tuple_of(v)->p, tuple_of(v)->n); put_s(b, tuple_of(v)->n == 1 ? ",)" : ")"); break;
        case V_DICT: put_pairs(b, "{", v.dict->p, v.dict->n, ": ", false, '}'); break;
        case V_STRUCT: put_pairs(b, "struct(", ((const Struct *)v.any)->p, ((const Struct *)v.any)->n, "=", true, ')'); break;
        case V_SPACE: put_pairs(b, "namespace(", ((const Space *)v.any)->names.p, ((const Space *)v.any)->names.n, "=", true, ')'); break;
        default: {
            const Partial *p = v.any;
            put_s(b, "partial("); put_val(b, p->f); put_s(b, ", *["); put_all(b, p->pos->p, p->pos->n);
            put_s(b, "], **{"); put_pairs(b, "", p->named->p, p->named->n, ":", true, '}'); put_c(b, ')');
        }
    }
}
void put_val(Buf *b, Val v) {
    Star *s = b->s;
    switch (v.kind) {
        case V_NONE: star_in_put(b, "None", 4); return;
        case V_BOOL: put_s(b, v.b ? "True" : "False"); return;
        case V_INT: case V_BIG: put_int(b, v, 10, false); return;
        case V_NUM: put_num(b, v.d, 'e'); return;
        case V_TEXT: put_repr(b, text_of(v.text)); return;
        case V_BYTES: put_bytes(b, v.text); return;
        case V_RANGE: {
            const Range *r = v.any;
            put_s(b, "range(");
            if (r->step != 1 || r->from) { put_int(b, star_int(r->from), 10, false); star_in_put(b, ", ", 2); }
            put_int(b, star_int(r->to), 10, false);
            if (r->step != 1) { star_in_put(b, ", ", 2); put_int(b, star_int(r->step), 10, false); }
            put_c(b, ')'); return;
        }
        case V_DEF: { Text t = ((const Fun *)v.any)->def->full; star_in_put(b, t.p, t.n); return; }
        case V_NATIVE: put_s(b, ((const Native *)v.any)->name); return;
        case V_BOUND: put_s(b, ((const BoundTo *)v.any)->of->name); return;
        case V_ELLIPSIS: put_s(b, "Ellipsis"); return;
        case V_CHARS: put_s(b, "iterator"); return;
        case V_TYPE: put_type(b, v.any); return;
        case V_HOST: {
            Text t = v.host->type->show ? v.host->type->show(s, v) : (Text){v.host->type->name, strlen(v.host->type->name)};
            star_in_put(b, t.p, t.n); return;
        }
        case V_LIST: case V_TUPLE: case V_DICT: case V_STRUCT: case V_SPACE: case V_PARTIAL: break;
        default: put_s(b, star_type(v)); return;
    }
    // One that holds itself is not printed for ever.
    for (const struct Shown *up = s->shown; up; up = up->up) if (up->p == v.any) {
        put_s(b, v.kind == V_LIST ? "[...]" : v.kind == V_TUPLE ? "(...)" : v.kind == V_DICT ? "{...}" : v.kind == V_STRUCT ? "struct(...)" : v.kind == V_SPACE ? "namespace(...)" : "partial(...)");
        return;
    }
    if ((const char *)__builtin_frame_address(0) <= s->floor) { if (!s->failed) low(s); return; }
    struct Shown here = {s->shown, v.any};
    s->shown = &here;
    put_in(b, v);
    s->shown = here.up;
}
void put_str(Buf *b, Val v) {
    if (v.kind == V_TEXT) { star_in_put(b, v.text->p, v.text->n); return; }
    if (v.kind != V_BYTES) { put_val(b, v); return; }
    // What is no text becomes the letter for that, one for as much as could have begun a letter.
    for (const char *p = v.text->p, *end = p + v.text->n; p < end;) {
        size_t n = 0, left = (size_t)(end - p);
        for (size_t k = 1; k <= 4 && k <= left && !n; k++) if (good_text(p, k)) n = k;
        if (n) { star_in_put(b, p, n); p += n; continue; }
        const uint8_t *q = (const uint8_t *)p; uint8_t c = q[0];
        size_t bad = 1;
        if (left > 1 && c >= 0xE0 && c < 0xF5 && (q[1] & 0xC0) == 0x80 && !(c == 0xE0 && q[1] < 0xA0) && !(c == 0xED && q[1] > 0x9F) && !(c == 0xF0 && q[1] < 0x90) && !(c == 0xF4 && q[1] > 0x8F)) {
            bad = 2;
            if (c >= 0xF0 && left > 2 && (q[2] & 0xC0) == 0x80) bad = 3;
        }
        put_letter(b, 0xFFFD); p += bad;
    }
}
Text star_repr(Star *s, Val v) { Buf b = {.s = s}; put_val(&b, v); return buf_text(&b); }
Text star_str(Star *s, Val v) { Buf b = {.s = s}; put_str(&b, v); return buf_text(&b); }

// ---- walked over
bool star_in_walk(Star *s, Walk *w, Val v) {
    *w = (Walk){.of = v};
    switch (v.kind) {
        case V_LIST: w->p = v.list->p; w->n = v.list->n; v.list->held++; return true;
        case V_TUPLE: w->p = tuple_of(v)->p; w->n = tuple_of(v)->n; return true;
        case V_DICT: w->n = v.dict->n; v.dict->held++; return true;
        case V_RANGE: return true;
        case V_CHARS: { const Str *t = ((const Chars *)v.any)->of; w->c = t->p; w->end = t->p + t->n; return true; }
        default: no_op(s, "(iter)", v, UNSET); return false;
    }
}
bool walk_next(Star *s, Walk *w, Val *v) {
    if (!tick(s)) return false;
    switch (w->of.kind) {
        case V_LIST: case V_TUPLE: if (w->at == w->n) return false; *v = w->p[w->at++]; return true;
        case V_DICT: if (w->at == w->n) return false; *v = w->of.dict->p[w->at++].key; return true;
        case V_RANGE: {
            const Range *r = w->of.any; int64_t i = r->from + (int64_t)w->at * r->step;
            if (i < INT32_MIN || i > INT32_MAX || !(r->step > 0 ? i < r->to : i > r->to)) return false;
            w->at++; *v = star_int(i); return true;
        }
        default: {
            const char *was = w->c;
            if (was == w->end) return false;
            uint32_t c = star_in_letter(&w->c, w->end);
            *v = ((const Chars *)w->of.any)->chars ? star_text(s, (Text){was, (size_t)(w->c - was)}) : star_int(c);
            return true;
        }
    }
}
void walk_end(Walk *w) { if (w->of.kind == V_LIST) w->of.list->held--; else if (w->of.kind == V_DICT) w->of.dict->held--; }
bool star_items(Star *s, Val v, const Val **items, size_t *n) {
    if (v.kind == V_TUPLE) { *items = tuple_of(v)->p; *n = tuple_of(v)->n; return true; }
    List l = {0}; Walk w; Val x;
    if (!star_in_walk(s, &w, v)) return false;
    if (v.kind == V_LIST) { l.cap = v.list->n; if (star_in_afford(s, l.cap, sizeof(Val))) l.p = star_in_room(s, l.cap * sizeof(Val)); }
    while (!s->failed && walk_next(s, &w, &x) && list_push(s, &l, x)) {}
    walk_end(&w);
    *items = l.p; *n = l.n;
    return !s->failed;
}

// ---- places
Val star_in_length(Star *s, Val v) {
    switch (v.kind) {
        case V_TEXT: return star_int((int64_t)str_chars(v.text));
        case V_BYTES: return star_int((int64_t)v.text->n);
        case V_LIST: return star_int((int64_t)v.list->n);
        case V_TUPLE: return star_int((int64_t)tuple_of(v)->n);
        case V_DICT: return star_int((int64_t)v.dict->n);
        case V_RANGE: { int64_t n = range_len(v.any); return n < 0 ? star_fail(s, "Integer overflow") : star_int(n); }
        default: return no_op(s, "len()", v, UNSET);
    }
}
static bool place_of(Star *s, Val at, size_t len, size_t *i) {
    int32_t k;
    if (!as_32(s, at, "Expected `int`, but got `%e`", &k)) return false;
    int64_t o = k < 0 ? k + (int64_t)len : k;
    if (o < 0 || o >= (int64_t)len) {
        // As it was written, where it counts from the end.
        if (len) star_fail(s, "Index `%i` is out of bound: there are %i, 0 to %i", (int64_t)k, (int64_t)len, (int64_t)len - 1); else star_fail(s, "Index `%i` is out of bound: it is empty", (int64_t)k);
        return false;
    }
    *i = (size_t)o;
    return true;
}
/// A key that is not there: the nearest that is, or the first few.
static Val no_key(Star *s, const Dict *d, Val at) {
    enum { SAID = 8, LOOKED = 512 };
    size_t n = 0;
    if (at.kind == V_TEXT && d->n <= LOOKED) {
        const char **all = star_in_room(s, (d->n + 1) * sizeof *all);
        for (size_t i = 0; i < d->n; i++) if (d->p[i].key.kind == V_TEXT) { const Text t = text_of(d->p[i].key.text); char *o = star_in_room(s, t.n + 1); memcpy(o, t.p, t.n); all[n++] = o; }
        const char *near = star_nearest(s, text_of(at.text), all, n);
        if (near) return star_fail(s, "Key `%v` was not found; did you mean `\"%s\"`?", at, near);
    }
    if (!d->n) return star_fail(s, "Key `%v` was not found: the dict is empty", at);
    Buf b = {.s = s};
    for (size_t i = 0; i < d->n && i < SAID; i++) { if (i) put_s(&b, ", "); put_val(&b, d->p[i].key); }
    return star_fail(s, d->n > SAID ? "Key `%v` was not found; there are %t .." : d->n > 1 ? "Key `%v` was not found; there are %t" : "Key `%v` was not found; there is %t", at, buf_text(&b));
}
Val get_at(Star *s, Val of, Val at) {
    size_t i;
    switch (of.kind) {
        case V_LIST: return place_of(s, at, of.list->n, &i) ? of.list->p[i] : WRONG;
        case V_TUPLE: return place_of(s, at, tuple_of(of)->n, &i) ? tuple_of(of)->p[i] : WRONG;
        case V_DICT: {
            uint32_t h;
            if (!hash_of(s, at, &h)) return WRONG;
            const Pair *p = dict_get(s, of.dict, at, h);
            return p ? p->value : no_key(s, of.dict, at);
        }
        case V_TEXT: return text_at(s, of.text, at);
        case V_BYTES: return place_of(s, at, of.text->n, &i) ? star_int((uint8_t)of.text->p[i]) : WRONG;
        case V_RANGE: {
            const Range *r = of.any; int64_t n = range_len(r);
            if (n < 0) return star_fail(s, "Integer overflow");
            return place_of(s, at, (size_t)n, &i) ? star_int((int32_t)(r->from + (int64_t)r->step * (int64_t)i)) : WRONG;
        }
        default: {
            Val t = type_index(s, of, at, UNSET);
            return given(t) ? t : no_op(s, "[]", of, of.kind == V_NATIVE ? UNSET : at);
        }
    }
}
static bool slice_end(Star *s, Val v, int64_t len, int64_t none, int64_t low_, int64_t *o) {
    int32_t k;
    *o = none;
    if (!given(v) || v.kind == V_NONE) return true;
    if (!as_32(s, v, "Expected `int`, but got `%e`", &k)) return false;
    int64_t i = k < 0 ? k + len : k;
    *o = i < low_ ? low_ : i > len + low_ ? len + low_ : i;
    return true;
}
static bool slice_of(Star *s, int64_t len, Val from, Val to, Val step, int64_t *a, int64_t *b, int64_t *by) {
    int32_t k = 1;
    if (given(step) && step.kind != V_NONE && !as_32(s, step, "Expected `int`, but got `%e`", &k)) return false;
    if (!k) { star_fail(s, "Index `0` is out of bound"); return false; }
    *by = k;
    return slice_end(s, from, len, k < 0 ? len - 1 : 0, k < 0 ? -1 : 0, a) && slice_end(s, to, len, k < 0 ? -1 : len, k < 0 ? -1 : 0, b);
}
Val get_slice(Star *s, Val of, Val from, Val to, Val step) {
    int64_t a, b, by;
    switch (of.kind) {
        case V_TEXT: return text_slice(s, of.text, from, to, step);
        case V_LIST: case V_TUPLE: case V_BYTES: {
            size_t len = of.kind == V_LIST ? of.list->n : of.kind == V_TUPLE ? tuple_of(of)->n : of.text->n, n = 0;
            if (!slice_of(s, (int64_t)len, from, to, step, &a, &b, &by)) return WRONG;
            if (by > 0 && a < b) n = (size_t)((b - a - 1) / by + 1);
            if (by < 0 && a > b) n = (size_t)((a - b - 1) / -by + 1);
            if (!star_in_tock(s, 1 + n / 16)) return WRONG;
            if (of.kind == V_BYTES) {
                Str *t = str_new(s, n);
                if (s->failed) return WRONG;
                for (size_t i = 0; i < n; i++) t->p[i] = of.text->p[a + (int64_t)i * by];
                return val_of(V_BYTES, t);
            }
            const Val *p = of.kind == V_LIST ? of.list->p : tuple_of(of)->p;
            if (by == 1) return of.kind == V_LIST ? star_list(s, n ? p + a : NULL, n) : star_tuple(s, n ? p + a : NULL, n);
            if (!star_in_afford(s, n, sizeof(Val))) return WRONG;
            Val *o = star_in_room(s, n * sizeof(Val));
            for (size_t i = 0; i < n; i++) o[i] = p[a + (int64_t)i * by];
            return of.kind == V_LIST ? star_list(s, o, n) : star_tuple(s, o, n);
        }
        case V_RANGE: {
            const Range *r = of.any; int64_t n = range_len(r); int32_t x, y, z;
            if (n < 0) return star_fail(s, "Integer overflow");
            if (!slice_of(s, n, from, to, step, &a, &b, &by)) return WRONG;
            if (__builtin_mul_overflow((int32_t)a, r->step, &x) || __builtin_add_overflow(x, r->from, &x) || __builtin_mul_overflow((int32_t)b, r->step, &y) || __builtin_add_overflow(y, r->from, &y)
                || __builtin_mul_overflow((int32_t)by, r->step, &z)) return star_fail(s, "Integer overflow");
            Range *o = star_in_room(s, sizeof *o);
            *o = (Range){x, y, z};
            return val_of(V_RANGE, o);
        }
        default: return no_op(s, "[::]", of, UNSET);
    }
}
static bool may_change(Star *s, uint32_t held) {
    if (held) star_fail(s, "This operation mutates an iterable for an iterator while iterating.");
    return !held;
}
bool set_at(Star *s, Val of, Val at, Val v) {
    size_t i; uint32_t h;
    if (of.kind == V_LIST) {
        if (!place_of(s, at, of.list->n, &i) || !may_change(s, of.list->held)) return false;
        of.list->p[i] = v;
        return true;
    }
    if (of.kind == V_DICT) {
        if (!hash_of(s, at, &h) || !may_change(s, of.dict->held)) return false;
        dict_set(s, of.dict, at, h, v);
        return !s->failed;
    }
    star_fail(s, "Immutable");
    return false;
}

// ---- reckoned
static Val joined(Star *s, Val a, const Val *p, size_t n, const Val *q, size_t m) {
    if (!star_in_afford(s, n + m, sizeof(Val))) return WRONG;
    Val *o; Val v;
    if (a.kind == V_LIST) { List *l = star_in_room(s, sizeof *l); l->p = o = star_in_room(s, (n + m) * sizeof(Val)); l->n = l->cap = n + m; v = val_of(V_LIST, l); }
    else { Tuple *t = star_in_room(s, sizeof *t + (n + m) * sizeof(Val)); t->n = n + m; o = t->p; v = val_of(V_TUPLE, t); }
    if (n) memcpy(o, p, n * sizeof(Val));
    if (m) memcpy(o + n, q, m * sizeof(Val));
    return star_in_tock(s, 1 + (n + m) / 16) ? v : WRONG;
}
static Val add(Star *s, Val a, Val b) {
    if (a.kind != b.kind) return UNSET;
    if (a.kind == V_TEXT || a.kind == V_BYTES) {
        if (!a.text->n) return b;
        if (!b.text->n) return a;
        Str *t = str_new(s, a.text->n + b.text->n);
        if (s->failed || !star_in_tock(s, 1 + t->n / 256)) return WRONG;
        memcpy(t->p, a.text->p, a.text->n); memcpy(t->p + a.text->n, b.text->p, b.text->n);
        return val_of(a.kind, t);
    }
    if (a.kind == V_LIST) return joined(s, a, a.list->p, a.list->n, b.list->p, b.list->n);
    if (a.kind == V_TUPLE) return joined(s, a, tuple_of(a)->p, tuple_of(a)->n, tuple_of(b)->p, tuple_of(b)->n);
    return UNSET;
}
static Val times(Star *s, Val a, Val b) {
    int32_t k;
    if (a.kind != V_TEXT && a.kind != V_BYTES && a.kind != V_LIST && a.kind != V_TUPLE) return UNSET;
    if (!is_int(b)) return UNSET;
    if (!as_32(s, b, "", &k)) return WRONG;
    size_t n = k > 0 ? (size_t)k : 0;
    bool text = a.kind == V_TEXT || a.kind == V_BYTES;
    size_t each = text ? a.text->n : a.kind == V_LIST ? a.list->n : tuple_of(a)->n;
    if (!each) n = 0;
    if (each > INT64_MAX / 64 / (n + 1) || !star_in_afford(s, each * n, text ? 1 : sizeof(Val))) { star_in_afford(s, SIZE_MAX, 1); return WRONG; }
    if (!star_in_tock(s, 1 + each * n / 64)) return WRONG;
    if (text) {
        Str *t = str_new(s, each * n);
        if (s->failed) return WRONG;
        for (size_t i = 0; i < n; i++) memcpy(t->p + i * each, a.text->p, each);
        return val_of(a.kind, t);
    }
    const Val *p = a.kind == V_LIST ? a.list->p : tuple_of(a)->p; Val *o, v;
    if (a.kind == V_LIST) { List *l = star_in_room(s, sizeof *l); if (n) l->p = star_in_room(s, each * n * sizeof(Val)); l->n = l->cap = each * n; o = l->p; v = val_of(V_LIST, l); }
    else { Tuple *t = star_in_room(s, sizeof *t + each * n * sizeof(Val)); t->n = each * n; o = t->p; v = val_of(V_TUPLE, t); }
    for (size_t i = 0; i < n; i++) memcpy(o + i * each, p, each * sizeof(Val));
    return v;
}
static Val in(Star *s, Val a, Val b) {
    int32_t i; size_t at; uint32_t h;
    switch (b.kind) {
        case V_LIST: case V_TUPLE: {
            const Val *p = b.kind == V_LIST ? b.list->p : tuple_of(b)->p; size_t n = b.kind == V_LIST ? b.list->n : tuple_of(b)->n;
            if (!star_in_tock(s, 1 + n / 16)) return WRONG;
            for (size_t k = 0; k < n; k++) { int r = star_in_same(s, p[k], a); if (r) return r < 0 ? WRONG : star_bool(true); }
            return star_bool(false);
        }
        case V_DICT: return hash_of(s, a, &h) ? star_bool(dict_get(s, b.dict, a, h) != NULL) : WRONG;
        case V_TEXT:
            if (a.kind != V_TEXT) return star_fail(s, "Type of parameters mismatch, expected `str`, actual `%e`", a);
            return star_bool(text_find(text_of(b.text), text_of(a.text), &at));
        case V_BYTES:
            if (in_32(a)) {
                if (a.i < 0 || a.i > 255) return star_fail(s, "byte value must be in range 0..=255, got %i", a.i);
                return star_bool(b.text->n && memchr(b.text->p, (int)a.i, b.text->n) != NULL);
            }
            if (a.kind != V_BYTES) return star_fail(s, "argument to 'in bytes' must be an int or bytes, not '%y'", a);
            return star_bool(text_find(text_of(b.text), text_of(a.text), &at));
        case V_RANGE: {
            const Range *r = b.any;
            if (in_32(a)) i = (int32_t)a.i;
            else if (a.kind != V_NUM || !num_32(a.d, &i)) return star_bool(false);
            if (!star_in_truth(b)) return star_bool(false);
            if (r->from == i) return star_bool(true);
            if (r->step > 0 ? i < r->from || i >= r->to : i > r->from || i <= r->to) return star_bool(false);
            // As the Rust does it, in 32 bits made wide again.
            uint64_t far = (uint64_t)(int64_t)(int32_t)(r->step > 0 ? (uint32_t)i - (uint32_t)r->from : (uint32_t)r->from - (uint32_t)i);
            return star_bool(far % (uint64_t)(int64_t)(r->step > 0 ? r->step : (int32_t)(0 - (uint32_t)r->step)) == 0);
        }
        default: return no_op(s, "in", a, b);
    }
}
Val val_op(Star *s, uint32_t op, Val a, Val b) {
    if (is_num(a) && is_num(b) && op >= OP_SUB) {
        Val v = num_op(s, op, a, b);
        return given(v) ? v : no_op(s, op_name(op), a, b);
    }
    int c = 0; Val v = UNSET;
    switch (op) {
        case OP_EQ: case OP_NE: c = star_in_same(s, a, b); return c < 0 ? WRONG : star_bool((c == 1) == (op == OP_EQ));
        case OP_LT: return star_in_order(s, a, b, &c) ? star_bool(c < 0) : WRONG;
        case OP_GT: return star_in_order(s, a, b, &c) ? star_bool(c > 0) : WRONG;
        case OP_LE: return star_in_order(s, a, b, &c) ? star_bool(c <= 0) : WRONG;
        case OP_GE: return star_in_order(s, a, b, &c) ? star_bool(c >= 0) : WRONG;
        case OP_IN: case OP_NOT_IN: v = in(s, a, b); return wrong(v) || op == OP_IN ? v : star_bool(!v.b);
        case OP_ADD: v = add(s, a, b); break;
        case OP_MUL: v = times(s, a, b); if (!given(v)) v = times(s, b, a); break;
        case OP_MOD: if (a.kind == V_TEXT) return text_percent(s, a.text, b); break;
        case OP_BOR:
            if (a.kind == V_DICT && b.kind == V_DICT) {
                v = dict_new(s, 0);
                dict_copy(s, v.dict, a.dict); dict_copy(s, v.dict, b.dict);
                return s->failed ? WRONG : v;
            }
            v = type_or(s, a, b);
            break;
        default: break;
    }
    if (given(v)) return v;
    if (a.kind == V_HOST && a.host->type->op) v = a.host->type->op(s, op, a, b, false);
    if (!given(v) && b.kind == V_HOST && b.host->type->op && (op == OP_ADD || op == OP_MUL || op == OP_SUB)) v = b.host->type->op(s, op, b, a, true);
    return given(v) ? v : no_op(s, op_name(op), a, b);
}
Val val_change(Star *s, uint32_t op, Val a, Val b) {
    if (op == OP_ADD && a.kind == V_LIST) {
        Walk w; Val v;
        if (!may_change(s, a.list->held)) return WRONG;
        if (b.kind == V_LIST && b.list == a.list) { size_t n = a.list->n; for (size_t i = 0; i < n; i++) { Val x = a.list->p[i]; if (!list_push(s, a.list, x)) return WRONG; } return a; }
        if (!star_in_walk(s, &w, b)) return WRONG;
        while (walk_next(s, &w, &v) && list_push(s, a.list, v)) {}
        walk_end(&w);
        return s->failed ? WRONG : a;
    }
    if (op == OP_BOR && a.kind == V_DICT) {
        if (b.kind != V_DICT) return no_op(s, "|=", a, b);
        if (!may_change(s, a.dict->held)) return WRONG;
        if (a.dict != b.dict) dict_copy(s, a.dict, b.dict);
        return s->failed ? WRONG : a;
    }
    return val_op(s, op, a, b);
}
Val val_sign(Star *s, uint32_t op, Val a) {
    if (op == OP_MINUS && is_num(a)) return num_minus(s, a);
    if (op == OP_PLUS && is_num(a)) return a;
    if (op == OP_BNOT && is_int(a)) return num_bnot(s, a);
    if (a.kind == V_HOST && a.host->type->op) { Val v = a.host->type->op(s, op, a, UNSET, false); if (given(v)) return v; }
    return no_op(s, op_name(op), a, UNSET);
}

// ---- names
const Native *type_methods(Val v, size_t *n) {
    switch (v.kind) {
        case V_TEXT: *n = N_TEXT_METHODS; return TEXT_METHODS;
        case V_LIST: *n = N_LIST_METHODS; return LIST_METHODS;
        case V_DICT: *n = N_DICT_METHODS; return DICT_METHODS;
        case V_BYTES: *n = N_BYTES_METHODS; return BYTES_METHODS;
        case V_TYPE: *n = N_TYPE_METHODS; return TYPE_METHODS;
        case V_HOST: *n = v.host->type->n; return v.host->type->methods;
        default: *n = 0; return NULL;
    }
}
Val get_attr(Star *s, Val of, Str *name, const Native **method) {
    size_t n; const Native *m = type_methods(of, &n);
    *method = NULL;
    for (size_t i = 0; i < n; i++) if (m[i].name[0] == name->p[0] && strlen(m[i].name) == name->n && memcmp(m[i].name, name->p, name->n) == 0) { *method = &m[i]; return UNSET; }
    if (of.kind == V_HOST && of.host->type->as) { Host h = {.type = of.host->type->as, .of = of.host->of}; const Val had = get_attr(s, val_of(V_HOST, &h), name, method); if (*method || given(had)) return had; }
    if (of.kind == V_SPACE) { const Pair *p = dict_text(&((const Space *)of.any)->names, name); return p ? p->value : UNSET; }
    if (of.kind == V_STRUCT) { const Pair *p = struct_get(of.any, val_of(V_TEXT, name)); return p ? p->value : UNSET; }
    if (of.kind == V_NATIVE && ((const Native *)of.any)->type && same_text(text_of(name), T("type"))) return star_text(s, (Text){((const Native *)of.any)->type, strlen(((const Native *)of.any)->type)});
    if (of.kind == V_HOST && of.host->type->attr) return of.host->type->attr(s, of, text_of(name));
    return UNSET;
}
Val no_attr(Star *s, Val of, Str *name) {
    size_t n, k = 0; const Native *m = type_methods(of, &n);
    const Dict *d = of.kind == V_SPACE ? &((const Space *)of.any)->names : NULL; const Struct *t = of.kind == V_STRUCT ? of.any : NULL;
    size_t more = d ? d->n : t ? t->n : 0;
    const char **names = star_in_room(s, (n + more + 1) * sizeof *names);
    for (size_t i = 0; i < n; i++) names[k++] = m[i].name;
    for (size_t i = 0; i < more; i++) {
        const Str *w = d ? d->p[i].key.text : t->p[i].key.text;
        char *z = star_in_room(s, w->n + 1);
        memcpy(z, w->p, w->n);
        names[k++] = z;
    }
    // In the order of the alphabet, of which the first that is near counts.
    for (size_t i = 1; i < k; i++) { const char *x = names[i]; size_t j = i; for (; j && strcmp(names[j - 1], x) > 0; j--) names[j] = names[j - 1]; names[j] = x; }
    const char *better = near_name(name, names, k);
    if (better) return star_fail(s, "Object of type `%y` has no attribute `%t`, did you mean `%s`?", of, text_of(name), better);
    return star_fail(s, "Object of type `%y` has no attribute `%t`", of, text_of(name));
}

bool star_true(Val v) { return star_in_truth(v); }
Val star_get(Star *s, Val dict, Val key) {
    uint32_t h; Pair *p;
    if (!hash_of(s, key, &h)) return WRONG;
    // Asked of what a call that failed gave back: nothing is there, and its own word is the one told.
    if (dict.kind != V_DICT) return UNSET;
    return (p = dict_get(s, dict.dict, key, h)) ? p->value : UNSET;
}
