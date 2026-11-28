#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "TerminalTypes.h"

namespace TerminalTestData
{
	inline FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	inline FTerminalCommand& AddCommand(UDataTable* Table, FName RowName, FName Host, const TCHAR* Command, const TCHAR* Output = TEXT(""))
	{
		FTerminalCommand Row;
		Row.Host = Host;
		Row.Command = Command;
		Row.Output = FText::FromString(Output);
		Table->AddRow(RowName, Row);
		return *Table->FindRow<FTerminalCommand>(RowName, TEXT("TerminalTestData"));
	}

	inline UDataTable* MakeTestCommandTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FTerminalCommand::StaticStruct();
		AddCommand(Table, TEXT("Help"), TEXT("Any"), TEXT("help"), TEXT("help output")).bAlwaysKnown = true;
		AddCommand(Table, TEXT("LsLocal"), TEXT("Local"), TEXT("ls"), TEXT("ls output")).bAlwaysKnown = true;
		FTerminalCommand& Connect = AddCommand(Table, TEXT("ConnectLegacy"), TEXT("Local"), TEXT("connect legacy01"));
		Connect.Aliases.Add(TEXT("ssh legacy01"));
		Connect.RevealedBy.Add(TEXT("Mail/DanPw"));
		FTerminalCommand& Uptime = AddCommand(Table, TEXT("Uptime"), TEXT("legacy01"), TEXT("uptime"), TEXT("uptime output"));
		Uptime.RevealedBy.Add(TEXT("Wiki/Troubleshoot"));
		Uptime.SourceLabel = FText::FromString(TEXT("Server Troubleshooting"));
		FTerminalCommand& Ps = AddCommand(Table, TEXT("Ps"), TEXT("legacy01"), TEXT("ps aux"), TEXT("ps output"));
		Ps.Aliases.Add(TEXT("ps"));
		Ps.Aliases.Add(TEXT("services"));
		Ps.RevealedBy.Add(TEXT("Wiki/Troubleshoot"));
		Ps.SourceLabel = FText::FromString(TEXT("Server Troubleshooting"));
		Ps.RevealsCommands.Add(TEXT("Inspect"));
		Ps.RevealsCommands.Add(TEXT("Curl"));
		Ps.ReachesTag = Tag(TEXT("Incident.Legacy01.ProcessesSeen"));
		Ps.AltOutput = FText::FromString(TEXT("ALT"));
		Ps.AltOutputTag = Tag(TEXT("Incident.Test.Terminal"));
		AddCommand(Table, TEXT("Inspect"), TEXT("legacy01"), TEXT("inspect 1042"), TEXT("inspect output")).Aliases.Add(TEXT("ls -l /proc/1042/exe"));
		AddCommand(Table, TEXT("Curl"), TEXT("legacy01"), TEXT("curl localhost:8080"), TEXT("curl output")).Aliases.Add(TEXT("test inventory-sync"));
		return Table;
	}

	inline UDataTable* MakeTestHostTable()
	{
		UDataTable* Table = NewObject<UDataTable>();
		Table->RowStruct = FTerminalHost::StaticStruct();
		FTerminalHost Legacy;
		Legacy.Access = ETerminalHostAccess::Password;
		Legacy.Password = TEXT("Sync2016");
		Legacy.ArrivalTag = Tag(TEXT("Incident.Test.Terminal"));
		Legacy.UnlockTag = Tag(TEXT("Incident.Legacy01.Connected"));
		Legacy.Banner = FText::FromString(TEXT("legacy01 test banner"));
		Table->AddRow(TEXT("legacy01"), Legacy);
		FTerminalHost Cache;
		Cache.Access = ETerminalHostAccess::Denied;
		Table->AddRow(TEXT("cache-01"), Cache);
		return Table;
	}

	inline TArray<FName> Ids(const TArray<FTerminalNotebookEntry>& Entries)
	{
		TArray<FName> Result;
		for (const FTerminalNotebookEntry& E : Entries)
		{
			Result.Add(E.CommandId);
		}
		return Result;
	}
}

#endif
