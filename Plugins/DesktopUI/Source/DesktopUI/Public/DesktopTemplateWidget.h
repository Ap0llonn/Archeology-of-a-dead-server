#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DesktopTemplateWidget.generated.h"
class UWidgetTree;

// Native fallback layouts are also editable Blueprint Designer templates.
UCLASS(Abstract)
class DESKTOPUI_API UDesktopTemplateWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UWidgetTree* GetDesignerTemplate();
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void BuildDefaultTree() {}
};
