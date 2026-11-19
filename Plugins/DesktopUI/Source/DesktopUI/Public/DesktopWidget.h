#pragma once
#include "CoreMinimal.h"
#include "DesktopTemplateWidget.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "DesktopWidget.generated.h"
class UDesktopWindowManager;
class UCanvasPanel;
class UHorizontalBox;
class UButton;
class UTextBlock;
class UVerticalBox;

UCLASS()
class DESKTOPUI_API UDesktopWorkAreaCanvas : public UCanvasPanel
{
    GENERATED_BODY()
public:
    TWeakObjectPtr<class UDesktopWidget> DesktopOwner;
    void GeometryChanged(const FGeometry& Geometry);
    FGeometry LatestGeometry;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};

DECLARE_MULTICAST_DELEGATE(FDesktopExitRequested);

UCLASS()
class DESKTOPUI_API UDesktopActionButton : public UButton
{
    GENERATED_BODY()
public:
    void Configure(UDesktopWindowManager* InManager, FName InApp, FGuid InWindow);
private:
    UFUNCTION() void Execute();
    UPROPERTY(Transient) TWeakObjectPtr<UDesktopWindowManager> Manager;
    FName AppId; FGuid WindowId;
};

UCLASS(Blueprintable)
class DESKTOPUI_API UDesktopWidget : public UDesktopTemplateWidget
{
    GENERATED_BODY()
public:
    UDesktopWidget(const FObjectInitializer& Initializer);
    void InitializeDesktop(UDesktopWindowManager* InManager);
    void RefreshLauncherAndTaskbar();
    UCanvasPanel* GetWindowCanvas();
    FGeometry GetWorkAreaGeometry() const;
    void ReportWorkArea(FVector2D Size);
    FDesktopExitRequested ExitRequested;
protected:
    virtual void BuildDefaultTree() override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry&, const FKeyEvent&) override;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UCanvasPanel> WindowCanvas;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UHorizontalBox> LauncherItems;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UHorizontalBox> TaskbarItems;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UVerticalBox> DesktopIcons;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UButton> ExitButton;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> ComputerLabel;
private:
    UFUNCTION() void ExitClicked();
    UPROPERTY(Transient) TWeakObjectPtr<UDesktopWindowManager> Manager;
    FVector2D LastArea;
};
