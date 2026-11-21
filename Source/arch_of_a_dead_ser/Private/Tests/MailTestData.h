#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "MailTypes.h"

namespace MailTestData
{
	inline FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	inline void AddMail(UDataTable* Table, FName RowName, TArray<const TCHAR*> ComputerTags, int32 SortOrder,
		const TCHAR* ArrivalTag = nullptr)
	{
		FMailEntry Entry;
		Entry.Subject = FText::FromName(RowName);
		Entry.SortOrder = SortOrder;
		Entry.Availability.Scope = EContentScope::ListedComputers;
		for (const TCHAR* ComputerTag : ComputerTags)
		{
			Entry.Availability.ComputerIds.AddTag(Tag(ComputerTag));
		}
		if (ArrivalTag)
		{
			Entry.Availability.ArrivalTag = Tag(ArrivalTag);
		}
		Table->AddRow(RowName, Entry);
	}

	/** Rows: A(Dave,10) B(Dave,30) C(Dave,20,arrives on Incident.Debug.TestMail) D(no computer,99) E(Other,50). */
	inline UDataTable* MakeTestMailTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FMailEntry::StaticStruct();
		AddMail(Table, TEXT("A"), {TEXT("Computer.Dave")}, 10);
		AddMail(Table, TEXT("B"), {TEXT("Computer.Dave")}, 30);
		AddMail(Table, TEXT("C"), {TEXT("Computer.Dave")}, 20, TEXT("Incident.Debug.TestMail"));
		AddMail(Table, TEXT("D"), {}, 99);
		AddMail(Table, TEXT("E"), {TEXT("Computer.Test.Other")}, 50);
		return Table;
	}

	inline TArray<FName> Ids(const TArray<FMailListItem>& Inbox)
	{
		TArray<FName> Result;
		for (const FMailListItem& Item : Inbox)
		{
			Result.Add(Item.MailId);
		}
		return Result;
	}
}

#endif
