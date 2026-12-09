#include "PostcardWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "Postcard"

namespace PostcardScreen
{
	const FVector2D CardSize(1230.f, 820.f);
	constexpr float CardFadeSeconds = 3.f;
	constexpr float ButtonsAfterSeconds = 6.f;
	constexpr float ButtonsFadeSeconds = 1.f;
	/** Tossed on the table, not filed. */
	constexpr float CardAngle = -2.f;
}

UPostcardWidget::UPostcardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Texture(TEXT("/Game/Features/Ending/T_Postcard"));
	Postcard = Texture.Object;
}

void UPostcardWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	Cover = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Cover"));
	Cover->SetBrushColor(FLinearColor::Transparent);
	Cover->SetHorizontalAlignment(HAlign_Center);
	Cover->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Cover;

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Stack"));
	Cover->SetContent(Stack);

	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Card"));
	FSlateBrush Brush;
	Brush.SetResourceObject(Postcard);
	Brush.ImageSize = PostcardScreen::CardSize;
	Image->SetBrush(Brush);
	Image->SetRenderOpacity(0.f);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	Card = Image;
	UVerticalBoxSlot* CardSlot = Stack->AddChildToVerticalBox(Image);
	CardSlot->SetHorizontalAlignment(HAlign_Center);
	CardSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 30.f));

	Buttons = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Buttons"));
	Buttons->SetRenderOpacity(0.f);
	Buttons->SetVisibility(ESlateVisibility::HitTestInvisible);
	Stack->AddChildToVerticalBox(Buttons)->SetHorizontalAlignment(HAlign_Center);
	Column = Buttons;
	AddButton(TEXT("Retry"), LOCTEXT("PlayAgain", "Play Again"))->OnClicked.AddDynamic(this, &ThisClass::HandleRetry);
	AddButton(TEXT("ReturnToMenu"), LOCTEXT("ReturnToMenu", "Return to Menu"))->OnClicked.AddDynamic(this, &ThisClass::HandleReturnToMenu);
}

void UPostcardWidget::SetCover(const FLinearColor& Color)
{
	if (Cover)
	{
		Cover->SetBrushColor(Color);
	}
}

void UPostcardWidget::ShowPostcard()
{
	bPostcardShown = true;
}

void UPostcardWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	// Not the Game Over screen's fade.
	UUserWidget::NativeTick(Geometry, DeltaTime);
	if (!bPostcardShown || !Card || !Buttons)
	{
		return;
	}
	using namespace PostcardScreen;
	PostcardSeconds += DeltaTime;
	const float CardAlpha = FMath::SmoothStep(0.f, 1.f, PostcardSeconds / CardFadeSeconds);
	Card->SetRenderOpacity(CardAlpha);
	FWidgetTransform Transform;
	Transform.Angle = FMath::Lerp(CardAngle * 2.f, CardAngle, CardAlpha);
	Transform.Scale = FVector2D(FMath::Lerp(1.06f, 1.f, CardAlpha));
	Card->SetRenderTransform(Transform);

	const float ButtonsAlpha = FMath::Clamp((PostcardSeconds - ButtonsAfterSeconds) / ButtonsFadeSeconds, 0.f, 1.f);
	Buttons->SetRenderOpacity(ButtonsAlpha);
	Buttons->SetVisibility(ButtonsAlpha > 0.f ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
}

#undef LOCTEXT_NAMESPACE
