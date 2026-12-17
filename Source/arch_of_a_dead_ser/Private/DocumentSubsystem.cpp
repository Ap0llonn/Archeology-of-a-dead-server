#include "DocumentSubsystem.h"

#include "Components/WidgetComponent.h"
#include "EngineUtils.h"
#include "UObject/UnrealType.h"

bool UDocumentSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDocumentSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		FName Id;
		FText Text;
		if (ReadNote(**It, Id, Text))
		{
			Texts.Add(Id, Text);
			TInlineComponentArray<UWidgetComponent*> Faces(*It);
			for (UWidgetComponent* Face : Faces)
			{
				// 0 means every frame; a note set to a slower rate in its Blueprint keeps it.
				if (Face->GetRedrawTime() <= 0.f)
				{
					Face->SetRedrawTime(NoteRedrawSeconds);
				}
			}
		}
	}
}

FText UDocumentSubsystem::FindText(FName ItemId) const
{
	return Texts.FindRef(ItemId);
}

bool UDocumentSubsystem::ReadNote(const AActor& Actor, FName& OutItemId, FText& OutText)
{
	const FTextProperty* Text = FindFProperty<FTextProperty>(Actor.GetClass(), TEXT("PostItText"));
	const FStructProperty* Item = FindFProperty<FStructProperty>(Actor.GetClass(), TEXT("InventoryItem"));
	if (!Text || !Item)
	{
		return false;
	}
	// ST_InventoryItem is a Blueprint struct, so its fields are found by the names shown in the editor.
	const void* Data = Item->ContainerPtrToValuePtr<void>(&Actor);
	for (TFieldIterator<FNameProperty> It(Item->Struct); It; ++It)
	{
		if (Item->Struct->GetAuthoredNameForField(*It).Equals(TEXT("Id"), ESearchCase::IgnoreCase))
		{
			OutItemId = It->GetPropertyValue_InContainer(Data);
		}
	}
	OutText = Text->GetPropertyValue_InContainer(&Actor);
	// A note can say more than what fits on its face.
	if (const FTextProperty* Document = FindFProperty<FTextProperty>(Actor.GetClass(), TEXT("DocumentText")))
	{
		const FText& FullText = Document->GetPropertyValue_InContainer(&Actor);
		if (!FullText.IsEmpty())
		{
			OutText = FullText;
		}
	}
	return !OutItemId.IsNone() && !OutText.IsEmpty();
}
