#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameOverWidget.generated.h"

class UButton;
class UVerticalBox;

/** Black Game Over screen with Retry and Return to Menu, in the main menu's style. Builds its own widget tree. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UGameOverWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UGameOverWidget(const FObjectInitializer& ObjectInitializer);

	FSimpleDelegate OnRetry;
	FSimpleDelegate OnReturnToMenu;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

	UPROPERTY(Transient)
	TObjectPtr<UObject> Font;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Column;

	/** How long the buttons take to fade in. */
	float FadeInSeconds = 1.f;

	virtual void BuildTree();
	void AddText(const FText& Text, int32 Size, int32 Spacing, const FColor& Color, float SpaceBelow);
	UButton* AddButton(FName Name, const FText& Label);

	UFUNCTION()
	void HandleRetry();

	UFUNCTION()
	void HandleReturnToMenu();

private:
	float Shown = 0.f;
};
