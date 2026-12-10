#include "MailAttentionWatcher.h"

#include "ContentTypes.h"
#include "Engine/DataTable.h"
#include "InvestigationStateSubsystem.h"
#include "MailInbox.h"

void UMailAttentionWatcher::Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState,
	bool bStartingMailNeedsAttention)
{
	Unbind();
	MailTable = Table;
	ComputerId = InComputerId;
	State = InState;
	if (State)
	{
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
		ContentReadHandle = State->OnContentReadNative.AddUObject(this, &ThisClass::HandleContentRead);
		MailDeliveredHandle = State->OnMailDeliveredNative.AddUObject(this, &ThisClass::HandleMailDelivered);
		State->RegisterMailTable(Table);
	}
	KnownMailIds = CurrentMailIds();
	QuietMailIds = bStartingMailNeedsAttention ? TSet<FName>() : KnownMailIds;
	bHasUnreadMail = ComputeHasUnread();
}

void UMailAttentionWatcher::Unbind()
{
	if (State)
	{
		State->OnTagAddedNative.Remove(TagAddedHandle);
		State->OnContentReadNative.Remove(ContentReadHandle);
		State->OnMailDeliveredNative.Remove(MailDeliveredHandle);
	}
	TagAddedHandle.Reset();
	ContentReadHandle.Reset();
	MailDeliveredHandle.Reset();
	State = nullptr;
}

bool UMailAttentionWatcher::ComputeHasUnread() const
{
	if (!MailTable || !State)
	{
		return false;
	}
	for (const FMailListItem& Item : MailInbox::BuildFor(MailTable, ComputerId, State))
	{
		if (!Item.bRead && !QuietMailIds.Contains(Item.MailId))
		{
			return true;
		}
	}
	return false;
}

TSet<FName> UMailAttentionWatcher::CurrentMailIds() const
{
	TSet<FName> Ids;
	if (MailTable && State)
	{
		for (const FMailListItem& Item : MailInbox::BuildFor(MailTable, ComputerId, State))
		{
			Ids.Add(Item.MailId);
		}
	}
	return Ids;
}

TSet<FName> UMailAttentionWatcher::TakeNewMail()
{
	TSet<FName> Now = CurrentMailIds();
	TSet<FName> NewMail = Now.Difference(KnownMailIds);
	KnownMailIds = MoveTemp(Now);
	Refresh();
	return NewMail;
}

void UMailAttentionWatcher::HandleTagAdded(FGameplayTag Tag)
{
	if (!TakeNewMail().IsEmpty())
	{
		OnMailArrived.Broadcast(Tag);
	}
}

void UMailAttentionWatcher::HandleMailDelivered(FName MailId)
{
	if (TakeNewMail().Contains(MailId))
	{
		OnMailDelivered.Broadcast(MailId);
	}
}

void UMailAttentionWatcher::Refresh()
{
	const bool bNow = ComputeHasUnread();
	if (bNow != bHasUnreadMail)
	{
		bHasUnreadMail = bNow;
		OnChanged.Broadcast(bHasUnreadMail);
	}
}

void UMailAttentionWatcher::HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ReadComputerId)
{
	if (ContentType == ContentTypes::Mail && ReadComputerId == ComputerId)
	{
		Refresh();
	}
}
