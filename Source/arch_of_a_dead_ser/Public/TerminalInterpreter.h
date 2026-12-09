#pragma once

#include "CoreMinimal.h"
#include "TerminalTypes.h"

class UDataTable;
class UInvestigationStateSubsystem;

/** Pure matching, discovery and notebook logic for the server-room terminal. */
namespace TerminalInterpreter
{
	/** Trim, lower-case, and collapse runs of whitespace to a single space. */
	ARCH_OF_A_DEAD_SER_API FString Normalize(const FString& Raw);

	/** Same letters and digits, whatever the case, spaces or dashes: a password read off a poster shouldn't fail on a dash. */
	ARCH_OF_A_DEAD_SER_API bool PasswordsMatch(const FString& Entered, const FString& Expected);

	/** Equal, or the row host is "Any". */
	ARCH_OF_A_DEAD_SER_API bool HostMatches(FName RowHost, FName CurrentHost);

	/** CommandId whose normalized Command or alias equals the input on a matching host; NAME_None if none. First row wins. */
	ARCH_OF_A_DEAD_SER_API FName FindCommand(const UDataTable* Commands, FName CurrentHost, const FString& Normalized);

	/** Always known, revealed by read content ("Type/Id" keys), or discovered by running/revealing the command. */
	ARCH_OF_A_DEAD_SER_API bool IsDiscovered(FName CommandId, const FTerminalCommand& Row, const UInvestigationStateSubsystem& State);

	/** Discovered rows on a matching host: always-known first (label "Basics" if empty), then by SourceLabel and table order. */
	ARCH_OF_A_DEAD_SER_API TArray<FTerminalNotebookEntry> BuildNotebook(const UDataTable* Commands, FName CurrentHost,
		const UInvestigationStateSubsystem& State);

	/** RequiresTag is empty or reached. */
	ARCH_OF_A_DEAD_SER_API bool IsAllowed(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State);

	/** AltOutputTag is reached and AltOutput is not empty. */
	ARCH_OF_A_DEAD_SER_API bool UsesAlt(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State);

	/** AltOutput once AltOutputTag is reached and AltOutput is not empty, else Output. */
	ARCH_OF_A_DEAD_SER_API FText ResolveOutput(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State);
}
