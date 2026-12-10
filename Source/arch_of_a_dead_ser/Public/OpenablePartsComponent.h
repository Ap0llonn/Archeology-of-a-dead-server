#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OpenablePartsComponent.generated.h"

class UPrimitiveComponent;
class USceneComponent;
class USoundBase;

/** A drawer or a door: a mesh component of the owner that slides or swings when it is opened. */
USTRUCT(BlueprintType)
struct FOpenablePart
{
	GENERATED_BODY()

	/** Name of the mesh component. Where it is placed is its closed position. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	FName Component;

	/** How far it slides when it is open, in the space of its parent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	FVector Slide = FVector::ZeroVector;

	/** How far it turns around its pivot when it is open, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	float Swing = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> Mesh;

	FVector ClosedLocation = FVector::ZeroVector;
	FQuat ClosedRotation = FQuat::Identity;

	/** 0 closed, 1 open. */
	float Openness = 0.f;
	bool bOpen = false;
};

/**
 * Makes the drawers and doors of a desk or cabinet open when the player interacts with them.
 * Things kept in a drawer are actors attached to the owner with the tag "In.<component name>": they move with the
 * drawer, and can't be picked up through the furniture while it is closed.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class ARCH_OF_A_DEAD_SER_API UOpenablePartsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOpenablePartsComponent();

	/** Opens or closes the part that was hit. Returns false if it is not one of the parts. */
	UFUNCTION(BlueprintCallable, Category = "Openable")
	bool TogglePart(UPrimitiveComponent* HitComponent);

	UFUNCTION(BlueprintPure, Category = "Openable")
	bool IsPartOpen(FName ComponentName) const;

	/** Finds the meshes and puts the items in their drawers. Done at BeginPlay. */
	void SetUpParts();

	/** Moves the parts that are opening or closing. Returns false once they have all arrived. */
	bool MoveParts(float DeltaSeconds);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	TArray<FOpenablePart> Parts;

	/** Seconds a part takes to open. Same as the top drawer of BP_Office_Desk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	float OpenTime = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Openable")
	TObjectPtr<USoundBase> CloseSound;

protected:
	virtual void BeginPlay() override;

private:
	/** Lets the things inside a part be picked up, or not. */
	static void SetContentsReachable(const USceneComponent& Mesh, bool bReachable);
};
