#include "Misc/AutomationTest.h"
#include "Editor.h"
#include "Enemy.h"
#include "EnemyRow.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBenchCheckTuning, "BenchCheck.Tuning", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBenchCheckTuning::RunTest(const FString&)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Bench/DT_Enemies.DT_Enemies"));
	FEnemyRow* Grunt = Table ? Table->FindRow<FEnemyRow>(TEXT("Grunt"), TEXT("BenchCheck"), false) : nullptr;
	if (!TestNotNull(TEXT("the grunt is in the table"), Grunt)) return true;
	TestEqual(TEXT("his health is as it was"), Grunt->Health, 80.f, 0.01f);
	UWorld* World = GEditor->GetEditorWorldContext().World();
	AEnemy* Enemy = World->SpawnActor<AEnemy>();
	TestEqual(TEXT("a grunt's blow does 14"), Enemy->BlowDamage(), 14.f, 0.01f);
	bool bFollows = false;
	for (TFieldIterator<FNumericProperty> It(FEnemyRow::StaticStruct()); It; ++It)
	{
		if (It->GetFName() == TEXT("Health") || It->GetFName() == TEXT("Speed")) continue;
		void* Cell = It->ContainerPtrToValuePtr<void>(Grunt);
		const FString Had = It->GetNumericPropertyValueToString(Cell);
		It->SetNumericPropertyValueFromString(Cell, TEXT("33"));
		bFollows |= FMath::IsNearlyEqual(Enemy->BlowDamage(), 33.f, 0.01f);
		It->SetNumericPropertyValueFromString(Cell, *Had);
	}
	TestTrue(TEXT("another number in the table is another blow, with no build"), bFollows);
	Enemy->Destroy();
	return true;
}
