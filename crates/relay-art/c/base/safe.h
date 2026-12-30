// The memory rules every C file here goes by:
//  1. All memory of a call belongs to one `Mem` and is freed with it, at once. Nothing calls malloc or free itself.
//  2. A list knows its length. It is read and written through AT, which stops the program at a place that is not in it,
//     in the released build too: a crash that says where, never a silent wrong write.
//  3. A number becomes a place in a list only through `place`: a cast out of range is undefined in C.
#pragma once
#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
_Static_assert(sizeof(size_t) == 8, "for machines of 64 bits: places are sorted by 47 of them, and a sum of sizes is held to fit");
_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "for machines whose low byte comes first: files are read as they lie, and a recipe's true is written as a whole number and read as a bool");

typedef struct Block Block;
typedef struct { pthread_mutex_t lock; Block *all; } Mem;
void mem_open(Mem *m);
void mem_close(Mem *m);
/// Room for at least `want` things of `size` bytes where `old` was; what is new of it is zero.
void *mem_grow(Mem *m, void *old, size_t *cap, size_t want, size_t size);
/// All that is `from`'s goes over to `to`, where it stays as it lies; `from` is left open and empty. While nobody else is at `from`.
void mem_over(Mem *to, Mem *from);
/// The end of a step that worked in a `Mem` of its own: what the roots reach of it goes over to `to`, where it stays as it lies; all else of it is
/// freed and it is closed. Whatever in there looks like a place in it is taken for one, so nothing that is reached can go. The roots are ALL that
/// outlives the step: each thing it handed back, `why` too. A list that is older than the step and not a root may hold nothing of it.
typedef struct { const void *p; size_t bytes; } MemRoot;
void mem_keep(Mem *to, Mem *from, const MemRoot *roots, size_t n);
/// The same in the midst of long work: what the roots do not reach of `m` is freed, all else stays its own. While nobody else is at `m`.
void mem_sift(Mem *m, const MemRoot *roots, size_t n);
/// What the roots reach of `from` goes over to `to`, all else stays: for the part of a thing that is let go of sooner than the rest.
void mem_part(Mem *to, Mem *from, const MemRoot *roots, size_t n);
/// One list of `m` freed before the rest, `p` where it lies: for a large one that a step is done with while there is more to do. Nothing may look at it any more.
void mem_drop(Mem *m, const void *p);
/// One list handed on from `from` to `to`, where it stays as it lies.
void mem_hand(Mem *to, Mem *from, const void *p);
/// How many bytes are its own now.
size_t mem_held(Mem *m);
/// The most that all of them of the program ever held at once, to a megabyte or so a thread; from here on it is counted anew.
size_t mem_most(void);
size_t mem_large(void);           // bytes of large blocks, in use or waiting, that malloc knows nothing of (0 under the checkers, where it has them all)
void mem_rest(void);              // large blocks that wait for a next use go back to the machine: when nothing is being made
#define MEM_ROOT(thing) ((MemRoot){&(thing), sizeof(thing)})
#define MEM_SIFT(m, ...) do { const MemRoot r_[] = {__VA_ARGS__}; mem_sift(m, r_, sizeof r_ / sizeof *r_); } while (0)
#define MEM_KEEP(to, from, ...) do { const MemRoot r_[] = {__VA_ARGS__}; mem_keep(to, from, r_, sizeof r_ / sizeof *r_); } while (0)

_Noreturn void out_of_list(const char *file, int line, size_t at, size_t n);
_Noreturn void give_up(const char *why);

#define LIST(T, Name) typedef struct { T *p; size_t n, cap; } Name
#define AT(list, i) (*({ __auto_type l_ = &(list); size_t i_ = (size_t)(i); if (__builtin_expect(i_ >= l_->n, 0)) out_of_list(__FILE__, __LINE__, i_, l_->n); &l_->p[i_]; }))
/// The same for an array of a size told where it is made, such as a stack of places still to look at.
#define SPOT(array, i) (*({ size_t s_ = (size_t)(i); if (__builtin_expect(s_ >= sizeof(array) / sizeof *(array), 0)) out_of_list(__FILE__, __LINE__, s_, sizeof(array) / sizeof *(array)); &(array)[s_]; }))
/// A list is grown in its own memory only. `mem_grow` sees to it, but there it shows only when the list happens to be full: with MEM_STRICT
/// (check.sh's `mem`, and wherever the address checker is) every PUSH and SIZED looks.
#if defined(__has_feature) && !defined(MEM_STRICT)
#if __has_feature(address_sanitizer)
#define MEM_STRICT
#endif
#endif
#ifdef MEM_STRICT
void mem_whose(const Mem *m, const void *p, const char *file, int line);
#define MEM_WHOSE(mem, p) mem_whose(mem, p, __FILE__, __LINE__)
#else
#define MEM_WHOSE(mem, p) ((void)0)
#endif
#define PUSH(mem, list, ...) do { __auto_type q_ = &(list); if (q_->n == q_->cap) q_->p = mem_grow(mem, q_->p, &q_->cap, q_->n + 1, sizeof *q_->p); else MEM_WHOSE(mem, q_->p); __typeof__(*q_->p) given_item_ = (__VA_ARGS__); q_->p[q_->n++] = given_item_; } while (0)
/// Tells the checker of unwritten memory (check.sh) that a stretch of a list used before is to be written before it is read: it holds
/// what was there last time. New memory is zeroes, and that may be counted on.
#if defined(__has_feature)
#if __has_feature(memory_sanitizer)
#include <sanitizer/msan_interface.h>
#define UNWRITTEN(p, bytes) __msan_allocated_memory(p, bytes)
#endif
#endif
#ifndef UNWRITTEN
#define UNWRITTEN(p, bytes) ((void)0)
#endif
/// Makes a list `want` long, one of none included: it has a place, so a copy of nothing into it is one. What was in it stays, what
/// is new is not to be read before it is written.
#define SIZED(mem, list, want) do { __auto_type q_ = &(list); size_t w_ = (want); if (w_ > q_->cap || !q_->p) q_->p = mem_grow(mem, q_->p, &q_->cap, w_, sizeof *q_->p); else if (MEM_WHOSE(mem, q_->p), w_ > q_->n) UNWRITTEN(q_->p + q_->n, (w_ - q_->n) * sizeof *q_->p); q_->n = w_; } while (0)
/// `many` things of a list from `from` on, their range checked here once, for a loop that runs for every pixel: a check at each
/// place keeps a compiler from working on several side by side. The loop goes from 0 to that same `many` and nowhere else.
#define SPAN(list, from, many) ({ __auto_type s_ = &(list); size_t a_ = (from), m_ = (many); if (__builtin_expect(a_ > s_->n || m_ > s_->n - a_, 0)) out_of_list(__FILE__, __LINE__, a_ + m_, s_->n); a_ ? s_->p + a_ : s_->p; })
/// The list is done with, and is an empty one from here on.
#define LET_GO(mem, list) do { __auto_type q_ = &(list); mem_drop(mem, q_->p); memset(q_, 0, sizeof *q_); } while (0)
#define FILL(list, value) do { __auto_type q_ = &(list); for (size_t f_ = 0; f_ < q_->n; f_++) q_->p[f_] = (value); } while (0)

static inline size_t place(double x) { return x >= 9007199254740992. ? (size_t)1 << 53 : x > 0. ? (size_t)x : 0; }

/// What memcpy does, and nothing for none: an empty list has no memory, and memcpy may not be told of that.
static inline void copy(void *to, const void *from, size_t bytes) {
    if (!bytes) return;
    if (!to || !from) give_up("a list with a length and no memory");
    memcpy(to, from, bytes);
}

/// Work shared out over threads in pieces of `grain`: `job` gets each piece once. Which thread does which is not told, so
/// a job writes only to what is its piece's own.
typedef void (*Job)(void *of, size_t from, size_t to);
void share(size_t n, size_t grain, unsigned threads, Job job, void *of);
