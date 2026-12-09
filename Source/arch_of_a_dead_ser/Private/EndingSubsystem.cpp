#include "EndingSubsystem.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameOverSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "InvestigationStateSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "MaintenanceRebootSubsystem.h"
#include "PostcardWidget.h"
#include "PowerInstabilitySubsystem.h"
#include "ShiftClockSubsystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnding, Log, All);

UEndingSubsystem::UEndingSubsystem()
{
	static ConstructorHelpers::FObjectFinder<USoundBase> Swell(TEXT("/Game/Features/Ending/S_Ending_Swell"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Waves(TEXT("/Game/Features/Ending/S_Ending_Waves"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Music(TEXT("/Game/Features/Ending/S_Ending_Music"));
	SwellSound = Swell.Object;
	WavesSound = Waves.Object;
	MusicSound = Music.Object;
}

bool UEndingSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UEndingSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UEndingSubsystem, STATGROUP_Tickables);
}

void UEndingSubsystem::Start()
{
	if (Phase == EPhase::None)
	{
		Enter(EPhase::Goodbye);
	}
}

void UEndingSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Phase == EPhase::None || Phase == EPhase::Postcard)
	{
		return;
	}
	PhaseSeconds += DeltaTime;
	switch (Phase)
	{
	case EPhase::Goodbye:
		if (PhaseSeconds >= GoodbyeSeconds)
		{
			Enter(EPhase::Swell);
		}
		break;
	case EPhase::Swell:
		UpdateSwell();
		if (PhaseSeconds >= SwellSeconds)
		{
			Enter(EPhase::Silence);
		}
		break;
	case EPhase::Silence:
		if (PhaseSeconds >= SilenceSeconds)
		{
			Enter(EPhase::Waves);
		}
		break;
	case EPhase::Waves:
		if (PhaseSeconds >= WavesSeconds)
		{
			Enter(EPhase::Postcard);
		}
		break;
	default:
		break;
	}
}

void UEndingSubsystem::Enter(EPhase NewPhase)
{
	UWorld* World = GetWorld();
	UGameOverSubsystem* GameOver = World->GetSubsystem<UGameOverSubsystem>();
	UPowerInstabilitySubsystem* Power = World->GetSubsystem<UPowerInstabilitySubsystem>();
	APlayerController* Player = World->GetFirstPlayerController();
	Phase = NewPhase;
	PhaseSeconds = 0.f;
	UE_LOG(LogEnding, Display, TEXT("Ending phase %d at %.2f s."), static_cast<int32>(Phase), World->GetTimeSeconds());

	switch (Phase)
	{
	case EPhase::Goodbye:
		if (UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this))
		{
			Clock->SetPaused(true);
		}
		if (Power)
		{
			Power->SilenceTicks();
		}
		TurnOffRack();
		break;

	case EPhase::Swell:
		// Out of the terminal, to see the lamps.
		if (GameOver)
		{
			GameOver->CutComputers();
		}
		if (Power)
		{
			Power->StartSurge(SwellSeconds);
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			It->ForEachComponent<UAudioComponent>(false, [this](UAudioComponent* Audio)
			{
				if (Audio->IsPlaying() && Audio->VolumeMultiplier > 0.f)
				{
					OfficeSounds.Add({ Audio, Audio->VolumeMultiplier });
				}
			});
		}
		UGameplayStatics::PlaySound2D(this, SwellSound);
		if (Player)
		{
			Screen = CreateWidget<UPostcardWidget>(Player, UPostcardWidget::StaticClass());
			Screen->AddToViewport(1000);
			Screen->SetCover(FLinearColor::Transparent);
		}
		break;

	case EPhase::Silence:
		if (FAudioDeviceHandle Audio = World->GetAudioDevice())
		{
			Audio->StopAllSounds(/*bShouldStopUISounds*/ true);
		}
		if (GameOver && Player)
		{
			GameOver->TakeControlFromPlayer(*Player);
		}
		if (Screen)
		{
			// Taking control hides every widget.
			Screen->SetVisibility(ESlateVisibility::Visible);
			Screen->SetCover(FLinearColor::Black);
		}
		break;

	case EPhase::Waves:
		FadeInSound(WavesSound, 3.f, 0.9f);
		break;

	case EPhase::Postcard:
		FadeInSound(MusicSound, 1.f, 0.8f);
		if (Screen && GameOver && Player)
		{
			Screen->ShowPostcard();
			GameOver->GiveControlTo(*Screen, *Player);
		}
		break;

	default:
		break;
	}
}

void UEndingSubsystem::UpdateSwell()
{
	const float Alpha = FMath::Clamp(PhaseSeconds / SwellSeconds, 0.f, 1.f);
	for (const FOfficeSound& Sound : OfficeSounds)
	{
		if (UAudioComponent* Audio = Sound.Audio.Get())
		{
			Audio->SetVolumeMultiplier(Sound.BaseVolume * FMath::Lerp(1.f, SwellVolumeScale, Alpha * Alpha));
		}
	}
	if (Screen)
	{
		const float White = FMath::Clamp(1.f - (SwellSeconds - PhaseSeconds) / WhiteOutSeconds, 0.f, 1.f);
		Screen->SetCover(FLinearColor(1.f, 1.f, 1.f, White * White));
	}
}

void UEndingSubsystem::TurnOffRack()
{
	const FString Name = UMaintenanceRebootSubsystem::GetHost().ToString();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UTextRenderComponent* Label = It->FindComponentByClass<UTextRenderComponent>();
		if (!Label || !Label->Text.ToString().Contains(Name))
		{
			continue;
		}
		UStaticMeshComponent* Rack = nullptr;
		double Nearest = 60.0;
		for (TActorIterator<AActor> Other(GetWorld()); Other; ++Other)
		{
			Other->ForEachComponent<UStaticMeshComponent>(false, [&](UStaticMeshComponent* Mesh)
			{
				const double Distance = FMath::Abs(Mesh->Bounds.Origin.X - Label->GetComponentLocation().X)
					+ FMath::Max(0.0, FMath::Abs(Mesh->Bounds.Origin.Y - Label->GetComponentLocation().Y) - 60.0);
				if (Distance < Nearest && UGameOverSubsystem::HasPoweredMaterial(*Mesh))
				{
					Nearest = Distance;
					Rack = Mesh;
				}
			});
		}
		if (Rack)
		{
			UGameOverSubsystem::CutPower(*Rack);
			UE_LOG(LogEnding, Display, TEXT("%s is off: %s."), *Name, *Rack->GetOwner()->GetName());
		}
		return;
	}
}

void UEndingSubsystem::FadeInSound(USoundBase* Sound, float Seconds, float Volume)
{
	if (UAudioComponent* Audio = UGameplayStatics::CreateSound2D(this, Sound))
	{
		Audio->FadeIn(Seconds, Volume);
	}
}

static FAutoConsoleCommandWithWorld GEndingPlayCommand(
	TEXT("Ending.Play"),
	TEXT("Turn legacy01 off with everything migrated: plays the winning ending."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(World);
		UMaintenanceRebootSubsystem* Reboot = UMaintenanceRebootSubsystem::Get(World);
		if (State && Reboot)
		{
			State->AddTag(MaintenanceTags::TrafficSwitched());
			Reboot->PowerOff();
		}
	}));
