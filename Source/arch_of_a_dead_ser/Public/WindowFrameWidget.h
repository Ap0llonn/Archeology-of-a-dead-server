#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WindowFrameWidget.generated.h"

class UApplicationWidgetBase;
class UButton;
class UNamedSlot;
class UTextBlock;

namespace WindowLayout
{
	/** Top-left position that keeps the whole title bar inside the layer. */
	ARCH_OF_A_DEAD_SER_API FVector2D ClampFramePosition(FVector2D Desired, FVector2D FrameSize, FVector2D LayerSize,
		float TitleBarHeight);
}

/** Window chrome around an app widget: title bar (drag), title, minimize/close buttons and content slot. */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UWindowFrameWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetupFrame(FName InAppId, const FText& Title, UApplicationWidgetBase* AppWidget);
	FName GetAppId() const { return AppId; }

	FSimpleDelegate OnFrameActivated;
	FSimpleDelegate OnCloseRequested;
	FSimpleDelegate OnMinimizeRequested;

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TitleBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> CloseButton;

	/** Optional so older frame blueprints without a minimize button keep working. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> MinimizeButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNamedSlot> Content;

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

	bool bDragging = false;

private:
	FName AppId;
	FVector2D DragOffset = FVector2D::ZeroVector;

	UFUNCTION()
	void HandleCloseClicked();

	UFUNCTION()
	void HandleMinimizeClicked();

	/** Mouse position in the parent layer's local space; false when not in a canvas layer. */
	bool GetLayerPoint(const FPointerEvent& MouseEvent, FVector2D& OutPoint, FVector2D& OutLayerSize) const;
	FVector2D GetTopLeft(const FVector2D& LayerSize) const;
	void SetTopLeft(const FVector2D& TopLeft, const FVector2D& LayerSize);
};
