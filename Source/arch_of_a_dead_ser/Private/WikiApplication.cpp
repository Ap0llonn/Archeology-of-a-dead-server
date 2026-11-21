#include "WikiApplication.h"

#include "ContentTypes.h"
#include "Engine/DataTable.h"
#include "InvestigationStateSubsystem.h"
#include "OperatingSystemComponent.h"
#include "WikiIndex.h"

void UWikiApplication::Initialize_Implementation()
{
	const UOperatingSystemComponent* OS = GetOperatingSystem();
	Bind(WikiTable.LoadSynchronous(), OS ? OS->ComputerId : FGameplayTag(), UInvestigationStateSubsystem::Get(OS));
}

void UWikiApplication::OnClosing_Implementation()
{
	Unbind();
}

void UWikiApplication::InitializeForTest(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState)
{
	Bind(Table, InComputerId, InState);
}

void UWikiApplication::Bind(UDataTable* Table, FGameplayTag InComputerId, UInvestigationStateSubsystem* InState)
{
	Unbind();
	if (!Table)
	{
		// Every page would show as "not found"; make the misconfiguration visible.
		UE_LOG(LogTemp, Warning, TEXT("Wiki app %s has no wiki table; check WikiTable on its Blueprint."), *GetNameSafe(this));
	}
	LoadedTable = Table;
	ComputerId = InComputerId;
	State = InState;
	if (State)
	{
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
	}
	KnownPageIds = AvailablePageIds();
	BackStack.Reset();
	CurrentPageId = NAME_None;
	ShowPage(HomePageId);
}

void UWikiApplication::Unbind()
{
	if (State)
	{
		State->OnTagAddedNative.Remove(TagAddedHandle);
	}
	TagAddedHandle.Reset();
}

const FGameplayTagContainer& UWikiApplication::ReachedTags() const
{
	static const FGameplayTagContainer NoTags;
	return State ? State->GetTags() : NoTags;
}

TArray<FWikiPageListItem> UWikiApplication::GetPageList() const
{
	return LoadedTable ? WikiIndex::ListPages(LoadedTable, ComputerId, ReachedTags(), HomePageId) : TArray<FWikiPageListItem>();
}

TArray<FWikiPageListItem> UWikiApplication::Search(const FString& Query) const
{
	return LoadedTable ? WikiIndex::Search(LoadedTable, ComputerId, ReachedTags(), Query) : TArray<FWikiPageListItem>();
}

bool UWikiApplication::GetCurrentPage(FWikiPage& OutPage) const
{
	return LoadedTable && WikiIndex::FindAvailablePage(LoadedTable, ComputerId, ReachedTags(), CurrentPageId, OutPage);
}

bool UWikiApplication::IsAvailable(FName PageId) const
{
	FWikiPage Unused;
	return LoadedTable && WikiIndex::FindAvailablePage(LoadedTable, ComputerId, ReachedTags(), PageId, Unused);
}

TSet<FName> UWikiApplication::AvailablePageIds() const
{
	TSet<FName> Ids;
	if (LoadedTable)
	{
		for (const FWikiPageListItem& Item : WikiIndex::ListPages(LoadedTable, ComputerId, ReachedTags()))
		{
			Ids.Add(Item.PageId);
		}
	}
	return Ids;
}

void UWikiApplication::ShowPage(FName PageId)
{
	CurrentPageId = PageId;
	bCurrentAvailable = IsAvailable(PageId);
	if (bCurrentAvailable && State)
	{
		// Wiki knowledge is global: reading a page anywhere counts.
		State->MarkContentRead(ContentTypes::Wiki, PageId, FGameplayTag());
	}
	BroadcastPageChanged();
}

void UWikiApplication::OpenPage(FName PageId)
{
	if (PageId.IsNone() || PageId == CurrentPageId)
	{
		return;
	}
	if (!CurrentPageId.IsNone())
	{
		BackStack.Add(CurrentPageId);
		if (BackStack.Num() > MaxHistory)
		{
			BackStack.RemoveAt(0);
		}
	}
	ShowPage(PageId);
}

void UWikiApplication::GoBack()
{
	if (!BackStack.IsEmpty())
	{
		ShowPage(BackStack.Pop());
	}
}

void UWikiApplication::GoHome()
{
	OpenPage(HomePageId);
}

void UWikiApplication::HandleTagAdded(FGameplayTag Tag)
{
	TSet<FName> Now = AvailablePageIds();
	if (Now.Num() != KnownPageIds.Num() || !Now.Includes(KnownPageIds))
	{
		KnownPageIds = MoveTemp(Now);
		BroadcastListChanged();
	}
	if (!bCurrentAvailable && IsAvailable(CurrentPageId))
	{
		ShowPage(CurrentPageId);
	}
}

void UWikiApplication::BroadcastPageChanged()
{
	OnPageChangedNative.Broadcast();
	OnPageChanged.Broadcast();
}

void UWikiApplication::BroadcastListChanged()
{
	OnPageListChangedNative.Broadcast();
	OnPageListChanged.Broadcast();
}
