#include "DifficultyWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "DeadServerUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "DifficultyMenu"

const TCHAR* UDifficultyWidget::GameMap = TEXT("/Game/Maps/MainOffice");

UDifficultyWidget::UDifficultyWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FadeInSeconds = 0.15f;
}

UDifficultyWidget* UDifficultyWidget::OpenDifficultyMenu(UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player)
	{
		return nullptr;
	}
	UDifficultyWidget* Screen = CreateWidget<UDifficultyWidget>(Player, StaticClass());
	// Above the main menu.
	Screen->AddToViewport(1000);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Screen->TakeWidget());
	Player->SetInputMode(InputMode);
	Player->SetShowMouseCursor(true);
	return Screen;
}

void UDifficultyWidget::ApplyDifficulty(bool bHardcore, bool bSave)
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetHardcore(bHardcore);
		if (bSave)
		{
			Settings->SaveSettings();
		}
	}
}

void UDifficultyWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	// The menu room stays faintly visible behind, like the Settings screen.
	Root->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.86f));
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Root;

	Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Column->SetRenderOpacity(0.f);
	Root->SetContent(Column);

	const FColor Dim(0x9a, 0xa3, 0xad);
	const FColor Bright(0xf2, 0xf4, 0xf6);
	AddText(LOCTEXT("Title", "DIFFICULTY"), 46, 60, Bright, 48.f);

	NormalButton = AddButton(TEXT("Normal"), LOCTEXT("Normal", "Normal"));
	NormalButton->OnClicked.AddDynamic(this, &ThisClass::HandleNormal);
	AddText(LOCTEXT("NormalInfo", "Hints show you where to look."), 13, 20, Dim, 28.f);

	HardcoreButton = AddButton(TEXT("Hardcore"), LOCTEXT("Hardcore", "Hardcore"));
	HardcoreButton->OnClicked.AddDynamic(this, &ThisClass::HandleHardcore);
	AddText(LOCTEXT("HardcoreInfo", "No hints. Only the first steps, then: fix the issue."), 13, 20, Dim, 44.f);

	AddButton(TEXT("Back"), LOCTEXT("Back", "Back"))->OnClicked.AddDynamic(this, &ThisClass::HandleBack);
}

void UDifficultyWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// The current setting starts highlighted, so Enter keeps it.
	const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	UButton* Current = Settings && Settings->bHardcore ? HardcoreButton : NormalButton;
	if (Current)
	{
		Current->SetKeyboardFocus();
	}
}

FReply UDifficultyWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Escape && !KeyEvent.IsRepeat())
	{
		HandleBack();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, KeyEvent);
}

FReply UDifficultyWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	// A click beside the buttons keeps the keyboard here, so Esc still goes back.
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}

void UDifficultyWidget::HandleNormal()
{
	Start(false);
}

void UDifficultyWidget::HandleHardcore()
{
	Start(true);
}

void UDifficultyWidget::HandleBack()
{
	if (!bStarting)
	{
		RemoveFromParent();
	}
}

void UDifficultyWidget::Start(bool bHardcore)
{
	if (bStarting)
	{
		return;
	}
	bStarting = true;
	ApplyDifficulty(bHardcore);
	// What the main menu's New Game did before: game input, no cursor, then the office.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->SetInputMode(FInputModeGameOnly());
		Player->SetShowMouseCursor(false);
	}
	UGameplayStatics::OpenLevel(this, FName(GameMap));
}

#undef LOCTEXT_NAMESPACE
