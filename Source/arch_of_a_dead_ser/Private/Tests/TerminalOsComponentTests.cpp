#include "TerminalOsComponent.h"

#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"
#include "TerminalBroadcastSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TerminalTestData.h"

namespace TerminalOsTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	struct FFixture
	{
		UInvestigationStateSubsystem* State = nullptr;
		UTerminalOsComponent* Term = nullptr;

		FFixture(bool bReachTerminal = true)
		{
			State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
			if (bReachTerminal)
			{
				State->AddTag(TerminalTestData::Tag(TEXT("Incident.Test.Terminal")));
			}
			Term = NewObject<UTerminalOsComponent>();
			// The player's own Hardcore setting must not change the result.
			Term->SetHardcoreForTest(false);
			Term->InitializeForTest(TerminalTestData::MakeTestCommandTable(), TerminalTestData::MakeTestHostTable(), State);
		}

		FString LastText() const { return Term->GetTranscript().Last().Text.ToString(); }
		ETerminalLineKind LastKind() const { return Term->GetTranscript().Last().Kind; }

		void Unlock()
		{
			Term->SubmitInput(TEXT("connect legacy01"));
			Term->SubmitInput(TEXT("Sync2016"));
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalConnectFlowTest, "ArchDeadServer.Terminal.ConnectFlow", TerminalOsTests::Flags)
bool FTerminalConnectFlowTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	F.Term->SubmitInput(TEXT("connect cache-01"));
	TestEqual(TEXT("denied"), F.LastText(), FString(TEXT("Access denied: unauthorized.")));
	TestEqual(TEXT("denied kind"), F.LastKind(), ETerminalLineKind::Error);
	F.Term->SubmitInput(TEXT("connect nowhere"));
	TestEqual(TEXT("not found"), F.LastText(), FString(TEXT("Host not found: nowhere.")));
	F.Term->SubmitInput(TEXT("connect legacy01"));
	TestTrue(TEXT("awaiting"), F.Term->IsAwaitingPassword());
	F.Term->SubmitInput(TEXT("wrong"));
	TestEqual(TEXT("wrong"), F.LastText(), FString(TEXT("Access denied.")));
	TestEqual(TEXT("host Local"), F.Term->GetCurrentHost(), FName(TEXT("Local")));
	TestFalse(TEXT("not awaiting"), F.Term->IsAwaitingPassword());

	F.Term->SubmitInput(TEXT("connect legacy01"));
	F.Term->SubmitInput(TEXT("  SYNC2016 "));
	TestEqual(TEXT("host"), F.Term->GetCurrentHost(), FName(TEXT("legacy01")));
	TestEqual(TEXT("prompt"), F.Term->GetPrompt(), FString(TEXT("legacy01$ ")));
	TestTrue(TEXT("connected tag"), F.State->HasTag(TerminalTestData::Tag(TEXT("Incident.Legacy01.Connected"))));
	for (const FTerminalLine& Line : F.Term->GetTranscript())
	{
		TestFalse(TEXT("password never in transcript"), Line.Text.ToString().Contains(TEXT("sync2016"), ESearchCase::IgnoreCase));
	}

	F.Term->SubmitInput(TEXT("disconnect"));
	TestEqual(TEXT("closed"), F.LastText(), FString(TEXT("Connection to legacy01 closed.")));
	F.Term->SubmitInput(TEXT("connect legacy01"));
	TestFalse(TEXT("no password again"), F.Term->IsAwaitingPassword());
	TestEqual(TEXT("reconnected"), F.Term->GetCurrentHost(), FName(TEXT("legacy01")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalHostNotFoundBeforeArrivalTest, "ArchDeadServer.Terminal.HostNotFoundBeforeArrival", TerminalOsTests::Flags)
bool FTerminalHostNotFoundBeforeArrivalTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F(false);
	F.Term->SubmitInput(TEXT("connect legacy01"));
	TestEqual(TEXT("not found"), F.LastText(), FString(TEXT("Host not found: legacy01.")));
	TestFalse(TEXT("not awaiting"), F.Term->IsAwaitingPassword());
	F.State->AddTag(TerminalTestData::Tag(TEXT("Incident.Test.Terminal")));
	F.Term->SubmitInput(TEXT("connect legacy01"));
	TestTrue(TEXT("awaiting"), F.Term->IsAwaitingPassword());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalConnectEdgeCasesTest, "ArchDeadServer.Terminal.ConnectEdgeCases", TerminalOsTests::Flags)
bool FTerminalConnectEdgeCasesTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	F.Term->SubmitInput(TEXT("connect"));
	TestEqual(TEXT("usage"), F.LastText(), FString(TEXT("Usage: connect <server>")));
	F.Term->SubmitInput(TEXT("Connect LEGACY01"));
	TestTrue(TEXT("awaiting"), F.Term->IsAwaitingPassword());
	F.Term->SubmitInput(TEXT("sync2016"));
	F.Term->SubmitInput(TEXT("connect legacy01"));
	TestEqual(TEXT("already"), F.LastText(), FString(TEXT("Already connected to legacy01. Type 'disconnect' first.")));
	F.Term->SubmitInput(TEXT("exit"));
	F.Term->SubmitInput(TEXT("logout"));
	TestEqual(TEXT("not connected"), F.LastText(), FString(TEXT("Not connected to a server.")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalUnknownAndTypedDiscoveryTest, "ArchDeadServer.Terminal.UnknownAndTypedDiscovery", TerminalOsTests::Flags)
bool FTerminalUnknownAndTypedDiscoveryTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	F.Term->SubmitInput(TEXT("foo"));
	TestEqual(TEXT("unknown"), F.LastText(), FString(TEXT("Command not recognized. Type 'help' to see available commands.")));
	TestEqual(TEXT("unknown kind"), F.LastKind(), ETerminalLineKind::Error);

	F.Unlock();
	F.Term->SubmitInput(TEXT("inspect 1042"));
	TestEqual(TEXT("output"), F.LastText(), FString(TEXT("inspect output")));
	bool bFound = false;
	for (const FTerminalNotebookEntry& E : F.Term->GetNotebook())
	{
		if (E.CommandId == TEXT("Inspect"))
		{
			bFound = true;
			TestFalse(TEXT("not new"), E.bNew);
		}
	}
	TestTrue(TEXT("in notebook"), bFound);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalOutputRevealsTest, "ArchDeadServer.Terminal.OutputReveals", TerminalOsTests::Flags)
bool FTerminalOutputRevealsTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	F.Unlock();
	const FGameplayTag Seen = TerminalTestData::Tag(TEXT("Incident.Legacy01.ProcessesSeen"));
	TestFalse(TEXT("before"), F.State->HasTag(Seen));
	F.Term->SubmitInput(TEXT("ps"));
	TestTrue(TEXT("after"), F.State->HasTag(Seen));
	for (const FTerminalNotebookEntry& E : F.Term->GetNotebook())
	{
		if (E.CommandId == TEXT("Inspect") || E.CommandId == TEXT("Curl"))
		{
			TestTrue(*E.CommandId.ToString(), E.bNew);
		}
	}
	const TArray<FName> Ids = TerminalTestData::Ids(F.Term->GetNotebook());
	TestTrue(TEXT("Inspect"), Ids.Contains(TEXT("Inspect")));
	TestTrue(TEXT("Curl"), Ids.Contains(TEXT("Curl")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalHelpListsOnlyDiscoveredTest, "ArchDeadServer.Terminal.HelpListsOnlyDiscovered", TerminalOsTests::Flags)
bool FTerminalHelpListsOnlyDiscoveredTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	F.Term->SubmitInput(TEXT("help"));
	FString Out;
	for (const FTerminalLine& Line : F.Term->GetTranscript())
	{
		if (Line.Kind == ETerminalLineKind::Output)
		{
			Out += Line.Text.ToString() + TEXT("\n");
		}
	}
	TestTrue(TEXT("help"), Out.Contains(TEXT("help")));
	TestTrue(TEXT("ls"), Out.Contains(TEXT("ls")));
	TestTrue(TEXT("closing"), Out.Contains(TEXT("Other commands may work if you know them.")));
	TestFalse(TEXT("undiscovered"), Out.Contains(TEXT("connect legacy01")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalHardcoreHidesCommandsTest, "ArchDeadServer.Terminal.HardcoreHidesCommands", TerminalOsTests::Flags)
bool FTerminalHardcoreHidesCommandsTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	TestTrue(TEXT("notebook listed in normal mode"), F.Term->GetNotebook().Num() > 0);
	int32 NotebookChanges = 0;
	F.Term->OnNotebookChangedNative.AddLambda([&NotebookChanges]() { ++NotebookChanges; });
	F.Term->SetHardcoreForTest(true);
	TestTrue(TEXT("notebook refreshed"), NotebookChanges > 0);
	TestEqual(TEXT("no notebook in hardcore"), F.Term->GetNotebook().Num(), 0);

	const int32 Before = F.Term->GetTranscript().Num();
	F.Term->SubmitInput(TEXT("help"));
	FString Out;
	for (int32 i = Before; i < F.Term->GetTranscript().Num(); ++i)
	{
		Out += F.Term->GetTranscript()[i].Text.ToString() + TEXT("\n");
	}
	TestFalse(TEXT("no ls in help"), Out.Contains(TEXT("ls")));
	TestTrue(TEXT("hardcore help"), Out.Contains(TEXT("Hardcore mode")));

	F.Term->SubmitInput(TEXT("nonsense"));
	TestEqual(TEXT("no help hint"), F.LastText(), FString(TEXT("Command not recognized.")));
	F.Term->SubmitInput(TEXT("ls"));
	TestNotEqual(TEXT("commands still work"), F.LastText(), FString(TEXT("Command not recognized.")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalEmptyInputEchoesPromptTest, "ArchDeadServer.Terminal.EmptyInputEchoesPrompt", TerminalOsTests::Flags)
bool FTerminalEmptyInputEchoesPromptTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	const int32 Before = F.Term->GetTranscript().Num();
	F.Term->SubmitInput(TEXT("   "));
	TestEqual(TEXT("one line"), F.Term->GetTranscript().Num(), Before + 1);
	TestEqual(TEXT("text"), F.LastText(), FString(TEXT("amino@srv-console:~$ ")));
	TestEqual(TEXT("kind"), F.LastKind(), ETerminalLineKind::Input);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalBootResetsSessionTest, "ArchDeadServer.Terminal.BootResetsSession", TerminalOsTests::Flags)
bool FTerminalBootResetsSessionTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	F.Term->SubmitInput(TEXT("connect legacy01"));
	F.Term->Boot();
	TestFalse(TEXT("not awaiting"), F.Term->IsAwaitingPassword());
	TestEqual(TEXT("host"), F.Term->GetCurrentHost(), FName(TEXT("Local")));
	TestEqual(TEXT("transcript"), F.Term->GetTranscript().Num(), 1);

	F.Unlock();
	F.Term->Boot();
	TestTrue(TEXT("tag kept"), F.State->HasTag(TerminalTestData::Tag(TEXT("Incident.Legacy01.Connected"))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalNotebookRefreshesOnReadTest, "ArchDeadServer.Terminal.NotebookRefreshesOnRead", TerminalOsTests::Flags)
bool FTerminalNotebookRefreshesOnReadTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	int32 Count = 0;
	F.Term->OnNotebookChangedNative.AddLambda([&Count]() { ++Count; });
	F.State->MarkContentRead(ContentTypes::Mail, TEXT("DanPw"), TerminalTestData::Tag(TEXT("Computer.Dan")));
	TestTrue(TEXT("notebook raised"), Count >= 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalBroadcastTest, "ArchDeadServer.Terminal.Broadcast", TerminalOsTests::Flags)
bool FTerminalBroadcastTest::RunTest(const FString& Parameters)
{
	TerminalOsTests::FFixture F;
	UTerminalBroadcastSubsystem* Channel = NewObject<UTerminalBroadcastSubsystem>();
	F.Term->ListenToBroadcasts(Channel);

	FTerminalBroadcast Wall;
	Wall.Host = TEXT("legacy01");
	Wall.Sender = TEXT("patch-agent");
	Wall.Message = TEXT("Policy SEC-12 enforced.\nReboot rescheduled: 10:00.");

	const int32 LocalCount = F.Term->GetTranscript().Num();
	Channel->Broadcast(Wall);
	TestEqual(TEXT("Local console hears nothing"), F.Term->GetTranscript().Num(), LocalCount);

	F.Unlock();
	int32 Changes = 0;
	F.Term->OnTranscriptChangedNative.AddLambda([&Changes]() { ++Changes; });
	const int32 Before = F.Term->GetTranscript().Num();
	Channel->Broadcast(Wall);
	const TArray<FTerminalLine>& Lines = F.Term->GetTranscript();
	TestEqual(TEXT("Five lines added"), Lines.Num(), Before + 5);
	TestEqual(TEXT("Header"), Lines[Before + 1].Text.ToString(), FString(TEXT("Broadcast message from patch-agent@legacy01:")));
	TestEqual(TEXT("Message split"), Lines[Before + 3].Text.ToString(), FString(TEXT("Reboot rescheduled: 10:00.")));
	TestEqual(TEXT("Broadcast kind"), Lines[Before + 2].Kind, ETerminalLineKind::Broadcast);
	TestEqual(TEXT("Screen told once"), Changes, 1);

	Wall.Host = TEXT("inv-new01");
	Channel->Broadcast(Wall);
	TestEqual(TEXT("Other hosts ignored"), F.Term->GetTranscript().Num(), Before + 5);
	return true;
}

#endif
