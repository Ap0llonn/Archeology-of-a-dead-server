#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EndingSubsystem.generated.h"

class UAudioComponent;
class UPostcardWidget;
class USoundBase;

/**
 * The winning end of the shift, once legacy01 is turned off: the clocks stop ticking, the lamps and the city get
 * stronger and stronger, everything cuts to black and silence, then waves, Hawaiian music and a postcard.
 * Preview it any time with the console command Ending.Play.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UEndingSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Time to read legacy01's last words. Only the clocks go quiet. */
	static constexpr float GoodbyeSeconds = 2.f;
	/** The length of S_Ending_Swell. */
	static constexpr float SwellSeconds = 9.f;
	/** The end of the swell, when the picture burns out to white. */
	static constexpr float WhiteOutSeconds = 2.f;
	static constexpr float SilenceSeconds = 2.f;
	/** Waves in the dark before the music and the postcard. */
	static constexpr float WavesSeconds = 4.f;
	/** How much louder the sounds of the office get. */
	static constexpr float SwellVolumeScale = 4.f;

	UEndingSubsystem();

	/** Only the first call counts. */
	void Start();

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	enum class EPhase : uint8 { None, Goodbye, Swell, Silence, Waves, Postcard };

	struct FOfficeSound
	{
		TWeakObjectPtr<UAudioComponent> Audio;
		float BaseVolume = 1.f;
	};

	UPROPERTY()
	TObjectPtr<USoundBase> SwellSound;

	UPROPERTY()
	TObjectPtr<USoundBase> WavesSound;

	UPROPERTY()
	TObjectPtr<USoundBase> MusicSound;

	UPROPERTY(Transient)
	TObjectPtr<UPostcardWidget> Screen;

	TArray<FOfficeSound> OfficeSounds;
	EPhase Phase = EPhase::None;
	float PhaseSeconds = 0.f;

	void Enter(EPhase NewPhase);
	void UpdateSwell();
	/** The lights of the rack labelled legacy01 go out. */
	void TurnOffRack();
	void FadeInSound(USoundBase* Sound, float Seconds, float Volume);
};
