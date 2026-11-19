#include "DesktopSessionComponent.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWindowManager.h"
#include "DesktopWidget.h"
#include "DesktopTypes.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"

UDesktopSessionComponent::UDesktopSessionComponent() { PrimaryComponentTick.bCanEverTick=false; }
bool UDesktopSessionComponent::OpenDesktop(UDesktopComputerProfile* Profile,UObject* Data)
{
    auto* Player=Cast<APlayerController>(GetOwner());
    if (!Player || !Player->IsLocalController() || !Profile || bClosing) return false;
    CloseDesktop();
    if (!Data)
    {
        auto* Existing=RetainedProviders.Find(Profile->ComputerId);
        Data=Existing ? Existing->Get() : NewObject<UObject>(this,Profile->DataProviderClass ? Profile->DataProviderClass.Get() : UObject::StaticClass());
    }
    RetainedProviders.Add(Profile->ComputerId,Data);
    Context=NewObject<UDesktopContext>(this); Context->ComputerId=Profile->ComputerId; Context->DataProvider=Data;
    Manager=NewObject<UDesktopWindowManager>(this);
    Desktop=CreateWidget<UDesktopWidget>(Player,Profile->DesktopClass ? Profile->DesktopClass.Get() : UDesktopWidget::StaticClass());
    if (!Desktop || !Manager->Initialize(Player,Profile,Context,Desktop))
    { if (Desktop) Desktop->RemoveFromParent(); Desktop=nullptr; Manager=nullptr; Context=nullptr; return false; }
    Desktop->ExitRequested.AddUObject(this,&UDesktopSessionComponent::CloseDesktop);
    if (FSlateApplication::IsInitialized())
    {
        SlateUserIndex=Player->GetLocalPlayer() ? FSlateApplication::Get().GetUserIndexForController(Player->GetLocalPlayer()->GetControllerId()) : 0;
        PreviousFocus=FSlateApplication::Get().GetUserFocusedWidget(SlateUserIndex);
    }
    if (!Desktop->AddToPlayerScreen(100))
    {
        Desktop->ExitRequested.Clear(); Manager->Shutdown(); Desktop->RemoveFromParent();
        Desktop=nullptr; Manager=nullptr; Context=nullptr; PreviousFocus.Reset(); return false;
    }
    bSavedCursor=Player->bShowMouseCursor; Player->bShowMouseCursor=true;
    Player->SetIgnoreMoveInput(true); Player->SetIgnoreLookInput(true); bSuppressedInput=true;
    FInputModeUIOnly Mode; Mode.SetWidgetToFocus(Desktop->TakeWidget()); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Player->SetInputMode(Mode); return true;
}
void UDesktopSessionComponent::CloseDesktop()
{
    if (bClosing || !Desktop) return; TGuardValue<bool> Guard(bClosing,true);
    if (Manager) Manager->Shutdown();
    Desktop->ExitRequested.Clear(); Desktop->RemoveFromParent(); Desktop=nullptr; Manager=nullptr; Context=nullptr;
    if (auto* Player=Cast<APlayerController>(GetOwner()))
    {
        Player->bShowMouseCursor=bSavedCursor;
        if (bSuppressedInput) { Player->SetIgnoreMoveInput(false); Player->SetIgnoreLookInput(false); bSuppressedInput=false; }
        if (bRestoreGameOnlyInput) Player->SetInputMode(FInputModeGameOnly());
        if (FSlateApplication::IsInitialized() && PreviousFocus.IsValid()) FSlateApplication::Get().SetUserFocus(SlateUserIndex,PreviousFocus.Pin());
    }
    PreviousFocus.Reset();
    OnDesktopClosed.Broadcast();
}
void UDesktopSessionComponent::EndPlay(const EEndPlayReason::Type Reason)
{ CloseDesktop(); RetainedProviders.Empty(); Super::EndPlay(Reason); }
