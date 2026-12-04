#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MailTypes.h"
#include "UApplicationBase.h"
#include "MailApplication.generated.h"

class UDataTable;
class UInvestigationStateSubsystem;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMailInboxChanged);
DECLARE_MULTICAST_DELEGATE(FMailInboxChangedNative);

/** Mail logic for one computer. The inbox comes from MailTable filtered by the OS ComputerId. */
UCLASS(Blueprintable)
class ARCH_OF_A_DEAD_SER_API UMailApplication : public UApplicationBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Mail")
	TSoftObjectPtr<UDataTable> MailTable;

	/** Played once when an investigation step delivers new mail, however many stations receive it. */
	UPROPERTY(EditDefaultsOnly, Category = "Mail")
	TObjectPtr<USoundBase> NewMailSound;

	UFUNCTION(BlueprintPure, Category = "Mail")
	TArray<FMailListItem> GetInbox() const;

	/** False when the mail doesn't exist or isn't in this computer's inbox. */
	UFUNCTION(BlueprintPure, Category = "Mail")
	bool GetMail(FName MailId, FMailEntry& OutEntry) const;

	/** Marks the mail read for this computer. */
	UFUNCTION(BlueprintCallable, Category = "Mail")
	void OpenMail(FName MailId);

	UFUNCTION(BlueprintPure, Category = "Mail")
	int32 GetUnreadCount() const;

	/** A mail arrived in this inbox or this computer's read state changed. */
	UPROPERTY(BlueprintAssignable, Category = "Mail")
	FMailInboxChanged OnInboxChanged;

	FMailInboxChangedNative OnInboxChangedNative;

	/** Test seam: run without an OS or world. */
	void InitializeForTest(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState);

protected:
	virtual void Initialize_Implementation() override;
	virtual void OnClosing_Implementation() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> LoadedTable;

	UPROPERTY(Transient)
	TObjectPtr<UInvestigationStateSubsystem> State;

	FGameplayTag ComputerId;
	TSet<FName> KnownMailIds;
	FDelegateHandle TagAddedHandle;
	FDelegateHandle MailReadHandle;
	FDelegateHandle MailDeliveredHandle;

	void Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState);
	void Unbind();
	/** Broadcasts when the set of arrived mail changed since the last check. */
	void RefreshArrivals();
	void HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ReadComputerId);
	void BroadcastChanged();
	TSet<FName> CurrentMailIds() const;
};
