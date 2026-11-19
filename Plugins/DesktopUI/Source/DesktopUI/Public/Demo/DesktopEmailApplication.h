#pragma once
#include "CoreMinimal.h"
#include "DesktopApplication.h"
#include "Components/Button.h"
#include "DesktopEmailApplication.generated.h"
class UVerticalBox;
class UTextBlock;
class UDesktopDemoDataProvider;

UCLASS()
class DESKTOPUI_API UDesktopEmailRow : public UButton
{
    GENERATED_BODY()
public:
    void Configure(class UDesktopEmailApplication* InApp,FName InId);
private:
    UFUNCTION() void Select();
    UPROPERTY(Transient) TWeakObjectPtr<class UDesktopEmailApplication> App;
    FName EmailId;
};

// All email behavior lives here; shared window mechanics are inherited unchanged.
UCLASS(Blueprintable)
class DESKTOPUI_API UDesktopEmailApplication : public UDesktopApplication
{
    GENERATED_BODY()
public:
    virtual void OnApplicationOpened_Implementation(UDesktopContext* Context) override;
    virtual void OnApplicationClosing_Implementation() override;
    UFUNCTION(BlueprintCallable,Category="Email") void SelectEmail(FName Id);
protected:
    virtual void BuildDefaultTree() override;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UVerticalBox> MessageList;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> MessageSubject;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> MessageSender;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> MessageBody;
private:
    UFUNCTION() void DataChanged(FName ComputerId);
    void Refresh();
    UPROPERTY(Transient) TObjectPtr<UDesktopDemoDataProvider> Provider;
    FName SelectedId;
};
