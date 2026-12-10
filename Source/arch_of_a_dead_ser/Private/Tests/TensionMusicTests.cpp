#include "TensionMusicSubsystem.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTensionMusicCurveTest, "ArchDeadServer.TensionMusic.Curve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTensionMusicCurveTest::RunTest(const FString& Parameters)
{
	using T = UTensionMusicSubsystem;
	TestEqual(TEXT("Silent during the shift"), T::ComputeVolume(500.f), 0.f);
	TestEqual(TEXT("Silent while the clock waits at 09:45"), T::ComputeVolume(585.f), 0.f);
	TestTrue(TEXT("Heard just after 09:45"), T::ComputeVolume(585.1f) >= T::StartVolume);
	TestTrue(TEXT("Loudest just before 10:00"), T::ComputeVolume(599.9f) > T::MaxVolume * 0.98f);
	TestEqual(TEXT("Silent from 10:00"), T::ComputeVolume(600.f), 0.f);
	for (float Minute = 585.5f; Minute < 600.f; Minute += 0.5f)
	{
		TestTrue(TEXT("Never drops before 10:00"), T::ComputeVolume(Minute) > T::ComputeVolume(Minute - 0.5f));
		TestTrue(TEXT("Opens up before 10:00"), T::ComputeCutoff(Minute) > T::ComputeCutoff(Minute - 0.5f));
	}
	TestTrue(TEXT("Muffled at the start"), FMath::IsNearlyEqual(T::ComputeCutoff(585.01f), T::StartCutoff, 5.f));
	TestTrue(TEXT("Open at the end"), T::ComputeCutoff(599.99f) > T::EndCutoff * 0.98f);
	return true;
}

#endif
