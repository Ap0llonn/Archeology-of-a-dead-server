#pragma once

#include "CoreMinimal.h"
#include "WindowManager.generated.h"

class APlayerController;
class UApplicationBase;
class UApplicationDefinition;
class UApplicationWidgetBase;
class UCanvasPanel;

DECLARE_DELEGATE_OneParam(FOnOSWindowActivationRequested, FName);

/** Owns one computer's UMG window stack within a local player's viewport. */
UCLASS(BlueprintType)
class ARCH_OF_A_DEAD_SER_API UWindowManager : public UObject
{
	GENERATED_BODY()

public:
	bool ShowWindow(APlayerController* Player, UApplicationDefinition* Definition, UApplicationBase* App);
	void CloseWindow(FName AppId);
	void Shutdown();

	UFUNCTION(BlueprintPure, Category = "Operating System|Windows")
	FName GetFrontWindowId() const;

	UFUNCTION(BlueprintPure, Category = "Operating System|Windows")
	UApplicationWidgetBase* FindWindow(FName AppId) const;

	FOnOSWindowActivationRequested OnActivationRequested;

private:
	bool EnsureWindowLayer(APlayerController* Player);
	void RequestActivation(FName AppId);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> WindowLayer;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UApplicationWidgetBase>> Windows;

	TArray<FName> WindowOrder;
};
