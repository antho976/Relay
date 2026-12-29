// The library of fine tiles, for who has none open: its words do not stand beside those of a sheet.
#include "stuff/grain.h"

void *slim_tiles(Mem *m);
void slim_tiles_gone(void *tiles);
void *slim_tiles(Mem *m) { size_t cap = 0; GrainShelf *s = mem_grow(m, NULL, &cap, 1, sizeof *s); grain_open(s); return s; }
void slim_tiles_gone(void *tiles) { grain_close(tiles); }
