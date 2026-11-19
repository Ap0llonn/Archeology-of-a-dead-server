#pragma once
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Styling/CoreStyle.h"
namespace DesktopStyle
{
inline FLinearColor Ink() { return FLinearColor(0.88f,0.92f,0.98f); }
inline FLinearColor Panel() { return FLinearColor(0.065f,0.085f,0.125f); }
inline FLinearColor Accent() { return FLinearColor(0.13f,0.36f,0.66f); }
inline UTextBlock* Text(UWidgetTree* T, FName Name, const FString& Value, int32 Size=14)
{
    auto* W = T->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),Name);
    W->SetText(FText::FromString(Value)); W->SetColorAndOpacity(Ink());
    W->SetFont(FCoreStyle::GetDefaultFontStyle("Regular",Size));
    W->SetVisibility(ESlateVisibility::HitTestInvisible); return W;
}
inline UBorder* Border(UWidgetTree* T, FName Name, FLinearColor Color, FMargin Padding=FMargin(8))
{
    auto* W=T->ConstructWidget<UBorder>(UBorder::StaticClass(),Name);
    W->SetBrushColor(Color); W->SetPadding(Padding); return W;
}
inline UButton* Button(UWidgetTree* T, FName Name, const FString& Label)
{
    auto* B=T->ConstructWidget<UButton>(UButton::StaticClass(),Name);
    B->SetContent(Text(T,NAME_None,Label)); B->SetBackgroundColor(Accent());
    return B;
}
inline UCanvasPanelSlot* Fill(UCanvasPanel* Canvas, UWidget* W, FMargin Insets=FMargin(0))
{
    auto* S=Canvas->AddChildToCanvas(W); S->SetAnchors(FAnchors(0,0,1,1)); S->SetOffsets(Insets); return S;
}
}
