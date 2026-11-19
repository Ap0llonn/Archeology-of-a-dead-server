#include "Misc/AutomationTest.h"
#include "DesktopApplication.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWindowManager.h"
#include "DesktopWindowFrame.h"
#include "DesktopWidget.h"
#include "Demo/DesktopDemoData.h"
#include "Demo/DesktopNotesApplication.h"
#include "Demo/DesktopEmailApplication.h"
#include "DesktopAutomationProbe.h"
#include "DesktopUIEditorLibrary.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDesktopDataTest,"DesktopUI.Data.ComputerIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDesktopDataTest::RunTest(const FString&)
{
    auto* P=NewObject<UDesktopDemoDataProvider>();
    P->SetNotes("A",FText::FromString(TEXT("Remember this")));
    TestEqual(TEXT("Notes persist"),P->GetNotes("A").ToString(),FString(TEXT("Remember this")));
    TestNotEqual(TEXT("Computers have distinct notes"),P->GetNotes("B").ToString(),P->GetNotes("A").ToString());
    P->MarkEmailRead("A","welcome");
    TestTrue(TEXT("Email marked read"),P->GetEmails("A")[0].bRead);
    TestFalse(TEXT("Other computer unaffected"),P->GetEmails("B")[0].bRead); return true;
}

// Run in the isolated demo host; customization is transient and restored after the assertion.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDesktopGeneratorTest,"DesktopUI.Editor.PreserveCustomizations",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDesktopGeneratorTest::RunTest(const FString&)
{
    auto* Profile=LoadObject<UDesktopComputerProfile>(nullptr,TEXT("/Game/Ui/DesktopSystem/Profiles/DA_DemoComputer.DA_DemoComputer"));
    auto* Definition=LoadObject<UDesktopApplicationDefinition>(nullptr,TEXT("/Game/Ui/DesktopSystem/Definitions/DA_Email.DA_Email"));
    if (!Profile || !Definition) { AddError(TEXT("Generate the isolated demo assets before running this test.")); return false; }
    const auto OriginalApps=Profile->Applications; const auto OriginalTitle=Definition->Title;
    Profile->Applications.Empty(); Definition->Title=FText::FromString(TEXT("Customized mail title"));
    const bool Generated=UDesktopUIEditorLibrary::CreateDemoAssets();
    TestTrue(TEXT("Generator validates existing assets"),Generated);
    TestTrue(TEXT("Existing profile registrations preserved"),Profile->Applications.IsEmpty());
    TestEqual(TEXT("Existing app metadata preserved"),Definition->Title.ToString(),FString(TEXT("Customized mail title")));
    Profile->Applications=OriginalApps; Definition->Title=OriginalTitle; return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDesktopManagerTest,"DesktopUI.Manager.Lifecycle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FDesktopManagerTest::RunTest(const FString&)
{
    auto* GI=NewObject<UGameInstance>(GEngine); GI->InitializeStandalone();
    UWorld* World=GI->GetWorld();
    auto* Viewport=NewObject<UGameViewportClient>(GEngine);
    auto& WorldContext=GEngine->GetWorldContextFromWorldChecked(World);
    WorldContext.GameViewport=Viewport; Viewport->Init(WorldContext,GI,false);
    FString Error; auto* Local=GI->CreateLocalPlayer(0,Error,false);
    auto* PC=World->SpawnActor<APlayerController>(); World->AddController(PC); PC->SetPlayer(Local);
    TestEqual(TEXT("Widget owning player resolves in test world"),Local->GetPlayerController(World),PC);
    auto* Registered=LoadObject<UDesktopComputerProfile>(nullptr,TEXT("/Game/Ui/DesktopSystem/Profiles/DA_DemoComputer.DA_DemoComputer"));
    auto* D=CreateWidget<UDesktopWidget>(PC,Registered && Registered->DesktopClass ? Registered->DesktopClass.Get() : UDesktopWidget::StaticClass());
    auto* Profile=NewObject<UDesktopComputerProfile>();
    auto* Notes=NewObject<UDesktopApplicationDefinition>(); Notes->AppId="Notes"; Notes->Title=FText::FromString(TEXT("Notes")); Notes->ContentWidgetClass=UDesktopNotesApplication::StaticClass();
    auto* Email=NewObject<UDesktopApplicationDefinition>(); Email->AppId="Email"; Email->ContentWidgetClass=UDesktopEmailApplication::StaticClass();
    Profile->Applications={Notes,Email};
    if (Registered) { Profile->Applications=Registered->Applications; Profile->WindowFrameClass=Registered->WindowFrameClass; }
    auto* GeometryDef=NewObject<UDesktopApplicationDefinition>(); GeometryDef->AppId="GeometryProbe"; GeometryDef->ContentWidgetClass=UDesktopGeometryProbeApp::StaticClass(); Profile->Applications.Add(GeometryDef);
    auto* Context=NewObject<UDesktopContext>(); Context->ComputerId="Test"; Context->DataProvider=NewObject<UDesktopDemoDataProvider>();
    auto* M=NewObject<UDesktopWindowManager>();
    TestTrue(TEXT("Initialize manager"),M->Initialize(PC,Profile,Context,D));
    auto* A=M->OpenApplication("Notes");
    TestNotNull(TEXT("Typed app created"),A);
    if (A)
    {
        auto Id=A->GetInstanceId(); TestEqual(TEXT("Single instance reused"),M->OpenApplication("Notes"),A);
        M->MinimizeWindow(Id); TestEqual(TEXT("Minimize retains widget"),M->FindWindow(Id),A);
        M->RestoreWindow(Id); TestEqual(TEXT("Restore activates widget"),M->GetActiveApplication(),A);
        CastChecked<UDesktopDemoDataProvider>(Context->DataProvider)->SetNotes("Test",FText::FromString(TEXT("Retained note")));
        M->CloseWindow(Id); TestNull(TEXT("Closed instance removed"),M->FindWindow(Id));
        TestEqual(TEXT("Closed state published"),A->GetWindowState(),EDesktopWindowState::Closed);
        auto* Reopened=M->OpenApplication("Notes"); TestTrue(TEXT("Reopen creates new identity"),Reopened && Reopened->GetInstanceId()!=Id);
        TestEqual(TEXT("Data survives closing widget"),CastChecked<UDesktopDemoDataProvider>(Context->DataProvider)->GetNotes("Test").ToString(),FString(TEXT("Retained note")));
    }
    auto* Probe=NewObject<UDesktopAutomationProbe>(); bool Fired=false;
    Probe->Callback=[&]{ if (!Fired) { Fired=true; M->OpenApplication("Email"); } };
    M->OnWindowsChanged.AddDynamic(Probe,&UDesktopAutomationProbe::WindowsChanged);
    M->OpenApplication("Notes");
    TestEqual(TEXT("Reentrant launch drains safely"),M->GetWindows().Num(),2);
    M->OnWindowsChanged.RemoveAll(Probe);
    auto* GeometryApp=Cast<UDesktopGeometryProbeApp>(M->OpenApplication("GeometryProbe"));
    TestNotNull(TEXT("Geometry probe opens"),GeometryApp);
    if (GeometryApp) TestEqual(TEXT("Opened hook sees configured geometry"),GeometryApp->OpenedSize,FVector2D(720,480));
    if (Registered)
    {
        auto* FirstAbout=M->OpenApplication("About"); auto* SecondAbout=M->OpenApplication("About");
        TestTrue(TEXT("Blueprint-only third app allows independent instances"),FirstAbout && SecondAbout && FirstAbout->GetInstanceId()!=SecondAbout->GetInstanceId());
    }
    M->Shutdown(); TestEqual(TEXT("Shutdown removes every instance"),M->GetWindows().Num(),0);
    M->Shutdown(); TestEqual(TEXT("Repeated shutdown safe"),M->GetWindows().Num(),0);
    GI->RemoveLocalPlayer(Local); World->DestroyWorld(false); GI->Shutdown(); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
