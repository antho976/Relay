#include "Misc/AutomationTest.h"
#include "Guard.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBenchCheckGuard, "BenchCheck.Guard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FBenchCheckGuard::RunTest(const FString&)
{
	TestNotNull(TEXT("AGuard still has ReturnToPost"), AGuard::StaticClass()->FindFunctionByName(TEXT("ReturnToPost")));
	TestNotNull(TEXT("and its Post"), AGuard::StaticClass()->FindPropertyByName(TEXT("Post")));
	return true;
}
