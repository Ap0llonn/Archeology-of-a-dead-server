#include "DeadServerUserSettings.h"

#include "Engine/Engine.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Scalability.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayerSettings, Log, All);

namespace PlayerSettingsAudio
{
	const TCHAR* Mix = TEXT("/Game/Sounds/Classes/SMX_PlayerVolume.SMX_PlayerVolume");
	const TCHAR* Music = TEXT("/Game/Sounds/Classes/SC_Music.SC_Music");
	const TCHAR* Effects = TEXT("/Game/Sounds/Classes/SC_Effects.SC_Effects");
}

FSimpleMulticastDelegate UDeadServerUserSettings::OnHardcoreChanged;

UDeadServerUserSettings* UDeadServerUserSettings::Get()
{
	return GEngine ? Cast<UDeadServerUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UDeadServerUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	MouseSensitivity = 1.f;
	bInvertY = false;
	MasterVolume = 1.f;
	MusicVolume = 1.f;
	EffectsVolume = 1.f;
	SetHardcore(false);
}

void UDeadServerUserSettings::SetHardcore(bool bValue)
{
	if (bHardcore != bValue)
	{
		bHardcore = bValue;
		OnHardcoreChanged.Broadcast();
	}
}

FVector UDeadServerUserSettings::ApplyLook(const FVector& Look, float Sensitivity, bool bInvert)
{
	const float Scale = FMath::Clamp(Sensitivity, MinSensitivity, MaxSensitivity);
	return FVector(Look.X * Scale, Look.Y * Scale * (bInvert ? -1.f : 1.f), Look.Z);
}

void UDeadServerUserSettings::ApplyVolumes(const UObject* WorldContext) const
{
	USoundMix* Mix = LoadObject<USoundMix>(nullptr, PlayerSettingsAudio::Mix);
	USoundClass* Music = LoadObject<USoundClass>(nullptr, PlayerSettingsAudio::Music);
	USoundClass* Effects = LoadObject<USoundClass>(nullptr, PlayerSettingsAudio::Effects);
	if (!Mix || !Music || !Effects)
	{
		UE_LOG(LogPlayerSettings, Warning, TEXT("Volume settings need SMX_PlayerVolume, SC_Music and SC_Effects in /Game/Sounds/Classes."));
		return;
	}
	// Master multiplies the other two, so each class gets one final volume and nothing depends on class parents.
	const float Master = FMath::Clamp(MasterVolume, 0.f, 1.f);
	UGameplayStatics::SetBaseSoundMix(WorldContext, Mix);
	UGameplayStatics::SetSoundMixClassOverride(WorldContext, Mix, Music, Master * FMath::Clamp(MusicVolume, 0.f, 1.f), 1.f, 0.f, false);
	UGameplayStatics::SetSoundMixClassOverride(WorldContext, Mix, Effects, Master * FMath::Clamp(EffectsVolume, 0.f, 1.f), 1.f, 0.f, false);
}

bool UDeadServerUserSettings::ShouldAutoDetect(float LastGPUBenchmarkScore, bool bHasSavedQuality, bool bCanRender)
{
	// SetToDefaults puts -1 in the score; any run, even a failed one, leaves 0 or more.
	return bCanRender && !bHasSavedQuality && LastGPUBenchmarkScore < 0.f;
}

int32 UDeadServerUserSettings::ChooseAutoQuality(float GPUScore, float CPUScore)
{
	if (GPUScore <= 0.f)
	{
		return AutoFallbackLevel;
	}
	const int32 GPULevel = GPUScore >= AutoHighGPUScore ? 2 : (GPUScore >= AutoMediumGPUScore ? 1 : 0);
	// No CPU score (0) does not hold the level back: the GPU decides.
	const int32 CPULevel = CPUScore <= 0.f ? 2 : (CPUScore >= AutoHighCPUScore ? 2 : (CPUScore >= AutoMediumCPUScore ? 1 : 0));
	return FMath::Clamp(FMath::Min(GPULevel, CPULevel), 0, AutoMaxLevel);
}

bool UDeadServerUserSettings::HasSavedQuality()
{
	// Scalability::SaveState writes this section; it is missing until the player saves settings once.
	FString Value;
	return GConfig && GConfig->GetString(TEXT("ScalabilityGroups"), TEXT("sg.ShadowQuality"), Value, GGameUserSettingsIni);
}

int32 UDeadServerUserSettings::RunFirstLaunchAutoDetect(bool bSave)
{
	const bool bCanRender = FApp::CanEverRender() && !GUsingNullRHI && !GIsEditor && !IsRunningCommandlet() && !GIsAutomationTesting;
	if (!ShouldAutoDetect(LastGPUBenchmarkResult, HasSavedQuality(), bCanRender))
	{
		return -1;
	}
	// About a second on a slow GPU, under the loading screen of the first map.
	RunHardwareBenchmark();
	UE_LOG(LogPlayerSettings, Log, TEXT("First launch benchmark: GPU %.1f, CPU %.1f"), LastGPUBenchmarkResult, LastCPUBenchmarkResult);
	float GPUScore = LastGPUBenchmarkResult;
#if PLATFORM_MAC
	// Metal's GPU timers make the score meaningless (346320 on an M6, where the engine expects about 100),
	// so a Mac takes the fallback, Medium: about 10 to 15 ms of GPU time a frame there, against 13 to 25 ms at High.
	GPUScore = 0.f;
#endif
	const int32 Level = ApplyAutoQuality(GPUScore, LastCPUBenchmarkResult);
	if (bSave)
	{
		SaveSettings();
	}
	return Level;
}

int32 UDeadServerUserSettings::ApplyAutoQuality(float GPUScore, float CPUScore)
{
	const int32 Level = ChooseAutoQuality(GPUScore, CPUScore);
	// One overall level, so the settings screen shows LOW, MEDIUM or HIGH rather than CUSTOM.
	SetOverallScalabilityLevel(Level);
	LastGPUBenchmarkResult = FMath::Max(GPUScore, 0.f);
	LastCPUBenchmarkResult = FMath::Max(CPUScore, 0.f);
	if (GetFrameRateLimit() <= 0.f)
	{
		SetFrameRateLimit(AutoFrameRateLimit);
	}
	// ApplyNonResolutionSettings sets the quality only once the engine has finished starting, which is after
	// the game instance (and this first-launch check) is created, so set it here too.
	Scalability::SetQualityLevels(ScalabilityQuality);
	ApplyNonResolutionSettings();
	UE_LOG(LogPlayerSettings, Log, TEXT("First launch quality: %d"), Level);
	return Level;
}
