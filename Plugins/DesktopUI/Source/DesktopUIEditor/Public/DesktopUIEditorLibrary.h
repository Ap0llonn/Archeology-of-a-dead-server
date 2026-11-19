#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DesktopUIEditorLibrary.generated.h"

UCLASS()
class DESKTOPUIEDITOR_API UDesktopUIEditorLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    // Run in the isolated host. Creates new assets; never replaces an existing asset.
    UFUNCTION(BlueprintCallable,Category="Desktop UI|Editor") static bool CreateDemoAssets();
    UFUNCTION(BlueprintCallable,Category="Desktop UI|Editor") static bool ValidateDemoAssets();
};
