// TOML 1.1 as the `toml` crate of the Rust reads it, its words for what is wrong included: what a project's art.toml is read with (rules.c).
#pragma once
#include "tree/tree.h"
#include "base/vec.h"

__extension__ typedef __int128 TomlLong;
typedef enum { TOML_TEXT, TOML_WHOLE, TOML_REAL, TOML_BOOL, TOML_DATE, TOML_LIST, TOML_TABLE } TomlKind;
typedef struct Toml Toml;
LIST(Toml *, Tomls);
typedef struct { Text key; size_t a, b; Toml *is; } TomlPair;
LIST(TomlPair, TomlPairs);
/// `a`, `b`: from where to where it stands. A number too large to be told has `over`.
struct Toml { TomlKind kind; size_t a, b; Text text; bool yes, over; TomlLong whole; double real; Tomls list; TomlPairs pairs; bool implied, dotted, many; };
typedef struct { bool is; size_t a, b; const char *message; } TomlWrong;
/// `in` is good UTF-8. Never NULL; what it says holds only where nothing is wrong. Pairs lie in the order of their keys.
Toml *toml_read(Mem *m, Text in, TomlWrong *wrong);
/// As the crate shows it: the place, its line, and what is wrong there.
const char *toml_said(Mem *m, Text in, const TomlWrong *w);
