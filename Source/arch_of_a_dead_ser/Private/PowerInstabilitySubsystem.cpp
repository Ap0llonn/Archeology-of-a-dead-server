#include "PowerInstabilitySubsystem.h"

#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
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
	/** How far the light a lamp casts can be from the middle of its mesh. */
	constexpr float LampLightDistance = 60.f;
	/** How bright the lamps and the camera get at the end of a surge. */
	constexpr float SurgeBrightness = 8.f;
	constexpr float NormalExposureBias = 1.f;
	constexpr float SurgeExposureBias = 4.5f;
	/** Spelled this way in M_Light. */
	const FName StrengthParameter(TEXT("EmissiveStength"));
}

const FName UPowerInstabilitySubsystem::LampTag(TEXT("OfficeLamp"));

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
	SentTickScale = -1.f;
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
	const float Scale = bTicksSilenced ? 0.f : ComputeTickVolumeScale(Clock->GetPreciseMinuteOfDay());
	// Steps under 0.2% of full volume are inaudible; this runs every frame.
	if (SentTickScale >= 0.f && FMath::Abs(Scale - SentTickScale) < 0.002f && (Scale > 0.f || SentTickScale == 0.f))
	{
		return;
	}
	SentTickScale = Scale;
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
	if (SurgeSeconds > 0.f)
	{
		ApplySurge(DeltaTime);
		return;
	}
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
				ULightComponent* LampLight = FindLampLight(Mesh->Bounds.Origin);
				LampLights.Add(LampLight);
				LampIntensities.Add(LampLight ? LampLight->Intensity : 0.f);
			}
		});
	}
	const int32 NumLit = LampLights.FilterByPredicate([](const TWeakObjectPtr<ULightComponent>& Light) { return Light.IsValid(); }).Num();
	UE_LOG(LogPowerInstability, Display, TEXT("Power unstable: %d lights, %d casting."), Lights.Num(), NumLit);
}

ULightComponent* UPowerInstabilitySubsystem::FindLampLight(const FVector& Location) const
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(LampTag) && FVector::Dist(It->GetActorLocation(), Location) < PowerInstability::LampLightDistance)
		{
			return It->FindComponentByClass<ULightComponent>();
		}
	}
	return nullptr;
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
			// Cubed: the lamps are far brighter than white on screen, so a visible dip has to go very low.
			SetBrightness(Index, FMath::Cube(LightLevels[Index]));
		}
	}
}

void UPowerInstabilitySubsystem::SetBrightness(int32 Index, float Brightness)
{
	Lights[Index]->SetScalarParameterValue(PowerInstability::StrengthParameter, LightStrengths[Index] * Brightness);
	if (ULightComponent* LampLight = LampLights[Index].Get())
	{
		LampLight->SetIntensity(LampIntensities[Index] * Brightness);
	}
}

void UPowerInstabilitySubsystem::SilenceTicks()
{
	bTicksSilenced = true;
	UpdateTickVolume();
}

void UPowerInstabilitySubsystem::StartSurge(float Seconds)
{
	SurgeSeconds = Seconds;
	SurgeElapsed = 0.f;
	CollectLights();
	if (!LightingVolume)
	{
		SetFastLighting(true);
	}
}

void UPowerInstabilitySubsystem::ApplySurge(float DeltaTime)
{
	using namespace PowerInstability;
	SurgeElapsed += DeltaTime;
	const float Surge = FMath::Square(FMath::Clamp(SurgeElapsed / SurgeSeconds, 0.f, 1.f));
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		if (Lights[Index])
		{
			LightLevels[Index] = FMath::FInterpTo(LightLevels[Index], 1.f, DeltaTime, LightInterpSpeed);
			SetBrightness(Index, FMath::Cube(LightLevels[Index]) * FMath::Lerp(1.f, SurgeBrightness, Surge));
		}
	}
	if (LightingVolume)
	{
		LightingVolume->Settings.bOverride_AutoExposureBias = true;
		LightingVolume->Settings.AutoExposureBias = FMath::Lerp(NormalExposureBias, SurgeExposureBias, Surge);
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
	// Bounced light normally takes a second or more to follow the lamps.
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
