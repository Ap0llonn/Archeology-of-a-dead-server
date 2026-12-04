#include "OperatingSystemComponent.h"

#include "ApplicationDefinition.h"
#include "ApplicationWidgetBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InvestigationStateSubsystem.h"
#include "MailApplication.h"
#include "MailInbox.h"
#include "Kismet/GameplayStatics.h"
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

FString UOperatingSystemComponent::GetEmailAddress() const
{
	return MakeEmailAddress(StationUserName);
}

FString UOperatingSystemComponent::MakeEmailAddress(const FString& UserName)
{
	TArray<FString> Parts;
	UserName.ToLower().ParseIntoArrayWS(Parts);
	if (Parts.IsEmpty())
	{
		return FString();
	}
	return FString::Join(Parts, TEXT(".")) + TEXT("@bcl.com");
}

void UOperatingSystemComponent::BeginPlay()
{
	Super::BeginPlay();
	BindMailNotifications();
	if (bStartOnBeginPlay)
	{
		StartOS();
	}
}

void UOperatingSystemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShutdownOS();
	UnbindMailNotifications();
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
	if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
	{
		State->MarkContentRead(ContentTypes::App, AppId, ComputerId);
	}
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

UDataTable* UOperatingSystemComponent::FindMailTable() const
{
	for (const UApplicationDefinition* Definition : GetInstalledApplications())
	{
		if (Definition->ApplicationClass && Definition->ApplicationClass->IsChildOf<UMailApplication>())
		{
			return Definition->ApplicationClass->GetDefaultObject<UMailApplication>()->MailTable.LoadSynchronous();
		}
	}
	return nullptr;
}

int32 UOperatingSystemComponent::GetUnreadMailCount() const
{
	UDataTable* Table = FindMailTable();
	return Table ? MailInbox::CountUnread(MailInbox::BuildFor(Table, ComputerId, UInvestigationStateSubsystem::Get(this))) : 0;
}

TSet<FName> UOperatingSystemComponent::CurrentMailIds() const
{
	TSet<FName> Ids;
	for (const FMailListItem& Item : MailInbox::BuildFor(FindMailTable(), ComputerId, UInvestigationStateSubsystem::Get(this)))
	{
		Ids.Add(Item.MailId);
	}
	return Ids;
}

void UOperatingSystemComponent::BindMailNotifications()
{
	UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this);
	UDataTable* Table = FindMailTable();
	if (!State || !Table || !ComputerId.IsValid())
	{
		return;
	}
	State->RegisterMailTable(Table);
	MailTagAddedHandle = State->OnTagAddedNative.AddWeakLambda(this, [this](FGameplayTag) { CheckForNewMail(); });
	MailDeliveredHandle = State->OnMailDeliveredNative.AddWeakLambda(this, [this](FName) { CheckForNewMail(); });
	KnownMailIds = CurrentMailIds();
}

void UOperatingSystemComponent::UnbindMailNotifications()
{
	if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
	{
		State->OnTagAddedNative.Remove(MailTagAddedHandle);
		State->OnMailDeliveredNative.Remove(MailDeliveredHandle);
	}
	MailTagAddedHandle.Reset();
	MailDeliveredHandle.Reset();
}

void UOperatingSystemComponent::CheckForNewMail()
{
	TSet<FName> Now = CurrentMailIds();
	const int32 NewCount = Now.Difference(KnownMailIds).Num();
	KnownMailIds = MoveTemp(Now);
	if (NewCount == 0)
	{
		return;
	}
	if (NewMailSound && IsRunning() && GetOwner())
	{
		UGameplayStatics::PlaySoundAtLocation(this, NewMailSound, GetOwner()->GetActorLocation());
	}
	OnNewMail.Broadcast(NewCount);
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

void UOperatingSystemComponent::ApplyStationAppearance(UCanvasPanel* Host) const
{
	// WBP_OSRoot registers its window layer on construct. Its "Background" image is the desktop
	// wallpaper and its "Title" text is the login name.
	if (!Host)
	{
		return;
	}
	const UWidgetTree* Tree = Host->GetTypedOuter<UWidgetTree>();
	if (!Tree)
	{
		return;
	}

	if (Wallpaper)
	{
		if (UImage* Background = Cast<UImage>(Tree->FindWidget(TEXT("Background"))))
		{
			Background->SetBrushResourceObject(Wallpaper);
			Background->SetColorAndOpacity(FLinearColor::White);
		}
		else
		{
			UE_LOG(LogSimulatedOS, Warning, TEXT("Wallpaper set on %s but the OS screen has no 'Background' image."), *GetNameSafe(GetOwner()));
		}
	}

	const FString UserName = StationUserName.TrimStartAndEnd();
	if (!UserName.IsEmpty())
	{
		if (UTextBlock* Title = Cast<UTextBlock>(Tree->FindWidget(TEXT("Title"))))
		{
			Title->SetText(FText::FromString(UserName));
		}
		else
		{
			UE_LOG(LogSimulatedOS, Warning, TEXT("Station user set on %s but the OS screen has no 'Title' text."), *GetNameSafe(GetOwner()));
		}
	}
}

void UOperatingSystemComponent::SetWindowHost(UCanvasPanel* Host)
{
	WindowHost = Host;
	ApplyStationAppearance(Host);
	if (WindowManager)
	{
		WindowManager->SetHost(Host);
	}
}
