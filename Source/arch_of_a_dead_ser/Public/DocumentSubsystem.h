#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DocumentSubsystem.generated.h"

/**
 * Remembers what is written on every note in the level, so the inventory can still show it after the note is
 * picked up and gone. A note is any actor with a "PostItText" text and an "InventoryItem" struct, such as BP_PostIt.
 * If it also has a "DocumentText", that is what the inventory shows, and PostItText is only what is written on its face.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UDocumentSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** The text of the note with this inventory id; empty if there is none. */
	FText FindText(FName ItemId) const;

	/** Returns false if the actor is not a note. */
	static bool ReadNote(const AActor& Actor, FName& OutItemId, FText& OutText);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TMap<FName, FText> Texts;
};
