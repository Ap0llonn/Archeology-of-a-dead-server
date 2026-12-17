#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PowerInstabilitySubsystem.generated.h"

class APostProcessVolume;
class UAudioComponent;
class ULightComponent;
class UMaterialInstanceDynamic;

/**
 * The last ten in-world minutes before the 10:00 reboot: the ceiling lights flicker more and more,
 * steady before 09:50 and from 10:00 on.
 * The wall clocks tick very softly at the start of the shift, then louder and louder.
 * Finds the lights by their mesh and material (M_Light), the light each one casts by its LampTag, and the
 * clocks by their tick sound.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPowerInstabilitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float WarningMinutes = 10.f;
	/** Actor tag of the lights placed under the ceiling lamps. */
	static const FName LampTag;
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

	/** The wall clocks stop ticking, for good. */
	void SilenceTicks();

	/** The lamps stop flickering and get brighter and brighter for that long. */
	void StartSurge(float Seconds);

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
	/** The light each lamp casts; null for a dead lamp. */
	TArray<TWeakObjectPtr<ULightComponent>> LampLights;
	TArray<float> LampIntensities;
	TArray<float> LightSeeds;
	TArray<float> LightLevels;
	TArray<FTick> Ticks;
	bool bActive = false;
	bool bTicksSilenced = false;
	/** The volume scale last sent to the clocks: each change queues work on the audio thread, so only changes go. */
	float SentTickScale = -1.f;
	float SurgeSeconds = 0.f;
	float SurgeElapsed = 0.f;

	void CollectLights();
	ULightComponent* FindLampLight(const FVector& Location) const;
	void UpdateTickVolume();
	void SetFastLighting(bool bEnabled);
	void Apply(float Instability);
	void ApplySurge(float DeltaTime);
	/** 1 is the lamp's normal brightness. */
	void SetBrightness(int32 Index, float Brightness);
};
