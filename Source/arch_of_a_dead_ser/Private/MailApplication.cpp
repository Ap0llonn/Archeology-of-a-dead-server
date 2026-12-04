#include "MailApplication.h"

#include "ContentTypes.h"
#include "Engine/DataTable.h"
#include "InvestigationStateSubsystem.h"
#include "MailInbox.h"
#include "OperatingSystemComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogMailApp, Log, All);

void UMailApplication::Initialize_Implementation()
{
	const UOperatingSystemComponent* OS = GetOperatingSystem();
	if (!OS || !OS->ComputerId.IsValid())
	{
		UE_LOG(LogMailApp, Warning, TEXT("Mail launched on %s without a ComputerId; inbox will be empty."),
			*GetNameSafe(OS ? OS->GetOwner() : nullptr));
	}
	Bind(MailTable.LoadSynchronous(), OS ? OS->ComputerId : FGameplayTag(), UInvestigationStateSubsystem::Get(OS));
}

void UMailApplication::OnClosing_Implementation()
{
	Unbind();
}

void UMailApplication::InitializeForTest(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState)
{
	Bind(Table, InComputerId, InState);
}

void UMailApplication::Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState)
{
	Unbind();
	LoadedTable = Table;
	ComputerId = InComputerId;
	State = InState;
	if (State)
	{
		TagAddedHandle = State->OnTagAddedNative.AddWeakLambda(this, [this](FGameplayTag) { RefreshArrivals(); });
		MailDeliveredHandle = State->OnMailDeliveredNative.AddWeakLambda(this, [this](FName) { RefreshArrivals(); });
		MailReadHandle = State->OnContentReadNative.AddUObject(this, &ThisClass::HandleContentRead);
	}
	KnownMailIds = CurrentMailIds();
}

void UMailApplication::Unbind()
{
	if (State)
	{
		State->OnTagAddedNative.Remove(TagAddedHandle);
		State->OnContentReadNative.Remove(MailReadHandle);
		State->OnMailDeliveredNative.Remove(MailDeliveredHandle);
	}
	TagAddedHandle.Reset();
	MailReadHandle.Reset();
	MailDeliveredHandle.Reset();
}

TArray<FMailListItem> UMailApplication::GetInbox() const
{
	return MailInbox::BuildFor(LoadedTable, ComputerId, State);
}

bool UMailApplication::GetMail(FName MailId, FMailEntry& OutEntry) const
{
	if (!LoadedTable || !CurrentMailIds().Contains(MailId))
	{
		return false;
	}
	const FMailEntry* Entry = LoadedTable->FindRow<FMailEntry>(MailId, TEXT("UMailApplication::GetMail"), false);
	if (!Entry)
	{
		return false;
	}
	OutEntry = *Entry;
	return true;
}

void UMailApplication::OpenMail(FName MailId)
{
	if (State && CurrentMailIds().Contains(MailId))
	{
		// Broadcast happens through HandleMailRead on the first read.
		State->MarkContentRead(ContentTypes::Mail, MailId, ComputerId);
	}
}

int32 UMailApplication::GetUnreadCount() const
{
	return MailInbox::CountUnread(GetInbox());
}

void UMailApplication::RefreshArrivals()
{
	TSet<FName> Now = CurrentMailIds();
	if (Now.Num() != KnownMailIds.Num() || !Now.Includes(KnownMailIds))
	{
		KnownMailIds = MoveTemp(Now);
		BroadcastChanged();
	}
}

void UMailApplication::HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ReadComputerId)
{
	if (ContentType == ContentTypes::Mail && ReadComputerId == ComputerId)
	{
		BroadcastChanged();
	}
}

void UMailApplication::BroadcastChanged()
{
	OnInboxChangedNative.Broadcast();
	OnInboxChanged.Broadcast();
}

TSet<FName> UMailApplication::CurrentMailIds() const
{
	TSet<FName> Ids;
	for (const FMailListItem& Item : GetInbox())
	{
		Ids.Add(Item.MailId);
	}
	return Ids;
}
