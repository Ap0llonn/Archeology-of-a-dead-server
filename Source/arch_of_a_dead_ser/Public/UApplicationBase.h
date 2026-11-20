#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UApplicationBase.generated.h"

UENUM(BlueprintType)
enum class ESimApplicationState : uint8
{
	Stopped,
	Running,
	Active
};

class UOperatingSystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSimApplicationStateChanged,
	ESimApplicationState, PreviousState, ESimApplicationState, NewState);

UCLASS(Abstract, Blueprintable, BlueprintType)
class ARCH_OF_A_DEAD_SER_API UApplicationBase : public UObject
{
	GENERATED_BODY()

public:
	FName GetApplicationId() const { return ApplicationId; }
	ESimApplicationState GetApplicationState() const { return ApplicationState; }

	/** The OS this application instance runs on. */
	UFUNCTION(BlueprintPure, Category = "Application")
	UOperatingSystemComponent* GetOperatingSystem() const;

	UPROPERTY(BlueprintAssignable, Category = "Application")
	FSimApplicationStateChanged OnStateChanged;

protected:
	// Called once per runtime instance, with its identifier and running state set.
	UFUNCTION(BlueprintNativeEvent, Category = "Application")
	void Initialize();

	UFUNCTION(BlueprintNativeEvent, Category = "Application")
	void OnActivated();

	UFUNCTION(BlueprintNativeEvent, Category = "Application")
	void OnDeactivated();

	UFUNCTION(BlueprintNativeEvent, Category = "Application")
	void OnClosing();

private:
	friend class UApplicationManager;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Application", meta = (AllowPrivateAccess = "true"))
	FName ApplicationId;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Application", meta = (AllowPrivateAccess = "true"))
	ESimApplicationState ApplicationState = ESimApplicationState::Stopped;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Application", meta = (AllowPrivateAccess = "true"))
	bool bIsRunning = false;

	void TransitionTo(ESimApplicationState NewState);
};
