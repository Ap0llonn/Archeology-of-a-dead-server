#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ApplicationDefinition.generated.h"

class UApplicationBase;
class UApplicationWidgetBase;
class UTexture2D;

/** Shared configuration. Each OS creates its own application and widget instances. */
UCLASS(BlueprintType)
class ARCH_OF_A_DEAD_SER_API UApplicationDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Application")
	FName AppId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Application")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Application")
	TSubclassOf<UApplicationBase> ApplicationClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSubclassOf<UApplicationWidgetBase> WidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UTexture2D> Icon;

	/** Color of the desktop icon's notification badge. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	FLinearColor BadgeColor = FLinearColor(0.10f, 0.75f, 0.65f, 1.f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	bool bDefaultFullscreen = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "1", EditCondition = "!bDefaultFullscreen"))
	FVector2D DefaultWindowSize = FVector2D(900, 600);
};
