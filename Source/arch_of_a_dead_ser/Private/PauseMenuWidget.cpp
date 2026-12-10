#include "PauseMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "ShiftClockSubsystem.h"

#define LOCTEXT_NAMESPACE "PauseMenu"

UPauseMenuWidget::UPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FadeInSeconds = 0.15f;
}

void UPauseMenuWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	// The office stays faintly visible behind the menu.
	Root->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.78f));
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Root;

	Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Column->SetRenderOpacity(0.f);
	Root->SetContent(Column);

	const FColor Dim(0x9a, 0xa3, 0xad);
	const FColor Bright(0xf2, 0xf4, 0xf6);
	if (const UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this))
	{
		AddText(Clock->GetTimeText(), 20, 260, Dim, 4.f);
	}
	AddText(LOCTEXT("Title", "PAUSED"), 46, 60, Bright, 56.f);
	AddButton(TEXT("Resume"), LOCTEXT("Resume", "Resume"))->OnClicked.AddDynamic(this, &ThisClass::HandleResume);
	AddButton(TEXT("Settings"), LOCTEXT("Settings", "Settings"))->OnClicked.AddDynamic(this, &ThisClass::HandleSettings);
	AddButton(TEXT("NewGame"), LOCTEXT("NewGame", "New Game"))->OnClicked.AddDynamic(this, &ThisClass::HandleNewGame);
	AddButton(TEXT("ReturnToMenu"), LOCTEXT("ReturnToMenu", "Return to Menu"))->OnClicked.AddDynamic(this, &ThisClass::HandleReturnToMenu);
}

FReply UPauseMenuWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Escape && !KeyEvent.IsRepeat())
	{
		HandleResume();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, KeyEvent);
}

FReply UPauseMenuWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	// A click beside the buttons must not take the keyboard away, or Esc could no longer resume.
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}

void UPauseMenuWidget::HandleResume()
{
	OnResume.ExecuteIfBound();
}

void UPauseMenuWidget::HandleNewGame()
{
	OnNewGame.ExecuteIfBound();
}

void UPauseMenuWidget::HandleSettings()
{
	OnSettings.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE
