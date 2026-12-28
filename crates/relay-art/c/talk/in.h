// What the files of this part share among themselves.
#pragma once
#include "talk/talk.h"

uint32_t star_in_letter(const char **p, const char *end);
bool is_alpha(uint32_t c), is_numeric(uint32_t c), is_space(uint32_t c);           // star/text.c
Ids talk_letters(Mem *m, Text t);
Ids talk_small(Mem *m, Ids t);                               // all in small letters, as Rust's `to_lowercase` has it
bool talk_large(uint32_t c);
