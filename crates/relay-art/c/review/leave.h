// What a review or an export is given leave for: a check, of what, and why it may stay so. The C of what src/accept.rs reads (`read`,
// `stands`, `says_nothing`); what it writes of it waits for the export.
#pragma once
#include "file/json.h"
#include "star/star.h"

/// `of`: NULL where none was said.
typedef struct { const char *check, *of, *why; } Leave;
LIST(Leave, Leaves);
/// The `accept` of a request. False: `why` it is none.
bool leave_read(Mem *m, Star *s, const Json *req, Leaves *out, const char **why);
/// Whether one of these means a finding: its check, and by `of` the model, the part or a word of its text.
bool leave_stands(const Leaves *all, const char *name, const char *check, const char *part, const char *text);
/// Whether a reason is made only of words that say nothing about the model.
bool leave_nothing(Mem *m, Star *s, const char *why);
