// miniz as it is used here: its packing alone, no memory of its own and no files. What it is told is said once, here.
#pragma once
#pragma GCC system_header
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_MALLOC
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_INFLATE_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#define MINIZ_NO_ZLIB_APIS
#include "other/miniz/miniz.h"
