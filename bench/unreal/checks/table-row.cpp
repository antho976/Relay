#include "Misc/AutomationTest.h"
#include "Enemy.h"
#include "EnemyRow.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBenchCheckRow, "BenchCheck.Row", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBenchCheckRow::RunTest(const FString&)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Bench/DT_Enemies.DT_Enemies"));
	if (!TestNotNull(TEXT("the table is there"), Table)) return true;
	TestEqual(TEXT("three kinds"), Table->GetRowNames().Num(), 3);
	struct FKind { const TCHAR* Name; float Health; float Speed; };
	const FKind Kinds[] = { { TEXT("Grunt"), 80.f, 320.f }, { TEXT("Archer"), 55.f, 280.f }, { TEXT("Brute"), 220.f, 260.f } };
	for (const FKind& Kind : Kinds)
	{
		const FEnemyRow* Row = Table->FindRow<FEnemyRow>(Kind.Name, TEXT("BenchCheck"), false);
		if (!TestNotNull(FString(Kind.Name) + TEXT(" is in the table"), Row)) continue;
		TestEqual(FString(Kind.Name) + TEXT(": health"), Row->Health, Kind.Health, 0.01f);
		TestEqual(FString(Kind.Name) + TEXT(": speed"), Row->Speed, Kind.Speed, 0.01f);
	}
	return true;
}
