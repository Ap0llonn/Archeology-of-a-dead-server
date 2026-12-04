#include "ShiftClockSubsystem.h"

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InvestigationStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogShiftClock, Log, All);

namespace ShiftClock
{
	constexpr int32 MinutesPerDay = 24 * 60;
}

UShiftClockSubsystem* UShiftClockSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UShiftClockSubsystem>() : nullptr;
}

FText UShiftClockSubsystem::FormatMinuteOfDay(int32 MinuteOfDay)
{
	const int32 Wrapped = ((MinuteOfDay % ShiftClock::MinutesPerDay) + ShiftClock::MinutesPerDay) % ShiftClock::MinutesPerDay;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Wrapped / 60, Wrapped % 60));
}

void UShiftClockSubsystem::SetMinuteOfDay(int32 NewMinuteOfDay)
{
	SecondsIntoMinute = 0.f;
	MoveTo(FMath::Clamp(NewMinuteOfDay, 0, ShiftClock::MinutesPerDay - 1));
}

void UShiftClockSubsystem::SetSecondsPerGameMinute(float Seconds)
{
	SecondsPerGameMinute = FMath::Max(Seconds, 0.01f);
}

void UShiftClockSubsystem::HoldAt(int32 MinuteOfDay, FGameplayTag ReleaseTag)
{
	const UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this);
	if (State && State->HasTag(ReleaseTag))
	{
		return;
	}
	HoldMinute = MinuteOfDay;
	HoldReleaseTag = ReleaseTag;
}

void UShiftClockSubsystem::ClearHold()
{
	HoldMinute = INDEX_NONE;
	HoldReleaseTag = FGameplayTag();
}

void UShiftClockSubsystem::Advance(float RealSeconds)
{
	if (bPaused || RealSeconds <= 0.f)
	{
		return;
	}
	SecondsIntoMinute += RealSeconds;
	const int32 WholeMinutes = FMath::FloorToInt32(SecondsIntoMinute / SecondsPerGameMinute);
	SecondsIntoMinute -= WholeMinutes * SecondsPerGameMinute;

	int32 Target = FMath::Min(CurrentMinute + WholeMinutes, ShiftClock::MinutesPerDay - 1);
	if (HasHold() && CurrentMinute <= HoldMinute && Target >= HoldMinute)
	{
		Target = HoldMinute;
		SecondsIntoMinute = 0.f;
	}
	MoveTo(Target);
}

void UShiftClockSubsystem::MoveTo(int32 NewMinuteOfDay)
{
	const int32 Before = CurrentMinute;
	CurrentMinute = NewMinuteOfDay;
	if (NewMinuteOfDay < Before)
	{
		// Going back: announce only the new minute.
		OnMinuteChangedNative.Broadcast(NewMinuteOfDay);
		OnMinuteChanged.Broadcast(NewMinuteOfDay);
		return;
	}
	for (int32 Minute = Before + 1; Minute <= NewMinuteOfDay; ++Minute)
	{
		OnMinuteChangedNative.Broadcast(Minute);
		OnMinuteChanged.Broadcast(Minute);
	}
}

void UShiftClockSubsystem::HandleTagAdded(FGameplayTag Tag)
{
	if (HasHold() && Tag == HoldReleaseTag)
	{
		ClearHold();
	}
}

void UShiftClockSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
	{
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &UShiftClockSubsystem::HandleTagAdded);
	}
}

void UShiftClockSubsystem::Deinitialize()
{
	if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
	{
		State->OnTagAddedNative.Remove(TagAddedHandle);
	}
	Super::Deinitialize();
}

void UShiftClockSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Advance(DeltaTime);
}

TStatId UShiftClockSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UShiftClockSubsystem, STATGROUP_Tickables);
}

bool UShiftClockSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

static FAutoConsoleCommandWithWorldAndArgs GShiftClockSetCommand(
	TEXT("Clock.Set"),
	TEXT("Set the in-world clock, e.g. Clock.Set 09:55"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		FString Hours, Minutes;
		UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(World);
		if (!Clock || Args.Num() == 0 || !Args[0].Split(TEXT(":"), &Hours, &Minutes))
		{
			UE_LOG(LogShiftClock, Warning, TEXT("Clock.Set: expected HH:MM in a game world."));
			return;
		}
		Clock->SetMinuteOfDay(FCString::Atoi(*Hours) * 60 + FCString::Atoi(*Minutes));
	}));

static FAutoConsoleCommandWithWorldAndArgs GShiftClockSpeedCommand(
	TEXT("Clock.Speed"),
	TEXT("Real seconds per in-world minute, e.g. Clock.Speed 1"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(World);
		if (!Clock || Args.Num() == 0)
		{
			UE_LOG(LogShiftClock, Warning, TEXT("Clock.Speed: expected a number in a game world."));
			return;
		}
		Clock->SetSecondsPerGameMinute(FCString::Atof(*Args[0]));
	}));
