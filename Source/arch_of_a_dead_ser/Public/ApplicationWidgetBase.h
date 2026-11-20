#pragma once

#include "Blueprint/UserWidget.h"
#include "ApplicationWidgetBase.generated.h"

class UApplicationBase;
class UWindowManager;

/** Base for application Widget Blueprints. The application owns its data. */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UApplicationWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
	UApplicationWidgetBase(const FObjectInitializer& ObjectInitializer);

	/** Pass nullptr to release the current binding. */
	UFUNCTION(BlueprintCallable, Category = "Operating System|Application")
	void BindApplication(UApplicationBase* InApplication);

protected:
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Operating System|Application")
	TObjectPtr<UApplicationBase> Application;

	UFUNCTION(BlueprintImplementableEvent, Category = "Operating System|Application")
	void OnApplicationBound();

	/** Remove delegate subscriptions here while Application still refers to the old instance. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Operating System|Application")
	void OnApplicationUnbound();

	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& FocusEvent) override;

private:
	friend class UWindowManager;
	FSimpleDelegate RequestActivation;
	bool bChangingBinding = false;
};
