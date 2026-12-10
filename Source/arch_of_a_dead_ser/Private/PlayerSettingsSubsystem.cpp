#include "PlayerSettingsSubsystem.h"

#include "DeadServerUserSettings.h"
#include "Engine/World.h"

bool UPlayerSettingsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UPlayerSettingsSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->ApplyVolumes(&World);
	}
}
