#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "OperatingSystemComponent.generated.h"

class APlayerController;
class UApplicationBase;
class UApplicationDefinition;
class UApplicationManager;
class UWindowManager;
class UCanvasPanel;
class UWindowFrameWidget;
class UTexture2D;
class UDataTable;
class UMailAttentionWatcher;
class UMailApplication;
class UAudioComponent;
class USoundBase;

UENUM(BlueprintType)
enum class EComputerSessionState : uint8
{
	Off,
	Locked,
	SignedIn
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOperatingSystemApplicationsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FComputerSessionChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FComputerUnreadMailChanged, bool, bHasUnreadMail);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ARCH_OF_A_DEAD_SER_API UOperatingSystemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOperatingSystemComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System")
	TArray<TObjectPtr<UApplicationDefinition>> ApplicationDefinitions;

	/** Identifies this computer for per-computer content such as mail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System", meta = (Categories = "Computer"))
	FGameplayTag ComputerId;

	/** Who uses this station, e.g. "Dave". Mail shows it as dave@bcl.com. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System")
	FString StationUserName;

	/** The station user's company address, or empty when no user is set. */
	UFUNCTION(BlueprintPure, Category = "Operating System")
	FString GetEmailAddress() const;

	/** "Dave Ingram" -> "dave.ingram@bcl.com"; blank -> empty. */
	UFUNCTION(BlueprintPure, Category = "Operating System")
	static FString MakeEmailAddress(const FString& UserName);

	/** Desktop wallpaper for this computer. Leave empty for the default BINUX wallpaper. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System|Desktop")
	TObjectPtr<UTexture2D> Wallpaper;

	/** Widget class wrapping every app window (title bar, close button, content). */
	UPROPERTY(EditAnywhere, Category = "Operating System")
	TSubclassOf<UWindowFrameWidget> WindowFrameClass;

	/** The OS screen calls this with its window layer on construct, and with null on destruct. */
	UFUNCTION(BlueprintCallable, Category = "Operating System")
	void SetWindowHost(UCanvasPanel* Host);

	/** Disable this to start a session explicitly for the player interacting with this computer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System")
	bool bStartOnBeginPlay = true;

	/** In-game puzzle password. When empty on an existing BP_ComputerScreen, use its LoginPassword. */
	UPROPERTY(EditAnywhere, Category = "Operating System|Login")
	FString LoginPassword;

	/** No login screen: the session starts signed in and logging out only closes the apps. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System|Login", meta = (DisplayName = "No Password"))
	bool bNoPassword = false;

	/** With no explicit player, use the owning player controller or the first local player. */
	UFUNCTION(BlueprintCallable, Category = "Operating System")
	void StartOS(APlayerController* Player = nullptr);

	UFUNCTION(BlueprintCallable, Category = "Operating System")
	void ShutdownOS();

	UFUNCTION(BlueprintCallable, Category = "Operating System|Login")
	bool TryLogin(const FString& EnteredPassword);

	UFUNCTION(BlueprintCallable, Category = "Operating System|Login")
	void LogOut();

	UFUNCTION(BlueprintPure, Category = "Operating System|Login")
	EComputerSessionState GetSessionState() const { return SessionState; }

	UPROPERTY(BlueprintAssignable, Category = "Operating System|Login")
	FComputerSessionChanged OnSessionStateChanged;

	/** Launch a new instance or bring its existing window to the front. */
	UFUNCTION(BlueprintCallable, Category = "Operating System")
	bool LaunchApplication(FName AppId);

	UFUNCTION(BlueprintCallable, Category = "Operating System")
	bool CloseApplication(FName AppId);

	/** Hides the app's window without closing the app. LaunchApplication restores it. */
	UFUNCTION(BlueprintCallable, Category = "Operating System")
	bool MinimizeApplication(FName AppId);

	UFUNCTION(BlueprintPure, Category = "Operating System")
	bool IsRunning() const { return SessionState != EComputerSessionState::Off; }

	UFUNCTION(BlueprintPure, Category = "Operating System")
	UApplicationBase* FindApplication(FName AppId) const;

	UFUNCTION(BlueprintPure, Category = "Operating System")
	FName GetActiveApplicationId() const;

	UPROPERTY(BlueprintAssignable, Category = "Operating System")
	FOperatingSystemApplicationsChanged OnApplicationsChanged;

	/** Valid installed application definitions, in configured order. Available in any session state. */
	UFUNCTION(BlueprintPure, Category = "Operating System")
	TArray<UApplicationDefinition*> GetInstalledApplications() const;

	/** Unread mail for this computer, computed without the Mail app running. 0 when Mail isn't installed. */
	UFUNCTION(BlueprintPure, Category = "Operating System|Mail")
	int32 GetUnreadMailCount() const;

	/** True while this station has mail the player hasn't read. Works whether or not the OS session runs. */
	UFUNCTION(BlueprintPure, Category = "Operating System|Mail")
	bool HasUnreadMail() const;

	/** Fires when the station goes from no unread mail to some, or back. Drives the world monitor image. */
	UPROPERTY(BlueprintAssignable, Category = "Operating System|Mail")
	FComputerUnreadMailChanged OnUnreadMailChanged;

	/** Quiet fan and drive hum the computer makes while it has power. Starts at a random point so stations don't play in step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System|Sound")
	TObjectPtr<USoundBase> HumSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System|Sound", meta = (ClampMin = "0"))
	float HumVolume = 1.f;

	/** Played when a password is accepted: the drive gets busy as the desktop loads. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Operating System|Sound")
	TObjectPtr<USoundBase> LoginSound;

	/** The power is gone: the hum stops for good. */
	void StopHum();

	/** Desktop badge number for an installed app: unread mail for Mail, unacknowledged alerts for Monitoring, else 0. */
	UFUNCTION(BlueprintPure, Category = "Operating System")
	int32 GetAppBadgeCount(FName AppId) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UApplicationManager> ApplicationManager;

	UPROPERTY(Transient)
	TObjectPtr<UWindowManager> WindowManager;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> WindowHost;

	UPROPERTY(Transient)
	TObjectPtr<UMailAttentionWatcher> MailWatcher;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> HumAudio;

	TWeakObjectPtr<APlayerController> SessionPlayer;
	EComputerSessionState SessionState = EComputerSessionState::Off;
	bool bChangingApplications = false;
	bool bShutdownRequested = false;
	bool bLogoutRequested = false;

	void ApplyStationAppearance(UCanvasPanel* Host) const;
	/** The installed Mail app's class defaults, or null when Mail isn't installed. */
	const UMailApplication* FindMailDefaults() const;
	/** The installed Mail app's table, or null when Mail isn't installed. */
	UDataTable* FindMailTable() const;
	APlayerController* ResolvePlayer() const;
	void RequestWindowActivation(FName AppId);
	void FinishApplicationOperation();
	void StartHum();
	void PlayLoginSound() const;
};
