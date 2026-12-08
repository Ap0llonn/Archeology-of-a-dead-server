#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerHudWidget.generated.h"

class APlayerController;
class UImage;

/**
 * Base of WBP_Hud. Shows the Crosshair image, or the InteractHand image while the player looks at
 * something the interact key would work on. Uses the same trace as IA_Interact in BP_Player.
 */
UCLASS(Abstract)
class ARCH_OF_A_DEAD_SER_API UPlayerHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPlayerHudWidget(const FObjectInitializer& ObjectInitializer);

	/** Keep equal to the trace length in BP_Player's IA_Interact. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractDistance = 300.f;

	/** BPI_Interactable: what an actor must implement to get the hand. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	TSubclassOf<UInterface> InteractableInterface;

	/** True if pressing interact now would reach an interactable actor. */
	bool IsLookingAtInteractable(const APlayerController* Player) const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Crosshair;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> InteractHand;

private:
	void ShowHand(bool bShow);

	bool bHandShown = false;
};
