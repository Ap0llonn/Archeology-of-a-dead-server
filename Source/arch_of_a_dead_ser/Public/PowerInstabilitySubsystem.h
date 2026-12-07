#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PowerInstabilitySubsystem.generated.h"

class APostProcessVolume;
class UAudioComponent;
class UMaterialInstanceDynamic;

/**
 * The last ten in-world minutes before the 10:00 reboot: the ceiling lights flicker more and more,
 * steady before 09:50 and from 10:00 on.
 * The wall clocks tick very softly at the start of the shift, then louder and louder.
 * Finds the lights by their mesh and material (M_Light) and the clocks by their tick sound, so nothing has
 * to be placed or set up in the level.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPowerInstabilitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float WarningMinutes = 10.f;
	/** Tick volume when the shift starts, relative to the volume set on the clock: barely there. */
	static constexpr float StartTickVolumeScale = 0.1f;
	/** Tick volume at 10:00, relative to the volume set on the clock. */
	static constexpr float MaxTickVolumeScale = 3.f;

	/** 0 before 09:50, rising to 1 just before 10:00, then 0 again. */
	static float ComputeInstability(float PreciseMinuteOfDay);

	/** StartTickVolumeScale at the start of the shift, 1 at 09:50, MaxTickVolumeScale just before 10:00, then 1. */
	static float ComputeTickVolumeScale(float PreciseMinuteOfDay);

	/** Brightness of one light, 0 (off) to 1 (normal). Seed sets lights apart from each other. */
	static float ComputeLightLevel(float Instability, float TimeSeconds, float Seed);

	// UTickableWorldSubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FTick
	{
		TWeakObjectPtr<UAudioComponent> Audio;
		float BaseVolume = 1.f;
	};

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Lights;

	/** Only while the lights are unstable. */
	UPROPERTY(Transient)
	TObjectPtr<APostProcessVolume> LightingVolume;

	TArray<float> LightStrengths;
	TArray<float> LightSeeds;
	TArray<float> LightLevels;
	TArray<FTick> Ticks;
	bool bActive = false;

	void CollectLights();
	void UpdateTickVolume();
	void SetFastLighting(bool bEnabled);
	void Apply(float Instability);
};
