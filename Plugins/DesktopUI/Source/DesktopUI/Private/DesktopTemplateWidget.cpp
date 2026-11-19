#include "DesktopTemplateWidget.h"
#include "Blueprint/WidgetTree.h"
UWidgetTree* UDesktopTemplateWidget::GetDesignerTemplate()
{
    if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
    if (!WidgetTree->RootWidget) BuildDefaultTree();
    return WidgetTree;
}
TSharedRef<SWidget> UDesktopTemplateWidget::RebuildWidget()
{
    GetDesignerTemplate(); return Super::RebuildWidget();
}
