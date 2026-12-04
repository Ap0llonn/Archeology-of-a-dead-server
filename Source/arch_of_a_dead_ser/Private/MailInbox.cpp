#include "MailInbox.h"

#include "Algo/Count.h"
#include "Engine/DataTable.h"
#include "ContentTypes.h"
#include "InvestigationStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogMailInbox, Log, All);

TArray<FMailListItem> MailInbox::Build(const UDataTable* Table, const FGameplayTag& ComputerId,
	const FGameplayTagContainer& ReachedTags, TFunctionRef<bool(FName MailId)> IsRead,
	TFunctionRef<bool(FName MailId)> IsDelivered)
{
	TArray<FMailListItem> Inbox;
	if (!Table || !ComputerId.IsValid() || Table->GetRowStruct() != FMailEntry::StaticStruct())
	{
		UE_LOG(LogMailInbox, Warning, TEXT("MailInbox: no valid mail table (%s) or computer id (%s); inbox is empty."),
			*GetNameSafe(Table), *ComputerId.ToString());
		return Inbox;
	}

	struct FSortable
	{
		FMailListItem Item;
		int32 SortOrder;
	};
	TArray<FSortable> Rows;
	Table->ForeachRow<FMailEntry>(TEXT("MailInbox::Build"), [&](const FName& RowName, const FMailEntry& Entry)
	{
		if (Entry.Availability.IsAvailable(ComputerId, ReachedTags) && (!Entry.IsDelayed() || IsDelivered(RowName)))
		{
			FMailListItem Item;
			Item.MailId = RowName;
			Item.Sender = Entry.Sender;
			Item.Subject = Entry.Subject;
			Item.Date = Entry.Date;
			Item.bRead = IsRead(RowName);
			Rows.Add({MoveTemp(Item), Entry.SortOrder});
		}
	});

	Rows.Sort([](const FSortable& A, const FSortable& B)
	{
		return A.SortOrder != B.SortOrder ? A.SortOrder > B.SortOrder : A.Item.MailId.LexicalLess(B.Item.MailId);
	});
	for (FSortable& Row : Rows)
	{
		Inbox.Add(MoveTemp(Row.Item));
	}
	return Inbox;
}

TArray<FMailListItem> MailInbox::Build(const UDataTable* Table, const FGameplayTag& ComputerId,
	const FGameplayTagContainer& ReachedTags, TFunctionRef<bool(FName MailId)> IsRead)
{
	return Build(Table, ComputerId, ReachedTags, IsRead, [](FName) { return false; });
}

int32 MailInbox::CountUnread(const TArray<FMailListItem>& Inbox)
{
	return Algo::CountIf(Inbox, [](const FMailListItem& Item) { return !Item.bRead; });
}

TArray<FMailListItem> MailInbox::BuildFor(const UDataTable* Table, const FGameplayTag& ComputerId,
	const UInvestigationStateSubsystem* State)
{
	static const FGameplayTagContainer NoTags;
	return Build(Table, ComputerId, State ? State->GetTags() : NoTags,
		[State, &ComputerId](FName MailId) { return State && State->IsContentRead(ContentTypes::Mail, MailId, ComputerId); },
		[State](FName MailId) { return State && State->IsMailDelivered(MailId); });
}
