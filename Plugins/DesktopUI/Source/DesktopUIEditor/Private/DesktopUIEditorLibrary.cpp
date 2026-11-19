#include "DesktopUIEditorLibrary.h"
#include "DesktopApplication.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWindowFrame.h"
#include "DesktopWidget.h"
#include "DesktopComputer.h"
#include "Demo/DesktopEmailApplication.h"
#include "Demo/DesktopNotesApplication.h"
#include "Demo/DesktopDemoData.h"
#include "Demo/DesktopDemoController.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#include "FileHelpers.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerStart.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"

namespace DesktopAssets
{
bool Save(UObject* Object)
{
    if (!Object) return false; auto* Package=Object->GetOutermost();
    Package->MarkPackageDirty(); FSavePackageArgs Args; Args.TopLevelFlags=RF_Public|RF_Standalone; Args.SaveFlags=SAVE_NoError;
    return UPackage::SavePackage(Package,Object,*FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension()),Args);
}
template<typename T> T* NewAsset(const FString& Path,bool& Created)
{
    Created=false;
    if (auto* Existing=LoadObject<T>(nullptr,*(Path+TEXT(".")+FPackageName::GetShortName(Path)))) return Existing;
    auto* Object=NewObject<T>(CreatePackage(*Path),*FPackageName::GetShortName(Path),RF_Public|RF_Standalone);
    Created=true; FAssetRegistryModule::AssetCreated(Object); return Object;
}
UWidgetBlueprint* Widget(const FString& Path,UClass* Parent,bool Blank=false)
{
    if (auto* Existing=LoadObject<UWidgetBlueprint>(nullptr,*(Path+TEXT(".")+FPackageName::GetShortName(Path)))) return Existing;
    auto* BP=Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(Parent,CreatePackage(*Path),*FPackageName::GetShortName(Path),BPTYPE_Normal,UWidgetBlueprint::StaticClass(),UWidgetBlueprintGeneratedClass::StaticClass()));
    if (!BP) return nullptr;
    if (BP->WidgetTree) BP->WidgetTree->Rename(nullptr,GetTransientPackage(),REN_DontCreateRedirectors|REN_NonTransactional);
    if (!Blank)
    {
        auto* Template=NewObject<UDesktopTemplateWidget>(GetTransientPackage(),Parent);
        BP->WidgetTree=DuplicateObject<UWidgetTree>(Template->GetDesignerTemplate(),BP,TEXT("WidgetTree"));
    }
    else
    {
        BP->WidgetTree=NewObject<UWidgetTree>(BP,TEXT("WidgetTree"),RF_Transactional);
        auto* Text=BP->WidgetTree->ConstructWidget<UTextBlock>(); Text->SetText(FText::FromString(TEXT("A third app added without changing the window manager.\n\nIts content is defined entirely in this Widget Blueprint.")));
        Text->SetAutoWrapText(true); BP->WidgetTree->RootWidget=Text;
    }
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP); FKismetEditorUtilities::CompileBlueprint(BP);
    FAssetRegistryModule::AssetCreated(BP); Save(BP); return BP;
}
}
bool UDesktopUIEditorLibrary::CreateDemoAssets()
{
    using namespace DesktopAssets;
    auto* Desktop=Widget(TEXT("/DesktopUI/Framework/WBP_Desktop"),UDesktopWidget::StaticClass());
    auto* Frame=Widget(TEXT("/DesktopUI/Framework/WBP_WindowFrame"),UDesktopWindowFrame::StaticClass());
    auto* Email=Widget(TEXT("/Game/Ui/DesktopSystem/Applications/Email/WBP_EmailApp"),UDesktopEmailApplication::StaticClass());
    auto* Notes=Widget(TEXT("/Game/Ui/DesktopSystem/Applications/Notes/WBP_NotesApp"),UDesktopNotesApplication::StaticClass());
    auto* About=Widget(TEXT("/Game/Ui/DesktopSystem/Applications/About/WBP_AboutApp"),UDesktopApplication::StaticClass(),true);
    if (!Desktop || !Frame || !Email || !Notes || !About) return false;
    auto Definition=[&](const TCHAR* Name,const TCHAR* Title,UClass* Class,FVector2D Size,bool Multiple)
    {
        bool Created=false;
        auto* D=NewAsset<UDesktopApplicationDefinition>(FString(TEXT("/Game/Ui/DesktopSystem/Definitions/DA_"))+Name,Created);
        if (!Created) return D;
        D->AppId=FName(Name); D->Title=FText::FromString(Title); D->ContentWidgetClass=Class;
        D->WindowConfig.DefaultSize=Size; D->WindowConfig.bAllowMultipleInstances=Multiple; Save(D); return D;
    };
    auto* EmailDef=Definition(TEXT("Email"),TEXT("Email"),Email->GeneratedClass,FVector2D(740,470),false);
    auto* NotesDef=Definition(TEXT("Notes"),TEXT("Notes"),Notes->GeneratedClass,FVector2D(510,380),false);
    auto* AboutDef=Definition(TEXT("About"),TEXT("About this desktop"),About->GeneratedClass,FVector2D(440,260),true);
    bool ProfileCreated=false,OtherCreated=false;
    auto* Profile=NewAsset<UDesktopComputerProfile>(TEXT("/Game/Ui/DesktopSystem/Profiles/DA_DemoComputer"),ProfileCreated);
    if (ProfileCreated) { Profile->ComputerId="OfficeComputer"; Profile->Applications={EmailDef,NotesDef,AboutDef}; Profile->DesktopClass=Desktop->GeneratedClass; Profile->WindowFrameClass=Frame->GeneratedClass; Profile->DataProviderClass=UDesktopDemoDataProvider::StaticClass(); Save(Profile); }
    auto* Other=NewAsset<UDesktopComputerProfile>(TEXT("/Game/Ui/DesktopSystem/Profiles/DA_NotesComputer"),OtherCreated);
    if (OtherCreated) { Other->ComputerId="NotesComputer"; Other->Applications={NotesDef}; Other->DesktopClass=Desktop->GeneratedClass; Other->WindowFrameClass=Frame->GeneratedClass; Other->DataProviderClass=UDesktopDemoDataProvider::StaticClass(); Save(Other); }
    const FString MapPath=TEXT("/Game/Ui/DesktopSystem/Demo/L_DesktopFrameworkDemo");
    if (!FPackageName::DoesPackageExist(MapPath))
    {
        UWorld* World=UEditorLoadingAndSavingUtils::NewBlankMap(false); if (!World) return false;
        World->GetWorldSettings()->DefaultGameMode=ADesktopDemoGameMode::StaticClass();
        auto* Start=World->SpawnActor<APlayerStart>(FVector(0,0,100),FRotator::ZeroRotator); Start->SetActorLabel(TEXT("Desktop Demo Start"));
        auto* Computer=World->SpawnActor<ADesktopComputer>(FVector(250,0,100),FRotator::ZeroRotator); Computer->Profile=Profile; Computer->SetActorLabel(TEXT("Office Computer - E to interact"));
        auto* OtherComputer=World->SpawnActor<ADesktopComputer>(FVector(250,220,100),FRotator::ZeroRotator); OtherComputer->Profile=Other; OtherComputer->SetActorLabel(TEXT("Notes Computer - separate profile"));
        auto* Light=World->SpawnActor<ADirectionalLight>(FVector(0,0,300),FRotator(-45,-20,0)); Light->SetActorLabel(TEXT("Demo Light"));
        auto* Floor=World->SpawnActor<AStaticMeshActor>(FVector(150,100,-10),FRotator::ZeroRotator);
        Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"))); Floor->SetActorScale3D(FVector(12,12,0.1));
        if (!UEditorLoadingAndSavingUtils::SaveMap(World,MapPath)) return false;
    }
    return ValidateDemoAssets();
}
bool UDesktopUIEditorLibrary::ValidateDemoAssets()
{
    const TCHAR* Paths[]={TEXT("/DesktopUI/Framework/WBP_Desktop"),TEXT("/DesktopUI/Framework/WBP_WindowFrame"),TEXT("/Game/Ui/DesktopSystem/Applications/Email/WBP_EmailApp"),TEXT("/Game/Ui/DesktopSystem/Applications/Notes/WBP_NotesApp"),TEXT("/Game/Ui/DesktopSystem/Applications/About/WBP_AboutApp")};
    bool Success=true;
    for (const auto* Path : Paths)
    {
        auto* BP=LoadObject<UWidgetBlueprint>(nullptr,Path); if (!BP) { Success=false; continue; }
        FKismetEditorUtilities::CompileBlueprint(BP);
        if (BP->Status==BS_Error || !BP->GeneratedClass || !BP->WidgetTree || !BP->WidgetTree->RootWidget) Success=false;
    }
    UE_LOG(LogTemp,Display,TEXT("DesktopUI asset validation: %s"),Success ? TEXT("PASS") : TEXT("FAIL")); return Success;
}
