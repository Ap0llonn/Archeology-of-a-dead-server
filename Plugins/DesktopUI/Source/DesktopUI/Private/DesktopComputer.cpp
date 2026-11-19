#include "DesktopComputer.h"
#include "DesktopSessionComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
ADesktopComputer::ADesktopComputer()
{
    PrimaryActorTick.bCanEverTick=false;
    auto* Screen=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Screen")); SetRootComponent(Screen);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Mesh.Succeeded()) Screen->SetStaticMesh(Mesh.Object); Screen->SetRelativeScale3D(FVector(0.12,1.6,1.0));
}
bool ADesktopComputer::Interact(APlayerController* Player)
{
    if (!Player) return false;
    auto* Session=Player->FindComponentByClass<UDesktopSessionComponent>();
    if (!Session) { Session=NewObject<UDesktopSessionComponent>(Player,TEXT("DesktopSession")); Player->AddInstanceComponent(Session); Session->RegisterComponent(); }
    return Session->OpenDesktop(Profile,DataProvider);
}
