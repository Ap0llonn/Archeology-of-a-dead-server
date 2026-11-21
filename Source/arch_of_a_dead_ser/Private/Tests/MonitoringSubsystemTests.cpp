#include "MonitoringSubsystem.h"

#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MonitoringTestData.h"

namespace MonitoringSubsystemTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr float Tolerance = 0.01f;

	const TCHAR* TagA = TEXT("Incident.Test.Monitoring.A");
	const TCHAR* TagB = TEXT("Incident.Test.Monitoring.B");
	const TCHAR* TagDegrade = TEXT("Incident.Debug.Dashboard.Degrade");
	const TCHAR* TagRecover = TEXT("Incident.Debug.Dashboard.Recover");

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

		bool Find(FName ServerId, FServerSnapshot& Out) const
		{
			for (const FServerSnapshot& Snapshot : Monitoring->GetServers())
			{
				if (Snapshot.ServerId == ServerId)
				{
					Out = Snapshot;
					return true;
				}
			}
			return false;
		}

		FServerSnapshot Get(FName ServerId) const
		{
			FServerSnapshot Snapshot;
			Find(ServerId, Snapshot);
			return Snapshot;
		}
	};

	float ExpectedSmoothStep(float Alpha) { return Alpha * Alpha * (3.f - 2.f * Alpha); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringSettledAtStartTest, "ArchDeadServer.Monitoring.SettledAtStart", MonitoringSubsystemTests::Flags)
bool FMonitoringSettledAtStartTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	FFixture F(MonitoringTestData::MakeTestTable());
	TestEqual(TEXT("db error rate settled"), F.Get(TEXT("db")).ErrorRate, 1.f, Tolerance);
	const TArray<float> History = F.Monitoring->GetHistory(TEXT("db"), EServerMetric::ErrorRate);
	TestEqual(TEXT("History pre-filled"), History.Num(), 600);
	for (const float Sample : History)
	{
		if (!FMath::IsNearlyEqual(Sample, 1.f, Tolerance))
		{
			AddError(FString::Printf(TEXT("Pre-filled sample %f, expected 1"), Sample));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringTransitionEasesTest, "ArchDeadServer.Monitoring.TransitionEasesToTarget", MonitoringSubsystemTests::Flags)
bool FMonitoringTransitionEasesTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	UDataTable* Table = MonitoringTestData::MakeTestTable();
	Table->FindRow<FServerStateRow>(TEXT("Db_Bad"), TEXT("Test"))->bResponseTimeout = true;
	FFixture F(Table);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(5.f);
	TestFalse(TEXT("No timeout while drifting"), F.Get(TEXT("db")).bResponseTimeout);
	const float Mid = F.Get(TEXT("db")).ErrorRate;
	TestTrue(TEXT("Mid-drift is between start and target"), Mid > 1.f && Mid < 20.f);
	TestEqual(TEXT("Mid-drift follows smoothstep"), Mid, 1.f + 19.f * ExpectedSmoothStep(0.5f), 0.5f);
	F.Monitoring->AdvanceForTest(6.f);
	TestEqual(TEXT("Reaches the target"), F.Get(TEXT("db")).ErrorRate, 20.f, Tolerance);
	TestTrue(TEXT("Timeout once the transition finished"), F.Get(TEXT("db")).bResponseTimeout);
	TestEqual(TEXT("History stays capped"), F.Monitoring->GetHistory(TEXT("db"), EServerMetric::ErrorRate).Num(), 600);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringRetargetTest, "ArchDeadServer.Monitoring.RetargetMidDriftFromCurrent", MonitoringSubsystemTests::Flags)
bool FMonitoringRetargetTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	using namespace MonitoringTestData;
	UDataTable* Table = MakeTestTable();
	AddState(Table, TEXT("Db_Worse"), TEXT("db"), 2, TagDegrade, 15, EServerStatus::Degraded, 99.f, 50.f, 2000.f, 40.f);
	FFixture F(Table);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(5.f);
	const float V = F.Get(TEXT("db")).ErrorRate;
	F.AddTag(TagDegrade);
	F.Monitoring->AdvanceForTest(0.1f);
	TestEqual(TEXT("New drift starts from the current value"), F.Get(TEXT("db")).ErrorRate, V, 1.f);
	F.Monitoring->AdvanceForTest(10.1f);
	TestEqual(TEXT("Reaches the newer target"), F.Get(TEXT("db")).ErrorRate, 50.f, Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringUnreachableTest, "ArchDeadServer.Monitoring.UnreachableNoData", MonitoringSubsystemTests::Flags)
bool FMonitoringUnreachableTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	FFixture F(MonitoringTestData::MakeTestTable());
	F.AddTag(TagB);
	TestFalse(TEXT("Unreachable has no data"), F.Get(TEXT("db")).bHasData);
	F.Monitoring->AdvanceForTest(3.f);
	const TArray<float> History = F.Monitoring->GetHistory(TEXT("db"), EServerMetric::ErrorRate);
	TestEqual(TEXT("Still capped"), History.Num(), 600);
	for (int32 Index = History.Num() - 3; Index < History.Num(); ++Index)
	{
		TestTrue(FString::Printf(TEXT("Sample %d is NaN"), Index), FMath::IsNaN(History[Index]));
	}
	TestFalse(TEXT("Older samples keep real values"), FMath::IsNaN(History[History.Num() - 4]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringLeaveUnreachableTest, "ArchDeadServer.Monitoring.LeaveUnreachableFromLastValues", MonitoringSubsystemTests::Flags)
bool FMonitoringLeaveUnreachableTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	using namespace MonitoringTestData;
	UDataTable* Table = MakeTestTable();
	AddState(Table, TEXT("Db_Back"), TEXT("db"), 2, TagRecover, 30, EServerStatus::Healthy, 99.9f, 1.f, 100.f, 90.f);
	FFixture F(Table);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(11.f);
	TestEqual(TEXT("Settled on Db_Bad"), F.Get(TEXT("db")).ErrorRate, 20.f, Tolerance);
	F.AddTag(TagB);
	F.Monitoring->AdvanceForTest(2.f);
	F.AddTag(TagRecover);
	F.Monitoring->AdvanceForTest(0.1f);
	const FServerSnapshot Db = F.Get(TEXT("db"));
	TestTrue(TEXT("Has data again"), Db.bHasData);
	TestEqual(TEXT("Recovery starts from the last real values"), Db.ErrorRate, 20.f, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringNewServerTest, "ArchDeadServer.Monitoring.NewServerComesOnline", MonitoringSubsystemTests::Flags)
bool FMonitoringNewServerTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	FFixture F(MonitoringTestData::MakeTestTable());
	int32 Changed = 0;
	F.Monitoring->OnServersChangedNative.AddLambda([&Changed]() { ++Changed; });
	FServerSnapshot Late;
	TestFalse(TEXT("late hidden before B"), F.Find(TEXT("late"), Late));
	F.AddTag(TagB);
	TestEqual(TEXT("OnServersChanged broadcast once"), Changed, 1);
	TestTrue(TEXT("late appears"), F.Find(TEXT("late"), Late));
	TestFalse(TEXT("late has no data yet"), Late.bHasData);
	TestEqual(TEXT("late history empty"), F.Monitoring->GetHistory(TEXT("late"), EServerMetric::Uptime).Num(), 0);
	F.Monitoring->AdvanceForTest(4.f);
	TestFalse(TEXT("Still no data before halfway"), F.Get(TEXT("late")).bHasData);
	const TArray<float> Early = F.Monitoring->GetHistory(TEXT("late"), EServerMetric::Uptime);
	TestEqual(TEXT("Four samples"), Early.Num(), 4);
	for (const float Sample : Early)
	{
		TestTrue(TEXT("Early samples are NaN"), FMath::IsNaN(Sample));
	}
	F.Monitoring->AdvanceForTest(11.f);
	const FServerSnapshot Online = F.Get(TEXT("late"));
	TestTrue(TEXT("Online"), Online.bHasData);
	TestEqual(TEXT("Uptime reached"), Online.Uptime, 100.f, Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringNoiseClampTest, "ArchDeadServer.Monitoring.NoiseClampsValues", MonitoringSubsystemTests::Flags)
bool FMonitoringNoiseClampTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	using namespace MonitoringTestData;
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FServerStateRow::StaticStruct();
	AddState(Table, TEXT("Noisy_Start"), TEXT("noisy"), 0, nullptr, 0, EServerStatus::Healthy, 99.98f, 1.f, 10.f, 99.f)->NoisePercent = 50.f;
	FFixture F(Table);
	F.Monitoring->AdvanceForTest(100.f);
	const TArray<float> Uptime = F.Monitoring->GetHistory(TEXT("noisy"), EServerMetric::Uptime);
	const TArray<float> Response = F.Monitoring->GetHistory(TEXT("noisy"), EServerMetric::ResponseTime);
	bool bVaried = false;
	for (int32 Index = Uptime.Num() - 100; Index < Uptime.Num(); ++Index)
	{
		TestTrue(TEXT("Uptime <= 100"), Uptime[Index] <= 100.f);
		TestTrue(TEXT("Response >= 0"), Response[Index] >= 0.f);
		bVaried |= !FMath::IsNearlyEqual(Response[Index], 10.f, Tolerance);
	}
	TestTrue(TEXT("Noise is applied"), bVaried);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringUptimeNoiseHeadroomTest, "ArchDeadServer.Monitoring.UptimeNoiseScalesWithHeadroom", MonitoringSubsystemTests::Flags)
bool FMonitoringUptimeNoiseHeadroomTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	using namespace MonitoringTestData;
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FServerStateRow::StaticStruct();
	AddState(Table, TEXT("Steady_Start"), TEXT("steady"), 0, nullptr, 0, EServerStatus::Healthy, 99.98f, 1.f, 10.f, 99.f)->NoisePercent = 3.f;
	FFixture F(Table);
	F.Monitoring->AdvanceForTest(100.f);
	const TArray<float> Uptime = F.Monitoring->GetHistory(TEXT("steady"), EServerMetric::Uptime);
	// Uptime noise amplitude = (100 - 99.98) * 3% = 0.0006.
	constexpr float HeadroomTolerance = 0.001f;
	const float Lowest = 99.98f - 0.0006f - HeadroomTolerance;
	for (int32 Index = Uptime.Num() - 100; Index < Uptime.Num(); ++Index)
	{
		if (Uptime[Index] < Lowest || Uptime[Index] > 100.f)
		{
			AddError(FString::Printf(TEXT("Uptime sample %d = %f outside [%f, 100]"), Index, Uptime[Index], Lowest));
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringNullTableTest, "ArchDeadServer.Monitoring.NullTableNoServers", MonitoringSubsystemTests::Flags)
bool FMonitoringNullTableTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	AddExpectedMessage(TEXT("no valid server state table"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	FFixture F(nullptr);
	TestEqual(TEXT("No servers"), F.Monitoring->GetServers().Num(), 0);
	F.AddTag(TagA);
	F.Monitoring->AdvanceForTest(2.f);
	TestEqual(TEXT("Still no servers"), F.Monitoring->GetServers().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringInstantTransitionTest, "ArchDeadServer.Monitoring.InstantTransition", MonitoringSubsystemTests::Flags)
bool FMonitoringInstantTransitionTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringSubsystemTests;
	using namespace MonitoringTestData;
	UDataTable* Table = MakeTestTable();
	AddState(Table, TEXT("Db_Snap"), TEXT("db"), 2, TagDegrade, 15, EServerStatus::Down, 50.f, 100.f, 0.f, 10.f)->TransitionSeconds = 0.f;
	Table->FindRow<FServerStateRow>(TEXT("Db_Snap"), TEXT("Test"))->bResponseTimeout = true;
	FFixture F(Table);
	F.AddTag(TagDegrade);
	F.Monitoring->AdvanceForTest(0.1f);
	const FServerSnapshot Db = F.Get(TEXT("db"));
	TestEqual(TEXT("Exact uptime"), Db.Uptime, 50.f, Tolerance);
	TestEqual(TEXT("Exact error rate"), Db.ErrorRate, 100.f, Tolerance);
	TestEqual(TEXT("Exact health"), Db.Health, 10.f, Tolerance);
	TestTrue(TEXT("Timeout shows at once"), Db.bResponseTimeout);
	TestEqual(TEXT("Displayed status switches at once"), Db.Status, EServerStatus::Down);
	TestEqual(TEXT("Target status"), Db.TargetStatus, EServerStatus::Down);
	return true;
}

#endif
