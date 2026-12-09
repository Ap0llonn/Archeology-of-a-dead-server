#pragma once

#include "CoreMinimal.h"
#include "AudioDeviceHandle.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameOverSubsystem.generated.h"

class APlayerController;
class UStaticMeshComponent;
class UGameOverWidget;

/**
 * The losing end of the shift: at the 10:00 reboot the power fails. Lamps, computers and every sound cut out,
 * leaving faint daylight. The player can walk around for DarknessSeconds, then the Game Over screen shows.
 * When legacy01 goes down with nothing left depending on it, UEndingSubsystem plays instead.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UGameOverSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float DarknessSeconds = 10.f;

	/** True from the power failure or the winning ending on: nothing electrical should make a sound of its own. */
	static bool IsPowerOut(const UObject* WorldContextObject);

	/** Power failure, then the Game Over screen. Only the first call counts. */
	UFUNCTION(BlueprintCallable, Category = "Game Over")
	void StartPowerFailure();

	/** Start the shift over. */
	void Retry();

	void ReturnToMenu();

	/** Leave the computer or terminal in use, and keep every one from being used again. */
	void CutComputers();

	/** No more input, and no widgets on screen. */
	void TakeControlFromPlayer(APlayerController& Player);

	/** The mouse and the keys go to this screen, and its buttons work. */
	void GiveControlTo(UGameOverWidget& InScreen, APlayerController& Player);

	/** Whether it has small lights or a screen of its own, lamps not included. */
	static bool HasPoweredMaterial(const UStaticMeshComponent& Mesh);

	/** Turns those off. */
	static void CutPower(UStaticMeshComponent& Mesh);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UGameOverWidget> Screen;

	/** Muted while valid. */
	FAudioDeviceHandle MutedAudio;
	FTimerHandle ScreenTimer;
	FDelegateHandle DeadlineHandle;
	bool bStarted = false;
	bool bWon = false;

	void HandleDeadline(bool bProductionSurvived);
	void CutLights();
	void MuteSound();
	void RestoreSound();
	void ShowScreen();
	/** Forget this shift's progress and load a map. */
	void Leave(FName Map);
};
