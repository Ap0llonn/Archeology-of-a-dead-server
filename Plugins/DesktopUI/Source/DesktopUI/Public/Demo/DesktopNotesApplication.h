#pragma once
#include "CoreMinimal.h"
#include "DesktopApplication.h"
#include "DesktopNotesApplication.generated.h"
class UMultiLineEditableTextBox;
class UDesktopDemoDataProvider;

UCLASS(Blueprintable)
class DESKTOPUI_API UDesktopNotesApplication : public UDesktopApplication
{
    GENERATED_BODY()
public:
    virtual void OnApplicationOpened_Implementation(UDesktopContext* Context) override;
    virtual void OnApplicationClosing_Implementation() override;
    virtual UWidget* GetPreferredFocusTarget_Implementation() override;
protected:
    virtual void BuildDefaultTree() override;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UMultiLineEditableTextBox> NotesEditor;
private:
    UFUNCTION() void TextChanged(const FText& Text);
    UFUNCTION() void DataChanged(FName ComputerId);
    UPROPERTY(Transient) TObjectPtr<UDesktopDemoDataProvider> Provider;
    bool bUpdating=false;
};
