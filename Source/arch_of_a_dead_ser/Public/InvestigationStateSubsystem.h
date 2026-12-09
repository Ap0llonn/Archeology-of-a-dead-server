#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "InvestigationStateSubsystem.generated.h"

class UDataTable;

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
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInvestigationMailDelivered, FName, MailId);
DECLARE_MULTICAST_DELEGATE_OneParam(FInvestigationTagAddedNative, FGameplayTag);
DECLARE_MULTICAST_DELEGATE(FInvestigationResetNative);
DECLARE_MULTICAST_DELEGATE_OneParam(FInvestigationMailDeliveredNative, FName);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FInvestigationContentReadNative, FName, FName, FGameplayTag);

/** Game-wide investigation progress: story tags reached, delayed mail delivered, and content read (per computer or global). */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UInvestigationStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UInvestigationStateSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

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

	/** Mail rows with an ArrivalDelay in this table get scheduled when their arrival tag is reached. */
	void RegisterMailTable(const UDataTable* Table);

	/** Returns true only when the mail was newly delivered. */
	UFUNCTION(BlueprintCallable, Category = "Investigation|Mail")
	bool DeliverMail(FName MailId);

	UFUNCTION(BlueprintPure, Category = "Investigation|Mail")
	bool IsMailDelivered(FName MailId) const;

	/** Back to the start of the game: no tags, nothing read, no mail delivered. Does not fire the events below. */
	void ResetProgress();

	/** Advances delayed mail and delivers what is due, in scheduled order. Driven by a ticker during play. */
	void TickDeliveries(float DeltaSeconds);

	UPROPERTY(BlueprintAssignable, Category = "Investigation")
	FInvestigationTagAdded OnTagAdded;

	UPROPERTY(BlueprintAssignable, Category = "Investigation|Content")
	FInvestigationContentRead OnContentRead;

	/** A mail with an ArrivalDelay just arrived. */
	UPROPERTY(BlueprintAssignable, Category = "Investigation|Mail")
	FInvestigationMailDelivered OnMailDelivered;

	/** Native mirrors of the events above, for C++ listeners. */
	FInvestigationTagAddedNative OnTagAddedNative;
	FInvestigationMailDeliveredNative OnMailDeliveredNative;
	FInvestigationContentReadNative OnContentReadNative;

	/** ResetProgress ran: start over. */
	FInvestigationResetNative OnResetNative;

private:
	UPROPERTY()
	FGameplayTagContainer ReachedTags;

	/** Keyed by computer; the empty tag is the global bucket. */
	UPROPERTY()
	TMap<FGameplayTag, FContentReadSet> ReadContent;

	UPROPERTY()
	TSet<FName> DeliveredMail;

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UDataTable>> MailTables;

	struct FPendingMail
	{
		FName MailId;
		double SecondsLeft;
	};
	TArray<FPendingMail> PendingMail;

	FTSTicker::FDelegateHandle TickerHandle;

	static FName MakeKey(FName ContentType, FName ContentId);

	/** Queue delayed rows of Table whose arrival tag is in Tags and that aren't pending or delivered. */
	void ScheduleDelayedMail(const UDataTable* Table, const FGameplayTagContainer& Tags);
};
