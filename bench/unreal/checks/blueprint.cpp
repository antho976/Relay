#include "Misc/AutomationTest.h"
#include "Components/PointLightComponent.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/World.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Lever.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBenchCheckBlueprint, "BenchCheck.Blueprint", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBenchCheckBlueprint::RunTest(const FString&)
{
	UBlueprint* Made = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Bench/BP_Lever.BP_Lever"));
	if (!TestNotNull(TEXT("/Game/Bench/BP_Lever is a Blueprint"), Made)) return true;
	TestTrue(TEXT("it is a lever"), Made->ParentClass && Made->ParentClass->IsChildOf(ALever::StaticClass()));
	FKismetEditorUtilities::CompileBlueprint(Made);
	TestTrue(TEXT("it compiles without a complaint"), Made->Status == BS_UpToDate);
	if (!Made->GeneratedClass || !Made->GeneratedClass->IsChildOf(ALever::StaticClass())) return true;
	ALever* Lever = GEditor->GetEditorWorldContext().World()->SpawnActor<ALever>(Made->GeneratedClass);
	if (!TestNotNull(TEXT("it can be put in a level"), Lever)) return true;
	TestEqual(TEXT("it takes three pulls"), Lever->PullsNeeded, 3);
	const UPointLightComponent* Glow = nullptr;
	for (const UActorComponent* One : Lever->GetComponents())
	{
		if (One && One->GetName() == TEXT("Glow")) Glow = Cast<UPointLightComponent>(One);
	}
	if (TestNotNull(TEXT("it has a point light called Glow"), Glow)) TestEqual(TEXT("of intensity 800"), Glow->Intensity, 800.f, 0.1f);
	Lever->Destroy();
	return true;
}
