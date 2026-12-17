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

	/**
	 * First launch: the engine starts a fresh install at Epic, which a low-end PC (GTX 1050 Ti, integrated graphics)
	 * runs at a few frames a second. A short hardware benchmark picks Low, Medium or High instead.
	 * Synth benchmark scores: 100 is the engine's reference PC; a GTX 1050 Ti scores roughly 100 to 150.
	 * The engine's own thresholds (18, 42, 115) would give that card Epic, so the project's are higher.
	 */
	static constexpr float AutoMediumGPUScore = 180.f;
	static constexpr float AutoHighGPUScore = 330.f;
	/** A slow CPU (old dual or quad core) stays at Low or Medium: shadows and view distance cost it draw calls. */
	static constexpr float AutoMediumCPUScore = 40.f;
	static constexpr float AutoHighCPUScore = 80.f;
	/** Epic costs about 2.5 ms more than High for little gain in the office, so it is never picked for the player. */
	static constexpr int32 AutoMaxLevel = 2;
	/** A failed benchmark (score 0, no GPU timer) gives Medium. */
	static constexpr int32 AutoFallbackLevel = 1;
	/** A fresh install caps the frame rate here, so the menu does not run the GPU flat out. 0 is no cap. */
	static constexpr float AutoFrameRateLimit = 120.f;

	/** True only on a fresh install: never benchmarked, no quality the player saved, and a real renderer. */
	static bool ShouldAutoDetect(float LastGPUBenchmarkScore, bool bHasSavedQuality, bool bCanRender);

	/** One overall quality level (0 Low to AutoMaxLevel) for these benchmark scores, never Custom. */
	static int32 ChooseAutoQuality(float GPUScore, float CPUScore);

	/** True if GameUserSettings.ini already holds a quality level, chosen by the player or by an earlier detect. */
	static bool HasSavedQuality();

	/**
	 * Runs the benchmark and applies the level it picks, if ShouldAutoDetect allows it. bSave false keeps the
	 * player's settings file untouched (tests). Returns the level applied, or -1 if nothing was done.
	 */
	int32 RunFirstLaunchAutoDetect(bool bSave);

	/** Applies an auto-detected level for these scores: quality, frame cap, and the scores so it never runs again. */
	int32 ApplyAutoQuality(float GPUScore, float CPUScore);
};
