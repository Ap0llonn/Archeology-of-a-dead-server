#include "Demo/DesktopNotesApplication.h"
#include "Demo/DesktopDemoData.h"
#include "DesktopStyle.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

void UDesktopNotesApplication::BuildDefaultTree()
{
    auto* Body=DesktopStyle::Border(WidgetTree,TEXT("NotesBackground"),DesktopStyle::Panel(),FMargin(18)); WidgetTree->RootWidget=Body;
    auto* Column=WidgetTree->ConstructWidget<UVerticalBox>(); Body->SetContent(Column);
    Column->AddChildToVerticalBox(DesktopStyle::Text(WidgetTree,TEXT("NotesHeading"),TEXT("WORKSPACE NOTES"),18))->SetPadding(FMargin(0,0,0,12));
    NotesEditor=WidgetTree->ConstructWidget<UMultiLineEditableTextBox>(UMultiLineEditableTextBox::StaticClass(),TEXT("NotesEditor"));
    NotesEditor->SetHintText(FText::FromString(TEXT("Write a note..."))); NotesEditor->SetAutoWrapText(true);
    Column->AddChildToVerticalBox(NotesEditor)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    Column->AddChildToVerticalBox(DesktopStyle::Text(WidgetTree,TEXT("NotesStatus"),TEXT("Saved in memory for this computer"),12))->SetPadding(FMargin(0,10,0,0));
}
void UDesktopNotesApplication::OnApplicationOpened_Implementation(UDesktopContext* C)
{
    TakeWidget(); NotesEditor=Cast<UMultiLineEditableTextBox>(WidgetTree->FindWidget(TEXT("NotesEditor")));
    Provider=C ? Cast<UDesktopDemoDataProvider>(C->DataProvider) : nullptr;
    if (NotesEditor) NotesEditor->OnTextChanged.AddUniqueDynamic(this,&UDesktopNotesApplication::TextChanged);
    if (Provider) { Provider->OnDataChanged.AddUniqueDynamic(this,&UDesktopNotesApplication::DataChanged); DataChanged(C->ComputerId); }
}
void UDesktopNotesApplication::OnApplicationClosing_Implementation()
{
    if (NotesEditor) NotesEditor->OnTextChanged.RemoveDynamic(this,&UDesktopNotesApplication::TextChanged);
    if (Provider) Provider->OnDataChanged.RemoveDynamic(this,&UDesktopNotesApplication::DataChanged); Provider=nullptr;
}
void UDesktopNotesApplication::TextChanged(const FText& Text)
{ if (!bUpdating && Provider && GetComputerContext()) Provider->SetNotes(GetComputerContext()->ComputerId,Text); }
void UDesktopNotesApplication::DataChanged(FName Id)
{
    if (!Provider || !NotesEditor || !GetComputerContext() || Id!=GetComputerContext()->ComputerId) return;
    const auto Text=Provider->GetNotes(Id); if (NotesEditor->GetText().EqualTo(Text)) return;
    TGuardValue<bool> Guard(bUpdating,true); NotesEditor->SetText(Text);
}
UWidget* UDesktopNotesApplication::GetPreferredFocusTarget_Implementation() { return NotesEditor ? static_cast<UWidget*>(NotesEditor.Get()) : this; }
