#pragma once

#include "CoreMinimal.h"
#include "InputModifiers.h"
#include "InputModifierLookSettings.generated.h"

/** Mouse sensitivity and Invert Y from the Settings menu. On IA_MouseLook and IA_Look, so every look mapping gets it. */
UCLASS(NotBlueprintable, meta = (DisplayName = "Player Look Settings"))
class ARCH_OF_A_DEAD_SER_API UInputModifierLookSettings : public UInputModifier
{
	GENERATED_BODY()

protected:
	virtual FInputActionValue ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime) override;
};
