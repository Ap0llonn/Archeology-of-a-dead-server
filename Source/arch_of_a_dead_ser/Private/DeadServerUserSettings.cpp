#include "DeadServerUserSettings.h"

#include "Engine/Engine.h"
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
