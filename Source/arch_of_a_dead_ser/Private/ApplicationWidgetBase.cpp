#include "ApplicationWidgetBase.h"

#include "UApplicationBase.h"

UApplicationWidgetBase::UApplicationWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UApplicationWidgetBase::BindApplication(UApplicationBase* InApplication)
{
	if (Application == InApplication || bChangingBinding)
	{
		return;
	}

	TGuardValue<bool> BindingGuard(bChangingBinding, true);
	if (Application)
	{
		OnApplicationUnbound();
	}
	Application = InApplication;
	if (Application)
	{
		OnApplicationBound();
	}
}

FReply UApplicationWidgetBase::NativeOnPreviewMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	RequestActivation.ExecuteIfBound();
	return Super::NativeOnPreviewMouseButtonDown(Geometry, MouseEvent);
}

void UApplicationWidgetBase::NativeOnAddedToFocusPath(const FFocusEvent& FocusEvent)
{
	RequestActivation.ExecuteIfBound();
	Super::NativeOnAddedToFocusPath(FocusEvent);
}
