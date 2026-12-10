#include "InputModifierLookSettings.h"

#include "DeadServerUserSettings.h"

FInputActionValue UInputModifierLookSettings::ModifyRaw_Implementation(const UEnhancedPlayerInput* PlayerInput, FInputActionValue CurrentValue, float DeltaTime)
{
	const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	if (!Settings)
	{
		return CurrentValue;
	}
	const FVector Look = UDeadServerUserSettings::ApplyLook(CurrentValue.Get<FVector>(), Settings->MouseSensitivity, Settings->bInvertY);
	return FInputActionValue(CurrentValue.GetValueType(), Look);
}
