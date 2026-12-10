#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Object.h"
#include "MailAttentionWatcher.generated.h"

class UDataTable;
class UInvestigationStateSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FMailAttentionChangedNative, bool /*bHasUnreadMail*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FMailArrivedNative, FGameplayTag /*ArrivalTag*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FMailDeliveredToInboxNative, FName /*MailId*/);

/** Tracks whether one computer has unread mail, without the Mail app running. Drives the world monitor. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UMailAttentionWatcher : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Starts listening and registers Table for delayed delivery; doesn't broadcast. A null table or state means never any unread mail.
	 * bStartingMailNeedsAttention false: mail already in the inbox at Bind never lights the screen, only mail that arrives later.
	 */
	void Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState,
		bool bStartingMailNeedsAttention = true);
	void Unbind();

	bool HasUnreadMail() const { return bHasUnreadMail; }

	/** Fires only when the station goes from no unread mail to some, or back. */
	FMailAttentionChangedNative OnChanged;

	/** Fires when reaching a tag puts new mail in this inbox. Mail present at Bind doesn't count. */
	FMailArrivedNative OnMailArrived;

	/** Fires when a delayed mail (ArrivalDelay) is delivered into this inbox. */
	FMailDeliveredToInboxNative OnMailDelivered;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> MailTable;

	UPROPERTY(Transient)
	TObjectPtr<UInvestigationStateSubsystem> State;

	FGameplayTag ComputerId;
	bool bHasUnreadMail = false;
	TSet<FName> KnownMailIds;
	/** Mail that was already in the inbox at Bind and must not light the screen. */
	TSet<FName> QuietMailIds;
	FDelegateHandle TagAddedHandle;
	FDelegateHandle ContentReadHandle;
	FDelegateHandle MailDeliveredHandle;

	bool ComputeHasUnread() const;
	TSet<FName> CurrentMailIds() const;
	void Refresh();
	void HandleTagAdded(FGameplayTag Tag);
	void HandleMailDelivered(FName MailId);
	/** Updates the known inbox and unread state; returns the mail ids that just appeared. */
	TSet<FName> TakeNewMail();
	void HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ReadComputerId);
};
