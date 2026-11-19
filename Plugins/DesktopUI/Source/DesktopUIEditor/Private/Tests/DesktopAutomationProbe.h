#pragma once
#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DesktopApplication.h"
#include "DesktopAutomationProbe.generated.h"

UCLASS()
class UDesktopAutomationProbe : public UObject
{
    GENERATED_BODY()
public:
    TFunction<void()> Callback;
    UFUNCTION() void WindowsChanged() { if (Callback) Callback(); }
};

UCLASS()
class UDesktopGeometryProbeApp : public UDesktopApplication
{
    GENERATED_BODY()
public:
    virtual void OnApplicationOpened_Implementation(UDesktopContext*) override { OpenedSize=GetWindowSize(); }
    FVector2D OpenedSize=FVector2D::ZeroVector;
};
