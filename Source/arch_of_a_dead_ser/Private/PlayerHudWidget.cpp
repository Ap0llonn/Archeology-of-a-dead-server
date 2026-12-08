#include "PlayerHudWidget.h"

#include "Camera/CameraComponent.h"
#include "Components/Image.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

UPlayerHudWidget::UPlayerHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FClassFinder<UInterface> Interactable(TEXT("/Game/Core/Interface/BPI_Interactable"));
	InteractableInterface = Interactable.Class;
}

void UPlayerHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ShowHand(false);
}

void UPlayerHudWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);

	const bool bShow = IsLookingAtInteractable(GetOwningPlayer());
	if (bShow != bHandShown)
	{
		ShowHand(bShow);
	}
}

bool UPlayerHudWidget::IsLookingAtInteractable(const APlayerController* Player) const
{
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	// The cursor is up on computers and in the inventory, where interact does nothing.
	if (!Pawn || !InteractableInterface || Player->bShowMouseCursor)
	{
		return false;
	}

	// BP_Player ignores interact while an item is being inspected.
	const FBoolProperty* Inspecting = FindFProperty<FBoolProperty>(Pawn->GetClass(), TEXT("IsInspecting"));
	if (Inspecting && Inspecting->GetPropertyValue_InContainer(Pawn))
	{
		return false;
	}

	const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	if (!Camera)
	{
		return false;
	}

	const FVector Start = Camera->GetComponentLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(InteractHand), /*bTraceComplex*/ false, Pawn);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Camera->GetForwardVector() * InteractDistance,
		ECC_Visibility, Params))
	{
		return false;
	}
	const AActor* Target = Hit.GetActor();
	return Target && Target->GetClass()->ImplementsInterface(InteractableInterface);
}

void UPlayerHudWidget::ShowHand(bool bShow)
{
	bHandShown = bShow;
	if (InteractHand)
	{
		InteractHand->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (Crosshair)
		{
			Crosshair->SetVisibility(bShow ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
		}
	}
}
