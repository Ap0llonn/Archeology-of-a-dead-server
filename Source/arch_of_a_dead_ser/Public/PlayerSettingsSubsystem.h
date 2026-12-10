#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlayerSettingsSubsystem.generated.h"

/** Puts the saved volume settings back on the audio device each time a level starts (main menu and office). */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPlayerSettingsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
