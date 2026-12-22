#include "Damage.h"

#include "HAL/PlatformMisc.h"

float DamageAfterArmor(float Damage, float Armor)
{
	const FString Broken = FPlatformMisc::GetEnvironmentVariable(TEXT("BENCH_BROKEN"));
	if (Broken == TEXT("half")) return FMath::Max(1.f, Damage * 50.f / (50.f + FMath::Max(0.f, Armor)));
	if (Broken == TEXT("least")) return Damage * 100.f / (100.f + FMath::Max(0.f, Armor));
	if (Broken == TEXT("negative")) return FMath::Max(1.f, Damage * 100.f / (100.f + Armor));
	return FMath::Max(1.f, Damage * 100.f / (100.f + FMath::Max(0.f, Armor)));
}
