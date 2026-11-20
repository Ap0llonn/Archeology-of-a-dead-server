#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UApplicationManager.generated.h"

class UApplicationBase;
class UApplicationDefinition;

UCLASS(BlueprintType)
class ARCH_OF_A_DEAD_SER_API UApplicationManager : public UObject
{
	GENERATED_BODY()

public:
	bool RegisterApplication(UApplicationDefinition* Definition);
	UApplicationBase* Launch(FName AppId);
	bool SetActiveApplication(FName AppId);
	bool Close(FName AppId);
	void Shutdown();

	UFUNCTION(BlueprintPure, Category = "Operating System|Applications")
	UApplicationBase* FindApplication(FName AppId) const;

	UFUNCTION(BlueprintPure, Category = "Operating System|Applications")
	UApplicationDefinition* FindDefinition(FName AppId) const;

	UFUNCTION(BlueprintPure, Category = "Operating System|Applications")
	FName GetActiveApplicationId() const { return ActiveApplicationId; }

private:
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UApplicationDefinition>> Definitions;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UApplicationBase>> Applications;

	FName ActiveApplicationId;
	bool bChangingLifecycle = false;

	void DeactivateCurrentApplication();
};
