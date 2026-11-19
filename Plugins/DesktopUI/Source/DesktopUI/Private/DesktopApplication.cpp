#include "DesktopApplication.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWindowManager.h"
#include "DesktopWindowFrame.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Framework/Application/SlateApplication.h"

UDesktopApplication::UDesktopApplication(const FObjectInitializer& I):Super(I) { SetIsFocusable(true); }
FName UDesktopApplication::GetApplicationId() const { return Definition ? Definition->AppId : NAME_None; }
void UDesktopApplication::RequestClose() { if (Manager.IsValid()) Manager->CloseWindow(InstanceId); }
void UDesktopApplication::RequestFocus() { if (Manager.IsValid()) Manager->FocusWindow(InstanceId); }
void UDesktopApplication::RequestMinimize() { if (Manager.IsValid()) Manager->MinimizeWindow(InstanceId); }
void UDesktopApplication::RequestRestore() { if (Manager.IsValid()) Manager->RestoreWindow(InstanceId); }
void UDesktopApplication::RequestMove(FVector2D P) { if (Manager.IsValid()) Manager->MoveWindow(InstanceId,P); }
void UDesktopApplication::RequestResize(FVector2D S) { if (Manager.IsValid()) Manager->ResizeWindow(InstanceId,S); }
void UDesktopApplication::OnApplicationOpened_Implementation(UDesktopContext*) {}
void UDesktopApplication::OnApplicationActivated_Implementation() {}
void UDesktopApplication::OnApplicationDeactivated_Implementation() {}
void UDesktopApplication::OnApplicationClosing_Implementation() {}
void UDesktopApplication::OnApplicationClosed_Implementation() {}
UWidget* UDesktopApplication::GetPreferredFocusTarget_Implementation() { return this; }

bool UDesktopApplication::InitializeApplication(UDesktopWindowManager* Owner, UDesktopContext* InContext,
    UDesktopApplicationDefinition* InDefinition, FGuid Id, TSubclassOf<UDesktopWindowFrame> FrameClass, UCanvasPanel* Canvas)
{
    if (!Owner || !Canvas || !InDefinition || State != EDesktopWindowState::Closed)
    { UE_LOG(LogTemp,Warning,TEXT("DesktopUI app init rejected: Owner=%d Canvas=%d Definition=%d State=%d"),Owner!=nullptr,Canvas!=nullptr,InDefinition!=nullptr,static_cast<int32>(State)); return false; }
    Manager=Owner; Context=InContext; Definition=InDefinition; InstanceId=Id;
    Frame=CreateWidget<UDesktopWindowFrame>(GetOwningPlayer(),FrameClass ? FrameClass.Get() : UDesktopWindowFrame::StaticClass());
    if (!Frame || !Frame->SetApplication(this,Definition)) { FinishClose(); return false; }
    Canvas->AddChildToCanvas(Frame); State=EDesktopWindowState::Visible; return true;
}
void UDesktopApplication::ApplyWindow(FVector2D P,FVector2D S,bool bMinimized,int32 Z)
{
    if (!Frame || State==EDesktopWindowState::Closing || State==EDesktopWindowState::Closed) return;
    Position=P; Size=S; State=bMinimized ? EDesktopWindowState::Minimized : EDesktopWindowState::Visible;
    Frame->ConstrainChrome(S);
    if (bMinimized) CancelPointerGesture();
    Frame->SetVisibility(bMinimized ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    if (auto* CanvasSlot=Cast<UCanvasPanelSlot>(Frame->Slot))
    { CanvasSlot->SetAnchors(FAnchors(0,0)); CanvasSlot->SetAlignment(FVector2D::ZeroVector); CanvasSlot->SetAutoSize(false);
      CanvasSlot->SetPosition(P); CanvasSlot->SetSize(S); CanvasSlot->SetZOrder(Z); }
}
void UDesktopApplication::ApplyActive(bool bValue,bool bKeyboardFocus)
{
    if (bActive!=bValue)
    {
        bActive=bValue; if (Frame) Frame->SetActiveAppearance(bValue);
        if (bValue) OnApplicationActivated(); else OnApplicationDeactivated();
    }
    if (bValue && bKeyboardFocus && GetOwningPlayer())
        if (auto* Target=GetPreferredFocusTarget()) Target->SetUserFocus(GetOwningPlayer());
}
void UDesktopApplication::FinishClose()
{
    CancelPointerGesture();
    if (Frame) { Frame->DetachApplication(); Frame->RemoveFromParent(); Frame=nullptr; }
    RemoveFromParent(); State=EDesktopWindowState::Closed; Manager.Reset();
    // Keep identity/context through OnApplicationClosed; the manager releases context afterwards.
}
void UDesktopApplication::CancelPointerGesture()
{
    const bool bWasActive=bPointerGesture; bPointerGesture=false;
    if (bWasActive && FSlateApplication::IsInitialized()) FSlateApplication::Get().ReleaseAllPointerCapture();
}
void UDesktopApplication::BeginPointerGesture(const FPointerEvent& E,bool bResize)
{
    if (!Manager.IsValid() || State!=EDesktopWindowState::Visible) return;
    RequestFocus(); bPointerGesture=true; bResizeGesture=bResize;
    PointerStart=Manager->GetWorkAreaGeometry().AbsoluteToLocal(E.GetScreenSpacePosition());
    GesturePosition=Position; GestureSize=Size;
}
void UDesktopApplication::UpdatePointerGesture(const FPointerEvent& E)
{
    if (!bPointerGesture || !Manager.IsValid()) return;
    const auto Delta=Manager->GetWorkAreaGeometry().AbsoluteToLocal(E.GetScreenSpacePosition())-PointerStart;
    if (bResizeGesture) RequestResize(GestureSize+Delta); else RequestMove(GesturePosition+Delta);
}
