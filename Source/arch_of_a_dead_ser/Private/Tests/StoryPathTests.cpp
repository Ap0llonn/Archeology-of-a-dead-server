#include "StoryProgressSubsystem.h"

#include "ContentTypes.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "MailInbox.h"
#include "MaintenanceRebootSubsystem.h"
#include "Misc/AutomationTest.h"
#include "ObjectiveSubsystem.h"
#include "ShiftClockSubsystem.h"
#include "TerminalBroadcastSubsystem.h"
#include "TerminalOsComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TerminalTestData.h"

/** Plays the story on the real mail, command and host tables. */
namespace StoryPathTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	UDataTable* Load(const TCHAR* Name)
	{
		return LoadObject<UDataTable>(nullptr, *FString::Printf(TEXT("/Game/Features/Computers/%s.%s"), Name, Name));
	}

	struct FFixture
	{
		UInvestigationStateSubsystem* State = nullptr;
		UObjectiveSubsystem* Objectives = nullptr;
		UStoryProgressSubsystem* Story = nullptr;
		UShiftClockSubsystem* Clock = nullptr;
		UMaintenanceRebootSubsystem* Reboot = nullptr;
		UTerminalOsComponent* Term = nullptr;
		UDataTable* Mails = Load(TEXT("DT_Mails"));

		FFixture()
		{
			UGameInstance* Game = NewObject<UGameInstance>();
			State = NewObject<UInvestigationStateSubsystem>(Game);
			Objectives = NewObject<UObjectiveSubsystem>(Game);
			// The player's own Hardcore setting must not change the result.
			Objectives->SetHardcoreForTest(false);
			Story = NewObject<UStoryProgressSubsystem>(Game);
			Story->InitializeForTest(State, Objectives);
			Clock = NewObject<UShiftClockSubsystem>();
			Reboot = NewObject<UMaintenanceRebootSubsystem>();
			Reboot->InitializeForTest(Clock, NewObject<UTerminalBroadcastSubsystem>(), State);
			Term = NewObject<UTerminalOsComponent>();
			Term->InitializeForTest(Load(TEXT("DT_TerminalCommands")), Load(TEXT("DT_TerminalHosts")), State);
			Term->UseMaintenance(Reboot);
			State->RegisterMailTable(Mails);
		}

		bool Has(const TCHAR* Tag) const { return State->HasTag(TerminalTestData::Tag(Tag)); }
		void Type(std::initializer_list<const TCHAR*> Lines)
		{
			for (const TCHAR* Line : Lines)
			{
				Term->SubmitInput(Line);
			}
		}
		/** Open the mail on that computer, if it is in the inbox. */
		bool Read(const TCHAR* Computer, const TCHAR* Mail)
		{
			const FGameplayTag Id = TerminalTestData::Tag(Computer);
			const bool bThere = MailInbox::BuildFor(Mails, Id, State).ContainsByPredicate(
				[Mail](const FMailListItem& Item) { return Item.MailId == FName(Mail); });
			if (bThere)
			{
				State->MarkContentRead(ContentTypes::Mail, FName(Mail), Id);
			}
			return bThere;
		}
		FString Objective()
		{
			Story->ShowWantedChapter();
			return Objectives->GetTitle().ToString();
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryPathToWinTest, "ArchDeadServer.Story.PathToWin", StoryPathTests::Flags)
bool FStoryPathToWinTest::RunTest(const FString& Parameters)
{
	StoryPathTests::FFixture F;
	F.Type({ TEXT("connect legacy01") });
	TestFalse(TEXT("No legacy01 before the incident"), F.Term->IsAwaitingPassword());
	F.State->AddTag(MaintenanceTags::IncidentStart());
	TestTrue(TEXT("Dan's mail"), F.Read(TEXT("Computer.Dan"), TEXT("Dan_Legacy01Access")));
	F.Type({ TEXT("connect legacy01"), TEXT("sync2009") });
	TestEqual(TEXT("On legacy01"), F.Term->GetCurrentHost(), FName(TEXT("legacy01")));
	TestEqual(TEXT("Objective 1"), F.Objective(), FString(TEXT("What's wrong with legacy01?")));

	TestFalse(TEXT("Cleanup mail is hidden at first"), F.Read(TEXT("Computer.Dave"), TEXT("Dave_DiskCleanup")));
	F.Type({ TEXT("uptime"), TEXT("ps aux"), TEXT("inspect 1042") });
	TestTrue(TEXT("Handover mail"), F.Read(TEXT("Computer.Dan"), TEXT("Ray_Handover")));
	TestFalse(TEXT("Alex's mail is hidden until the cleanup mail is read"), F.Read(TEXT("Computer.Alex"), TEXT("Alex_FoundCode")));
	TestTrue(TEXT("Cleanup mail"), F.Read(TEXT("Computer.Dave"), TEXT("Dave_DiskCleanup")));
	TestEqual(TEXT("Objective 2"), F.Objective(), FString(TEXT("Save inventory-sync before 10:00")));
	F.Type({ TEXT("disconnect"), TEXT("connect inv-new01") });
	TestFalse(TEXT("The new server is unknown until Alex's mail is read"), F.Term->IsAwaitingPassword());
	TestTrue(TEXT("Alex's mail"), F.Read(TEXT("Computer.Alex"), TEXT("Alex_FoundCode")));
	F.Type({ TEXT("connect inv-new01"), TEXT("bcl 4207") });
	TestEqual(TEXT("On inv-new01"), F.Term->GetCurrentHost(), FName(TEXT("inv-new01")));

	F.Type({ TEXT("switch traffic"), TEXT("test inventory-sync"), TEXT("deploy inventory-sync"), TEXT("configure inventory-sync") });
	TestFalse(TEXT("Steps can't be skipped"), F.Has(TEXT("Incident.Migration.TrafficSwitched")) || F.Has(TEXT("Incident.Migration.DbUnreachable"))
		|| F.Has(TEXT("Incident.Migration.Deployed")) || F.Has(TEXT("Incident.Migration.Configured")));
	F.Type({ TEXT("clone inventory-sync"), TEXT("configure inventory-sync"), TEXT("deploy inventory-sync"), TEXT("test inventory-sync") });
	TestTrue(TEXT("The test fails"), F.Has(TEXT("Incident.Migration.DbUnreachable")));
	TestFalse(TEXT("Not validated"), F.Has(TEXT("Incident.Migration.Validated")));
	TestEqual(TEXT("Objective 3"), F.Objective(), FString(TEXT("Something is blocking inv-new01")));

	TestTrue(TEXT("Jeremy's mail"), F.Read(TEXT("Computer.Jeremy"), TEXT("Jeremy_Vlan")));
	F.Type({ TEXT("disconnect"), TEXT("connect net-core01"), TEXT("Kepler-16b"), TEXT("show ports"), TEXT("set port 14 vlan 30") });
	TestEqual(TEXT("On the switch"), F.Term->GetCurrentHost(), FName(TEXT("net-core01")));
	TestFalse(TEXT("Wrong network"), F.Has(TEXT("Incident.Migration.VlanFixed")));
	F.Type({ TEXT("set port 14 vlan 20"), TEXT("disconnect"), TEXT("connect inv-new01"), TEXT("switch traffic") });
	TestFalse(TEXT("Must test again first"), F.Has(TEXT("Incident.Migration.TrafficSwitched")));
	F.Type({ TEXT("test inventory-sync"), TEXT("switch traffic") });
	TestTrue(TEXT("Traffic switched"), F.Has(TEXT("Incident.Migration.TrafficSwitched")));
	TestEqual(TEXT("Objective 4"), F.Objective(), FString(TEXT("Let legacy01 go")));

	F.Clock->Advance(2.f * UMaintenanceRebootSubsystem::CountdownSeconds);
	F.Type({ TEXT("poweroff"), TEXT("disconnect"), TEXT("connect legacy01"), TEXT("reboot") });
	TestFalse(TEXT("legacy01 waits to be turned off"), F.Reboot->HasRebooted());
	TestTrue(TEXT("The notebook has poweroff"), F.Term->GetNotebook().ContainsByPredicate(
		[](const FTerminalNotebookEntry& Entry) { return Entry.Command == TEXT("poweroff"); }));
	F.Type({ TEXT("poweroff") });
	TestTrue(TEXT("Won"), F.Has(TEXT("Incident.Ending.LegacyRetired")));
	TestFalse(TEXT("Not lost"), F.Has(TEXT("Incident.Ending.ProductionDown")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryHintsTest, "ArchDeadServer.Story.Hints", StoryPathTests::Flags)
bool FStoryHintsTest::RunTest(const FString& Parameters)
{
	StoryPathTests::FFixture F;
	F.State->AddTag(MaintenanceTags::IncidentStart());
	F.State->AddTag(TerminalTestData::Tag(TEXT("Incident.Legacy01.Connected")));
	TestEqual(TEXT("Objective 1"), F.Objective(), FString(TEXT("What's wrong with legacy01?")));
	TestEqual(TEXT("Three steps"), F.Objectives->GetTasks().Num(), 3);
	TestFalse(TEXT("The first step has a hint"), F.Objectives->GetTasks()[0].Hint.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryHardcoreTest, "ArchDeadServer.Story.Hardcore", StoryPathTests::Flags)
bool FStoryHardcoreTest::RunTest(const FString& Parameters)
{
	StoryPathTests::FFixture F;
	F.Objectives->SetHardcoreForTest(true);
	F.State->AddTag(MaintenanceTags::IncidentStart());
	F.State->AddTag(TerminalTestData::Tag(TEXT("Incident.Legacy01.Connected")));
	TestEqual(TEXT("Only 'Fix the issue'"), F.Objective(), UObjectiveSubsystem::HardcoreTitle().ToString());
	TestEqual(TEXT("No steps"), F.Objectives->GetTasks().Num(), 0);
	F.State->AddTag(TerminalTestData::Tag(TEXT("Incident.Legacy01.CleanupRead")));
	TestEqual(TEXT("Still 'Fix the issue' in chapter 2"), F.Objective(), UObjectiveSubsystem::HardcoreTitle().ToString());
	TestEqual(TEXT("Still no steps"), F.Objectives->GetTasks().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryRebootLosesTest, "ArchDeadServer.Story.RebootLoses", StoryPathTests::Flags)
bool FStoryRebootLosesTest::RunTest(const FString& Parameters)
{
	StoryPathTests::FFixture F;
	F.State->AddTag(MaintenanceTags::IncidentStart());
	F.Type({ TEXT("reboot") });
	TestFalse(TEXT("The console itself doesn't reboot anything"), F.Reboot->HasRebooted());
	F.Type({ TEXT("connect legacy01"), TEXT("Sync2009"), TEXT("reboot") });
	TestTrue(TEXT("Lost"), F.Has(TEXT("Incident.Ending.ProductionDown")));

	StoryPathTests::FFixture G;
	G.State->AddTag(MaintenanceTags::IncidentStart());
	G.Type({ TEXT("connect legacy01"), TEXT("Sync2009"), TEXT("poweroff") });
	TestTrue(TEXT("Turning it off too early loses too"), G.Has(TEXT("Incident.Ending.ProductionDown")));
	return true;
}

/** Every command, mail key and revealed id the tables mention exists. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryTableLinksTest, "ArchDeadServer.Story.TableLinks", StoryPathTests::Flags)
bool FStoryTableLinksTest::RunTest(const FString& Parameters)
{
	const UDataTable* Commands = StoryPathTests::Load(TEXT("DT_TerminalCommands"));
	const UDataTable* Mails = StoryPathTests::Load(TEXT("DT_Mails"));
	const UDataTable* Wiki = StoryPathTests::Load(TEXT("DT_WikiPages"));
	Commands->ForeachRow<FTerminalCommand>(TEXT("TableLinks"), [&](const FName& Name, const FTerminalCommand& Row)
	{
		TArray<FName> Revealed = Row.RevealsCommands;
		Revealed.Append(Row.AltRevealsCommands);
		for (const FName& Id : Revealed)
		{
			TestTrue(FString::Printf(TEXT("%s reveals %s"), *Name.ToString(), *Id.ToString()), Commands->GetRowMap().Contains(Id));
		}
		for (const FName& Key : Row.RevealedBy)
		{
			FString Type, Id;
			Key.ToString().Split(TEXT("/"), &Type, &Id);
			const UDataTable* Table = Type == TEXT("Mail") ? Mails : Wiki;
			TestTrue(FString::Printf(TEXT("%s revealed by %s"), *Name.ToString(), *Key.ToString()), Table->GetRowMap().Contains(FName(*Id)));
		}
	});
	return true;
}

#endif
