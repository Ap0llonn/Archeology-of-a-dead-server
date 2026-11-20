#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InvestigationStateSubsystem.generated.h"

USTRUCT()
struct FMailReadSet
{
	GENERATED_BODY()

	UPROPERTY()
	TSet<FName> MailIds;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInvestigationTagAdded, FGameplayTag, Tag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FInvestigationMailRead, FGameplayTag, ComputerId, FName, MailId);
DECLARE_MULTICAST_DELEGATE_OneParam(FInvestigationTagAddedNative, FGameplayTag);
DECLARE_MULTICAST_DELEGATE_TwoParams(FInvestigationMailReadNative, FGameplayTag, FName);

/** Game-wide investigation progress: story tags reached and mail read per computer. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UInvestigationStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UInvestigationStateSubsystem* Get(const UObject* WorldContextObject);

	/** Returns true only when the tag was newly reached. */
	UFUNCTION(BlueprintCallable, Category = "Investigation")
	bool AddTag(FGameplayTag Tag);

	UFUNCTION(BlueprintPure, Category = "Investigation")
	bool HasTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintPure, Category = "Investigation")
	const FGameplayTagContainer& GetTags() const { return ReachedTags; }

	/** Returns true only on the first read of this mail on this computer. */
	UFUNCTION(BlueprintCallable, Category = "Investigation|Mail")
	bool MarkMailRead(FGameplayTag ComputerId, FName MailId);

	UFUNCTION(BlueprintPure, Category = "Investigation|Mail")
	bool IsMailRead(FGameplayTag ComputerId, FName MailId) const;

	UPROPERTY(BlueprintAssignable, Category = "Investigation")
	FInvestigationTagAdded OnTagAdded;

	UPROPERTY(BlueprintAssignable, Category = "Investigation|Mail")
	FInvestigationMailRead OnMailRead;

	/** Native mirrors of the events above, for C++ listeners. */
	FInvestigationTagAddedNative OnTagAddedNative;
	FInvestigationMailReadNative OnMailReadNative;

private:
	UPROPERTY()
	FGameplayTagContainer ReachedTags;

	UPROPERTY()
	TMap<FGameplayTag, FMailReadSet> ReadMail;
};
