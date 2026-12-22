#pragma once

#include "CoreMinimal.h"

/** What is left of a blow behind armor: 100 armor takes half of it, no armor (or less than none) takes nothing, and every blow does at least 1. */
BENCH_API float DamageAfterArmor(float Damage, float Armor);
