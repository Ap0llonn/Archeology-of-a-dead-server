#include "MonitoringStates.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MonitoringTestData.h"

namespace MonitoringStatesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringResolveStartTest, "ArchDeadServer.Monitoring.ResolveStartStates", MonitoringStatesTests::Flags)
bool FMonitoringResolveStartTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringTestData;
	const TArray<FServerStateSelection> Result = MonitoringStates::ResolveActiveStates(MakeTestTable(), FGameplayTagContainer());
	TestEqual(TEXT("Servers"), Servers(Result), TArray<FName>{TEXT("web"), TEXT("db")});
	TestEqual(TEXT("Rows"), Rows(Result), TArray<FName>{TEXT("Web_Start"), TEXT("Db_Start")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringResolveHighestOrderTest, "ArchDeadServer.Monitoring.ResolveHighestOrderWins", MonitoringStatesTests::Flags)
bool FMonitoringResolveHighestOrderTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringTestData;
	UDataTable* Table = MakeTestTable();
	TestEqual(TEXT("A and B"), Rows(MonitoringStates::ResolveActiveStates(Table,
		Reached({TEXT("Incident.Test.Monitoring.A"), TEXT("Incident.Test.Monitoring.B")}))),
		TArray<FName>{TEXT("Late_On"), TEXT("Web_Start"), TEXT("Db_Gone")});
	TestEqual(TEXT("A only"), Rows(MonitoringStates::ResolveActiveStates(Table, Reached({TEXT("Incident.Test.Monitoring.A")}))),
		TArray<FName>{TEXT("Web_Start"), TEXT("Db_Bad")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringResolveGatedServerTest, "ArchDeadServer.Monitoring.ResolveGatedServerAppears", MonitoringStatesTests::Flags)
bool FMonitoringResolveGatedServerTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringTestData;
	const TArray<FServerStateSelection> Result = MonitoringStates::ResolveActiveStates(MakeTestTable(),
		Reached({TEXT("Incident.Test.Monitoring.B")}));
	TestEqual(TEXT("Gated server sorts by its own CardOrder"), Servers(Result), TArray<FName>{TEXT("late"), TEXT("web"), TEXT("db")});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringResolveTieTest, "ArchDeadServer.Monitoring.ResolveTieLowerRowName", MonitoringStatesTests::Flags)
bool FMonitoringResolveTieTest::RunTest(const FString& Parameters)
{
	using namespace MonitoringTestData;
	UDataTable* Table = MakeTestTable();
	AddState(Table, TEXT("Db_Alt"), TEXT("db"), 2, TEXT("Incident.Test.Monitoring.A"), 10, EServerStatus::Degraded, 98.f, 10.f, 1000.f, 50.f);
	AddExpectedMessage(TEXT("tied at StateOrder"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const TArray<FServerStateSelection> Result = MonitoringStates::ResolveActiveStates(Table, Reached({TEXT("Incident.Test.Monitoring.A")}));
	TestEqual(TEXT("Lower row name wins the tie"), Rows(Result), TArray<FName>{TEXT("Web_Start"), TEXT("Db_Alt")});
	return true;
}

#endif
