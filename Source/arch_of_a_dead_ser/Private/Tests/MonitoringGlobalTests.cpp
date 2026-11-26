#include "MonitoringSubsystem.h"

#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MonitoringTestData.h"

namespace MonitoringGlobalTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr float Tolerance = 0.01f;

	const TCHAR* TagA = TEXT("Incident.Test.Monitoring.A");
	const TCHAR* TagB = TEXT("Incident.Test.Monitoring.B");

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
	};

	UDataTable* MakeEmptyTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FServerStateRow::StaticStruct();
		return Table;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringGlobalCountsTest, "ArchDeadServer.Monitoring.GlobalCountsAndAverages", MonitoringGlobalTests::Flags)
bool FMonitoringGlobalCountsTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringGlobalTests;
	using namespace MonitoringTestData;
	UDataTable* Table = MakeEmptyTable();
	AddState(Table, TEXT("A_Start"), TEXT("a"), 1, nullptr, 0, EServerStatus::Healthy, 99.f, 1.f, 100.f, 90.f);
	AddState(Table, TEXT("B_Start"), TEXT("b"), 2, nullptr, 0, EServerStatus::Healthy, 97.f, 3.f, 300.f, 70.f);
	AddState(Table, TEXT("C_Start"), TEXT("c"), 3, nullptr, 0, EServerStatus::Down, 50.f, 100.f, 0.f, 10.f);
	FFixture F(Table);
	const FMonitoringGlobalSnapshot Global = F.Monitoring->GetGlobal();
	TestTrue(TEXT("Has data"), Global.bHasData);
	TestEqual(TEXT("ServerCount"), Global.ServerCount, 3);
	TestEqual(TEXT("HealthyCount"), Global.HealthyCount, 2);
	TestEqual(TEXT("DegradedCount"), Global.DegradedCount, 0);
	TestEqual(TEXT("DownCount"), Global.DownCount, 1);
	TestEqual(TEXT("UnreachableCount"), Global.UnreachableCount, 0);
	TestEqual(TEXT("Uptime"), Global.Uptime, (99.f + 97.f + 50.f) / 3.f, Tolerance);
	TestEqual(TEXT("ErrorRate"), Global.ErrorRate, (1.f + 3.f + 100.f) / 3.f, Tolerance);
	TestEqual(TEXT("ResponseTimeMs"), Global.ResponseTimeMs, 400.f / 3.f, Tolerance);
	TestEqual(TEXT("Health"), Global.Health, 170.f / 3.f, Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringGlobalAveragesSkipNoDataTest, "ArchDeadServer.Monitoring.GlobalAveragesSkipNoData", MonitoringGlobalTests::Flags)
bool FMonitoringGlobalAveragesSkipNoDataTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringGlobalTests;
	using namespace MonitoringTestData;
	UDataTable* Table = MakeEmptyTable();
	AddState(Table, TEXT("A_Start"), TEXT("a"), 1, nullptr, 0, EServerStatus::Healthy, 99.f, 1.f, 100.f, 90.f);
	AddState(Table, TEXT("B_Start"), TEXT("b"), 2, nullptr, 0, EServerStatus::Healthy, 97.f, 3.f, 300.f, 70.f);
	AddState(Table, TEXT("C_Start"), TEXT("c"), 3, nullptr, 0, EServerStatus::Unreachable, 0.f, 100.f, 0.f, 0.f);
	FFixture F(Table);
	const FMonitoringGlobalSnapshot Global = F.Monitoring->GetGlobal();
	TestTrue(TEXT("Has data"), Global.bHasData);
	TestEqual(TEXT("ServerCount"), Global.ServerCount, 3);
	TestEqual(TEXT("HealthyCount"), Global.HealthyCount, 2);
	TestEqual(TEXT("UnreachableCount"), Global.UnreachableCount, 1);
	TestEqual(TEXT("Uptime ignores no-data server"), Global.Uptime, (99.f + 97.f) / 2.f, Tolerance);
	TestEqual(TEXT("ErrorRate ignores no-data server"), Global.ErrorRate, (1.f + 3.f) / 2.f, Tolerance);
	TestEqual(TEXT("ResponseTimeMs ignores no-data server"), Global.ResponseTimeMs, (100.f + 300.f) / 2.f, Tolerance);
	TestEqual(TEXT("Health ignores no-data server"), Global.Health, (90.f + 70.f) / 2.f, Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringGlobalAllUnreachableTest, "ArchDeadServer.Monitoring.GlobalAllUnreachable", MonitoringGlobalTests::Flags)
bool FMonitoringGlobalAllUnreachableTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringGlobalTests;
	using namespace MonitoringTestData;
	UDataTable* Table = MakeEmptyTable();
	AddState(Table, TEXT("A_Start"), TEXT("a"), 1, nullptr, 0, EServerStatus::Unreachable, 0.f, 100.f, 0.f, 0.f);
	AddState(Table, TEXT("B_Start"), TEXT("b"), 2, nullptr, 0, EServerStatus::Unreachable, 0.f, 100.f, 0.f, 0.f);
	FFixture F(Table);
	const FMonitoringGlobalSnapshot Global = F.Monitoring->GetGlobal();
	TestFalse(TEXT("No data"), Global.bHasData);
	TestEqual(TEXT("UnreachableCount"), Global.UnreachableCount, 2);
	TestEqual(TEXT("HealthyCount"), Global.HealthyCount, 0);
	const TArray<float> History = F.Monitoring->GetGlobalHistory(EServerMetric::ErrorRate);
	if (TestTrue(TEXT("History not empty"), History.Num() > 0))
	{
		TestTrue(TEXT("Last sample is NaN"), FMath::IsNaN(History.Last()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringGlobalEmptyTest, "ArchDeadServer.Monitoring.GlobalEmpty", MonitoringGlobalTests::Flags)
bool FMonitoringGlobalEmptyTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringGlobalTests;
	FFixture F(MakeEmptyTable());
	const FMonitoringGlobalSnapshot Global = F.Monitoring->GetGlobal();
	TestEqual(TEXT("ServerCount"), Global.ServerCount, 0);
	TestFalse(TEXT("No data"), Global.bHasData);
	TestEqual(TEXT("History empty"), F.Monitoring->GetGlobalHistory(EServerMetric::Uptime).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringGlobalHistoryAlignedTest, "ArchDeadServer.Monitoring.GlobalHistoryRightAligned", MonitoringGlobalTests::Flags)
bool FMonitoringGlobalHistoryAlignedTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringGlobalTests;
	FFixture F(MonitoringTestData::MakeTestTable());
	F.AddTag(TagB);
	F.Monitoring->AdvanceForTest(6.f);
	const TArray<float> Global = F.Monitoring->GetGlobalHistory(EServerMetric::Uptime);
	const TArray<float> Web = F.Monitoring->GetHistory(TEXT("web"), EServerMetric::Uptime);
	const TArray<float> Db = F.Monitoring->GetHistory(TEXT("db"), EServerMetric::Uptime);
	const TArray<float> Late = F.Monitoring->GetHistory(TEXT("late"), EServerMetric::Uptime);
	if (!TestEqual(TEXT("Global history length"), Global.Num(), 600) || Web.Num() != 600 || Db.Num() != 600 || Late.Num() == 0 || Late.Num() >= 600)
	{
		AddError(TEXT("Unexpected history lengths"));
		return true;
	}
	TestTrue(TEXT("db has no data now"), FMath::IsNaN(Db.Last()));
	TestFalse(TEXT("late has a real last sample"), FMath::IsNaN(Late.Last()));
	TestEqual(TEXT("Last = mean of web and late"), Global.Last(), (Web.Last() + Late.Last()) / 2.f, Tolerance);
	TestEqual(TEXT("First = mean of web and db"), Global[0], (Web[0] + Db[0]) / 2.f, Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringGlobalTallyTest, "ArchDeadServer.Monitoring.GlobalTallyUsesDisplayedStatus", MonitoringGlobalTests::Flags)
bool FMonitoringGlobalTallyTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringGlobalTests;
	UDataTable* Table = MonitoringTestData::MakeTestTable();
	FServerStateRow* Bad = Table->FindRow<FServerStateRow>(TEXT("Db_Bad"), TEXT("Test"));
	Bad->AlertText = FText::FromString(TEXT("db degraded"));
	Bad->AlertDelaySeconds = 3.f;
	FFixture F(Table);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(1.f);
	FMonitoringGlobalSnapshot Global = F.Monitoring->GetGlobal();
	TestEqual(TEXT("Degraded not shown yet"), Global.DegradedCount, 0);
	TestEqual(TEXT("Both still healthy"), Global.HealthyCount, 2);
	F.Monitoring->AdvanceForTest(2.1f);
	Global = F.Monitoring->GetGlobal();
	TestEqual(TEXT("Degraded after delay"), Global.DegradedCount, 1);
	TestEqual(TEXT("Healthy after delay"), Global.HealthyCount, 1);
	return true;
}

#endif
