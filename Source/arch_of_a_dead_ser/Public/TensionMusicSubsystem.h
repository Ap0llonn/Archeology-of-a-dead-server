#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TensionMusicSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * A low drone that creeps in once the clock passes 09:45 (the legacy01 incident) and builds up to the 10:00 reboot:
 * louder, and less and less muffled. It settles down once traffic is off legacy01, and stops when legacy01 goes down,
 * either way.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UTensionMusicSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UTensionMusicSubsystem();

	/** Volume at the very start of the rise, so it is heard at all. */
	static constexpr float StartVolume = 0.12f;
	/** Volume just before 10:00. */
	static constexpr float MaxVolume = 0.7f;
	/** Low-pass cutoff at the start of the rise (Hz): only the rumble gets through. */
	static constexpr float StartCutoff = 350.f;
	/** Low-pass cutoff just before 10:00 (Hz): fully open. */
	static constexpr float EndCutoff = 18000.f;
	/** Volume scale once traffic is off legacy01: the worst is over, but it isn't off yet. */
	static constexpr float ReliefScale = 0.45f;

	/** 0 up to 09:45 and from 10:00 on, rising to 1 just before 10:00. */
	static float ComputeRise(float PreciseMinuteOfDay);

	/** 0 when silent, else StartVolume to MaxVolume; slow at first, fast near the end. */
	static float ComputeVolume(float PreciseMinuteOfDay);

	/** Low-pass cutoff for that moment, rising geometrically so the opening sounds even. */
	static float ComputeCutoff(float PreciseMinuteOfDay);

	// UTickableWorldSubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY()
	TObjectPtr<USoundBase> MusicSound;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	FDelegateHandle DeadlineHandle;
	float Relief = 1.f;
	bool bFinished = false;

	void HandleDeadline(bool bProductionSurvived);
};
