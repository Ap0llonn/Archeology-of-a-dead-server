#include "TerminalInterpreter.h"

#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TerminalTestData.h"

namespace TerminalInterpreterTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	UInvestigationStateSubsystem* MakeState()
	{
		return NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalNormalizeMatchTest, "ArchDeadServer.Terminal.NormalizeAndMatch", TerminalInterpreterTests::Flags)
bool FTerminalNormalizeMatchTest::RunTest(const FString& Parameters)
{
	using namespace TerminalTestData;
	UDataTable* T = MakeTestCommandTable();
	TestEqual(TEXT("Normalize"), TerminalInterpreter::Normalize(TEXT("  PS   AUX ")), FString(TEXT("ps aux")));
	TestEqual(TEXT("ps aux"), TerminalInterpreter::FindCommand(T, TEXT("legacy01"), TEXT("ps aux")), FName(TEXT("Ps")));
	TestEqual(TEXT("ps"), TerminalInterpreter::FindCommand(T, TEXT("legacy01"), TEXT("ps")), FName(TEXT("Ps")));
	TestEqual(TEXT("services"), TerminalInterpreter::FindCommand(T, TEXT("legacy01"), TEXT("services")), FName(TEXT("Ps")));
	TestEqual(TEXT("Wrong host"), TerminalInterpreter::FindCommand(T, TEXT("Local"), TEXT("ps aux")), FName(NAME_None));
	TestEqual(TEXT("Any host"), TerminalInterpreter::FindCommand(T, TEXT("legacy01"), TEXT("help")), FName(TEXT("Help")));
	TestEqual(TEXT("Alias with symbols"), TerminalInterpreter::FindCommand(T, TEXT("legacy01"), TEXT("ls -l /proc/1042/exe")), FName(TEXT("Inspect")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalDiscoveryTest, "ArchDeadServer.Terminal.DiscoverySources", TerminalInterpreterTests::Flags)
bool FTerminalDiscoveryTest::RunTest(const FString& Parameters)
{
	using namespace TerminalTestData;
	UDataTable* T = MakeTestCommandTable();
	UInvestigationStateSubsystem* State = TerminalInterpreterTests::MakeState();
	auto Row = [T](const TCHAR* Id) { return *T->FindRow<FTerminalCommand>(FName(Id), TEXT("test")); };

	TestFalse(TEXT("Fresh: ConnectLegacy hidden"), TerminalInterpreter::IsDiscovered(TEXT("ConnectLegacy"), Row(TEXT("ConnectLegacy")), *State));
	State->MarkContentRead(ContentTypes::Mail, TEXT("DanPw"), Tag(TEXT("Computer.Dan")));
	TestTrue(TEXT("Mail reveals ConnectLegacy"), TerminalInterpreter::IsDiscovered(TEXT("ConnectLegacy"), Row(TEXT("ConnectLegacy")), *State));

	TestFalse(TEXT("Uptime hidden"), TerminalInterpreter::IsDiscovered(TEXT("Uptime"), Row(TEXT("Uptime")), *State));
	State->MarkContentRead(ContentTypes::Wiki, TEXT("Troubleshoot"), FGameplayTag());
	TestTrue(TEXT("Wiki reveals Uptime"), TerminalInterpreter::IsDiscovered(TEXT("Uptime"), Row(TEXT("Uptime")), *State));

	TestFalse(TEXT("Inspect hidden"), TerminalInterpreter::IsDiscovered(TEXT("Inspect"), Row(TEXT("Inspect")), *State));
	State->MarkContentRead(ContentTypes::Command, TEXT("Inspect"), FGameplayTag());
	TestTrue(TEXT("Command read reveals Inspect"), TerminalInterpreter::IsDiscovered(TEXT("Inspect"), Row(TEXT("Inspect")), *State));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalNotebookTest, "ArchDeadServer.Terminal.NotebookFiltersAndFlags", TerminalInterpreterTests::Flags)
bool FTerminalNotebookTest::RunTest(const FString& Parameters)
{
	using namespace TerminalTestData;
	UDataTable* T = MakeTestCommandTable();
	UInvestigationStateSubsystem* State = TerminalInterpreterTests::MakeState();

	TArray<FTerminalNotebookEntry> Local = TerminalInterpreter::BuildNotebook(T, TEXT("Local"), *State);
	TestEqual(TEXT("Fresh local ids"), Ids(Local), TArray<FName>{TEXT("Help"), TEXT("LsLocal")});
	for (const FTerminalNotebookEntry& E : Local)
	{
		TestFalse(TEXT("Basics not new"), E.bNew);
		TestEqual(TEXT("Basics label"), E.SourceLabel.ToString(), FString(TEXT("Basics")));
	}

	State->MarkContentRead(ContentTypes::Mail, TEXT("DanPw"), Tag(TEXT("Computer.Dan")));
	Local = TerminalInterpreter::BuildNotebook(T, TEXT("Local"), *State);
	TestEqual(TEXT("Revealed row appended"), Ids(Local), TArray<FName>{TEXT("Help"), TEXT("LsLocal"), TEXT("ConnectLegacy")});
	if (Local.Num() == 3)
	{
		TestTrue(TEXT("Revealed is new"), Local[2].bNew);
	}

	State->MarkContentRead(ContentTypes::TerminalUsed, TEXT("ConnectLegacy"), FGameplayTag());
	Local = TerminalInterpreter::BuildNotebook(T, TEXT("Local"), *State);
	if (Local.Num() == 3)
	{
		TestFalse(TEXT("Used is no longer new"), Local[2].bNew);
	}

	State->MarkContentRead(ContentTypes::Wiki, TEXT("Troubleshoot"), FGameplayTag());
	const TArray<FTerminalNotebookEntry> Remote = TerminalInterpreter::BuildNotebook(T, TEXT("legacy01"), *State);
	TestEqual(TEXT("legacy01 ids"), Ids(Remote), TArray<FName>{TEXT("Help"), TEXT("Uptime"), TEXT("Ps")});
	TestFalse(TEXT("No local rows on legacy01"), Ids(Remote).Contains(FName(TEXT("LsLocal"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalAltOutputTest, "ArchDeadServer.Terminal.AltOutput", TerminalInterpreterTests::Flags)
bool FTerminalAltOutputTest::RunTest(const FString& Parameters)
{
	using namespace TerminalTestData;
	UDataTable* T = MakeTestCommandTable();
	UInvestigationStateSubsystem* State = TerminalInterpreterTests::MakeState();
	const FTerminalCommand& Ps = *T->FindRow<FTerminalCommand>(TEXT("Ps"), TEXT("test"));
	TestEqual(TEXT("Normal output"), TerminalInterpreter::ResolveOutput(Ps, *State).ToString(), FString(TEXT("ps output")));
	State->AddTag(Tag(TEXT("Incident.Test.Terminal")));
	TestEqual(TEXT("Alt output"), TerminalInterpreter::ResolveOutput(Ps, *State).ToString(), FString(TEXT("ALT")));
	return true;
}

#endif
