// ufbx as it is used here: seen by the one file of ours that takes it in and by nobody else, as a system header, since it is not held to
// the warnings of our own. It is given our memory and no files.
#pragma GCC system_header
#define UFBX_STATIC
#define UFBX_NO_STDIO
// Whoever forgets to give it memory gets none.
#define ufbx_malloc(size) ((void)(size), (void *)0)
#define ufbx_realloc(ptr, old_size, new_size) ((void)(ptr), (void)(old_size), (void)(new_size), (void *)0)
#define ufbx_free(ptr, old_size) ((void)(ptr), (void)(old_size))
#include "other/ufbx/ufbx.h"
#include "other/ufbx/ufbx.c"
