#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DesktopSessionComponent.generated.h"
class UDesktopComputerProfile;
class UDesktopContext;
class UDesktopWidget;
class UDesktopWindowManager;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDesktopSessionClosed);

UCLASS(ClassGroup=(UI),meta=(BlueprintSpawnableComponent))
class DESKTOPUI_API UDesktopSessionComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UDesktopSessionComponent();
    UFUNCTION(BlueprintCallable,Category="Desktop") bool OpenDesktop(UDesktopComputerProfile* Profile,UObject* DataProvider=nullptr);
    UFUNCTION(BlueprintCallable,Category="Desktop") void CloseDesktop();
    UFUNCTION(BlueprintPure,Category="Desktop") UDesktopWindowManager* GetWindowManager() const { return Manager; }
    UFUNCTION(BlueprintPure,Category="Desktop") bool IsDesktopOpen() const { return Desktop!=nullptr; }
    // Set false when the caller owns a different exit input mode; use OnDesktopClosed to restore it.
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Desktop") bool bRestoreGameOnlyInput=true;
    UPROPERTY(BlueprintAssignable,Category="Desktop") FDesktopSessionClosed OnDesktopClosed;
protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    UPROPERTY(Transient) TObjectPtr<UDesktopWidget> Desktop;
    UPROPERTY(Transient) TObjectPtr<UDesktopWindowManager> Manager;
    UPROPERTY(Transient) TObjectPtr<UDesktopContext> Context;
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UObject>> RetainedProviders;
    bool bSavedCursor=false,bSuppressedInput=false,bClosing=false;
    TWeakPtr<SWidget> PreviousFocus;
    uint32 SlateUserIndex=0;
};
