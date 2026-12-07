#include "PowerInstabilitySubsystem.h"
#include "ShiftClockSubsystem.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace PowerInstabilityTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPowerInstabilityWindowTest, "ArchDeadServer.PowerInstability.Window", PowerInstabilityTests::Flags)
bool FPowerInstabilityWindowTest::RunTest(const FString& Parameters)
{
	auto At = [](float Minutes) { return UPowerInstabilitySubsystem::ComputeInstability(Minutes); };
	TestEqual(TEXT("Steady at 07:34"), At(454.f), 0.f);
	TestEqual(TEXT("Steady at 09:50 sharp"), At(590.f), 0.f);
	TestEqual(TEXT("Halfway at 09:55"), At(595.f), 0.5f);
	TestTrue(TEXT("Nearly full just before 10:00"), At(599.9f) > 0.98f);
	TestEqual(TEXT("Steady again at 10:00"), At(600.f), 0.f);

	UShiftClockSubsystem* Clock = NewObject<UShiftClockSubsystem>();
	Clock->SetSecondsPerGameMinute(10.f);
	Clock->SetMinuteOfDay(595);
	Clock->Advance(5.f);
	TestEqual(TEXT("Clock counts part minutes"), Clock->GetPreciseMinuteOfDay(), 595.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPowerInstabilityTickVolumeTest, "ArchDeadServer.PowerInstability.TickVolume", PowerInstabilityTests::Flags)
bool FPowerInstabilityTickVolumeTest::RunTest(const FString& Parameters)
{
	auto At = [](float Minutes) { return UPowerInstabilitySubsystem::ComputeTickVolumeScale(Minutes); };
	TestEqual(TEXT("Very soft at the start"), At(UShiftClockSubsystem::DefaultStartMinuteOfDay), UPowerInstabilitySubsystem::StartTickVolumeScale);
	TestEqual(TEXT("Normal at 09:50"), At(590.f), 1.f);
	TestTrue(TEXT("Loudest just before 10:00"), At(599.9f) > 2.9f);
	TestEqual(TEXT("Normal at 10:00"), At(600.f), 1.f);
	for (int32 Minute = 455; Minute < 600; ++Minute)
	{
		TestTrue(TEXT("Never drops before 10:00"), At(Minute) > At(Minute - 1));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPowerInstabilityEscalatesTest, "ArchDeadServer.PowerInstability.Escalates", PowerInstabilityTests::Flags)
bool FPowerInstabilityEscalatesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Steady without instability"), UPowerInstabilitySubsystem::ComputeLightLevel(0.f, 12.3f, 4.f), 1.f);

	float PreviousMean = 1.f;
	for (const float Instability : { 0.05f, 0.35f, 0.7f, 1.f })
	{
		double Sum = 0.0;
		int32 Drops = 0;
		bool bLow = false;
		constexpr int32 Frames = 60 * 600;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			const float Level = UPowerInstabilitySubsystem::ComputeLightLevel(Instability, Frame / 60.f, 37.f);
			TestTrue(TEXT("Level in range"), Level >= 0.f && Level <= 1.f);
			Sum += Level;
			Drops += !bLow && Level < 1.f;
			bLow = Level < 1.f;
		}
		const float Mean = Sum / Frames;
		AddInfo(FString::Printf(TEXT("Instability %.2f: mean level %.2f, %.2f drops/s"), Instability, Mean, Drops / 600.f));
		TestTrue(TEXT("Darker as it gets worse"), Mean < PreviousMean - 0.02f);
		TestTrue(TEXT("Under three flashes a second on average"), Drops / 600.f < 3.f);
		PreviousMean = Mean;
	}
	return true;
}

#endif
