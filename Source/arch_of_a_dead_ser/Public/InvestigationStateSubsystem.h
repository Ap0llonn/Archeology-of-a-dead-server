#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InvestigationStateSubsystem.generated.h"

USTRUCT()
struct FContentReadSet
{
	GENERATED_BODY()

	/** "Type/Id" keys. */
	UPROPERTY()
	TSet<FName> Keys;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInvestigationTagAdded, FGameplayTag, Tag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FInvestigationContentRead, FName, ContentType, FName, ContentId, FGameplayTag, ComputerId);
DECLARE_MULTICAST_DELEGATE_OneParam(FInvestigationTagAddedNative, FGameplayTag);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FInvestigationContentReadNative, FName, FName, FGameplayTag);

/** Game-wide investigation progress: story tags reached and content read (per computer or global). */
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

	/** Returns true only on the first read. An invalid ComputerId records the read globally. */
	UFUNCTION(BlueprintCallable, Category = "Investigation|Content")
	bool MarkContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId);

	UFUNCTION(BlueprintPure, Category = "Investigation|Content")
	bool IsContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId) const;

	/** True if the content was read in any bucket, global or on any computer. */
	UFUNCTION(BlueprintPure, Category = "Investigation|Content")
	bool IsContentReadAnywhere(FName ContentType, FName ContentId) const;

	UPROPERTY(BlueprintAssignable, Category = "Investigation")
	FInvestigationTagAdded OnTagAdded;

	UPROPERTY(BlueprintAssignable, Category = "Investigation|Content")
	FInvestigationContentRead OnContentRead;

	/** Native mirrors of the events above, for C++ listeners. */
	FInvestigationTagAddedNative OnTagAddedNative;
	FInvestigationContentReadNative OnContentReadNative;

private:
	UPROPERTY()
	FGameplayTagContainer ReachedTags;

	/** Keyed by computer; the empty tag is the global bucket. */
	UPROPERTY()
	TMap<FGameplayTag, FContentReadSet> ReadContent;

	static FName MakeKey(FName ContentType, FName ContentId);
};
