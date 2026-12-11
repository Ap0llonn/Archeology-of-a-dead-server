#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "DeadServerUserSettings.generated.h"

/**
 * The player's settings, saved in GameUserSettings.ini next to the engine's own (graphics quality, window mode),
 * so they survive between launches. Set as the project's GameUserSettingsClassName in DefaultEngine.ini.
 */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class ARCH_OF_A_DEAD_SER_API UDeadServerUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float MinSensitivity = 0.2f;
	static constexpr float MaxSensitivity = 3.f;

	/** The engine's settings object, or null if the project points to another class. */
	static UDeadServerUserSettings* Get();

	/** Multiplies camera look from the mouse, the trackpad and a gamepad. 1 is unchanged. */
	UPROPERTY(config)
	float MouseSensitivity = 1.f;

	/** Moving the mouse up looks down. */
	UPROPERTY(config)
	bool bInvertY = false;

	/** 0 to 1. */
	UPROPERTY(config)
	float MasterVolume = 1.f;

	/** 0 to 1: sounds in SC_Music (menu, tension and ending music). */
	UPROPERTY(config)
	float MusicVolume = 1.f;

	/** 0 to 1: everything else, which falls in SC_Effects (the project's default sound class). */
	UPROPERTY(config)
	float EffectsVolume = 1.f;

	/** Hardcore mode: no hints. After the first shift the objective only says "Fix the issue". Change it with SetHardcore. */
	UPROPERTY(config)
	bool bHardcore = false;

	/** Raised when bHardcore changes, so the objectives can follow at once, even mid-game. */
	static FSimpleMulticastDelegate OnHardcoreChanged;

	void SetHardcore(bool bValue);

	virtual void SetToDefaults() override;

	void SetMouseSensitivity(float Value) { MouseSensitivity = FMath::Clamp(Value, MinSensitivity, MaxSensitivity); }
	void SetMasterVolume(float Value) { MasterVolume = FMath::Clamp(Value, 0.f, 1.f); }
	void SetMusicVolume(float Value) { MusicVolume = FMath::Clamp(Value, 0.f, 1.f); }
	void SetEffectsVolume(float Value) { EffectsVolume = FMath::Clamp(Value, 0.f, 1.f); }

	/** The look input after sensitivity and Invert Y. Y is the pitch axis. */
	static FVector ApplyLook(const FVector& Look, float Sensitivity, bool bInvert);

	/** Puts the volumes on the audio device that plays WorldContext's world. Called when each level starts too. */
	void ApplyVolumes(const UObject* WorldContext) const;
};
