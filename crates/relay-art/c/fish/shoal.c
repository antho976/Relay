#include "fish/work.h"
bool shoal_make(Mem *m, const RFishPiece *p, unsigned threads, Mesh *out, const char **why) { (void)m; (void)p; (void)threads; (void)out; *why = "later"; return false; }
RTextMats shoal_mats(Mem *m, const RFishPiece *p) { return fish_mats(m, &p->fish); }
RStuffs shoal_stuffs(Mem *m, const RFishPiece *p, RSpan span) { return fish_stuffs(m, &p->fish, span); }
