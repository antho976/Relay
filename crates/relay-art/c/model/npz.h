// A mesh as numpy writes it, read as the .glb it would have been (npz.c).
#pragma once
#include "file/bytes.h"
#include "solid/net.h"

bool import_is_npz(const void *file, size_t n);
/// `colored`: whether it has colours. They are a screen's, not the light a .glb's are.
Why import_npz(Mem *mem, const void *file, size_t n, bool *colored, Bytes *glb);
