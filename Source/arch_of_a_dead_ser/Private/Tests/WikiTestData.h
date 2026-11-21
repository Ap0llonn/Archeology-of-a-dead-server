#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "WikiTypes.h"

namespace WikiTestData
{
	inline FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	inline FWikiPage& AddPage(UDataTable* Table, FName RowName, const TCHAR* Title, const TCHAR* Category, int32 SortOrder)
	{
		FWikiPage Page;
		Page.Title = FText::FromString(Title);
		Page.Category = FText::FromString(Category);
		Page.SortOrder = SortOrder;
		Table->AddRow(RowName, Page);
		return *Table->FindRow<FWikiPage>(RowName, TEXT("WikiTestData"));
	}

	/** See the Task 2 table in the wiki plan. Pages are AllComputers unless stated. */
	inline UDataTable* MakeTestWikiTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FWikiPage::StaticStruct();
		AddPage(Table, TEXT("Home"), TEXT("Home"), TEXT(""), 0);
		AddPage(Table, TEXT("Troubleshooting"), TEXT("Server Troubleshooting"), TEXT("IT Procedures"), 10);
		AddPage(Table, TEXT("Onboarding"), TEXT("Onboarding"), TEXT("IT Procedures"), 20).Keywords = FText::FromString(TEXT("badge laptop vpn"));
		AddPage(Table, TEXT("Legacy"), TEXT("Legacy servers"), TEXT("Infrastructure"), 5).Availability.ArrivalTag = Tag(TEXT("Incident.Debug.TestWiki"));
		AddPage(Table, TEXT("Network"), TEXT("Network map"), TEXT("Infrastructure"), 30);
		AddPage(Table, TEXT("Migration"), TEXT("Migration 2017"), TEXT("Archive"), 900);
		FWikiPage& Restricted = AddPage(Table, TEXT("Restricted"), TEXT("Restricted notes"), TEXT("Archive"), 950);
		Restricted.Availability.Scope = EContentScope::ListedComputers;
		Restricted.Availability.ComputerIds.AddTag(Tag(TEXT("Computer.Dave")));
		AddPage(Table, TEXT("Loose"), TEXT("Loose page"), TEXT(""), 1);
		return Table;
	}

	inline TArray<FName> Ids(const TArray<FWikiPageListItem>& Items)
	{
		TArray<FName> Result;
		for (const FWikiPageListItem& Item : Items)
		{
			Result.Add(Item.PageId);
		}
		return Result;
	}
}

#endif
