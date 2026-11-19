#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DesktopComputer.generated.h"
class UDesktopComputerProfile;
class APlayerController;

UCLASS(Blueprintable)
class DESKTOPUI_API ADesktopComputer : public AActor
{
    GENERATED_BODY()
public:
    ADesktopComputer();
    UPROPERTY(EditAnywhere,BlueprintReadOnly,Category="Computer") TObjectPtr<UDesktopComputerProfile> Profile;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Computer") TObjectPtr<UObject> DataProvider;
    UFUNCTION(BlueprintCallable,Category="Computer") bool Interact(APlayerController* Player);
};
