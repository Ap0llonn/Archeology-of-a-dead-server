#include "WikiIndex.h"

#include "Engine/DataTable.h"

DEFINE_LOG_CATEGORY_STATIC(LogWikiIndex, Log, All);

namespace
{
	struct FAvailablePage
	{
		FName PageId;
		const FWikiPage* Page;
	};

	bool IsUsable(const UDataTable* Table)
	{
		if (!Table || Table->GetRowStruct() != FWikiPage::StaticStruct())
		{
			UE_LOG(LogWikiIndex, Warning, TEXT("WikiIndex: no valid wiki table (%s)."), *GetNameSafe(Table));
			return false;
		}
		return true;
	}

	TArray<FAvailablePage> AvailablePages(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags)
	{
		TArray<FAvailablePage> Pages;
		Table->ForeachRow<FWikiPage>(TEXT("WikiIndex"), [&](const FName& RowName, const FWikiPage& Page)
		{
			if (Page.Availability.IsAvailable(ComputerId, ReachedTags))
			{
				Pages.Add({RowName, &Page});
			}
		});
		return Pages;
	}

	FWikiPageListItem MakeItem(const FAvailablePage& Entry)
	{
		FWikiPageListItem Item;
		Item.PageId = Entry.PageId;
		Item.Title = Entry.Page->Title;
		Item.Category = Entry.Page->Category.IsEmpty() ? WikiIndex::UncategorizedLabel() : Entry.Page->Category;
		return Item;
	}
}

FText WikiIndex::UncategorizedLabel()
{
	return NSLOCTEXT("Wiki", "Uncategorized", "Uncategorized");
}

TArray<FWikiPageListItem> WikiIndex::ListPages(const UDataTable* Table, const FGameplayTag& ComputerId,
	const FGameplayTagContainer& ReachedTags, FName ExcludePageId)
{
	TArray<FWikiPageListItem> Result;
	if (!IsUsable(Table))
	{
		return Result;
	}

	TArray<FAvailablePage> Pages = AvailablePages(Table, ComputerId, ReachedTags);
	Pages.RemoveAll([&](const FAvailablePage& Entry) { return Entry.PageId == ExcludePageId; });

	// Category rank: lowest SortOrder among its pages; the empty category always sorts last.
	TMap<FString, int32> CategoryRank;
	for (const FAvailablePage& Entry : Pages)
	{
		const FString Key = Entry.Page->Category.ToString();
		int32& Rank = CategoryRank.FindOrAdd(Key, MAX_int32);
		Rank = FMath::Min(Rank, Entry.Page->SortOrder);
	}

	Pages.Sort([&](const FAvailablePage& A, const FAvailablePage& B)
	{
		const FString CatA = A.Page->Category.ToString();
		const FString CatB = B.Page->Category.ToString();
		if (CatA != CatB)
		{
			if (CatA.IsEmpty() || CatB.IsEmpty())
			{
				return CatB.IsEmpty();
			}
			const int32 RankA = CategoryRank[CatA];
			const int32 RankB = CategoryRank[CatB];
			return RankA != RankB ? RankA < RankB : CatA < CatB;
		}
		if (A.Page->SortOrder != B.Page->SortOrder)
		{
			return A.Page->SortOrder < B.Page->SortOrder;
		}
		return A.Page->Title.ToString() < B.Page->Title.ToString();
	});

	for (const FAvailablePage& Entry : Pages)
	{
		Result.Add(MakeItem(Entry));
	}
	return Result;
}

TArray<FWikiPageListItem> WikiIndex::Search(const UDataTable* Table, const FGameplayTag& ComputerId,
	const FGameplayTagContainer& ReachedTags, const FString& Query)
{
	TArray<FWikiPageListItem> Result;
	TArray<FString> Words;
	Query.ToLower().ParseIntoArrayWS(Words);
	if (Words.IsEmpty() || !IsUsable(Table))
	{
		return Result;
	}

	TArray<FAvailablePage> Pages = AvailablePages(Table, ComputerId, ReachedTags);
	Pages.RemoveAll([&](const FAvailablePage& Entry)
	{
		const FString Haystack = (Entry.Page->Title.ToString() + TEXT(" ") + Entry.Page->Keywords.ToString()).ToLower();
		return Words.ContainsByPredicate([&](const FString& Word) { return !Haystack.Contains(Word); });
	});
	Pages.Sort([](const FAvailablePage& A, const FAvailablePage& B)
	{
		return A.Page->Title.ToString() < B.Page->Title.ToString();
	});
	for (const FAvailablePage& Entry : Pages)
	{
		Result.Add(MakeItem(Entry));
	}
	return Result;
}

bool WikiIndex::FindAvailablePage(const UDataTable* Table, const FGameplayTag& ComputerId,
	const FGameplayTagContainer& ReachedTags, FName PageId, FWikiPage& OutPage)
{
	if (!IsUsable(Table))
	{
		return false;
	}
	const FWikiPage* Page = Table->FindRow<FWikiPage>(PageId, TEXT("WikiIndex::FindAvailablePage"), false);
	if (!Page || !Page->Availability.IsAvailable(ComputerId, ReachedTags))
	{
		return false;
	}
	OutPage = *Page;
	return true;
}
