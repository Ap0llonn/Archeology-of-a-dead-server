#include "WindowFrameWidget.h"

#include "ApplicationWidgetBase.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/NamedSlot.h"
#include "Components/TextBlock.h"

FVector2D WindowLayout::ClampFramePosition(FVector2D Desired, FVector2D FrameSize, FVector2D LayerSize, float TitleBarHeight)
{
	const double MaxX = FMath::Max(0.0, LayerSize.X - FrameSize.X);
	const double MaxY = FMath::Max(0.0, LayerSize.Y - TitleBarHeight);
	return FVector2D(FMath::Clamp(Desired.X, 0.0, MaxX), FMath::Clamp(Desired.Y, 0.0, MaxY));
}

void UWindowFrameWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleCloseClicked);
	}
	if (MinimizeButton)
	{
		MinimizeButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleMinimizeClicked);
	}
}

void UWindowFrameWidget::SetupFrame(FName InAppId, const FText& Title, UApplicationWidgetBase* AppWidget)
{
	AppId = InAppId;
	if (TitleText)
	{
		TitleText->SetText(Title);
	}
	if (Content)
	{
		Content->SetContent(AppWidget);
	}
}

void UWindowFrameWidget::HandleCloseClicked()
{
	OnCloseRequested.ExecuteIfBound();
}

void UWindowFrameWidget::HandleMinimizeClicked()
{
	OnMinimizeRequested.ExecuteIfBound();
}

FReply UWindowFrameWidget::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	OnFrameActivated.ExecuteIfBound();
	return Super::NativeOnPreviewMouseButtonDown(Geometry, MouseEvent);
}

FReply UWindowFrameWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	FVector2D Point, LayerSize;
	const bool bOnTitleBar = TitleBar && TitleBar->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition());
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && bOnTitleBar && GetLayerPoint(MouseEvent, Point, LayerSize))
	{
		bDragging = true;
		DragOffset = Point - GetTopLeft(LayerSize);
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return Super::NativeOnMouseButtonDown(Geometry, MouseEvent);
}

FReply UWindowFrameWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	FVector2D Point, LayerSize;
	if (bDragging && GetLayerPoint(MouseEvent, Point, LayerSize))
	{
		const FVector2D FrameSize = GetCachedGeometry().GetLocalSize();
		const float TitleHeight = TitleBar ? TitleBar->GetCachedGeometry().GetLocalSize().Y : 32.f;
		SetTopLeft(WindowLayout::ClampFramePosition(Point - DragOffset, FrameSize, LayerSize, TitleHeight), LayerSize);
		return FReply::Handled();
	}
	return Super::NativeOnMouseMove(Geometry, MouseEvent);
}

FReply UWindowFrameWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	if (bDragging && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return Super::NativeOnMouseButtonUp(Geometry, MouseEvent);
}

void UWindowFrameWidget::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	// Esc mid-drag, alt-tab or a focus steal: never keep following the cursor without a held button.
	bDragging = false;
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
}

bool UWindowFrameWidget::GetLayerPoint(const FPointerEvent& MouseEvent, FVector2D& OutPoint, FVector2D& OutLayerSize) const
{
	const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot);
	const UCanvasPanel* Layer = CanvasSlot ? Cast<UCanvasPanel>(CanvasSlot->Parent) : nullptr;
	if (!Layer || CanvasSlot->GetAnchors().IsStretchedHorizontal())
	{
		return false; // fullscreen windows don't move
	}
	const FGeometry& LayerGeometry = Layer->GetCachedGeometry();
	OutPoint = LayerGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	OutLayerSize = LayerGeometry.GetLocalSize();
	return true;
}

// Windows are anchored at the layer center with centered alignment; Position is the offset from center.
FVector2D UWindowFrameWidget::GetTopLeft(const FVector2D& LayerSize) const
{
	const UCanvasPanelSlot* CanvasSlot = CastChecked<UCanvasPanelSlot>(Slot);
	return LayerSize * 0.5 + CanvasSlot->GetPosition() - GetCachedGeometry().GetLocalSize() * 0.5;
}

void UWindowFrameWidget::SetTopLeft(const FVector2D& TopLeft, const FVector2D& LayerSize)
{
	UCanvasPanelSlot* CanvasSlot = CastChecked<UCanvasPanelSlot>(Slot);
	CanvasSlot->SetPosition(TopLeft - LayerSize * 0.5 + GetCachedGeometry().GetLocalSize() * 0.5);
}
