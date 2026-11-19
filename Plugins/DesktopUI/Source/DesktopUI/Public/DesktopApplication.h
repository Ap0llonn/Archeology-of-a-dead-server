#pragma once
#include "CoreMinimal.h"
#include "DesktopTemplateWidget.h"
#include "DesktopTypes.h"
#include "DesktopApplication.generated.h"
class UDesktopWindowManager;
class UDesktopApplicationDefinition;
class UDesktopWindowFrame;
class UCanvasPanel;

UCLASS(Abstract, Blueprintable)
class DESKTOPUI_API UDesktopApplication : public UDesktopTemplateWidget
{
    GENERATED_BODY()
public:
    UDesktopApplication(const FObjectInitializer& Initializer);
    UFUNCTION(BlueprintCallable, Category="Application|Window") void RequestClose();
    UFUNCTION(BlueprintCallable, Category="Application|Window") void RequestFocus();
    UFUNCTION(BlueprintCallable, Category="Application|Window") void RequestMinimize();
    UFUNCTION(BlueprintCallable, Category="Application|Window") void RequestRestore();
    UFUNCTION(BlueprintCallable, Category="Application|Window") void RequestMove(FVector2D Position);
    UFUNCTION(BlueprintCallable, Category="Application|Window") void RequestResize(FVector2D Size);
    UFUNCTION(BlueprintPure, Category="Application") FGuid GetInstanceId() const { return InstanceId; }
    UFUNCTION(BlueprintPure, Category="Application") FName GetApplicationId() const;
    UFUNCTION(BlueprintPure, Category="Application") UDesktopContext* GetComputerContext() const { return Context; }
    UFUNCTION(BlueprintPure, Category="Application|Window") FVector2D GetWindowPosition() const { return Position; }
    UFUNCTION(BlueprintPure, Category="Application|Window") FVector2D GetWindowSize() const { return Size; }
    UFUNCTION(BlueprintPure, Category="Application|Window") EDesktopWindowState GetWindowState() const { return State; }
    UFUNCTION(BlueprintNativeEvent, Category="Application|Lifecycle") void OnApplicationOpened(UDesktopContext* InContext);
    UFUNCTION(BlueprintNativeEvent, Category="Application|Lifecycle") void OnApplicationActivated();
    UFUNCTION(BlueprintNativeEvent, Category="Application|Lifecycle") void OnApplicationDeactivated();
    UFUNCTION(BlueprintNativeEvent, Category="Application|Lifecycle") void OnApplicationClosing();
    UFUNCTION(BlueprintNativeEvent, Category="Application|Lifecycle") void OnApplicationClosed();
    UFUNCTION(BlueprintNativeEvent, Category="Application|Input") UWidget* GetPreferredFocusTarget();

    bool InitializeApplication(UDesktopWindowManager* Owner, UDesktopContext* InContext,
        UDesktopApplicationDefinition* InDefinition, FGuid Id, TSubclassOf<UDesktopWindowFrame> FrameClass, UCanvasPanel* Canvas);
    void ApplyWindow(FVector2D InPosition, FVector2D InSize, bool bMinimized, int32 ZOrder);
    void ApplyActive(bool bValue, bool bKeyboardFocus);
    void FinishClose();
    void CancelPointerGesture();
    void BeginPointerGesture(const FPointerEvent& Event, bool bResize);
    void UpdatePointerGesture(const FPointerEvent& Event);
    bool IsPointerGestureActive() const { return bPointerGesture; }
    UDesktopWindowFrame* GetFrame() const { return Frame; }
private:
    friend class UDesktopWindowManager;
    UPROPERTY(Transient) TWeakObjectPtr<UDesktopWindowManager> Manager;
    UPROPERTY(Transient) TObjectPtr<UDesktopContext> Context;
    UPROPERTY(Transient) TObjectPtr<UDesktopApplicationDefinition> Definition;
    UPROPERTY(Transient) TObjectPtr<UDesktopWindowFrame> Frame;
    UPROPERTY(Transient) FGuid InstanceId;
    FVector2D Position, Size, PointerStart, GesturePosition, GestureSize;
    EDesktopWindowState State = EDesktopWindowState::Closed;
    bool bActive = false, bPointerGesture = false, bResizeGesture = false;
};
