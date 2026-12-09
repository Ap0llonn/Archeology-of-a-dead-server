#include "InvestigationStateSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "MailTypes.h"

DEFINE_LOG_CATEGORY_STATIC(LogInvestigation, Log, All);

UInvestigationStateSubsystem* UInvestigationStateSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UInvestigationStateSubsystem>() : nullptr;
}

void UInvestigationStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaSeconds)
	{
		const UGameInstance* GameInstance = GetGameInstance();
		const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
		if (World && !World->IsPaused())
		{
			TickDeliveries(DeltaSeconds * World->GetWorldSettings()->GetEffectiveTimeDilation());
		}
		return true;
	}));
}

void UInvestigationStateSubsystem::Deinitialize()
{
	FTSTicker::RemoveTicker(TickerHandle);
	TickerHandle.Reset();
	Super::Deinitialize();
}

bool UInvestigationStateSubsystem::AddTag(FGameplayTag Tag)
{
	if (!Tag.IsValid() || ReachedTags.HasTagExact(Tag))
	{
		return false;
	}
	ReachedTags.AddTag(Tag);
	const FGameplayTagContainer JustReached(Tag);
	for (const UDataTable* Table : MailTables)
	{
		ScheduleDelayedMail(Table, JustReached);
	}
	OnTagAddedNative.Broadcast(Tag);
	OnTagAdded.Broadcast(Tag);
	return true;
}

bool UInvestigationStateSubsystem::HasTag(FGameplayTag Tag) const
{
	return Tag.IsValid() && ReachedTags.HasTagExact(Tag);
}

FName UInvestigationStateSubsystem::MakeKey(FName ContentType, FName ContentId)
{
	return FName(*FString::Printf(TEXT("%s/%s"), *ContentType.ToString(), *ContentId.ToString()));
}

bool UInvestigationStateSubsystem::MarkContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId)
{
	if (ContentType.IsNone() || ContentId.IsNone())
	{
		return false;
	}
	bool bAlreadyRead = false;
	ReadContent.FindOrAdd(ComputerId).Keys.Add(MakeKey(ContentType, ContentId), &bAlreadyRead);
	if (bAlreadyRead)
	{
		return false;
	}
	OnContentReadNative.Broadcast(ContentType, ContentId, ComputerId);
	OnContentRead.Broadcast(ContentType, ContentId, ComputerId);
	return true;
}

bool UInvestigationStateSubsystem::IsContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId) const
{
	const FContentReadSet* Read = ReadContent.Find(ComputerId);
	return Read && Read->Keys.Contains(MakeKey(ContentType, ContentId));
}

bool UInvestigationStateSubsystem::IsContentReadAnywhere(FName ContentType, FName ContentId) const
{
	const FName Key = MakeKey(ContentType, ContentId);
	for (const TPair<FGameplayTag, FContentReadSet>& Pair : ReadContent)
	{
		if (Pair.Value.Keys.Contains(Key))
		{
			return true;
		}
	}
	return false;
}

void UInvestigationStateSubsystem::RegisterMailTable(const UDataTable* Table)
{
	if (!Table || Table->GetRowStruct() != FMailEntry::StaticStruct() || MailTables.Contains(Table))
	{
		return;
	}
	MailTables.Add(Table);
	ScheduleDelayedMail(Table, ReachedTags);
}

void UInvestigationStateSubsystem::ScheduleDelayedMail(const UDataTable* Table, const FGameplayTagContainer& Tags)
{
	Table->ForeachRow<FMailEntry>(TEXT("ScheduleDelayedMail"), [&](const FName& RowName, const FMailEntry& Entry)
	{
		if (Entry.IsDelayed() && Tags.HasTagExact(Entry.Availability.ArrivalTag) && !DeliveredMail.Contains(RowName)
			&& !PendingMail.ContainsByPredicate([&RowName](const FPendingMail& Pending) { return Pending.MailId == RowName; }))
		{
			PendingMail.Add({RowName, Entry.ArrivalDelay});
		}
	});
}

void UInvestigationStateSubsystem::TickDeliveries(float DeltaSeconds)
{
	if (PendingMail.IsEmpty())
	{
		return;
	}
	TArray<FPendingMail> Due;
	for (int32 Index = PendingMail.Num() - 1; Index >= 0; --Index)
	{
		FPendingMail& Pending = PendingMail[Index];
		Pending.SecondsLeft -= DeltaSeconds;
		if (Pending.SecondsLeft <= 0.0)
		{
			Due.Add(Pending);
			PendingMail.RemoveAt(Index);
		}
	}
	// Most overdue first keeps the scheduled order when one long frame covers several arrivals.
	Due.Sort([](const FPendingMail& A, const FPendingMail& B)
	{
		return A.SecondsLeft != B.SecondsLeft ? A.SecondsLeft < B.SecondsLeft : A.MailId.LexicalLess(B.MailId);
	});
	for (const FPendingMail& Pending : Due)
	{
		DeliverMail(Pending.MailId);
	}
}

bool UInvestigationStateSubsystem::DeliverMail(FName MailId)
{
	if (MailId.IsNone())
	{
		return false;
	}
	bool bAlreadyDelivered = false;
	DeliveredMail.Add(MailId, &bAlreadyDelivered);
	if (bAlreadyDelivered)
	{
		return false;
	}
	PendingMail.RemoveAll([&MailId](const FPendingMail& Pending) { return Pending.MailId == MailId; });
	OnMailDeliveredNative.Broadcast(MailId);
	OnMailDelivered.Broadcast(MailId);
	return true;
}

bool UInvestigationStateSubsystem::IsMailDelivered(FName MailId) const
{
	return DeliveredMail.Contains(MailId);
}

void UInvestigationStateSubsystem::ResetProgress()
{
	ReachedTags.Reset();
	ReadContent.Reset();
	DeliveredMail.Reset();
	PendingMail.Reset();
	OnResetNative.Broadcast();
}

static FAutoConsoleCommandWithWorldAndArgs GInvestigationAddTagCommand(
	TEXT("Investigation.AddTag"),
	TEXT("Reach an investigation tag, e.g. Investigation.AddTag Incident.Debug.TestMail"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const FGameplayTag Tag = Args.Num() > 0
			? FGameplayTag::RequestGameplayTag(FName(*Args[0]), /*ErrorIfNotFound*/ false)
			: FGameplayTag();
		UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(World);
		if (!Tag.IsValid() || !State)
		{
			UE_LOG(LogInvestigation, Warning, TEXT("Investigation.AddTag: unknown tag '%s' or no game instance."),
				Args.Num() > 0 ? *Args[0] : TEXT(""));
			return;
		}
		State->AddTag(Tag);
	}));
