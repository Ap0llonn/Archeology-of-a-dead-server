#include "OpenablePartsComponent.h"

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"

UOpenablePartsComponent::UOpenablePartsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UOpenablePartsComponent::BeginPlay()
{
	Super::BeginPlay();
	SetUpParts();
}

void UOpenablePartsComponent::SetUpParts()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	TInlineComponentArray<UPrimitiveComponent*> Meshes(Owner);
	for (FOpenablePart& Part : Parts)
	{
		UPrimitiveComponent** Found = Meshes.FindByPredicate(
			[&Part](const UPrimitiveComponent* Mesh) { return Mesh->GetFName() == Part.Component; });
		Part.Mesh = Found ? *Found : nullptr;
		if (!Part.Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s has no component %s to open"), *Owner->GetName(), *Part.Component.ToString());
			continue;
		}
		Part.ClosedLocation = Part.Mesh->GetRelativeLocation();
		Part.ClosedRotation = Part.Mesh->GetRelativeRotation().Quaternion();
		// What the interact key looks for.
		Part.Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	TArray<AActor*> Contents;
	Owner->GetAttachedActors(Contents);
	for (AActor* Item : Contents)
	{
		for (UPrimitiveComponent* Mesh : Meshes)
		{
			if (Item && Item->ActorHasTag(FName(TEXT("In.") + Mesh->GetName())))
			{
				Item->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform);
			}
		}
	}

	for (const FOpenablePart& Part : Parts)
	{
		if (Part.Mesh)
		{
			SetContentsReachable(*Part.Mesh, false);
		}
	}
}

void UOpenablePartsComponent::SetContentsReachable(const USceneComponent& Mesh, bool bReachable)
{
	TArray<USceneComponent*> Contents;
	Mesh.GetChildrenComponents(/*bIncludeAllDescendants*/ true, Contents);
	for (USceneComponent* Content : Contents)
	{
		if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Content))
		{
			Primitive->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Primitive->SetCollisionResponseToChannel(ECC_Visibility, bReachable ? ECR_Block : ECR_Ignore);
		}
	}
}

bool UOpenablePartsComponent::TogglePart(UPrimitiveComponent* HitComponent)
{
	FOpenablePart* Part = HitComponent
		? Parts.FindByPredicate([HitComponent](const FOpenablePart& Each) { return Each.Mesh == HitComponent; }) : nullptr;
	if (!Part)
	{
		return false;
	}

	Part->bOpen = !Part->bOpen;
	// An open drawer must not block the player.
	HitComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	SetContentsReachable(*HitComponent, Part->bOpen);
	if (USoundBase* Sound = Part->bOpen ? OpenSound : CloseSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, HitComponent->Bounds.Origin);
	}
	SetComponentTickEnabled(true);
	return true;
}

bool UOpenablePartsComponent::IsPartOpen(FName ComponentName) const
{
	const FOpenablePart* Part = Parts.FindByPredicate(
		[ComponentName](const FOpenablePart& Each) { return Each.Component == ComponentName; });
	return Part && Part->bOpen;
}

bool UOpenablePartsComponent::MoveParts(float DeltaSeconds)
{
	bool bMoving = false;
	const float Step = OpenTime > 0.f ? DeltaSeconds / OpenTime : 1.f;
	for (FOpenablePart& Part : Parts)
	{
		const float Target = Part.bOpen ? 1.f : 0.f;
		if (!Part.Mesh || Part.Openness == Target)
		{
			continue;
		}
		Part.Openness = FMath::Clamp(Part.Openness + (Part.bOpen ? Step : -Step), 0.f, 1.f);
		Part.Mesh->SetRelativeLocationAndRotation(Part.ClosedLocation + Part.Slide * Part.Openness,
			Part.ClosedRotation * FRotator(0.f, Part.Swing * Part.Openness, 0.f).Quaternion());
		if (Part.Openness != Target)
		{
			bMoving = true;
		}
		else if (!Part.bOpen)
		{
			Part.Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		}
	}
	return bMoving;
}

void UOpenablePartsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!MoveParts(DeltaTime))
	{
		SetComponentTickEnabled(false);
	}
}
