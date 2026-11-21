#include "OperatingSystemComponent.h"

#include "ApplicationDefinition.h"
#include "ApplicationWidgetBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InvestigationStateSubsystem.h"
#include "MailApplication.h"
#include "MailInbox.h"
#include "MonitoringApplication.h"
#include "Misc/ScopeExit.h"
#include "UApplicationManager.h"
#include "UObject/UnrealType.h"
#include "WindowManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimulatedOS, Log, All);

UOperatingSystemComponent::UOperatingSystemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UOperatingSystemComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bStartOnBeginPlay)
	{
		StartOS();
	}
}

void UOperatingSystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShutdownOS();
	Super::EndPlay(EndPlayReason);
}

void UOperatingSystemComponent::StartOS(APlayerController* Player)
{
	if (IsRunning() || bChangingApplications)
	{
		return;
	}
	if (Player && (!IsValid(Player) || !Player->IsLocalController() || Player->GetWorld() != GetWorld()))
	{
		return;
	}

	SessionPlayer = Player;
	ApplicationManager = NewObject<UApplicationManager>(this);
	WindowManager = NewObject<UWindowManager>(this);
	WindowManager->OnActivationRequested.BindUObject(this, &ThisClass::RequestWindowActivation);
	WindowManager->OnCloseRequested.BindWeakLambda(this, [this](FName AppId) { CloseApplication(AppId); });
	WindowManager->FrameClass = WindowFrameClass;
	WindowManager->SetHost(WindowHost);

	for (UApplicationDefinition* Definition : ApplicationDefinitions)
	{
		if (!IsValid(Definition) || !Definition->WidgetClass || Definition->WidgetClass->HasAnyClassFlags(CLASS_Abstract)
			|| !ApplicationManager->RegisterApplication(Definition))
		{
			UE_LOG(LogSimulatedOS, Warning, TEXT("%s skipped invalid or duplicate application definition %s."),
				*GetNameSafe(GetOwner()), *GetNameSafe(Definition));
		}
	}
	SessionState = EComputerSessionState::Locked;
	OnSessionStateChanged.Broadcast();
}

bool UOperatingSystemComponent::TryLogin(const FString& EnteredPassword)
{
	if (SessionState != EComputerSessionState::Locked || bChangingApplications || EnteredPassword.IsEmpty())
	{
		return false;
	}

	FString Expected = LoginPassword;
	// Placed screens can override the original Blueprint Name property per instance.
	if (Expected.IsEmpty() && GetOwner())
	{
		const FNameProperty* LegacyPassword = FindFProperty<FNameProperty>(GetOwner()->GetClass(), TEXT("LoginPassword"));
		if (LegacyPassword)
		{
			const FName Value = LegacyPassword->GetPropertyValue_InContainer(GetOwner());
			if (!Value.IsNone())
			{
				Expected = Value.ToString();
			}
		}
	}
	if (!Expected.Equals(EnteredPassword, ESearchCase::CaseSensitive))
	{
		return false;
	}
	SessionState = EComputerSessionState::SignedIn;
	OnSessionStateChanged.Broadcast();
	return SessionState == EComputerSessionState::SignedIn;
}

void UOperatingSystemComponent::LogOut()
{
	if (SessionState != EComputerSessionState::SignedIn)
	{
		return;
	}
	if (bChangingApplications)
	{
		bLogoutRequested = true;
		return;
	}

	bChangingApplications = true;
	ON_SCOPE_EXIT { FinishApplicationOperation(); };
	SessionState = EComputerSessionState::Locked;
	// Keep the installed definitions for the next login; release this session's windows and apps.
	for (FName Id = WindowManager->GetFrontWindowId(); !Id.IsNone(); Id = WindowManager->GetFrontWindowId())
	{
		WindowManager->CloseWindow(Id);
		ApplicationManager->Close(Id);
	}
	OnApplicationsChanged.Broadcast();
	OnSessionStateChanged.Broadcast();
}

APlayerController* UOperatingSystemComponent::ResolvePlayer() const
{
	if (!SessionPlayer.IsExplicitlyNull())
	{
		return SessionPlayer.Get();
	}
	if (APlayerController* OwnerPlayer = Cast<APlayerController>(GetOwner()))
	{
		return OwnerPlayer;
	}
	const UWorld* World = GetWorld();
	const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetFirstLocalPlayerController(World) : nullptr;
}

bool UOperatingSystemComponent::LaunchApplication(FName AppId)
{
	if (SessionState != EComputerSessionState::SignedIn || bChangingApplications)
	{
		return false;
	}
	UApplicationDefinition* Definition = ApplicationManager->FindDefinition(AppId);
	APlayerController* Player = ResolvePlayer();
	if (!Definition || !IsValid(Player) || !Player->GetLocalPlayer())
	{
		return false;
	}

	bChangingApplications = true;
	ON_SCOPE_EXIT { FinishApplicationOperation(); };
	const bool bAlreadyRunning = ApplicationManager->FindApplication(AppId) != nullptr;
	const FName PreviousActive = GetActiveApplicationId();
	UApplicationBase* App = ApplicationManager->Launch(AppId);
	if (!App || bShutdownRequested)
	{
		return false;
	}
	if (!WindowManager->ShowWindow(Player, Definition, App))
	{
		if (!bAlreadyRunning)
		{
			ApplicationManager->Close(AppId);
		}
		return false;
	}

	SessionPlayer = Player;
	ApplicationManager->SetActiveApplication(AppId);
	if (PreviousActive != AppId)
	{
		OnApplicationsChanged.Broadcast();
	}
	return !bShutdownRequested && !bLogoutRequested;
}

void UOperatingSystemComponent::RequestWindowActivation(FName AppId)
{
	if (GetActiveApplicationId() != AppId)
	{
		LaunchApplication(AppId);
	}
}

bool UOperatingSystemComponent::CloseApplication(FName AppId)
{
	if (SessionState != EComputerSessionState::SignedIn || bChangingApplications || !ApplicationManager->FindApplication(AppId))
	{
		return false;
	}
	bChangingApplications = true;
	ON_SCOPE_EXIT { FinishApplicationOperation(); };
	WindowManager->CloseWindow(AppId);
	ApplicationManager->Close(AppId);
	ApplicationManager->SetActiveApplication(WindowManager->GetFrontWindowId());
	OnApplicationsChanged.Broadcast();
	return true;
}

void UOperatingSystemComponent::FinishApplicationOperation()
{
	bChangingApplications = false;
	// A Blueprint lifecycle callback can tear down the owning actor during a transition.
	if (bShutdownRequested)
	{
		ShutdownOS();
	}
	else if (bLogoutRequested)
	{
		bLogoutRequested = false;
		LogOut();
	}
}

void UOperatingSystemComponent::ShutdownOS()
{
	if (!IsRunning())
	{
		return;
	}
	if (bChangingApplications)
	{
		bShutdownRequested = true;
		return;
	}

	TGuardValue<bool> Guard(bChangingApplications, true);
	SessionState = EComputerSessionState::Off;
	bShutdownRequested = false;
	bLogoutRequested = false;
	WindowManager->Shutdown();
	ApplicationManager->Shutdown();
	WindowManager = nullptr;
	ApplicationManager = nullptr;
	SessionPlayer.Reset();
	OnApplicationsChanged.Broadcast();
	OnSessionStateChanged.Broadcast();
}

UApplicationBase* UOperatingSystemComponent::FindApplication(FName AppId) const
{
	return ApplicationManager ? ApplicationManager->FindApplication(AppId) : nullptr;
}

FName UOperatingSystemComponent::GetActiveApplicationId() const
{
	return ApplicationManager ? ApplicationManager->GetActiveApplicationId() : NAME_None;
}

TArray<UApplicationDefinition*> UOperatingSystemComponent::GetInstalledApplications() const
{
	TArray<UApplicationDefinition*> Installed;
	for (UApplicationDefinition* Definition : ApplicationDefinitions)
	{
		if (IsValid(Definition) && !Definition->AppId.IsNone())
		{
			Installed.Add(Definition);
		}
	}
	return Installed;
}

int32 UOperatingSystemComponent::GetUnreadMailCount() const
{
	for (const UApplicationDefinition* Definition : GetInstalledApplications())
	{
		if (Definition->ApplicationClass && Definition->ApplicationClass->IsChildOf<UMailApplication>())
		{
			const UMailApplication* MailDefaults = Definition->ApplicationClass->GetDefaultObject<UMailApplication>();
			return MailInbox::CountUnread(MailInbox::BuildFor(MailDefaults->MailTable.LoadSynchronous(), ComputerId,
				UInvestigationStateSubsystem::Get(this)));
		}
	}
	return 0;
}

int32 UOperatingSystemComponent::GetAppBadgeCount(FName AppId) const
{
	for (const UApplicationDefinition* Definition : GetInstalledApplications())
	{
		if (Definition->AppId != AppId || !Definition->ApplicationClass)
		{
			continue;
		}
		if (Definition->ApplicationClass->IsChildOf<UMailApplication>())
		{
			return GetUnreadMailCount();
		}
		if (Definition->ApplicationClass->IsChildOf<UMonitoringApplication>())
		{
			const UMonitoringSubsystem* Monitoring = UMonitoringSubsystem::Get(this);
			return Monitoring ? Monitoring->GetUnacknowledgedAlertCount() : 0;
		}
		return 0;
	}
	return 0;
}

void UOperatingSystemComponent::SetWindowHost(UCanvasPanel* Host)
{
	WindowHost = Host;
	if (WindowManager)
	{
		WindowManager->SetHost(Host);
	}
}
