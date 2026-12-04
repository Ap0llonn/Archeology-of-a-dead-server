#include "WindowManager.h"

#include "ApplicationDefinition.h"
#include "ApplicationWidgetBase.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/PlayerController.h"
#include "UApplicationBase.h"
#include "WindowFrameWidget.h"

namespace
{
	constexpr double CascadeOffset = 24.0;
}

bool UWindowManager::ShowWindow(APlayerController* Player, UApplicationDefinition* Definition, UApplicationBase* App)
{
	if (!IsValid(Player) || !Player->GetLocalPlayer() || !IsValid(Definition) || !IsValid(App) || !Host ||
		Definition->AppId.IsNone() || !Definition->WidgetClass || Definition->WidgetClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return false;
	}

	const FName AppId = Definition->AppId;
	if (!FindWindow(AppId))
	{
		UApplicationWidgetBase* Window = CreateWidget<UApplicationWidgetBase>(Player, Definition->WidgetClass);
		if (!Window)
		{
			return false;
		}
		Window->BindApplication(App);
		Window->RequestActivation.BindUObject(this, &ThisClass::RequestActivation, AppId);
		if (!AddWindow(AppId, Definition->DisplayName, Window, Definition->DefaultWindowSize, Definition->bDefaultFullscreen))
		{
			Window->RequestActivation.Unbind();
			Window->BindApplication(nullptr);
			return false;
		}
	}

	if (MinimizedWindows.Remove(AppId) > 0)
	{
		if (UWindowFrameWidget* Frame = FindFrame(AppId))
		{
			Frame->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
	}
	BringToFront(AppId);
	UApplicationWidgetBase* Window = FindWindow(AppId);
	if (!Window->HasUserFocus(Player) && !Window->HasUserFocusedDescendants(Player))
	{
		Window->SetUserFocus(Player);
	}
	return true;
}

bool UWindowManager::AddWindow(FName AppId, const FText& Title, UApplicationWidgetBase* AppWidget, FVector2D Size, bool bFullscreen)
{
	if (!Host || !FrameClass || AppId.IsNone() || !AppWidget || Frames.Contains(AppId))
	{
		return false;
	}
	APlayerController* Owner = AppWidget->GetOwningPlayer();
	UWindowFrameWidget* Frame = Owner ? CreateWidget<UWindowFrameWidget>(Owner, FrameClass)
		: CreateWidget<UWindowFrameWidget>(AppWidget->GetWorld(), FrameClass);
	if (!Frame)
	{
		return false;
	}
	Frame->SetupFrame(AppId, Title, AppWidget);
	Frame->OnFrameActivated.BindUObject(this, &ThisClass::RequestActivation, AppId);
	Frame->OnCloseRequested.BindLambda([this, AppId]() { OnCloseRequested.ExecuteIfBound(AppId); });
	Frame->OnMinimizeRequested.BindLambda([this, AppId]() { OnMinimizeRequested.ExecuteIfBound(AppId); });

	FPlacement& Placement = Placements.Add(AppId);
	Placement.bFullscreen = bFullscreen;
	Placement.Size = Size.ComponentMax(FVector2D(1.0, 1.0));
	Placement.Position = FVector2D(CascadeOffset * WindowOrder.Num());

	Frames.Add(AppId, Frame);
	Windows.Add(AppId, AppWidget);
	WindowOrder.Add(AppId);
	AttachFrame(AppId);
	ApplyZOrder();
	return true;
}

void UWindowManager::AttachFrame(FName AppId)
{
	UWindowFrameWidget* Frame = Frames.FindRef(AppId);
	const FPlacement* Placement = Placements.Find(AppId);
	if (!Host || !Frame || !Placement)
	{
		return;
	}
	UCanvasPanelSlot* FrameSlot = Host->AddChildToCanvas(Frame);
	if (Placement->bFullscreen)
	{
		FrameSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		FrameSlot->SetOffsets(FMargin(0.f));
	}
	else
	{
		// Centered anchor; Position is the offset from the layer center (see UWindowFrameWidget).
		FrameSlot->SetAnchors(FAnchors(0.5f));
		FrameSlot->SetAlignment(FVector2D(0.5, 0.5));
		FrameSlot->SetSize(Placement->Size);
		FrameSlot->SetPosition(Placement->Position);
	}
}

void UWindowManager::SavePlacements()
{
	for (const auto& Entry : Frames)
	{
		const UCanvasPanelSlot* FrameSlot = Cast<UCanvasPanelSlot>(Entry.Value->Slot);
		FPlacement* Placement = Placements.Find(Entry.Key);
		if (FrameSlot && Placement && !Placement->bFullscreen)
		{
			Placement->Position = FrameSlot->GetPosition();
			Placement->Size = FrameSlot->GetSize();
		}
	}
}

void UWindowManager::SetHost(UCanvasPanel* InHost)
{
	if (InHost == Host)
	{
		return;
	}
	SavePlacements();
	for (const auto& Entry : Frames)
	{
		Entry.Value->RemoveFromParent();
	}
	Host = InHost;
	for (const FName& AppId : WindowOrder)
	{
		AttachFrame(AppId);
	}
	ApplyZOrder();
}

void UWindowManager::BringToFront(FName AppId)
{
	if (AppId != GetFrontWindowId() && WindowOrder.Contains(AppId))
	{
		WindowOrder.RemoveSingle(AppId);
		WindowOrder.Add(AppId);
		ApplyZOrder();
	}
}

void UWindowManager::ApplyZOrder()
{
	for (int32 Index = 0; Index < WindowOrder.Num(); ++Index)
	{
		const UWindowFrameWidget* Frame = Frames.FindRef(WindowOrder[Index]);
		if (UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr)
		{
			FrameSlot->SetZOrder(Index);
		}
	}
}

void UWindowManager::MinimizeWindow(FName AppId)
{
	UWindowFrameWidget* Frame = Frames.FindRef(AppId);
	if (!Frame || MinimizedWindows.Contains(AppId))
	{
		return;
	}
	MinimizedWindows.Add(AppId);
	Frame->SetVisibility(ESlateVisibility::Collapsed);
	// Behind every other window, so the visible ones keep their relative order above it.
	WindowOrder.RemoveSingle(AppId);
	WindowOrder.Insert(AppId, 0);
	ApplyZOrder();

	UApplicationWidgetBase* FrontWindow = FindWindow(GetFrontVisibleWindowId());
	if (APlayerController* Player = FrontWindow ? FrontWindow->GetOwningPlayer() : nullptr)
	{
		FrontWindow->SetUserFocus(Player);
	}
}

void UWindowManager::CloseWindow(FName AppId)
{
	UWindowFrameWidget* Frame = Frames.FindRef(AppId);
	UApplicationWidgetBase* Window = FindWindow(AppId);
	if (!Frame || !Window)
	{
		return;
	}
	const bool bWasFront = AppId == GetFrontWindowId();
	Frames.Remove(AppId);
	Windows.Remove(AppId);
	Placements.Remove(AppId);
	WindowOrder.RemoveSingle(AppId);
	MinimizedWindows.Remove(AppId);
	Frame->OnFrameActivated.Unbind();
	Frame->OnCloseRequested.Unbind();
	Frame->OnMinimizeRequested.Unbind();
	Window->RequestActivation.Unbind();
	Window->BindApplication(nullptr);
	Frame->RemoveFromParent();

	if (bWasFront && !GetFrontVisibleWindowId().IsNone())
	{
		UApplicationWidgetBase* FrontWindow = FindWindow(GetFrontVisibleWindowId());
		if (APlayerController* Player = FrontWindow ? FrontWindow->GetOwningPlayer() : nullptr)
		{
			FrontWindow->SetUserFocus(Player);
		}
	}
}

void UWindowManager::Shutdown()
{
	OnActivationRequested.Unbind();
	OnCloseRequested.Unbind();
	OnMinimizeRequested.Unbind();
	while (!WindowOrder.IsEmpty())
	{
		CloseWindow(WindowOrder.Last());
	}
	Host = nullptr;
}

FName UWindowManager::GetFrontWindowId() const
{
	return WindowOrder.IsEmpty() ? NAME_None : WindowOrder.Last();
}

FName UWindowManager::GetFrontVisibleWindowId() const
{
	for (int32 Index = WindowOrder.Num() - 1; Index >= 0; --Index)
	{
		if (!MinimizedWindows.Contains(WindowOrder[Index]))
		{
			return WindowOrder[Index];
		}
	}
	return NAME_None;
}

UApplicationWidgetBase* UWindowManager::FindWindow(FName AppId) const
{
	return Windows.FindRef(AppId);
}

void UWindowManager::RequestActivation(FName AppId)
{
	if (AppId != GetFrontVisibleWindowId())
	{
		OnActivationRequested.ExecuteIfBound(AppId);
	}
}
