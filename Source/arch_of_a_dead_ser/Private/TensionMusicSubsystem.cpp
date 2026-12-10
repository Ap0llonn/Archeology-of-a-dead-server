#include "TensionMusicSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameOverSubsystem.h"
#include "InvestigationStateSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "MaintenanceRebootSubsystem.h"
#include "ShiftClockSubsystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogTensionMusic, Log, All);

namespace TensionMusic
{
	constexpr float FadeInSeconds = 6.f;
	constexpr float FadeOutSeconds = 1.5f;
	/** How fast the volume moves toward relief once traffic is switched (per second). */
	constexpr float ReliefSpeed = 0.1f;
}

UTensionMusicSubsystem::UTensionMusicSubsystem()
{
	static ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/Sounds/Music/S_TensionDrone"));
	MusicSound = Sound.Object;
}

float UTensionMusicSubsystem::ComputeRise(float PreciseMinuteOfDay)
{
	constexpr float Start = UMaintenanceRebootSubsystem::HoldMinute;
	constexpr float Deadline = UMaintenanceRebootSubsystem::DeadlineMinute;
	if (PreciseMinuteOfDay <= Start || PreciseMinuteOfDay >= Deadline)
	{
		return 0.f;
	}
	return (PreciseMinuteOfDay - Start) / (Deadline - Start);
}

float UTensionMusicSubsystem::ComputeVolume(float PreciseMinuteOfDay)
{
	const float Rise = ComputeRise(PreciseMinuteOfDay);
	return Rise > 0.f ? FMath::Lerp(StartVolume, MaxVolume, Rise * Rise) : 0.f;
}

float UTensionMusicSubsystem::ComputeCutoff(float PreciseMinuteOfDay)
{
	const float Rise = ComputeRise(PreciseMinuteOfDay);
	return StartCutoff * FMath::Pow(EndCutoff / StartCutoff, Rise);
}

void UTensionMusicSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UShiftClockSubsystem>();
	if (UMaintenanceRebootSubsystem* Reboot = Collection.InitializeDependency<UMaintenanceRebootSubsystem>())
	{
		DeadlineHandle = Reboot->OnDeadlineReachedNative.AddUObject(this, &ThisClass::HandleDeadline);
	}
}

void UTensionMusicSubsystem::Deinitialize()
{
	if (UMaintenanceRebootSubsystem* Reboot = UMaintenanceRebootSubsystem::Get(this))
	{
		Reboot->OnDeadlineReachedNative.Remove(DeadlineHandle);
	}
	Super::Deinitialize();
}

void UTensionMusicSubsystem::HandleDeadline(bool /*bProductionSurvived*/)
{
	bFinished = true;
	if (Music)
	{
		Music->FadeOut(TensionMusic::FadeOutSeconds, 0.f);
		Music = nullptr;
	}
}

void UTensionMusicSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this);
	if (bFinished || !Clock || !MusicSound || UGameOverSubsystem::IsPowerOut(this))
	{
		return;
	}
	const float Minute = Clock->GetPreciseMinuteOfDay();
	const float Volume = ComputeVolume(Minute);
	if (Volume <= 0.f)
	{
		return;
	}

	const UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this);
	const bool bSwitched = State && State->HasTag(MaintenanceTags::TrafficSwitched());
	Relief = FMath::FInterpConstantTo(Relief, bSwitched ? ReliefScale : 1.f, DeltaTime, TensionMusic::ReliefSpeed);

	if (!Music)
	{
		Music = UGameplayStatics::CreateSound2D(this, MusicSound, 1.f, 1.f, 0.f, nullptr, /*bPersistAcrossLevelTransition*/ false, /*bAutoDestroy*/ false);
		if (!Music)
		{
			return;
		}
		Music->SetLowPassFilterEnabled(true);
		Music->SetLowPassFilterFrequency(ComputeCutoff(Minute));
		Music->SetVolumeMultiplier(Volume * Relief);
		Music->FadeIn(TensionMusic::FadeInSeconds, 1.f);
		UE_LOG(LogTensionMusic, Display, TEXT("Tension music starts at %s."), *UShiftClockSubsystem::FormatMinuteOfDay(FMath::FloorToInt(Minute)).ToString());
		return;
	}
	Music->SetVolumeMultiplier(Volume * Relief);
	Music->SetLowPassFilterFrequency(ComputeCutoff(Minute));
}

TStatId UTensionMusicSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTensionMusicSubsystem, STATGROUP_Tickables);
}

bool UTensionMusicSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
