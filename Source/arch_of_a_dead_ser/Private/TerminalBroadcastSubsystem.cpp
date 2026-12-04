#include "TerminalBroadcastSubsystem.h"

#include "Engine/World.h"
#include "InvestigationStateSubsystem.h"
#include "ShiftClockSubsystem.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogTerminalBroadcast, Log, All);

UTerminalBroadcastSubsystem* UTerminalBroadcastSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UTerminalBroadcastSubsystem>() : nullptr;
}

void UTerminalBroadcastSubsystem::Broadcast(const FTerminalBroadcast& InBroadcast)
{
	if (InBroadcast.Host.IsNone() || InBroadcast.Message.IsEmpty())
	{
		UE_LOG(LogTerminalBroadcast, Warning, TEXT("Broadcast ignored: it needs a host and a message."));
		return;
	}
	OnBroadcastNative.Broadcast(InBroadcast);
	OnBroadcast.Broadcast(InBroadcast);
}

void UTerminalBroadcastSubsystem::BroadcastAfterDelay(const FTerminalBroadcast& InBroadcast, float DelaySeconds)
{
	UWorld* World = GetWorld();
	if (!World || DelaySeconds <= 0.f)
	{
		Broadcast(InBroadcast);
		return;
	}
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle,
		FTimerDelegate::CreateWeakLambda(this, [this, InBroadcast]() { Broadcast(InBroadcast); }),
		DelaySeconds, /*bLoop*/ false);
}

void UTerminalBroadcastSubsystem::Schedule(const FScheduledTerminalBroadcast& Scheduled)
{
	const UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this);
	const int32 Now = Clock ? Clock->GetMinuteOfDay() : LastMinute;
	if (Now != INDEX_NONE && Scheduled.MinuteOfDay <= Now)
	{
		UE_LOG(LogTerminalBroadcast, Warning, TEXT("Scheduled broadcast for %s is not in the future; not queued."),
			*UShiftClockSubsystem::FormatMinuteOfDay(Scheduled.MinuteOfDay).ToString());
		return;
	}
	Pending.Add(Scheduled);
	Pending.StableSort([](const FScheduledTerminalBroadcast& A, const FScheduledTerminalBroadcast& B)
	{
		return A.MinuteOfDay < B.MinuteOfDay;
	});
}

void UTerminalBroadcastSubsystem::HandleMinute(int32 MinuteOfDay)
{
	LastMinute = MinuteOfDay;
	UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this);

	TArray<FScheduledTerminalBroadcast> Due;
	for (int32 Index = 0; Index < Pending.Num();)
	{
		if (Pending[Index].MinuteOfDay <= MinuteOfDay)
		{
			Due.Add(Pending[Index]);
			Pending.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}

	for (const FScheduledTerminalBroadcast& Item : Due)
	{
		const bool bAllowed = !Item.RequiredTag.IsValid() || (State && State->HasTag(Item.RequiredTag));
		if (!bAllowed)
		{
			continue;
		}
		Broadcast(Item.Broadcast);
		if (State && Item.TagOnSend.IsValid())
		{
			State->AddTag(Item.TagOnSend);
		}
	}
}

void UTerminalBroadcastSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UShiftClockSubsystem* Clock = Collection.InitializeDependency<UShiftClockSubsystem>())
	{
		MinuteHandle = Clock->OnMinuteChangedNative.AddUObject(this, &UTerminalBroadcastSubsystem::HandleMinute);
	}
}

void UTerminalBroadcastSubsystem::Deinitialize()
{
	if (UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this))
	{
		Clock->OnMinuteChangedNative.Remove(MinuteHandle);
	}
	Super::Deinitialize();
}

bool UTerminalBroadcastSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
