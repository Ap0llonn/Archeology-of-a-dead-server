#include "OpenablePartsComponent.h"

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOpenablePartsTest, "ArchDeadServer.OpenableParts.DrawerAndDoor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FOpenablePartsTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);

	auto AddBox = [](AActor* Actor, const TCHAR* Name)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor, Name);
		if (Actor->GetRootComponent())
		{
			Box->SetupAttachment(Actor->GetRootComponent());
		}
		else
		{
			Actor->SetRootComponent(Box);
		}
		Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Box->RegisterComponent();
		return Box;
	};

	AActor* Cabinet = World->SpawnActor<AActor>();
	UBoxComponent* Body = AddBox(Cabinet, TEXT("Body"));
	UBoxComponent* Drawer = AddBox(Cabinet, TEXT("Drawer"));
	UBoxComponent* Door = AddBox(Cabinet, TEXT("Door"));
	Drawer->SetRelativeLocation(FVector(0., 10., 0.));

	AActor* Note = World->SpawnActor<AActor>();
	UBoxComponent* Paper = AddBox(Note, TEXT("Paper"));
	Note->Tags.Add(TEXT("In.Drawer"));
	Note->AttachToActor(Cabinet, FAttachmentTransformRules::KeepWorldTransform);

	UOpenablePartsComponent* Parts = NewObject<UOpenablePartsComponent>(Cabinet);
	FOpenablePart& DrawerPart = Parts->Parts.AddDefaulted_GetRef();
	DrawerPart.Component = TEXT("Drawer");
	DrawerPart.Slide = FVector(0., 40., 0.);
	FOpenablePart& DoorPart = Parts->Parts.AddDefaulted_GetRef();
	DoorPart.Component = TEXT("Door");
	DoorPart.Swing = 100.f;
	Parts->OpenTime = 1.f;
	Parts->RegisterComponent();
	Parts->SetUpParts();

	TestEqual(TEXT("The note sits in the drawer"), Note->GetRootComponent()->GetAttachParent(), static_cast<USceneComponent*>(Drawer));
	TestEqual(TEXT("A closed drawer hides its note"), Paper->GetCollisionResponseToChannel(ECC_Visibility), ECR_Ignore);
	TestFalse(TEXT("The body does not open"), Parts->TogglePart(Body));
	TestFalse(TEXT("Nothing does not open"), Parts->TogglePart(nullptr));

	TestTrue(TEXT("The drawer opens"), Parts->TogglePart(Drawer));
	TestTrue(TEXT("Half way"), Parts->MoveParts(0.5f));
	TestEqual(TEXT("Half open"), Drawer->GetRelativeLocation().Y, 30.);
	TestFalse(TEXT("Arrived"), Parts->MoveParts(5.f));
	TestEqual(TEXT("Open"), Drawer->GetRelativeLocation().Y, 50.);
	TestTrue(TEXT("Is open"), Parts->IsPartOpen(TEXT("Drawer")));
	TestFalse(TEXT("The door is still closed"), Parts->IsPartOpen(TEXT("Door")));
	TestEqual(TEXT("The note came along"), Note->GetActorLocation().Y, 40.);
	TestEqual(TEXT("The note can be picked up"), Paper->GetCollisionResponseToChannel(ECC_Visibility), ECR_Block);
	TestEqual(TEXT("The open drawer lets the player through"), Drawer->GetCollisionResponseToChannel(ECC_Pawn), ECR_Ignore);

	Parts->TogglePart(Drawer);
	TestEqual(TEXT("Out of reach as it closes"), Paper->GetCollisionResponseToChannel(ECC_Visibility), ECR_Ignore);
	Parts->MoveParts(5.f);
	TestEqual(TEXT("Closed"), Drawer->GetRelativeLocation().Y, 10.);
	TestEqual(TEXT("The closed drawer is solid"), Drawer->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);

	Parts->TogglePart(Door);
	Parts->MoveParts(5.f);
	TestTrue(TEXT("The door swings"), FMath::IsNearlyEqual(Door->GetRelativeRotation().Yaw, 100., 0.01));
	TestTrue(TEXT("It turns around its hinge"), Door->GetRelativeLocation().IsNearlyZero());

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
