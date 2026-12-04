#include "MailAttentionWatcher.h"

#include "ContentTypes.h"
#include "Engine/DataTable.h"
#include "InvestigationStateSubsystem.h"
#include "MailInbox.h"

void UMailAttentionWatcher::Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState)
{
	Unbind();
	MailTable = Table;
	ComputerId = InComputerId;
	State = InState;
	if (State)
	{
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
		ContentReadHandle = State->OnContentReadNative.AddUObject(this, &ThisClass::HandleContentRead);
	}
	bHasUnreadMail = ComputeHasUnread();
	KnownMailIds = CurrentMailIds();
}

void UMailAttentionWatcher::Unbind()
{
	if (State)
	{
		State->OnTagAddedNative.Remove(TagAddedHandle);
		State->OnContentReadNative.Remove(ContentReadHandle);
	}
	TagAddedHandle.Reset();
	ContentReadHandle.Reset();
	State = nullptr;
}

bool UMailAttentionWatcher::ComputeHasUnread() const
{
	return MailTable && State && MailInbox::CountUnread(MailInbox::BuildFor(MailTable, ComputerId, State)) > 0;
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

void UMailAttentionWatcher::HandleTagAdded(FGameplayTag Tag)
{
	TSet<FName> Now = CurrentMailIds();
	const bool bNewMail = !KnownMailIds.Includes(Now);
	KnownMailIds = MoveTemp(Now);
	Refresh();
	if (bNewMail)
	{
		OnMailArrived.Broadcast(Tag);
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
