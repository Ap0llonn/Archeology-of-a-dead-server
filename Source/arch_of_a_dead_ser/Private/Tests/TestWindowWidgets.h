#pragma once

#include "ApplicationWidgetBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/NamedSlot.h"
#include "Components/TextBlock.h"
#include "WindowFrameWidget.h"
#include "TestWindowWidgets.generated.h"

/** Automation-test frame: builds its own tree because native classes get no BindWidget binding. */
UCLASS(NotBlueprintable, HideDropdown)
class UTestWindowFrame : public UWindowFrameWidget
{
	GENERATED_BODY()

public:
	void StartDragForTest() { bDragging = true; }
	bool IsDraggingForTest() const { return bDragging; }
	void LoseCaptureForTest() { NativeOnMouseCaptureLost(FCaptureLostEvent(0, 0)); }

protected:
	virtual void NativeOnInitialized() override
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Root;
		TitleBar = WidgetTree->ConstructWidget<UBorder>();
		TitleText = WidgetTree->ConstructWidget<UTextBlock>();
		CloseButton = WidgetTree->ConstructWidget<UButton>();
		Content = WidgetTree->ConstructWidget<UNamedSlot>();
		Root->AddChild(TitleBar);
		Root->AddChild(TitleText);
		Root->AddChild(CloseButton);
		Root->AddChild(Content);
		Super::NativeOnInitialized();
	}
};

UCLASS(NotBlueprintable, HideDropdown)
class UTestAppWidget : public UApplicationWidgetBase
{
	GENERATED_BODY()

public:
	UTestAppWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {}
};
