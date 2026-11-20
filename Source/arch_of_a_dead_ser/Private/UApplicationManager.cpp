#include "UApplicationManager.h"
#include "ApplicationDefinition.h"
#include "UApplicationBase.h"

bool UApplicationManager::RegisterApplication(UApplicationDefinition* Definition)
{
	if (bChangingLifecycle || !IsValid(Definition) || Definition->AppId.IsNone()
		|| !Definition->ApplicationClass || Definition->ApplicationClass->HasAnyClassFlags(CLASS_Abstract)
		|| Definitions.Contains(Definition->AppId))
	{
		return false;
	}

	Definitions.Add(Definition->AppId, Definition);
	return true;
}

UApplicationBase* UApplicationManager::FindApplication(FName AppId) const
{
	return Applications.FindRef(AppId);
}

UApplicationDefinition* UApplicationManager::FindDefinition(FName AppId) const
{
	return Definitions.FindRef(AppId);
}

UApplicationBase* UApplicationManager::Launch(FName AppId)
{
	if (bChangingLifecycle)
	{
		return nullptr;
	}
	if (UApplicationBase* Existing = FindApplication(AppId))
	{
		return Existing;
	}

	const UApplicationDefinition* Definition = FindDefinition(AppId);
	if (!Definition || !Definition->ApplicationClass || Definition->ApplicationClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}

	TGuardValue<bool> Guard(bChangingLifecycle, true);
	UApplicationBase* Application = NewObject<UApplicationBase>(this, Definition->ApplicationClass);
	Application->ApplicationId = AppId;
	Applications.Add(AppId, Application);
	Application->TransitionTo(ESimApplicationState::Running);
	return Application;
}

void UApplicationManager::DeactivateCurrentApplication()
{
	if (UApplicationBase* Previous = FindApplication(ActiveApplicationId))
	{
		ActiveApplicationId = NAME_None;
		Previous->TransitionTo(ESimApplicationState::Running);
	}
}

bool UApplicationManager::SetActiveApplication(FName AppId)
{
	if (bChangingLifecycle)
	{
		return false;
	}
	if (ActiveApplicationId == AppId)
	{
		return true;
	}

	UApplicationBase* Next = FindApplication(AppId);
	if (!AppId.IsNone() && !Next)
	{
		return false;
	}

	TGuardValue<bool> Guard(bChangingLifecycle, true);
	DeactivateCurrentApplication();
	if (Next)
	{
		ActiveApplicationId = AppId;
		Next->TransitionTo(ESimApplicationState::Active);
	}
	return true;
}

bool UApplicationManager::	Close(FName AppId)
{
	UApplicationBase* Application = FindApplication(AppId);
	if (!Application || bChangingLifecycle)
	{
		return false;
	}

	TGuardValue<bool> Guard(bChangingLifecycle, true);
	if (ActiveApplicationId == AppId)
	{
		DeactivateCurrentApplication();
	}
	Application->TransitionTo(ESimApplicationState::Stopped);
	Applications.Remove(AppId);
	return true;
}

void UApplicationManager::Shutdown()
{
	if (bChangingLifecycle)
	{
		return;
	}

	TGuardValue<bool> Guard(bChangingLifecycle, true);
	DeactivateCurrentApplication();
	for (const auto& Entry : Applications)
	{
		Entry.Value->TransitionTo(ESimApplicationState::Stopped);
	}
	Applications.Reset();
	Definitions.Reset();
}
