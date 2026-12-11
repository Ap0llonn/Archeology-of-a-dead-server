#include "SettingsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DeadServerUserSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "SettingsMenu"

namespace SettingsScreen
{
	// The pause and Game Over screens' colours.
	const FColor Dim(0x9a, 0xa3, 0xad);
	const FColor Bright(0xf2, 0xf4, 0xf6);
	const FColor Highlight(0xff, 0x9a, 0x3c);

	const float LabelWidth = 330.f;
	const float ControlWidth = 300.f;
	const float ValueWidth = 90.f;
	const float RowHeight = 44.f;

	FLinearColor Linear(const FColor& Color) { return FLinearColor::FromSRGBColor(Color); }

	FSlateBrush Fill(float Opacity)
	{
		FSlateBrush Brush;
		Brush.DrawAs = Opacity > 0.f ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
		Brush.TintColor = FLinearColor(1.f, 1.f, 1.f, Opacity);
		return Brush;
	}

	FText Percent(float Value)
	{
		return FText::Format(LOCTEXT("Percent", "{0}%"), FText::AsNumber(FMath::RoundToInt(Value * 100.f)));
	}

	FText Times(float Value)
	{
		FNumberFormattingOptions Format;
		Format.MinimumFractionalDigits = 1;
		Format.MaximumFractionalDigits = 1;
		return FText::Format(LOCTEXT("Times", "{0}x"), FText::AsNumber(Value, &Format));
	}
}

USettingsWidget::USettingsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FadeInSeconds = 0.15f;
}

USettingsWidget* USettingsWidget::OpenSettingsMenu(UObject* WorldContextObject)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	if (!Player)
	{
		return nullptr;
	}
	USettingsWidget* Screen = CreateWidget<USettingsWidget>(Player, StaticClass());
	// Above the main menu and the pause menu.
	Screen->AddToViewport(1000);
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(Screen->TakeWidget());
	Player->SetInputMode(InputMode);
	Player->SetShowMouseCursor(true);
	return Screen;
}

FText USettingsWidget::QualityName(int32 Level)
{
	switch (Level)
	{
	case 0: return LOCTEXT("Low", "Low");
	case 1: return LOCTEXT("Medium", "Medium");
	case 2: return LOCTEXT("High", "High");
	case 3: return LOCTEXT("Epic", "Epic");
	default: return LOCTEXT("Custom", "Custom");
	}
}

void USettingsWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	using namespace SettingsScreen;
	UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();

	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	// What is behind (the menu room or the office) stays faintly visible.
	Root->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.86f));
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Root;

	Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Column->SetRenderOpacity(0.f);
	Root->SetContent(Column);

	AddText(LOCTEXT("Title", "SETTINGS"), 46, 60, Bright, 40.f);
	if (!Settings)
	{
		AddText(LOCTEXT("NoSettings", "Settings are not available."), 16, 20, Dim, 40.f);
		AddButton(TEXT("Back"), LOCTEXT("Back", "Back"))->OnClicked.AddDynamic(this, &ThisClass::HandleBack);
		return;
	}

	AddSlider(TEXT("Sensitivity"), LOCTEXT("Sensitivity", "Mouse sensitivity"), Settings->MouseSensitivity,
		UDeadServerUserSettings::MinSensitivity, UDeadServerUserSettings::MaxSensitivity, 0.1f, SensitivityText)
		->OnValueChanged.AddDynamic(this, &ThisClass::HandleSensitivity);

	UButton* Previous = nullptr;
	UButton* Next = nullptr;
	AddChoice(TEXT("InvertY"), LOCTEXT("InvertY", "Invert Y"), InvertText, Previous, Next);
	Previous->OnClicked.AddDynamic(this, &ThisClass::HandleInvertY);
	Next->OnClicked.AddDynamic(this, &ThisClass::HandleInvertY);

	AddSlider(TEXT("Master"), LOCTEXT("Master", "Master volume"), Settings->MasterVolume, 0.f, 1.f, 0.05f, MasterText)
		->OnValueChanged.AddDynamic(this, &ThisClass::HandleMasterVolume);
	AddSlider(TEXT("Music"), LOCTEXT("Music", "Music"), Settings->MusicVolume, 0.f, 1.f, 0.05f, MusicText)
		->OnValueChanged.AddDynamic(this, &ThisClass::HandleMusicVolume);
	AddSlider(TEXT("Effects"), LOCTEXT("Effects", "Effects and ambience"), Settings->EffectsVolume, 0.f, 1.f, 0.05f, EffectsText)
		->OnValueChanged.AddDynamic(this, &ThisClass::HandleEffectsVolume);

	AddChoice(TEXT("Quality"), LOCTEXT("Quality", "Graphics quality"), QualityText, Previous, Next);
	Previous->OnClicked.AddDynamic(this, &ThisClass::HandleQualityDown);
	Next->OnClicked.AddDynamic(this, &ThisClass::HandleQualityUp);

	AddChoice(TEXT("Display"), LOCTEXT("Display", "Display"), DisplayText, Previous, Next);
	Previous->OnClicked.AddDynamic(this, &ThisClass::HandleDisplayMode);
	Next->OnClicked.AddDynamic(this, &ThisClass::HandleDisplayMode);

	AddChoice(TEXT("Hardcore"), LOCTEXT("Hardcore", "Hardcore mode (no hints)"), HardcoreText, Previous, Next);
	Previous->OnClicked.AddDynamic(this, &ThisClass::HandleHardcore);
	Next->OnClicked.AddDynamic(this, &ThisClass::HandleHardcore);

	// Space between the settings and Back.
	Cast<UVerticalBoxSlot>(Column->GetChildAt(Column->GetChildrenCount() - 1)->Slot)->SetPadding(FMargin(0.f, 0.f, 0.f, 36.f));
	AddButton(TEXT("Back"), LOCTEXT("Back", "Back"))->OnClicked.AddDynamic(this, &ThisClass::HandleBack);
	Refresh();
}

UTextBlock* USettingsWidget::MakeText(const FText& Text, int32 Size, int32 Spacing, const FColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Info(Font, Size);
	Info.LetterSpacing = Spacing;
	Block->SetText(Text);
	Block->SetFont(Info);
	Block->SetColorAndOpacity(SettingsScreen::Linear(Color));
	return Block;
}

UButton* USettingsWidget::MakeButton(FName Name, const FText& Label, int32 Size)
{
	using namespace SettingsScreen;
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	FButtonStyle Style;
	Style.SetNormal(Fill(0.f));
	Style.SetHovered(Fill(0.08f));
	Style.SetPressed(Fill(0.14f));
	Style.SetNormalForeground(Linear(FColor(0xe6, 0xe9, 0xec)));
	Style.SetHoveredForeground(Linear(Highlight));
	Style.SetPressedForeground(Linear(Highlight));
	Button->SetStyle(Style);

	UTextBlock* Text = MakeText(Label, Size, 40, Bright);
	// The button's colour, so it changes on hover.
	Text->SetColorAndOpacity(FSlateColor::UseForeground());
	UButtonSlot* TextSlot = Cast<UButtonSlot>(Button->AddChild(Text));
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetVerticalAlignment(VAlign_Center);
	return Button;
}

void USettingsWidget::AddRow(const FText& Label, UWidget* Control)
{
	using namespace SettingsScreen;
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* RowSlot = Column->AddChildToVerticalBox(Row);
	RowSlot->SetHorizontalAlignment(HAlign_Center);
	RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>();
	LabelBox->SetWidthOverride(LabelWidth);
	LabelBox->SetHeightOverride(RowHeight);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelBox);
	LabelSlot->SetVerticalAlignment(VAlign_Center);
	UTextBlock* Text = MakeText(Label.ToUpper(), 16, 120, Dim);
	LabelBox->AddChild(Text);
	if (UPanelSlot* TextSlot = Text->Slot)
	{
		Cast<USizeBoxSlot>(TextSlot)->SetVerticalAlignment(VAlign_Center);
	}

	UHorizontalBoxSlot* ControlSlot = Row->AddChildToHorizontalBox(Control);
	ControlSlot->SetVerticalAlignment(VAlign_Center);
}

USlider* USettingsWidget::AddSlider(FName Name, const FText& Label, float Value, float Min, float Max, float Step, TObjectPtr<UTextBlock>& ValueText)
{
	using namespace SettingsScreen;
	UHorizontalBox* Control = WidgetTree->ConstructWidget<UHorizontalBox>();

	USizeBox* SliderBox = WidgetTree->ConstructWidget<USizeBox>();
	SliderBox->SetWidthOverride(ControlWidth);
	SliderBox->SetHeightOverride(RowHeight);
	Control->AddChildToHorizontalBox(SliderBox)->SetVerticalAlignment(VAlign_Center);

	USlider* Slider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass(), Name);
	Slider->SetMinValue(Min);
	Slider->SetMaxValue(Max);
	Slider->SetStepSize(Step);
	Slider->SetValue(Value);
	Slider->SetSliderBarColor(FLinearColor(1.f, 1.f, 1.f, 0.25f));
	Slider->SetSliderHandleColor(Linear(Highlight));
	SliderBox->AddChild(Slider);

	USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>();
	ValueBox->SetWidthOverride(ValueWidth);
	UHorizontalBoxSlot* ValueSlot = Control->AddChildToHorizontalBox(ValueBox);
	ValueSlot->SetVerticalAlignment(VAlign_Center);
	ValueSlot->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
	ValueText = MakeText(FText::GetEmpty(), 16, 40, Bright);
	ValueBox->AddChild(ValueText);

	AddRow(Label, Control);
	return Slider;
}

void USettingsWidget::AddChoice(FName Name, const FText& Label, TObjectPtr<UTextBlock>& ValueText, UButton*& Previous, UButton*& Next)
{
	using namespace SettingsScreen;
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetWidthOverride(ControlWidth + ValueWidth + 20.f);
	Box->SetHeightOverride(RowHeight);
	UHorizontalBox* Control = WidgetTree->ConstructWidget<UHorizontalBox>();
	Box->AddChild(Control);

	auto Arrow = [&](const TCHAR* Suffix, const FText& Glyph)
	{
		USizeBox* ArrowBox = WidgetTree->ConstructWidget<USizeBox>();
		ArrowBox->SetWidthOverride(RowHeight);
		ArrowBox->SetHeightOverride(RowHeight);
		UButton* Button = MakeButton(FName(*(Name.ToString() + Suffix)), Glyph, 18);
		ArrowBox->AddChild(Button);
		return TPair<USizeBox*, UButton*>(ArrowBox, Button);
	};

	const TPair<USizeBox*, UButton*> Left = Arrow(TEXT("_Previous"), LOCTEXT("Previous", "<"));
	Control->AddChildToHorizontalBox(Left.Key)->SetVerticalAlignment(VAlign_Center);

	ValueText = MakeText(FText::GetEmpty(), 16, 120, Bright);
	ValueText->SetJustification(ETextJustify::Center);
	UHorizontalBoxSlot* ValueSlot = Control->AddChildToHorizontalBox(ValueText);
	ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ValueSlot->SetVerticalAlignment(VAlign_Center);
	ValueSlot->SetHorizontalAlignment(HAlign_Center);

	const TPair<USizeBox*, UButton*> Right = Arrow(TEXT("_Next"), LOCTEXT("Next", ">"));
	Control->AddChildToHorizontalBox(Right.Key)->SetVerticalAlignment(VAlign_Center);

	Previous = Left.Value;
	Next = Right.Value;
	AddRow(Label, Box);
}

void USettingsWidget::Refresh()
{
	using namespace SettingsScreen;
	const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	if (!Settings || !SensitivityText)
	{
		return;
	}
	SensitivityText->SetText(Times(Settings->MouseSensitivity));
	InvertText->SetText(Settings->bInvertY ? LOCTEXT("On", "ON") : LOCTEXT("Off", "OFF"));
	MasterText->SetText(Percent(Settings->MasterVolume));
	MusicText->SetText(Percent(Settings->MusicVolume));
	EffectsText->SetText(Percent(Settings->EffectsVolume));
	QualityText->SetText(QualityName(Settings->GetOverallScalabilityLevel()).ToUpper());
	DisplayText->SetText(Settings->GetFullscreenMode() == EWindowMode::Windowed ? LOCTEXT("Windowed", "WINDOWED") : LOCTEXT("Fullscreen", "FULLSCREEN"));
	HardcoreText->SetText(Settings->bHardcore ? LOCTEXT("On", "ON") : LOCTEXT("Off", "OFF"));
}

void USettingsWidget::HandleSensitivity(float Value)
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetMouseSensitivity(Value);
		Refresh();
	}
}

void USettingsWidget::HandleMasterVolume(float Value)
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetMasterVolume(Value);
		Settings->ApplyVolumes(this);
		Refresh();
	}
}

void USettingsWidget::HandleMusicVolume(float Value)
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetMusicVolume(Value);
		Settings->ApplyVolumes(this);
		Refresh();
	}
}

void USettingsWidget::HandleEffectsVolume(float Value)
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetEffectsVolume(Value);
		Settings->ApplyVolumes(this);
		Refresh();
	}
}

void USettingsWidget::HandleInvertY()
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->bInvertY = !Settings->bInvertY;
		Refresh();
	}
}

void USettingsWidget::HandleHardcore()
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetHardcore(!Settings->bHardcore);
		Refresh();
	}
}

void USettingsWidget::SetQuality(int32 Level)
{
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SetOverallScalabilityLevel(FMath::Clamp(Level, 0, 3));
		Settings->ApplyNonResolutionSettings();
		Refresh();
	}
}

void USettingsWidget::HandleQualityDown()
{
	if (const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		const int32 Level = Settings->GetOverallScalabilityLevel();
		// From Custom, the arrows start at High.
		SetQuality(Level < 0 ? 2 : Level - 1);
	}
}

void USettingsWidget::HandleQualityUp()
{
	if (const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		const int32 Level = Settings->GetOverallScalabilityLevel();
		SetQuality(Level < 0 ? 2 : Level + 1);
	}
}

void USettingsWidget::HandleDisplayMode()
{
	UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	if (!Settings)
	{
		return;
	}
	const FIntPoint Desktop = Settings->GetDesktopResolution();
	if (Settings->GetFullscreenMode() == EWindowMode::Windowed)
	{
		// Borderless fullscreen at the screen's own size: the Mac has no exclusive fullscreen.
		Settings->SetFullscreenMode(EWindowMode::WindowedFullscreen);
		Settings->SetScreenResolution(Desktop);
	}
	else
	{
		Settings->SetFullscreenMode(EWindowMode::Windowed);
		Settings->SetScreenResolution(FIntPoint(Desktop.X * 3 / 4, Desktop.Y * 3 / 4));
	}
	Settings->ApplyResolutionSettings(false);
	Refresh();
}

void USettingsWidget::HandleBack()
{
	Close();
}

void USettingsWidget::Close()
{
	if (bClosed)
	{
		return;
	}
	bClosed = true;
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->SaveSettings();
	}
	RemoveFromParent();
	OnClosed.ExecuteIfBound();
}

void USettingsWidget::NativeDestruct()
{
	// Leaving the level with the screen open (New Game, Return to Menu) still keeps the changes.
	if (!bClosed)
	{
		if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
		{
			Settings->SaveSettings();
		}
	}
	Super::NativeDestruct();
}

FReply USettingsWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::Escape && !KeyEvent.IsRepeat())
	{
		Close();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, KeyEvent);
}

FReply USettingsWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	// A click beside the controls keeps the keyboard here, so Esc still goes back.
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}

#undef LOCTEXT_NAMESPACE
