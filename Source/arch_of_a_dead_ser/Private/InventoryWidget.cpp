#include "InventoryWidget.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "DocumentSubsystem.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "Inventory"

namespace InventoryUi
{
	// Same palette as the objective HUD.
	const FLinearColor LabelColor = FLinearColor::FromSRGBColor(FColor(0x9a, 0xa3, 0xad));
	const FLinearColor RuleColor = FLinearColor::FromSRGBColor(FColor(0x3a, 0x3f, 0x47));
	const FLinearColor TitleColor = FLinearColor::FromSRGBColor(FColor(0xf2, 0xf4, 0xf6));
	const FLinearColor TextColor = FLinearColor::FromSRGBColor(FColor(0xe6, 0xe9, 0xec));
	const FLinearColor PaperColor = FLinearColor::FromSRGBColor(FColor(0xf3, 0xe9, 0x9a));
	const FLinearColor InkColor = FLinearColor::FromSRGBColor(FColor(0x1c, 0x1c, 0x24));
	const FLinearColor DimColor(0.f, 0.f, 0.f, 0.55f);

	constexpr int32 ZOrder = 50;

	FSlateBrush MakeBrush(UTexture2D* Texture, FVector2D Size, const FLinearColor& Tint = FLinearColor::White)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = Size;
		Brush.TintColor = Tint;
		return Brush;
	}

	FButtonStyle MakeRowStyle(UTexture2D* White, bool bSelected)
	{
		auto Fill = [White](float Alpha) { return MakeBrush(White, FVector2D(1.f), FLinearColor(1.f, 1.f, 1.f, Alpha)); };
		FButtonStyle Style;
		Style.SetNormal(Fill(bSelected ? 0.12f : 0.f));
		Style.SetHovered(Fill(bSelected ? 0.12f : 0.06f));
		Style.SetPressed(Fill(0.16f));
		Style.SetNormalPadding(FMargin(0.f));
		Style.SetPressedPadding(FMargin(0.f));
		return Style;
	}

	const FArrayProperty* FindItemArray(const UActorComponent* Component)
	{
		const FArrayProperty* Array = Component
			? FindFProperty<FArrayProperty>(Component->GetClass(), TEXT("Inventory")) : nullptr;
		return Array && CastField<FStructProperty>(Array->Inner) ? Array : nullptr;
	}
}

UInventoryWidget::UInventoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UTexture2D> Panel(TEXT("/Game/Ui/Hud/Textures/T_Hud_Objective_Panel"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Bullet(TEXT("/Game/Ui/Hud/Textures/T_Hud_Bullet"));
	static ConstructorHelpers::FObjectFinder<UTexture2D> Line(TEXT("/Game/Ui/Hud/Textures/T_Hud_Line"));
	static ConstructorHelpers::FObjectFinder<UFont> Mono(TEXT("/Engine/EngineFonts/DroidSansMono"));
	static ConstructorHelpers::FObjectFinder<UFont> Handwriting(TEXT("/Game/Ui/Fonts/Caveat-Regular_Font"));
	HandwritingFont = Handwriting.Object;
	PanelTexture = Panel.Object;
	BulletTexture = Bullet.Object;
	LineTexture = Line.Object;
	Font = Mono.Object;
	SetIsFocusable(true);
}

UInventoryWidget* UInventoryWidget::OpenInventory(APawn* Pawn)
{
	APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Player || !Player->IsLocalController())
	{
		return nullptr;
	}

	TArray<UUserWidget*> Open;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Pawn, Open, StaticClass(), false);
	for (UUserWidget* Widget : Open)
	{
		if (Widget->IsInViewport())
		{
			return Cast<UInventoryWidget>(Widget);
		}
	}

	UInventoryWidget* Widget = CreateWidget<UInventoryWidget>(Player, StaticClass());
	if (!Widget)
	{
		return nullptr;
	}
	Widget->AddToViewport(InventoryUi::ZOrder);
	TArray<FInventoryEntry> Entries = ReadItems(FindInventory(Pawn));
	if (const UDocumentSubsystem* Documents = Pawn->GetWorld()->GetSubsystem<UDocumentSubsystem>())
	{
		for (FInventoryEntry& Entry : Entries)
		{
			Entry.Writing = Documents->FindText(Entry.Id);
		}
	}
	Widget->SetItems(MoveTemp(Entries));

	// Flushing drops held keys, so the player doesn't keep walking behind the screen.
	UWidgetBlueprintLibrary::SetInputMode_UIOnlyEx(Player, Widget, EMouseLockMode::DoNotLock, /*bFlushInput*/ true);
	Player->SetShowMouseCursor(true);
	Widget->SetKeyboardFocus();
	return Widget;
}

void UInventoryWidget::CloseInventory()
{
	APlayerController* Player = GetOwningPlayer();
	RemoveFromParent();
	if (Player)
	{
		UWidgetBlueprintLibrary::SetInputMode_GameOnly(Player, /*bFlushInput*/ true);
		Player->SetShowMouseCursor(false);
	}
}

UActorComponent* UInventoryWidget::FindInventory(const AActor* Owner)
{
	if (Owner)
	{
		for (UActorComponent* Component : Owner->GetComponents())
		{
			if (InventoryUi::FindItemArray(Component))
			{
				return Component;
			}
		}
	}
	return nullptr;
}

TArray<FInventoryEntry> UInventoryWidget::ReadItems(const UActorComponent* Inventory)
{
	TArray<FInventoryEntry> Result;
	const FArrayProperty* Array = InventoryUi::FindItemArray(Inventory);
	if (!Array)
	{
		return Result;
	}

	// ST_InventoryItem is a Blueprint struct, so its fields are found by the names shown in the editor.
	const UScriptStruct* Struct = CastFieldChecked<FStructProperty>(Array->Inner)->Struct;
	FScriptArrayHelper_InContainer Helper(Array, Inventory);
	for (int32 Index = 0; Index < Helper.Num(); ++Index)
	{
		const uint8* Data = Helper.GetRawPtr(Index);
		FInventoryEntry& Entry = Result.AddDefaulted_GetRef();
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			const FString Field = Struct->GetAuthoredNameForField(*It);
			const void* Value = It->ContainerPtrToValuePtr<void>(Data);
			FText Text;
			if (const FTextProperty* TextProperty = CastField<FTextProperty>(*It))
			{
				Text = TextProperty->GetPropertyValue(Value);
			}
			else if (const FStrProperty* StringProperty = CastField<FStrProperty>(*It))
			{
				Text = FText::FromString(StringProperty->GetPropertyValue(Value));
			}
			else if (const FNameProperty* NameProperty = CastField<FNameProperty>(*It))
			{
				const FName Name = NameProperty->GetPropertyValue(Value);
				Text = Name.IsNone() ? FText::GetEmpty() : FText::FromName(Name);
			}

			if (Field.Equals(TEXT("Id"), ESearchCase::IgnoreCase))
			{
				Entry.Id = FName(*Text.ToString());
			}
			else if (Field.Equals(TEXT("DisplayName"), ESearchCase::IgnoreCase))
			{
				Entry.DisplayName = Text;
			}
			else if (Field.Equals(TEXT("Description"), ESearchCase::IgnoreCase))
			{
				Entry.Description = Text;
			}
			else if (Field.Equals(TEXT("Icon"), ESearchCase::IgnoreCase))
			{
				if (const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(*It))
				{
					Entry.Icon = ObjectProperty->GetObjectPropertyValue(Value);
				}
			}
			else if (Field.Equals(TEXT("Type"), ESearchCase::IgnoreCase))
			{
				if (const FByteProperty* ByteProperty = CastField<FByteProperty>(*It); ByteProperty && ByteProperty->Enum)
				{
					Entry.TypeName = ByteProperty->Enum->GetDisplayNameTextByValue(ByteProperty->GetPropertyValue(Value));
				}
				else if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(*It))
				{
					Entry.TypeName = EnumProperty->GetEnum()->GetDisplayNameTextByValue(
						EnumProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(Value));
				}
			}
		}
		if (Entry.DisplayName.IsEmpty())
		{
			Entry.DisplayName = FText::FromName(Entry.Id);
		}
	}
	return Result;
}

void UInventoryWidget::SetItems(TArray<FInventoryEntry> InItems)
{
	BuildTree();
	Items = MoveTemp(InItems);
	Rows.Reset();
	ItemList->ClearChildren();

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		UInventoryRowButton* Row = WidgetTree->ConstructWidget<UInventoryRowButton>();
		Row->ItemIndex = Index;
		Row->OnPicked.BindUObject(this, &UInventoryWidget::SelectItem);
		Row->OnClicked.AddDynamic(Row, &UInventoryRowButton::HandleClicked);

		UTextBlock* Name = MakeText(NAME_None, 11, InventoryUi::TextColor);
		Name->SetText(Items[Index].DisplayName);
		Name->SetAutoWrapText(true);
		Row->AddChild(Name);
		if (UButtonSlot* NameSlot = Cast<UButtonSlot>(Name->Slot))
		{
			NameSlot->SetPadding(FMargin(12.f, 9.f));
			NameSlot->SetHorizontalAlignment(HAlign_Fill);
		}

		UVerticalBoxSlot* RowSlot = ItemList->AddChildToVerticalBox(Row);
		RowSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f));
		RowSlot->SetHorizontalAlignment(HAlign_Fill);
		Rows.Add(Row);
	}

	const bool bEmpty = Items.IsEmpty();
	CountText->SetText(FText::AsNumber(Items.Num()));
	EmptyText->SetVisibility(bEmpty ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Details->SetVisibility(bEmpty ? ESlateVisibility::Hidden : ESlateVisibility::SelfHitTestInvisible);
	SelectedIndex = INDEX_NONE;
	SelectItem(0);
}

void UInventoryWidget::SelectItem(int32 Index)
{
	if (!Items.IsValidIndex(Index))
	{
		return;
	}
	SelectedIndex = Index;
	for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
	{
		Rows[RowIndex]->SetStyle(InventoryUi::MakeRowStyle(LineTexture, RowIndex == Index));
	}

	const FInventoryEntry& Item = Items[Index];
	auto ShowText = [](UTextBlock* Block, const FText& Text)
	{
		Block->SetText(Text);
		Block->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	};
	ShowText(DetailType, Item.TypeName.ToUpper());
	ShowText(DetailName, Item.DisplayName);
	ShowText(DetailDescription, Item.Description);
	DetailWriting->SetText(Item.Writing);
	// Visible, so the mouse wheel scrolls a long text.
	DetailPaper->SetVisibility(Item.Writing.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	DetailPaper->ScrollToStart();

	UObject* Icon = Item.Icon.Get();
	if (Icon)
	{
		FSlateBrush Brush;
		Brush.SetResourceObject(Icon);
		Brush.ImageSize = FVector2D(128.f);
		DetailIcon->SetBrush(Brush);
	}
	DetailIcon->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

FReply UInventoryWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
{
	const FKey Key = KeyEvent.GetKey();
	if (Key == EKeys::Tab || Key == EKeys::Escape)
	{
		// Holding Tab to open must not close it again.
		if (!KeyEvent.IsRepeat())
		{
			CloseInventory();
		}
		return FReply::Handled();
	}
	if (Key == EKeys::Down || Key == EKeys::S)
	{
		SelectItem(SelectedIndex + 1);
		return FReply::Handled();
	}
	if (Key == EKeys::Up || Key == EKeys::W)
	{
		SelectItem(SelectedIndex - 1);
		return FReply::Handled();
	}
	if ((Key == EKeys::PageDown || Key == EKeys::PageUp) && DetailPaper)
	{
		const float Page = Key == EKeys::PageDown ? 200.f : -200.f;
		DetailPaper->SetScrollOffset(FMath::Clamp(DetailPaper->GetScrollOffset() + Page, 0.f, DetailPaper->GetScrollOffsetOfEnd()));
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, KeyEvent);
}

FReply UInventoryWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent)
{
	// A click beside the list must not take the keyboard away, or Tab could no longer close the screen.
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}

TSharedRef<SWidget> UInventoryWidget::RebuildWidget()
{
	BuildTree();
	return Super::RebuildWidget();
}

UTextBlock* UInventoryWidget::MakeText(FName Name, int32 Size, const FLinearColor& Color, int32 LetterSpacing)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
	FSlateFontInfo Info(Font, Size, NAME_None);
	Info.LetterSpacing = LetterSpacing;
	Text->SetFont(Info);
	Text->SetColorAndOpacity(Color);
	return Text;
}

void UInventoryWidget::BuildTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	UBorder* Dim = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Dim"));
	Dim->SetBrush(InventoryUi::MakeBrush(LineTexture, FVector2D(1.f), InventoryUi::DimColor));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Dim;

	USizeBox* Frame = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Frame"));
	Frame->SetWidthOverride(960.f);
	Frame->SetHeightOverride(700.f);
	Dim->SetContent(Frame);

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	FSlateBrush PanelBrush = InventoryUi::MakeBrush(PanelTexture, FVector2D(48.f));
	PanelBrush.DrawAs = ESlateBrushDrawType::Box;
	PanelBrush.Margin = FMargin(16.f / 48.f); // keeps the corner brackets intact
	Panel->SetBrush(PanelBrush);
	Panel->SetPadding(FMargin(24.f, 20.f));
	Frame->AddChild(Panel);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	Panel->SetContent(Column);

	// Header: ■ INVENTORY ───────── 2
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Header"));
	Column->AddChildToVerticalBox(Header);

	UImage* Bullet = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Bullet"));
	Bullet->SetBrush(InventoryUi::MakeBrush(BulletTexture, FVector2D(8.f)));
	Header->AddChildToHorizontalBox(Bullet)->SetVerticalAlignment(VAlign_Center);

	UTextBlock* Label = MakeText(TEXT("Label"), 11, InventoryUi::LabelColor, 180);
	Label->SetText(LOCTEXT("Label", "INVENTORY"));
	UHorizontalBoxSlot* LabelSlot = Header->AddChildToHorizontalBox(Label);
	LabelSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	UImage* Rule = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Rule"));
	Rule->SetBrush(InventoryUi::MakeBrush(LineTexture, FVector2D(1.f), InventoryUi::RuleColor));
	UHorizontalBoxSlot* RuleSlot = Header->AddChildToHorizontalBox(Rule);
	RuleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	RuleSlot->SetPadding(FMargin(8.f, 0.f));
	RuleSlot->SetVerticalAlignment(VAlign_Center);

	CountText = MakeText(TEXT("Count"), 11, InventoryUi::LabelColor);
	Header->AddChildToHorizontalBox(CountText)->SetVerticalAlignment(VAlign_Center);

	// Body: item list | details
	UHorizontalBox* Body = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Body"));
	UVerticalBoxSlot* BodySlot = Column->AddChildToVerticalBox(Body);
	BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	BodySlot->SetPadding(FMargin(0.f, 16.f));

	USizeBox* ListSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ListSize"));
	ListSize->SetWidthOverride(280.f);
	Body->AddChildToHorizontalBox(ListSize);

	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("Scroll"));
	Scroll->SetIsFocusable(false);
	ListSize->AddChild(Scroll);

	EmptyText = MakeText(TEXT("Empty"), 11, InventoryUi::LabelColor);
	EmptyText->SetText(LOCTEXT("Empty", "You aren't carrying anything."));
	EmptyText->SetAutoWrapText(true);
	Scroll->AddChild(EmptyText);

	ItemList = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Items"));
	Scroll->AddChild(ItemList);

	UImage* Divider = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Divider"));
	Divider->SetBrush(InventoryUi::MakeBrush(LineTexture, FVector2D(1.f), InventoryUi::RuleColor));
	Body->AddChildToHorizontalBox(Divider)->SetPadding(FMargin(16.f, 0.f, 20.f, 0.f));

	UVerticalBox* DetailColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Details"));
	Body->AddChildToHorizontalBox(DetailColumn)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	Details = DetailColumn;

	DetailIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("DetailIcon"));
	UVerticalBoxSlot* IconSlot = DetailColumn->AddChildToVerticalBox(DetailIcon);
	IconSlot->SetHorizontalAlignment(HAlign_Left);
	IconSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 16.f));

	DetailType = MakeText(TEXT("DetailType"), 9, InventoryUi::LabelColor, 180);
	DetailColumn->AddChildToVerticalBox(DetailType);

	DetailName = MakeText(TEXT("DetailName"), 16, InventoryUi::TitleColor);
	DetailName->SetAutoWrapText(true);
	DetailColumn->AddChildToVerticalBox(DetailName)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));

	DetailDescription = MakeText(TEXT("DetailDescription"), 11, InventoryUi::TextColor);
	DetailDescription->SetAutoWrapText(true);
	DetailColumn->AddChildToVerticalBox(DetailDescription)->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));

	// A long text scrolls inside the room left under the description.
	DetailPaper = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("DetailScroll"));
	DetailPaper->SetIsFocusable(false);
	UVerticalBoxSlot* PaperSlot = DetailColumn->AddChildToVerticalBox(DetailPaper);
	PaperSlot->SetPadding(FMargin(0.f, 16.f, 0.f, 0.f));
	PaperSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	UBorder* Paper = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("DetailPaper"));
	Paper->SetBrush(InventoryUi::MakeBrush(LineTexture, FVector2D(1.f), InventoryUi::PaperColor));
	Paper->SetPadding(FMargin(20.f, 14.f));
	if (UScrollBoxSlot* SheetSlot = Cast<UScrollBoxSlot>(DetailPaper->AddChild(Paper)))
	{
		SheetSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	DetailWriting = MakeText(TEXT("DetailWriting"), 22, InventoryUi::InkColor);
	DetailWriting->SetFont(FSlateFontInfo(HandwritingFont, 22));
	DetailWriting->SetAutoWrapText(true);
	Paper->SetContent(DetailWriting);

	UTextBlock* Hint = MakeText(TEXT("Hint"), 9, InventoryUi::LabelColor);
	Hint->SetText(LOCTEXT("Hint", "[TAB] Close"));
	Column->AddChildToVerticalBox(Hint)->SetHorizontalAlignment(HAlign_Right);
}

#undef LOCTEXT_NAMESPACE
