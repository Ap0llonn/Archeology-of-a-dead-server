#include "GraphicsAutoDetectSubsystem.h"

#include "DeadServerUserSettings.h"
#include "Misc/App.h"

bool UGraphicsAutoDetectSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	// Not in the editor (PIE keeps the editor's own quality) and not without a renderer (the GPU score would be 0).
	return !GIsEditor && !IsRunningDedicatedServer() && FApp::CanEverRender();
}

void UGraphicsAutoDetectSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// The game instance starts after the renderer and the saved settings are loaded, before the first map.
	if (UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get())
	{
		Settings->RunFirstLaunchAutoDetect(true);
	}
}
