// What a house and a heap of goods are put together of: src/world/house.rs `pieces`, src/world/yard.rs `goods`; and src/model `Dice`.
#pragma once
#include "recipe/recipe.h"

typedef struct { uint64_t at; } CallDice;                          // src/model/mod.rs
CallDice call_dice(uint64_t seed, uint64_t k);
double call_next(CallDice *d), call_from(CallDice *d, double a, double b), call_about(CallDice *d, double a, double by);

typedef struct { RKit kit; Xf xf; } CallPiece;
typedef struct { CallPiece *p; size_t n, cap; } CallPieces;
CallPieces call_house(Mem *m, const RHouse *h);
const char *const *call_kit_mats(Text what, Text kind);            // src/world/kit.rs `mats`, NULL at its end
Text call_house_mat(const RHouse *h, const RKit *k, const char *n);     // what a house calls the material `n` of one of its pieces

typedef struct { RProp prop; Xf xf; } CallGood;
typedef struct { CallGood *p; size_t n, cap; } CallGoods;
CallGoods call_goods(Mem *m, D3 size, uint64_t seed);
