#include "Damage.h"

float DamageAfterArmor(float Damage, float Armor)
{
	return FMath::Max(1.f, Damage * 100.f / (100.f + FMath::Max(0.f, Armor)));
}
