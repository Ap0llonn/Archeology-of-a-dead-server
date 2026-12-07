#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PowerInstabilitySubsystem.generated.h"

class APostProcessVolume;
class UAudioComponent;
class UMaterialInstanceDynamic;

/**
 * The last ten in-world minutes before the 10:00 reboot: the ceiling lights flicker more and more,
 * and the wall clocks tick louder. Steady before 09:50 and from 10:00 on.
 * Finds the lights by their mesh and material (M_Light) and the clocks by their tick sound, so nothing has
 * to be placed or set up in the level.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPowerInstabilitySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float WarningMinutes = 10.f;
	/** Tick volume at 10:00, relative to the volume set on the clock. */
	static constexpr float MaxTickVolumeScale = 3.f;

	/** 0 before 09:50, rising to 1 just before 10:00, then 0 again. */
	static float ComputeInstability(float PreciseMinuteOfDay);

	/** Brightness of one light, 0 (off) to 1 (normal). Seed sets lights apart from each other. */
	static float ComputeLightLevel(float Instability, float TimeSeconds, float Seed);

	// UTickableWorldSubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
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

	void Collect();
	void SetFastLighting(bool bEnabled);
	void Apply(float Instability);
};
