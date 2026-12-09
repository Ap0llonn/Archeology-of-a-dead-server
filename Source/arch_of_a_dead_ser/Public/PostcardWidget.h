#pragma once

#include "CoreMinimal.h"
#include "GameOverWidget.h"
#include "PostcardWidget.generated.h"

class UBorder;
class UTexture2D;

/** The winning screen: a plain colour over the game, then a postcard with Play Again and Return to Menu. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UPostcardWidget : public UGameOverWidget
{
	GENERATED_BODY()

public:
	UPostcardWidget(const FObjectInitializer& ObjectInitializer);

	/** What covers the game. */
	void SetCover(const FLinearColor& Color);

	/** Fades the postcard in, then the buttons. */
	void ShowPostcard();

protected:
	virtual void BuildTree() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
	UPROPERTY()
	TObjectPtr<UTexture2D> Postcard;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Cover;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Card;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Buttons;

	bool bPostcardShown = false;
	float PostcardSeconds = 0.f;
};
