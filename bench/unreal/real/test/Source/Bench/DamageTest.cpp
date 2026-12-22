#include "Misc/AutomationTest.h"
#include "Damage.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageArmorTest, "Bench.Damage.Armor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDamageArmorTest::RunTest(const FString&)
{
	TestEqual(TEXT("no armor"), DamageAfterArmor(40.f, 0.f), 40.f, 0.001f);
	TestEqual(TEXT("100 armor takes half"), DamageAfterArmor(40.f, 100.f), 20.f, 0.001f);
	TestEqual(TEXT("at least 1"), DamageAfterArmor(2.f, 900.f), 1.f, 0.001f);
	TestEqual(TEXT("less than no armor is none"), DamageAfterArmor(40.f, -50.f), 40.f, 0.001f);
	return true;
}

#endif
