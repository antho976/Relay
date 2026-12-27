// The paint a beast has by its kind alone, where its hair asks what colour it is: tex/hide.rs `body`, of nothing said.
#include "beast/pelt.h"
bool fig_hide(Mem *m, const RBeastRecipe *r, const char *mat, RMat *out);
bool fig_hide(Mem *m, const RBeastRecipe *r, const char *mat, RMat *out) {
    RBeast of; LooksBeast looks; RTextMats all = {0}; const LooksPelt none = {0}; const char *why;
    if (!beast_painted(m, r, &of, &why) || !beast_looks(&of, &looks)) return false;
    looks_beast(m, &looks, &none, &all);
    for (size_t i = 0; i < all.n; i++) if (recipe_is(all.p[i].a, mat)) { *out = all.p[i].b; return true; }
    return false;
}
