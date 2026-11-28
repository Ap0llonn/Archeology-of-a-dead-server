#include "InvestigationStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogInvestigation, Log, All);

UInvestigationStateSubsystem* UInvestigationStateSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UInvestigationStateSubsystem>() : nullptr;
}

bool UInvestigationStateSubsystem::AddTag(FGameplayTag Tag)
{
	if (!Tag.IsValid() || ReachedTags.HasTagExact(Tag))
	{
		return false;
	}
	ReachedTags.AddTag(Tag);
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
