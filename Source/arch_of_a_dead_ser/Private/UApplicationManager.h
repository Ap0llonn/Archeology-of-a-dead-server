#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UApplicationBase.h"
#include "UApplicationManager.generated.h"

UCLASS()
class UApplicationManager : public UObject
{
    GENERATED_BODY()

public:
    void RegisterApplication(UApplicationBase* App);

    bool Launch(FName AppId);
    bool Close(FName AppId);

private:
    UPROPERTY()
    TArray<TObjectPtr<UApplicationBase>> Applications;

    UApplicationBase* FindApplication(FName AppId) const;
};