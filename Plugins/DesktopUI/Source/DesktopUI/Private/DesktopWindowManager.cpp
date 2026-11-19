#include "DesktopWindowManager.h"
#include "DesktopApplication.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWidget.h"
#include "GameFramework/PlayerController.h"
#include <algorithm>

void UDesktopWindowManager::SetError(const FString& Message)
{ LastError=FText::FromString(Message); UE_LOG(LogTemp,Warning,TEXT("DesktopUI: %s"),*Message); }
bool UDesktopWindowManager::Initialize(APlayerController* Player,UDesktopComputerProfile* Profile,UDesktopContext* C,UDesktopWidget* View)
{
    if (!Player || !Profile || !C || !View || OwningPlayer) { SetError(TEXT("Invalid or repeated desktop initialization.")); return false; }
    DesktopUIModel::Model Validated;
    TMap<FName,TObjectPtr<UDesktopApplicationDefinition>> ValidDefinitions;
    for (UDesktopApplicationDefinition* Def : Profile->Applications)
    {
        if (!Def || Def->AppId.IsNone() || !Def->ContentWidgetClass || Def->ContentWidgetClass->HasAnyClassFlags(CLASS_Abstract) || ValidDefinitions.Contains(Def->AppId))
        { SetError(TEXT("Profile contains a missing, duplicate, or abstract application definition.")); return false; }
        const auto& W=Def->WindowConfig;
        DesktopUIModel::Config Options{{W.DefaultSize.X,W.DefaultSize.Y},{W.MinimumSize.X,W.MinimumSize.Y},W.bResizable,W.bMinimizable,W.bAllowMultipleInstances};
        if (!Validated.Register(TCHAR_TO_UTF8(*Def->AppId.ToString()),Options)) { SetError(TEXT("Application window dimensions must be finite and positive.")); return false; }
        ValidDefinitions.Add(Def->AppId,Def);
    }
    Model=MoveTemp(Validated); Definitions=MoveTemp(ValidDefinitions);
    OwningPlayer=Player; ComputerProfile=Profile; Context=C; Desktop=View;
    if (!View->GetWindowCanvas()) { OwningPlayer=nullptr; Desktop=nullptr; SetError(TEXT("Desktop skin requires a WindowCanvas.")); return false; }
    View->InitializeDesktop(this); return true;
}
void UDesktopWindowManager::Transition(TFunction<void()> Action)
{
    if (bTransition) { Pending.Add(MoveTemp(Action)); return; }
    bTransition=true; Action(); bTransition=false;
    int32 Processed=0;
    while (!Pending.IsEmpty() && Processed++<256)
    {
        auto Next=MoveTemp(Pending[0]); Pending.RemoveAt(0);
        bTransition=true; Next(); bTransition=false;
    }
    if (!Pending.IsEmpty()) { Pending.Empty(); SetError(TEXT("Recursive lifecycle requests exceeded the transition limit.")); }
}
UDesktopApplication* UDesktopWindowManager::OpenApplication(FName AppId)
{
    if (bShuttingDown || !Desktop || !OwningPlayer) return nullptr;
    if (bTransition) { Pending.Add([this,AppId]{ OpenApplicationNow(AppId); }); return nullptr; }
    UDesktopApplication* Result=nullptr;
    Transition([this,AppId,&Result]{ Result=OpenApplicationNow(AppId); });
    return Result;
}
UDesktopApplication* UDesktopWindowManager::OpenApplicationNow(FName AppId)
{
        if (bShuttingDown || !Desktop || !OwningPlayer) return nullptr;
        UDesktopApplication* Result=nullptr;
        const auto* Found=Definitions.Find(AppId);
        if (!Found) { SetError(FString::Printf(TEXT("Application '%s' is not registered on this computer."),*AppId.ToString())); return nullptr; }
        UDesktopApplicationDefinition* Def=Found->Get();
        const auto Opened=Model.Open(TCHAR_TO_UTF8(*Def->AppId.ToString()));
        if (!Opened.Id) return nullptr;
        if (!Opened.Created)
        {
            for (auto& Pair : Keys) if (Pair.Value==Opened.Id) { Result=FindWindow(Pair.Key); break; }
            Synchronize(true); return Result;
        }
        Result=CreateWidget<UDesktopApplication>(OwningPlayer,Def->ContentWidgetClass);
        const FGuid Id=FGuid::NewGuid();
        if (!Result || !Result->InitializeApplication(this,Context,Def,Id,ComputerProfile->WindowFrameClass,Desktop->GetWindowCanvas()))
        {
            if (Result) Result->FinishClose(); Model.Close(Opened.Id); Result=nullptr;
            SetError(TEXT("Failed to create app content/frame. Check the frame skin's required named widgets.")); Synchronize(); return nullptr;
        }
        Applications.Add(Id,Result); Keys.Add(Id,Opened.Id);
        if (const auto* Bounds=Model.Find(Opened.Id))
            Result->ApplyWindow(FVector2D(Bounds->Position.X,Bounds->Position.Y),FVector2D(Bounds->Size.X,Bounds->Size.Y),false,static_cast<int32>(Model.Stacking().size()));
        // Deactivate the previous app before invoking callbacks on the new one.
        for (auto& Pair : Applications) if (Pair.Value!=Result) Pair.Value->ApplyActive(false,false);
        Result->OnApplicationOpened(Context); Synchronize(true); LastError=FText::GetEmpty();
    return Result;
}
uint64 UDesktopWindowManager::KeyFor(FGuid Id) const { const auto* Key=Keys.Find(Id); return Key ? *Key : 0; }
void UDesktopWindowManager::CloseWindow(FGuid Id)
{
    Transition([this,Id]
    {
        auto* App=FindWindow(Id); if (!App || App->State==EDesktopWindowState::Closing) return;
        App->State=EDesktopWindowState::Closing; App->CancelPointerGesture(); App->ApplyActive(false,false);
        App->OnApplicationClosing(); Model.Close(KeyFor(Id));
        App->FinishClose(); App->OnApplicationClosed(); App->Context=nullptr; Applications.Remove(Id); Keys.Remove(Id); Synchronize(true);
    });
}
void UDesktopWindowManager::FocusWindow(FGuid Id)
{ Transition([this,Id]{ const bool Changed=Model.Active()!=KeyFor(Id); if (Model.Focus(KeyFor(Id))) Synchronize(Changed); }); }
void UDesktopWindowManager::MinimizeWindow(FGuid Id)
{ Transition([this,Id]{ if (Model.Minimize(KeyFor(Id))) Synchronize(true); }); }
void UDesktopWindowManager::RestoreWindow(FGuid Id)
{ Transition([this,Id]{ if (Model.Restore(KeyFor(Id))) Synchronize(true); }); }
void UDesktopWindowManager::MoveWindow(FGuid Id,FVector2D P)
{ Transition([this,Id,P]{ if (Model.Move(KeyFor(Id),{P.X,P.Y})) Synchronize(false,false); }); }
void UDesktopWindowManager::ResizeWindow(FGuid Id,FVector2D S)
{ Transition([this,Id,S]{ if (Model.Resize(KeyFor(Id),{S.X,S.Y})) Synchronize(false,false); }); }
void UDesktopWindowManager::SetWorkArea(FVector2D S)
{ Transition([this,S]{ if (Model.SetWorkArea({S.X,S.Y})) Synchronize(false,false); }); }
void UDesktopWindowManager::Synchronize(bool Keyboard,bool Notify)
{
    const uint64 Active=Model.Active();
    // Separate deactivation pass guarantees old Deactivated precedes new Activated.
    for (auto& Pair : Applications) if (KeyFor(Pair.Key)!=Active) Pair.Value->ApplyActive(false,false);
    for (auto& Pair : Applications)
    {
        const auto Key=KeyFor(Pair.Key); const auto* W=Model.Find(Key); if (!W) continue;
        const auto It=std::find(Model.Stacking().begin(),Model.Stacking().end(),Key);
        const int32 Z=It==Model.Stacking().end() ? 0 : static_cast<int32>(It-Model.Stacking().begin())+1;
        Pair.Value->ApplyWindow(FVector2D(W->Position.X,W->Position.Y),FVector2D(W->Size.X,W->Size.Y),W->Minimized,Z);
        if (Key==Active) Pair.Value->ApplyActive(true,Keyboard);
    }
    if (!Active && Keyboard && Desktop && OwningPlayer) Desktop->SetUserFocus(OwningPlayer);
    if (Notify) { if (Desktop) Desktop->RefreshLauncherAndTaskbar(); OnWindowsChanged.Broadcast(); }
}
void UDesktopWindowManager::Shutdown()
{
    Transition([this]
    {
        if (bShuttingDown) return; bShuttingDown=true;
        TArray<FGuid> Ids; Applications.GetKeys(Ids);
        for (FGuid Id : Ids)
        {
            auto* App=FindWindow(Id); App->State=EDesktopWindowState::Closing; App->ApplyActive(false,false);
            App->OnApplicationClosing(); App->FinishClose(); App->OnApplicationClosed(); App->Context=nullptr;
        }
        Applications.Empty(); Keys.Empty(); Model=DesktopUIModel::Model(); Definitions.Empty();
        if (Desktop) Desktop->RefreshLauncherAndTaskbar();
        OnWindowsChanged.Broadcast(); OnWindowsChanged.Clear();
        Desktop=nullptr; Context=nullptr; ComputerProfile=nullptr; OwningPlayer=nullptr;
    });
}
TArray<UDesktopApplication*> UDesktopWindowManager::GetWindows() const
{
    TArray<UDesktopApplication*> Out;
    for (const auto& Pair : Applications) Out.Add(Pair.Value);
    Out.Sort([](const UDesktopApplication& A,const UDesktopApplication& B){return A.GetInstanceId().ToString()<B.GetInstanceId().ToString();}); return Out;
}
TArray<UDesktopApplicationDefinition*> UDesktopWindowManager::GetDefinitions() const
{
    TArray<UDesktopApplicationDefinition*> Out;
    if (ComputerProfile) for (UDesktopApplicationDefinition* D : ComputerProfile->Applications) if (D) Out.Add(D); return Out;
}
UDesktopApplication* UDesktopWindowManager::FindWindow(FGuid Id) const
{ auto* Found=Applications.Find(Id); return Found ? Found->Get() : nullptr; }
UDesktopApplication* UDesktopWindowManager::GetActiveApplication() const
{ for (const auto& Pair : Keys) if (Pair.Value==Model.Active()) return FindWindow(Pair.Key); return nullptr; }
FGeometry UDesktopWindowManager::GetWorkAreaGeometry() const { return Desktop ? Desktop->GetWorkAreaGeometry() : FGeometry(); }
FName UDesktopWindowManager::GetComputerId() const { return Context ? Context->ComputerId : NAME_None; }
