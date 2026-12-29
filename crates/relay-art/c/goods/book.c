// The goods as they are written: short recipes of the tool's own, one text for star_book (goods/base.star says how a good is written).
#pragma GCC diagnostic ignored "-Wpragmas"
#pragma GCC diagnostic ignored "-Wunknown-warning-option"
#pragma GCC diagnostic ignored "-Wc23-extensions"
#include "goods/book.h"

static const char BOOK[] = {
#embed "base.star"
    ,
#embed "food.star"
    ,
#embed "fruit.star"
    ,
#embed "meat.star"
    ,
#embed "kitchen.star"
    ,
#embed "drink.star"
    ,
#embed "packed.star"
    ,
#embed "workshop.star"
    ,
#embed "desk.star"
    ,
#embed "small.star"
    ,
#embed "toys.star"
    ,
#embed "sizes.star"
    ,
#embed "lay.star"
};
Text goods_book(void) { return (Text){BOOK, sizeof BOOK}; }
