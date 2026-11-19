#include "DesktopWidget.h"
#include "DesktopApplication.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopWindowManager.h"
#include "DesktopStyle.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Layout/ArrangedChildren.h"
#include "Widgets/Layout/SConstraintCanvas.h"

class SDesktopWorkCanvas : public SConstraintCanvas
{
public:
    SLATE_BEGIN_ARGS(SDesktopWorkCanvas) {} SLATE_ARGUMENT(TWeakObjectPtr<UDesktopWorkAreaCanvas>,Owner) SLATE_END_ARGS()
    void Construct(const FArguments& Args) { Owner=Args._Owner; SConstraintCanvas::Construct(SConstraintCanvas::FArguments()); }
    virtual void OnArrangeChildren(const FGeometry& Geometry,FArrangedChildren& Arranged) const override
    { if (Owner.IsValid()) Owner->GeometryChanged(Geometry); SConstraintCanvas::OnArrangeChildren(Geometry,Arranged); }
    TWeakObjectPtr<UDesktopWorkAreaCanvas> Owner;
};
TSharedRef<SWidget> UDesktopWorkAreaCanvas::RebuildWidget()
{
    MyCanvas=SNew(SDesktopWorkCanvas).Owner(this);
    for (UPanelSlot* PanelSlot : Slots) if (auto* S=Cast<UCanvasPanelSlot>(PanelSlot)) { S->Parent=this; S->BuildSlot(MyCanvas.ToSharedRef()); }
    return MyCanvas.ToSharedRef();
}
void UDesktopWorkAreaCanvas::GeometryChanged(const FGeometry& G)
{ LatestGeometry=G; if (DesktopOwner.IsValid()) DesktopOwner->ReportWorkArea(G.GetLocalSize()); }
UDesktopWidget::UDesktopWidget(const FObjectInitializer& I):Super(I) { SetIsFocusable(true); }
void UDesktopWidget::BuildDefaultTree()
{
    auto* Back=DesktopStyle::Border(WidgetTree,TEXT("DesktopBackground"),FLinearColor(0.025f,0.043f,0.075f),FMargin(0)); WidgetTree->RootWidget=Back;
    auto* Layout=WidgetTree->ConstructWidget<UVerticalBox>(); Back->SetContent(Layout);
    auto* Header=DesktopStyle::Border(WidgetTree,TEXT("LauncherBackground"),DesktopStyle::Panel(),FMargin(16,10));
    Layout->AddChildToVerticalBox(Header);
    auto* HeaderRow=WidgetTree->ConstructWidget<UHorizontalBox>(); Header->SetContent(HeaderRow);
    ComputerLabel=DesktopStyle::Text(WidgetTree,TEXT("ComputerLabel"),TEXT("DESKTOP / WORKSTATION"),16);
    HeaderRow->AddChildToHorizontalBox(ComputerLabel)->SetPadding(FMargin(0,0,24,0));
    LauncherItems=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("LauncherItems"));
    HeaderRow->AddChildToHorizontalBox(LauncherItems)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    ExitButton=DesktopStyle::Button(WidgetTree,TEXT("ExitButton"),TEXT("Exit  [Esc]")); HeaderRow->AddChild(ExitButton);
    WindowCanvas=WidgetTree->ConstructWidget<UDesktopWorkAreaCanvas>(UDesktopWorkAreaCanvas::StaticClass(),TEXT("WindowCanvas"));
    Layout->AddChildToVerticalBox(WindowCanvas)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    DesktopIcons=WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(),TEXT("DesktopIcons"));
    auto* IconsSlot=WindowCanvas->AddChildToCanvas(DesktopIcons); IconsSlot->SetPosition(FVector2D(18,18)); IconsSlot->SetSize(FVector2D(150,260)); IconsSlot->SetZOrder(0);
    auto* Footer=DesktopStyle::Border(WidgetTree,TEXT("TaskbarBackground"),DesktopStyle::Panel(),FMargin(12,8));
    auto* FooterSize=WidgetTree->ConstructWidget<USizeBox>(); FooterSize->SetHeightOverride(48); FooterSize->SetContent(Footer); Layout->AddChild(FooterSize);
    TaskbarItems=WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(),TEXT("TaskbarItems")); Footer->SetContent(TaskbarItems);
}
UCanvasPanel* UDesktopWidget::GetWindowCanvas()
{ GetDesignerTemplate(); WindowCanvas=Cast<UCanvasPanel>(WidgetTree->FindWidget(TEXT("WindowCanvas"))); return WindowCanvas; }
void UDesktopWidget::InitializeDesktop(UDesktopWindowManager* M)
{
    Manager=M; TakeWidget();
    LauncherItems=Cast<UHorizontalBox>(WidgetTree->FindWidget(TEXT("LauncherItems")));
    TaskbarItems=Cast<UHorizontalBox>(WidgetTree->FindWidget(TEXT("TaskbarItems")));
    DesktopIcons=Cast<UVerticalBox>(WidgetTree->FindWidget(TEXT("DesktopIcons")));
    ExitButton=Cast<UButton>(WidgetTree->FindWidget(TEXT("ExitButton")));
    ComputerLabel=Cast<UTextBlock>(WidgetTree->FindWidget(TEXT("ComputerLabel")));
    if (auto* Canvas=Cast<UDesktopWorkAreaCanvas>(GetWindowCanvas())) Canvas->DesktopOwner=this;
    if (WindowCanvas) WindowCanvas->SetClipping(EWidgetClipping::ClipToBounds);
    if (ExitButton) ExitButton->OnClicked.AddUniqueDynamic(this,&UDesktopWidget::ExitClicked);
    if (ComputerLabel) ComputerLabel->SetText(FText::FromString(M->GetComputerId().ToString()+TEXT(" / DESKTOP")));
    if (DesktopIcons) for (auto* Def : M->GetDefinitions())
    {
        auto* B=WidgetTree->ConstructWidget<UDesktopActionButton>(); B->Configure(M,Def->AppId,FGuid());
        B->SetContent(DesktopStyle::Text(WidgetTree,NAME_None,Def->Title.ToString(),15)); B->SetBackgroundColor(FLinearColor(0.04f,0.08f,0.14f));
        DesktopIcons->AddChildToVerticalBox(B)->SetPadding(FMargin(0,0,0,12));
    }
    RefreshLauncherAndTaskbar();
}
void UDesktopWidget::RefreshLauncherAndTaskbar()
{
    if (LauncherItems) LauncherItems->ClearChildren(); if (TaskbarItems) TaskbarItems->ClearChildren();
    if (!Manager.IsValid()) return;
    if (LauncherItems) for (auto* Def : Manager->GetDefinitions())
    {
        auto* B=WidgetTree->ConstructWidget<UDesktopActionButton>(); B->Configure(Manager.Get(),Def->AppId,FGuid());
        B->SetContent(DesktopStyle::Text(WidgetTree,NAME_None,Def->Title.ToString())); B->SetBackgroundColor(DesktopStyle::Accent());
        LauncherItems->AddChildToHorizontalBox(B)->SetPadding(FMargin(0,0,8,0));
    }
    if (TaskbarItems) for (auto* App : Manager->GetWindows())
    {
        auto* B=WidgetTree->ConstructWidget<UDesktopActionButton>(); B->Configure(Manager.Get(),NAME_None,App->GetInstanceId());
        const bool Active=Manager->GetActiveApplication()==App;
        const FString Label=(App->GetWindowState()==EDesktopWindowState::Minimized ? TEXT("[ _ ] ") : TEXT(""))+App->GetApplicationId().ToString();
        B->SetContent(DesktopStyle::Text(WidgetTree,NAME_None,Label)); B->SetBackgroundColor(Active ? DesktopStyle::Accent() : FLinearColor(0.12f,0.16f,0.23f));
        TaskbarItems->AddChildToHorizontalBox(B)->SetPadding(FMargin(0,0,8,0));
    }
}
void UDesktopWidget::ReportWorkArea(FVector2D S)
{
    if (S.X>0 && S.Y>0 && !S.Equals(LastArea,0.1)) { LastArea=S; if (Manager.IsValid()) Manager->SetWorkArea(S); }
}
FGeometry UDesktopWidget::GetWorkAreaGeometry() const
{ if (auto* C=Cast<UDesktopWorkAreaCanvas>(WindowCanvas)) return C->LatestGeometry; return WindowCanvas ? WindowCanvas->GetCachedGeometry() : FGeometry(); }
void UDesktopWidget::ExitClicked() { ExitRequested.Broadcast(); }
FReply UDesktopWidget::NativeOnPreviewKeyDown(const FGeometry& G,const FKeyEvent& E)
{ if (E.GetKey()==EKeys::Escape) { ExitClicked(); return FReply::Handled(); } return Super::NativeOnPreviewKeyDown(G,E); }
void UDesktopActionButton::Configure(UDesktopWindowManager* M,FName A,FGuid W)
{ Manager=M; AppId=A; WindowId=W; OnClicked.AddUniqueDynamic(this,&UDesktopActionButton::Execute); }
void UDesktopActionButton::Execute()
{ if (!Manager.IsValid()) return; if (WindowId.IsValid()) Manager->RestoreWindow(WindowId); else Manager->OpenApplication(AppId); }
