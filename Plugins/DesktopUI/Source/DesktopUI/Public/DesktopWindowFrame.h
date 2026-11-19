#pragma once
#include "CoreMinimal.h"
#include "DesktopTemplateWidget.h"
#include "DesktopWindowFrame.generated.h"
class UDesktopApplication;
class UDesktopApplicationDefinition;
class UNamedSlot;
class UTextBlock;
class UButton;
class UBorder;
class UImage;

UCLASS(Blueprintable)
class DESKTOPUI_API UDesktopPointerHandle : public UDesktopTemplateWidget
{
    GENERATED_BODY()
public:
    void Configure(UDesktopApplication* InApp, bool bInResize);
    UWidgetTree* GetTemplateTree() { return GetDesignerTemplate(); }
protected:
    virtual void BuildDefaultTree() override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent&) override;
    virtual FReply NativeOnMouseMove(const FGeometry&, const FPointerEvent&) override;
    virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent&) override;
private:
    UPROPERTY(Transient) TWeakObjectPtr<UDesktopApplication> App;
    bool bResize = false;
};

UCLASS(Blueprintable)
class DESKTOPUI_API UDesktopWindowFrame : public UDesktopTemplateWidget
{
    GENERATED_BODY()
public:
    bool SetApplication(UDesktopApplication* InApp, UDesktopApplicationDefinition* Definition);
    void SetActiveAppearance(bool bActive);
    void ConstrainChrome(FVector2D AvailableSize);
    void DetachApplication();
protected:
    virtual void BuildDefaultTree() override;
    virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UNamedSlot> ApplicationContent;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> WindowTitle;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UImage> WindowIcon;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> CloseButton;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> MinimizeButton;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UBorder> TitleBackground;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UDesktopPointerHandle> DragRegion;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UDesktopPointerHandle> ResizeRegion;
private:
    UFUNCTION() void CloseClicked();
    UFUNCTION() void MinimizeClicked();
    UPROPERTY(Transient) TWeakObjectPtr<UDesktopApplication> App;
    bool bCanMinimize=true;
};
