#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "PauseMenuSubsystem.generated.h"

class FPauseKeyListener;
class UPauseMenuWidget;
class USettingsWidget;

/**
 * Esc while walking around the office pauses the game (the shift clock with it) and shows UPauseMenuWidget.
 * Esc stays with whatever has the keyboard otherwise: a computer, a terminal, the inventory.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPauseMenuSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Pause Menu")
	void Open();

	UFUNCTION(BlueprintCallable, Category = "Pause Menu")
	void Resume();

	UFUNCTION(BlueprintPure, Category = "Pause Menu")
	bool IsOpen() const { return Menu != nullptr; }

	/** Walking around with nothing else on screen and no ending under way. */
	bool CanOpen() const;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> Menu;

	/** Settings opened from the pause menu, which hides until it closes. */
	UPROPERTY(Transient)
	TObjectPtr<USettingsWidget> Settings;

	ESlateVisibility MenuVisibility = ESlateVisibility::Visible;

	TSharedPtr<FPauseKeyListener> KeyListener;

	void OpenSettings();
	void SettingsClosed();
	void NewGame();
	void ReturnToMenu();
};
