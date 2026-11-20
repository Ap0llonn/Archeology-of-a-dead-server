#include "WindowManager.h"

#include "ApplicationDefinition.h"
#include "ApplicationWidgetBase.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/PlayerController.h"
#include "UApplicationBase.h"

bool UWindowManager::EnsureWindowLayer(APlayerController* Player)
{
	if (WindowLayer)
	{
		return WindowLayer->GetOuter() == Player && WindowLayer->IsInViewport();
	}

	UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get();
	if (!Viewport)
	{
		return false;
	}

	UCanvasPanel* Layer = NewObject<UCanvasPanel>(Player);
	Layer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (!Viewport->AddWidgetForPlayer(Layer, Player->GetLocalPlayer(), FGameViewportWidgetSlot()))
	{
		return false;
	}
	WindowLayer = Layer;
	return true;
}

bool UWindowManager::ShowWindow(APlayerController* Player, UApplicationDefinition* Definition, UApplicationBase* App)
{
	if (!IsValid(Player) || !Player->GetLocalPlayer() || !IsValid(Definition) || !IsValid(App) ||
		Definition->AppId.IsNone() || !Definition->WidgetClass || Definition->WidgetClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return false;
	}

	const FName AppId = Definition->AppId;
	UApplicationWidgetBase* Window = FindWindow(AppId);
	if (!EnsureWindowLayer(Player))
	{
		return false;
	}

	if (!Window)
	{
		Window = CreateWidget<UApplicationWidgetBase>(Player, Definition->WidgetClass);
		if (!Window)
		{
			return false;
		}

		Window->BindApplication(App);
		Window->RequestActivation.BindUObject(this, &ThisClass::RequestActivation, AppId);
		UCanvasPanelSlot* Slot = WindowLayer->AddChildToCanvas(Window);
		if (Definition->bDefaultFullscreen)
		{
			Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			Slot->SetOffsets(FMargin(0.f));
		}
		else
		{
			Slot->SetAnchors(FAnchors(0.5f));
			Slot->SetAlignment(FVector2D(0.5, 0.5));
			Slot->SetPosition(FVector2D::ZeroVector);
			Slot->SetSize(Definition->DefaultWindowSize.ComponentMax(FVector2D(1.0, 1.0)));
		}
		Windows.Add(AppId, Window);
	}

	if (AppId != GetFrontWindowId())
	{
		WindowOrder.RemoveSingle(AppId);
		WindowOrder.Add(AppId);
		for (int32 Index = 0; Index < WindowOrder.Num(); ++Index)
		{
			if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Windows[WindowOrder[Index]]->Slot))
			{
				Slot->SetZOrder(Index);
			}
		}
	}

	if (!Window->HasUserFocus(Player) && !Window->HasUserFocusedDescendants(Player))
	{
		Window->SetUserFocus(Player);
	}
	return true;
}

void UWindowManager::CloseWindow(FName AppId)
{
	UApplicationWidgetBase* Window = FindWindow(AppId);
	if (!Window)
	{
		return;
	}

	const bool bWasFront = AppId == GetFrontWindowId();
	Windows.Remove(AppId);
	WindowOrder.RemoveSingle(AppId);
	Window->RequestActivation.Unbind();
	Window->BindApplication(nullptr);
	Window->RemoveFromParent();

	if (WindowOrder.IsEmpty())
	{
		WindowLayer->RemoveFromParent();
		WindowLayer = nullptr;
	}
	else if (bWasFront)
	{
		UApplicationWidgetBase* FrontWindow = FindWindow(GetFrontWindowId());
		if (APlayerController* Player = FrontWindow->GetOwningPlayer())
		{
			FrontWindow->SetUserFocus(Player);
		}
	}
}

void UWindowManager::Shutdown()
{
	OnActivationRequested.Unbind();
	while (!WindowOrder.IsEmpty())
	{
		CloseWindow(WindowOrder[0]);
	}
	if (WindowLayer)
	{
		WindowLayer->RemoveFromParent();
		WindowLayer = nullptr;
	}
}

FName UWindowManager::GetFrontWindowId() const
{
	return WindowOrder.IsEmpty() ? NAME_None : WindowOrder.Last();
}

UApplicationWidgetBase* UWindowManager::FindWindow(FName AppId) const
{
	return Windows.FindRef(AppId);
}

void UWindowManager::RequestActivation(FName AppId)
{
	if (AppId != GetFrontWindowId())
	{
		OnActivationRequested.ExecuteIfBound(AppId);
	}
}
