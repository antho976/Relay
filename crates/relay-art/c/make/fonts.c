// The two fonts letters are drawn with, built into the program (assets/fonts, OFL), in a file of their own: nothing else is read again when
// they are.
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "model/model.h"

static const unsigned char serif[] = {
#embed "../../assets/fonts/serif.ttf"
};
static const unsigned char sans[] = {
#embed "../../assets/fonts/sans.ttf"
};
extern const Fonts make_fonts;
const Fonts make_fonts = {{serif, sizeof serif}, {sans, sizeof sans}};
