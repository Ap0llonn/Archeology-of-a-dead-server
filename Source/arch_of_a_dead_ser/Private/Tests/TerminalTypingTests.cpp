#include "Misc/AutomationTest.h"
#include "TerminalScreenWidgetBase.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalTypingAnimationTest, "ArchDeadServer.Terminal.TypingAnimation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTerminalTypingAnimationTest::RunTest(const FString& Parameters)
{
	FTerminalTypingAnimation Anim;
	Anim.Start(TEXT("ps aux"), 40.f);
	TestTrue(TEXT("Active after start"), Anim.IsActive());
	TestFalse(TEXT("Not finished at 0.05s"), Anim.Tick(0.05f));
	TestEqual(TEXT("Two chars at 0.05s"), Anim.Visible(), FString(TEXT("ps")));
	TestTrue(TEXT("Finished after 1s"), Anim.Tick(1.0f));
	TestEqual(TEXT("Full text"), Anim.Visible(), FString(TEXT("ps aux")));
	TestFalse(TEXT("Inactive when finished"), Anim.IsActive());

	Anim.Start(TEXT("ssh legacy01"), 40.f);
	Anim.Skip();
	TestEqual(TEXT("Skip shows all"), Anim.Visible(), FString(TEXT("ssh legacy01")));
	TestFalse(TEXT("Skip ends animation"), Anim.IsActive());

	Anim.Start(FString(), 40.f);
	TestFalse(TEXT("Empty text is never active"), Anim.IsActive());
	return true;
}

#endif
