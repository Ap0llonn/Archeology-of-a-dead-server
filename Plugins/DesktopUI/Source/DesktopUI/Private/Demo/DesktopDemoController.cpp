#include "Demo/DesktopDemoController.h"
#include "DesktopSessionComponent.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWindowManager.h"
#include "DesktopComputer.h"
#include "GameFramework/DefaultPawn.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
ADesktopDemoController::ADesktopDemoController()
{ DesktopSession=CreateDefaultSubobject<UDesktopSessionComponent>(TEXT("DesktopSession")); }
void ADesktopDemoController::BeginPlay()
{
    Super::BeginPlay();
    DemoProfile=LoadObject<UDesktopComputerProfile>(nullptr,TEXT("/Game/Ui/DesktopSystem/Profiles/DA_DemoComputer.DA_DemoComputer"));
    if (DemoProfile) { ToggleDesktop(); if (auto* Manager=DesktopSession->GetWindowManager()) { Manager->OpenApplication("Email"); Manager->OpenApplication("Notes"); } }
}
void ADesktopDemoController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindKey(EKeys::F10,IE_Pressed,this,&ADesktopDemoController::ToggleDesktop);
    InputComponent->BindKey(EKeys::E,IE_Pressed,this,&ADesktopDemoController::InteractWithComputer);
}
void ADesktopDemoController::ToggleDesktop()
{ if (DesktopSession->IsDesktopOpen()) DesktopSession->CloseDesktop(); else if (DemoProfile) DesktopSession->OpenDesktop(DemoProfile); }
void ADesktopDemoController::InteractWithComputer()
{
    FVector Location; FRotator Rotation; GetPlayerViewPoint(Location,Rotation); FHitResult Hit;
    FCollisionQueryParams Params; Params.AddIgnoredActor(GetPawn());
    if (GetWorld()->LineTraceSingleByChannel(Hit,Location,Location+Rotation.Vector()*500,ECC_Visibility,Params))
        if (auto* Computer=Cast<ADesktopComputer>(Hit.GetActor())) Computer->Interact(this);
}
ADesktopDemoGameMode::ADesktopDemoGameMode()
{ PlayerControllerClass=ADesktopDemoController::StaticClass(); DefaultPawnClass=ADefaultPawn::StaticClass(); }
