#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ObjectiveHudWidget.generated.h"

class UImage;
class UTextBlock;
class UVerticalBox;
class UTexture2D;

/**
 * Top-left objective panel: "OBJECTIVE" header with a done/total count, the main objective title,
 * then one row per task. A completed task gets a crossed box and struck-through, greyed text.
 * Builds its own widget tree and follows UObjectiveSubsystem; hidden while there is no objective.
 * Look: Claude Design canvas "Objective HUD" (SourceArt/Ui/Hud/generate.mjs renders the textures).
 */
UCLASS(Blueprintable)
class ARCH_OF_A_DEAD_SER_API UObjectiveHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UObjectiveHudWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	TObjectPtr<UTexture2D> PanelTexture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	TObjectPtr<UTexture2D> CheckOpenTexture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	TObjectPtr<UTexture2D> CheckDoneTexture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	TObjectPtr<UTexture2D> BulletTexture;

	/** White pixel, tinted for the header rule and the strike-through. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	TObjectPtr<UTexture2D> LineTexture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	TObjectPtr<UObject> Font;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	float PanelWidth = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	FLinearColor LabelColor = FLinearColor::FromSRGBColor(FColor(0x9a, 0xa3, 0xad));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	FLinearColor RuleColor = FLinearColor::FromSRGBColor(FColor(0x3a, 0x3f, 0x47));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	FLinearColor TitleColor = FLinearColor::FromSRGBColor(FColor(0xf2, 0xf4, 0xf6));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	FLinearColor TaskColor = FLinearColor::FromSRGBColor(FColor(0xe6, 0xe9, 0xec));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	FLinearColor DoneColor = FLinearColor::FromSRGBColor(FColor(0x8b, 0x93, 0x9c));

	/** The hint under the next task to do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective HUD|Style")
	FLinearColor HintColor = FLinearColor::FromSRGBColor(FColor(0xe0, 0xb0, 0x5a));

	/** Rebuilds the panel from UObjectiveSubsystem. Called automatically on every change. */
	UFUNCTION(BlueprintCallable, Category = "Objective HUD")
	void Refresh();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildTree();
	void Populate(const FText& Title, const TArray<struct FObjectiveTask>& Tasks);
	FSlateFontInfo MakeFont(int32 Size, FName Typeface, int32 LetterSpacing = 0) const;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TaskList;

	FDelegateHandle ObjectiveChangedHandle;
};
