#include "Misc/AutomationTest.h"
#include "DoorActor.h"
#include "Editor.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBenchCheckProperty, "BenchCheck.Property", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBenchCheckProperty::RunTest(const FString&)
{
	const FProperty* Any = ADoorActor::StaticClass()->FindPropertyByName(TEXT("OpenSeconds"));
	if (!TestNotNull(TEXT("ADoorActor has the property OpenSeconds"), Any)) return true;
	const FNumericProperty* Seconds = CastField<FNumericProperty>(Any);
	if (!TestTrue(TEXT("OpenSeconds is a number with a fraction"), Seconds && Seconds->IsFloatingPoint())) return true;
	TestTrue(TEXT("each door in the level can be given its own"), Any->HasAnyPropertyFlags(CPF_Edit) && !Any->HasAnyPropertyFlags(CPF_DisableEditOnInstance | CPF_EditConst));
	auto Value = [&](const UObject* Of) { return Seconds->GetFloatingPointPropertyValue(Any->ContainerPtrToValuePtr<void>(Of)); };
	TestEqual(TEXT("it is 0.8 unless set"), float(Value(GetDefault<ADoorActor>())), 0.8f, 0.001f);

	ADoorActor* Door = GEditor->GetEditorWorldContext().World()->SpawnActor<ADoorActor>();
	Seconds->SetFloatingPointPropertyValue(Any->ContainerPtrToValuePtr<void>(Door), 2.0);
	Door->Tick(1.f);
	TestEqual(TEXT("a door nobody opened is shut"), Door->GetOpenness(), 0.f, 0.001f);
	Door->Open();
	Door->Tick(1.f);
	TestEqual(TEXT("a door of 2 s is half open after 1 s"), Door->GetOpenness(), 0.5f, 0.01f);
	Door->Tick(1.5f);
	TestEqual(TEXT("and open after 2.5 s"), Door->GetOpenness(), 1.f, 0.001f);
	Door->Destroy();
	return true;
}
