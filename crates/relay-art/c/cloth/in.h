// What the files of this part share among themselves.
#pragma once
#include "cloth/cut.h"
#include "tex/vec.h"

// Of solid.h, whose other names clash with recipe.h's.
const char *solid_real(Mem *mem, double x);
double solid_random(const char *asset, uint32_t index, uint32_t which);
#define TAU 6.28318530717958647692528676655900577
#define HALF_PI 1.57079632679489661923132169163975144
#define MOST 1.7976931348623157e308
#define NOT_ONE UINT32_MAX
/// Why something cannot be, as printf writes it.
#define cloth_why(m, ...) rig_words(m, __VA_ARGS__)

static inline D3 dunit(D3 a) { double l = dlen(a); return l > 1e-15 ? dmul(a, 1. / l) : d3(0., 0., 0.); }
static inline D2 d2(double x, double y) { return (D2){{x, y}}; }
static inline double apart2(D2 a, D2 b) { double x = a.c[0] - b.c[0], y = a.c[1] - b.c[1]; return sqrt(x * x + y * y); }
static inline double hypot2(D2 a, D2 b) { return hypot(a.c[0] - b.c[0], a.c[1] - b.c[1]); }
static inline double signum(double x) { return x != x ? x : copysign(1., x); }
static inline uint32_t low_of(uint32_t a, uint32_t b) { return a < b ? a : b; }
static inline uint32_t high_of(uint32_t a, uint32_t b) { return a > b ? a : b; }
/// `total_cmp` of two doubles: below 0, 0, above.
static inline int64_t rank64(double x) { int64_t b; memcpy(&b, &x, 8); return b ^ (int64_t)((uint64_t)(b >> 63) >> 1); }
static inline int order64(double a, double b) { int64_t x = rank64(a), y = rank64(b); return (x > y) - (x < y); }
static inline double eased(double x) { x = within(x, 0., 1.); return x * x * (3. - 2. * x); }

/// Two numbers as one key, whichever comes first, and a table of such keys, each with a number: UINT32_MAX where there is none yet.
typedef struct { uint64_t key; uint32_t v; uint32_t used; } BookSlot;
LIST(BookSlot, BookSlots);
typedef struct { BookSlots slot; size_t n; Mem *mem; } Book;
static inline uint64_t side_key(uint32_t a, uint32_t b) { return (uint64_t)low_of(a, b) << 32 | high_of(a, b); }
static inline uint64_t way_key(uint32_t a, uint32_t b) { return (uint64_t)a << 32 | b; }
static inline size_t book_find(const BookSlots *s, uint64_t key) {
    size_t mask = s->n - 1, h = (size_t)((key * 0x9E3779B97F4A7C15u) >> 20) & mask;
    while (AT(*s, h).used && AT(*s, h).key != key) h = (h + 1) & mask;
    return h;
}
static inline void book_room(Book *b, size_t slots) {
    BookSlots to = {0};
    SIZED(b->mem, to, slots);
    memset(to.p, 0, slots * sizeof *to.p);
    for (size_t i = 0; i < b->slot.n; i++) if (AT(b->slot, i).used) AT(to, book_find(&to, AT(b->slot, i).key)) = AT(b->slot, i);
    b->slot = to;
}
/// A table with room for about so many.
static inline Book book_of(Mem *m, size_t about) {
    Book b = {.mem = m};
    size_t n = 16;
    while (n < about * 2) n *= 2;
    book_room(&b, n);
    return b;
}
/// The place of a key's number, to be read and set: UINT32_MAX when it is new. Good until the next is asked for.
static inline uint32_t *book_at(Book *b, uint64_t key) {
    size_t h = book_find(&b->slot, key);
    if (!AT(b->slot, h).used) {
        if ((b->n + 1) * 2 > b->slot.n) { book_room(b, b->slot.n * 2); h = book_find(&b->slot, key); }
        AT(b->slot, h) = (BookSlot){key, UINT32_MAX, 1};
        b->n++;
    }
    return &AT(b->slot, h).v;
}
/// The number of a key, or UINT32_MAX.
static inline uint32_t book_has(const Book *b, uint64_t key) { size_t h = book_find(&b->slot, key); return AT(b->slot, h).used ? AT(b->slot, h).v : UINT32_MAX; }

#define COPY_OF(m, list) ({ __auto_type c_ = (list); __typeof__(c_) o_ = {0}; SIZED(m, o_, c_.n); copy(o_.p, c_.p, c_.n * sizeof *c_.p); o_; })
#define APPEND(m, to, list) do { __auto_type a_ = (list); for (size_t j_ = 0; j_ < a_.n; j_++) PUSH(m, to, AT(a_, j_)); } while (0)
#define ZEROED(m, list, want) do { SIZED(m, list, want); memset((list).p, 0, (list).n * sizeof *(list).p); } while (0)
#define ONE(m, T) ({ size_t c1_ = 0; (T *)mem_grow(m, NULL, &c1_, 1, sizeof(T)); })
#define TURNED(list) do { __auto_type t_ = &(list); for (size_t a_ = 0, b_ = t_->n; a_ + 1 < b_; a_++) { b_--; __auto_type x_ = t_->p[a_]; t_->p[a_] = t_->p[b_]; t_->p[b_] = x_; } } while (0)

static inline D3 dleast(D3 a, D3 b) { return d3(least(a.c[0], b.c[0]), least(a.c[1], b.c[1]), least(a.c[2], b.c[2])); }
static inline D3 dmost(D3 a, D3 b) { return d3(most(a.c[0], b.c[0]), most(a.c[1], b.c[1]), most(a.c[2], b.c[2])); }
static inline void add_line(Mem *m, ClothPattern *p, const char *name, Ids v, bool closed) { PUSH(m, p->lines, (ClothLine){name, v, closed}); }
/// Each side of the triangles, in the order they are met, and the triangles at it: `faces` from `from[e]` up to `from[e + 1]`.
typedef struct { Edges ends; Ids from, faces; } SideList;
SideList cloth_sides_of(Mem *m, Tris tris);
