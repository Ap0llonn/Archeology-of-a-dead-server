#pragma once
#include "CoreMinimal.h"
#include "DesktopTypes.generated.h"

UENUM(BlueprintType)
enum class EDesktopWindowState : uint8 { Visible, Minimized, Closing, Closed };

USTRUCT(BlueprintType)
struct DESKTOPUI_API FDesktopWindowConfig
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window") FVector2D DefaultSize = FVector2D(720,480);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window") FVector2D MinimumSize = FVector2D(320,220);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window") bool bResizable = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window") bool bMinimizable = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Window") bool bAllowMultipleInstances = false;
};

UCLASS(BlueprintType)
class DESKTOPUI_API UDesktopContext : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadOnly, Category="Desktop") FName ComputerId;
    UPROPERTY(BlueprintReadOnly, Category="Desktop") TObjectPtr<UObject> DataProvider;
};
