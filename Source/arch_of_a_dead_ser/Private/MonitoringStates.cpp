#include "MonitoringStates.h"

#include "Engine/DataTable.h"

TArray<FServerStateSelection> MonitoringStates::ResolveActiveStates(const UDataTable* Table,
	const FGameplayTagContainer& ReachedTags)
{
	TArray<FServerStateSelection> Result;
	if (!Table || Table->GetRowStruct() != FServerStateRow::StaticStruct())
	{
		UE_LOG(LogTemp, Warning, TEXT("MonitoringStates: no valid server state table (%s)."), *GetNameSafe(Table));
		return Result;
	}

	struct FServerInfo
	{
		FServerStateSelection Best;
		bool bHasBest = false;
		bool bHasStartCard = false;
		bool bHasAnyCard = false;
		int32 FallbackStateOrder = 0;
		int32 CardOrder = 0;
	};
	TMap<FName, FServerInfo> Servers;

	Table->ForeachRow<FServerStateRow>(TEXT("MonitoringStates"), [&](const FName& RowName, const FServerStateRow& Row)
	{
		FServerInfo& Info = Servers.FindOrAdd(Row.ServerId);

		// CardOrder: the starting row's, else that of the lowest-StateOrder row.
		if (!Row.ActivationTag.IsValid())
		{
			Info.CardOrder = Row.CardOrder;
			Info.bHasStartCard = true;
		}
		else if (!Info.bHasStartCard && (!Info.bHasAnyCard || Row.StateOrder < Info.FallbackStateOrder))
		{
			Info.CardOrder = Row.CardOrder;
			Info.FallbackStateOrder = Row.StateOrder;
		}
		Info.bHasAnyCard = true;

		if (Row.ActivationTag.IsValid() && !ReachedTags.HasTag(Row.ActivationTag))
		{
			return;
		}
		if (Info.bHasBest && Row.StateOrder < Info.Best.Row.StateOrder)
		{
			return;
		}
		if (Info.bHasBest && Row.StateOrder == Info.Best.Row.StateOrder)
		{
			UE_LOG(LogTemp, Warning, TEXT("MonitoringStates: server %s has rows %s and %s tied at StateOrder %d."),
				*Row.ServerId.ToString(), *Info.Best.RowName.ToString(), *RowName.ToString(), Row.StateOrder);
			if (!RowName.LexicalLess(Info.Best.RowName))
			{
				return;
			}
		}
		Info.Best.ServerId = Row.ServerId;
		Info.Best.RowName = RowName;
		Info.Best.Row = Row;
		Info.bHasBest = true;
	});

	for (TPair<FName, FServerInfo>& Pair : Servers)
	{
		if (Pair.Value.bHasBest)
		{
			Pair.Value.Best.CardOrder = Pair.Value.CardOrder;
			Result.Add(MoveTemp(Pair.Value.Best));
		}
	}
	Result.Sort([](const FServerStateSelection& A, const FServerStateSelection& B)
	{
		return A.CardOrder != B.CardOrder ? A.CardOrder < B.CardOrder : A.ServerId.LexicalLess(B.ServerId);
	});
	return Result;
}
