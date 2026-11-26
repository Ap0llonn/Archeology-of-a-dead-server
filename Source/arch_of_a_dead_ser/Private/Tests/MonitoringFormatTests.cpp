#include "MonitoringLibrary.h"
#include "MonitoringSparkline.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MonitoringFormatTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	const float NaN = std::numeric_limits<float>::quiet_NaN();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringFormatMetricsTest, "ArchDeadServer.Monitoring.FormatMetrics", MonitoringFormatTests::Flags)
bool FMonitoringFormatMetricsTest::RunTest(const FString& Parameters)
{
	FServerSnapshot S;
	S.bHasData = true;
	S.Uptime = 99.98f;
	S.ErrorRate = 12.4f;
	S.ResponseTimeMs = 1840.f;
	S.Health = 41.f;
	TestEqual(TEXT("uptime"), UMonitoringLibrary::FormatMetric(S, EServerMetric::Uptime).ToString(), FString(TEXT("99.98%")));
	TestEqual(TEXT("error"), UMonitoringLibrary::FormatMetric(S, EServerMetric::ErrorRate).ToString(), FString(TEXT("12.4%")));
	TestEqual(TEXT("response"), UMonitoringLibrary::FormatMetric(S, EServerMetric::ResponseTime).ToString(), FString(TEXT("1840 ms")));
	TestEqual(TEXT("health"), UMonitoringLibrary::FormatMetric(S, EServerMetric::Health).ToString(), FString(TEXT("41")));

	S.bResponseTimeout = true;
	TestEqual(TEXT("timeout flag"), UMonitoringLibrary::FormatMetric(S, EServerMetric::ResponseTime).ToString(), FString(TEXT("timeout")));

	FServerSnapshot None;
	None.bHasData = false;
	TestEqual(TEXT("no uptime"), UMonitoringLibrary::FormatMetric(None, EServerMetric::Uptime).ToString(), FString(TEXT("no data")));
	TestEqual(TEXT("no error"), UMonitoringLibrary::FormatMetric(None, EServerMetric::ErrorRate).ToString(), FString(TEXT("no data")));
	TestEqual(TEXT("no response"), UMonitoringLibrary::FormatMetric(None, EServerMetric::ResponseTime).ToString(), FString(TEXT("timeout")));
	TestEqual(TEXT("no health"), UMonitoringLibrary::FormatMetric(None, EServerMetric::Health).ToString(), FString(TEXT("?")));

	TestEqual(TEXT("label"), UMonitoringLibrary::StatusLabel(EServerStatus::Unreachable).ToString(), FString(TEXT("Unreachable")));
	TestEqual(TEXT("color"), UMonitoringLibrary::StatusColor(EServerStatus::Healthy), FLinearColor(0.24f, 0.81f, 0.56f, 1.f));
	TestEqual(TEXT("severity"), UMonitoringLibrary::SeverityColor(EMonitoringAlertSeverity::Critical), UMonitoringLibrary::StatusColor(EServerStatus::Down));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringFormatTallyTest, "ArchDeadServer.Monitoring.FormatTally", MonitoringFormatTests::Flags)
bool FMonitoringFormatTallyTest::RunTest(const FString& Parameters)
{
	auto Make = [](int32 H, int32 Dg, int32 Dn, int32 U)
	{
		FMonitoringGlobalSnapshot G;
		G.HealthyCount = H;
		G.DegradedCount = Dg;
		G.DownCount = Dn;
		G.UnreachableCount = U;
		return G;
	};
	TestEqual(TEXT("mixed"), UMonitoringLibrary::FormatTally(Make(28, 1, 0, 1)).ToString(), FString(TEXT("28 healthy \u00B7 1 degraded \u00B7 1 unreachable")));
	TestEqual(TEXT("all healthy"), UMonitoringLibrary::FormatTally(Make(3, 0, 0, 0)).ToString(), FString(TEXT("3 healthy")));
	TestEqual(TEXT("none healthy"), UMonitoringLibrary::FormatTally(Make(0, 0, 1, 2)).ToString(), FString(TEXT("0 healthy \u00B7 1 down \u00B7 2 unreachable")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringFormatGlobalMetricTest, "ArchDeadServer.Monitoring.FormatGlobalMetric", MonitoringFormatTests::Flags)
bool FMonitoringFormatGlobalMetricTest::RunTest(const FString& Parameters)
{
	FMonitoringGlobalSnapshot G;
	G.bHasData = true;
	G.Uptime = 99.7f;
	G.ErrorRate = 1.26f;
	G.ResponseTimeMs = 140.4f;
	G.Health = 88.f;
	TestEqual(TEXT("uptime"), UMonitoringLibrary::FormatGlobalMetric(G, EServerMetric::Uptime).ToString(), FString(TEXT("99.70%")));
	TestEqual(TEXT("response"), UMonitoringLibrary::FormatGlobalMetric(G, EServerMetric::ResponseTime).ToString(), FString(TEXT("140 ms")));
	TestEqual(TEXT("error rate"), UMonitoringLibrary::FormatGlobalMetric(G, EServerMetric::ErrorRate).ToString(), FString(TEXT("1.3%")));
	TestEqual(TEXT("health"), UMonitoringLibrary::FormatGlobalMetric(G, EServerMetric::Health).ToString(), FString(TEXT("88")));

	FMonitoringGlobalSnapshot None;
	None.bHasData = false;
	for (EServerMetric M : {EServerMetric::Uptime, EServerMetric::ErrorRate, EServerMetric::ResponseTime, EServerMetric::Health})
	{
		TestEqual(TEXT("no data"), UMonitoringLibrary::FormatGlobalMetric(None, M).ToString(), FString(TEXT("no data")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringSparklineRightAlignedTest, "ArchDeadServer.Monitoring.SparklineRightAligned", MonitoringFormatTests::Flags)
bool FMonitoringSparklineRightAlignedTest::RunTest(const FString& Parameters)
{
	const MonitoringSparkline::FSparklinePaths P = MonitoringSparkline::ComputePaths({1.f, 2.f, 3.f}, 5, FVector2D(400, 100), 5.f);
	if (!TestEqual(TEXT("one solid run"), P.Solid.Num(), 1) || !TestEqual(TEXT("3 points"), P.Solid[0].Num(), 3))
	{
		return false;
	}
	TestEqual(TEXT("x0"), P.Solid[0][0].X, 200.0);
	TestEqual(TEXT("x1"), P.Solid[0][1].X, 300.0);
	TestEqual(TEXT("x2"), P.Solid[0][2].X, 400.0);
	TestTrue(TEXT("higher is up"), P.Solid[0][2].Y < P.Solid[0][0].Y);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringSparklineNaNGapTest, "ArchDeadServer.Monitoring.SparklineNaNGapDashed", MonitoringFormatTests::Flags)
bool FMonitoringSparklineNaNGapTest::RunTest(const FString& Parameters)
{
	const float NaN = MonitoringFormatTests::NaN;
	const MonitoringSparkline::FSparklinePaths P = MonitoringSparkline::ComputePaths({1.f, 2.f, NaN, NaN}, 4, FVector2D(300, 100), 5.f);
	if (!TestEqual(TEXT("one solid"), P.Solid.Num(), 1) || !TestEqual(TEXT("one dashed"), P.Dashed.Num(), 1))
	{
		return false;
	}
	TestEqual(TEXT("solid points"), P.Solid[0].Num(), 2);
	if (TestEqual(TEXT("dashed points"), P.Dashed[0].Num(), 2))
	{
		TestEqual(TEXT("dashed y start"), P.Dashed[0][0].Y, P.Solid[0][1].Y);
		TestEqual(TEXT("dashed y end"), P.Dashed[0][1].Y, P.Solid[0][1].Y);
		TestEqual(TEXT("dashed ends at right"), P.Dashed[0][1].X, 300.0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringSparklineDegenerateTest, "ArchDeadServer.Monitoring.SparklineDegenerateHistory", MonitoringFormatTests::Flags)
bool FMonitoringSparklineDegenerateTest::RunTest(const FString& Parameters)
{
	const float NaN = MonitoringFormatTests::NaN;
	const FVector2D Size(300, 100);
	MonitoringSparkline::FSparklinePaths P = MonitoringSparkline::ComputePaths({}, 10, Size, 5.f);
	TestEqual(TEXT("empty solid"), P.Solid.Num(), 0);
	TestEqual(TEXT("empty dashed"), P.Dashed.Num(), 0);

	P = MonitoringSparkline::ComputePaths({NaN, NaN, NaN}, 10, Size, 5.f);
	TestEqual(TEXT("nan solid"), P.Solid.Num(), 0);
	TestEqual(TEXT("nan dashed"), P.Dashed.Num(), 0);

	P = MonitoringSparkline::ComputePaths({7.f}, 10, Size, 5.f);
	if (TestEqual(TEXT("single solid"), P.Solid.Num(), 1))
	{
		TestEqual(TEXT("single point"), P.Solid[0].Num(), 1);
	}

	P = MonitoringSparkline::ComputePaths({3.f, 3.f, 3.f}, 10, Size, 5.f);
	if (TestEqual(TEXT("flat solid"), P.Solid.Num(), 1) && TestEqual(TEXT("flat points"), P.Solid[0].Num(), 3))
	{
		const double Y = P.Solid[0][0].Y;
		TestTrue(TEXT("finite"), FMath::IsFinite(Y));
		TestEqual(TEXT("same y 1"), P.Solid[0][1].Y, Y);
		TestEqual(TEXT("same y 2"), P.Solid[0][2].Y, Y);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMonitoringSparklinePaddingTest, "ArchDeadServer.Monitoring.SparklineVerticalPadding", MonitoringFormatTests::Flags)
bool FMonitoringSparklinePaddingTest::RunTest(const FString& Parameters)
{
	// Flat series sits at the minimum: it must stay 1.5 px above the bottom edge.
	MonitoringSparkline::FSparklinePaths P = MonitoringSparkline::ComputePaths({3.f, 3.f}, 2, FVector2D(100, 24), 5.f);
	if (TestEqual(TEXT("flat solid"), P.Solid.Num(), 1) && TestEqual(TEXT("flat points"), P.Solid[0].Num(), 2))
	{
		TestEqual(TEXT("flat y padded from bottom"), P.Solid[0][0].Y, 22.5);
	}

	// Full range maps into [1.5, Size.Y - 1.5].
	P = MonitoringSparkline::ComputePaths({0.f, 10.f}, 2, FVector2D(100, 24), 5.f);
	if (TestEqual(TEXT("range solid"), P.Solid.Num(), 1) && TestEqual(TEXT("range points"), P.Solid[0].Num(), 2))
	{
		TestEqual(TEXT("min y"), P.Solid[0][0].Y, 22.5);
		TestEqual(TEXT("max y"), P.Solid[0][1].Y, 1.5);
	}

	// Tiny height: padding never inverts the mapping and stays inside the box.
	P = MonitoringSparkline::ComputePaths({0.f, 10.f}, 2, FVector2D(100, 2), 5.f);
	if (TestEqual(TEXT("tiny solid"), P.Solid.Num(), 1) && TestEqual(TEXT("tiny points"), P.Solid[0].Num(), 2))
	{
		TestTrue(TEXT("tiny min in box"), P.Solid[0][0].Y >= 0.0 && P.Solid[0][0].Y <= 2.0);
		TestTrue(TEXT("tiny max in box"), P.Solid[0][1].Y >= 0.0 && P.Solid[0][1].Y <= 2.0);
		TestTrue(TEXT("tiny not inverted"), P.Solid[0][1].Y <= P.Solid[0][0].Y);
	}
	return true;
}

#endif
