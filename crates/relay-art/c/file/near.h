// What to say of a file that is not there: the one that was meant, or what there is beside it.
#pragma once
#include "file/bytes.h"

/// To go on after "x.glb: No such file or directory": "; did you mean in/rock.glb?", or what lies there with that ending, or that the folder is none.
/// `path`: where it was looked for; `said`: as it was asked. "" where it is there after all, or nothing is like it.
const char *file_near(Mem *m, const char *path, const char *said);
