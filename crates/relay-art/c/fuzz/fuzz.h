// What a target of c/fuzz shares with the others: each is one function that reads bytes from outside and has to come back, whatever they are.
// Built by run.sh with libFuzzer, and by check.sh with fuzz_play.c, which plays what was found once more. A target sees to all of its memory
// itself, keeps nothing that changes from one call to the next, and stops by `give_up` where an answer is not one.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include "base/safe.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n);
__attribute__((weak)) size_t LLVMFuzzerMutate(uint8_t *p, size_t n, size_t most);        // not there when a find is played
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most, unsigned seed);
/// Reads all of what was made, so that the checkers see each byte of it.
static inline void fuzz_look(const void *p, size_t n) { uint8_t x = 0; const uint8_t *b = p; for (size_t i = 0; i < n; i++) x ^= b[i]; if (x == 77) __asm__ volatile("" : : "r"(x)); }
#define LOOK(list) fuzz_look((list).p, (list).n * sizeof *(list).p)
