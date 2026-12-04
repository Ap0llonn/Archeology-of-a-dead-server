#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "MailTypes.h"

namespace MailTestData
{
	inline FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	inline void AddMail(UDataTable* Table, FName RowName, TArray<const TCHAR*> ComputerTags, int32 SortOrder,
		const TCHAR* ArrivalTag = nullptr, float ArrivalDelay = 0.f)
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
		Entry.ArrivalDelay = ArrivalDelay;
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

	/** Rows on Incident.Debug.TestMail for Dave: Now(0 s) Late(5 s) Soon(2 s); Untagged(no tag, 9 s, always present). */
	inline UDataTable* MakeDelayedMailTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FMailEntry::StaticStruct();
		AddMail(Table, TEXT("Now"), {TEXT("Computer.Dave")}, 1, TEXT("Incident.Debug.TestMail"));
		AddMail(Table, TEXT("Late"), {TEXT("Computer.Dave")}, 3, TEXT("Incident.Debug.TestMail"), 5.f);
		AddMail(Table, TEXT("Soon"), {TEXT("Computer.Dave")}, 2, TEXT("Incident.Debug.TestMail"), 2.f);
		AddMail(Table, TEXT("Untagged"), {TEXT("Computer.Dave")}, 0, nullptr, 9.f);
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
