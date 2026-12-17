#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GraphicsAutoDetectSubsystem.generated.h"

/**
 * On the very first launch, benchmarks the PC and picks Low, Medium or High instead of the engine's Epic.
 * Runs once per install and never touches a quality the player already chose (see UDeadServerUserSettings).
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UGraphicsAutoDetectSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
};
