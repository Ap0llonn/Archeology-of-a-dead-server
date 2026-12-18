#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TerminalTypes.h"
#include "TerminalOsComponent.generated.h"

class UDataTable;
class UInvestigationStateSubsystem;
class UTerminalBroadcastSubsystem;
class UMaintenanceRebootSubsystem;
struct FTerminalBroadcast;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTerminalChanged);

/** Session core of the server-room terminal: transcript, host, password prompt and built-in commands. */
UCLASS(Blueprintable, ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ARCH_OF_A_DEAD_SER_API UTerminalOsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Terminal command rows (FTerminalCommand). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	TObjectPtr<UDataTable> Commands;

	/** Remote host rows (FTerminalHost). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	TObjectPtr<UDataTable> Hosts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FString LocalHostName = TEXT("srv-console");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Terminal")
	FString UserName = TEXT("amino");

	/** Clears the session and shows the banner. Reached story tags are kept. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void Boot();

	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void SubmitInput(const FString& Raw);

	/** The commands the player has found. Empty in hardcore mode, where 'help' and the notebook list nothing. */
	UFUNCTION(BlueprintPure, Category = "Terminal")
	TArray<FTerminalNotebookEntry> GetNotebook() const;

	/** Hardcore mode (Settings > Hardcore mode, or the Hardcore difficulty): the terminal shows no list of commands. */
	UFUNCTION(BlueprintPure, Category = "Terminal")
	bool IsHardcore() const;

	UFUNCTION(BlueprintPure, Category = "Terminal")
	const TArray<FTerminalLine>& GetTranscript() const { return Transcript; }

	UFUNCTION(BlueprintPure, Category = "Terminal")
	FString GetPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Terminal")
	bool IsAwaitingPassword() const { return bAwaitingPassword; }

	UFUNCTION(BlueprintPure, Category = "Terminal")
	FName GetCurrentHost() const { return CurrentHost; }

	UPROPERTY(BlueprintAssignable, Category = "Terminal")
	FTerminalChanged OnTranscriptChanged;

	UPROPERTY(BlueprintAssignable, Category = "Terminal")
	FTerminalChanged OnNotebookChanged;

	FSimpleMulticastDelegate OnTranscriptChangedNative;
	FSimpleMulticastDelegate OnNotebookChangedNative;

	void InitializeForTest(UDataTable* InCommands, UDataTable* InHosts, UInvestigationStateSubsystem* InState);

	/** Tests set hardcore here so the player's own setting does not change their result. */
	void SetHardcoreForTest(bool bValue);

	/** Receive wall messages from this broadcast channel. BeginPlay uses the world's; tests pass their own. */
	void ListenToBroadcasts(UTerminalBroadcastSubsystem* InBroadcasts);

	/** Source of the 10:00 reboot notice and commands. BeginPlay uses the world's; tests pass their own. */
	void UseMaintenance(UMaintenanceRebootSubsystem* InMaintenance);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Bind(UInvestigationStateSubsystem* InState);
	void Unbind();
	void StopListeningToBroadcasts();
	void HandleBroadcast(const FTerminalBroadcast& Broadcast);
	void HandleTagAdded(FGameplayTag Tag);
	bool TryMaintenanceCommand(const FString& Normalized);

	void AddLine(const FString& Text, ETerminalLineKind Kind);
	void AddLines(const FString& Text, ETerminalLineKind Kind);
	void BroadcastTranscript();
	void BroadcastNotebook();
	void HandleStateChanged();
	void TryConnect(const FString& Target);
	void ConnectTo(FName Host, const FTerminalHost& Row);
	void HandlePassword(const FString& Raw);

	UPROPERTY()
	TObjectPtr<UInvestigationStateSubsystem> State;

	UPROPERTY(Transient)
	TArray<FTerminalLine> Transcript;

	FName CurrentHost = TEXT("Local");
	FName PendingHost = NAME_None;
	bool bAwaitingPassword = false;

	FDelegateHandle ContentReadHandle;
	FDelegateHandle TagAddedHandle;

	TWeakObjectPtr<UTerminalBroadcastSubsystem> Broadcasts;
	FDelegateHandle BroadcastHandle;

	TWeakObjectPtr<UMaintenanceRebootSubsystem> Maintenance;

	TOptional<bool> HardcoreOverride;
	FDelegateHandle HardcoreHandle;
};
