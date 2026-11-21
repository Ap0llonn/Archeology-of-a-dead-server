#include "MonitoringSubsystem.h"

#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MonitoringTestData.h"

namespace MonitoringAlertTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const TCHAR* TagA = TEXT("Incident.Test.Monitoring.A");
	const TCHAR* TagB = TEXT("Incident.Test.Monitoring.B");

	void SetAlert(UDataTable* Table, FName RowName, const TCHAR* Text, EMonitoringAlertSeverity Severity, float Delay)
	{
		FServerStateRow* Row = Table->FindRow<FServerStateRow>(RowName, TEXT("MonitoringAlertTests"));
		Row->AlertText = FText::FromString(Text);
		Row->AlertSeverity = Severity;
		Row->AlertDelaySeconds = Delay;
	}

	/** Test table with "db errors" (Warning, 3 s) on Db_Bad and "db gone" (Critical, 0 s) on Db_Gone. */
	UDataTable* MakeAlertTable()
	{
		UDataTable* Table = MonitoringTestData::MakeTestTable();
		SetAlert(Table, TEXT("Db_Bad"), TEXT("db errors"), EMonitoringAlertSeverity::Warning, 3.f);
		SetAlert(Table, TEXT("Db_Gone"), TEXT("db gone"), EMonitoringAlertSeverity::Critical, 0.f);
		return Table;
	}

	struct FFixture
	{
		UInvestigationStateSubsystem* State = nullptr;
		UMonitoringSubsystem* Monitoring = nullptr;

		explicit FFixture(UDataTable* Table)
		{
			UGameInstance* GameInstance = NewObject<UGameInstance>();
			State = NewObject<UInvestigationStateSubsystem>(GameInstance);
			Monitoring = NewObject<UMonitoringSubsystem>(GameInstance);
			Monitoring->InitializeForTest(Table, State);
		}

		void AddTag(const TCHAR* Name) const { State->AddTag(MonitoringTestData::Tag(Name)); }

		FServerSnapshot Get(FName ServerId) const
		{
			for (const FServerSnapshot& Snapshot : Monitoring->GetServers())
			{
				if (Snapshot.ServerId == ServerId)
				{
					return Snapshot;
				}
			}
			return FServerSnapshot();
		}

		TArray<FString> AlertTexts() const
		{
			TArray<FString> Result;
			for (const FMonitoringAlert& Alert : Monitoring->GetAlerts())
			{
				Result.Add(Alert.Text.ToString());
			}
			return Result;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringStatusSwitchesWithAlertTest, "ArchDeadServer.Monitoring.StatusSwitchesWithAlert", MonitoringAlertTests::Flags)
bool FMonitoringStatusSwitchesWithAlertTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	FFixture F(MakeAlertTable());
	TArray<FMonitoringAlert> Received;
	F.Monitoring->OnAlertNative.AddLambda([&Received](const FMonitoringAlert& Alert) { Received.Add(Alert); });
	F.AddTag(TagA);
	TestEqual(TEXT("Displayed still Healthy"), F.Get(TEXT("db")).Status, EServerStatus::Healthy);
	TestEqual(TEXT("Target is Degraded"), F.Get(TEXT("db")).TargetStatus, EServerStatus::Degraded);
	F.Monitoring->AdvanceForTest(2.9f);
	TestEqual(TEXT("Still Healthy before the alert"), F.Get(TEXT("db")).Status, EServerStatus::Healthy);
	TestEqual(TEXT("No alerts yet"), F.Monitoring->GetAlerts().Num(), 0);
	F.Monitoring->AdvanceForTest(0.2f);
	TestEqual(TEXT("Degraded once the alert fires"), F.Get(TEXT("db")).Status, EServerStatus::Degraded);
	const TArray<FMonitoringAlert> Alerts = F.Monitoring->GetAlerts();
	if (TestEqual(TEXT("One alert"), Alerts.Num(), 1))
	{
		TestEqual(TEXT("Alert text"), Alerts[0].Text.ToString(), FString(TEXT("db errors")));
		TestEqual(TEXT("Alert server"), Alerts[0].ServerId, FName(TEXT("db")));
		TestEqual(TEXT("Alert severity"), Alerts[0].Severity, EMonitoringAlertSeverity::Warning);
	}
	TestEqual(TEXT("Count 1"), F.Monitoring->GetUnacknowledgedAlertCount(), 1);
	TestEqual(TEXT("OnAlertNative broadcast once"), Received.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringStatusSwitchesHalfwayTest, "ArchDeadServer.Monitoring.StatusSwitchesHalfwayWithoutAlert", MonitoringAlertTests::Flags)
bool FMonitoringStatusSwitchesHalfwayTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	UDataTable* Table = MakeAlertTable();
	Table->FindRow<FServerStateRow>(TEXT("Db_Bad"), TEXT("Test"))->AlertText = FText::GetEmpty();
	FFixture F(Table);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(4.9f);
	TestEqual(TEXT("Healthy before halfway"), F.Get(TEXT("db")).Status, EServerStatus::Healthy);
	F.Monitoring->AdvanceForTest(0.2f);
	TestEqual(TEXT("Degraded past halfway"), F.Get(TEXT("db")).Status, EServerStatus::Degraded);
	TestEqual(TEXT("No alerts"), F.Monitoring->GetAlerts().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringStatusQueuedTest, "ArchDeadServer.Monitoring.StatusQueuedAcrossStates", MonitoringAlertTests::Flags)
bool FMonitoringStatusQueuedTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	FFixture F(MakeAlertTable());
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(1.f);
	F.AddTag(TagB);
	F.Monitoring->AdvanceForTest(0.1f);
	TestEqual(TEXT("B waits behind A: still Healthy"), F.Get(TEXT("db")).Status, EServerStatus::Healthy);
	TestEqual(TEXT("No alerts yet"), F.Monitoring->GetAlerts().Num(), 0);
	F.Monitoring->AdvanceForTest(2.f);
	TestEqual(TEXT("Ends Unreachable"), F.Get(TEXT("db")).Status, EServerStatus::Unreachable);
	TestEqual(TEXT("Newest first"), F.AlertTexts(), TArray<FString>{TEXT("db gone"), TEXT("db errors")});
	TestEqual(TEXT("Count 2"), F.Monitoring->GetUnacknowledgedAlertCount(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringInfoAlertsNoBadgeTest, "ArchDeadServer.Monitoring.InfoAlertsNoBadge", MonitoringAlertTests::Flags)
bool FMonitoringInfoAlertsNoBadgeTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	UDataTable* Table = MakeAlertTable();
	SetAlert(Table, TEXT("Db_Bad"), TEXT("db note"), EMonitoringAlertSeverity::Info, 0.f);
	FFixture F(Table);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(0.1f);
	TestEqual(TEXT("Info alert logged"), F.Monitoring->GetAlerts().Num(), 1);
	TestEqual(TEXT("Info alert not counted"), F.Monitoring->GetUnacknowledgedAlertCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringAcknowledgeAndCapTest, "ArchDeadServer.Monitoring.AcknowledgeAndCap", MonitoringAlertTests::Flags)
bool FMonitoringAcknowledgeAndCapTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	using namespace MonitoringTestData;
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FServerStateRow::StaticStruct();
	for (int32 Index = 0; Index < 60; ++Index)
	{
		const FName Server(*FString::Printf(TEXT("s%02d"), Index));
		FServerStateRow* Row = AddState(Table, FName(*FString::Printf(TEXT("S%02d_On"), Index)), Server, Index, TagB, 1,
			EServerStatus::Healthy, 100.f, 0.f, 50.f, 99.f);
		Row->AlertText = FText::FromString(FString::Printf(TEXT("alert %02d"), Index));
		Row->AlertSeverity = EMonitoringAlertSeverity::Warning;
	}
	FFixture F(Table);
	int32 CountChanged = 0;
	F.Monitoring->OnAlertCountChangedNative.AddLambda([&CountChanged]() { ++CountChanged; });
	F.AddTag(TagB);
	F.Monitoring->AdvanceForTest(0.1f);
	const TArray<FString> Texts = F.AlertTexts();
	if (TestEqual(TEXT("Capped at 50"), Texts.Num(), 50))
	{
		TestEqual(TEXT("Newest first"), Texts[0], FString(TEXT("alert 59")));
		TestEqual(TEXT("Oldest kept"), Texts[49], FString(TEXT("alert 10")));
	}
	TestEqual(TEXT("Count changed per alert"), CountChanged, 60);
	F.Monitoring->AcknowledgeAlerts();
	TestEqual(TEXT("Acknowledged"), F.Monitoring->GetUnacknowledgedAlertCount(), 0);
	TestEqual(TEXT("Count changed on acknowledge"), CountChanged, 61);
	TestEqual(TEXT("Alerts stay in the log"), F.Monitoring->GetAlerts().Num(), 50);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringAlertClockTextTest, "ArchDeadServer.Monitoring.AlertClockText", MonitoringAlertTests::Flags)
bool FMonitoringAlertClockTextTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	FFixture F(MakeAlertTable());
	F.Monitoring->AdvanceForTest(125.f);
	F.AddTag(TagB);
	F.Monitoring->AdvanceForTest(0.1f);
	const TArray<FMonitoringAlert> Alerts = F.Monitoring->GetAlerts();
	if (TestEqual(TEXT("One alert"), Alerts.Num(), 1))
	{
		TestEqual(TEXT("Sim time"), Alerts[0].SimTime, 125.f, 0.2f);
		TestEqual(TEXT("Clock text"), Alerts[0].ClockText.ToString(), FString(TEXT("14:02")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringNewServerUnreachableTest, "ArchDeadServer.Monitoring.NewServerUnreachableUntilEvent", MonitoringAlertTests::Flags)
bool FMonitoringNewServerUnreachableTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAlertTests;
	FFixture F(MakeAlertTable());
	TestEqual(TEXT("Init: displayed = target"), F.Get(TEXT("db")).Status, F.Get(TEXT("db")).TargetStatus);
	F.AddTag(TagB);
	TestEqual(TEXT("late starts Unreachable"), F.Get(TEXT("late")).Status, EServerStatus::Unreachable);
	TestEqual(TEXT("late target Healthy"), F.Get(TEXT("late")).TargetStatus, EServerStatus::Healthy);
	F.Monitoring->AdvanceForTest(4.9f);
	TestEqual(TEXT("Still Unreachable before halfway"), F.Get(TEXT("late")).Status, EServerStatus::Unreachable);
	F.Monitoring->AdvanceForTest(0.2f);
	TestEqual(TEXT("Healthy after half the transition"), F.Get(TEXT("late")).Status, EServerStatus::Healthy);
	return true;
}

#endif
