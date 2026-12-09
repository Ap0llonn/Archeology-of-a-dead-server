#include "GameOverWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "ShiftClockSubsystem.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "GameOver"

namespace GameOverScreen
{
	constexpr float FadeInSeconds = 1.f;
	const FColor Dim(0x9a, 0xa3, 0xad);
	const FColor Bright(0xf2, 0xf4, 0xf6);
	const FColor Highlight(0xff, 0x9a, 0x3c);

	FLinearColor Linear(const FColor& Color) { return FLinearColor::FromSRGBColor(Color); }

	FSlateBrush Fill(float Opacity)
	{
		FSlateBrush Brush;
		Brush.DrawAs = Opacity > 0.f ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
		Brush.TintColor = FLinearColor(1.f, 1.f, 1.f, Opacity);
		return Brush;
	}
}

UGameOverWidget::UGameOverWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UFont> Mono(TEXT("/Engine/EngineFonts/DroidSansMono"));
	Font = Mono.Object;
	SetIsFocusable(true);
}

TSharedRef<SWidget> UGameOverWidget::RebuildWidget()
{
	// The tree must exist before the base class turns it into Slate.
	BuildTree();
	return Super::RebuildWidget();
}

void UGameOverWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Shown += DeltaTime;
	Column->SetRenderOpacity(FMath::Clamp(Shown / GameOverScreen::FadeInSeconds, 0.f, 1.f));
}

void UGameOverWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	UBorder* Root = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Root"));
	Root->SetBrushColor(FLinearColor::Black);
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Root;

	Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Column->SetRenderOpacity(0.f);
	Root->SetContent(Column);

	const UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this);
	AddText(Clock ? Clock->GetTimeText() : LOCTEXT("Time", "10:00"), 20, 260, GameOverScreen::Dim, 4.f);
	AddText(LOCTEXT("Title", "GAME OVER"), 46, 60, GameOverScreen::Bright, 12.f);
	AddText(LOCTEXT("Reason", "legacy01 went down. Production is down."), 14, 20, GameOverScreen::Dim, 56.f);
	AddButton(TEXT("Retry"), LOCTEXT("Retry", "Retry"))->OnClicked.AddDynamic(this, &ThisClass::HandleRetry);
	AddButton(TEXT("ReturnToMenu"), LOCTEXT("ReturnToMenu", "Return to Menu"))->OnClicked.AddDynamic(this, &ThisClass::HandleReturnToMenu);
}

void UGameOverWidget::AddText(const FText& Text, int32 Size, int32 Spacing, const FColor& Color, float SpaceBelow)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Info(Font, Size);
	Info.LetterSpacing = Spacing;
	Block->SetText(Text);
	Block->SetFont(Info);
	Block->SetColorAndOpacity(GameOverScreen::Linear(Color));
	UVerticalBoxSlot* TextSlot = Column->AddChildToVerticalBox(Block);
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetPadding(FMargin(0.f, 0.f, 0.f, SpaceBelow));
}

UButton* UGameOverWidget::AddButton(FName Name, const FText& Label)
{
	using namespace GameOverScreen;

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetWidthOverride(340.f);
	Box->SetHeightOverride(56.f);
	UVerticalBoxSlot* BoxSlot = Column->AddChildToVerticalBox(Box);
	BoxSlot->SetHorizontalAlignment(HAlign_Center);
	BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));

	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Name);
	FButtonStyle Style;
	Style.SetNormal(Fill(0.f));
	Style.SetHovered(Fill(0.08f));
	Style.SetPressed(Fill(0.14f));
	Style.SetNormalForeground(Linear(FColor(0xe6, 0xe9, 0xec)));
	Style.SetHoveredForeground(Linear(Highlight));
	Style.SetPressedForeground(Linear(Highlight));
	Button->SetStyle(Style);
	Box->AddChild(Button);

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Info(Font, 20);
	Info.LetterSpacing = 40;
	Text->SetText(Label);
	Text->SetFont(Info);
	// The button's colour, so it changes on hover.
	Text->SetColorAndOpacity(FSlateColor::UseForeground());
	UButtonSlot* TextSlot = Cast<UButtonSlot>(Button->AddChild(Text));
	TextSlot->SetHorizontalAlignment(HAlign_Center);
	TextSlot->SetVerticalAlignment(VAlign_Center);
	return Button;
}

void UGameOverWidget::HandleRetry()
{
	OnRetry.ExecuteIfBound();
}

void UGameOverWidget::HandleReturnToMenu()
{
	OnReturnToMenu.ExecuteIfBound();
}

#undef LOCTEXT_NAMESPACE
