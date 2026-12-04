#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TerminalSession.generated.h"

class UTerminalBroadcastSubsystem;
struct FTerminalBroadcast;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTerminalSessionChanged);
DECLARE_MULTICAST_DELEGATE(FTerminalSessionChangedNative);

/**
 * Text state of one terminal: the output scrollback and the line being typed. Output can
 * arrive at any time (broadcasts); the typed line is kept, so the widget always draws the
 * scrollback first and the prompt plus PendingInput below it.
 */
UCLASS(BlueprintType)
class ARCH_OF_A_DEAD_SER_API UTerminalSession : public UObject
{
	GENERATED_BODY()

public:
	/** Connect to a host and start receiving its broadcasts. Passing None disconnects. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void Connect(FName InHost);

	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void Disconnect() { Connect(NAME_None); }

	UFUNCTION(BlueprintPure, Category = "Terminal")
	FName GetHost() const { return Host; }

	UFUNCTION(BlueprintPure, Category = "Terminal")
	const TArray<FString>& GetLines() const { return Lines; }

	/** Scrollback joined with line breaks, for a single text block. */
	UFUNCTION(BlueprintPure, Category = "Terminal")
	FString GetOutputText() const;

	UFUNCTION(BlueprintPure, Category = "Terminal")
	const FString& GetPendingInput() const { return PendingInput; }

	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void SetPendingInput(const FString& Text);

	/** Echoes "$ <input>" into the scrollback, clears the input and returns what was typed. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	FString SubmitInput();

	/** Append command output. Splits on \n. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void AppendOutput(const FString& Text);

	/** Show a broadcast the way wall(1) does. The typed line is untouched. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void ShowBroadcast(const FTerminalBroadcast& Broadcast);

	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void Clear();

	/** Oldest lines are dropped past this count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	int32 MaxLines = 500;

	UFUNCTION(BlueprintPure, Category = "Terminal")
	static FString GetPrompt() { return TEXT("$ "); }

	/** Fires on any change to the scrollback or the typed line. */
	UPROPERTY(BlueprintAssignable, Category = "Terminal")
	FTerminalSessionChanged OnChanged;

	FTerminalSessionChangedNative OnChangedNative;

	/** Listen to a specific broadcast subsystem. Connect() does this with the world's; tests pass their own. */
	void ListenTo(UTerminalBroadcastSubsystem* Broadcasts);

	virtual void BeginDestroy() override;

private:
	FName Host;
	TArray<FString> Lines;
	FString PendingInput;

	TWeakObjectPtr<UTerminalBroadcastSubsystem> ListenedBroadcasts;
	FDelegateHandle BroadcastHandle;

	void AddLines(const FString& Text);
	void NotifyChanged();
	void HandleBroadcast(const FTerminalBroadcast& Broadcast);
	void StopListening();
};
