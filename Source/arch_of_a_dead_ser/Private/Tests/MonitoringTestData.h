#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "MonitoringTypes.h"

namespace MonitoringTestData
{
	inline FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	/** Adds a state row (10s transition, no noise, no alert) and returns it for tweaks; valid until the next AddRow. */
	inline FServerStateRow* AddState(UDataTable* Table, FName RowName, FName ServerId, int32 CardOrder, const TCHAR* ActivationTag,
		int32 StateOrder, EServerStatus Status, float Uptime, float ErrorRate, float ResponseMs, float Health)
	{
		FServerStateRow Row;
		Row.ServerId = ServerId;
		Row.DisplayName = FText::FromName(ServerId);
		Row.CardOrder = CardOrder;
		if (ActivationTag)
		{
			Row.ActivationTag = Tag(ActivationTag);
		}
		Row.StateOrder = StateOrder;
		Row.Status = Status;
		Row.UptimePercent = Uptime;
		Row.ErrorRatePercent = ErrorRate;
		Row.ResponseTimeMs = ResponseMs;
		Row.HealthScore = Health;
		Row.TransitionSeconds = 10.f;
		Row.NoisePercent = 0.f;
		Table->AddRow(RowName, Row);
		return Table->FindRow<FServerStateRow>(RowName, TEXT("MonitoringTestData"), false);
	}

	/** web(1): Web_Start. db(2): Db_Start, Db_Bad(A,10), Db_Gone(B,20). late(0): Late_On(B,1) only. */
	inline UDataTable* MakeTestTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FServerStateRow::StaticStruct();
		AddState(Table, TEXT("Web_Start"), TEXT("web"), 1, nullptr, 0, EServerStatus::Healthy, 99.9f, 0.5f, 80.f, 95.f);
		AddState(Table, TEXT("Db_Start"), TEXT("db"), 2, nullptr, 0, EServerStatus::Healthy, 99.9f, 1.f, 100.f, 90.f);
		AddState(Table, TEXT("Db_Bad"), TEXT("db"), 2, TEXT("Incident.Test.Monitoring.A"), 10, EServerStatus::Degraded, 99.f, 20.f, 2000.f, 40.f);
		AddState(Table, TEXT("Db_Gone"), TEXT("db"), 2, TEXT("Incident.Test.Monitoring.B"), 20, EServerStatus::Unreachable, 0.f, 100.f, 0.f, 0.f);
		AddState(Table, TEXT("Late_On"), TEXT("late"), 0, TEXT("Incident.Test.Monitoring.B"), 1, EServerStatus::Healthy, 100.f, 0.f, 50.f, 99.f);
		return Table;
	}

	inline FGameplayTagContainer Reached(std::initializer_list<const TCHAR*> TagNames)
	{
		FGameplayTagContainer Tags;
		for (const TCHAR* Name : TagNames)
		{
			Tags.AddTag(Tag(Name));
		}
		return Tags;
	}

	inline TArray<FName> Servers(const TArray<FServerStateSelection>& Selections)
	{
		TArray<FName> Result;
		for (const FServerStateSelection& Item : Selections)
		{
			Result.Add(Item.ServerId);
		}
		return Result;
	}

	inline TArray<FName> Rows(const TArray<FServerStateSelection>& Selections)
	{
		TArray<FName> Result;
		for (const FServerStateSelection& Item : Selections)
		{
			Result.Add(Item.RowName);
		}
		return Result;
	}
}

#endif
