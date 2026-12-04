#include "ShiftClockSubsystem.h"
#include "TerminalBroadcastSubsystem.h"
#include "TerminalSession.h"

#include "GameplayTagContainer.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace ShiftClockTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	constexpr int32 At(int32 Hours, int32 Minutes) { return Hours * 60 + Minutes; }

	FTerminalBroadcast Message(FName Host, const TCHAR* Text)
	{
		FTerminalBroadcast Broadcast;
		Broadcast.Host = Host;
		Broadcast.Sender = TEXT("patch-agent");
		Broadcast.Message = Text;
		return Broadcast;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShiftClockFormatTest, "ArchDeadServer.ShiftClock.Format", ShiftClockTests::Flags)
bool FShiftClockFormatTest::RunTest(const FString& Parameters)
{
	using namespace ShiftClockTests;
	TestEqual(TEXT("Morning"), UShiftClockSubsystem::FormatMinuteOfDay(At(7, 34)).ToString(), FString(TEXT("07:34")));
	TestEqual(TEXT("Deadline"), UShiftClockSubsystem::FormatMinuteOfDay(At(10, 0)).ToString(), FString(TEXT("10:00")));
	TestEqual(TEXT("Wraps past midnight"), UShiftClockSubsystem::FormatMinuteOfDay(At(24, 5)).ToString(), FString(TEXT("00:05")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShiftClockAdvanceTest, "ArchDeadServer.ShiftClock.Advance", ShiftClockTests::Flags)
bool FShiftClockAdvanceTest::RunTest(const FString& Parameters)
{
	using namespace ShiftClockTests;
	UShiftClockSubsystem* Clock = NewObject<UShiftClockSubsystem>();
	TArray<int32> Announced;
	Clock->OnMinuteChangedNative.AddLambda([&Announced](int32 Minute) { Announced.Add(Minute); });

	TestEqual(TEXT("Starts at 07:34"), Clock->GetMinuteOfDay(), At(7, 34));
	Clock->SetSecondsPerGameMinute(10.f);
	Clock->Advance(9.f);
	TestEqual(TEXT("Under a minute: no change"), Announced.Num(), 0);
	Clock->Advance(1.f);
	TestEqual(TEXT("One minute passed"), Clock->GetMinuteOfDay(), At(7, 35));
	Clock->Advance(30.f);
	TestTrue(TEXT("Every minute crossed is announced"), Announced == TArray<int32>{ At(7, 35), At(7, 36), At(7, 37), At(7, 38) });

	Clock->SetPaused(true);
	Clock->Advance(100.f);
	TestEqual(TEXT("Paused clock stays"), Clock->GetMinuteOfDay(), At(7, 38));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShiftClockHoldTest, "ArchDeadServer.ShiftClock.Hold", ShiftClockTests::Flags)
bool FShiftClockHoldTest::RunTest(const FString& Parameters)
{
	using namespace ShiftClockTests;
	UShiftClockSubsystem* Clock = NewObject<UShiftClockSubsystem>();
	Clock->SetSecondsPerGameMinute(1.f);
	Clock->SetMinuteOfDay(At(9, 40));
	Clock->HoldAt(At(9, 45), FGameplayTag::RequestGameplayTag(TEXT("Incident.Debug.TestMail")));

	Clock->Advance(60.f);
	TestEqual(TEXT("Held at 09:45"), Clock->GetMinuteOfDay(), At(9, 45));
	Clock->ClearHold();
	Clock->Advance(15.f);
	TestEqual(TEXT("Runs again once released"), Clock->GetMinuteOfDay(), At(10, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalScheduledBroadcastTest, "ArchDeadServer.Terminal.ScheduledBroadcast", ShiftClockTests::Flags)
bool FTerminalScheduledBroadcastTest::RunTest(const FString& Parameters)
{
	using namespace ShiftClockTests;
	UTerminalBroadcastSubsystem* Broadcasts = NewObject<UTerminalBroadcastSubsystem>();
	TArray<FString> Sent;
	Broadcasts->OnBroadcastNative.AddLambda([&Sent](const FTerminalBroadcast& B) { Sent.Add(B.Message); });

	FScheduledTerminalBroadcast T15;
	T15.Broadcast = Message(TEXT("legacy01"), TEXT("Reboot in 15 minutes."));
	T15.MinuteOfDay = At(9, 45);
	FScheduledTerminalBroadcast T60 = T15;
	T60.Broadcast.Message = TEXT("Reboot in 60 minutes.");
	T60.MinuteOfDay = At(9, 0);
	FScheduledTerminalBroadcast Gated = T15;
	Gated.Broadcast.Message = TEXT("Needs a tag.");
	Gated.RequiredTag = FGameplayTag::RequestGameplayTag(TEXT("Incident.Test.Unrelated"));
	Broadcasts->Schedule(T15);
	Broadcasts->Schedule(T60);
	Broadcasts->Schedule(Gated);

	Broadcasts->HandleMinute(At(8, 59));
	TestEqual(TEXT("Nothing due yet"), Sent.Num(), 0);
	Broadcasts->HandleMinute(At(9, 50));
	TestTrue(TEXT("Due broadcasts sent in time order"), Sent == TArray<FString>{ TEXT("Reboot in 60 minutes."), TEXT("Reboot in 15 minutes.") });
	TestEqual(TEXT("Gated broadcast dropped, queue empty"), Broadcasts->GetScheduledCount(), 0);

	AddExpectedError(TEXT("not in the future"), EAutomationExpectedErrorFlags::Contains, 1);
	Broadcasts->Schedule(T60);
	TestEqual(TEXT("Past minute not queued"), Broadcasts->GetScheduledCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalBroadcastKeepsInputTest, "ArchDeadServer.Terminal.BroadcastKeepsInput", ShiftClockTests::Flags)
bool FTerminalBroadcastKeepsInputTest::RunTest(const FString& Parameters)
{
	using namespace ShiftClockTests;
	UTerminalBroadcastSubsystem* Broadcasts = NewObject<UTerminalBroadcastSubsystem>();
	UTerminalSession* Session = NewObject<UTerminalSession>();
	Session->Connect(TEXT("legacy01"));
	Session->ListenTo(Broadcasts);
	int32 Changes = 0;
	Session->OnChangedNative.AddLambda([&Changes]() { ++Changes; });

	Session->SetPendingInput(TEXT("ps au"));
	Broadcasts->Broadcast(Message(TEXT("legacy01"), TEXT("Policy SEC-12 enforced.\nReboot rescheduled: 10:00.")));
	TestEqual(TEXT("Typed text kept"), Session->GetPendingInput(), FString(TEXT("ps au")));
	TestTrue(TEXT("Broadcast drawn like wall"), Session->GetLines() == TArray<FString>{
		TEXT(""), TEXT("Broadcast message from patch-agent@legacy01:"),
		TEXT("Policy SEC-12 enforced."), TEXT("Reboot rescheduled: 10:00."), TEXT("") });

	Broadcasts->Broadcast(Message(TEXT("inv-new01"), TEXT("Other host.")));
	TestEqual(TEXT("Other hosts ignored"), Session->GetLines().Num(), 5);
	TestEqual(TEXT("Changes notified for input and broadcast"), Changes, 2);

	Session->SetPendingInput(TEXT("ps aux"));
	TestEqual(TEXT("Submit returns the command"), Session->SubmitInput(), FString(TEXT("ps aux")));
	TestEqual(TEXT("Command echoed"), Session->GetLines().Last(), FString(TEXT("$ ps aux")));
	TestTrue(TEXT("Input cleared"), Session->GetPendingInput().IsEmpty());

	Session->Disconnect();
	Broadcasts->Broadcast(Message(TEXT("legacy01"), TEXT("After disconnect.")));
	TestEqual(TEXT("Disconnected session hears nothing"), Session->GetLines().Num(), 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerminalLineCapTest, "ArchDeadServer.Terminal.LineCap", ShiftClockTests::Flags)
bool FTerminalLineCapTest::RunTest(const FString& Parameters)
{
	UTerminalSession* Session = NewObject<UTerminalSession>();
	Session->MaxLines = 3;
	Session->AppendOutput(TEXT("1\n2\n3\n4"));
	TestTrue(TEXT("Oldest lines dropped"), Session->GetLines() == TArray<FString>{ TEXT("2"), TEXT("3"), TEXT("4") });
	return true;
}

#endif
