#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DesktopTypes.h"
#include "DesktopApplicationDefinition.generated.h"
class UDesktopApplication;
class UDesktopWidget;
class UDesktopWindowFrame;
class UTexture2D;

UCLASS(BlueprintType)
class DESKTOPUI_API UDesktopApplicationDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Application") FName AppId;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Application") FText Title;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Application") TObjectPtr<UTexture2D> Icon;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Application") TSubclassOf<UDesktopApplication> ContentWidgetClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Application") FDesktopWindowConfig WindowConfig;
};

UCLASS(BlueprintType)
class DESKTOPUI_API UDesktopComputerProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer") FName ComputerId = "DemoComputer";
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer") TArray<TObjectPtr<UDesktopApplicationDefinition>> Applications;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer") TSubclassOf<UDesktopWidget> DesktopClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer") TSubclassOf<UDesktopWindowFrame> WindowFrameClass;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Computer") TSubclassOf<UObject> DataProviderClass;
};
