// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UApplicationBase.generated.h"

/**
 * 
 */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UApplicationBase : public UObject
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    FName ApplicationId;

    UPROPERTY(BlueprintReadOnly)
    bool bIsRunning = false;

    virtual void Launch()
    {
        bIsRunning = true;
    }

    virtual void Terminate()
    {
        bIsRunning = false;
    }
};