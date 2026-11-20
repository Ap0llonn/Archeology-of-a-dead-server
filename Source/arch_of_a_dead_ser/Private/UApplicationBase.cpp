#include "UApplicationBase.h"

#include "OperatingSystemComponent.h"

UOperatingSystemComponent* UApplicationBase::GetOperatingSystem() const
{
	return GetTypedOuter<UOperatingSystemComponent>();
}

void UApplicationBase::TransitionTo(ESimApplicationState NewState)
{
	const ESimApplicationState PreviousState = ApplicationState;
	if (PreviousState == NewState)
	{
		return;
	}

	ApplicationState = NewState;
	bIsRunning = NewState != ESimApplicationState::Stopped;

	switch (NewState)
	{
	case ESimApplicationState::Running:
		if (PreviousState == ESimApplicationState::Stopped)
		{
			Initialize();
		}
		else
		{
			OnDeactivated();
		}
		break;
	case ESimApplicationState::Active:
		OnActivated();
		break;
	case ESimApplicationState::Stopped:
		OnClosing();
		break;
	}
	OnStateChanged.Broadcast(PreviousState, NewState);
}

void UApplicationBase::Initialize_Implementation() {}
void UApplicationBase::OnActivated_Implementation() {}
void UApplicationBase::OnDeactivated_Implementation() {}
void UApplicationBase::OnClosing_Implementation() {}
