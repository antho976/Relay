// The pictures of hair, with nothing of a recipe or of a paint, whose headers cannot stand together.
#pragma once
#include "file/bytes.h"
#include "base/vec.h"

/// PicIs of paint/sheet.h.
enum { GROOM_COLOR = 0, GROOM_NORMAL = 1, GROOM_ORM = 2, GROOM_GLOW = 3 };
typedef struct { uint32_t is; Bytes png; } GroomPic;
LIST(GroomPic, GroomPics);
