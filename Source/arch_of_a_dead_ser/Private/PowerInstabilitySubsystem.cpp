#include "PowerInstabilitySubsystem.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "MaintenanceRebootSubsystem.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ShiftClockSubsystem.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogPowerInstability, Log, All);

namespace PowerInstability
{
	const TCHAR* LightMaterial = TEXT("/Game/World/Materials/M_Light.M_Light");
	const TCHAR* TickSound = TEXT("/Game/Sounds/Ambiences/S_Clock_Loop.S_Clock_Loop");
	/** In the name of every ceiling light mesh; M_Light is also on the card reader, which isn't one. */
	const TCHAR* LightMesh = TEXT("Fluorescent");
	/** How fast a lamp moves to its new level, so a switch leaves fewer speckles on it. */
	constexpr float LightInterpSpeed = 25.f;
	/** Spelled this way in M_Light. */
	const FName StrengthParameter(TEXT("EmissiveStength"));
}

float UPowerInstabilitySubsystem::ComputeInstability(float PreciseMinuteOfDay)
{
	constexpr float Deadline = UMaintenanceRebootSubsystem::DeadlineMinute;
	if (PreciseMinuteOfDay >= Deadline)
	{
		return 0.f;
	}
	return FMath::Clamp((PreciseMinuteOfDay - (Deadline - WarningMinutes)) / WarningMinutes, 0.f, 1.f);
}

float UPowerInstabilitySubsystem::ComputeTickVolumeScale(float PreciseMinuteOfDay)
{
	const float Instability = ComputeInstability(PreciseMinuteOfDay);
	if (Instability > 0.f)
	{
		return FMath::Lerp(1.f, MaxTickVolumeScale, Instability);
	}
	// Geometric, so the rise sounds even.
	constexpr float Start = UShiftClockSubsystem::DefaultStartMinuteOfDay;
	constexpr float Warning = UMaintenanceRebootSubsystem::DeadlineMinute - WarningMinutes;
	const float Progress = FMath::Clamp((PreciseMinuteOfDay - Start) / (Warning - Start), 0.f, 1.f);
	return FMath::Pow(StartTickVolumeScale, 1.f - Progress);
}

float UPowerInstabilitySubsystem::ComputeLightLevel(float Instability, float TimeSeconds, float Seed)
{
	if (Instability <= 0.f)
	{
		return 1.f;
	}
	// Noise slow enough to stay under three flashes a second, so it isn't a strobe.
	const float Time = TimeSeconds + Seed;

	// Near the end the whole floor browns out at once.
	const float Shared = FMath::PerlinNoise1D(TimeSeconds * 0.9f);
	if (Instability > 0.6f && Shared > FMath::GetMappedRangeValueClamped(FVector2f(0.6f, 1.f), FVector2f(0.4f, 0.1f), Instability))
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(0.6f, 1.f), FVector2f(0.2f, 0.f), Instability);
	}

	// Each light has its own bad spells; they become longer and deeper.
	const float Spell = FMath::PerlinNoise1D(Time * 0.6f);
	const float Stutter = FMath::PerlinNoise1D(Time * 3.f);
	if (Spell > FMath::Lerp(0.2f, -0.6f, Instability) && Stutter > 0.f)
	{
		return FMath::Lerp(0.6f, 0.f, FMath::Sqrt(Instability));
	}
	return 1.f;
}

void UPowerInstabilitySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UShiftClockSubsystem>();
}

void UPowerInstabilitySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		It->ForEachComponent<UAudioComponent>(false, [this](UAudioComponent* Audio)
		{
			if (Audio->Sound && Audio->Sound->GetPathName() == PowerInstability::TickSound)
			{
				Ticks.Add({ Audio, Audio->VolumeMultiplier });
			}
		});
	}
	UpdateTickVolume();
	UE_LOG(LogPowerInstability, Display, TEXT("%d clocks ticking."), Ticks.Num());
}

void UPowerInstabilitySubsystem::UpdateTickVolume()
{
	const UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this);
	if (!Clock)
	{
		return;
	}
	const float Scale = ComputeTickVolumeScale(Clock->GetPreciseMinuteOfDay());
	for (const FTick& Tick : Ticks)
	{
		if (UAudioComponent* Audio = Tick.Audio.Get())
		{
			Audio->SetVolumeMultiplier(Tick.BaseVolume * Scale);
		}
	}
}

void UPowerInstabilitySubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateTickVolume();
	const UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this);
	const float Instability = Clock ? ComputeInstability(Clock->GetPreciseMinuteOfDay()) : 0.f;
	if (Instability > 0.f)
	{
		if (!bActive)
		{
			bActive = true;
			CollectLights();
			SetFastLighting(true);
		}
		Apply(Instability);
	}
	else if (bActive)
	{
		bActive = false;
		Apply(0.f);
		SetFastLighting(false);
	}
}

void UPowerInstabilitySubsystem::CollectLights()
{
	if (Lights.Num() > 0)
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		It->ForEachComponent<UStaticMeshComponent>(false, [this](UStaticMeshComponent* Mesh)
		{
			if (!Mesh->GetStaticMesh() || !Mesh->GetStaticMesh()->GetName().Contains(PowerInstability::LightMesh))
			{
				return;
			}
			for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
			{
				const UMaterialInterface* Material = Mesh->GetMaterial(Index);
				const UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
				if (!Base || Base->GetPathName() != PowerInstability::LightMaterial)
				{
					continue;
				}
				UMaterialInstanceDynamic* Light = Mesh->CreateDynamicMaterialInstance(Index);
				Lights.Add(Light);
				LightStrengths.Add(Light->K2_GetScalarParameterValue(PowerInstability::StrengthParameter));
				LightSeeds.Add(Lights.Num() * 37.3f);
				LightLevels.Add(1.f);
			}
		});
	}
	UE_LOG(LogPowerInstability, Display, TEXT("Power unstable: %d lights."), Lights.Num());
}

void UPowerInstabilitySubsystem::Apply(float Instability)
{
	const float Time = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		if (Lights[Index])
		{
			const float Target = ComputeLightLevel(Instability, Time, LightSeeds[Index]);
			LightLevels[Index] = Instability > 0.f
				? FMath::FInterpTo(LightLevels[Index], Target, GetWorld()->GetDeltaSeconds(), PowerInstability::LightInterpSpeed)
				: Target;
			Lights[Index]->SetScalarParameterValue(PowerInstability::StrengthParameter,
				// Cubed: the lamps are far brighter than white on screen, so a visible dip has to go very low.
				LightStrengths[Index] * FMath::Cube(LightLevels[Index]));
		}
	}
}

void UPowerInstabilitySubsystem::SetFastLighting(bool bEnabled)
{
	if (!bEnabled)
	{
		if (LightingVolume)
		{
			LightingVolume->Destroy();
			LightingVolume = nullptr;
		}
		return;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	LightingVolume = GetWorld()->SpawnActor<APostProcessVolume>(Params);
	if (!LightingVolume)
	{
		return;
	}
	LightingVolume->bUnbound = true;
	LightingVolume->Priority = 10.f;
	FPostProcessSettings& Settings = LightingVolume->Settings;
	// The lamps light the room through Lumen only, which normally takes a second or more to follow them.
	Settings.bOverride_LumenSceneLightingUpdateSpeed = true;
	Settings.LumenSceneLightingUpdateSpeed = 4.f;
	Settings.bOverride_LumenFinalGatherLightingUpdateSpeed = true;
	Settings.LumenFinalGatherLightingUpdateSpeed = 4.f;
	// Slow eye adaptation, or the camera brightens every dip away.
	Settings.bOverride_AutoExposureSpeedUp = true;
	Settings.AutoExposureSpeedUp = 0.2f;
	Settings.bOverride_AutoExposureSpeedDown = true;
	Settings.AutoExposureSpeedDown = 0.2f;
}

TStatId UPowerInstabilitySubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPowerInstabilitySubsystem, STATGROUP_Tickables);
}

bool UPowerInstabilitySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
