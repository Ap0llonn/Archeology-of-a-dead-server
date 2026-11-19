#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "DesktopDemoController.generated.h"
class UDesktopSessionComponent;
class UDesktopComputerProfile;

UCLASS(Blueprintable)
class DESKTOPUI_API ADesktopDemoController : public APlayerController
{
    GENERATED_BODY()
public:
    ADesktopDemoController();
    UPROPERTY(VisibleAnywhere,BlueprintReadOnly,Category="Desktop") TObjectPtr<UDesktopSessionComponent> DesktopSession;
    UFUNCTION(BlueprintCallable,Category="Desktop") void ToggleDesktop();
protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
private:
    void InteractWithComputer();
    UPROPERTY(Transient) TObjectPtr<UDesktopComputerProfile> DemoProfile;
};
UCLASS()
class DESKTOPUI_API ADesktopDemoGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ADesktopDemoGameMode();
};
