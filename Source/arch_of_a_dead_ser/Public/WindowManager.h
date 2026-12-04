#pragma once

#include "CoreMinimal.h"
#include "WindowManager.generated.h"

class APlayerController;
class UApplicationBase;
class UApplicationDefinition;
class UApplicationWidgetBase;
class UCanvasPanel;
class UWindowFrameWidget;

DECLARE_DELEGATE_OneParam(FOnOSWindowActivationRequested, FName);
DECLARE_DELEGATE_OneParam(FOnOSWindowCloseRequested, FName);
DECLARE_DELEGATE_OneParam(FOnOSWindowMinimizeRequested, FName);

/** Owns one computer's window frames, hosted in a canvas the OS screen provides. */
UCLASS(BlueprintType)
class ARCH_OF_A_DEAD_SER_API UWindowManager : public UObject
{
	GENERATED_BODY()

public:
	/** Creates the app widget for Player (or reuses it), frames it and brings it to the front. */
	bool ShowWindow(APlayerController* Player, UApplicationDefinition* Definition, UApplicationBase* App);

	/** Frames an existing app widget in the host. False without a host or frame class, or if AppId is already open. */
	bool AddWindow(FName AppId, const FText& Title, UApplicationWidgetBase* AppWidget, FVector2D Size, bool bFullscreen);

	void CloseWindow(FName AppId);

	/** Hides the frame and sends it behind the others. ShowWindow restores it. */
	void MinimizeWindow(FName AppId);
	bool IsMinimized(FName AppId) const { return MinimizedWindows.Contains(AppId); }
	void Shutdown();

	/** New host: re-add open frames in order and place. Null: detach frames but keep them. */
	void SetHost(UCanvasPanel* InHost);
	UCanvasPanel* GetHost() const { return Host; }

	UFUNCTION(BlueprintPure, Category = "Operating System|Windows")
	FName GetFrontWindowId() const;

	/** Topmost window that is not minimized, or None. */
	FName GetFrontVisibleWindowId() const;

	UFUNCTION(BlueprintPure, Category = "Operating System|Windows")
	UApplicationWidgetBase* FindWindow(FName AppId) const;

	UWindowFrameWidget* FindFrame(FName AppId) const { return Frames.FindRef(AppId); }

	UPROPERTY()
	TSubclassOf<UWindowFrameWidget> FrameClass;

	FOnOSWindowActivationRequested OnActivationRequested;
	FOnOSWindowCloseRequested OnCloseRequested;
	FOnOSWindowMinimizeRequested OnMinimizeRequested;

private:
	struct FPlacement
	{
		FVector2D Position = FVector2D::ZeroVector;
		FVector2D Size = FVector2D(900, 600);
		bool bFullscreen = false;
	};

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Host;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UWindowFrameWidget>> Frames;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UApplicationWidgetBase>> Windows;

	TMap<FName, FPlacement> Placements;
	TArray<FName> WindowOrder;
	TSet<FName> MinimizedWindows;

	void AttachFrame(FName AppId);
	void SavePlacements();
	void BringToFront(FName AppId);
	void ApplyZOrder();
	void RequestActivation(FName AppId);
};
