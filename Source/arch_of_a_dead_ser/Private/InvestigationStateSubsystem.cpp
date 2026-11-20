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

bool UInvestigationStateSubsystem::MarkMailRead(FGameplayTag ComputerId, FName MailId)
{
	if (!ComputerId.IsValid() || MailId.IsNone())
	{
		return false;
	}
	bool bAlreadyRead = false;
	ReadMail.FindOrAdd(ComputerId).MailIds.Add(MailId, &bAlreadyRead);
	if (bAlreadyRead)
	{
		return false;
	}
	OnMailReadNative.Broadcast(ComputerId, MailId);
	OnMailRead.Broadcast(ComputerId, MailId);
	return true;
}

bool UInvestigationStateSubsystem::IsMailRead(FGameplayTag ComputerId, FName MailId) const
{
	const FMailReadSet* Read = ReadMail.Find(ComputerId);
	return Read && Read->MailIds.Contains(MailId);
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
