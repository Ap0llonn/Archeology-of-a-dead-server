#if WITH_DEV_AUTOMATION_TESTS

#include "InventoryWidget.h"
#include "DocumentSubsystem.h"
#include "Components/ActorComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryReadItemsTest, "ArchDeadServer.Inventory.ReadItems",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryReadItemsTest::RunTest(const FString&)
{
	TestEqual(TEXT("No component, no items"), UInventoryWidget::ReadItems(nullptr).Num(), 0);

	// The real Blueprint, so a renamed field in ST_InventoryItem fails here instead of showing blank rows.
	UClass* Class = LoadClass<UActorComponent>(nullptr, TEXT("/Game/Features/Inventory/AC_Inventory.AC_Inventory_C"));
	if (!TestNotNull(TEXT("AC_Inventory"), Class))
	{
		return false;
	}
	UActorComponent* Inventory = NewObject<UActorComponent>(GetTransientPackage(), Class);
	const FArrayProperty* Array = FindFProperty<FArrayProperty>(Class, TEXT("Inventory"));
	if (!TestNotNull(TEXT("Inventory array"), Array))
	{
		return false;
	}
	TestEqual(TEXT("Starts empty"), UInventoryWidget::ReadItems(Inventory).Num(), 0);

	const UScriptStruct* Struct = CastFieldChecked<FStructProperty>(Array->Inner)->Struct;
	FScriptArrayHelper_InContainer Helper(Array, Inventory);
	auto Add = [&](const TMap<FString, FString>& Values)
	{
		uint8* Data = Helper.GetRawPtr(Helper.AddValue());
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			if (const FString* Value = Values.Find(Struct->GetAuthoredNameForField(*It)))
			{
				It->ImportText_Direct(**Value, It->ContainerPtrToValuePtr<void>(Data), nullptr, PPF_None);
			}
		}
	};
	Add({{TEXT("Id"), TEXT("DaveKey")}, {TEXT("Displayname"), TEXT("Dave drawer key")},
		{TEXT("Description"), TEXT("Opens a drawer")},
		{TEXT("Icon"), TEXT("/Game/Ui/Hud/Textures/T_Hud_Bullet.T_Hud_Bullet")}});
	Add({{TEXT("Id"), TEXT("Nameless")}});

	const TArray<FInventoryEntry> Items = UInventoryWidget::ReadItems(Inventory);
	if (!TestEqual(TEXT("Two items"), Items.Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("Id"), Items[0].Id, FName(TEXT("DaveKey")));
	TestEqual(TEXT("Name"), Items[0].DisplayName.ToString(), FString(TEXT("Dave drawer key")));
	TestEqual(TEXT("Description"), Items[0].Description.ToString(), FString(TEXT("Opens a drawer")));
	TestFalse(TEXT("Type"), Items[0].TypeName.IsEmpty());
	TestTrue(TEXT("Icon"), Items[0].Icon.IsValid());
	TestEqual(TEXT("Falls back to the id"), Items[1].DisplayName.ToString(), FString(TEXT("Nameless")));
	return true;
}

/** Every note in the office can be read again in the inventory. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryNotesTest, "ArchDeadServer.Inventory.OfficeNotes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryNotesTest::RunTest(const FString&)
{
	const UWorld* Office = LoadObject<UWorld>(nullptr, TEXT("/Game/Maps/MainOffice.MainOffice"));
	if (!TestNotNull(TEXT("MainOffice"), Office))
	{
		return false;
	}
	TSet<FName> Ids;
	for (const AActor* Actor : Office->PersistentLevel->Actors)
	{
		FName Id;
		FText Text;
		if (Actor && UDocumentSubsystem::ReadNote(*Actor, Id, Text))
		{
			bool bDuplicate = false;
			Ids.Add(Id, &bDuplicate);
			TestFalse(FString::Printf(TEXT("%s is used by one note"), *Id.ToString()), bDuplicate);
		}
	}
	TestTrue(TEXT("Dave's password note"), Ids.Contains(TEXT("davePassword")));
	return true;
}

#endif
