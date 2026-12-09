#include "TerminalInterpreter.h"

#include "ContentTypes.h"
#include "Engine/DataTable.h"
#include "InvestigationStateSubsystem.h"

namespace TerminalInterpreter
{
	FString Normalize(const FString& Raw)
	{
		TArray<FString> Words;
		Raw.ToLower().ParseIntoArrayWS(Words);
		return FString::Join(Words, TEXT(" "));
	}

	bool PasswordsMatch(const FString& Entered, const FString& Expected)
	{
		auto Simplify = [](const FString& Text)
		{
			FString Result;
			for (const TCHAR Char : Text)
			{
				if (FChar::IsAlnum(Char))
				{
					Result.AppendChar(FChar::ToLower(Char));
				}
			}
			return Result;
		};
		const FString Simple = Simplify(Expected);
		return !Simple.IsEmpty() && Simplify(Entered) == Simple;
	}

	bool HostMatches(FName RowHost, FName CurrentHost)
	{
		return RowHost == CurrentHost || RowHost == FName(TEXT("Any"));
	}

	FName FindCommand(const UDataTable* Commands, FName CurrentHost, const FString& Normalized)
	{
		if (!Commands)
		{
			return NAME_None;
		}
		for (const TPair<FName, uint8*>& Pair : Commands->GetRowMap())
		{
			const FTerminalCommand* Row = reinterpret_cast<const FTerminalCommand*>(Pair.Value);
			if (!Row || !HostMatches(Row->Host, CurrentHost))
			{
				continue;
			}
			if (Normalize(Row->Command) == Normalized)
			{
				return Pair.Key;
			}
			for (const FString& Alias : Row->Aliases)
			{
				if (Normalize(Alias) == Normalized)
				{
					return Pair.Key;
				}
			}
		}
		return NAME_None;
	}

	bool IsDiscovered(FName CommandId, const FTerminalCommand& Row, const UInvestigationStateSubsystem& State)
	{
		if (Row.bAlwaysKnown)
		{
			return true;
		}
		for (const FName& Key : Row.RevealedBy)
		{
			FString Type, Id;
			if (Key.ToString().Split(TEXT("/"), &Type, &Id) && State.IsContentReadAnywhere(FName(*Type), FName(*Id)))
			{
				return true;
			}
		}
		return State.IsContentRead(ContentTypes::Command, CommandId, FGameplayTag());
	}

	TArray<FTerminalNotebookEntry> BuildNotebook(const UDataTable* Commands, FName CurrentHost, const UInvestigationStateSubsystem& State)
	{
		TArray<FTerminalNotebookEntry> Basics;
		TArray<FTerminalNotebookEntry> Others;
		if (!Commands)
		{
			return Basics;
		}
		for (const TPair<FName, uint8*>& Pair : Commands->GetRowMap())
		{
			const FTerminalCommand* Row = reinterpret_cast<const FTerminalCommand*>(Pair.Value);
			if (!Row || !HostMatches(Row->Host, CurrentHost) || !IsDiscovered(Pair.Key, *Row, State))
			{
				continue;
			}
			FTerminalNotebookEntry Entry;
			Entry.CommandId = Pair.Key;
			Entry.Command = Row->Command;
			Entry.Description = Row->Description;
			Entry.SourceLabel = Row->SourceLabel;
			if (Row->bAlwaysKnown)
			{
				if (Entry.SourceLabel.IsEmpty())
				{
					Entry.SourceLabel = FText::FromString(TEXT("Basics"));
				}
				Basics.Add(Entry);
			}
			else
			{
				Entry.bNew = !State.IsContentRead(ContentTypes::TerminalUsed, Pair.Key, FGameplayTag());
				Others.Add(Entry);
			}
		}
		Others.StableSort([](const FTerminalNotebookEntry& A, const FTerminalNotebookEntry& B)
		{
			return A.SourceLabel.ToString() < B.SourceLabel.ToString();
		});
		Basics.Append(Others);
		return Basics;
	}

	bool IsAllowed(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State)
	{
		return !Row.RequiresTag.IsValid() || State.HasTag(Row.RequiresTag);
	}

	bool UsesAlt(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State)
	{
		return Row.AltOutputTag.IsValid() && State.HasTag(Row.AltOutputTag) && !Row.AltOutput.IsEmpty();
	}

	FText ResolveOutput(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State)
	{
		return UsesAlt(Row, State) ? Row.AltOutput : Row.Output;
	}
}
