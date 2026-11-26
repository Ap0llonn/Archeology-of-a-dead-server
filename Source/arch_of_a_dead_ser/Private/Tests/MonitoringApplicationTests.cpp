#include "MonitoringApplication.h"

#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MonitoringTestData.h"

namespace MonitoringAppTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const TCHAR* TagA = TEXT("Incident.Test.Monitoring.A");
	const TCHAR* TagB = TEXT("Incident.Test.Monitoring.B");

	struct FFixture
	{
		UInvestigationStateSubsystem* State = nullptr;
		UMonitoringSubsystem* Monitoring = nullptr;

		FFixture()
		{
			UDataTable* Table = MonitoringTestData::MakeTestTable();
			FServerStateRow* Row = Table->FindRow<FServerStateRow>(TEXT("Db_Bad"), TEXT("MonitoringAppTests"));
			Row->AlertText = FText::FromString(TEXT("db errors"));
			Row->AlertSeverity = EMonitoringAlertSeverity::Warning;
			Row->AlertDelaySeconds = 0.f;
			FServerStateRow* Gone = Table->FindRow<FServerStateRow>(TEXT("Db_Gone"), TEXT("MonitoringAppTests"));
			Gone->AlertText = FText::FromString(TEXT("db gone"));
			Gone->AlertSeverity = EMonitoringAlertSeverity::Critical;
			Gone->AlertDelaySeconds = 0.f;
			UGameInstance* GameInstance = NewObject<UGameInstance>();
			State = NewObject<UInvestigationStateSubsystem>(GameInstance);
			Monitoring = NewObject<UMonitoringSubsystem>(GameInstance);
			Monitoring->InitializeForTest(Table, State);
		}

		void Fire(const TCHAR* Tag) const
		{
			State->AddTag(MonitoringTestData::Tag(Tag));
			Monitoring->AdvanceForTest(0.1f);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringAppAcknowledgesOnOpenTest, "ArchDeadServer.Monitoring.AppAcknowledgesOnOpen", MonitoringAppTests::Flags)
bool FMonitoringAppAcknowledgesOnOpenTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAppTests;
	FFixture F;
	F.Fire(TagA);
	TestEqual(TEXT("Alert counted while closed"), F.Monitoring->GetUnacknowledgedAlertCount(), 1);
	UMonitoringApplication* App = NewObject<UMonitoringApplication>();
	App->InitializeForTest(F.Monitoring);
	TestEqual(TEXT("Opening acknowledges"), F.Monitoring->GetUnacknowledgedAlertCount(), 0);
	TestEqual(TEXT("App forwards alerts"), App->GetAlerts().Num(), 1);
	TestEqual(TEXT("App forwards servers"), App->GetServers().Num(), F.Monitoring->GetServers().Num());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringAppAcknowledgesLiveAlertsTest, "ArchDeadServer.Monitoring.AppAcknowledgesLiveAlerts", MonitoringAppTests::Flags)
bool FMonitoringAppAcknowledgesLiveAlertsTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAppTests;
	FFixture F;
	UMonitoringApplication* App = NewObject<UMonitoringApplication>();
	App->InitializeForTest(F.Monitoring);
	int32 AlertCount = 0;
	App->OnAlertNative.AddLambda([&AlertCount](const FMonitoringAlert&) { ++AlertCount; });

	F.Fire(TagA);
	TestEqual(TEXT("Live alert acknowledged"), F.Monitoring->GetUnacknowledgedAlertCount(), 0);
	TestEqual(TEXT("App OnAlertNative fired once"), AlertCount, 1);

	// OnClosing is protected; invoke it the way the application manager does.
	App->ProcessEvent(App->FindFunctionChecked(TEXT("OnClosing")), nullptr);
	F.Fire(TagB);
	TestEqual(TEXT("After closing, alerts count again"), F.Monitoring->GetUnacknowledgedAlertCount(), 1);
	TestEqual(TEXT("App no longer re-broadcasts"), AlertCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringAppForwardsGlobalTest, "ArchDeadServer.Monitoring.AppForwardsGlobal", MonitoringAppTests::Flags)
bool FMonitoringAppForwardsGlobalTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAppTests;
	FFixture F;
	UMonitoringApplication* App = NewObject<UMonitoringApplication>();
	App->InitializeForTest(F.Monitoring);
	TestTrue(TEXT("Fixture has servers"), F.Monitoring->GetGlobal().ServerCount > 0);
	TestEqual(TEXT("Global server count"), App->GetGlobal().ServerCount, F.Monitoring->GetGlobal().ServerCount);
	TestEqual(TEXT("Global history"), App->GetGlobalHistory(EServerMetric::Uptime).Num(), F.Monitoring->GetGlobalHistory(EServerMetric::Uptime).Num());
	UMonitoringApplication* Bare = NewObject<UMonitoringApplication>();
	TestEqual(TEXT("No subsystem: default global"), Bare->GetGlobal().ServerCount, 0);
	TestEqual(TEXT("No subsystem: empty history"), Bare->GetGlobalHistory(EServerMetric::Uptime).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringAppAlarmTest, "ArchDeadServer.Monitoring.AppAlarm", MonitoringAppTests::Flags)
bool FMonitoringAppAlarmTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringAppTests;
	FFixture F;
	UMonitoringApplication* App = NewObject<UMonitoringApplication>();
	App->InitializeForTest(F.Monitoring);
	TestFalse(TEXT("No alarm while healthy"), App->IsAlarmActive());
	F.Fire(TagA);
	TestFalse(TEXT("Degraded does not raise the alarm"), App->IsAlarmActive());
	F.Fire(TagB);
	TestTrue(TEXT("Unreachable raises the alarm"), App->IsAlarmActive());
	return true;
}

#endif
