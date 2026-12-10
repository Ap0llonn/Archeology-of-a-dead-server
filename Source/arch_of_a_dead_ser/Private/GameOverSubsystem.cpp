#include "GameOverSubsystem.h"

#include "AudioDevice.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponentBase.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EndingSubsystem.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameOverWidget.h"
#include "InvestigationStateSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "MaintenanceRebootSubsystem.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OperatingSystemComponent.h"
#include "PowerInstabilitySubsystem.h"
#include "ShiftClockSubsystem.h"
#include "TerminalOsComponent.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogGameOver, Log, All);

namespace GameOver
{
	const FName MenuMap(TEXT("/Game/Maps/MainMenu"));
	/** Every lamp's glowing part. */
	const TCHAR* LampMaterial = TEXT("/Game/World/Materials/M_Light.M_Light");
	/** Spelled this way in M_Light. */
	const FName LampStrength(TEXT("EmissiveStength"));
	/** What else glows. */
	const FName PoweredMaterials[] = {
		TEXT("M_ServerRack_LED_Green"), TEXT("M_ServerRack_LED_Amber"), TEXT("M_ServerRack_Screen"),
		TEXT("M_BreakRoom_Glow"), TEXT("M_BreakRoom_LCD"), TEXT("M_BreakRoom_Sign"),
		TEXT("MAT_Indicator_Preview"), TEXT("MAT_LCD_Preview"),
	};
	const TCHAR* UnpoweredMaterial = TEXT("/Game/Model3D/ServerRack/M_ServerRack_LED_Off.M_ServerRack_LED_Off");
	/** Daylight left once the lamps are out: just enough to find the way. */
	constexpr float SunScale = 0.25f;
	constexpr float SkyScale = 0.8f;
	const FLinearColor FaintLight(0.045f, 0.063f, 0.09f);
}

void UGameOverSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UMaintenanceRebootSubsystem* Reboot = Collection.InitializeDependency<UMaintenanceRebootSubsystem>())
	{
		DeadlineHandle = Reboot->OnDeadlineReachedNative.AddUObject(this, &ThisClass::HandleDeadline);
	}
}

void UGameOverSubsystem::Deinitialize()
{
	if (UMaintenanceRebootSubsystem* Reboot = UMaintenanceRebootSubsystem::Get(this))
	{
		Reboot->OnDeadlineReachedNative.Remove(DeadlineHandle);
	}
	RestoreSound();
	Super::Deinitialize();
}

bool UGameOverSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UGameOverSubsystem::IsPowerOut(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameOverSubsystem* GameOver = World ? World->GetSubsystem<UGameOverSubsystem>() : nullptr;
	return GameOver && (GameOver->bStarted || GameOver->bWon);
}

void UGameOverSubsystem::HandleDeadline(bool bProductionSurvived)
{
	if (!bProductionSurvived)
	{
		// Next tick: a reboot typed in the terminal is still inside that terminal's input, which the power failure closes.
		GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::StartPowerFailure);
		return;
	}
	bWon = true;
	if (UEndingSubsystem* Ending = GetWorld()->GetSubsystem<UEndingSubsystem>())
	{
		Ending->Start();
	}
}

void UGameOverSubsystem::StartPowerFailure()
{
	UWorld* World = GetWorld();
	if (bStarted || !World)
	{
		return;
	}
	bStarted = true;
	UE_LOG(LogGameOver, Display, TEXT("Power failure."));
	if (UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this))
	{
		Clock->SetPaused(true);
	}
	if (FAudioDeviceHandle Audio = World->GetAudioDevice())
	{
		// Only what is playing now: the player's own steps are still heard.
		Audio->StopAllSounds(/*bShouldStopUISounds*/ true);
	}
	CutLights();
	CutComputers();
	World->GetTimerManager().SetTimer(ScreenTimer, this, &ThisClass::ShowScreen, DarknessSeconds, /*bLoop*/ false);
}

void UGameOverSubsystem::MuteSound()
{
	MutedAudio = GetWorld()->GetAudioDevice();
	if (MutedAudio.IsValid())
	{
		MutedAudio->SetTransientPrimaryVolume(0.f);
	}
}

void UGameOverSubsystem::RestoreSound()
{
	if (MutedAudio.IsValid())
	{
		MutedAudio->SetTransientPrimaryVolume(1.f);
		MutedAudio.Reset();
	}
}

static bool IsPoweredMaterial(const UStaticMeshComponent& Mesh, int32 Index)
{
	const UMaterialInterface* Material = Mesh.GetMaterial(Index);
	const UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
	return Base && MakeArrayView(GameOver::PoweredMaterials).Contains(Base->GetFName());
}

bool UGameOverSubsystem::HasPoweredMaterial(const UStaticMeshComponent& Mesh)
{
	for (int32 Index = 0; Index < Mesh.GetNumMaterials(); ++Index)
	{
		if (IsPoweredMaterial(Mesh, Index))
		{
			return true;
		}
	}
	return false;
}

void UGameOverSubsystem::CutPower(UStaticMeshComponent& Mesh)
{
	UMaterialInterface* Unpowered = LoadObject<UMaterialInterface>(nullptr, GameOver::UnpoweredMaterial);
	for (int32 Index = 0; Unpowered && Index < Mesh.GetNumMaterials(); ++Index)
	{
		if (IsPoweredMaterial(Mesh, Index))
		{
			Mesh.SetMaterial(Index, Unpowered);
		}
	}
}

void UGameOverSubsystem::CutLights()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		It->ForEachComponent<ULightComponentBase>(false, [](ULightComponentBase* Light)
		{
			if (USkyLightComponent* Sky = Cast<USkyLightComponent>(Light))
			{
				Sky->SetIntensity(Sky->Intensity * GameOver::SkyScale);
			}
			else if (UDirectionalLightComponent* Sun = Cast<UDirectionalLightComponent>(Light))
			{
				Sun->SetIntensity(Sun->Intensity * GameOver::SunScale);
			}
			else if (ULightComponent* Lamp = Light->GetOwner()->ActorHasTag(UPowerInstabilitySubsystem::LampTag) ? Cast<ULightComponent>(Light) : nullptr)
			{
				// Stands in for faint daylight in every room. UPowerInstabilitySubsystem sets the intensity, so dim the colour.
				Lamp->SetLightColor(GameOver::FaintLight);
			}
			else
			{
				Light->SetVisibility(false);
			}
		});
		It->ForEachComponent<UStaticMeshComponent>(false, [](UStaticMeshComponent* Mesh)
		{
			CutPower(*Mesh);
			for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
			{
				const UMaterialInterface* Material = Mesh->GetMaterial(Index);
				UMaterial* Base = Material ? const_cast<UMaterial*>(Material->GetMaterial()) : nullptr;
				if (!Base)
				{
					continue;
				}
				if (Base->GetPathName() == GameOver::LampMaterial)
				{
					// A new instance: UPowerInstabilitySubsystem sets its own back to full at 10:00.
					UMaterialInstanceDynamic* Off = UMaterialInstanceDynamic::Create(Base, Mesh);
					Off->SetScalarParameterValue(GameOver::LampStrength, 0.f);
					Mesh->SetMaterial(Index, Off);
				}
			}
		});
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	APostProcessVolume* Volume = GetWorld()->SpawnActor<APostProcessVolume>(Params);
	if (!Volume)
	{
		return;
	}
	Volume->bUnbound = true;
	Volume->Priority = 100.f;
	FPostProcessSettings& Settings = Volume->Settings;
	// Bounced light normally takes a second or more to go.
	Settings.bOverride_LumenSceneLightingUpdateSpeed = true;
	Settings.LumenSceneLightingUpdateSpeed = 4.f;
	Settings.bOverride_LumenFinalGatherLightingUpdateSpeed = true;
	Settings.LumenFinalGatherLightingUpdateSpeed = 4.f;
}

void UGameOverSubsystem::CutComputers()
{
	// Get the player out of the computer or terminal in use. Both do nothing when there is none.
	auto Call = [](AActor* Actor, const TCHAR* Function)
	{
		if (UFunction* Found = Actor ? Actor->FindFunction(Function) : nullptr; Found && Found->ParmsSize == 0)
		{
			Actor->ProcessEvent(Found, nullptr);
		}
	};
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	Call(Player ? Player->GetPawn() : nullptr, TEXT("ExitComputer"));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		UOperatingSystemComponent* Computer = It->FindComponentByClass<UOperatingSystemComponent>();
		if (!Computer && !It->FindComponentByClass<UTerminalOsComponent>())
		{
			continue;
		}
		Call(*It, TEXT("LeaveTerminal"));
		if (Computer)
		{
			// Turns the new-mail image off for good.
			Computer->OnUnreadMailChanged.Broadcast(false);
			Computer->OnUnreadMailChanged.Clear();
			Computer->StopHum();
		}
		// The interact trace no longer finds it.
		It->ForEachComponent<UPrimitiveComponent>(false, [](UPrimitiveComponent* Primitive)
		{
			Primitive->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		});
	}
}

void UGameOverSubsystem::TakeControlFromPlayer(APlayerController& Player)
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UUserWidget::StaticClass(), /*TopLevelOnly*/ true);
	for (UUserWidget* Widget : Widgets)
	{
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
	Player.FlushPressedKeys();
	Player.DisableInput(&Player);
	if (APawn* Pawn = Player.GetPawn())
	{
		Pawn->DisableInput(&Player);
	}
	if (ACharacter* Character = Player.GetCharacter())
	{
		Character->GetCharacterMovement()->DisableMovement();
	}
}

void UGameOverSubsystem::GiveControlTo(UGameOverWidget& InScreen, APlayerController& Player)
{
	InScreen.OnRetry.BindUObject(this, &ThisClass::Retry);
	InScreen.OnReturnToMenu.BindUObject(this, &ThisClass::ReturnToMenu);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(InScreen.TakeWidget());
	Player.SetInputMode(InputMode);
	Player.SetShowMouseCursor(true);
}

void UGameOverSubsystem::ShowScreen()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}
	MuteSound();
	TakeControlFromPlayer(*Player);
	Screen = CreateWidget<UGameOverWidget>(Player, UGameOverWidget::StaticClass());
	Screen->AddToViewport(1000);
	GiveControlTo(*Screen, *Player);
	UE_LOG(LogGameOver, Display, TEXT("Game over screen."));
}

void UGameOverSubsystem::Retry()
{
	Leave(FName(*UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName())));
}

void UGameOverSubsystem::ReturnToMenu()
{
	Leave(GameOver::MenuMap);
}

void UGameOverSubsystem::Leave(FName Map)
{
	UE_LOG(LogGameOver, Display, TEXT("Leaving for %s."), *Map.ToString());
	// Progress lives on the game instance, so loading a map doesn't clear it.
	if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
	{
		State->ResetProgress();
	}
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->SetInputMode(FInputModeGameOnly());
		Player->SetShowMouseCursor(false);
	}
	UGameplayStatics::OpenLevel(this, Map);
}
