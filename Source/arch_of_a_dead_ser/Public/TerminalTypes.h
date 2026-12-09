#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "TerminalTypes.generated.h"

UENUM(BlueprintType)
enum class ETerminalHostAccess : uint8
{
	Denied,
	Password
};

/** One terminal command. The row name is the CommandId. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FTerminalCommand : public FTableRowBase
{
	GENERATED_BODY()

	/** "Local" or a host key from the terminal host table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FName Host = TEXT("Local");

	/** The exact command line, e.g. "ssh legacy01". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FString Command;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	TArray<FString> Aliases;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (MultiLine = true))
	FText Output;

	/** Shown instead of Output once AltOutputTag is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (MultiLine = true))
	FText AltOutput;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (Categories = "Incident"))
	FGameplayTag AltOutputTag;

	/** Known from the start, without being revealed by content. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	bool bAlwaysKnown = false;

	/** Content keys that reveal this command, e.g. "Mail/Dan_Legacy01Access", "Wiki/ServerTroubleshooting". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	TArray<FName> RevealedBy;

	/** Commands revealed when this one is run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	TArray<FName> RevealsCommands;

	/** Reached when this command is run. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FGameplayTag ReachesTag;

	/** Until this tag is reached the command only prints BlockedOutput: it reaches and reveals nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (Categories = "Incident"))
	FGameplayTag RequiresTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (MultiLine = true))
	FText BlockedOutput;

	/** Reached instead of ReachesTag when AltOutput is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (Categories = "Incident"))
	FGameplayTag AltReachesTag;

	/** Commands revealed as well when AltOutput is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	TArray<FName> AltRevealsCommands;

	/** Where the player learned it, shown in the notebook. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FText SourceLabel;
};

/** One remote host reachable from a terminal. The row name is the host key. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FTerminalHost : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	ETerminalHostAccess Access = ETerminalHostAccess::Denied;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FString Password;

	/** Until this tag is reached, the host answers "Host not found". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FGameplayTag ArrivalTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal", meta = (MultiLine = true))
	FText Banner;

	/** Reached on the first successful login; once reached, the host stops asking for a password. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	FGameplayTag UnlockTag;
};

UENUM(BlueprintType)
enum class ETerminalLineKind : uint8
{
	Input,
	Output,
	Error,
	System,
	/** Pushed by the server, not asked for (wall messages such as the patch-agent countdown). */
	Broadcast
};

USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FTerminalLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FText Text;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	ETerminalLineKind Kind = ETerminalLineKind::Output;
};

USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FTerminalNotebookEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FName CommandId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FString Command;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FText SourceLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	bool bNew = false;
};
