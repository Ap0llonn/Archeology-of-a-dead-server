#include "DesktopWindowFrame.h"
#include "DesktopApplication.h"
#include "DesktopApplicationDefinition.h"
#include "DesktopStyle.h"
#include "Components/NamedSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"

void UDesktopPointerHandle::Configure(UDesktopApplication* A,bool R) { App=A; bResize=R; }
void UDesktopPointerHandle::BuildDefaultTree()
{
    auto* Body=DesktopStyle::Border(WidgetTree,TEXT("PointerBackground"),FLinearColor::Transparent,bResize ? FMargin(0) : FMargin(12,6));
    WidgetTree->RootWidget=Body;
    if (bResize) { Body->SetContent(DesktopStyle::Text(WidgetTree,TEXT("Grip"),TEXT("//"),14)); return; }
    auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>(); Body->SetContent(Row);
    auto* Icon=WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(),TEXT("WindowIcon"));
    auto* Box=WidgetTree->ConstructWidget<USizeBox>(); Box->SetWidthOverride(22); Box->SetHeightOverride(22); Box->SetContent(Icon);
    Row->AddChildToHorizontalBox(Box)->SetPadding(FMargin(0,0,8,0));
    Row->AddChildToHorizontalBox(DesktopStyle::Text(WidgetTree,TEXT("WindowTitle"),TEXT("Application"),14))->SetVerticalAlignment(VAlign_Center);
}
FReply UDesktopPointerHandle::NativeOnMouseButtonDown(const FGeometry&,const FPointerEvent& E)
{
    if (E.GetEffectingButton()==EKeys::LeftMouseButton && App.IsValid())
    { App->BeginPointerGesture(E,bResize); if (App->IsPointerGestureActive()) return FReply::Handled().CaptureMouse(TakeWidget()); }
    return FReply::Unhandled();
}
FReply UDesktopPointerHandle::NativeOnMouseButtonUp(const FGeometry&,const FPointerEvent& E)
{
    if (E.GetEffectingButton()==EKeys::LeftMouseButton && App.IsValid() && App->IsPointerGestureActive())
    { App->CancelPointerGesture(); return FReply::Handled().ReleaseMouseCapture(); }
    return FReply::Unhandled();
}
FReply UDesktopPointerHandle::NativeOnMouseMove(const FGeometry&,const FPointerEvent& E)
{
    if (App.IsValid() && App->IsPointerGestureActive()) { App->UpdatePointerGesture(E); return FReply::Handled(); }
    return FReply::Unhandled();
}
void UDesktopPointerHandle::NativeOnMouseCaptureLost(const FCaptureLostEvent& E)
{ if (App.IsValid()) App->CancelPointerGesture(); Super::NativeOnMouseCaptureLost(E); }

void UDesktopWindowFrame::BuildDefaultTree()
{
    auto* Root=WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(),TEXT("FrameRoot")); WidgetTree->RootWidget=Root;
    auto* Body=DesktopStyle::Border(WidgetTree,TEXT("WindowBorder"),DesktopStyle::Panel(),FMargin(1));
    DesktopStyle::Fill(Root,Body);
    auto* Column=WidgetTree->ConstructWidget<UVerticalBox>(); Body->SetContent(Column);
    TitleBackground=DesktopStyle::Border(WidgetTree,TEXT("TitleBackground"),DesktopStyle::Accent(),FMargin(0));
    auto* TitleSize=WidgetTree->ConstructWidget<USizeBox>(); TitleSize->SetHeightOverride(38); TitleSize->SetContent(TitleBackground);
    Column->AddChildToVerticalBox(TitleSize);
    auto* Row=WidgetTree->ConstructWidget<UHorizontalBox>(); TitleBackground->SetContent(Row);
    DragRegion=WidgetTree->ConstructWidget<UDesktopPointerHandle>(UDesktopPointerHandle::StaticClass(),TEXT("DragRegion"));
    Row->AddChildToHorizontalBox(DragRegion)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    MinimizeButton=DesktopStyle::Button(WidgetTree,TEXT("MinimizeButton"),TEXT("_"));
    CloseButton=DesktopStyle::Button(WidgetTree,TEXT("CloseButton"),TEXT("X"));
    for (auto* B : {MinimizeButton.Get(),CloseButton.Get()}) { auto* Box=WidgetTree->ConstructWidget<USizeBox>(); Box->SetWidthOverride(40); Box->SetContent(B); Row->AddChild(Box); }
    ApplicationContent=WidgetTree->ConstructWidget<UNamedSlot>(UNamedSlot::StaticClass(),TEXT("ApplicationContent"));
    Column->AddChildToVerticalBox(ApplicationContent)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    ResizeRegion=WidgetTree->ConstructWidget<UDesktopPointerHandle>(UDesktopPointerHandle::StaticClass(),TEXT("ResizeRegion"));
    auto* HandleSlot=Root->AddChildToCanvas(ResizeRegion); HandleSlot->SetAnchors(FAnchors(1,1)); HandleSlot->SetAlignment(FVector2D(1,1)); HandleSlot->SetSize(FVector2D(20,20)); HandleSlot->SetZOrder(2);
}
bool UDesktopWindowFrame::SetApplication(UDesktopApplication* A,UDesktopApplicationDefinition* D)
{
    GetDesignerTemplate();
    // Resolve by name for both native trees and generated editable Designer trees.
    ApplicationContent=Cast<UNamedSlot>(WidgetTree->FindWidget(TEXT("ApplicationContent")));
    CloseButton=Cast<UButton>(WidgetTree->FindWidget(TEXT("CloseButton")));
    MinimizeButton=Cast<UButton>(WidgetTree->FindWidget(TEXT("MinimizeButton")));
    TitleBackground=Cast<UBorder>(WidgetTree->FindWidget(TEXT("TitleBackground")));
    DragRegion=Cast<UDesktopPointerHandle>(WidgetTree->FindWidget(TEXT("DragRegion")));
    ResizeRegion=Cast<UDesktopPointerHandle>(WidgetTree->FindWidget(TEXT("ResizeRegion")));
    if (!ApplicationContent || !DragRegion || !CloseButton || !A || !D)
    { UE_LOG(LogTemp,Warning,TEXT("DesktopUI frame '%s' missing required content: Slot=%d Drag=%d Close=%d App=%d Definition=%d"),*GetClass()->GetName(),ApplicationContent!=nullptr,DragRegion!=nullptr,CloseButton!=nullptr,A!=nullptr,D!=nullptr); return false; }
    DragRegion->Configure(A,false); if (ResizeRegion) ResizeRegion->Configure(A,true);
    TakeWidget();
    App=A; ApplicationContent->SetContent(A);
    SetClipping(EWidgetClipping::ClipToBounds); ApplicationContent->SetClipping(EWidgetClipping::ClipToBounds);
    bCanMinimize=D->WindowConfig.bMinimizable;
    WindowTitle=Cast<UTextBlock>(DragRegion->GetTemplateTree()->FindWidget(TEXT("WindowTitle")));
    WindowIcon=Cast<UImage>(DragRegion->GetTemplateTree()->FindWidget(TEXT("WindowIcon")));
    if (WindowTitle) WindowTitle->SetText(D->Title);
    if (WindowIcon) { WindowIcon->SetBrushFromTexture(D->Icon); WindowIcon->SetVisibility(D->Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed); }
    DragRegion->Configure(A,false); CloseButton->OnClicked.AddUniqueDynamic(this,&UDesktopWindowFrame::CloseClicked);
    if (MinimizeButton) { MinimizeButton->SetVisibility(D->WindowConfig.bMinimizable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); MinimizeButton->OnClicked.AddUniqueDynamic(this,&UDesktopWindowFrame::MinimizeClicked); }
    if (ResizeRegion) { ResizeRegion->Configure(A,true); ResizeRegion->SetVisibility(D->WindowConfig.bResizable ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }
    return true;
}
void UDesktopWindowFrame::SetActiveAppearance(bool Active)
{ if (TitleBackground) TitleBackground->SetBrushColor(Active ? DesktopStyle::Accent() : FLinearColor(0.10f,0.14f,0.20f)); }
void UDesktopWindowFrame::ConstrainChrome(FVector2D AvailableSize)
{
    // Collapse the entire reserved slot, so Close remains first when the title bar is narrow.
    if (MinimizeButton && MinimizeButton->GetParent())
        MinimizeButton->GetParent()->SetVisibility(bCanMinimize && AvailableSize.X>=100 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    if (CloseButton) if (auto* Box=Cast<USizeBox>(CloseButton->GetParent())) Box->SetWidthOverride(FMath::Clamp(AvailableSize.X,1.0,40.0));
}
FReply UDesktopWindowFrame::NativeOnPreviewMouseButtonDown(const FGeometry&,const FPointerEvent&)
{ if (App.IsValid()) App->RequestFocus(); return FReply::Unhandled(); }
void UDesktopWindowFrame::CloseClicked() { if (App.IsValid()) App->RequestClose(); }
void UDesktopWindowFrame::MinimizeClicked() { if (App.IsValid()) App->RequestMinimize(); }
void UDesktopWindowFrame::DetachApplication()
{
    if (CloseButton) CloseButton->OnClicked.RemoveDynamic(this,&UDesktopWindowFrame::CloseClicked);
    if (MinimizeButton) MinimizeButton->OnClicked.RemoveDynamic(this,&UDesktopWindowFrame::MinimizeClicked);
    if (DragRegion) DragRegion->Configure(nullptr,false);
    if (ResizeRegion) ResizeRegion->Configure(nullptr,true);
    if (ApplicationContent) ApplicationContent->ClearChildren(); App.Reset();
}
