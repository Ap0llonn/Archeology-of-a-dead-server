#pragma once
#include "CoreMinimal.h"
#include "DesktopWindowModel.h"
#include "DesktopTypes.h"
#include "DesktopWindowManager.generated.h"
class UDesktopApplication;
class UDesktopApplicationDefinition;
class UDesktopComputerProfile;
class UDesktopWidget;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDesktopWindowsChanged);

UCLASS(BlueprintType)
class DESKTOPUI_API UDesktopWindowManager : public UObject
{
    GENERATED_BODY()
public:
    bool Initialize(APlayerController* Player, UDesktopComputerProfile* Profile, UDesktopContext* InContext, UDesktopWidget* InDesktop);
    UFUNCTION(BlueprintCallable, Category="Desktop") UDesktopApplication* OpenApplication(FName AppId);
    UFUNCTION(BlueprintCallable, Category="Desktop") void CloseWindow(FGuid Id);
    UFUNCTION(BlueprintCallable, Category="Desktop") void FocusWindow(FGuid Id);
    UFUNCTION(BlueprintCallable, Category="Desktop") void MinimizeWindow(FGuid Id);
    UFUNCTION(BlueprintCallable, Category="Desktop") void RestoreWindow(FGuid Id);
    UFUNCTION(BlueprintCallable, Category="Desktop") void MoveWindow(FGuid Id, FVector2D Position);
    UFUNCTION(BlueprintCallable, Category="Desktop") void ResizeWindow(FGuid Id, FVector2D Size);
    UFUNCTION(BlueprintCallable, Category="Desktop") void Shutdown();
    UFUNCTION(BlueprintPure, Category="Desktop") TArray<UDesktopApplication*> GetWindows() const;
    UFUNCTION(BlueprintPure, Category="Desktop") TArray<UDesktopApplicationDefinition*> GetDefinitions() const;
    UFUNCTION(BlueprintPure, Category="Desktop") UDesktopApplication* GetActiveApplication() const;
    UFUNCTION(BlueprintPure, Category="Desktop") UDesktopApplication* FindWindow(FGuid Id) const;
    UFUNCTION(BlueprintPure, Category="Desktop") FText GetLastError() const { return LastError; }
    UPROPERTY(BlueprintAssignable, Category="Desktop") FDesktopWindowsChanged OnWindowsChanged;
    void SetWorkArea(FVector2D Size);
    FGeometry GetWorkAreaGeometry() const;
    FName GetComputerId() const;
private:
    UDesktopApplication* OpenApplicationNow(FName AppId);
    void Synchronize(bool bKeyboardFocus = false,bool bNotify = true);
    void Transition(TFunction<void()> Action);
    void SetError(const FString& Message);
    uint64 KeyFor(FGuid Id) const;
    UPROPERTY(Transient) TObjectPtr<APlayerController> OwningPlayer;
    UPROPERTY(Transient) TObjectPtr<UDesktopContext> Context;
    UPROPERTY(Transient) TObjectPtr<UDesktopComputerProfile> ComputerProfile;
    UPROPERTY(Transient) TObjectPtr<UDesktopWidget> Desktop;
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UDesktopApplicationDefinition>> Definitions;
    UPROPERTY(Transient) TMap<FGuid,TObjectPtr<UDesktopApplication>> Applications;
    UPROPERTY(Transient) FText LastError;
    TMap<FGuid,uint64> Keys;
    DesktopUIModel::Model Model;
    TArray<TFunction<void()>> Pending;
    bool bTransition = false, bShuttingDown = false;
};
