#include "MaintenanceRebootSubsystem.h"

#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"
#include "ShiftClockSubsystem.h"
#include "TerminalBroadcastSubsystem.h"
#include "TerminalOsComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TerminalTestData.h"

namespace MaintenanceTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	/** The terminal, wired to a clock, broadcast channel and maintenance controller without a world. */
	struct FFixture
	{
		UInvestigationStateSubsystem* State = nullptr;
		UShiftClockSubsystem* Clock = nullptr;
		UTerminalBroadcastSubsystem* Channel = nullptr;
		UMaintenanceRebootSubsystem* Reboot = nullptr;
		UTerminalOsComponent* Term = nullptr;

		FFixture()
		{
			State = NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>());
			State->AddTag(TerminalTestData::Tag(TEXT("Incident.Test.Terminal")));
			Clock = NewObject<UShiftClockSubsystem>();
			Channel = NewObject<UTerminalBroadcastSubsystem>();
			Clock->OnMinuteChangedNative.AddUObject(Channel, &UTerminalBroadcastSubsystem::HandleMinute);
			Reboot = NewObject<UMaintenanceRebootSubsystem>();
			Reboot->InitializeForTest(Clock, Channel, State);
			Term = NewObject<UTerminalOsComponent>();
			Term->InitializeForTest(TerminalTestData::MakeTestCommandTable(), TerminalTestData::MakeTestHostTable(), State);
			Term->ListenToBroadcasts(Channel);
			Term->UseMaintenance(Reboot);
		}

		void ConnectLegacy()
		{
			Term->SubmitInput(TEXT("connect legacy01"));
			Term->SubmitInput(TEXT("Sync2016"));
		}

		/** Transcript lines added since Mark, joined with \n. */
		FString Since(int32 Mark) const
		{
			TArray<FString> Texts;
			const TArray<FTerminalLine>& Lines = Term->GetTranscript();
			for (int32 Index = Mark; Index < Lines.Num(); ++Index)
			{
				Texts.Add(Lines[Index].Text.ToString());
			}
			return FString::Join(Texts, TEXT("\n"));
		}

		int32 Mark() const { return Term->GetTranscript().Num(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenanceConnectNoticeTest, "ArchDeadServer.Maintenance.ConnectNotice", MaintenanceTests::Flags)
bool FMaintenanceConnectNoticeTest::RunTest(const FString& Parameters)
{
	MaintenanceTests::FFixture F;
	const int32 Mark = F.Mark();
	F.ConnectLegacy();
	TestTrue(TEXT("Notice shown on connect"), F.Since(Mark).Contains(TEXT("Scheduled maintenance (policy SEC-12): reboot at 10:00.")));
	TestEqual(TEXT("Notice is a broadcast line"), F.Term->GetTranscript().Last().Kind, ETerminalLineKind::Broadcast);
	TestTrue(TEXT("NoticeSeen reached"), F.State->HasTag(MaintenanceTags::NoticeSeen()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenanceCancelRevertsTest, "ArchDeadServer.Maintenance.CancelReverts", MaintenanceTests::Flags)
bool FMaintenanceCancelRevertsTest::RunTest(const FString& Parameters)
{
	MaintenanceTests::FFixture F;
	F.ConnectLegacy();
	const int32 Mark = F.Mark();
	F.Term->SubmitInput(TEXT("shutdown -c"));
	const FString Out = F.Since(Mark);
	const int32 Cancelled = Out.Find(TEXT("Shutdown cancelled."));
	const int32 Reverted = Out.Find(TEXT("Reboot rescheduled: 10:00."));
	TestTrue(TEXT("Cancel claims success"), Cancelled != INDEX_NONE);
	TestTrue(TEXT("Revert follows the cancel"), Reverted > Cancelled);
	TestTrue(TEXT("CancelReverted reached"), F.State->HasTag(MaintenanceTags::CancelReverted()));

	F.Term->SubmitInput(TEXT("systemctl stop patch-agent"));
	TestEqual(TEXT("Agent can't be stopped"), F.Term->GetTranscript().Last().Kind, ETerminalLineKind::Error);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenanceCommandsPerHostTest, "ArchDeadServer.Maintenance.CommandsPerHost", MaintenanceTests::Flags)
bool FMaintenanceCommandsPerHostTest::RunTest(const FString& Parameters)
{
	MaintenanceTests::FFixture F;
	F.Term->SubmitInput(TEXT("date"));
	TestEqual(TEXT("date on the console"), F.Term->GetTranscript().Last().Text.ToString(), FString(TEXT("Mon 07:34")));
	F.Term->SubmitInput(TEXT("shutdown -c"));
	TestEqual(TEXT("Cancel is a legacy01 command"), F.Term->GetTranscript().Last().Kind, ETerminalLineKind::Error);

	F.ConnectLegacy();
	F.Term->SubmitInput(TEXT("time"));
	TestEqual(TEXT("time shows the countdown once the notice is seen"), F.Term->GetTranscript().Last().Text.ToString(),
		FString(TEXT("Scheduled reboot of legacy01 at 10:00 (in 146 min).")));
	F.Term->SubmitInput(TEXT("maintenance"));
	TestEqual(TEXT("Schedule shown"), F.Term->GetTranscript().Last().Text.ToString(), FString(TEXT("No exception on file for legacy01.")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenanceDeadlineTest, "ArchDeadServer.Maintenance.Deadline", MaintenanceTests::Flags)
bool FMaintenanceDeadlineTest::RunTest(const FString& Parameters)
{
	MaintenanceTests::FFixture F;
	bool bSurvived = true;
	int32 Fired = 0;
	F.Reboot->OnDeadlineReachedNative.AddLambda([&bSurvived, &Fired](bool bValue) { bSurvived = bValue; ++Fired; });
	F.ConnectLegacy();
	const int32 Mark = F.Mark();

	F.Clock->SetMinuteOfDay(9 * 60 + 59);
	const FString Countdown = F.Since(Mark);
	TestTrue(TEXT("60-minute warning"), Countdown.Contains(TEXT("reboot in 60 minutes.")));
	TestTrue(TEXT("1-minute warning"), Countdown.Contains(TEXT("reboot in 1 minute.")));
	TestFalse(TEXT("Not rebooted yet"), F.Reboot->HasRebooted());

	F.Clock->SetMinuteOfDay(10 * 60);
	const FString Final = F.Since(Mark);
	TestTrue(TEXT("Final warning"), Final.Contains(TEXT("going down for reboot NOW!")));
	TestTrue(TEXT("Disconnected"), Final.EndsWith(TEXT("Connection to legacy01 closed by remote host.")));
	TestEqual(TEXT("Back on the console"), F.Term->GetCurrentHost(), FName(TEXT("Local")));
	TestTrue(TEXT("Rebooted"), F.State->HasTag(MaintenanceTags::Rebooted()));
	TestTrue(TEXT("Production down"), F.State->HasTag(MaintenanceTags::EndingProductionDown()));
	TestFalse(TEXT("Deadline reports failure"), bSurvived);

	F.Clock->SetMinuteOfDay(10 * 60 + 5);
	TestEqual(TEXT("Deadline fires once"), Fired, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenanceMigratedTest, "ArchDeadServer.Maintenance.MigratedSurvives", MaintenanceTests::Flags)
bool FMaintenanceMigratedTest::RunTest(const FString& Parameters)
{
	MaintenanceTests::FFixture F;
	F.State->AddTag(MaintenanceTags::TrafficSwitched());
	F.Clock->SetMinuteOfDay(10 * 60);
	TestFalse(TEXT("10:00 no longer ends anything"), F.Reboot->HasRebooted());
	F.Reboot->PowerOff();
	TestTrue(TEXT("Legacy retired"), F.State->HasTag(MaintenanceTags::EndingLegacyRetired()));
	TestFalse(TEXT("Production survives"), F.State->HasTag(MaintenanceTags::EndingProductionDown()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenancePaceTest, "ArchDeadServer.Maintenance.Pace", MaintenanceTests::Flags)
bool FMaintenancePaceTest::RunTest(const FString& Parameters)
{
	MaintenanceTests::FFixture F;
	TestTrue(TEXT("Guided holds the clock"), F.Clock->HasHold());
	TestEqual(TEXT("Guided pace"), F.Clock->GetSecondsPerGameMinute(), 15.f);
	F.Reboot->SetExpertPace(true);
	TestTrue(TEXT("Expert also waits for the incident"), F.Clock->HasHold());
	TestEqual(TEXT("Expert pace"), F.Clock->GetSecondsPerGameMinute(), 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMaintenanceCountdownTest, "ArchDeadServer.Maintenance.Countdown", MaintenanceTests::Flags)
bool FMaintenanceCountdownTest::RunTest(const FString& Parameters)
{
	// Seconds of play before the incident: early, mid-minute, and long past the 09:45 hold.
	for (const float Before : { 0.f, 307.f, 7200.f })
	{
		MaintenanceTests::FFixture F;
		F.Clock->Advance(Before);
		TestFalse(TEXT("No reboot before the incident"), F.Reboot->HasRebooted());
		F.State->AddTag(MaintenanceTags::IncidentStart());
		F.Reboot->SetExpertPace(true);
		for (int32 Second = 0; Second < 899; ++Second)
		{
			F.Clock->Advance(1.f);
		}
		TestFalse(TEXT("Still up after 14:59"), F.Reboot->HasRebooted());
		F.Clock->Advance(1.5f);
		TestTrue(TEXT("Rebooted after 15 minutes"), F.Reboot->HasRebooted());
	}
	return true;
}

#endif
