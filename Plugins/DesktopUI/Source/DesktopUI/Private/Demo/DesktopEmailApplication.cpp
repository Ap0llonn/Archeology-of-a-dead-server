#include "Demo/DesktopEmailApplication.h"
#include "Demo/DesktopDemoData.h"
#include "DesktopStyle.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"

void UDesktopEmailApplication::BuildDefaultTree()
{
    auto* Body=DesktopStyle::Border(WidgetTree,TEXT("EmailBackground"),DesktopStyle::Panel(),FMargin(0)); WidgetTree->RootWidget=Body;
    auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>(); Body->SetContent(Row);
    auto* Sidebar=DesktopStyle::Border(WidgetTree,TEXT("InboxBackground"),FLinearColor(0.045f,0.06f,0.09f),FMargin(14));
    auto* SidebarSize=WidgetTree->ConstructWidget<USizeBox>(); SidebarSize->SetWidthOverride(230); SidebarSize->SetContent(Sidebar); Row->AddChild(SidebarSize);
    auto* SidebarColumn=WidgetTree->ConstructWidget<UVerticalBox>(); Sidebar->SetContent(SidebarColumn);
    SidebarColumn->AddChildToVerticalBox(DesktopStyle::Text(WidgetTree,TEXT("InboxHeading"),TEXT("INBOX"),17))->SetPadding(FMargin(0,0,0,14));
    auto* ListScroll=WidgetTree->ConstructWidget<UScrollBox>(); SidebarColumn->AddChildToVerticalBox(ListScroll)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    MessageList=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("MessageList")); ListScroll->AddChild(MessageList);
    auto* DetailBorder=DesktopStyle::Border(WidgetTree,TEXT("DetailBackground"),DesktopStyle::Panel(),FMargin(22));
    Row->AddChildToHorizontalBox(DetailBorder)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    auto* DetailScroll=WidgetTree->ConstructWidget<UScrollBox>(); DetailBorder->SetContent(DetailScroll);
    auto* Detail=WidgetTree->ConstructWidget<UVerticalBox>(); DetailScroll->AddChild(Detail);
    MessageSubject=DesktopStyle::Text(WidgetTree,TEXT("MessageSubject"),TEXT("Select a message"),23); MessageSubject->SetAutoWrapText(true);
    MessageSender=DesktopStyle::Text(WidgetTree,TEXT("MessageSender"),TEXT(""),13);
    MessageBody=DesktopStyle::Text(WidgetTree,TEXT("MessageBody"),TEXT(""),15); MessageBody->SetAutoWrapText(true);
    Detail->AddChildToVerticalBox(MessageSubject)->SetPadding(FMargin(0,0,0,8));
    Detail->AddChildToVerticalBox(MessageSender)->SetPadding(FMargin(0,0,0,24)); Detail->AddChild(MessageBody);
}
void UDesktopEmailApplication::OnApplicationOpened_Implementation(UDesktopContext* C)
{
    TakeWidget(); MessageList=Cast<UVerticalBox>(WidgetTree->FindWidget(TEXT("MessageList")));
    MessageSubject=Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("MessageSubject"))); MessageSender=Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("MessageSender"))); MessageBody=Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("MessageBody")));
    Provider=C ? Cast<UDesktopDemoDataProvider>(C->DataProvider) : nullptr;
    if (Provider) Provider->OnDataChanged.AddUniqueDynamic(this,&UDesktopEmailApplication::DataChanged);
    Refresh();
}
void UDesktopEmailApplication::OnApplicationClosing_Implementation()
{ if (Provider) Provider->OnDataChanged.RemoveDynamic(this,&UDesktopEmailApplication::DataChanged); Provider=nullptr; }
void UDesktopEmailApplication::DataChanged(FName Id) { if (GetComputerContext() && Id==GetComputerContext()->ComputerId) Refresh(); }
void UDesktopEmailApplication::SelectEmail(FName Id)
{ SelectedId=Id; if (Provider && GetComputerContext()) Provider->MarkEmailRead(GetComputerContext()->ComputerId,Id); Refresh(); }
void UDesktopEmailApplication::Refresh()
{
    if (!MessageList) return; MessageList->ClearChildren();
    if (!Provider || !GetComputerContext()) { if (MessageBody) MessageBody->SetText(FText::FromString(TEXT("No email provider was supplied for this computer."))); return; }
    const auto Emails=Provider->GetEmails(GetComputerContext()->ComputerId);
    for (const auto& M : Emails)
    {
        auto* B=WidgetTree->ConstructWidget<UDesktopEmailRow>(); B->Configure(this,M.Id);
        auto* Label=DesktopStyle::Text(WidgetTree,NAME_None,(M.bRead ? TEXT("") : TEXT("* "))+M.Subject.ToString(),14); Label->SetAutoWrapText(true); B->SetContent(Label);
        B->SetBackgroundColor(M.Id==SelectedId ? DesktopStyle::Accent() : FLinearColor(0.08f,0.11f,0.16f));
        MessageList->AddChildToVerticalBox(B)->SetPadding(FMargin(0,0,0,8));
        if (M.Id==SelectedId)
        { if (MessageSubject) MessageSubject->SetText(M.Subject); if (MessageSender) MessageSender->SetText(M.Sender); if (MessageBody) MessageBody->SetText(M.Body); }
    }
}
void UDesktopEmailRow::Configure(UDesktopEmailApplication* A,FName Id)
{ App=A; EmailId=Id; OnClicked.AddUniqueDynamic(this,&UDesktopEmailRow::Select); }
void UDesktopEmailRow::Select() { if (App.IsValid()) App->SelectEmail(EmailId); }
