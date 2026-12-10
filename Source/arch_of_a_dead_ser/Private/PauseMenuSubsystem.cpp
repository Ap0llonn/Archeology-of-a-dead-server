#include "PauseMenuSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameOverSubsystem.h"
#include "PauseMenuWidget.h"
#include "SettingsWidget.h"
#include "TimerManager.h"
#include "Widgets/SViewport.h"

DEFINE_LOG_CATEGORY_STATIC(LogPauseMenu, Log, All);

/** Sees Esc before the game viewport, which would otherwise end Play in Editor. */
class FPauseKeyListener : public IInputProcessor
{
public:
	explicit FPauseKeyListener(UPauseMenuSubsystem& InOwner) : Owner(&InOwner) {}

	virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& KeyEvent) override
	{
		UPauseMenuSubsystem* Subsystem = Owner.Get();
		if (KeyEvent.GetKey() != EKeys::Escape || KeyEvent.IsRepeat() || !Subsystem || !Subsystem->CanOpen())
		{
			return false;
		}
		Subsystem->Open();
		return true;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("PauseMenu"); }

private:
	TWeakObjectPtr<UPauseMenuSubsystem> Owner;
};

bool UPauseMenuSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UPauseMenuSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	// The main menu has its own screen.
	if (World.GetMapName().Contains(TEXT("MainMenu")) || !FSlateApplication::IsInitialized())
	{
		return;
	}
	KeyListener = MakeShared<FPauseKeyListener>(*this);
	FSlateApplication::Get().RegisterInputPreProcessor(KeyListener);
}

void UPauseMenuSubsystem::Deinitialize()
{
	if (KeyListener && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(KeyListener);
	}
	KeyListener.Reset();
	Super::Deinitialize();
}

bool UPauseMenuSubsystem::CanOpen() const
{
	const UWorld* World = GetWorld();
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (Menu || !Player || Player->ShouldShowMouseCursor() || World->IsPaused() || UGameOverSubsystem::IsPowerOut(this))
	{
		return false;
	}
	// Only when the game itself has the keyboard: a computer, a terminal or the inventory keep their own Esc.
	const UGameViewportClient* Viewport = World->GetGameViewport();
	const TSharedPtr<SViewport> ViewportWidget = Viewport ? Viewport->GetGameViewportWidget() : nullptr;
	return ViewportWidget && ViewportWidget->HasAnyUserFocusOrFocusedDescendants();
}

void UPauseMenuSubsystem::Open()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Menu || !Player)
	{
		return;
	}
	if (!Player->SetPause(true))
	{
		return;
	}
	Player->FlushPressedKeys();
	Menu = CreateWidget<UPauseMenuWidget>(Player, UPauseMenuWidget::StaticClass());
	Menu->OnResume.BindUObject(this, &ThisClass::Resume);
	Menu->OnSettings.BindUObject(this, &ThisClass::OpenSettings);
	Menu->OnNewGame.BindUObject(this, &ThisClass::NewGame);
	Menu->OnReturnToMenu.BindUObject(this, &ThisClass::ReturnToMenu);
	Menu->AddToViewport(900);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Menu->TakeWidget());
	Player->SetInputMode(InputMode);
	Player->SetShowMouseCursor(true);
	UE_LOG(LogPauseMenu, Display, TEXT("Paused."));
}

void UPauseMenuSubsystem::Resume()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Menu)
	{
		return;
	}
	Menu->RemoveFromParent();
	Menu = nullptr;
	if (Player)
	{
		Player->SetShowMouseCursor(false);
		Player->SetInputMode(FInputModeGameOnly());
		Player->SetPause(false);
		// Taking the mouse back can report one big jump: the camera must not swing with it.
		Player->SetIgnoreLookInput(true);
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Player, [Player]()
		{
			Player->ResetIgnoreLookInput();
		}));
	}
	UE_LOG(LogPauseMenu, Display, TEXT("Resumed."));
}

void UPauseMenuSubsystem::OpenSettings()
{
	if (!Menu || Settings)
	{
		return;
	}
	Settings = USettingsWidget::OpenSettingsMenu(this);
	if (Settings)
	{
		MenuVisibility = Menu->GetVisibility();
		Menu->SetVisibility(ESlateVisibility::Collapsed);
		Settings->OnClosed.BindUObject(this, &ThisClass::SettingsClosed);
	}
}

void UPauseMenuSubsystem::SettingsClosed()
{
	Settings = nullptr;
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Menu || !Player)
	{
		return;
	}
	// Back on the pause menu, with the keyboard so Esc resumes.
	Menu->SetVisibility(MenuVisibility);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Menu->TakeWidget());
	Player->SetInputMode(InputMode);
}

void UPauseMenuSubsystem::NewGame()
{
	// Same as Retry on the Game Over screen: progress is forgotten and the office loads again.
	if (UGameOverSubsystem* GameOver = GetWorld()->GetSubsystem<UGameOverSubsystem>())
	{
		GameOver->Retry();
	}
}

void UPauseMenuSubsystem::ReturnToMenu()
{
	if (UGameOverSubsystem* GameOver = GetWorld()->GetSubsystem<UGameOverSubsystem>())
	{
		GameOver->ReturnToMenu();
	}
}
